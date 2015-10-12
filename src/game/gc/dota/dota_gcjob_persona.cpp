//============ Copyright Valve Corporation, All rights reserved. ==============//
//
// Purpose: 
//
//=============================================================================//
#include "cbase.h"
#include "dota_gc.h"
#include "gcsdk/accountdetails.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//=============================================================================
//
// Job - Player Persona Data.
//
class CGCJobPersona : public CGCDOTAJob
{
public:

	CGCJobPersona( CGCDOTA *pGC ) : CGCDOTAJob( pGC )	{}
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
	bool BYieldingAddPersona( const CSteamID &steamID, CGCMsg<MsgGCPersona_t> *pMsg, EGCMsgResponse *pResponse );
};

GC_REG_JOB( CGCDOTA, CGCJobPersona, "CGCJobPersona", k_EMsgGCPersona, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pNetPacket - 
// Output : Returns true on success, false on failure
//-----------------------------------------------------------------------------
bool CGCJobPersona::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	// Get the GC message from the packet.
	CGCMsg<MsgGCPersona_t> msg( pNetPacket );

	// Get the SteamID of the user sending the packet and make sure it is an individual.
	CSteamID steamID( msg.Hdr().m_ulSteamID );
	if( !steamID.BIndividualAccount() )
		return false;

	// Act on message.
	EGCMsgResponse nResponse;
	bool bResult = BYieldingAddPersona( steamID, &msg, &nResponse );

	// Send the response.
	GCSDK::CGCMsg<MsgGCGeneralResponse_t> msgResponse( k_EMsgGCGeneralResponse );
	msgResponse.Body().m_nResponse = nResponse;
	GGCDOTA()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msgResponse );

	// Return success or failure.
	return bResult;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : &steamID - 
//			*pMsg - 
//			*pResponse - 
// Output : Returns true on success, false on failure
//-----------------------------------------------------------------------------
bool CGCJobPersona::BYieldingAddPersona( const CSteamID &steamID, CGCMsg<MsgGCPersona_t> *pMsg, EGCMsgResponse *pResponse )
{
	// Get the user's session.
	CDOTAUserSession *pUserSession = m_pGCDOTA->YieldingGetLockedDOTAUserSession( steamID );
	if( !pUserSession )
	{
		EmitError( SPEW_GC, CFmtStr( "CGCJobPersona request for %s, but he didn't have a session\n", steamID.Render() ) );
		*pResponse = k_EGCMsgResponseNotLoggedOn;
		return true;
	}

	// Verify that the data we want to update is updating the correct SOCache!
	uint32 unAccountID = pUserSession->GetSOCache()->GetOwner().GetAccountID();
	if ( pMsg->Hdr().m_ulSteamID == static_cast<uint64>( unAccountID ) )
	{
		*pResponse = k_EGCMsgResponseNoMatch;
		return true;
	}

	// Unpack the message.
	const char *pszPersonaName = pMsg->Body().m_szPersonaName;
	const char *pszTagLine = pMsg->Body().m_szTagLine;

	// Start the SQLAccess transaction.
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "PersonaData" );

	// If the user has played with this hero before find the record and update it.
	if ( !pUserSession->FindAndModifyPersona( sqlAccess, pszPersonaName, pszTagLine ) )
	{
		// The user has not played with this hero before create a new record and populate it.
		if ( !pUserSession->CreatePersona( sqlAccess, pszPersonaName, pszTagLine ) )
		{
			*pResponse = k_EGCMsgFailedToCreate;
			return true;
		}
	}

	// Commit the SQLAccess transaction.
	if ( sqlAccess.BCommitTransaction() )
	{
		pUserSession->GetSOCache()->SendAllNetworkUpdates();
	}

	*pResponse = k_EGCMsgResponseOK;
	return true;

}

//=============================================================================
//  Request details about a particular online or offline player
//
class CGCJobRequestPersonaDetails : public CGCDOTAJob
{
public:

	CGCJobRequestPersonaDetails( CGCDOTA *pGC ) : CGCDOTAJob( pGC )	{}
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CGCMsg<MsgGCRequestPersonaDetails_t> msg( pNetPacket );
		
		CSteamID steamID( msg.Body().m_unSteamID );
		uint32 unAccountID = steamID.GetAccountID();

		CSQLAccess sqlAccess;
		sqlAccess.AddBindParam( unAccountID );
		if( !sqlAccess.BYieldingExecute( "CGCJobRequestPersonaDetails::BYieldingRunJobFromMsg",
			"DECLARE @AccountID int "
			"SET @AccountID = ? "

			"SELECT "
			"PersonaName, Wins, Losses, Rank, Karma, Avatar, "
			"AchievementShowcase0, AchievementShowcase1, AchievementShowcase2, TagLine "
			"FROM GameAccountClient "
			"WHERE AccountID = @AccountID "
			) )
			return false;
		
		if ( sqlAccess.GetResultSetCount() <= 0 || sqlAccess.GetResultSetRowCount( 0 ) <= 0 )
			return false;

		//uint32 count = sqlAccess.GetResultSetCount();
		//uint32 rowcount = sqlAccess.GetResultSetRowCount( 0 );
		CSQLRecord recCurrent = sqlAccess.GetResultRecord( 0, 0 );

		// Send the response.

		GCSDK::CGCMsg<MsgGCPersonaDetails_t> msgResponse( k_EMsgGCPersonaDetails );
		msgResponse.Body().m_unSteamID = msg.Body().m_unSteamID;
		
		DbgVerify( recCurrent.BGetUint32Value( 1, &msgResponse.Body().m_unWins ) );
		DbgVerify( recCurrent.BGetUint32Value( 2, &msgResponse.Body().m_unLosses ) );
		DbgVerify( recCurrent.BGetUint32Value( 3, &msgResponse.Body().m_unRank ) );
		DbgVerify( recCurrent.BGetUint32Value( 4, &msgResponse.Body().m_unKarma ) );
		DbgVerify( recCurrent.BGetUint16Value( 5, &msgResponse.Body().m_unSelectedAvatar ) );
		DbgVerify( recCurrent.BGetUint16Value( 6, &msgResponse.Body().m_unShowcaseAchievements[0] ) );
		DbgVerify( recCurrent.BGetUint16Value( 7, &msgResponse.Body().m_unShowcaseAchievements[1] ) );
		DbgVerify( recCurrent.BGetUint16Value( 8, &msgResponse.Body().m_unShowcaseAchievements[2] ) );

		const char *pstrTemp;
		DbgVerify( recCurrent.BGetStringValue( 0, &pstrTemp ) );		// persona name
		// use Steam name for now
		CAccountDetails *pDetails = GGCDOTA()->YieldingGetAccountDetails( steamID );
		if ( pDetails )
		{
			msgResponse.AddStrData( pDetails->GetPersonaName() );
		}
		else
		{
			msgResponse.AddStrData( pstrTemp );
		}

		DbgVerify( recCurrent.BGetStringValue( 9, &pstrTemp ) );		// tagline
		msgResponse.AddStrData( pstrTemp );

		// look up most played heroes
		sqlAccess.ClearParams();
		sqlAccess.AddBindParam( unAccountID );
		if( !sqlAccess.BYieldingExecute( "CGCJobRequestPersonaDetails::BYieldingRunJobFromMsg Heroes",
			"DECLARE @AccountID int "
			"SET @AccountID = ? "

			"SELECT TOP 3 "
			"HeroID, Wins, Losses, "
			"Wins+Losses AS Total "
			"FROM GameHeroStandings "
			"WHERE AccountID = @AccountID "
			"ORDER BY Total DESC"	
			) )
			return false;

		for ( int i = 0; i < 3; i++ )
		{
			msgResponse.Body().m_unMostPlayedHeroIDs[i] = 0;
			msgResponse.Body().m_unMostPlayedHeroWins[i] = 0;
			msgResponse.Body().m_unMostPlayedHeroLosses[i] = 0;
		}
		uint32 nRecordCount = sqlAccess.GetResultSetRowCount( 0 );
		nRecordCount = MIN( nRecordCount, 3 );
		for ( unsigned int iRecord = 0; iRecord < nRecordCount; iRecord++ )
		{
			recCurrent = sqlAccess.GetResultRecord( 0, iRecord );
			DbgVerify( recCurrent.BGetByteValue( 0, &msgResponse.Body().m_unMostPlayedHeroIDs[iRecord] ) );
			DbgVerify( recCurrent.BGetUint16Value( 1, &msgResponse.Body().m_unMostPlayedHeroWins[iRecord] ) );
			DbgVerify( recCurrent.BGetUint16Value( 2, &msgResponse.Body().m_unMostPlayedHeroLosses[iRecord] ) );
		}

		GGCDOTA()->BReplyToMessage( msgResponse, msg );
		return true;
	}
};

GC_REG_JOB( CGCDOTA, CGCJobRequestPersonaDetails, "CGCJobRequestPersonaDetails", k_EMsgGCRequestPersonaDetails, k_EServerTypeGC );

//=============================================================================
//  Player wants to set which achievements they're showing off
//
class CGCJobSetAchievementShowcase : public CGCDOTAJob
{
public:

	CGCJobSetAchievementShowcase( CGCDOTA *pGC ) : CGCDOTAJob( pGC )	{}

	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CGCMsg<MsgGCSetAchievementShowcase_t> msg( pNetPacket );

		CSteamID steamID( msg.Hdr().m_ulSteamID );
		if( !steamID.BIndividualAccount() )
			return false;

		uint32 unAccountID = steamID.GetAccountID();

		CDOTAUserSession *pUserSession = m_pGCDOTA->YieldingGetLockedDOTAUserSession( steamID );
		if( !pUserSession )
		{
			EmitError( SPEW_GC, CFmtStr( "CGCJobSetAchievementShowcase request for %s, but he didn't have a user session\n", steamID.Render() ) );
			return false;
		}

		CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( "AchievementShowcase" );

		CDOTAGameAccountClient iSharedObject;
		iSharedObject.Obj().set_account_id( unAccountID );
		CDOTAGameAccountClient *pPlayerSummary = static_cast<CDOTAGameAccountClient*>( pUserSession->GetSOCache()->FindSharedObject( iSharedObject ) );
		if ( !pPlayerSummary )
			return false;

		// Update in the persona data.
		// TODO: Verify the player has actually achieved these achievements
		pPlayerSummary->SetAchievementShowcase0( msg.Body().m_unShowcaseAchievements[0] );
		pPlayerSummary->SetAchievementShowcase1( msg.Body().m_unShowcaseAchievements[1] );
		pPlayerSummary->SetAchievementShowcase2( msg.Body().m_unShowcaseAchievements[2] );
		pUserSession->GetSOCache()->DirtyObjectField( pPlayerSummary, CSchGameAccountClient::k_iField_unAchievementShowcase0 );
		pUserSession->GetSOCache()->DirtyObjectField( pPlayerSummary, CSchGameAccountClient::k_iField_unAchievementShowcase1 );
		pUserSession->GetSOCache()->DirtyObjectField( pPlayerSummary, CSchGameAccountClient::k_iField_unAchievementShowcase2 );

		// Add the change to the transaction.
		pUserSession->GetSOCache()->BYieldingAddWriteToTransaction( pPlayerSummary, sqlAccess );

		// Commit the SQLAccess transaction.
		if ( sqlAccess.BCommitTransaction() )
		{
			pUserSession->GetSOCache()->SendAllNetworkUpdates();
		}
		return true;
	}
};
GC_REG_JOB( CGCDOTA, CGCJobSetAchievementShowcase, "CGCJobSetAchievementShowcase", k_EMsgGCSetAchievementShowcase, k_EServerTypeGC );