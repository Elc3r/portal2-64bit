//============ Copyright Valve Corporation, All rights reserved. ==============//
//
// Purpose: 
//
//=============================================================================//
#include "cbase.h"
#include "dota_gc.h"
#include "gcsdk/accountdetails.h"
#include "dota_gcjob_elo_test.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

CEloTest g_EloTest;
CEloTest* EloTest() { return &g_EloTest; }

CEloTest::CEloTest()
{
	m_nCurrentMatch = 0;

	SetDefLessFunc( m_mapPlayers );
	SetDefLessFunc( m_mapMatches );
}

CEloTest::~CEloTest()
{
	for ( unsigned int i = m_mapPlayers.FirstInorder(); m_mapPlayers.IsUtlMap && i != m_mapPlayers.InvalidIndex(); i = m_mapPlayers.NextInorder( i ) )
	{
		delete m_mapPlayers[i];
	}
	m_mapPlayers.RemoveAll();
	for ( unsigned int i = m_mapMatches.FirstInorder(); m_mapMatches.IsUtlMap && i != m_mapMatches.InvalidIndex(); i = m_mapMatches.NextInorder( i ) )
	{
		delete m_mapMatches[i];
	}
	m_mapMatches.RemoveAll();
}

void CEloTest::ResetCurrentMatchNum()
{
	m_nCurrentMatch = m_mapMatches.FirstInorder();
}

void CEloTest::YieldingPrintMatchList()
{
	// print match list
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "MATCH LIST (%d)\n", m_mapMatches.Count() );
	for ( unsigned int i = m_mapMatches.FirstInorder(); m_mapMatches.IsUtlMap && i != m_mapMatches.InvalidIndex(); i = m_mapMatches.NextInorder( i ) )
	{
		CEloTestMatch *pMatch = m_mapMatches[i];

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Match: %u\n", pMatch->unMatchID );
		for ( int t = 0; t < DOTA_GC_TEAMS; t++ )
		{
			for ( int p = 0; p < DOTA_MAX_TEAM; p++ )
			{
				EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "  Team[%d] Player[%d]: %u\n", t, p, pMatch->m_unAccountID[t][p] );
				GJobCur().BYieldIfNeeded();
			}
		}
	}
}

void CEloTest::YieldingPrintPlayerList()
{
	// print player list
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "PLAYER LIST (%d)\n", m_mapPlayers.Count() );
	for ( unsigned int i = m_mapPlayers.FirstInorder(); m_mapPlayers.IsUtlMap && i != m_mapPlayers.InvalidIndex(); i = m_mapPlayers.NextInorder( i ) )
	{
		CEloTestPlayer *pPlayer = m_mapPlayers[i];
		if ( ( pPlayer->m_unWins + pPlayer->m_unLosses ) <= 0 ) 
			continue;

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Player: %u %s W:%u L:%u Rank:%u\n", pPlayer->m_steamID.GetAccountID(), pPlayer->m_szPlayerName, pPlayer->m_unWins, pPlayer->m_unLosses, pPlayer->m_unRank );
		GJobCur().BYieldIfNeeded();
	}
}

bool CEloTest::BYieldingBuildPlayerList()
{	
	for ( unsigned int i = m_mapPlayers.FirstInorder(); m_mapPlayers.IsUtlMap && i != m_mapPlayers.InvalidIndex(); i = m_mapPlayers.NextInorder( i ) )
	{
		delete m_mapPlayers[i];
	}
	m_mapPlayers.RemoveAll();

	CSQLAccess sqlAccess;
	if( !sqlAccess.BYieldingExecute( "CGCJobEloTest::BuildPlayerList",
		"SELECT "
		"AccountID, PersonaName, Wins, Losses, Rank "
		"FROM GameAccountClient"
		) )
	{
		return false;
	}

	uint32 nRecordCount = sqlAccess.GetResultSetRowCount( 0 );

	for ( unsigned int iRecord = 0; iRecord < nRecordCount; iRecord++ )
	{
		CSQLRecord recCurrent = sqlAccess.GetResultRecord( 0, iRecord );
		uint32 unAccountID;
		uint32 unWins;
		uint32 unLosses;
		uint32 unRank;

		DbgVerify( recCurrent.BGetUint32Value( 0, &unAccountID ) );
		DbgVerify( recCurrent.BGetUint32Value( 2, &unWins ) );
		DbgVerify( recCurrent.BGetUint32Value( 3, &unLosses ) );
		DbgVerify( recCurrent.BGetUint32Value( 4, &unRank ) );

		const char *pstrPersonaName;
		DbgVerify( recCurrent.BGetStringValue( 1, &pstrPersonaName ) );		// persona name

		if ( unAccountID == 0 )
			continue;

		// use Steam name for now
		CSteamID steamIDPlayer( unAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		CAccountDetails *pDetails = GGCDOTA()->YieldingGetAccountDetails( steamIDPlayer );
		if ( pDetails )
		{
			pstrPersonaName = pDetails->GetPersonaName();
		}

		CEloTestPlayer *pPlayer = new CEloTestPlayer;
		pPlayer->m_steamID = steamIDPlayer;
		pPlayer->m_unWins = unWins;
		pPlayer->m_unLosses = unLosses;
		pPlayer->m_unRank = DOTA_STARTING_ELO;
		Q_snprintf( pPlayer->m_szPlayerName, sizeof( pPlayer->m_szPlayerName ), "%s", pstrPersonaName );

		m_mapPlayers.Insert( steamIDPlayer.GetAccountID(), pPlayer );

		GJobCur().BYieldIfNeeded();
	}
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "PLAYER LIST (%d)\n", m_mapPlayers.Count() );
	return true;
}

bool CEloTest::BYieldingBuildMatchList()
{
	for ( unsigned int i = m_mapMatches.FirstInorder(); m_mapMatches.IsUtlMap && i != m_mapMatches.InvalidIndex(); i = m_mapMatches.NextInorder( i ) )
	{
		delete m_mapMatches[i];
	}
	m_mapMatches.RemoveAll();

	// Pull out list of matches
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( GGCDOTA()->GetCurrentSeason( false ) );
	
	if( !sqlAccess.BYieldingExecute( "CGCJobEloTest::BuildMatchList",
		"DECLARE @Season int "
		"SET @Season = ? "

		"SELECT Matches.MatchID, WinningTeam, StartTime "
		"FROM Matches "
		"WHERE Matches.Season = @Season "
		"ORDER BY Matches.MatchID DESC"	
		) )
		return false;

	uint32 nRecordCount = sqlAccess.GetResultSetRowCount( 0 );

	for ( unsigned int iRecord = 0; iRecord < nRecordCount; iRecord++ )
	{
		CSQLRecord recCurrent = sqlAccess.GetResultRecord( 0, iRecord );

		// pull data from the record
		CEloTestMatch *pEntry = new CEloTestMatch;

		DbgVerify( recCurrent.BGetUint32Value( 0, &pEntry->unMatchID ) );		
		DbgVerify( recCurrent.BGetBoolValue( 1, &pEntry->bGoodGuysWin ) );
		DbgVerify( recCurrent.BGetUint32Value( 2, &pEntry->unDate ) );

		// get players in the match
		if ( !BYieldingGetPlayersInMatch( pEntry->unMatchID, pEntry->m_unAccountID ) )
			return false;

		m_mapMatches.Insert( pEntry->unMatchID, pEntry );

		GJobCur().BYieldIfNeeded();
	}

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "MATCH LIST (%d)\n", m_mapMatches.Count() );
	return true;
}

bool CEloTest::BYieldingGetPlayersInMatch( uint32 unMatchID, uint32 unAccountIDs[DOTA_GC_TEAMS][DOTA_MAX_TEAM] )
{
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( unMatchID );

	// pull out match data
	if( !sqlAccess.BYieldingExecute( "CGCJobEloTest::GetPlayersInMatch",	
		"DECLARE @MatchID int "
		"SET @MatchID = ? "

		"SELECT "
		"AccountID, PlayerSlot "
		"FROM PlayerMatchHistory "
		"WHERE PlayerMatchHistory.MatchID = @MatchID "
		) )
		return false;

	uint32 nResultSetCount = sqlAccess.GetResultSetCount();
	nResultSetCount;
	uint32 nRecordCount = sqlAccess.GetResultSetRowCount( 0 );

	// Send the response.
	GCSDK::CGCMsg<MsgGCMatchHistory_t> msgResponse( k_EMsgGCMatchHistory );

	for ( int nTeam = 0; nTeam < DOTA_GC_TEAMS; nTeam++ )
	{
		for ( int nPlayer = 0; nPlayer < DOTA_MAX_TEAM; nPlayer++ )
		{
			unAccountIDs[nTeam][nPlayer] = 0;
		}
	}

	int nGoodGuyCount = 0;
	int nBadGuyCount = 0;
	for ( unsigned int iRecord = 0; iRecord < nRecordCount; iRecord++ )
	{
		CSQLRecord recCurrent = sqlAccess.GetResultRecord( 0, iRecord );

		// pull data from the record
		uint32 unAccountID;
		uint8 nPlayerSlot;

		DbgVerify( recCurrent.BGetUint32Value( 0, &unAccountID ) );
		DbgVerify( recCurrent.BGetByteValue( 1, &nPlayerSlot ) );

		int nTeam = ( nPlayerSlot < 128 ) ? 0 : 1;
		int nPlayer = ( nTeam == DOTA_GC_TEAM_GOOD_GUYS ) ? nGoodGuyCount : nBadGuyCount;
		if ( nPlayer >= DOTA_MAX_TEAM )
			continue;

		unAccountIDs[nTeam][nPlayer] = unAccountID;

		if ( nTeam == DOTA_GC_TEAM_GOOD_GUYS )
		{
			nGoodGuyCount++;
		}
		else
		{
			nBadGuyCount++;
		}
		GJobCur().BYieldIfNeeded();
	}
	return true;
}

bool CEloTest::BYldCalculateEloChangeForMatch( MsgGCGameMatchSignOut_t *pMatchSignOut, CEloChangeResult *pEloChangeResult )
{
	CEloTestPlayer *pPlayers[DOTA_GC_TEAMS][DOTA_MAX_TEAM];
	
	for ( int t = 0; t < DOTA_GC_TEAMS; t++ )
	{
		for ( int p = 0; p < DOTA_MAX_TEAM; p++ )
		{
			pPlayers[t][p] = NULL;

			CSteamID steamID( pMatchSignOut->m_unAccountID[t][p] );
			if ( !steamID.IsValid() )
				continue;

			// look up their current rank
			CGCSharedObjectCache *pCache = GGCDOTA()->YieldingFindOrLoadSOCache( steamID );
			if ( !pCache )
			{
				EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "BYldCalculateEloChangeForMatch failed to load SO cache for player %s\n", steamID.Render() );
				continue;
			}

			CDOTAGameAccountClient iSharedObject;
			iSharedObject.Obj().set_account_id( steamID.GetAccountID() );
			CDOTAGameAccountClient *pPlayerSummary = static_cast<CDOTAGameAccountClient*>( pCache->FindSharedObject( iSharedObject ) );
			if ( !pPlayerSummary )
			{
				EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "BYldCalculateEloChangeForMatch failed to find CDOTAGameAccountClient for player %s\n", steamID.Render() );
				continue;
			}

			pPlayers[t][p] = new CEloTestPlayer();
			pPlayers[t][p]->m_steamID = pMatchSignOut->m_unAccountID[t][p];
			pPlayers[t][p]->m_unWins = pPlayerSummary->GetWins();
			pPlayers[t][p]->m_unLosses = pPlayerSummary->GetLosses();
			pPlayers[t][p]->m_unRank = pPlayerSummary->GetRank();
			pPlayers[t][p]->m_szPlayerName[0] = '\0';		// not doing debug output for incremental Elo update. Don't incur the cost of a persona name lookup.
		}
	}

	bool bResult = BCalculateEloChangeForMatch( pPlayers, pEloChangeResult, pMatchSignOut->m_bGoodGuysWin ? DOTA_GC_TEAM_GOOD_GUYS : DOTA_GC_TEAM_BAD_GUYS, ELO_DEBUG_NONE );

	for ( int t = 0; t < DOTA_GC_TEAMS; t++ )
	{
		for ( int p = 0; p < DOTA_MAX_TEAM; p++ )
		{
			if ( pPlayers[t][p] )
			{
				delete pPlayers[t][p];
			}
		}
	}

	return bResult;
}

bool CEloTest::BCalculateEloChangeForMatch( CEloTestPlayer *pPlayers[DOTA_GC_TEAMS][DOTA_MAX_TEAM], CEloChangeResult *pEloChangeResult, int unWinningTeam, EloDebugFlags nDebugFlags )
{
	int nAverageRank[DOTA_GC_TEAMS] = { 0, 0 };
	int nPlayers[DOTA_GC_TEAMS] = { 0, 0 };
	float flWinChance[DOTA_GC_TEAMS] = { 0.0f, 0.0f };
	bool bSuccess = true;
	CUtlVector<CUtlString> vecDebugText;
	bool bBuildDebugText = ( nDebugFlags & ( ELO_DEBUG_EMIT_INFO | ELO_DEBUG_EMAIL ) ) != 0;

	for ( int t = 0; t < DOTA_GC_TEAMS; t++ )
	{
		for ( int p = 0; p < DOTA_MAX_TEAM; p++ )
		{
			pEloChangeResult->m_nPreviousRank[t][p] = 0;
			pEloChangeResult->m_nRankChange[t][p] = 0;

			if ( !pPlayers[t][p] )
				continue;

			pEloChangeResult->m_nPreviousRank[t][p] = pPlayers[t][p]->m_unRank;
			nAverageRank[t] += (int) pPlayers[t][p]->m_unRank;
			nPlayers[t]++;

			if ( bBuildDebugText ) { vecDebugText.AddToTail( CUtlString( CFmtStr( "  Player[%d][%d]: %u %s\n", p, t, pPlayers[t][p]->m_unRank, pPlayers[t][p]->m_steamID.Render() ) ) ); }
		}

		if ( bBuildDebugText ) { vecDebugText.AddToTail( CUtlString( CFmtStr( "  count:%d total:%d\n", nPlayers[t], nAverageRank[t] ) ) ); }

		if ( nPlayers[t] > 0 )
		{
			nAverageRank[t] /= nPlayers[t];
		}
	}

	if ( nPlayers[DOTA_GC_TEAM_GOOD_GUYS] == nPlayers[DOTA_GC_TEAM_BAD_GUYS] )
	{
		// TODO: if players are partied, boost the average rank a bit (requires party number stored in match history - since parties are transient, this can just be a byte for the xth party in the game)

		flWinChance[DOTA_GC_TEAM_GOOD_GUYS] = 1.0f / ( 1.0f + pow( 10.0f, (float) ( nAverageRank[DOTA_GC_TEAM_BAD_GUYS]  - nAverageRank[DOTA_GC_TEAM_GOOD_GUYS] ) / 400.0f ) );
		flWinChance[DOTA_GC_TEAM_BAD_GUYS]  = 1.0f / ( 1.0f + pow( 10.0f, (float) ( nAverageRank[DOTA_GC_TEAM_GOOD_GUYS] - nAverageRank[DOTA_GC_TEAM_BAD_GUYS] ) / 400.0f ) );

		if ( bBuildDebugText )
		{
			vecDebugText.AddToTail( CUtlString( CFmtStr( "  Average team ranks: %d %d\n", nAverageRank[0], nAverageRank[1] ) ) );
			vecDebugText.AddToTail( CUtlString( CFmtStr( "  Win chance: %f %f\n", flWinChance[0], flWinChance[1] ) ) );	
		}

		const float flK = 32.0f;

		// update rank of each player
		for ( int t = 0; t < DOTA_GC_TEAMS; t++ )
		{
			bool bWinningTeam = ( unWinningTeam == t );
			int nEnemyTeam = ( t == DOTA_GC_TEAM_GOOD_GUYS ) ? DOTA_GC_TEAM_BAD_GUYS : DOTA_GC_TEAM_GOOD_GUYS;
			for ( int p = 0; p < DOTA_MAX_TEAM; p++ )
			{
				if ( !pPlayers[t][p] )
					continue;

				if ( nAverageRank[nEnemyTeam] == 0 )
					continue;

				pEloChangeResult->m_nRankChange[t][p] = bWinningTeam ?
					flK * ( 1.0f - flWinChance[t] )
					: flK * ( 0.0f - flWinChance[t] );

				if ( bBuildDebugText )
				{
					CEloTestPlayer *pPlayer = pPlayers[t][p];
					vecDebugText.AddToTail( CUtlString( CFmtStr( " Player[%d][%s][%d]: Rank %d -> %d %s\n", t, bWinningTeam ? "Winner" : "Loser", p, pPlayer->m_unRank, pPlayer->m_unRank + pEloChangeResult->m_nRankChange[t][p], pPlayer->m_steamID.Render() ) ) );
				}
			}
		}
	}
	else
	{
		if ( bBuildDebugText )
		{
			vecDebugText.AddToTail( CUtlString( CFmtStr( "   Skipping match as teams don't have even number of players\n" ) ) );
		}

		bSuccess = false;
	}

	if ( nDebugFlags & ELO_DEBUG_EMIT_INFO )
	{
		for ( int i = 0; i < vecDebugText.Count(); i++ )
		{
			EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, vecDebugText[i].Get() );
		}
	}
	if ( nDebugFlags & ELO_DEBUG_EMAIL )
	{
		GGCDOTA()->PostAlert( k_EAlertTypeReport, false, "BCalculateEloChangeForMatch", &vecDebugText );
	}
	
	return bSuccess;
}

bool CEloTest::ProcessMatch( bool bVerbose )
{
	if ( m_nCurrentMatch == m_mapMatches.InvalidIndex() )
	{
		if ( bVerbose )
		{
			EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "No more matches to process\n" );
		}
		return false;
	}

	CEloTestMatch *pMatch = m_mapMatches[m_nCurrentMatch];

	if ( bVerbose ) { EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "  Match: %u  Good guys win = %d\n", pMatch->unMatchID, pMatch->bGoodGuysWin ); }

	// build array of CEloTestPlayers for this match
	CEloTestPlayer *pPlayers[DOTA_GC_TEAMS][DOTA_MAX_TEAM];
	for ( int t = 0; t < DOTA_GC_TEAMS; t++ )
	{
		for ( int p = 0; p < DOTA_MAX_TEAM; p++ )
		{
			pPlayers[t][p] = NULL;
			if ( pMatch->m_unAccountID[t][p] == 0 )
				continue;

			// look up the corresponding CEloTestPlayers in our map
			unsigned int nPlayerIndex = m_mapPlayers.Find( pMatch->m_unAccountID[t][p] );
			if ( nPlayerIndex == m_mapPlayers.InvalidIndex() )
				continue;

			pPlayers[t][p] = m_mapPlayers[nPlayerIndex];
		}
	}

	// calculate the Elo change
	CEloChangeResult EloChangeResult;
	if ( BCalculateEloChangeForMatch( pPlayers, &EloChangeResult, pMatch->bGoodGuysWin ? DOTA_GC_TEAM_GOOD_GUYS : DOTA_GC_TEAM_BAD_GUYS, bVerbose ? ELO_DEBUG_EMIT_INFO : ELO_DEBUG_NONE ) )
	{
		// apply the Elo change to our CEloTestPlayers
		for ( int t = 0; t < DOTA_GC_TEAMS; t++ )
		{
			for ( int p = 0; p < DOTA_MAX_TEAM; p++ )
			{
				if ( pPlayers[t][p] )
				{
					pPlayers[t][p]->m_unRank += EloChangeResult.m_nRankChange[t][p];
				}
			}
		}
	}

	// advance to the next match
	m_nCurrentMatch = m_mapMatches.NextInorder( m_nCurrentMatch );
	return true;
}

void CEloTest::YieldingStoreRanks()
{
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "EloTest" );

	// print player list
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "STORING PLAYER RANKS (%d)\n", m_mapPlayers.Count() );
	for ( unsigned int i = m_mapPlayers.FirstInorder(); m_mapPlayers.IsUtlMap && i != m_mapPlayers.InvalidIndex(); i = m_mapPlayers.NextInorder( i ) )
	{
		CEloTestPlayer *pPlayer = m_mapPlayers[i];
		if ( ( pPlayer->m_unWins + pPlayer->m_unLosses ) <= 0 ) 
			continue;

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Player: %u %s W:%u L:%u Rank:%u\n", pPlayer->m_steamID.GetAccountID(), pPlayer->m_szPlayerName, pPlayer->m_unWins, pPlayer->m_unLosses, pPlayer->m_unRank );

		CGCSharedObjectCache *pCache = GGCDOTA()->YieldingFindOrLoadSOCache( pPlayer->m_steamID );
		if ( !pCache )
		{
			EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "   Failed to load SO cache for player\n" );
			continue;
		}

		CDOTAGameAccountClient iSharedObject;
		iSharedObject.Obj().set_account_id( pPlayer->m_steamID.GetAccountID() );
		CDOTAGameAccountClient *pPlayerSummary = static_cast<CDOTAGameAccountClient*>( pCache->FindSharedObject( iSharedObject ) );
		if ( !pPlayerSummary )
		{
			EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "   Failed to get CDOTAGameAccountClient cache for player\n" );
			continue;
		}
		
		// Update in the persona data.
		pPlayerSummary->SetRank( pPlayer->m_unRank );
		pCache->DirtyObjectField( pPlayerSummary, CSchGameAccountClient::k_iField_unRank );

		// Add the change to the transaction.
		CSchGameAccountClient schGameAccountClient;
		pPlayerSummary->WriteToRecord( &schGameAccountClient );
		CColumnSet csPK( schGameAccountClient.GetPSchema()->GetRecordInfo() );
		csPK.MakePrimaryKey();
		CColumnSet csChangedFields = CSET_1_COL( CSchGameAccountClient, k_iField_unRank );

		if(	!sqlAccess.BYieldingUpdateRecord( schGameAccountClient, csPK, csChangedFields ) )
		{
			EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "   Failed to get add write to transaction\n" );
		}

		GJobCur().BYieldIfNeeded();
	}

	if ( !sqlAccess.BCommitTransaction() )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Failed to commit elo test transaction\n" );
	}
}

//=============================================================================
//
// Job - Test one match of elo ratings
//

class CGCJobEloTestStep : public CGCDOTAJob
{
public:

	CGCJobEloTestStep( CGCDOTA *pGC, int nSteps, bool bVerbose );
	bool BYieldingRunGCJob();

private:
	int m_nSteps;
	bool m_bVerbose;
};

CGCJobEloTestStep::CGCJobEloTestStep( CGCDOTA *pGC, int nSteps, bool bVerbose ) : CGCDOTAJob( pGC ), m_nSteps( nSteps ), m_bVerbose( bVerbose ) { }

bool CGCJobEloTestStep::BYieldingRunGCJob()
{
	if ( m_nSteps == -1 )
	{
		// run all steps until match history is depleted
		while ( EloTest()->ProcessMatch( m_bVerbose ) )
		{
			BYieldIfNeeded();
		}
	}
	else
	{
		for ( int i = 0; i < m_nSteps; i++ )
		{
			if ( !EloTest()->ProcessMatch( m_bVerbose ) )
				break;

			BYieldIfNeeded();
		}
	}
	return true;
}

//=============================================================================
//
// Job - Init test elo ratings
//

class CGCJobEloTestInit : public CGCDOTAJob
{
public:

	CGCJobEloTestInit( CGCDOTA *pGC ) : CGCDOTAJob( pGC ) { }
	bool BYieldingRunGCJob()
	{
		EloTest()->BYieldingBuildPlayerList();

		EloTest()->BYieldingBuildMatchList();

		EloTest()->ResetCurrentMatchNum();
		return true;
	}
};

/// -----

class CGCJobEloTestStoreRanks : public CGCDOTAJob
{
public:

	CGCJobEloTestStoreRanks( CGCDOTA *pGC ) : CGCDOTAJob( pGC ) { }
	virtual bool BYieldingRunGCJob()
	{
		EloTest()->YieldingStoreRanks();
		return true;
	}
};

/// -----

class CGCJobEloTestListPlayers : public CGCDOTAJob
{
public:

	CGCJobEloTestListPlayers( CGCDOTA *pGC ) : CGCDOTAJob( pGC ) { }
	virtual bool BYieldingRunGCJob()
	{
		EloTest()->YieldingPrintPlayerList();
		return true;
	}
};

class CGCJobEloTestListMatches : public CGCDOTAJob
{
public:

	CGCJobEloTestListMatches( CGCDOTA *pGC ) : CGCDOTAJob( pGC ) { }
	virtual bool BYieldingRunGCJob()
	{
		EloTest()->YieldingPrintMatchList();
		return true;
	}
};
// ------------------------------------------

GC_CON_COMMAND( elo_test_init, "Sets up matchmaking Elo test over Dota match history" )
{
	CGCJobEloTestInit *pJob = new CGCJobEloTestInit( GGCDOTA() );
	pJob->StartJob( NULL );
}

GC_CON_COMMAND( elo_test_step, "Does Elo calculations over one match of match history" )
{
	CGCJobEloTestStep *pJob = new CGCJobEloTestStep( GGCDOTA(), 1, true );
	pJob->StartJob( NULL );
}

GC_CON_COMMAND( elo_test_all, "Runs Elo calculations over all matches" )
{
	CGCJobEloTestStep *pJob = new CGCJobEloTestStep( GGCDOTA(), -1, true );
	pJob->StartJob( NULL );
}

GC_CON_COMMAND( elo_test_store, "Stores calculated ranks in the databse" )
{
	CGCJobEloTestStoreRanks *pJob = new CGCJobEloTestStoreRanks( GGCDOTA() );
	pJob->StartJob( NULL );
}

GC_CON_COMMAND( elo_list_players, "Lists all players in the Elo test" )
{
	CGCJobEloTestListPlayers *pJob = new CGCJobEloTestListPlayers( GGCDOTA() );
	pJob->StartJob( NULL );
}

GC_CON_COMMAND( elo_list_matches, "Lists all matches in the Elo test" )
{
	CGCJobEloTestListMatches *pJob = new CGCJobEloTestListMatches( GGCDOTA() );
	pJob->StartJob( NULL );
}

