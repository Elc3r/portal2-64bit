//============ Copyright Valve Corporation, All rights reserved. ==============//
//
// Purpose: 
//
//=============================================================================//
#include "cbase.h"
#include "dota_gc.h"
#include "dota_gcjob_match.h"
#include "dota_shareddefs.h"
#include "dota_gcjob_elo_test.h"
#include "dota_lobbymanager.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;	


GC_REG_JOB( CGCDOTA, CGCJobGameMatchSignOut, "CGCJobGameMatchSignOut", k_EMsgGCGameMatchSignOut, k_EServerTypeGC );


//-----------------------------------------------------------------------------
bool CGCJobGameMatchSignOut::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	// Get the GC message from the packet.
	CGCMsg<MsgGCGameMatchSignOut_t> msg( pNetPacket );

	// Get the SteamID.
	CSteamID steamID( msg.Hdr().m_ulSteamID );

	// Is this the game server signing out?
	if ( !steamID.BGameServerAccount() )
		return false;

	// TODO: If the server has already submitted stats for this game, just send the sign out response (don't enter the stats into the DB twice).  Probably want a flag in the lobby object.  If this server doesn't have a lobby, we won't be submitting stats.

	// Log server machine name to help track down bad stat submissions
	char szComputerName[64];
	Q_snprintf( szComputerName, sizeof( szComputerName ), "None specified" );
	msg.BReadStr( szComputerName, sizeof( szComputerName ) );
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "BYieldingGameMatchSignOutServer: Computer: %s AccountID: %u Type:%d\n", szComputerName, steamID.GetAccountID(), (int) steamID.GetEAccountType() );

	// store the data
	BYieldingUpdateRecords( steamID, &msg.Body() );

	// reply to the game server
	CGCMsg<MsgGCGameMatchSignOutResponse_t> msgResponse( k_EMsgGCGameMatchSignOutResponse );
	msgResponse.Body().m_unMatchID = m_unMatchID;
	m_pGCDOTA->BReplyToMessage( msgResponse, msg );

	DOTALobbyManager()->YldOnMatchSignOut( steamID );

	return true;
}

//-----------------------------------------------------------------------------
bool CGCJobGameMatchSignOut::BYieldingUpdateRecords( const CSteamID &serverSteamID, MsgGCGameMatchSignOut_t *pSignOutData )
{
	m_SignOutData = *pSignOutData;
	m_unMatchID = GGCDOTA()->GetNextMatchID();			// TODO: Use lobby ID
	bool bHasLobby = ( DOTALobbyManager()->FindLobbyByServerID( serverSteamID ) != NULL );

	// calculate Elo change for each player
	m_bEloChange = bHasLobby ? EloTest()->BYldCalculateEloChangeForMatch( pSignOutData, &m_EloChangeResult ) : false;		// don't adjust elo for custom games. TODO: When custom games use a GC lobby too, add the private game check here

	// Start the SQLAccess transaction.
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "BYieldingUpdateRecords" );		

	// Go through all the players and update their win/loss records
	int updatePlayerCount = 0;
	for ( int iTeam = DOTA_GC_TEAM_GOOD_GUYS; iTeam < DOTA_GC_TEAMS; ++iTeam )
	{
		bool bWin = ( m_SignOutData.m_bGoodGuysWin && iTeam == DOTA_GC_TEAM_GOOD_GUYS ) ||
			( !m_SignOutData.m_bGoodGuysWin && iTeam == DOTA_GC_TEAM_BAD_GUYS );

		for ( int iPlayer = 0; iPlayer < DOTA_MAX_TEAM; ++iPlayer )
		{
			CSteamID steamUserID( m_SignOutData.m_unAccountID[ iTeam ][ iPlayer ] );
			if ( !steamUserID.IsValid() || !steamUserID.BIndividualAccount() )
				continue;

			// lock player's SteamID and update their records
			BYieldingModifyHeroStandings( sqlAccess, steamUserID, m_SignOutData.m_unHeroID[ iTeam ][ iPlayer ], bWin );
			BYieldingModifyGameAccountClient( sqlAccess, steamUserID, bWin, m_bEloChange ? m_EloChangeResult.m_nRankChange[ iTeam ][ iPlayer ] : 0 );
			m_pGCDOTA->UnlockSteamID( steamUserID );
			++updatePlayerCount;
		}
	}

	if ( !updatePlayerCount )
	{
		sqlAccess.RollbackTransaction();
	}
	else if ( !sqlAccess.BCommitTransaction() )
	{
		EmitError( SPEW_GC, "CGCJobGameMatchSignOut::BYieldingUpdateRecords: Failed to commit transaction to SQL\n" );
		return false;
	}
	
	// add match history to the database
	BYieldingStoreMatchHistory( !bHasLobby );		// TODO: When custom games use a GC lobby too, add the private game check here

	// send network updates for each player
	for ( int iTeam = DOTA_GC_TEAM_GOOD_GUYS; iTeam < DOTA_GC_TEAMS; ++iTeam )
	{
		for ( int iPlayer = 0; iPlayer < DOTA_MAX_TEAM; ++iPlayer )
		{
			CSteamID steamUserID( m_SignOutData.m_unAccountID[ iTeam ][ iPlayer ] );
			if ( !steamUserID.IsValid() || !steamUserID.BIndividualAccount() )
				continue;

			CGCSharedObjectCache *pCache = m_pGCDOTA->YieldingFindOrLoadSOCache( steamUserID );
			if ( pCache )
			{
				pCache->SendAllNetworkUpdates();
			}
		}
	}

	return true;
}

//-----------------------------------------------------------------------------
//  Updates win/loss counts for each hero
//-----------------------------------------------------------------------------
bool CGCJobGameMatchSignOut::BYieldingModifyHeroStandings( GCSDK::CSQLAccess &sqlAccess, const CSteamID &steamIDPlayer, uint8 unHeroID, bool bWin )
{
	CGCSharedObjectCache *pCache = m_pGCDOTA->YieldingGetLockedSOCache( steamIDPlayer );
	if ( !pCache )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "BYieldingModifyHeroStandings failed to load SO cache for player %s\n", steamIDPlayer.Render() );
		return false;
	}

	CColumnSet csChangedFields = CSET_EMPTY( CSchGameHeroStandings );
	CDOTAHeroStandings iSharedObject;
	iSharedObject.SetHeroID( unHeroID );
	CDOTAHeroStandings *pHeroStandingsData = static_cast<CDOTAHeroStandings*>( pCache->FindSharedObject( iSharedObject ) );
	if ( !pHeroStandingsData )
	{
		// player has no cache entry for this hero, create one
		pHeroStandingsData = new CDOTAHeroStandings();
		Assert( pHeroStandingsData );
		if ( !pHeroStandingsData )
			return false;

		pHeroStandingsData->Obj().set_account_id( steamIDPlayer.GetAccountID() );
		pHeroStandingsData->SetHeroID( unHeroID );

		pCache->AddObject( pHeroStandingsData );

		if ( bWin )
		{
			pHeroStandingsData->IncrementWins();
		}
		else
		{
			pHeroStandingsData->IncrementLosses();
		}

		// insert the new record
		CSchGameHeroStandings schGameHeroStandings;
		pHeroStandingsData->WriteToRecord( &schGameHeroStandings );

		if(	!sqlAccess.BYieldingInsertRecord( &schGameHeroStandings ) )
		{
			EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, " BYieldingModifyHeroStandings failed to get add insert to transaction\n" );
			return false;
		}
	}
	else
	{
		// update the existing entry
		if ( bWin )
		{
			pHeroStandingsData->IncrementWins();
			pCache->DirtyObjectField( pHeroStandingsData, CSODOTAGameHeroStandings::kWinsFieldNumber );
			csChangedFields.BAddColumn( CSchGameHeroStandings::k_iField_unWins );
		}
		else
		{
			pHeroStandingsData->IncrementLosses();
			pCache->DirtyObjectField( pHeroStandingsData, CSODOTAGameHeroStandings::kLossesFieldNumber );
			csChangedFields.BAddColumn( CSchGameHeroStandings::k_iField_unLosses );
		}

		// Add the change to the transaction.
		CSchGameHeroStandings schGameHeroStandings;
		pHeroStandingsData->WriteToRecord( &schGameHeroStandings );
		CColumnSet csPK( schGameHeroStandings.GetPSchema()->GetRecordInfo() );
		csPK.MakePrimaryKey();

		if(	!sqlAccess.BYieldingUpdateRecord( schGameHeroStandings, csPK, csChangedFields ) )
		{
			EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, " BYieldingModifyHeroStandings failed to get add update to transaction\n" );
			return false;
		}
	}
	return true;
}

//-----------------------------------------------------------------------------
//  Updates win/loss counts and Elo.
//-----------------------------------------------------------------------------
bool CGCJobGameMatchSignOut::BYieldingModifyGameAccountClient( GCSDK::CSQLAccess &sqlAccess, const CSteamID &steamIDPlayer, bool bWin, int nEloChange )
{
	CGCSharedObjectCache *pCache = m_pGCDOTA->YieldingGetLockedSOCache( steamIDPlayer );
	if ( !pCache )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "BYieldingModifyWinCount failed to load SO cache for player %s\n", steamIDPlayer.Render() );
		return false;
	}

	CDOTAGameAccountClient iSharedObject;
	iSharedObject.Obj().set_account_id( steamIDPlayer.GetAccountID() );
	CDOTAGameAccountClient *pPlayerSummary = static_cast<CDOTAGameAccountClient*>( pCache->FindSharedObject( iSharedObject ) );
	if ( !pPlayerSummary )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "BYieldingModifyWinCount failed to load find GameAccountClient for player %s\n", steamIDPlayer.Render() );
		return false;
	}

	int nNewRank = ( (int) pPlayerSummary->GetRank() + nEloChange );
	nNewRank = clamp<int>( nNewRank, DOTA_MIN_ELO, DOTA_MAX_ELO );
	pPlayerSummary->SetRank( (uint32) nNewRank );
	CColumnSet csChangedFields = CSET_1_COL( CSchGameAccountClient, k_iField_unRank );
	pCache->DirtyObjectField( pPlayerSummary, CSODOTAGameAccountClient::kRankFieldNumber );

	if ( bWin )
	{
		pPlayerSummary->IncrementWins();
		csChangedFields.BAddColumn( CSchGameAccountClient::k_iField_unWins );
		pCache->DirtyObjectField( pPlayerSummary, CSODOTAGameAccountClient::kWinsFieldNumber );		
	}
	else
	{
		pPlayerSummary->IncrementLosses();
		csChangedFields.BAddColumn( CSchGameAccountClient::k_iField_unLosses );
		pCache->DirtyObjectField( pPlayerSummary, CSODOTAGameAccountClient::kLossesFieldNumber );		
	}

	// Add the change to the transaction.
	CSchGameAccountClient schGameAccountClient;
	pPlayerSummary->WriteToRecord( &schGameAccountClient );
	CColumnSet csPK( schGameAccountClient.GetPSchema()->GetRecordInfo() );
	csPK.MakePrimaryKey();

	if ( !sqlAccess.BYieldingUpdateRecord( schGameAccountClient, csPK, csChangedFields ) )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, " BYieldingModifyWinCount failed to get add write to transaction\n" );
		return false;
	}

	return true;
}


//-----------------------------------------------------------------------------
bool CGCJobGameMatchSignOut::BYieldingStoreMatchHistory( bool bPrivateGame )
{
	if ( m_unMatchID == 0 )
	{
		EmitWarning( SPEW_GC, LOG_ALWAYS, "CDOTAGSSession::YieldingStoreMatchHistory failed.  No valid MatchID.\n" );
		return false;
	}
	// make an entry for this match
	CSchMatches schMatchEntry;
	schMatchEntry.m_unMatchID = m_unMatchID;
	schMatchEntry.m_unWinningTeam = m_SignOutData.m_bGoodGuysWin ? 1 : 0;
	schMatchEntry.m_unDuration = m_SignOutData.m_unDuration;
	schMatchEntry.m_unStartTime = m_SignOutData.m_unDate;
	schMatchEntry.m_unSeason = GGCDOTA()->GetCurrentSeason( bPrivateGame );

	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "YieldingStoreMatchHistory" );
	DbgVerify( sqlAccess.BYieldingInsertRecord( &schMatchEntry ) );

	// make an entry for each player
	for ( int t = 0; t < DOTA_GC_TEAMS; t++ )
	{
		for ( int i = 0; i < DOTA_MAX_TEAM; i++ )
		{
			CSchPlayerMatchHistory schPlayerHistory;
			CSteamID steamIDPlayer( m_SignOutData.m_unAccountID[t][i] );
			schPlayerHistory.m_unAccountID = steamIDPlayer.GetAccountID();
			schPlayerHistory.m_unMatchID = m_unMatchID;
			unsigned int nSlotOffset = ( t == 0 ) ? 0 : 128;
			schPlayerHistory.m_unPlayerSlot = nSlotOffset + i;
			schPlayerHistory.m_unHeroID = m_SignOutData.m_unHeroID[t][i];
			schPlayerHistory.m_unItem0 = m_SignOutData.m_unItem0[t][i];
			schPlayerHistory.m_unItem1 = m_SignOutData.m_unItem1[t][i];
			schPlayerHistory.m_unItem2 = m_SignOutData.m_unItem2[t][i];
			schPlayerHistory.m_unItem3 = m_SignOutData.m_unItem3[t][i];
			schPlayerHistory.m_unItem4 = m_SignOutData.m_unItem4[t][i];
			schPlayerHistory.m_unItem5 = m_SignOutData.m_unItem5[t][i];
			schPlayerHistory.m_unLevel = m_SignOutData.m_unLevel[t][i];
			schPlayerHistory.m_unGold = m_SignOutData.m_unGold[t][i];
			schPlayerHistory.m_unKills = m_SignOutData.m_unKills[t][i];	
			schPlayerHistory.m_unDeaths = m_SignOutData.m_unDeaths[t][i];
			schPlayerHistory.m_unAssists = m_SignOutData.m_unAssists[t][i];
			schPlayerHistory.m_unLeaver = m_SignOutData.m_unLeaverStatus[t][i];
			schPlayerHistory.m_unLastHits = m_SignOutData.m_unLastHits[t][i];
			schPlayerHistory.m_unDenies = m_SignOutData.m_unDenies[t][i];
			schPlayerHistory.m_unGoldPerMin = m_SignOutData.m_unGoldPerMin[t][i];
			schPlayerHistory.m_unXPPerMin = m_SignOutData.m_unXPPerMin[t][i];
			schPlayerHistory.m_unGoldSpent = m_SignOutData.m_unGoldSpent[t][i];
			schPlayerHistory.m_unPreviousRank = m_EloChangeResult.m_nPreviousRank[t][i];
			schPlayerHistory.m_unRankChange = m_EloChangeResult.m_nRankChange[t][i];

			DbgVerify( sqlAccess.BYieldingInsertRecord( &schPlayerHistory ) );
		}
	}

	if ( !sqlAccess.BCommitTransaction() )
	{
		EmitError( SPEW_GC, "CGCJobGameMatchSignOut::YieldingStoreMatchHistory: Failed to commit transaction to SQL\n" );
		return false;
	}

	return true;
}
	