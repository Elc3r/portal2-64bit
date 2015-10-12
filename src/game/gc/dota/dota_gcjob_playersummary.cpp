//============ Copyright Valve Corporation, All rights reserved. ==============//
//
// Purpose: 
//
//=============================================================================//
#include "cbase.h"
#include "dota_gc.h"
#include "tier1/interface.h"
#include "dota_gcmessages.h"
#include "gcsdk/sqlaccess/schemaupdate.h"
#include "filesystem.h"
#include "tier1/tier1.h"
#include "tier2/tier2.h"
#include "dota_shareddefs.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//
// NOTE: Probably not implementing this way now...going to test a http route first!!!!
//


//=============================================================================
//
// Job - Hero summary data.
//
class CGCJobPlayerSummary : public CGCDOTAJob
{
public:

	CGCJobPlayerSummary( CGCDOTA *pGC ) : CGCDOTAJob( pGC )	{}
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
	bool BYieldingAddSummary( const CSteamID &steamID, CGCMsg<MsgGCPlayerSummaryData_t> *pMsg, EGCMsgResponse *pResponse );
};

GC_REG_JOB( CGCDOTA, CGCJobPlayerSummary, "CGCJobPlayerSummary", k_EMsgGCPlayerSummary, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pNetPacket - 
// Output : Returns true on success, false on failure
//-----------------------------------------------------------------------------
bool CGCJobPlayerSummary::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	return true;

#if 0
	// Get the GC message from the packet.
	CGCMsg<MsgGCPlayerSummaryData_t> msg( pNetPacket );

	// Get the SteamID of the player sending the packet and make sure it is an individual.
	CSteamID steamID( msg.Hdr().m_ulSteamID );
	if( !steamID.BIndividualAccount() )
		return false;

	// Act on message.
	EGCMsgResponse nResponse;
	bool bResult = BYieldingAddSummary( steamID, &msg, &nResponse );

	// Send the response.
	GCSDK::CGCMsg<MsgGCGeneralResponse_t> msgResponse( k_EMsgGCGeneralResponse );
	msgResponse.Body().m_nResponse = nResponse;
	GGCDOTA()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msgResponse );

	// Return success or failure.
	return bResult;
#endif
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pMsg - 
//			*pResponse - 
// Output : Returns true on success, false on failure
//-----------------------------------------------------------------------------
bool CGCJobPlayerSummary::BYieldingAddSummary( const CSteamID &steamID, CGCMsg<MsgGCPlayerSummaryData_t> *pMsg, EGCMsgResponse *pResponse )
{
#if 0
	// Get the user's session.
	CDOTAUserSession *pUserSession = m_pGCDOTA->YieldingGetLockedDOTAUserSession( steamID );
	if( !pUserSession )
	{
		EmitError( SPEW_GC, CFmtStr( "CGCJobHeroStandings request for %s, but he didn't have a session\n", steamID.Render() ) );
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
	uint32 unWins = pMsg->Body().m_unWins;
	uint32 unLosses = pMsg->Body().m_unLosses;
	uint32 unRank = pMsg->Body().m_unRank;
	uint32 unKarma = pMsg->Body().m_unKarma;
	const char *pszTagLine = pMsg->Body().m_szTagLine;
#endif

#if 0
	// If the user has played with this hero before find the record and update it.
	if ( !pUserSession->FindAndModifyStandingsData( unHeroID, bWin ) )
	{
		// The user has not played with this hero before create a new record and populate it.
		if ( !pUserSession->CreateStandingsData( unHeroID, bWin ) )
		{
			*pResponse = k_EGCMsgFailedToCreate;
			return true;
		}
	}
#endif

	*pResponse = k_EGCMsgResponseOK;
	return true;
}
