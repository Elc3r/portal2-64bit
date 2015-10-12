//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Web API handlers for the TF item data
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "dota_gc.h"
#include "rtime.h"

#include "gcsdk/string_misc.h"
#include "gcsdk/accountdetails.h"

#include "tier1/netadr.h"

using namespace GCSDK;

// -----------------------------------------------------------------------------
// Purpose: Returns persona details for the specified user
// -----------------------------------------------------------------------------
class CJobWG_DOTAGetPersonaDetails : public CGCWGDOTAJob
{
public:
	CJobWG_DOTAGetPersonaDetails( CGCDOTA *pGC ) : CGCWGDOTAJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_DOTAGetPersonaDetails::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSteamID steamIDPlayer( pkvRequest->GetInt( "accountID" ), GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	if( !steamIDPlayer.IsValid() )
	{
		CGCWGJobMgr::SetErrorMessage( pkvResponse, "DOTAGetPersonaDetails: Invalid account ID", k_EResultFail );
		return false;
	}

	if( !steamIDPlayer.BIndividualAccount())
	{
		CGCWGJobMgr::SetErrorMessage( pkvResponse, "DOTAGetPersonaDetails: SteamID parameter was not an individual account", k_EResultFail );
		return false;
	}

	uint32 unAccountID = steamIDPlayer.GetAccountID();

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( unAccountID );
	if( !sqlAccess.BYieldingExecute( "CJobWG_DOTAGetPersonaDetails::BYieldingHandleGetPersonaDetailsV001",
		"DECLARE @AccountID int "
		"SET @AccountID = ? "

		"SELECT "
		"PersonaName, Wins, Losses, Rank, Karma, Avatar, "
		"AchievementShowcase0, AchievementShowcase1, AchievementShowcase2, TagLine "
		"FROM GameAccountClient "
		"WHERE AccountID = @AccountID "
		) )
	{
		CGCWGJobMgr::SetErrorMessage( pkvResponse, "DOTAGetPersonaDetails: Failed to get persona details from database", k_EResultFail );
		return false;
	}

	CSQLRecord recCurrent = sqlAccess.GetResultRecord( 0, 0 );

	uint16 unSelectedAvatar;
	uint32 unWins;
	uint32 unLosses;
	uint16 unShowcaseAchievements[3];
	uint32 unKarma;
	uint8 unMostPlayedHeroIDs[3];
	uint16 unMostPlayedHeroWins[3];
	uint16 unMostPlayedHeroLosses[3];

	DbgVerify( recCurrent.BGetUint32Value( 1, &unWins ) );
	DbgVerify( recCurrent.BGetUint32Value( 2, &unLosses ) );
	//DbgVerify( recCurrent.BGetUint32Value( 3, &msgResponse.Body().m_unRank ) );
	DbgVerify( recCurrent.BGetUint32Value( 4, &unKarma ) );
	DbgVerify( recCurrent.BGetUint16Value( 5, &unSelectedAvatar ) );
	DbgVerify( recCurrent.BGetUint16Value( 6, &unShowcaseAchievements[0] ) );
	DbgVerify( recCurrent.BGetUint16Value( 7, &unShowcaseAchievements[1] ) );
	DbgVerify( recCurrent.BGetUint16Value( 8, &unShowcaseAchievements[2] ) );

	const char *pstrPersonaName;
	DbgVerify( recCurrent.BGetStringValue( 0, &pstrPersonaName ) );		// persona name
	// use Steam name for now
	CAccountDetails *pDetails = GGCDOTA()->YieldingGetAccountDetails( steamIDPlayer );
	if ( pDetails )
	{
		pstrPersonaName = pDetails->GetPersonaName();
	}

	const char *pstrTagline;
	DbgVerify( recCurrent.BGetStringValue( 9, &pstrTagline ) );		// tagline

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
	{
		CGCWGJobMgr::SetErrorMessage( pkvResponse, "DOTAGetPersonaDetails: Failed to get most played heroes details from database", k_EResultFail );
		return false;
	}

	for ( int i = 0; i < 3; i++ )
	{
		unMostPlayedHeroIDs[i] = 0;
		unMostPlayedHeroWins[i] = 0;
		unMostPlayedHeroLosses[i] = 0;
	}
	uint32 nRecordCount = sqlAccess.GetResultSetRowCount( 0 );
	nRecordCount = MIN( nRecordCount, 3 );
	for ( unsigned int iRecord = 0; iRecord < nRecordCount; iRecord++ )
	{
		recCurrent = sqlAccess.GetResultRecord( 0, iRecord );
		DbgVerify( recCurrent.BGetByteValue( 0, &unMostPlayedHeroIDs[iRecord] ) );
		DbgVerify( recCurrent.BGetUint16Value( 1, &unMostPlayedHeroWins[iRecord] ) );
		DbgVerify( recCurrent.BGetUint16Value( 2, &unMostPlayedHeroLosses[iRecord] ) );
	}

	int nID;
	int nBit;
	const char *szAchievementName0 = "NONE";
	const char *szAchievementName1 = "NONE";
	const char *szAchievementName2 = "NONE";
	if ( unShowcaseAchievements[0] > 0 )
	{
		nID = ( unShowcaseAchievements[0] - 1 ) / 32 + 1;
		nBit = ( unShowcaseAchievements[0] - 1 ) % 32;
		szAchievementName0 = GGCDOTA()->GetStatsSchema( GGCDOTA()->GetAppID() )->PchAchievementName( nID, nBit );
	}
	if ( unShowcaseAchievements[1] > 0 )
	{
		nID = ( unShowcaseAchievements[1] - 1 ) / 32 + 1;
		nBit = ( unShowcaseAchievements[1] - 1 ) % 32;
		szAchievementName1 = GGCDOTA()->GetStatsSchema( GGCDOTA()->GetAppID() )->PchAchievementName( nID, nBit );
	}
	if ( unShowcaseAchievements[2] > 0 )
	{
		nID = ( unShowcaseAchievements[2] - 1 ) / 32 + 1;
		nBit = ( unShowcaseAchievements[2] - 1 ) % 32;
		szAchievementName2 = GGCDOTA()->GetStatsSchema( GGCDOTA()->GetAppID() )->PchAchievementName( nID, nBit );
	}

	pkvResponse->SetString( "PersonaName", pstrPersonaName );
	pkvResponse->SetString( "TagLine", pstrTagline );
	pkvResponse->SetInt( "AccountID", unAccountID );
	pkvResponse->SetInt( "SelectedAvatar", unSelectedAvatar );
	pkvResponse->SetInt( "Wins", unWins );
	pkvResponse->SetInt( "Losses", unLosses );
	pkvResponse->SetString( "ShowcaseAchievement0", szAchievementName0 );
	pkvResponse->SetString( "ShowcaseAchievement1", szAchievementName1 );
	pkvResponse->SetString( "ShowcaseAchievement2", szAchievementName2 );
	pkvResponse->SetInt( "unKarma", unKarma );
	pkvResponse->SetInt( "MostPlayedHeroID0", unMostPlayedHeroIDs[0] );
	pkvResponse->SetInt( "MostPlayedHeroID1", unMostPlayedHeroIDs[1] );
	pkvResponse->SetInt( "MostPlayedHeroID2", unMostPlayedHeroIDs[2] );
	pkvResponse->SetInt( "MostPlayedHeroWins0", unMostPlayedHeroWins[0] );
	pkvResponse->SetInt( "MostPlayedHeroWins1", unMostPlayedHeroWins[1] );
	pkvResponse->SetInt( "MostPlayedHeroWins2", unMostPlayedHeroWins[2] );
	pkvResponse->SetInt( "MostPlayedHeroLosses0", unMostPlayedHeroLosses[0] );
	pkvResponse->SetInt( "MostPlayedHeroLosses1", unMostPlayedHeroLosses[1] );
	pkvResponse->SetInt( "MostPlayedHeroLosses2", unMostPlayedHeroLosses[2] );

	return NULL;
}

DECLARE_GCWG_JOB( CGCDOTA, CJobWG_DOTAGetPersonaDetails, "DOTAGetPersonaDetails", k_EGCWebApiPriv_None )
	REQUIRED_GCWG_PARAM( "accountID", "The account ID of the user to find persona data for" )
END_DECLARE_GCWG_JOB( CJobWG_DOTAGetPersonaDetails );


// -----------------------------------------------------------------------------
// Purpose: Returns a page of players
// -----------------------------------------------------------------------------
class CJobWG_DOTAGetPlayerList : public CGCWGDOTAJob
{
public:
	CJobWG_DOTAGetPlayerList( CGCDOTA *pGC ) : CGCWGDOTAJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_DOTAGetPlayerList::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	int nPage = pkvRequest->GetInt( "Page", 0 );
	int nPageSize = 300;
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( nPage );
	sqlAccess.AddBindParam( nPageSize );
	if( !sqlAccess.BYieldingExecute( "CJobWG_DOTAGetPlayerList::BYieldingHandleGetPlayerListV001",
		"DECLARE @Page int "
		"SET @Page = ? "
		"DECLARE @PageSize int "
		"SET @PageSize = ? "

		"SELECT GameAccountClient.AccountID, GameAccountClient.PersonaName, GameAccountClient.Wins, GameAccountClient.Losses, GameAccountClient.Rank, GameAccountClient.Karma, GameAccountClient.Avatar "
		"FROM "
		"( "
		"SELECT ROW_NUMBER() OVER ( ORDER BY AccountID DESC ) AS RowNum, AccountID "
		"FROM GameAccountClient "
		") PagingTable "
		"INNER JOIN GameAccountClient "
		"ON PagingTable.AccountID = GameAccountClient.AccountID "
		"WHERE RowNum > @Page * @PageSize AND RowNum <= ( @Page + 1 ) * @PageSize "
		) )
	{
		CGCWGJobMgr::SetErrorMessage( pkvResponse, "DOTAGetPlayerList: Failed to get player list from database", k_EResultFail );
		return false;
	}

	uint32 nRecordCount = sqlAccess.GetResultSetRowCount( 0 );
	for ( uint32 iRecord = 0; iRecord < nRecordCount; ++iRecord )
	{
		CSQLRecord recCurrent = sqlAccess.GetResultRecord( 0, iRecord );

		uint32 unAccountID;
		uint16 unSelectedAvatar;
		uint32 unWins;
		uint32 unLosses;
		uint32 unRank;
		uint32 unKarma;

		DbgVerify( recCurrent.BGetUint32Value( 0, &unAccountID ) );
		CSteamID steamIDPlayer( unAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );

		DbgVerify( recCurrent.BGetUint32Value( 2, &unWins ) );
		DbgVerify( recCurrent.BGetUint32Value( 3, &unLosses ) );
		DbgVerify( recCurrent.BGetUint32Value( 4, &unRank ) );
		DbgVerify( recCurrent.BGetUint32Value( 5, &unKarma ) );
		DbgVerify( recCurrent.BGetUint16Value( 6, &unSelectedAvatar ) );

		const char *pstrPersonaName;
		DbgVerify( recCurrent.BGetStringValue( 1, &pstrPersonaName ) );		// persona name
		// use Steam name for now
		if ( steamIDPlayer.IsValid() )
		{
			CAccountDetails *pDetails = GGCDOTA()->YieldingGetAccountDetails( steamIDPlayer );
			if ( pDetails )
			{
				pstrPersonaName = pDetails->GetPersonaName();
			}
		}

		char szBuffer[128];
		Q_snprintf( szBuffer, sizeof( szBuffer ), "%u", unAccountID );
		KeyValues *pkvPlayer = new KeyValues( szBuffer );

		pkvPlayer->SetString( "PersonaName", pstrPersonaName );
		pkvPlayer->SetInt( "AccountID", unAccountID );
		pkvPlayer->SetInt( "SelectedAvatar", unSelectedAvatar );
		pkvPlayer->SetInt( "Wins", unWins );
		pkvPlayer->SetInt( "Losses", unLosses );
		pkvPlayer->SetInt( "Karma", unKarma );
		pkvPlayer->SetInt( "Rank", unRank );

		pkvResponse->AddSubKey( pkvPlayer );
	}

	return NULL;
}

DECLARE_GCWG_JOB( CGCDOTA, CJobWG_DOTAGetPlayerList, "DOTAGetPlayerList", k_EGCWebApiPriv_None )
	REQUIRED_GCWG_PARAM( "Page", "Which page of players to return" )
END_DECLARE_GCWG_JOB( CJobWG_DOTAGetPlayerList );