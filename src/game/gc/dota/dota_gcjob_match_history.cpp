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



//-----------------------------------------------------------------------------
// Purpose: Sends user back the requested list of previous games
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobRequestMatchHistoryList : public CGCDOTAJob
{
public:
	CGCJobRequestMatchHistoryList( CGCDOTA *pGC ) : CGCDOTAJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobRequestMatchHistoryList::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCRequestMatchHistoryList_t> msg( pNetPacket );

	CSteamID steamID( msg.Body().m_unSteamID );
	uint32 unAccountID = steamID.GetAccountID();

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( unAccountID );
	if( !sqlAccess.BYieldingExecute( "CGCJobRequestMatchHistoryList::BYieldingRunJobFromMsg",
		"DECLARE @AccountID int "
		"SET @AccountID = ? "

		"SELECT TOP 10 "
		"PlayerMatchHistory.MatchID, WinningTeam, StartTime, "
		"HeroID, PlayerSlot, Item0, Item1, Item2, Item3, Item4, Item5, Kills, Deaths, Assists "
		"FROM PlayerMatchHistory "
		"INNER JOIN Matches "
		"ON Matches.MatchID = PlayerMatchHistory.MatchID "
		"WHERE PlayerMatchHistory.AccountID = @AccountID "
		"ORDER BY PlayerMatchHistory.MatchID DESC"	
		) )
		return false;		// TODO: send an empty reply here too

	uint32 nRecordCount = sqlAccess.GetResultSetRowCount( 0 );

	// Send the response.
	GCSDK::CGCMsg<MsgGCMatchHistoryList_t> msgResponse( k_EMsgGCMatchHistoryList );
	msgResponse.Body().m_unNumMatches = nRecordCount;

	for ( unsigned int iRecord = 0; iRecord < nRecordCount; iRecord++ )
	{
		CSQLRecord recCurrent = sqlAccess.GetResultRecord( 0, iRecord );

		// pull data from the record
		uint32 unMatchID;
		uint32 unDate;
		uint8 unHeroID;
		uint8 nPlayerSlot;
		bool bGoodGuysWin;
		uint8 unItems[DOTA_GC_HISTORY_NUM_ITEMS];
		uint8 unKills;
		uint8 unDeaths;
		uint8 unAssists;

		DbgVerify( recCurrent.BGetUint32Value( 0, &unMatchID ) );		
		DbgVerify( recCurrent.BGetBoolValue( 1, &bGoodGuysWin ) );
		DbgVerify( recCurrent.BGetUint32Value( 2, &unDate ) );

		DbgVerify( recCurrent.BGetByteValue( 3, &unHeroID ) );
		DbgVerify( recCurrent.BGetByteValue( 4, &nPlayerSlot ) );

		for ( int iItem = 0; iItem < DOTA_GC_HISTORY_NUM_ITEMS ; iItem++ )
		{
			DbgVerify( recCurrent.BGetByteValue( 5 + iItem, &unItems[iItem] ) );
		}
		DbgVerify( recCurrent.BGetByteValue( 11, &unKills ) );
		DbgVerify( recCurrent.BGetByteValue( 12, &unDeaths ) );
		DbgVerify( recCurrent.BGetByteValue( 13, &unAssists ) );

		// put into the response
		msgResponse.AddUintData( unMatchID );
		bool bGoodGuy = ( nPlayerSlot < 128 );
		msgResponse.AddBoolData( ( bGoodGuysWin && bGoodGuy ) || ( !bGoodGuysWin && !bGoodGuy ) );
		msgResponse.AddUintData( unDate );

		msgResponse.AddUint8Data( unHeroID );		
		for ( int k = 0; k < DOTA_GC_HISTORY_NUM_ITEMS; k++ )
		{
			msgResponse.AddUint8Data( unItems[k] );
		}
		msgResponse.AddUint8Data( unKills );
		msgResponse.AddUint8Data( unDeaths );
		msgResponse.AddUint8Data( unAssists );
	}

	GGCDOTA()->BReplyToMessage( msgResponse, msg );

	return true;
}

GC_REG_JOB( CGCDOTA, CGCJobRequestMatchHistoryList, "CGCJobRequestMatchHistoryList", k_EMsgGCRequestMatchHistoryList, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Sends user back details about a particular game
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobRequestMatchHistory : public CGCDOTAJob
{
public:
	CGCJobRequestMatchHistory( CGCDOTA *pGC ) : CGCDOTAJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobRequestMatchHistory::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCRequestMatchHistory_t> msg( pNetPacket );

	CSteamID steamID( msg.Hdr().m_ulSteamID );

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( msg.Body().m_unMatchID );

	// pull out match data
	if( !sqlAccess.BYieldingExecute( "CGCJobRequestMatchHistoryList::BYieldingRunJobFromMsg",	
		"DECLARE @MatchID int "
		"SET @MatchID = ? "

		"SELECT "
		"PlayerMatchHistory.MatchID, WinningTeam, StartTime, Duration, "
		"AccountID, HeroID, PlayerSlot, Item0, Item1, Item2, Item3, Item4, Item5, Level, Gold, Kills, Deaths, Assists, Leaver, LastHits, Denies, GoldPerMin, XPPerMin "
		"FROM PlayerMatchHistory "
		"INNER JOIN Matches "
		"ON Matches.MatchID = PlayerMatchHistory.MatchID "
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
			msgResponse.Body().m_unAccountID[nTeam][nPlayer] = 0;
		}
	}

	int nGoodGuyCount = 0;
	int nBadGuyCount = 0;
	for ( unsigned int iRecord = 0; iRecord < nRecordCount; iRecord++ )
	{
		CSQLRecord recCurrent = sqlAccess.GetResultRecord( 0, iRecord );

		// pull data from the record
		uint32 unMatchID;
		uint32 unDate;
		uint16 unDuration;
		uint32 unAccountID;
		uint8 unHeroID;
		uint8 nPlayerSlot;
		bool bGoodGuysWin;
		uint8 unItems[DOTA_GC_HISTORY_NUM_ITEMS];
		uint8 unLevel;
		uint16 unGold;
		uint8 unKills;
		uint8 unDeaths;
		uint8 unAssists;
		uint8 unLeaverStatus;
		uint16 unLastHits;
		uint16 unDenies;
		uint16 unGoldPerMin;
		uint16 unXPPerMin;

		DbgVerify( recCurrent.BGetUint32Value( 0, &unMatchID ) );		
		DbgVerify( recCurrent.BGetBoolValue( 1, &bGoodGuysWin ) );
		DbgVerify( recCurrent.BGetUint32Value( 2, &unDate ) );
		DbgVerify( recCurrent.BGetUint16Value( 3, &unDuration ) );

		DbgVerify( recCurrent.BGetUint32Value( 4, &unAccountID ) );
		DbgVerify( recCurrent.BGetByteValue( 5, &unHeroID ) );
		DbgVerify( recCurrent.BGetByteValue( 6, &nPlayerSlot ) );

		for ( int iItem = 0; iItem < DOTA_GC_HISTORY_NUM_ITEMS ; iItem++ )
		{
			DbgVerify( recCurrent.BGetByteValue( 7 + iItem, &unItems[iItem] ) );
		}
		DbgVerify( recCurrent.BGetByteValue( 13, &unLevel ) );
		DbgVerify( recCurrent.BGetUint16Value( 14, &unGold ) );
		DbgVerify( recCurrent.BGetByteValue( 15, &unKills ) );
		DbgVerify( recCurrent.BGetByteValue( 16, &unDeaths ) );
		DbgVerify( recCurrent.BGetByteValue( 17, &unAssists ) );
		DbgVerify( recCurrent.BGetByteValue( 18, &unLeaverStatus ) );
		DbgVerify( recCurrent.BGetUint16Value( 19, &unLastHits ) );
		DbgVerify( recCurrent.BGetUint16Value( 20, &unDenies ) );
		DbgVerify( recCurrent.BGetUint16Value( 21, &unGoldPerMin ) );
		DbgVerify( recCurrent.BGetUint16Value( 22, &unXPPerMin ) );

		// put into the response
		msgResponse.Body().m_unMatchID = msg.Body().m_unMatchID;
		msgResponse.Body().m_unDuration = unDuration;
		msgResponse.Body().m_bGoodGuysWin = bGoodGuysWin;
		msgResponse.Body().m_unDate = unDate;

		int nTeam = ( nPlayerSlot < 128 ) ? 0 : 1;
		int nPlayer = ( nTeam == DOTA_GC_TEAM_GOOD_GUYS ) ? nGoodGuyCount : nBadGuyCount;
		if ( nPlayer >= DOTA_MAX_TEAM )
			continue;

		CSteamID steamID( unAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		msgResponse.Body().m_unAccountID[nTeam][nPlayer] = steamID.ConvertToUint64();
		msgResponse.Body().m_unHeroID[nTeam][nPlayer] = unHeroID;
		msgResponse.Body().m_unPlayerSlot[nTeam][nPlayer] = nPlayerSlot;
		for ( int item = 0; item < DOTA_GC_HISTORY_NUM_ITEMS; item++ )
		{
			msgResponse.Body().m_unItems[nTeam][nPlayer][item] = unItems[item];
		}
		msgResponse.Body().m_unLevel[nTeam][nPlayer] = unLevel;
		msgResponse.Body().m_unGold[nTeam][nPlayer] = unGold;
		msgResponse.Body().m_unKills[nTeam][nPlayer] = unKills;
		msgResponse.Body().m_unDeaths[nTeam][nPlayer] = unDeaths;
		msgResponse.Body().m_unAssists[nTeam][nPlayer] = unAssists;
		msgResponse.Body().m_unLeaverStatus[nTeam][nPlayer] = unLeaverStatus;
		msgResponse.Body().m_unLastHits[nTeam][nPlayer] = unLastHits;
		msgResponse.Body().m_unDenies[nTeam][nPlayer] = unDenies;
		msgResponse.Body().m_unGoldPerMin[nTeam][nPlayer] = unGoldPerMin;
		msgResponse.Body().m_unXPPerMin[nTeam][nPlayer] = unXPPerMin;

		if ( nTeam == DOTA_GC_TEAM_GOOD_GUYS )
		{
			nGoodGuyCount++;
		}
		else
		{
			nBadGuyCount++;
		}
	}

	// append player names in order
	for ( int nTeam = 0; nTeam < DOTA_GC_TEAMS; nTeam++ )
	{
		for ( int nPlayer = 0; nPlayer < DOTA_MAX_TEAM; nPlayer++ )
		{
			bool bWroteName = false;
			uint64 id = msgResponse.Body().m_unAccountID[nTeam][nPlayer];
			id;
			if ( msgResponse.Body().m_unAccountID[nTeam][nPlayer] != 0 )
			{
				CSteamID steamID( msgResponse.Body().m_unAccountID[nTeam][nPlayer] );
				if ( steamID.IsValid() 
					&& steamID.GetAccountID() > 32	// temp hack to skip bots
					)
				{
					CAccountDetails *pDetails = GGCDOTA()->YieldingGetAccountDetails( steamID );
					if ( pDetails )
					{
						msgResponse.AddStrData( pDetails->GetPersonaName() );
						bWroteName = true;
					}
				}
			}
			if ( !bWroteName )
			{
				msgResponse.AddStrData( "" );
			}
		}
	}

	GGCDOTA()->BReplyToMessage( msgResponse, msg );

	return true;
}

GC_REG_JOB( CGCDOTA, CGCJobRequestMatchHistory, "CGCJobRequestMatchHistory", k_EMsgGCRequestMatchHistory, k_EServerTypeGC );


// -----------------------------------------------------------------------------
// Purpose: Returns a list of recent matches
// -----------------------------------------------------------------------------
class CGCJobGetRecentMatches : public CGCDOTAJob
{
public:
	CGCJobGetRecentMatches( CGCDOTA *pGC ) : CGCDOTAJob( pGC )	{}
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );

private:
};

bool CGCJobGetRecentMatches::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCGetRecentMatches_t> msg( pNetPacket );

	int nPage = (int) msg.Body().m_unPage;
	int nPageSize = 10;

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( nPage );
	sqlAccess.AddBindParam( nPageSize );
	if( !sqlAccess.BYieldingExecute( "CGCJobGetRecentMatches::BYieldingRunJobFromMsg",
		"DECLARE @Page int "
		"SET @Page = ? "
		"DECLARE @PageSize int "
		"SET @PageSize = ? "

		"SELECT "
		"MatchID, WinningTeam, StartTime "
		"FROM "
		"( "
		"SELECT ROW_NUMBER() OVER( ORDER BY MatchID DESC ) rn, MatchID, WinningTeam, StartTime "
		"FROM MATCHES "
		") PagingTable "
		"WHERE rn > @Page * @PageSize AND rn <= ( @Page + 1 ) * @PageSize "
		"ORDER BY rn" ) )
		return false;

	uint32 nRecordCount = sqlAccess.GetResultSetRowCount( 0 );

	GCSDK::CGCMsg<MsgGCRecentMatchesResponse_t> msgResponse( k_EMsgGCRecentMatchesResponse );
	msgResponse.Body().m_unNumMatches = nRecordCount;

	for ( unsigned int iRecord = 0; iRecord < nRecordCount; iRecord++ )
	{
		CSQLRecord recCurrent = sqlAccess.GetResultRecord( 0, iRecord );

		// pull data from the record
		uint32 unMatchID;
		uint32 unDate;
		bool bGoodGuysWin;

		DbgVerify( recCurrent.BGetUint32Value( 0, &unMatchID ) );		
		DbgVerify( recCurrent.BGetBoolValue( 1, &bGoodGuysWin ) );
		DbgVerify( recCurrent.BGetUint32Value( 2, &unDate ) );

		//char szBuffer[128];
		//Q_snprintf( szBuffer, sizeof( szBuffer ), "%u", unMatchID );
		//KeyValues *pkvMatch = new KeyValues( szBuffer );

		msgResponse.AddUintData( unMatchID );
		msgResponse.AddBoolData( bGoodGuysWin );
		msgResponse.AddUintData( unDate );

		// find players in this game
		CSQLAccess sqlAccess2;
		sqlAccess2.AddBindParam( unMatchID );

		// pull out hero + players that were in this match
		if( !sqlAccess2.BYieldingExecute( "CGCJobRequestMatchHistoryList::BYieldingRunJobFromMsg",	
			"DECLARE @MatchID int "
			"SET @MatchID = ? "

			"SELECT "
			"AccountID, HeroID, PlayerSlot "
			"FROM PlayerMatchHistory "
			"WHERE PlayerMatchHistory.MatchID = @MatchID "
			) )
			return false;

		uint32 nPlayerRecordCount = sqlAccess2.GetResultSetRowCount( 0 );

		uint32	unAccountID[DOTA_GC_TEAMS][DOTA_MAX_TEAM];
		uint8	unHeroID[DOTA_GC_TEAMS][DOTA_MAX_TEAM];
			
		uint8 unPlayerCount[DOTA_GC_TEAMS] = { 0, 0 };
		for ( unsigned int iPlayerRecord = 0; iPlayerRecord < nPlayerRecordCount; iPlayerRecord++ )
		{
			CSQLRecord recCurrent = sqlAccess2.GetResultRecord( 0, iPlayerRecord );

			// pull data from the record
			uint32 unTempAccountID;
			uint8 unTempHeroID;
			uint8 nTempPlayerSlot;

			DbgVerify( recCurrent.BGetUint32Value( 0, &unTempAccountID ) );
			DbgVerify( recCurrent.BGetByteValue( 1, &unTempHeroID ) );
			DbgVerify( recCurrent.BGetByteValue( 2, &nTempPlayerSlot ) );

			// don't return bots
			if ( unTempAccountID == 0 )
				continue;

			int nTeam = ( nTempPlayerSlot < 128 ) ? DOTA_GC_TEAM_GOOD_GUYS : DOTA_GC_TEAM_BAD_GUYS;
			int nPlayer = unPlayerCount[ nTeam ];
			if ( nPlayer >= DOTA_MAX_TEAM )
				continue;

			unAccountID[ nTeam ][ nPlayer ] = unTempAccountID;
			unHeroID[ nTeam ][ nPlayer ] = unTempHeroID;
			
			unPlayerCount[ nTeam ]++;
		}

		// add player details to the response
		for ( int t = 0; t < DOTA_GC_TEAMS; t++ )
		{
			msgResponse.AddUint8Data( unPlayerCount[t] );
			for ( uint8 k = 0; k < unPlayerCount[t]; k++ )
			{
				msgResponse.AddUintData( unAccountID[ t ][ k ] );
				msgResponse.AddUint8Data( unHeroID[ t ][ k ] );

				CSteamID steamID( unAccountID[ t ][ k ], GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
				CAccountDetails *pDetails = GGCDOTA()->YieldingGetAccountDetails( steamID );
				if ( pDetails )
				{
					msgResponse.AddStrData( pDetails->GetPersonaName() );
				}
				else
				{
					msgResponse.AddStrData( "" );
				}
			}
		}
	}

	GGCDOTA()->BReplyToMessage( msgResponse, msg );

	return NULL;
}
GC_REG_JOB( CGCDOTA, CGCJobGetRecentMatches, "CGCJobGetRecentMatches", k_EMsgGCGetRecentMatches, k_EServerTypeGC );