//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================


#include "cbase.h"
#include "gcsdk/gcsdk.h"
#include "tf_lobbymanager.h"
#include "tf_lobby.h"
#include "tf_partymanager.h"
#include "tf_party.h"
#include "tf_matchmaker.h"
#include "gcsdk/accountdetails.h"
//#include "dota_tournament.h"
//#include "dota_gcjob_player_report.h"
#include "tier1/utlhashtable.h"

using namespace GCSDK;

GCConVar dota_mm_server_assignment_timeout( "dota_mm_server_assignment_timeout", "20", 0, "Seconds to wait for a server to acknowledge receipt of lobby" );
GCConVar dota_mm_server_sweep_milliseconds( "dota_mm_server_sweep_milliseconds", "1000", 0, "How many milliseconds to wait between match making sweeps" );
GCConVar dota_mm_readyup_milliseconds( "dota_mm_readyup_milliseconds", "1000", 0, "How many milliseconds to wait between match making sweeps" );
GCConVar dota_tournament_restrictions( "dota_tournament_restrictions", "1", 0, "Enables checking of team/admin flags for creating, joining and changing slot in a tournament lobby" );
GCConVar dota_mm_readyup_time( "dota_mm_readyup_time", "30", 0, "How many seconds players have to ready up" );
GCConVar dota_mm_readyup_failure_time( "dota_mm_readyup_failure_time", "5", 0, "How many seconds players are told ready up failed" );
GCConVar dota_mm_fake_readyup_time( "dota_mm_fake_readyup_time", "0", 0, "How many seconds to fake players readying up" );
GCConVar dota_fake_lobbies( "dota_fake_lobbies", "0", 0, "Set to return fake results for lobby list requests" );
GCConVar dota_limited_party_size( "dota_limited_party_size", "2", 0, "The party size limit for matchmaking regions with MATCHFLAGS_LIMITEDPARTYSIZE set" );
GCConVar dota_no_practice_lobby_list( "dota_no_practice_lobby_list", "0", 0, "disable practice lobby lists" );
GCConVar dota_forced_lobby_match_region( "dota_forced_lobby_match_region", "0", 0, "Force a region for lobbies" );

CTFLobbyManager::CTFLobbyManager()
	: m_dictSourceTVSearchKeyGames( k_eDictCompareTypeCaseSensitive )
{
	SetDefLessFunc( m_mapGameServersToLobbies );
//	SetDefLessFunc( m_mapPotentiallyJoinablePracticeLobbies );
//	SetDefLessFunc( m_mapPotentiallyJoinableTournamentLobbies );
//	SetDefLessFunc( m_practiceLobbyListActiveMap );
//	SetDefLessFunc( m_mapLobbyToPasswordMap );

	m_vecAvailableSourceTVGames.SetLessContext( this );
	m_vecAdminOnlySourceTVGames.SetLessContext( this );
	// Disabled tournament code
	// SetDefLessFunc( m_mapTournamentGames );

	m_pMatchmaker = new CTFMatchmaker();
	m_pServerSweepJob = new CGCJobServerSweep( GGCTF() );
	m_pServerSweepJob->StartJob( NULL );
	m_pReadyUpJob = new CGCJobReadyUp( GGCTF() );
	m_pReadyUpJob->StartJob( NULL );
	m_pJobReadyUpFailure = new CGCJobReadyUpFailure( GGCTF() );
	m_pJobReadyUpFailure->StartJob( NULL );

	m_unLimitedPartySizeGroupMask = 0;
	const CGCTF::MatchGroupVec_t &matchGroups = GGCTF()->GetMatchGroupVec();
	for ( int i = 0; i < matchGroups.Count(); i++ )
	{
		if ( ( matchGroups[ i ].m_unMatchFlags & MATCHFLAGS_LIMITEDPARTYSIZE ) != 0 )
		{
			m_unLimitedPartySizeGroupMask |= ( 1 << matchGroups[ i ].m_group );
		}
	}
}

CTFLobbyManager::~CTFLobbyManager()
{
	delete m_pMatchmaker;
	delete m_pServerSweepJob;
	delete m_pReadyUpJob;
	delete m_pJobReadyUpFailure;

	FOR_EACH_DICT_FAST( m_dictSourceTVSearchKeyGames, i )
	{
		delete m_dictSourceTVSearchKeyGames[i];
	}
	// Disabled tournament code
	//FOR_EACH_MAP_FAST( m_mapTournamentGames, i )
	//{
	//	delete m_mapTournamentGames[i];
	//}
}

GCSDK::IPlayerGroup* CTFLobbyManager::YldCreateAndLockPlayerGroup()
{
	CTFLobby *pLobby = new CTFLobby();

	PlayerGroupID_t nID = GeneratePlayerGroupID();
	pLobby->SetGroupID( nID );

	BYieldingLockGroupID( nID );

	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Lobby created with lobby id: %016llx\n", pLobby->GetGroupID() );

	return pLobby;
}

IPlayerGroup* CTFLobbyManager::YldCreateAndLockPlayerGroupFromMemcached( const CUtlBuffer &buf )
{
	CTFLobby *pLobby = new CTFLobby();

	pLobby->BParseCreateFromMessage( buf );

	BYieldingLockGroupID( pLobby->GetGroupID() );

	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Lobby created with lobby id: %016llx\n", pLobby->GetGroupID() );

	UpdateJoinableLobbyLists( pLobby );
	
//	if ( CSOTFLobby_State_RUN == pLobby->GetState() )
//	{
//		SetAvailableForSourceTV( pLobby );
//	}

	return pLobby;
}

// party wants to start finding a match
void CTFLobbyManager::YldStartFindingMatch( GCSDK::PlayerGroupID_t nPartyGroupID )
{	
	CTFParty *pParty = static_cast<CTFParty*>( PartyManager()->YldFindAndLockParty( nPartyGroupID ) );
	if ( !pParty )
		return;

	// prevent matchmaking if a member has prevent_match set
	//if ( pParty->Obj().prevent_match_until_date() > (uint32) CRTime::RTime32TimeCur() )
//		return;

	// Prevent some parties from matchmaking, but tell them why. This is temporary as the beta is scaled up.
	if ( pParty->GetNumMembers() > dota_limited_party_size.GetInt() && ( pParty->Obj().matchgroups() & m_unLimitedPartySizeGroupMask ) != 0 )
	{
		CProtoBufMsg<CMsgGCError> msg( k_EMsgGCError );
		msg.Body().set_error_text( CFmtStr( "You've selected a matchmaking region that temporarily accepts parties of size %d only.", dota_limited_party_size.GetInt() ) );
		GGCBase()->BSendGCMsgToClient( pParty->GetLeader(), msg );
		return;
	}

	if ( pParty->GetState() != CSOTFParty_State_UI )
		return;

	// Check to see if any members of party are already in a lobby
	for ( int i = 0; i < pParty->GetNumMembers(); ++i )
	{
		CTFLobby *pLobby = static_cast<CTFLobby*>( FindGroupByMemberID( pParty->GetMember(i) ) );
		if ( pLobby )
		{
			EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Party group id: %016llx Member %s is already in a lobby %016llx, refusing to matchmake.\n", nPartyGroupID, pParty->GetMember(i).Render(), pLobby->GetGroupID() );
			return;
		}
		if ( IsPlayerWaitingForMemcache( pParty->GetMember(i) ) )
		{
			EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Party group id: %016llx Member %s is still waiting for memcached, refusing to matchmake.\n", nPartyGroupID, pParty->GetMember(i).Render() );
			return;
		}
	}

	pParty->SetState( CSOTFParty_State_FINDING_MATCH );
	pParty->SetStartedMatchmakingTime( CRTime::RTime32TimeCur() );
	if ( !m_pMatchmaker->YldAddSearchingParty( nPartyGroupID ) )
	{
		pParty->SetState( CSOTFParty_State_UI );
		EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Party group id: %016llx YldAddSearchingParty failed.\n", nPartyGroupID );
		return;
	}

	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Party group id: %016llx YldAddSearchingParty succeeded.\n", nPartyGroupID );

    TFPartyManager()->SendGroupStorageAndNetworkUpdate( pParty );
}

// party wants to stop finding a match
void CTFLobbyManager::YldStopFindingMatch( GCSDK::PlayerGroupID_t nPartyGroupID )
{	
	CTFParty *pParty = static_cast<CTFParty*>( PartyManager()->YldFindAndLockParty( nPartyGroupID ) );
	if ( !pParty )
		return;

	Assert( pParty->GetState() == CSOTFParty_State_FINDING_MATCH );
	if ( !m_pMatchmaker->RemoveSearchingParty( nPartyGroupID ) )
	{
		EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Party group id: %016llx RemoveSearchingParty failed.\n", nPartyGroupID );
		return;
	}

	pParty->SetState( CSOTFParty_State_UI );
	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Party group id: %016llx removed from SearchingParties.\n", nPartyGroupID );
	PartyManager()->SendGroupStorageAndNetworkUpdate( pParty );
}

struct regionPair_t
{
	int m_region;
	float m_avgDist;
	bool operator<( const regionPair_t &rhs ) const
	{
		return m_avgDist < rhs.m_avgDist;
	}
};

//-----------------------------------------------------------------------------
float CalcDistanceBetweenLatLongs( float lat1, float lon1, float lat2, float lon2 )
{
	float r = 6371; // km, radius of earth!
	float dLat = DEG2RAD(lat2-lat1);
	float dLon = DEG2RAD(lon2-lon1);
	lat1 = DEG2RAD(lat1);
	lat2 = DEG2RAD(lat2);

	float a = sinf(dLat/2) * sinf(dLat/2) +
			sinf(dLon/2) * sinf(dLon/2) * cosf(lat1) * cosf(lat2); 
	float c = 2 * atan2( sqrtf(a), sqrtf(1-a) ); 
	float d = r * c;

	return d;
}

void CTFLobbyManager::AddLobbyToServerSweep( CTFLobby *pLobby )
{
	// Lobby must be SERVERASSIGN or SERVERSETUP
	Assert( pLobby->GetState() == CSOTFLobby_State_SERVERASSIGN || pLobby->GetState() == CSOTFLobby_State_SERVERSETUP );
	if ( pLobby->GetState() != CSOTFLobby_State_SERVERASSIGN &&
		 pLobby->GetState() != CSOTFLobby_State_SERVERSETUP )
	{
		return; // invalid lobby
	}

// @FD !FIXME! Will probably need something similar to this for TF.
//	PendingServerLobbyEntry_t &entry = m_PendingServerLobbies[ m_PendingServerLobbies.AddToTail() ];
//	entry.m_LobbyID = pLobby->GetGroupID();
//
//	// If the lobby specified a region, use that
//	if ( pLobby->GetServerRegion() != 0 )
//	{
//		entry.m_regionVec.AddToTail( pLobby->GetServerRegion() );
//	}
//	else
//	{
//		// Precache region info
//		const CGCTF::RegionVec_t &regionVec = GGCTF()->GetRegionVec();
//
//		CUtlVector< regionPair_t > regionDistVec;
//		for ( int region = 0; region < regionVec.Count(); ++region )
//		{
//			float avgDist = 0.0f;
//
//			for ( int i = 0; i < pLobby->GetNumMembers(); i++ )
//			{
//				float regionLat = regionVec[region].m_flLatitude;
//				float regionLong = regionVec[region].m_flLongitude;
//				float memberLat = pLobby->GetMemberDetails(i)->latitude();
//				float memberLong = pLobby->GetMemberDetails(i)->longitude();
//				float dist = CalcDistanceBetweenLatLongs( regionLat, regionLong, memberLat, memberLong );
//
//				avgDist += dist;
//			}
//
//			avgDist /= pLobby->GetNumMembers();
//
//			// Region at 0,0 is considered always furthest its the unknown bucket
//			// unless everyone in the lobby is also unknown which will make
//			// avgDist 0
//			if ( avgDist != 0 &&
//				 regionVec[region].m_flLatitude == 0 &&
//				 regionVec[region].m_flLongitude == 0  )
//			{
//				avgDist = 999999.9f;
//			}
//
//			// if this region does not 0 and it does not match the matchgroup from the lobby
//			// then skip
//			if ( regionVec[region].m_region != 0 &&
//				 pLobby->GetServerRegion() == 0 &&
//				 pLobby->GetLobbyType() == CSOTFLobby_LobbyType_MATCH &&
//				 regionVec[region].m_matchgroup != pLobby->GetMatchGroup() )
//			{
//				continue;
//			}
//
//			regionPair_t &regionPair = regionDistVec[ regionDistVec.AddToTail() ];
//			regionPair.m_region = GGCTF()->GetRegionVec()[region].m_region;
//			regionPair.m_avgDist = avgDist;
//		}
//
//		regionDistVec.Sort( DefCompareFunc( regionPair_t ) );
//
//		// We have a global override set for region selection, bump it to the top
//		if ( pLobby->GetLobbyType() == CSOTFLobby_LobbyType_MATCH && dota_forced_lobby_match_region.GetInt() != 0 )
//		{
//			FOR_EACH_VEC( regionDistVec, i )
//			{
//				if ( regionDistVec[i].m_region == dota_forced_lobby_match_region.GetInt() )
//				{
//					if ( i != 0 ) // 0 is already at the front of the list
//					{
//						V_swap( regionDistVec.Element( 0 ), regionDistVec.Element( i ) );
//					}
//					break; 
//				}
//			}
//		}
//
//		// Now add the sorted list
//		entry.m_regionVec.EnsureCapacity( Min( MAX_LOBBY_REGIONS, regionDistVec.Count() ) );
//		FOR_EACH_VEC( regionDistVec, i )
//		{
//			entry.m_regionVec.AddToTail( regionDistVec[i].m_region );
//			if ( entry.m_regionVec.Count() == entry.m_regionVec.NumAllocated() )
//			{
//				break; // reached limit
//			}
//		}
//	}
}

void CTFLobbyManager::YldDoServerSweep()
{
	int i = 0;
	while ( i < m_PendingServerLobbies.Count() )
	{
		CTFLobbyManager::PendingServerLobbyEntry_t &entry = m_PendingServerLobbies[i];
		PlayerGroupID_t nLobbyID = entry.m_LobbyID;
		CTFLobby *pLobby = static_cast<CTFLobby*>( LobbyManager()->YldFindAndLockGroup( nLobbyID ) );
		if ( !pLobby || ( pLobby->GetState() != CSOTFLobby_State_SERVERSETUP && pLobby->GetState() != CSOTFLobby_State_SERVERASSIGN ) )
		{
			m_PendingServerLobbies.FastRemove(i);
			LobbyManager()->UnlockGroupID( nLobbyID );
			continue;
		}

		// if all players abandoned before server assignment, just destroy the lobby
		if ( pLobby->GetNumMembers() <= 0 )
		{
			m_PendingServerLobbies.FastRemove(i);
			LobbyManager()->YldDestroyGroup( nLobbyID );
			LobbyManager()->UnlockGroupID( nLobbyID );
			GJobCur().ReleaseLocks();
			continue;
		}

		++i;

		// If there is already a server assigned, we're waiting to timeout
		if ( pLobby->GetServerID() != k_steamIDNil )
		{
			if ( entry.m_time.CServerMicroSecsPassed() > dota_mm_server_assignment_timeout.GetInt() * k_nMillion )
			{
				// This server never responded, clear it and pick another
				CTFGSSession *pGSSession = GGCTF()->YieldingGetLockedTFGSSession( pLobby->GetServerID() );
				if ( pGSSession )
				{
					pGSSession->GetSOCache()->RemoveObject( *pLobby );
					GGCTF()->UnlockSteamID( pLobby->GetServerID() );
				}
				TFLobbyManager()->m_mapGameServersToLobbies.Remove( pLobby->GetServerID() );
				pLobby->SetServerId( k_steamIDNil );
				TFLobbyManager()->SendGroupStorageAndNetworkUpdate( pLobby );
			}
			LobbyManager()->UnlockGroupID( nLobbyID );
			GJobCur().ReleaseLocks();
			continue; // We're waiting for the assigned server to respond
		}

// @FD FIXME
//		FOR_EACH_VEC( entry.m_regionVec, regionIndex )
//		{
//			CGCBase::CGCGSSessionSortedVector_t const *pServerVec = 
//				GGCTF()->GetGSSessionVectorByTypeRegionKeyHibernation( CMsgGameServerInfo_ServerType_GAME, 
//																		 entry.m_regionVec[regionIndex], 
//																		 pLobby->Obj().gc_private().search_key().c_str(), 
//																		 true );
//			if ( !pServerVec || !pServerVec->Count() )
//			{
//				continue;
//			}
//
//			CGCBase::CGCGSSessionSortedVector_t const *pWorkVec = pServerVec;
//			CGCBase::CGCGSSessionSortedVector_t *pTempVec = NULL;
//
//			// Pick a server at random
//			while ( pWorkVec->Count() )
//			{
//				int serverIndex = RandomInt( 0, pWorkVec->Count() - 1 );
//				CTFGSSession *pGSSession = static_cast< CTFGSSession * >( pWorkVec->Element( serverIndex ) );
//
//				if ( TFLobbyManager()->m_mapGameServersToLobbies.Find( pGSSession->GetSteamID() ) != TFLobbyManager()->m_mapGameServersToLobbies.InvalidIndex())
//				{
//					// This server was already assigned
//					// see if we need to copy the server array since we have to whittle it down
//					if ( pWorkVec == pServerVec )
//					{
//						pWorkVec = pTempVec = new CGCBase::CGCGSSessionSortedVector_t;
//						pTempVec->CopyArray( pServerVec->Base(), pServerVec->Count() );
//					}
//
//					// Remove the one we tried
//					pTempVec->FastRemove( serverIndex );
//					continue;
//				}
//
//				entry.m_time.SetToJobTime();
//				pGSSession->GetSOCache()->AddObject( pLobby );
//				pLobby->SetServerId( pGSSession->GetSteamID() );
//				TFLobbyManager()->m_mapGameServersToLobbies.InsertOrReplace( pGSSession->GetSteamID(), pLobby->GetGroupID() );
//				TFLobbyManager()->SendGroupStorageAndNetworkUpdate( pLobby );
//				break;
//			}
//
//			if ( pTempVec )
//			{
//				delete pTempVec;
//			}
//
//			if ( pLobby->GetServerID() != k_steamIDNil )
//				break; // was assigned
//		}

		/*
		// TODO:  If still unasigned here, calc expected wait time 
		    if ( pLobby->GetServerID() == k_steamIDNil )
		    {
		    	// Figure out wait time
		    }
		*/

		LobbyManager()->UnlockGroupID( nLobbyID );

		// Release accumulated locks
		GJobCur().ReleaseLocks();
	}
}

void CTFLobbyManager::YldDoReadyUp()
{
	int i = 0;
	while ( i < m_readyUpLobbyEntries.Count() )
	{
		CTFLobbyManager::ReadyUpLobbyEntry_t &entry = m_readyUpLobbyEntries[i];
		PlayerGroupID_t nLobbyID = entry.m_LobbyID;
		CTFLobby *pLobby = static_cast<CTFLobby*>( LobbyManager()->YldFindAndLockGroup( nLobbyID ) );
		if ( !pLobby || pLobby->GetState() != CSOTFLobby_State_READYUP )
		{
			m_readyUpLobbyEntries.FastRemove(i);
			LobbyManager()->UnlockGroupID( nLobbyID );
			continue;
		}

		// if all players abandoned before ready up, just destroy the lobby
		if ( pLobby->GetNumMembers() <= 0 )
		{
			m_readyUpLobbyEntries.FastRemove(i);
			LobbyManager()->YldDestroyGroup( nLobbyID );
			LobbyManager()->UnlockGroupID( nLobbyID );
			GJobCur().ReleaseLocks();
			continue;
		}

		// Fake it like you mean it
		if ( dota_mm_fake_readyup_time.GetFloat() &&
			 Plat_FloatTime() - entry.m_time >= dota_mm_fake_readyup_time.GetFloat() )
		{
			for ( int m = 0; m < pLobby->GetNumMembers(); ++m )
			{
				if ( pLobby->GetMemberDetails(m)->ready_state() == TFLobbyReadyState_UNDECLARED )
				{
					pLobby->SetMemberReadyState( m, TFLobbyReadyState_ACCEPTED );
				}
			}
		}

		// if all players are ready, lets go!
		bool allReady = true;
		bool anyDeclined = false ;
		for ( int m = 0; m < pLobby->GetNumMembers(); ++m )
		{
			if ( pLobby->GetMemberDetails(m)->ready_state() != TFLobbyReadyState_ACCEPTED )
			{
				allReady = false;
			}

			if ( pLobby->GetMemberDetails(m)->ready_state() == TFLobbyReadyState_DECLINED )
			{
				anyDeclined = true;
			}
		}

		if ( allReady )
		{
			// Transition to RUN
			pLobby->SetState( CSOTFLobby_State_RUN );
			SendGroupStorageAndNetworkUpdate( pLobby );
			LobbyManager()->UnlockGroupID( nLobbyID );
			continue;
		}

		// Out of time or someone declined?
		bool timedOut = ( Plat_FloatTime() - entry.m_time >= dota_mm_readyup_time.GetFloat() );
		if ( anyDeclined || timedOut )
		{
			if ( timedOut )
			{
				// any player who didn't respond should be changed to DECLINED, so they are kicked out of matchmaking
				for ( int m = 0; m < pLobby->GetNumMembers(); ++m )
				{
					if ( pLobby->GetMemberDetails(m)->ready_state() == TFLobbyReadyState_UNDECLARED )
					{
						pLobby->SetMemberReadyState( m, TFLobbyReadyState_DECLINED );

						// notify the client that he was kicked from the queue
						CProtoBufMsg<CMsgKickedFromMatchmakingQueue> msgKicked( k_EMsgGCKickedFromMatchmakingQueue );
						GGCBase()->BSendGCMsgToClient( pLobby->GetMember(m), msgKicked );
					}
				}
			}
			// Go to a not-ready state
			pLobby->SetState( CSOTFLobby_State_NOTREADY );
			entry.m_time = Plat_FloatTime();
			m_readyUpFailureLobbyEntries.AddToTail( entry );
			m_readyUpLobbyEntries.FastRemove(i);
			SendGroupStorageAndNetworkUpdate( pLobby );
			LobbyManager()->UnlockGroupID( nLobbyID );
			continue;
		}

		++i;

		float remainingTime = dota_mm_readyup_time.GetFloat() - Clamp( (float)Plat_FloatTime() - entry.m_time, 0.0f, dota_mm_readyup_time.GetFloat() );
		pLobby->SetReadyUpRemainingTime( remainingTime );
		SendGroupStorageAndNetworkUpdate( pLobby );

		LobbyManager()->UnlockGroupID( nLobbyID );

		// Release accumulated locks
		GJobCur().ReleaseLocks();
	}
}

void CTFLobbyManager::YldReadyUp( CSteamID const &steamId, TFLobbyReadyState state )
{
	// You can only ACCEPT or DECLINE
	if ( state != TFLobbyReadyState_ACCEPTED && state != TFLobbyReadyState_DECLINED )
	{
		return;
	}

	CTFLobby *pLobby = static_cast<CTFLobby*>( LobbyManager()->YldFindAndLockGroupByMemberID( steamId ) );
	if ( !pLobby )
		return;

	if ( pLobby->GetState() != CSOTFLobby_State_READYUP )
	{
		return; // wrong state
	}

	int index = pLobby->GetMemberIndexBySteamID( steamId );
	if ( index == -1 )
	{
		LobbyManager()->UnlockGroupID( pLobby->GetGroupID() );
		return;
	}

	// You only get to declare once
	if ( pLobby->GetMemberDetails( index )->ready_state() == TFLobbyReadyState_UNDECLARED )
	{
		pLobby->SetMemberReadyState( index, state );
		SendGroupStorageAndNetworkUpdate( pLobby );
	}

	LobbyManager()->UnlockGroupID( pLobby->GetGroupID() );
}

// Called when someone declines the ready up (or timesout)
// Note this is also called when someone declines during SERVERAVAILABLE, it's considered being not ready
void CTFLobbyManager::YldFailLobbyReady( PlayerGroupID_t nLobbyID )
{
	CTFLobby *pLobby = static_cast<CTFLobby*>( LobbyManager()->YldFindAndLockGroup( nLobbyID ) );
	if ( !pLobby )
		return;

	// build a list of parties
	CUtlVector< PlayerGroupID_t > parties;
	for ( int m = 0; m < pLobby->GetNumMembers(); ++m )
	{
		CTFParty *pParty = static_cast<CTFParty*>( TFPartyManager()->FindGroupByMemberID( pLobby->GetMember(m) ) );
		if ( pParty && parties.Find( pParty->GetGroupID() ) == parties.InvalidIndex() )
		{
			parties.AddToTail( pParty->GetGroupID() );
		}
	}

	for ( int pIndex = 0; pIndex < parties.Count(); ++pIndex )
	{
		// Determine if this party should reenter or not
		CTFParty *pParty = static_cast<CTFParty*>( TFPartyManager()->YldFindAndLockParty( parties[pIndex] ) );
		if ( !pParty )
			continue;

		// remember their original state
		CSOTFParty_State partyState = pParty->GetState();

		// if any player wasn't ready, this party goes into UI state
		bool wasntReady = false;
		for ( int m = 0; m < pParty->GetNumMembers(); ++m )
		{
			int index = pLobby->GetMemberIndexBySteamID( pParty->GetMember(m) );

			// If there is a party member who wasn't in the lobby (due to him accepting an invite or something) do
			// not enter this party into matchmaking.
			// Or they declined.
			if ( index == -1 || pLobby->GetMemberDetails( index )->ready_state() == TFLobbyReadyState_DECLINED )
			{
				wasntReady = true;
			}

			// Remove the members from the lobby
			// This needs to be done so their party can re-enter matchmaking, normally this wouldn't be allowed if
			// anyone in the party is still in the lobby
			YldRemoveMemberFromGroup( nLobbyID, pParty->GetMember(m) );
		}

		if ( wasntReady )
		{
			pParty->SetState( CSOTFParty_State_UI );
		}
		else if ( partyState == CSOTFParty_State_IN_MATCH )
		{
			pParty->SetState( CSOTFParty_State_FINDING_MATCH );
			if ( !m_pMatchmaker->YldAddSearchingParty( pParty->GetGroupID() ) )
			{
				pParty->SetState( CSOTFParty_State_UI );
				EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Party group id: %016llx YldAddSearchingParty failed.\n", pParty->GetGroupID() );
			}
		}
		TFPartyManager()->SendGroupStorageAndNetworkUpdate( pParty );
		TFPartyManager()->UnlockGroupID( pParty->GetGroupID() );
	}

	LobbyManager()->YldDestroyGroup( nLobbyID );
	LobbyManager()->UnlockGroupID( nLobbyID );
}

void CTFLobbyManager::YldDoReadyUpFailure()
{
	int i = 0;
	while ( i < m_readyUpFailureLobbyEntries.Count() )
	{
		CTFLobbyManager::ReadyUpLobbyEntry_t &entry = m_readyUpFailureLobbyEntries[i];
		PlayerGroupID_t nLobbyID = entry.m_LobbyID;
		CTFLobby *pLobby = static_cast<CTFLobby*>( LobbyManager()->YldFindAndLockGroup( nLobbyID ) );
		if ( !pLobby || pLobby->GetState() != CSOTFLobby_State_NOTREADY )
		{
			m_readyUpFailureLobbyEntries.FastRemove(i);
			LobbyManager()->UnlockGroupID( nLobbyID );
			continue;
		}

		// if all players abandoned before ready up failure, just destroy the lobby
		if ( pLobby->GetNumMembers() <= 0 )
		{
			m_readyUpFailureLobbyEntries.FastRemove(i);
			LobbyManager()->YldDestroyGroup( nLobbyID );
			LobbyManager()->UnlockGroupID( nLobbyID );
			GJobCur().ReleaseLocks();
			continue;
		}

		// If we're done waiting, put people back into match queue (who were ready)
		if ( Plat_FloatTime() - entry.m_time >= dota_mm_readyup_failure_time.GetFloat() )
		{
			YldFailLobbyReady( nLobbyID );
			m_readyUpFailureLobbyEntries.FastRemove(i);

			// Release accumulated locks
			GJobCur().ReleaseLocks();
			continue;
		}

		++i;

		LobbyManager()->UnlockGroupID( nLobbyID );

		// Release accumulated locks
		GJobCur().ReleaseLocks();
	}
}

void CTFLobbyManager::YldLeaverDetected( const CSteamID &serverSteamID, const CSteamID &playerSteamID, TFLeaverStatus_t nLeaverStatus )
{
	if ( !serverSteamID.IsValid() )
	{
		EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "LeaverDetected but invalid server SteamID was specified" );
		return;
	}

	if ( serverSteamID.GetEAccountType() != k_EAccountTypeGameServer && serverSteamID.GetEAccountType() != k_EAccountTypeAnonGameServer )
	{
		EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "LeaverDetected but server SteamID is incorrect type" );
		return;
	}

	CTFGSSession *pSession = GGCTF()->FindTFGSSession( serverSteamID );
	if ( !pSession )
		return;

	CTFLobby *pLobby = TFLobbyManager()->YldFindAndLockLobbyByServerID( serverSteamID );
	if ( !pLobby )
		return;

	// a player has been afk or disconnected for too long.  We now consider this game trash and people are free to leave.
	// we set this flag on the lobby so the server and disconnected clients know they can abandon safely
	pLobby->SetLeaverDetected( true );

	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "LeaverDetected %s in lobby %llu on server %s\n", playerSteamID.Render(), pLobby->GetGroupID(), serverSteamID.Render() );

	SendGroupStorageAndNetworkUpdate( pLobby );
}

void CTFLobbyManager::YldPlayersFailedToLoad( CSteamID &serverSteamID, const uint64 *pSteamIDs, int numSteamIDs )
{
	CTFLobby *pLobby = YldFindAndLockLobbyByServerID( serverSteamID );
	if ( !pLobby )
		return;

	// This is only valid if the lobby is in the RUN state
	if ( pLobby->GetState() == CSOTFLobby_State_RUN )
	{
		// If this was a matchmaking game, go back to the matchmaking steam, dropping the people who didn't load in
		if ( pLobby->GetLobbyType() == CSOTFLobby_LobbyType_MATCH )
		{
			for ( int m = 0; m < pLobby->GetNumMembers(); ++m )
			{
				pLobby->SetMemberReadyState( m, TFLobbyReadyState_ACCEPTED );
				for ( int i = 0; i < numSteamIDs; ++i )
				{
					if ( pLobby->GetMember(m) == pSteamIDs[i] )
					{
						pLobby->SetMemberReadyState( m, TFLobbyReadyState_DECLINED );
						break;
					}
				}
			}

			YldFailLobbyReady( pLobby->GetGroupID() ); // This will destroy the lobby
			return;
		}

		// If its a practice game, just go back to the UI state
		CTFGSSession *pGSSession = GGCTF()->YieldingGetLockedTFGSSession( pLobby->GetServerID() );
		if ( pGSSession )
		{
			pGSSession->GetSOCache()->RemoveObject( *pLobby );
			GGCTF()->UnlockSteamID( pLobby->GetServerID() );
		}
		m_mapGameServersToLobbies.Remove( pLobby->GetServerID() );
		pLobby->SetServerId( k_steamIDNil );
		pLobby->SetState( CSOTFLobby_State_UI );
		SendGroupStorageAndNetworkUpdate( pLobby );
	}

	UnlockGroupID( pLobby->GetGroupID() );
}

uint32 GetModifiedRank( uint32 nWins, uint32 nInitialSkill, uint32 nRank );

bool CTFLobbyManager::YldCreateLobbyFromParties( const CMatchDescription &description )
{
	VPROF_BUDGET( "YldCreateLobbyFromParties", VPROF_BUDGETGROUP_STEAM );

	// TODO: Stop parties from leaving matchmaking during any yields in this function.  Requires locking multiple parties at once?

	// remove members from their current lobby, if any
	CUtlVector<CSteamID> SteamIDs;
	CUtlString searchKey;
	for ( int t = 0; t < description.teams_size(); t++ )
	{
		for ( int p = 0; p < description.teams( t ).party_ids_size(); p++ )
		{
			CTFParty *pParty = static_cast<CTFParty*>( TFPartyManager()->FindParty( description.teams( t ).party_ids( p ) ) );
			if ( !pParty )
				continue;

			//for ( int m = 0; m < pParty->GetNumMembers() && m < DOTA_MAX_TEAM; m++ )
			for ( int m = 0; m < pParty->GetNumMembers() ; m++ )
			{
				SteamIDs.AddToTail( pParty->GetMember( m ) );
			}

			if ( pParty->Obj().has_search_key() )
			{
				searchKey = pParty->Obj().search_key().c_str();
			}
		}
	}

	// Check if a party is in a lobby already. This should not happen, so fail if it does.
	for ( int i = 0; i < SteamIDs.Count(); i++ )
	{
		CTFLobby *pLobby = static_cast<CTFLobby*>( YldFindAndLockGroupByMemberID( SteamIDs[i] ) );
		if ( pLobby )
		{
			PlayerGroupID_t nLobbyID = pLobby->GetGroupID();
			EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Failed to create a lobby because member %s is already in lobby %016llx\n", SteamIDs[i].Render(), nLobbyID );
			UnlockGroupID( nLobbyID );
			return false;
		}
	}

	CTFLobby *pLobby = static_cast<CTFLobby*>( YldCreateAndLockPlayerGroup() );
	if ( !pLobby )
	{
		return false;
	}

	m_mapGroups.Insert( pLobby->GetGroupID(), pLobby );

	if ( !searchKey.IsEmpty() )
	{
		pLobby->SetSearchKey( searchKey.String() );
	}

	pLobby->SetMatchGroup( description.match_group() );

	// add all party members to the lobby and change their party state
	Assert( description.teams_size() == TF_GC_TEAM_ARRAYSIZE );
	CUtlVector<CSteamID> vecFailedToAddMembers;
	for ( int t = 0; t < TF_GC_TEAM_ARRAYSIZE; t++ )
	{
		//TF_GC_TEAM team = ( t == 0 ? TF_GC_TEAM_GOOD_GUYS : TF_GC_TEAM_BAD_GUYS );
		TF_GC_TEAM team = TF_GC_TEAM_DEFENDERS;;
		//int nSlot = 1;
		for ( int p = 0; p < description.teams( t ).party_ids_size(); p++ )
		{
			CTFParty *pParty = static_cast<CTFParty*>( TFPartyManager()->YldFindAndLockParty( description.teams( t ).party_ids( p ) ) );
			if ( !pParty )
				continue;

			pParty->SetState( CSOTFParty_State_IN_MATCH );

			//for ( int m = 0; m < pParty->GetNumMembers() && m < DOTA_MAX_TEAM; m++ )
			for ( int m = 0; m < pParty->GetNumMembers() ; m++ )
			{
				if ( BYldAddMemberToGroup( pLobby->GetGroupID(), pParty->GetMember( m ) ) )
				{
					EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Successfully added member %s to lobby %016llx\n", pParty->GetMember( m ).Render(), pLobby->GetGroupID() );
					int lobbyMemberIndex = pLobby->GetMemberIndexBySteamID( pParty->GetMember( m ) );
					Assert( lobbyMemberIndex != - 1 );

					if ( lobbyMemberIndex == -1 )
					{
						EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Failed finding member %s to lobby %016llx\n", pParty->GetMember( m ).Render(), pLobby->GetGroupID() );
						vecFailedToAddMembers.AddToTail( pParty->GetMember( m ) );
					}
					else
					{
						pLobby->SetMemberTeam( lobbyMemberIndex, team );
						//pLobby->SetMemberSlot( lobbyMemberIndex, nSlot++ );
						pLobby->SetMemberPartyID( lobbyMemberIndex, pParty->GetGroupID() );

						// @FD Would be awesome
						//CTFUserSession *pUserSession = GGCTF()->FindTFUserSession( pParty->GetMember( m ) );
						//if ( pUserSession != NULL )
						//{
						//	float latitude;
						//	float longitude;
						//	pUserSession->GetGeoLocation( latitude, longitude );
						//	pLobby->SetMemberLatLong( lobbyMemberIndex, latitude, longitude );
						//}
					}
				}
				else
				{
					EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Failed adding member %s to lobby %016llx\n", pParty->GetMember( m ).Render(), pLobby->GetGroupID() );
					vecFailedToAddMembers.AddToTail( pParty->GetMember( m ) );
				}
			}

			TFPartyManager()->SendGroupStorageAndNetworkUpdate( pParty );
			TFPartyManager()->UnlockGroupID( pParty->GetGroupID() );
		}
	}

	// total up the ranks
	uint32 total_rank = 0;
	for ( int p = 0; p < description.parties_size(); ++p )
	{
		for ( int r = 0; r < description.parties( p ).members_size(); ++r )
		{
			total_rank += description.parties( p ).members(r).rank();
		}
	}

	// @FD Dota
	//pLobby->Obj().set_average_rank( total_rank / description.member_count() );

	if ( pLobby->GetNumMembers() != ( int )description.member_count() )
	{
		// This will be converted to an event log entry. Too spammy for an email alert.
		if ( GGCHost()->GetUniverse() != k_EUniversePublic )
		{
			CUtlVector<CUtlString> reportText;
			reportText.AddToTail( CUtlString( CFmtStr( "Lobby size %d", pLobby->GetNumMembers() ) ) );
			GGCTF()->PostAlert( k_EAlertTypeReport, false, "Matchmaking lobby with incorrect size", &reportText, false );
		}

		PlayerGroupID_t nGroupID = pLobby->GetGroupID();
		EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Failed creating lobby %016llx - incorrect size\n", nGroupID );
		YldDestroyGroup( nGroupID );
		UnlockGroupID( nGroupID );
		return false;
	}

	// if we failed to add all members, abort the lobby
	if ( vecFailedToAddMembers.Count() > 0 ) 
	{
		EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Failed to add all members, aborting lobby %016llx\n", pLobby->GetGroupID() );

		CUtlVector<CUtlString> reportText;
		reportText.AddToTail( CUtlString( CFmtStr( "Matchmaking failed for lobby %llu", pLobby->GetGroupID() ) ) );
		for (int i = 0; i < vecFailedToAddMembers.Count(); i++ )
		{
			IPlayerGroup *pOtherGroup = FindGroupByMemberID( vecFailedToAddMembers[i] );
			if ( pOtherGroup )
			{
				reportText.AddToTail( CUtlString( CFmtStr( "  failed to add user %s to the lobby.  He's already in lobby %llu", vecFailedToAddMembers[i].Render(), pOtherGroup->GetGroupID() ) ) );
			}
			else
			{
				reportText.AddToTail( CUtlString( CFmtStr( "  failed to add user %s to the lobby.", vecFailedToAddMembers[i].Render() ) ) );
			}
		}
		GGCTF()->PostAlert( k_EAlertTypeReport, false, "Matchmaking Failed", &reportText, false );

		GCSDK::CGCJobDestroyGroup *pJob = new GCSDK::CGCJobDestroyGroup( GGCTF(), this, pLobby->GetGroupID() );
		pJob->StartJob( NULL );
		UnlockGroupID( pLobby->GetGroupID() );
		return false;
	}

	// Clear the ready state from all members
	for ( int i = 0; i < pLobby->GetNumMembers(); ++i )
	{
		if ( pLobby->GetMemberDetails(i)->ready_state() != TFLobbyReadyState_UNDECLARED )
		{
			pLobby->SetMemberReadyState( i, TFLobbyReadyState_UNDECLARED );
		}
	}

	pLobby->SetLobbyType( CSOTFLobby_LobbyType_MATCH );
	pLobby->SetState( CSOTFLobby_State_SERVERASSIGN );
	AddLobbyToServerSweep( pLobby );

	SendGroupStorageAndNetworkUpdate( pLobby );

	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Successfully created lobby %016llx\n", pLobby->GetGroupID() );
	UnlockGroupID( pLobby->GetGroupID() );
	return true;
}

void CTFLobbyManager::YldOnGroupLoadedFromMemcached( GCSDK::IPlayerGroup *pPlayerGroup )
{
	CTFLobby *pLobby = static_cast<CTFLobby*>( pPlayerGroup );

	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Lobby %016llx YldOnGroupLoadedFromMemcached\n", pLobby->GetGroupID() ) ;
	for ( int i = 0; i < pLobby->GetNumMembers(); ++i )
	{
		EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Lobby %016llx YldOnGroupLoadedFromMemcached Member(%s)\n", pLobby->GetGroupID(), pLobby->GetMember(i).Render() ) ;
	}
	for ( int i = 0; i < pLobby->GetNumLeftMembers(); ++i )
	{
		CSteamID id = pLobby->GetLeftMemberDetails(i)->id();
		EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Lobby %016llx YldOnGroupLoadedFromMemcached LeftMember(%s)\n", pLobby->GetGroupID(), id.Render() ) ;
	}

	CSteamID serverSteamID = pLobby->GetServerID();

	if ( serverSteamID.IsValid() )
	{
		m_mapGameServersToLobbies.InsertOrReplace( serverSteamID, pLobby->GetGroupID() );

		CGCSharedObjectCache *pSOCache = GGCTF()->YieldingGetLockedSOCache( serverSteamID );
		if ( pSOCache )
		{
			pSOCache->AddObject( pPlayerGroup->GetSharedObject() );
			pSOCache->SendAllNetworkUpdates();
			GGCTF()->UnlockSteamID( serverSteamID );
		}
	}

	// If you get a compile time assert here, you added a lobby state, you need to
	// update the switch below
	COMPILE_TIME_ASSERT( CSOTFLobby_State_State_MIN == CSOTFLobby_State_UI &&
						 CSOTFLobby_State_State_MAX == CSOTFLobby_State_SERVERASSIGN );
	switch ( pLobby->GetState() )
	{
	case CSOTFLobby_State_UI :
		break; // no work

	case CSOTFLobby_State_SERVERSETUP :
	case CSOTFLobby_State_SERVERASSIGN :
		{
			// If the lobby was in server setup state, restore it to the list of lobbies looking for servers
			AddLobbyToServerSweep( pLobby );
		}
		break;

	case CSOTFLobby_State_READYUP :
		{
			// If the lobby was in server setup state, restore it to the list of lobbies looking for servers
			ReadyUpLobbyEntry_t &entry = m_readyUpLobbyEntries[ m_readyUpLobbyEntries.AddToTail() ];
			entry.m_LobbyID = pLobby->GetGroupID();
			entry.m_time = Plat_FloatTime();
		}
		break;

	case CSOTFLobby_State_NOTREADY :
		{
			// If the lobby was in server setup state, restore it to the list of lobbies looking for servers
			ReadyUpLobbyEntry_t &entry = m_readyUpFailureLobbyEntries[ m_readyUpFailureLobbyEntries.AddToTail() ];
			entry.m_LobbyID = pLobby->GetGroupID();
			entry.m_time = Plat_FloatTime();
		}
		break;

	case CSOTFLobby_State_RUN :
		break; // nothing here yet

	case CSOTFLobby_State_POSTGAME :
		// Check to see if everyone is gone and purge if needed
		if ( !BDestroyLobbyIfEmpty( pLobby->GetGroupID() ) )
		{
			// lobby may prevent destruction if it's still waiting on match stats
		}
		break;
	}

	BaseClass::YldOnGroupLoadedFromMemcached( pPlayerGroup );
}

void CTFLobbyManager::RemoveLobbyFromPasswordLists( GCSDK::PlayerGroupID_t nGroupID )
{
// @FD No "practice lobbies."  But we might want to allow passworded lobbies at some point
//	mapLobbyToPassword_t::IndexType_t lobbyPasswordIndex = m_mapLobbyToPasswordMap.Find( nGroupID );
//	if ( lobbyPasswordIndex != m_mapLobbyToPasswordMap.InvalidIndex() )
//	{
//		// need to remove ourself
//		mapLobbyToPassword_t::ElemType_t indexIntoPasswordedList = m_mapLobbyToPasswordMap.Element( lobbyPasswordIndex );
//		mapPasswordToLobbyList_t::ElemType_t &lobbyList = m_mapPasswordedPracticeLobbies.Element( indexIntoPasswordedList );
//		lobbyList.FindAndRemove( nGroupID );
//		if ( lobbyList.Count() <= 0 )
//		{
//			m_mapPasswordedPracticeLobbies.RemoveAt( indexIntoPasswordedList );
//		}
//		m_mapLobbyToPasswordMap.RemoveAt( lobbyPasswordIndex );
//	}
}

void CTFLobbyManager::YldOnGroupDestroyed( IPlayerGroup* pPlayerGroup )
{
	CTFLobby *pLobby = dynamic_cast< CTFLobby * >( pPlayerGroup );
	if ( pLobby != NULL )
	{
		EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Lobby %016llx YldOnGroupDestroyed ServerID = %s State = %s MatchID = %u\n", pLobby->GetGroupID(), pLobby->GetServerID().Render(), TF_GameState_Name( pLobby->GetGameState() ).c_str(), pLobby->Obj().match_id() );

		m_mapGameServersToLobbies.Remove( pLobby->GetServerID() );
// @FD
//		m_mapPotentiallyJoinablePracticeLobbies.Remove( pLobby->GetGroupID() );
//		m_mapPotentiallyJoinableTournamentLobbies.Remove( pLobby->GetGroupID() );

		RemoveLobbyFromPasswordLists( pPlayerGroup->GetGroupID() );
//		RemoveAvailableForSourceTV( pLobby );

		// A lobby has been destroyed. If it was attached to a gameserver, remove the object from the server's SO cache.
		CSteamID steamID = pLobby->GetServerID();
		if ( steamID.IsValid() )
		{
			// Remove the server id from this lobby. That way, during destroy, CGCSharedObjectCache::DirtyNetworkObjecField
			// won't try to mark dirty fields associated with a shared object that isn't cached.
			pLobby->SetServerId( k_steamIDNil );			// This will also remove the memcached association between this server and lobby
			CGCSharedObjectCache *pSOCache = GGCTF()->YieldingGetLockedSOCache( steamID );
			if ( pSOCache )
			{
				pSOCache->RemoveObject( *pPlayerGroup->GetSharedObject() );
				pSOCache->SendAllNetworkUpdates();
				GGCTF()->UnlockSteamID( steamID );
			}
		}

// @FD No tournaments in MvM
//		// If it was part of a tournament and we never got results, reset the game state
//		if ( CSOTFLobby_LobbyType_TOURNAMENT == pLobby->GetLobbyType() )
//		{
//			CDOTASDOTournament *pTournament = pLobby->GetTournament();
//			if ( pTournament )
//			{
//				CDOTASDOTournament::Game_t *pGame = pLobby->GetTournamentGame();
//				if ( pGame && 0 == pGame->m_unMatchID && pGame->m_ulLobbyID == pLobby->GetGroupID() )
//				{
//					pTournament->DeleteFromMemcached();
//
//					CSQLAccess sqlAccess;
//					CSchTournamentGame schGame;
//					schGame.m_unTournamentID = pTournament->GetKey();
//					schGame.m_unGameID = pGame->m_unGameID;
//					schGame.m_ulLobbyID = 0;
//
//					DbgVerify( sqlAccess.BYieldingUpdateRecord( schGame, CSET_PK( CSchTournamentGame ), CSET_1_COL( CSchTournamentGame, k_iField_ulLobbyID ) ) );
//
//					pGame->m_ulLobbyID = 0;
//					pTournament->WriteToMemcached();
//					pTournament->SendNetworkUpdates();
//				}
//			}
//		}
	}

	// Give the base class a chance
	BaseClass::YldOnGroupDestroyed( pPlayerGroup );
}

void CTFLobbyManager::YldOnPlayerLeftGroup( IPlayerGroup *pPlayerGroup, const CSteamID& steamIDRemovingMember )
{
	CTFLobby *pLobby = dynamic_cast< CTFLobby * >( pPlayerGroup );
	if ( pLobby != NULL )
	{
		// Check to see if this player is in a party and if all his party members are no longer in the lobby
		CTFParty *pParty = static_cast<CTFParty*>( TFPartyManager()->YldFindAndLockPartyByMemberID( steamIDRemovingMember ) );
		if ( pParty )
		{
			// if the party was IN_MATCH, check to see if we need to return to UI
			if ( pParty->GetState() == CSOTFParty_State_IN_MATCH )
			{
				// We only return if all members are no longer in the lobby
				bool anyStillInLobby = false;
				for ( int i = 0; i < pParty->GetNumMembers(); ++i)
				{
					if ( pLobby->GetMemberIndexBySteamID( pParty->GetMember(i) ) != -1 )
					{
						anyStillInLobby = true;
						break;
					}
				}

				if ( !anyStillInLobby )
				{
					pParty->SetState( CSOTFParty_State_UI );
					TFPartyManager()->SendGroupStorageAndNetworkUpdate( pParty );
				}
			}
			TFPartyManager()->UnlockGroupID( pParty->GetGroupID() );
		}
	}

	// Give the base class a chance
	BaseClass::YldOnPlayerLeftGroup( pPlayerGroup, steamIDRemovingMember );
}

void CTFLobbyManager::YieldingSessionStartPlaying( CGCUserSession *pSession )
{
	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "LobbyManager YieldingSessionStartPlaying(%s)\n", pSession->GetSteamID().Render() ) ;

	BaseClass::YieldingSessionStartPlaying( pSession );
}

void CTFLobbyManager::YieldingSessionStopPlaying( CGCUserSession *pSession )
{
	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "LobbyManager YieldingSessionStopPlaying(%s)\n", pSession->GetSteamID().Render() ) ;

	// If we are shutting down, assuming it will come back
	if ( GGCTF()->GetIsShuttingDown())
	{
		BaseClass::YieldingSessionStopPlaying( pSession );
		return;
	}

	// is this player in a lobby?
	CSteamID steamID = pSession->GetSteamID();
	CTFLobby *pLobby = static_cast<CTFLobby*>( FindGroupByMemberID( steamID ) );
	if ( !pLobby )
		return;

	PlayerGroupID_t nPlayerGroupID = pLobby->GetGroupID();

	// if it's a practice lobby that hasn't launched yet, then leave the lobby when you go offline.  TODO: stop this pushing you out of the lobby when the GC bounces (actually the lobby will be destroyed as all players go offline)
	if ( ( pLobby->GetLobbyType() == CSOTFLobby_LobbyType_PRACTICE || pLobby->GetLobbyType() == CSOTFLobby_LobbyType_TOURNAMENT ) && pLobby->GetState() == CSOTFLobby_State_UI )
	{
		// start a job to leave the group when the lock is available
		GCSDK::CGCJobLeaveGroup *pJob = new GCSDK::CGCJobLeaveGroup( GGCBase(), this, steamID );
		pJob->StartJob( NULL );
	}

	BDestroyLobbyIfEmpty( nPlayerGroupID, pSession->GetSteamID() );

	BaseClass::YieldingSessionStopPlaying( pSession );
}

class CGCJobTimeOutLobby : public CGCJob
{
public:
	CGCJobTimeOutLobby( CGCBase *pGC, PlayerGroupID_t nLobbyID ) : CGCJob( pGC ), m_nLobbyID( nLobbyID )  { }
	virtual bool BYieldingRunGCJob()
	{
		const int nLobbyTimeOut = 15;		// * 2 = timeout duration
		
		bool bDestroyLobby = true;
		for ( int i = 0; i < nLobbyTimeOut; i++ )
		{
			// wait 2 seconds
			BYieldingWaitTime( 2 * k_nMillion );

			// lobby may have been destroyed elsewhere, abort if so
			CTFLobby *pLobby = static_cast<CTFLobby*>( TFLobbyManager()->FindGroup( m_nLobbyID ) );
			if ( !pLobby )
			{
				bDestroyLobby = false;
				break;
			}

			// destroy lobby if it has no server assigned
			CSteamID serverSteamID = pLobby->GetServerID();
			if ( !serverSteamID.IsValid() )
				break;
			
			// did the GS come back? abort if so
			CTFGSSession *pSession = GGCTF()->FindTFGSSession( pLobby->GetServerID() );
			if ( pSession )
			{
				bDestroyLobby = false;
				break;
			}
		}

		// If we are shutting down, assuming it will come back
		if ( GGCTF()->GetIsShuttingDown())
		{
			return true;
		}

		if ( bDestroyLobby )
		{
			// if the lobby is still around, destroy it
			CTFLobby *pLobby = static_cast<CTFLobby*>( TFLobbyManager()->FindGroup( m_nLobbyID ) );
			if ( pLobby )
			{
				CGCJobDestroyGroup *pJob = new CGCJobDestroyGroup( GGCBase(), TFLobbyManager(), pLobby->GetGroupID() );
				pJob->StartJob( NULL );
			}
		}
		return true;
	}
private:
	PlayerGroupID_t m_nLobbyID;
};

void CTFLobbyManager::MemcachedUpdateServerAssocation( PlayerGroupID_t nPlayerGroupID, const CSteamID &steamID )
{
	// treat server as an additional member in memcached
	MemcachedUpdateMemberAssocation( nPlayerGroupID, steamID );
}

void CTFLobbyManager::MemcachedRemoveServerAssocation( PlayerGroupID_t nPlayerGroupID, const CSteamID &steamID )
{
	MemcachedRemoveMemberAssocation( nPlayerGroupID, steamID );
}

void CTFLobbyManager::YieldingSessionStartServer( CGCGSSession *pSession )
{
	mapGameServersToLobbies_t::IndexType_t nIndex = m_mapGameServersToLobbies.Find( pSession->GetSteamID() );
	if ( nIndex == m_mapGameServersToLobbies.InvalidIndex() )
	{
		// could not find a group in memory for this server, see if we can find it in memcached
		CGCJobFindGroupFromMemcached *pJob = new CGCJobFindGroupFromMemcached( GGCBase(), this, pSession->GetSteamID() );
		pJob->StartJob( NULL );
	}

	BaseClass::YieldingSessionStartServer( pSession );
}

void CTFLobbyManager::YieldingSessionStopServer( CGCGSSession *pSession )
{
	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "LobbyManager YieldingSessionStopServer(%s)\n", pSession->GetSteamID().Render() );

	// If we are shutting down, just exit, leave the lobby in memcache
	if ( GGCTF()->GetIsShuttingDown())
	{
		BaseClass::YieldingSessionStopServer( pSession );
		return;
	}

	// is this server in a lobby?
	CTFLobby *pLobby = FindLobbyByServerID( pSession->GetSteamID() );
	if ( pLobby )
	{
		// If you get a compile time assert here, you added a lobby state, you need to
		// update the switch below
		COMPILE_TIME_ASSERT( CSOTFLobby_State_State_MIN == CSOTFLobby_State_UI &&
							 CSOTFLobby_State_State_MAX == CSOTFLobby_State_SERVERASSIGN );
		switch ( pLobby->GetState() )
		{
		case CSOTFLobby_State_UI :
		case CSOTFLobby_State_SERVERSETUP :
		case CSOTFLobby_State_SERVERASSIGN :
		case CSOTFLobby_State_READYUP:
		case CSOTFLobby_State_NOTREADY :
			break; // no work

		case CSOTFLobby_State_RUN :
			{
				// start a job to time the lobby out if the GS doesn't come back
				CGCJobTimeOutLobby *pJob = new CGCJobTimeOutLobby( GGCBase(), pLobby->GetGroupID() );
				pJob->StartJob( NULL );
			}
			break; // nothing here yet

		case CSOTFLobby_State_POSTGAME :
			// Check to see if everyone is gone and purge if needed
			if ( !BDestroyLobbyIfEmpty( pLobby->GetGroupID() ) )
			{
				// lobby may prevent destruction if it's still waiting on match stats
				CGCJobTimeOutLobby *pJob = new CGCJobTimeOutLobby( GGCBase(), pLobby->GetGroupID() );
				pJob->StartJob( NULL );
			}
			break;
		}
	}

	BaseClass::YieldingSessionStopServer( pSession );
}

// Called when server sends a ServerAvailable message after it awakes from hibernation
// after seeing a Lobby object instanced on it
void CTFLobbyManager::ServerAvailable( const CSteamID &serverSteamID )
{
	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Received ServerAvailable from server %s\n", serverSteamID.Render() );

	CTFGSSession *pGSSession = GGCTF()->FindTFGSSession( serverSteamID );
	if ( !pGSSession )
		return;

	CTFLobby *pLobby = TFLobbyManager()->YldFindAndLockLobbyByServerID( serverSteamID );
	if ( !pLobby )
		return;

	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Lobby %016llx ServerAvailable(%s)\n", pLobby->GetGroupID(), serverSteamID.Render() );

	// Make sure this server is the one we assigned and we're in the right state
	if ( pLobby->GetServerID() != serverSteamID )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Received ServerAvailable from unknown server %s\n", serverSteamID.Render() );
		return;
	}

	if ( pLobby->GetState() != CSOTFLobby_State_SERVERSETUP && pLobby->GetState() != CSOTFLobby_State_SERVERASSIGN )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Received ServerAvailable server %s with server in wrong state %s(%d)\n", serverSteamID.Render(), CSOTFLobby::State_Name( pLobby->GetState() ).c_str(), (int)pLobby->GetState() );
		return;
	}

	// Remove this from the PendingServerLobbies() list
	FOR_EACH_VEC( m_PendingServerLobbies, i )
	{
		if ( m_PendingServerLobbies[i].m_LobbyID == pLobby->GetGroupID() )
		{
			m_PendingServerLobbies.Remove( i );
			break;
		}
	}

	netadr_t serverPublicIPAddr( pGSSession->m_unServerPublicIPAddr, pGSSession->m_unServerPort );
	netadr_t serverPrivateIPAddr( pGSSession->m_unServerPrivateIPAddr, pGSSession->m_unServerPort );

	CUtlString connect;
	if ( serverPublicIPAddr.GetIPHostByteOrder() && !serverPublicIPAddr.IsLocalhost() )
	{
		connect += serverPublicIPAddr.ToString();
	}

	if ( serverPublicIPAddr.GetIPHostByteOrder() != serverPrivateIPAddr.GetIPHostByteOrder() && serverPrivateIPAddr.GetIPHostByteOrder() && !serverPrivateIPAddr.IsLocalhost() )
	{
		if (!connect.IsEmpty())
		{
			connect += " ";
		}
		connect += serverPrivateIPAddr.ToString();
	}

	// neither were legal, just fall back to whatever is in publicIP
	if (connect.IsEmpty())
	{
		connect += serverPublicIPAddr.ToString();
	}

	pLobby->SetConnect( connect.String() );

	// If this was an ASSIGN, move to READY
	if ( pLobby->GetState() == CSOTFLobby_State_SERVERASSIGN )
	{
		pLobby->SetState( CSOTFLobby_State_READYUP );
		ReadyUpLobbyEntry_t &entry = m_readyUpLobbyEntries[ m_readyUpLobbyEntries.AddToTail() ];
		entry.m_LobbyID = pLobby->GetGroupID();
		entry.m_time = Plat_FloatTime();
		pLobby->SetReadyUpRemainingTime( dota_mm_readyup_time.GetFloat() );
	}
	else // Server setup lobby, move to RUN
	{
		pLobby->SetState( CSOTFLobby_State_RUN );
	}

	// Now that the lobby has a connect string and is set to run, clients
	// will react to this and connect to the server
	SendGroupStorageAndNetworkUpdate( pLobby );
}

void CTFLobbyManager::SendGroupStorageAndNetworkUpdate( IPlayerGroup *pPlayerGroup )
{
	// update the game server
	CTFLobby *pLobby = static_cast<CTFLobby*>( pPlayerGroup );
	if ( pLobby->GetServerID().IsValid() )
	{
		GCSDK::CGCGSSession *pGSSession = GGCTF()->FindGSSession( pLobby->GetServerID() );
		if ( pGSSession )
		{
			pGSSession->GetSOCache()->SendAllNetworkUpdates();
		}
	}

	BaseClass::SendGroupStorageAndNetworkUpdate( pPlayerGroup );
}

// update list of potentially joining practice and tournament lobbies for quickly sending lists down to clients
void CTFLobbyManager::UpdateJoinableLobbyLists( CTFLobby* pLobby )
{
	VPROF_BUDGET( "UpdateJoinableLobbyLists", VPROF_BUDGETGROUP_STEAM );
	RemoveLobbyFromPasswordLists( pLobby->GetGroupID() );

//	bool bUIState = ( pLobby->GetState() == CSOTFLobby_State_UI );
//	bool bHasPassKey = ( pLobby->Obj().gc_private().has_pass_key() && pLobby->Obj().gc_private().pass_key().c_str()[0] );
//	if ( bHasPassKey && bUIState )
//	{
//		Assert( ( pLobby->GetLobbyType() == CSOTFLobby_LobbyType_PRACTICE ) || ( pLobby->GetLobbyType() == CSOTFLobby_LobbyType_TOURNAMENT ) );
//		mapPasswordToLobbyList_t::IndexType_t passwordedIndex = m_mapPasswordedPracticeLobbies.Find( pLobby->Obj().gc_private().pass_key().c_str() );
//		bool bAlreadyLobbiesWithThisPassword = ( passwordedIndex != m_mapPasswordedPracticeLobbies.InvalidIndex() );
//		if ( !bAlreadyLobbiesWithThisPassword )
//		{
//			passwordedIndex = m_mapPasswordedPracticeLobbies.Insert( pLobby->Obj().gc_private().pass_key().c_str() );
//		}
//
//		mapPasswordToLobbyList_t::ElemType_t &lobbyList = m_mapPasswordedPracticeLobbies.Element( passwordedIndex );
//		lobbyList.AddToTail( pLobby->GetGroupID() );
//		m_mapLobbyToPasswordMap.Insert( pLobby->GetGroupID(), passwordedIndex );
//	}

//	// should this lobby be added/removed from the practice lobby list?
//	bool bPotentialPracticeLobby = ( !bHasPassKey && ( pLobby->GetLobbyType() == CSOTFLobby_LobbyType_PRACTICE ) && bUIState );
//	mapPlayerGroups_t::IndexType_t practiceIndex = m_mapPotentiallyJoinablePracticeLobbies.Find( pLobby->GetGroupID() );
//	bool bInPracticeList = ( practiceIndex != m_mapPotentiallyJoinablePracticeLobbies.InvalidIndex() );
//	if ( bPotentialPracticeLobby && !bInPracticeList )
//	{
//		m_mapPotentiallyJoinablePracticeLobbies.Insert( pLobby->GetGroupID(), pLobby );
//	}
//	else if ( !bPotentialPracticeLobby && bInPracticeList )
//	{
//		m_mapPotentiallyJoinablePracticeLobbies.RemoveAt( practiceIndex );
//	}

//	// should this lobby be added/removed from the tournament lobby list?
//	bool bPotentialTournamentLobby = ( !bHasPassKey && ( pLobby->GetLobbyType() == CSOTFLobby_LobbyType_TOURNAMENT ) && bUIState );
//	mapPlayerGroups_t::IndexType_t tournamentIndex = m_mapPotentiallyJoinableTournamentLobbies.Find( pLobby->GetGroupID() );
//	bool bInTournamentList = ( tournamentIndex != m_mapPotentiallyJoinableTournamentLobbies.InvalidIndex() );
//	if ( bPotentialTournamentLobby && !bInTournamentList )
//	{
//		m_mapPotentiallyJoinableTournamentLobbies.Insert( pLobby->GetGroupID(), pLobby );
//	}
//	else if ( !bPotentialTournamentLobby && bInTournamentList )
//	{
//		m_mapPotentiallyJoinableTournamentLobbies.RemoveAt( tournamentIndex );
//	}
}


bool CTFLobbyManager::BDestroyLobbyIfEmpty( PlayerGroupID_t nLobbyID, const CSteamID &steamIDExcludePlayer )
{
	CTFLobby *pLobby = static_cast<CTFLobby*>( FindGroup( nLobbyID ) );
	if ( !pLobby )
		return false;

	// This will only destroy the lobby if its in the POSTGAME start
	// it's to be called as players leave the game when its finished
	// server should kick them off after a while too
	if ( pLobby->GetState() != CSOTFLobby_State_POSTGAME && pLobby->GetState() != CSOTFLobby_State_UI )
	{
		return false;
	}

	// this lobby hasn't submitted match history yet, so don't destroy it
	if ( pLobby->GetState() == CSOTFLobby_State_POSTGAME && pLobby->Obj().match_id() == 0 && pLobby->ShouldStoreMatchHistory() )
	{
		return false;
	}

	// check if the lobby has nobody left online when this player leaves
	int nOtherPlayersOnline = 0;
	for ( int i = 0; i < pLobby->GetNumMembers(); i++ )
	{
		if ( pLobby->GetMember( i ) == steamIDExcludePlayer )
			continue;

		if ( pLobby->GetState() == CSOTFLobby_State_UI || pLobby->IsMemberConnected( i ) )
		{
			CGCUserSession *pMemberSession = GGCBase()->FindUserSession( pLobby->GetMember( i ) );
			if ( pMemberSession )
			{
				nOtherPlayersOnline++;
			}
		}
	}

	if ( nOtherPlayersOnline <= 0 )
	{
		GCSDK::CGCJobDestroyGroup *pJob = new GCSDK::CGCJobDestroyGroup( GGCBase(), this, pLobby->GetGroupID() );
		pJob->StartJob( NULL );
		return true;
	}
	return false;
}

CTFLobby* CTFLobbyManager::FindLobbyByServerID( const CSteamID &serverSteamID )
{
	mapGameServersToLobbies_t::IndexType_t nIndex = m_mapGameServersToLobbies.Find( serverSteamID );
	if ( nIndex == m_mapGameServersToLobbies.InvalidIndex() )
		return NULL;

	return static_cast< CTFLobby* >( FindGroup(m_mapGameServersToLobbies.Element( nIndex ) ) );
}

CTFLobby* CTFLobbyManager::YldFindAndLockLobbyByServerID( const CSteamID &serverSteamID )
{
	CTFLobby *pLobby = FindLobbyByServerID( serverSteamID );
	if ( !pLobby )
		return NULL;

	pLobby = static_cast<CTFLobby*>( YldFindAndLockGroup( pLobby->GetGroupID() ) );
	if ( !pLobby )
		return NULL;

	return pLobby;
}

void CTFLobbyManager::YldOnMatchSignOut( const CSteamID &steamID, uint32 unMatchID, uint32 unReplaySalt )
{
	CTFLobby *pLobby = YldFindAndLockLobbyByServerID( steamID );
	if ( !pLobby )
		return;

// @FD No player reports in MvM right now
//	// do any pending player reports need to know about this matchID?
//	if ( unMatchID != 0 )
//	{
//		CUtlVector<CLobbyPendingPlayerReport> reports;
//		for ( int i = 0; i < pLobby->Obj().pending_player_reports_size(); i++ )
//		{
//			reports.AddToTail( pLobby->Obj().pending_player_reports( i ) );
//		}
//		pLobby->Obj().clear_pending_player_reports();
//		for ( int i = 0; i < reports.Count(); i++ )
//		{
//			YldUpdatePlayerReportWithMatchID( reports[i].account_id(), reports[i].date(), pLobby->GetGroupID(), unMatchID );
//		}
//
//		pLobby->Obj().set_match_id( unMatchID );
//	}

	if ( unReplaySalt != 0 )
	{
		pLobby->Obj().set_replay_salt( unReplaySalt );
	}

	// set lobby to finish state.  
	pLobby->SetState( CSOTFLobby_State_POSTGAME );
	SendGroupStorageAndNetworkUpdate( pLobby );
	BDestroyLobbyIfEmpty( pLobby->GetGroupID() );
}


void CTFLobbyManager::YldUpdateConnectedPlayers( const CSteamID &serverSteamID, CMsgConnectedPlayers *pConnectedPlayers )
{
	CTFLobby *pLobby = YldFindAndLockLobbyByServerID( serverSteamID );
	if ( !pLobby )
		return;

	PlayerGroupID_t nLobbyID = pLobby->GetGroupID();

	// Init a lookup table to make searching fast
	CUtlHashtable<uint32, const CMsgConnectedPlayers_Player *> mapAccountIDToPlayerIndex;
	for ( int i = 0; i < pConnectedPlayers->players_size(); i++ )
	{
		mapAccountIDToPlayerIndex.Insert( CSteamID( pConnectedPlayers->players( i ).steam_id() ).GetAccountID(), &pConnectedPlayers->players( i ) );
	}
	
	// if the game is over, anyone not connected should be moved to the 'left_members' list
	if ( pLobby->GetState() == CSOTFLobby_State_POSTGAME )
	{
		for ( int i = pLobby->GetNumMembers() - 1; i >= 0; i-- )
		{
			UtlHashHandle_t iMapIndex = mapAccountIDToPlayerIndex.Find( pLobby->GetMember( i ).GetAccountID() );
			if ( !mapAccountIDToPlayerIndex.IsValidHandle( iMapIndex ) )
			{
				CSteamID steamIDMember = pLobby->GetMember( i );
				pLobby->CopyMemberToLeftList( i );
				YldRemoveMemberFromGroup( nLobbyID, steamIDMember );
			}
		}
	}
	else
	{
		// game is not over, just set their connected/disconnected flag
		for ( int i = pLobby->GetNumMembers() - 1; i >= 0; i-- )
		{
			UtlHashHandle_t iMapIndex = mapAccountIDToPlayerIndex.Find( pLobby->GetMember( i ).GetAccountID() );
			bool bConnected = mapAccountIDToPlayerIndex.IsValidHandle( iMapIndex );
//			if ( bConnected )
//			{
//				pLobby->SetMemberHeroID( i, mapAccountIDToPlayerIndex[iMapIndex]->hero_id() );
//			}

			if ( bConnected != pLobby->IsMemberConnected( i ) )
			{
				pLobby->SetMemberConnected( i, bConnected );
			}
		}
	}

	if ( pLobby->GetGameState() != pConnectedPlayers->game_state() )
	{
		pLobby->SetGameState( pConnectedPlayers->game_state() );
	}

	if ( pLobby->GetNumSpectators() != (int)pConnectedPlayers->num_spectators() )
	{
		pLobby->SetNumSpectators( pConnectedPlayers->num_spectators() );
	}

//	if ( pLobby->GetTowerState() != (int)pConnectedPlayers->tower_state() )
//	{
//		pLobby->SetTowerState( pConnectedPlayers->tower_state() );
//	}

	SendGroupStorageAndNetworkUpdate( pLobby );
	BDestroyLobbyIfEmpty( nLobbyID );
}

void CTFLobbyManager::YldRequestAbandonCurrentGame( const CSteamID &steamID )
{
	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "LobbyManager YldRequestAbandonCurrentGame(%s)\n", steamID.Render() );

	CTFLobby *pLobby = static_cast<CTFLobby*>( YldFindAndLockGroupByMemberID( steamID ) );
	if ( !pLobby )
		return;

	// If we were in server assign, go back to find without this dude
	int iMemberIndex = pLobby->GetMemberIndexBySteamID( steamID );
	if ( pLobby->GetState() == CSOTFLobby_State_SERVERASSIGN )
	{
		for ( int m = 0; m < pLobby->GetNumMembers(); ++m )
		{
			if ( m == iMemberIndex )
			{
				pLobby->SetMemberReadyState( m, TFLobbyReadyState_DECLINED );
			}
			else
			{
				pLobby->SetMemberReadyState( m, TFLobbyReadyState_ACCEPTED );
			}
		}

		// Remove it from m_PendingServerLobbies
		FOR_EACH_VEC( m_PendingServerLobbies, i )
		{
			if ( m_PendingServerLobbies[i].m_LobbyID == pLobby->GetGroupID() )
			{
				m_PendingServerLobbies.Remove(i);
				break;
			}
		}

		YldFailLobbyReady( pLobby->GetGroupID() );
		return;
	}

	pLobby->CopyMemberToLeftList( iMemberIndex );
	YldRemoveMemberFromGroup( pLobby->GetGroupID(), steamID );
	// if no one left, set it to POSTGAME so it will get cleaned
	if ( pLobby->GetNumMembers() == 0 && pLobby->GetState() == CSOTFLobby_State_RUN )
	{
		pLobby->SetState( CSOTFLobby_State_POSTGAME );
	}

	SendGroupStorageAndNetworkUpdate( pLobby );
	BDestroyLobbyIfEmpty( pLobby->GetGroupID() );
}

void CTFLobbyManager::YldOnPlayerJoinedGroup( IPlayerGroup *pPlayerGroup, const CSteamID& steamIDNewMember )
{
	BaseClass::YldOnPlayerJoinedGroup( pPlayerGroup, steamIDNewMember );

	CTFLobby *pLobby = static_cast<CTFLobby*>( pPlayerGroup );
	CAccountDetails *pDetails = GGCBase()->YieldingGetAccountDetails( steamIDNewMember );
	if ( pDetails )
	{
		pLobby->SetMemberName( pLobby->GetMemberIndexBySteamID( steamIDNewMember ), pDetails->GetPersonaName() );
	}
}

//void CTFLobbyManager::YldRequestTutorialLobbyCreateAndLaunch( const CSteamID &steamIDLobbyLeader, const char *szSearchKey, uint32 unTutorialLesson )
//{
//	// can't create a lobby if you're already in a lobby
//	if ( FindGroupByMemberID( steamIDLobbyLeader ) )
//		return;
//
//	// can't create the lobby if you're still waiting for memcached
//	if ( IsPlayerWaitingForMemcache( steamIDLobbyLeader ) )
//	{
//		return;
//	}
//
//	// can't create a lobby if you're matchmaking
//	CTFParty *pParty = static_cast<CTFParty*>( TFPartyManager()->FindGroupByMemberID( steamIDLobbyLeader ) );
//	if ( pParty && pParty->GetState() == CSOTFParty_State_FINDING_MATCH )
//		return;
//
//	// create a new lobby
//	CTFLobby *pLobby = static_cast<CTFLobby*>( YldCreateAndLockPlayerGroup() );
//	PlayerGroupID_t nGroupID = pLobby->GetGroupID();
//	m_mapGroups.Insert( nGroupID, pLobby );
//	if ( !BYldAddMemberToGroup( nGroupID, steamIDLobbyLeader ) )
//	{
//		YldDestroyGroup( nGroupID );
//		return;
//	}
//	int iMemberIndex = pLobby->GetMemberIndexBySteamID( steamIDLobbyLeader );
//	pLobby->SetLeader( steamIDLobbyLeader );
//	pLobby->SetMemberTeam( iMemberIndex, TF_GC_TEAM_GOOD_GUYS );
//	pLobby->SetMemberSlot( iMemberIndex, 1 );
//	pLobby->SetLobbyType( CSOTFLobby_LobbyType_TUTORIAL );
//	pLobby->SetSearchKey( szSearchKey );
//	pLobby->SetTutorialLesson( unTutorialLesson );
//	pLobby->SetState( CSOTFLobby_State_SERVERSETUP );
//	AddLobbyToServerSweep( pLobby );
//
//	SendGroupStorageAndNetworkUpdate( pLobby );
//}
//
//bool CTFLobbyManager::BYldRequestPracticeLobbyCreate( const CSteamID &steamIDLobbyLeader, const char *szSearchKey, const char *szPassKey, bool bTournamentGame, uint32 unTournamentID, uint16 unTournamentGameID )
//{
//	// can't create a lobby if you're already in a lobby
//	if ( FindGroupByMemberID( steamIDLobbyLeader ) )
//		return false;
//
//	// can't create the lobby if you're still waiting for memcached
//	if ( IsPlayerWaitingForMemcache( steamIDLobbyLeader ) )
//	{
//		return false;
//	}
//
//	// can't create a lobby if you're matchmaking
//	CTFParty *pParty = static_cast<CTFParty*>( TFPartyManager()->FindGroupByMemberID( steamIDLobbyLeader ) );
//	if ( pParty && pParty->GetState() == CSOTFParty_State_FINDING_MATCH )
//		return false;
//
//	// If this is a tournament make sure it's an available game
//	CSDORef<CDOTASDOTournament> hRef;
//	CDOTASDOTournament::Game_t *pGame = NULL;
//	if ( bTournamentGame )
//	{
//		// Check that the tournament and game exists
//		if ( !GSDOCache().BYldLoadSDO( &hRef, unTournamentID ) )
//			return false;
//
//		// make sure the game hasn't already been started and that both teams are set
//		pGame = hRef->FindGame( unTournamentGameID );
//		if ( !pGame || pGame->m_ulLobbyID != 0 || pGame->m_unMatchID != 0 || pGame->m_unGoodTeamID == 0 || pGame->m_unBadTeamID == 0 )
//			return false;
//
//		// make sure you have the right to start the game (admin or ref only)
//		if ( dota_tournament_restrictions.GetBool() )
//		{
//			if ( !hRef->BUserOnTeam( steamIDLobbyLeader, DOTA_TOURNAMENT_TEAM_ADMIN ) &&
//				!CDOTASDOBetaParticipation::BYldUserHasFlag( steamIDLobbyLeader, DOTA_ACCESS_TOURNAMENT_ADMIN ) )
//				return false;
//		}
//	}
//
//	// create a new lobby
//	CTFLobby *pLobby = static_cast<CTFLobby*>( YldCreateAndLockPlayerGroup() );
//	PlayerGroupID_t nGroupID = pLobby->GetGroupID();
//	m_mapGroups.Insert( nGroupID, pLobby );
//	if ( !BYldAddMemberToGroup( nGroupID, steamIDLobbyLeader ) )
//	{
//		YldDestroyGroup( nGroupID );
//		return false;
//	}
//	int iMemberIndex = pLobby->GetMemberIndexBySteamID( steamIDLobbyLeader );
//	pLobby->SetLeader( steamIDLobbyLeader );
//#ifdef ALLOCATE_TO_SMALLEST_TEAM
//	pLobby->SetMemberTeam( iMemberIndex, TF_GC_TEAM_GOOD_GUYS );
//	pLobby->SetMemberSlot( iMemberIndex, 1 );
//#else
//	pLobby->SetMemberTeam( iMemberIndex, TF_GC_TEAM_PLAYER_POOL );
//	pLobby->SetMemberSlot( iMemberIndex, 1 );
//#endif
//	pLobby->SetLobbyType( bTournamentGame ? CSOTFLobby_LobbyType_TOURNAMENT : CSOTFLobby_LobbyType_PRACTICE );
//	pLobby->SetState( CSOTFLobby_State_UI );
//	pLobby->SetSearchKey( szSearchKey );
//	pLobby->SetPassKey( szPassKey );
//
//	if ( bTournamentGame )
//	{
//		hRef->DeleteFromMemcached();
//
//		CSQLAccess sqlAccess;
//		CSchTournamentGame schGame;
//		schGame.m_unTournamentID = unTournamentID;
//		schGame.m_unGameID = unTournamentGameID;
//		schGame.m_ulLobbyID = nGroupID;
//
//		Assert( pGame );
//		if ( !pGame || 
//			 !sqlAccess.BYieldingUpdateRecord( schGame, CSET_PK( CSchTournamentGame ), CSET_1_COL( CSchTournamentGame, k_iField_ulLobbyID ) ) )
//		{
//			YldDestroyGroup( nGroupID );
//			return false;
//		}
//
//		pLobby->SetTournament( hRef );
//		pLobby->SetTournamentGameID( unTournamentGameID );
//
//		pGame->m_ulLobbyID = nGroupID;
//		hRef->WriteToMemcached();
//		hRef->SendNetworkUpdates();
//	}
//
//	SendGroupStorageAndNetworkUpdate( pLobby );
//	return true;
//}
//
//bool CTFLobbyManager::BYldRequestPracticeLobbySetTeamSlot( const CSteamID &steamID, GCSDK::CProtoBufMsg<CMsgPracticeLobbySetTeamSlot> &msg )
//{
//	CTFLobby *pLobby = static_cast<CTFLobby*>( YldFindAndLockGroupByMemberID( steamID ) );
//	if ( !pLobby )
//		return false;
//
//	if ( ( pLobby->GetLobbyType() != CSOTFLobby_LobbyType_PRACTICE && pLobby->GetLobbyType() != CSOTFLobby_LobbyType_TOURNAMENT ) || pLobby->GetState() != CSOTFLobby_State_UI )
//		return false;
//
//	int iMemberIndex = pLobby->GetMemberIndexBySteamID( steamID );
//	if ( msg.Body().team() == TF_GC_TEAM_PLAYER_POOL )
//	{
//		pLobby->SetMemberTeam( iMemberIndex, TF_GC_TEAM_PLAYER_POOL );
//		pLobby->SetMemberSlot( iMemberIndex, 0 );		// player pool doesn't use slot, just shows all player pool members in a contiguous list
//	}
//	else
//	{
//		// check team is valid
//		if ( msg.Body().team() != TF_GC_TEAM_GOOD_GUYS && msg.Body().team() != TF_GC_TEAM_BAD_GUYS && msg.Body().team() != TF_GC_TEAM_BROADCASTER )
//			return false;
//
//		// if this a tournament, check that the user is allowed on that team
//		if ( pLobby->GetLobbyType() == CSOTFLobby_LobbyType_TOURNAMENT )
//		{
//			if ( !pLobby->AssertValidTournament() )
//				return false;
//
//			if ( dota_tournament_restrictions.GetBool() )
//			{
//				if ( msg.Body().team() == TF_GC_TEAM_BROADCASTER )
//				{
//					if ( !pLobby->GetTournament()->BUserOnTeam( steamID, DOTA_TOURNAMENT_TEAM_BROADCASTERS ) &&
//						 !CDOTASDOBetaParticipation::BYldUserHasFlag( steamID, DOTA_ACCESS_TOURNAMENT_ADMIN ) )
//						return false;
//				}
//				else
//				{
//					CDOTASDOTournament::Game_t *pGame = pLobby->GetTournamentGame();
//					if ( !pLobby->GetTournament()->BUserOnTeam( steamID, msg.Body().team() == TF_GC_TEAM_GOOD_GUYS ? pGame->m_unGoodTeamID : pGame->m_unBadTeamID ) )
//						return false;
//				}
//			}
//		}
//
//		// valid slot?  Slots go from 1 to 10 (0 is no assigned slot)
//		if ( msg.Body().slot() <= 0 || msg.Body().slot() > ( DOTA_MAX_TEAM * 2 ) )
//			return false;
//
//		// check slot is free
//		for ( int m = 0; m < pLobby->GetNumMembers(); m++ )
//		{
//			const CTFLobbyMember *pMember = pLobby->GetMemberDetails( m );
//			if ( !pMember )
//				continue;
//
//			// slot taken?
//			if ( pMember->team() == msg.Body().team() && pMember->slot() == msg.Body().slot() )
//				return false;
//		}
//
//		// allow the change
//		pLobby->SetMemberTeam( iMemberIndex, msg.Body().team() );
//		pLobby->SetMemberSlot( iMemberIndex, msg.Body().slot() );
//	}
//
//	SendGroupStorageAndNetworkUpdate( pLobby );
//	return true;
//}
//
//bool CTFLobbyManager::BYldRequestPracticeLobbyKick( const CSteamID &steamID, GCSDK::CProtoBufMsg<CMsgPracticeLobbyKick> &msg )
//{
//	CTFLobby *pLobby = static_cast<CTFLobby*>( YldFindAndLockGroupByMemberID( steamID ) );
//	if ( !pLobby )
//		return false;
//
//	if ( ( pLobby->GetLobbyType() != CSOTFLobby_LobbyType_PRACTICE && pLobby->GetLobbyType() != CSOTFLobby_LobbyType_TOURNAMENT ) || pLobby->GetState() != CSOTFLobby_State_UI )
//		return false;
//
//	// Only the lobby leader can kick
//	if ( pLobby->GetLeader() != steamID )
//		return false;
//
//	// Make sure we are kicking from an appropriate team
//	if ( msg.Body().team() != TF_GC_TEAM_GOOD_GUYS && msg.Body().team() != TF_GC_TEAM_BAD_GUYS && msg.Body().team() != TF_GC_TEAM_BROADCASTER )
//		return false;
//
//	// Find the player in this team and slot
//	const CTFLobbyMember *pMemberToKick = NULL;
//	for ( int m = 0; m < pLobby->GetNumMembers(); m++ )
//	{
//		const CTFLobbyMember *pMember = pLobby->GetMemberDetails( m );
//		if ( !pMember )
//			continue;
//
//		if ( pMember->team() == msg.Body().team() && pMember->slot() == msg.Body().slot() )
//		{
//			pMemberToKick = pMember;
//			break;
//		}
//	}
//	if ( !pMemberToKick )
//		return false;
//	
//	// Get this member's Steam ID.
//	CSteamID steamIDToKick( pMemberToKick->id() );	
//
//	// You can't kick yourself.
//	if ( steamIDToKick == steamID )
//		return false;
//	
//	YldRequestKickFromGroup( steamID, steamIDToKick );
//
//	// Tell the user that they got kicked
//	CProtoBufMsg<CMsgGCError> errorMsg( k_EMsgGCError );
//	errorMsg.Body().set_error_text( CFmtStr( "You were kicked from the game lobby by the lobby leader." ) );
//	GGCBase()->BSendGCMsgToClient( steamIDToKick, errorMsg );
//
//	return true;
//}
//
//bool CTFLobbyManager::BYldRequestPracticeLobbyLeave( const CSteamID &steamID )
//{
//	CTFLobby *pLobby = static_cast<CTFLobby*>( YldFindAndLockGroupByMemberID( steamID ) );
//	if ( !pLobby )
//		return false;
//
//	if ( ( pLobby->GetLobbyType() != CSOTFLobby_LobbyType_PRACTICE && pLobby->GetLobbyType() != CSOTFLobby_LobbyType_TOURNAMENT ) || pLobby->GetState() != CSOTFLobby_State_UI )
//		return false;
//
//	return BYldRequestLeaveGroup( steamID );
//}
//
//bool CTFLobbyManager::BYldRequestPracticeLobbyLaunch( const CSteamID &steamID, CProtoBufMsg<CMsgPracticeLobbyLaunch> &msg )
//{
//	CTFLobby *pLobby = static_cast<CTFLobby*>( YldFindAndLockGroupByMemberID( steamID ) );
//	if ( !pLobby )
//		return false;
//
//	if ( ( pLobby->GetLobbyType() != CSOTFLobby_LobbyType_PRACTICE && pLobby->GetLobbyType() != CSOTFLobby_LobbyType_TOURNAMENT ) || pLobby->GetState() != CSOTFLobby_State_UI )
//		return false;
//
//	if ( pLobby->GetLeader() != steamID )
//		return false;
//
//	PlayerGroupID_t nLobbyID = pLobby->GetGroupID();
//
//	// remove anyone not assigned to a valid team
//	for ( int m = pLobby->GetNumMembers() - 1; m >= 0; m-- )
//	{
//		const CTFLobbyMember *pMember = pLobby->GetMemberDetails( m );
//		if ( !pMember )
//			continue;
//
//		// valid teams
//		if ( pMember->team() == TF_GC_TEAM_GOOD_GUYS || pMember->team() == TF_GC_TEAM_BAD_GUYS || pMember->team() == TF_GC_TEAM_BROADCASTER )
//			continue;
//
//		// player pool team is used for referees in both tournament + practice lobbies
//		if ( pMember->team() == TF_GC_TEAM_PLAYER_POOL )
//			continue;
//
//		// boot the member
//		YldRemoveMemberFromGroup( nLobbyID, pMember->id() );
//	}
//
//	YldDestroyGroupIfEmpty( nLobbyID );
//	if ( !FindGroup( nLobbyID ) )
//		return false;
//
//	// Get location information for everyone in the lobby
//	{
//		CUtlVector<CSteamID> vecSteamIds;
//		vecSteamIds.EnsureCapacity( pLobby->GetNumMembers() );
//
//		for ( int i = 0; i < pLobby->GetNumMembers(); ++i )
//		{
//			vecSteamIds.AddToTail( pLobby->GetMember(i) );
//		}
//
//		GGCTF()->BYieldingUpdateGeoLocation( vecSteamIds );
//	}
//
//	for ( int i = 0; i < pLobby->GetNumMembers(); ++i )
//	{
//		const CSteamID memberSteamID = pLobby->GetMember(i);
//		CTFUserSession *pUserSession = GGCTF()->FindTFUserSession( memberSteamID );
//		if( pUserSession )
//		{
//			float latitude;
//			float longitude;
//			pUserSession->GetGeoLocation( latitude, longitude );
//			pLobby->SetMemberLatLong( i, latitude, longitude );
//		}
//	}
//
//	pLobby->SetState( CSOTFLobby_State_SERVERSETUP );
//	AddLobbyToServerSweep( pLobby );
//
//	SendGroupStorageAndNetworkUpdate( pLobby );
//	return true;
//}
//
//// sends a list of practice lobbies to the specified user
//bool CTFLobbyManager::BYldRequestPracticeLobbyList( const CSteamID &steamID, bool bTournamentGames, const char *szPassKey, CProtoBufMsg<CMsgPracticeLobbyListResponse> &msgResponse )
//{
//	if ( dota_no_practice_lobby_list.GetBool() )
//		return false;
//
//	// See if we're already working on a request for this id, if so ignore the dupe
//	PracticeLobbyListActiveMap_t::IndexType_t nIndex = m_practiceLobbyListActiveMap.Find( steamID );
//	if ( nIndex != m_practiceLobbyListActiveMap.InvalidIndex() )
//	{
//		return false;
//	}
//
//	//MAKE SURE YOU REMOVE BEFORE YOU RETURN FORM TIHS FUNCTION
//	//WE WILL CLEAN THIS UP LATER!!!!
//	m_practiceLobbyListActiveMap.Insert( steamID );
//
//	bool bTournamentAdmin = CDOTASDOBetaParticipation::BYldUserHasFlag( steamID, DOTA_ACCESS_TOURNAMENT_ADMIN );
//	msgResponse.Body().set_tournament_games( bTournamentGames );
//	int nResultCount = 0;
//	const int nMaxResultCount = 5;
//
//	// requesting lobbies that match a specific pass key?
//	if ( szPassKey && szPassKey[0] )
//	{
//		mapPasswordToLobbyList_t::IndexType_t index = m_mapPasswordedPracticeLobbies.Find( szPassKey );
//		if ( index == m_mapPasswordedPracticeLobbies.InvalidIndex() )
//		{
//			// no lobbies with this password, just return an empty list
//			m_practiceLobbyListActiveMap.Remove( steamID );
//			return true;
//		}
//
//		mapPasswordToLobbyList_t::ElemType_t &lobbyList = m_mapPasswordedPracticeLobbies.Element( index );
//		for ( int i = 0; i < lobbyList.Count() && nResultCount < nMaxResultCount; i++ )
//		{
//			CTFLobby *pLobby = static_cast<CTFLobby*>( TFLobbyManager()->FindGroup( lobbyList[i] ) );
//			if ( !pLobby )
//				continue;
//
//			if ( bTournamentGames && pLobby->GetLobbyType() != CSOTFLobby_LobbyType_TOURNAMENT )
//				continue;
//			if ( !bTournamentGames && pLobby->GetLobbyType() != CSOTFLobby_LobbyType_PRACTICE )
//				continue;
//
//			if ( !pLobby->BCanJoinPracticeLobby( steamID, bTournamentAdmin ) )
//				continue;
//
//			CMsgPracticeLobbyListResponseEntry* pEntry = msgResponse.Body().add_lobbies();
//			pEntry->set_id( lobbyList[i] );
//
//			CUtlString sPlayers;
//			for( int p = 0; p < pLobby->GetNumMembers(); p++ )
//			{
//				const CTFLobbyMember *pMember = pLobby->GetMemberDetails( p );
//				if ( !pMember )
//					continue;
//
//				if ( p > 0 )
//				{
//					sPlayers += ", ";
//				}
//				sPlayers += pMember->name().c_str();
//			}
//			pEntry->set_players( sPlayers.Get() );
//
//			if ( bTournamentGames )
//			{
//				pEntry->set_tournament_id( pLobby->GetTournamentID() );
//				pEntry->set_tournament_game_id( pLobby->GetTournamentGameID() );
//			}
//
//			nResultCount++;
//		}
//	}
//
//	// return lobbies
//	mapPlayerGroups_t &lobbyList = bTournamentGames ? m_mapPotentiallyJoinableTournamentLobbies : m_mapPotentiallyJoinablePracticeLobbies;
//	for( mapPlayerGroups_t::IndexType_t i = lobbyList.FirstInorder(); i != lobbyList.InvalidIndex() && nResultCount < nMaxResultCount; i = lobbyList.NextInorder( i ) )
//	{
//		CTFLobby *pLobby = static_cast<CTFLobby*>( lobbyList.Element( i ) );
//		if ( !pLobby )
//			continue;
//
//		if ( !pLobby->BCanJoinPracticeLobby( steamID, bTournamentAdmin ) )
//			continue;
//
//		CMsgPracticeLobbyListResponseEntry* pEntry = msgResponse.Body().add_lobbies();
//		pEntry->set_id( pLobby->GetGroupID() );
//
//		CUtlString sPlayers;
//		for( int p = 0; p < pLobby->GetNumMembers(); p++ )
//		{
//			const CTFLobbyMember *pMember = pLobby->GetMemberDetails( p );
//			if ( !pMember )
//				continue;
//
//			if ( p > 0 )
//			{
//				sPlayers += ", ";
//			}
//			sPlayers += pMember->name().c_str();
//		}
//		pEntry->set_players( sPlayers.Get() );
//
//		if ( bTournamentGames )
//		{
//			pEntry->set_tournament_id( pLobby->GetTournamentID() );
//			pEntry->set_tournament_game_id( pLobby->GetTournamentGameID() );
//		}
//
//		nResultCount++;
//	}
//
//	if ( dota_fake_lobbies.GetInt() > 0 )
//	{
//		int nFakeGames = dota_fake_lobbies.GetInt();
//		for ( int i = 0; i < nFakeGames; i++ )
//		{
//			CMsgPracticeLobbyListResponseEntry* pEntry = msgResponse.Body().add_lobbies();
//			pEntry->set_id( 1000 + i );
//
//			CUtlString sPlayers;
//			for ( int p = 0; p < DOTA_MAX_TEAM * 2; p++ )
//			{
//				if ( p > 0 )
//				{
//					sPlayers += ", ";
//				}
//				sPlayers += CFmtStr( "%d:player%d", i, p );
//			}
//			pEntry->set_players( sPlayers.Get() );
//
//			if ( bTournamentGames )
//			{
//				pEntry->set_tournament_id( DOTA_GAMESCOM_TOURNAMENT_ID );
//				pEntry->set_tournament_game_id( 1000 + i );
//			}
//		}
//	}
//
//	m_practiceLobbyListActiveMap.Remove( steamID );
//
//	return true;
//}
//
//bool CTFLobbyManager::BYldRequestPracticeLobbyJoin( const CSteamID &steamID, GCSDK::PlayerGroupID_t nLobbyID )
//{
//	if ( !steamID.IsValid() || !steamID.BIndividualAccount() )
//		return false;
//
//	// check if user is already in a lobby
//	IPlayerGroup* pOtherGroup = FindGroupByMemberID( steamID );
//	if ( pOtherGroup )
//		return false;
//
//	// can't create the lobby if you're still waiting for memcached
//	if ( IsPlayerWaitingForMemcache( steamID ) )
//	{
//		return false;
//	}
//
//	// can't join a lobby if you're matchmaking
//	CTFParty *pParty = static_cast<CTFParty*>( TFPartyManager()->FindGroupByMemberID( steamID ) );
//	if ( pParty && pParty->GetState() == CSOTFParty_State_FINDING_MATCH )
//		return false;
//
//	CTFLobby* pPlayerGroup = static_cast<CTFLobby*>( YldFindAndLockGroup( nLobbyID ) );
//	if ( !pPlayerGroup )
//		return false;
//
//	// remove any invites pending for this user
//	if ( pPlayerGroup->GetPendingInviteIndexBySteamID( steamID ) != -1 )
//	{
//		YldRemovePendingInvite( nLobbyID, steamID );
//	}
//
//	if ( !pPlayerGroup->BCanJoinPracticeLobby( steamID, CDOTASDOBetaParticipation::BYldUserHasFlag( steamID, DOTA_ACCESS_TOURNAMENT_ADMIN ) ) )
//		return false;
//
//#ifdef ALLOCATE_TO_SMALLEST_TEAM
//	// count up players on each team
//	int nPlayers[TF_GC_TEAMS] = {0, 0};
//	for ( int i = 0; i < pPlayerGroup->GetNumMembers(); i++ )
//	{
//		const CTFLobbyMember *pMember = pPlayerGroup->GetMemberDetails( i );
//		if ( !pMember )
//			continue;
//
//		int nTeam = pMember->team();
//		if ( nTeam >= 0 && nTeam < TF_GC_TEAMS )
//		{
//			nPlayers[ nTeam ]++;
//		}
//	}
//
//	// put player on the team with the least members
//	TF_GC_TEAM unDesiredTeam = nPlayers[ TF_GC_TEAM_GOOD_GUYS ] > nPlayers[ TF_GC_TEAM_BAD_GUYS ] ? TF_GC_TEAM_BAD_GUYS : TF_GC_TEAM_GOOD_GUYS;
//	// find an empty slot for that team
//	bool bSlotTaken[ DOTA_MAX_TEAM ] = { false, false, false, false, false };
//	for ( int i = 0; i < pPlayerGroup->GetNumMembers(); i++ )
//	{
//		const CTFLobbyMember *pMember = pPlayerGroup->GetMemberDetails( i );
//		if ( !pMember || pMember->team() != unDesiredTeam )
//			continue;
//
//		int nSlot = pMember->slot();
//		if ( nSlot < 0 || nSlot >= DOTA_MAX_TEAM )
//			continue;
//
//		bSlotTaken[ nSlot ] = true;
//	}
//	int nDesiredSlot = -1;
//	for ( int i = 0; i < DOTA_MAX_TEAM; i++ )
//	{
//		if ( !bSlotTaken[i] )
//		{
//			nDesiredSlot = i;
//			break;
//		}
//	}
//	// no free slot on that team
//	if ( nDesiredSlot == -1 )
//	{
//		CProtoBufMsg<CMsgGCError> msg( k_EMsgGCError );
//		msg.Body().set_error_text( "Couldn't join lobby.  Lobby is full." );
//		GGCBase()->BSendGCMsgToClient( steamID, msg );
//		return;
//	}
//#else
//	// just put them in the player pool
//	TF_GC_TEAM unDesiredTeam = TF_GC_TEAM_PLAYER_POOL;
//	int nDesiredSlot = 0;
//#endif
//
//	if ( BYldAddMemberToGroup( nLobbyID, steamID ) )
//	{
//		int iMemberIndex = pPlayerGroup->GetMemberIndexBySteamID( steamID );
//		pPlayerGroup->SetMemberTeam( iMemberIndex, unDesiredTeam );
//		pPlayerGroup->SetMemberSlot( iMemberIndex, nDesiredSlot );
//	}
//	SendGroupStorageAndNetworkUpdate( pPlayerGroup );
//	return true;
//}
//
//// set game name and team names
//bool CTFLobbyManager::BYldRequestPracticeLobbySetDetails( const CSteamID &steamID, GCSDK::CProtoBufMsg<CMsgPracticeLobbySetDetails> &msg )
//{
//	if ( !steamID.IsValid() || !steamID.BIndividualAccount() )
//		return false;
//
//	// find user's lobby
//	// can only set details on practice lobbies that haven't started yet
//	// and only leader can change these details
//	CTFLobby* pLobby = static_cast<CTFLobby*>( YldFindAndLockGroup( msg.Body().lobby_id() ) );
//	if ( !pLobby || 
//		 pLobby->GetLobbyType() != CSOTFLobby_LobbyType_PRACTICE || 
//		 pLobby->GetState() != CSOTFLobby_State_UI || 
//		 pLobby->GetLeader() != steamID )
//		return false;
//
//	pLobby->SetGameName( msg.Body().game_name().c_str() );
//	pLobby->SetTeamDetails( TF_GC_TEAM_GOOD_GUYS, msg.Body().team_details( TF_GC_TEAM_GOOD_GUYS ).team_name().c_str(), msg.Body().team_details( TF_GC_TEAM_GOOD_GUYS ).team_logo().c_str() );
//	pLobby->SetTeamDetails( TF_GC_TEAM_BAD_GUYS, msg.Body().team_details( TF_GC_TEAM_BAD_GUYS ).team_name().c_str(), msg.Body().team_details( TF_GC_TEAM_BAD_GUYS ).team_logo().c_str() );
//	pLobby->SetServerRegion( msg.Body().server_region() );
//	//pLobby->SetGameMode( (DOTA_GameMode) msg.Body().game_mode() );
//	pLobby->SetCMPick( msg.Body().cm_pick() );
//	pLobby->SetLoadGameLobbyID( msg.Body().load_game_lobby_id() );
//	pLobby->SetLoadGameSaveNumber( msg.Body().load_game_save_number() );
//	pLobby->SetBotDifficulty( msg.Body().bot_difficulty() );
//	pLobby->SetAllowCheats( msg.Body().allow_cheats() );
//	pLobby->SetFillWithBots( msg.Body().fill_with_bots() );
//	pLobby->SetIntroMode( msg.Body().intro_mode() );
//	pLobby->SetAllowSpectating( msg.Body().allow_spectating() );
//	pLobby->SetGameVersion( msg.Body().game_version() );
//	SendGroupStorageAndNetworkUpdate( pLobby );
//	return true;
//}
//
//
//void CTFLobbyManager::ClearTournament( PlayerGroupID_t ulLobbyID )
//{
//	CTFLobby *pLobby = static_cast<CTFLobby*>( TFLobbyManager()->FindGroup( ulLobbyID ) );
//	if ( NULL != pLobby )
//	{
//		pLobby->ClearTournament();
//		SendGroupStorageAndNetworkUpdate( pLobby );
//	}
//}
//
//
//void CTFLobbyManager::SetTournament( PlayerGroupID_t ulLobbyID, CSDORef<CDOTASDOTournament> &hSDO, uint16 unGameID )
//{
//	CTFLobby *pLobby = static_cast<CTFLobby*>( TFLobbyManager()->FindGroup( ulLobbyID ) );
//	if ( NULL != pLobby )
//	{
//		pLobby->SetTournament( hSDO );
//		pLobby->SetTournamentGameID( unGameID );
//		SendGroupStorageAndNetworkUpdate( pLobby );
//	}
//}


//-----------------------------------------------------------------------------
//CTFLobbyManager::SourceTVGameInfo_t::SourceTVGameInfo_t()
//{
//	Init();
//}
//
////-----------------------------------------------------------------------------
//void CTFLobbyManager::SourceTVGameInfo_t::Init()
//{
//	m_avgRank = 0;
//	m_nTournamentID = 0;
//	m_bAdminOnly = false;
//	m_pCachedGame = NULL;
//	m_rtimeCached = 0;
//	m_searchKey.Clear();
//}
//
////-----------------------------------------------------------------------------
//CTFLobbyManager::SourceTVGameInfo_t::~SourceTVGameInfo_t()
//{
//	delete m_pCachedGame;
//}
//
////-----------------------------------------------------------------------------
//CTFLobbyManager::SourceTVGameInfo_t::SourceTVGameInfo_t( const CTFLobbyManager::SourceTVGameInfo_t &that )
//{
//	Init();
//	*this = that;
//}
//
////-----------------------------------------------------------------------------
//CTFLobbyManager::SourceTVGameInfo_t &CTFLobbyManager::SourceTVGameInfo_t::operator=( const CTFLobbyManager::SourceTVGameInfo_t &that )
//{
//	m_avgRank = that.m_avgRank;
//	m_searchKey = that.m_searchKey;
//	m_nTournamentID = that.m_nTournamentID;
//	m_bAdminOnly = that.m_bAdminOnly;
//	m_rtimeCached = that.m_rtimeCached;
//
//	if ( NULL != that.m_pCachedGame )
//	{
//		m_pCachedGame = that.m_pCachedGame->New();
//		m_pCachedGame->CopyFrom( *that.m_pCachedGame );
//	}
//	else
//	{
//		m_pCachedGame = NULL;
//	}
//
//	return *this;
//}
//
//
////-----------------------------------------------------------------------------
//bool CTFLobbyManager::AvgRankDescLess::Less( const PlayerGroupID_t& lhs, const  PlayerGroupID_t& rhs, void *pCtx )
//{
//	CTFLobbyManager *pManager = (CTFLobbyManager *)pCtx;
//	int iLhs = pManager->m_hashSourceTVLobbies.Find( lhs );
//	int iRhs = pManager->m_hashSourceTVLobbies.Find( rhs );
//
//	if ( !pManager->m_hashSourceTVLobbies.IsValidIndex( iLhs ) )
//		return false;
//
//	if ( !pManager->m_hashSourceTVLobbies.IsValidIndex( iRhs ) )
//		return true;
//
//	const SourceTVGameInfo_t &giLhs = pManager->m_hashSourceTVLobbies[iLhs];
//	const SourceTVGameInfo_t &giRhs = pManager->m_hashSourceTVLobbies[iRhs];
//	if ( giLhs.m_avgRank != giRhs.m_avgRank )
//		return giLhs.m_avgRank > giRhs.m_avgRank;
//	else
//		return lhs < rhs;
//}
//
//
////-----------------------------------------------------------------------------
//void CTFLobbyManager::SetAvailableForSourceTV( const CTFLobby *pLobby )
//{
//	if ( NULL == pLobby || CSOTFLobby_LobbyType_TUTORIAL == pLobby->GetLobbyType() )
//		return;
//
//	PlayerGroupID_t lobbyID = pLobby->GetGroupID();
//	if ( m_hashSourceTVLobbies.IsValidIndex( m_hashSourceTVLobbies.Find( lobbyID ) ) )
//		return;
//
//	int iEntry = m_hashSourceTVLobbies.Insert( lobbyID );
//	SourceTVGameInfo_t &giEntry = m_hashSourceTVLobbies[iEntry];
//	giEntry.m_avgRank = pLobby->Obj().average_rank();
//	giEntry.m_searchKey = pLobby->Obj().gc_private().search_key().c_str();
//	giEntry.m_nTournamentID = pLobby->GetTournamentID();
//	giEntry.m_bAdminOnly = GGCHost()->GetUniverse() == k_EUniversePublic && pLobby->GetLobbyType() == CSOTFLobby_LobbyType_PRACTICE && !pLobby->AllowSpectating();
//
//	if ( !giEntry.m_searchKey.IsEmpty() )
//	{
//		int iMap = m_dictSourceTVSearchKeyGames.Find( giEntry.m_searchKey );
//		if ( !m_dictSourceTVSearchKeyGames.IsValidIndex( iMap ) )
//		{
//			SourceTVGamesVec_t *pVec = new SourceTVGamesVec_t( 0, 1 );
//			pVec->SetLessContext( this );
//			iMap = m_dictSourceTVSearchKeyGames.Insert( giEntry.m_searchKey, pVec );
//		}
//
//		m_dictSourceTVSearchKeyGames[iMap]->Insert( lobbyID );
//	}
//	// Disabled tournament code
//	//else if ( 0 != giEntry.m_nTournamentID )
//	//{
//	//	int iMap = m_mapTournamentGames.Find( giEntry.m_nTournamentID );
//	//	if ( m_mapTournamentGames.IsValidIndex( iMap ) )
//	//	{
//	//		SourceTVGamesVec_t *pVec = new SourceTVGamesVec_t( 0, 1 );
//	//		pVec->SetLessContext( this );
//	//		iMap = m_mapTournamentGames.Insert( giEntry.m_nTournamentID, pVec );
//	//		m_vecTournamentIDs.Insert( giEntry.m_nTournamentID );
//	//	}
//	//
//	//	m_mapTournamentGames[iMap]->Insert( hEntry );
//	//}
//	else if ( giEntry.m_bAdminOnly )
//	{
//		m_vecAdminOnlySourceTVGames.Insert( lobbyID );
//	}
//	else
//	{
//		m_vecAvailableSourceTVGames.Insert( lobbyID );
//	}
//}
//
//
////-----------------------------------------------------------------------------
//void CTFLobbyManager::RemoveAvailableForSourceTV( const CTFLobby *pLobby )
//{
//	if ( NULL == pLobby )
//		return;
//
//	PlayerGroupID_t lobbyID = pLobby->GetGroupID();
//	int iEntry = m_hashSourceTVLobbies.Find( lobbyID );
//	if ( !m_hashSourceTVLobbies.IsValidIndex( iEntry ) )
//		return;
//
//	const SourceTVGameInfo_t &giEntry = m_hashSourceTVLobbies[iEntry];
//	if ( !giEntry.m_searchKey.IsEmpty() )
//	{
//		int iMap = m_dictSourceTVSearchKeyGames.Find( giEntry.m_searchKey );
//		if ( m_dictSourceTVSearchKeyGames.IsValidIndex( iMap ) )
//		{
//			m_dictSourceTVSearchKeyGames[iMap]->Remove( lobbyID );
//			if ( 0 == m_dictSourceTVSearchKeyGames[iMap]->Count() )
//			{
//				delete m_dictSourceTVSearchKeyGames[iMap];
//				m_dictSourceTVSearchKeyGames.RemoveAt( iMap );
//			}
//		}
//	}
//	// Disabled tournament code
//	//else if ( 0 != giEntry.m_nTournamentID )
//	//{
//	//	int iMap = m_mapTournamentGames.Find( giEntry.m_nTournamentID );
//	//	if ( m_mapTournamentGames.IsValidIndex( iMap ) )
//	//	{
//	//		m_mapTournamentGames[iMap]->Remove( hEntry );
//	//		if ( 0 == m_mapTournamentGames[iMap]->Count() )
//	//		{
//	//			delete m_mapTournamentGames[iMap];
//	//			m_mapTournamentGames.RemoveAt( iMap );
//	//			m_vecTournamentIDs.Remove( (uint32)giEntry.m_nTournamentID );
//	//		}
//	//	}
//	//}
//	else if ( giEntry.m_bAdminOnly )
//	{
//		m_vecAdminOnlySourceTVGames.Remove( lobbyID );
//	}
//	else
//	{
//		m_vecAvailableSourceTVGames.Remove( lobbyID );
//	}
//
//	m_hashSourceTVLobbies.RemoveAt( iEntry );
//}


//-----------------------------------------------------------------------------
// Disabled tournament code
//const CUtlSortVector<uint32> *CTFLobbyManager::GetAllTournamentIDs() const
//{
//	return &m_vecTournamentIDs;
//}


////-----------------------------------------------------------------------------
//const CTFLobbyManager::SourceTVGamesVec_t *CTFLobbyManager::GetSourceTVGamesForKey( const char *pszSearchKey ) const
//{
//	int iMap = m_dictSourceTVSearchKeyGames.Find( pszSearchKey );
//	if ( !m_dictSourceTVSearchKeyGames.IsValidIndex( iMap ) )
//		return NULL;
//
//	return m_dictSourceTVSearchKeyGames[iMap];
//}


//-----------------------------------------------------------------------------
// Disabled tournament code
//const CSourceTVManager::GamesVec_t *CTFLobbyManager::GetTournamentGames( int32 nTournamentID ) const
//{
//	int iMap = m_mapTournamentGames.Find( nTournamentID );
//	if ( !m_mapTournamentGames.IsValidIndex( iMap ) )
//		return NULL;
//
//	return m_mapTournamentGames[iMap];
//}


////-----------------------------------------------------------------------------
//const CTFLobbyManager::SourceTVGamesVec_t *CTFLobbyManager::GetAdminOnlyGetSourceTVGames() const
//{
//	return &m_vecAdminOnlySourceTVGames;
//}
//
//
////-----------------------------------------------------------------------------
//const CTFLobbyManager::SourceTVGamesVec_t *CTFLobbyManager::GetAvailableSourceTVGames() const
//{
//	return &m_vecAvailableSourceTVGames;
//}
//
//
////-----------------------------------------------------------------------------
//const CTFLobbyManager::SourceTVGameInfo_t *CTFLobbyManager::GetCachedGetSourceTVGameInfo( PlayerGroupID_t lobbyID )
//{
//	int iMap = m_hashSourceTVLobbies.Find( lobbyID );
//	if ( !m_hashSourceTVLobbies.IsValidIndex( iMap ) )
//		return NULL;
//
//	// See if we need to refresh our cache
//	SourceTVGameInfo_t &giEntry = m_hashSourceTVLobbies[iMap];
//	if ( giEntry.m_rtimeCached + dota_watch_games_cache_update_time.GetInt() < CRTime::RTime32TimeCur() )
//	{
//		CTFLobby *pLobby = (CTFLobby *)TFLobbyManager()->FindGroup( lobbyID );
//		if ( NULL == pLobby )
//			return NULL;
//
//		CTFGSSession *pGSSession = GGCTF()->FindTFGSSession( pLobby->GetServerID() );
//		if ( NULL == pGSSession )
//			return NULL;
//
//		delete giEntry.m_pCachedGame;
//		giEntry.m_pCachedGame = new CSourceTVGame;
//		FillSourceTVGame( giEntry.m_pCachedGame, pGSSession, pLobby );
//		giEntry.m_rtimeCached = CRTime::RTime32TimeCur();
//	}
//
//	return &giEntry;
//}


// a player report was just submitted for a match in progress.  We need to update its MatchID when this lobby ends,
// so add it to the pending list here.
void CTFLobbyManager::YldAddPendingPlayerReport( uint32 unReporterAccountID, RTime32 unDate )
{
	// find lobby with this player in
	CSteamID reporterSteamID( unReporterAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	if ( !reporterSteamID.IsValid() )
		return;

	CTFLobby *pLobby = static_cast<CTFLobby*>( YldFindAndLockGroupByMemberID( reporterSteamID ) );
	if ( !pLobby )
	{
		EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Unable to AddPendingPlayerReport from account %u as couldn't find a lobby for that player\n", unReporterAccountID );
		return;
	}

	CLobbyPendingPlayerReport *pReport = pLobby->Obj().add_pending_player_reports();
	pReport->set_account_id( unReporterAccountID );
	pReport->set_date( unDate );

	UnlockGroupID( pLobby->GetGroupID() );
}

// server sweep timer
bool CGCJobServerSweep::BYieldingRunGCJob()
{
	while ( true )
	{
		if ( !TFLobbyManager() )
			continue;

		TFLobbyManager()->YldDoServerSweep();

		BYieldingWaitTime( dota_mm_server_sweep_milliseconds.GetInt() * k_nThousand );
	}
	return true;
}

bool CGCJobReadyUp::BYieldingRunGCJob()
{
	while ( true )
	{
		if ( !TFLobbyManager() )
			continue;

		TFLobbyManager()->YldDoReadyUp();

		// do another ready up
		BYieldingWaitTime( dota_mm_readyup_milliseconds.GetInt() * k_nThousand );
	}
	return true;
}

bool CGCJobReadyUpFailure::BYieldingRunGCJob()
{
	while ( true )
	{
		if ( !TFLobbyManager() )
			continue;

		TFLobbyManager()->YldDoReadyUpFailure();

		// do another ready up failure
		BYieldingWaitTime( dota_mm_readyup_milliseconds.GetInt() * k_nThousand );
	}
	return true;
}

//=============================================================================
//
// Job - Message from the game server to update connected/disconnected state of players.
//
class CGCJobConnectedPlayers : public CGCTFJob
{
public:

	CGCJobConnectedPlayers( CGCTF *pGC ) : CGCTFJob( pGC )	{}
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgConnectedPlayers> msg( pNetPacket );

		CSteamID steamID( msg.Hdr().client_steam_id() );	
		if ( !steamID.BGameServerAccount() )
			return false;

		TFLobbyManager()->YldUpdateConnectedPlayers( steamID, &msg.Body() );
		return true;
	}
};

GC_REG_JOB( CGCTF, CGCJobConnectedPlayers, "CGCJobConnectedPlayers", k_EMsgGCConnectedPlayers, k_EServerTypeGC );


//=============================================================================
//
// Job - Game client wants to leave his current game
//
class CGCJobAbandonCurrentGame : public CGCTFJob
{
public:

	CGCJobAbandonCurrentGame( CGCTF *pGC ) : CGCTFJob( pGC )	{}
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgAbandonCurrentGame> msg( pNetPacket );

		CSteamID steamID( msg.Hdr().client_steam_id() );	
		if ( !steamID.BIndividualAccount() )
			return false;

		TFLobbyManager()->YldRequestAbandonCurrentGame( steamID );
		return true;
	}
};

GC_REG_JOB( CGCTF, CGCJobAbandonCurrentGame, "CGCJobAbandonCurrentGame", k_EMsgGCAbandonCurrentGame, k_EServerTypeGC );

////=============================================================================
////
//// Job - Game client wants to create a tutorial lobby
////
//class CGCJobTutorialLobbyCreate : public CGCTFJob
//{
//public:
//
//	CGCJobTutorialLobbyCreate( CGCTF *pGC ) : CGCTFJob( pGC )	{}
//	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
//	{
//		CProtoBufMsg<CMsgTutorialLobbyCreate> msg( pNetPacket );
//
//		CSteamID steamID( msg.Hdr().client_steam_id() );	
//		if ( !steamID.BIndividualAccount() )
//			return false;
//
//		if ( !GGCGameBase()->BYieldingVerifyClientVersion( msg.Body().client_version(), msg.Hdr().client_steam_id() ) )
//			return true;
//
//		TFLobbyManager()->YldRequestTutorialLobbyCreateAndLaunch( steamID, msg.Body().search_key().c_str(), msg.Body().tutorial_lesson() );
//		return true;
//	}
//};
//
//GC_REG_JOB( CGCTF, CGCJobTutorialLobbyCreate, "CGCJobTutorialLobbyCreate", k_EMsgGCTutorialLobbyCreate, k_EServerTypeGC );
//
////=============================================================================
////
//// Job - Game client wants to create a practice lobby
////
//class CGCJobPracticeLobbyCreate : public CGCTFJob
//{
//public:
//
//	CGCJobPracticeLobbyCreate( CGCTF *pGC ) : CGCTFJob( pGC )	{}
//	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
//	{
//		CProtoBufMsg<CMsgPracticeLobbyCreate> msg( pNetPacket );
//
//		CSteamID steamID( msg.Hdr().client_steam_id() );	
//		if ( !steamID.BIndividualAccount() )
//			return false;
//
//		bool bValidClientVersion = ( GGCGameBase()->BYieldingVerifyClientVersion( msg.Body().client_version(), msg.Hdr().client_steam_id() ) );
//
//		bool bRet = bValidClientVersion && TFLobbyManager()->BYldRequestPracticeLobbyCreate( steamID, msg.Body().search_key().c_str(), msg.Body().pass_key().c_str(), msg.Body().tournament_game(), msg.Body().tournament_id(), (uint16)msg.Body().tournament_game_id() );
//
//		if ( msg.BIsExpectingReply() )
//		{
//			CProtoBufMsg<CMsgDOTAGenericResult> msgOut( k_EMsgGCPracticeLobbyResponse, msg );
//			msgOut.Body().set_eresult( bRet ? k_EResultOK : k_EResultFail );
//			GGCTF()->BReplyToMessage( msgOut, msg );
//		}
//
//		return true;
//	}
//};
//
//GC_REG_JOB( CGCTF, CGCJobPracticeLobbyCreate, "CGCJobPracticeLobbyCreate", k_EMsgGCPracticeLobbyCreate, k_EServerTypeGC );
//
////=============================================================================
////
//// Job - Game client wants to move to a specific team and slot
////
//class CGCJobPracticeLobbySetTeamSlot : public CGCTFJob
//{
//public:
//
//	CGCJobPracticeLobbySetTeamSlot( CGCTF *pGC ) : CGCTFJob( pGC )	{}
//	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
//	{
//		CProtoBufMsg<CMsgPracticeLobbySetTeamSlot> msg( pNetPacket );
//
//		CSteamID steamID( msg.Hdr().client_steam_id() );	
//		if ( !steamID.BIndividualAccount() )
//			return false;
//
//		bool bRet = TFLobbyManager()->BYldRequestPracticeLobbySetTeamSlot( steamID, msg );
//		if ( msg.BIsExpectingReply() )
//		{
//			CProtoBufMsg<CMsgDOTAGenericResult> msgOut( k_EMsgGCPracticeLobbyResponse, msg );
//			msgOut.Body().set_eresult( bRet ? k_EResultOK : k_EResultFail );
//			GGCTF()->BReplyToMessage( msgOut, msg );
//		}
//
//		return true;
//	}
//};
//
//GC_REG_JOB( CGCTF, CGCJobPracticeLobbySetTeamSlot, "CGCJobPracticeLobbySetTeamSlot", k_EMsgGCPracticeLobbySetTeamSlot, k_EServerTypeGC );
//
////=============================================================================
////
//// Job - Game client wants to kick a player on the specified team in the specified slot
////
//class CGCJobPracticeLobbyKick : public CGCTFJob
//{
//public:
//
//	CGCJobPracticeLobbyKick( CGCTF *pGC ) : CGCTFJob( pGC )	{}
//	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
//	{
//		CProtoBufMsg<CMsgPracticeLobbyKick> msg( pNetPacket );
//
//		CSteamID steamID( msg.Hdr().client_steam_id() );	
//		if ( !steamID.BIndividualAccount() )
//			return false;
//
//		bool bRet = TFLobbyManager()->BYldRequestPracticeLobbyKick( steamID, msg );
//		if ( msg.BIsExpectingReply() )
//		{
//			CProtoBufMsg<CMsgDOTAGenericResult> msgOut( k_EMsgGCPracticeLobbyResponse, msg );
//			msgOut.Body().set_eresult( bRet ? k_EResultOK : k_EResultFail );
//			GGCTF()->BReplyToMessage( msgOut, msg );
//		}
//
//		return true;
//	}
//};
//
//GC_REG_JOB( CGCTF, CGCJobPracticeLobbyKick, "CGCJobPracticeLobbyKick", k_EMsgGCPracticeLobbyKick, k_EServerTypeGC );
//
////=============================================================================
////
//// Job - Game client wants to leave a practice lobby
////
//class CGCJobPracticeLobbyLeave : public CGCTFJob
//{
//public:
//
//	CGCJobPracticeLobbyLeave( CGCTF *pGC ) : CGCTFJob( pGC )	{}
//	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
//	{
//		CProtoBufMsg<CMsgPracticeLobbyLeave> msg( pNetPacket );
//
//		CSteamID steamID( msg.Hdr().client_steam_id() );	
//		if ( !steamID.BIndividualAccount() )
//			return false;
//
//		bool bRet = TFLobbyManager()->BYldRequestPracticeLobbyLeave( steamID );
//		if ( msg.BIsExpectingReply() )
//		{
//			CProtoBufMsg<CMsgDOTAGenericResult> msgOut( k_EMsgGCPracticeLobbyResponse, msg );
//			msgOut.Body().set_eresult( bRet ? k_EResultOK : k_EResultFail );
//			GGCTF()->BReplyToMessage( msgOut, msg );
//		}
//
//		return true;
//	}
//};
//
//GC_REG_JOB( CGCTF, CGCJobPracticeLobbyLeave, "CGCJobPracticeLobbyLeave", k_EMsgGCPracticeLobbyLeave, k_EServerTypeGC );
//
////=============================================================================
////
//// Job - Game client wants to launch a practice lobby game
////
//class CGCJobPracticeLobbyLaunch : public CGCTFJob
//{
//public:
//
//	CGCJobPracticeLobbyLaunch( CGCTF *pGC ) : CGCTFJob( pGC )	{}
//	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
//	{
//		CProtoBufMsg<CMsgPracticeLobbyLaunch> msg( pNetPacket );
//
//		CSteamID steamID( msg.Hdr().client_steam_id() );	
//		if ( !steamID.BIndividualAccount() )
//			return false;
//
//		bool bValidClientVersion = ( GGCGameBase()->BYieldingVerifyClientVersion( msg.Body().client_version(), msg.Hdr().client_steam_id() ) );
//
//		bool bRet = bValidClientVersion && TFLobbyManager()->BYldRequestPracticeLobbyLaunch( steamID, msg );
//		if ( msg.BIsExpectingReply() )
//		{
//			CProtoBufMsg<CMsgDOTAGenericResult> msgOut( k_EMsgGCPracticeLobbyResponse, msg );
//			msgOut.Body().set_eresult( bRet ? k_EResultOK : k_EResultFail );
//			GGCTF()->BReplyToMessage( msgOut, msg );
//		}
//
//		return true;
//	}
//};
//
//GC_REG_JOB( CGCTF, CGCJobPracticeLobbyLaunch, "CGCJobPracticeLobbyLaunch", k_EMsgGCPracticeLobbyLaunch, k_EServerTypeGC );
//
////=============================================================================
////
//// Job - Game client wants a list of practice lobbies
////
//class CGCJobPracticeLobbyList : public CGCTFJob
//{
//public:
//
//	CGCJobPracticeLobbyList( CGCTF *pGC ) : CGCTFJob( pGC )	{}
//	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
//	{
//		CProtoBufMsg<CMsgPracticeLobbyList> msg( pNetPacket );
//		CProtoBufMsg<CMsgPracticeLobbyListResponse> msgResponse( k_EMsgGCPracticeLobbyListResponse );
//
//		CSteamID steamID( msg.Hdr().client_steam_id() );	
//		if ( !steamID.BIndividualAccount() )
//			return false;
//
//		if ( TFLobbyManager()->BYldRequestPracticeLobbyList( steamID, msg.Body().tournament_games(), msg.Body().pass_key().c_str(), msgResponse ) )
//		{
//			return GGCTF()->BSendGCMsgToClient( steamID, msgResponse );
//		}
//		return false;
//	}
//};
//
//GC_REG_JOB( CGCTF, CGCJobPracticeLobbyList, "CGCJobPracticeLobbyList", k_EMsgGCPracticeLobbyList, k_EServerTypeGC );
//
////=============================================================================
////
//// Job - Game client wants to join a practice lobby
////
//class CGCJobPracticeLobbyJoin : public CGCTFJob
//{
//public:
//
//	CGCJobPracticeLobbyJoin( CGCTF *pGC ) : CGCTFJob( pGC )	{}
//	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
//	{
//		CProtoBufMsg<CMsgPracticeLobbyJoin> msg( pNetPacket );
//
//		CSteamID steamID( msg.Hdr().client_steam_id() );	
//		if ( !steamID.BIndividualAccount() )
//			return false;
//
//		bool bValidClientVersion = ( GGCGameBase()->BYieldingVerifyClientVersion( msg.Body().client_version(), msg.Hdr().client_steam_id() ) );
//
//		bool bRet = bValidClientVersion && TFLobbyManager()->BYldRequestPracticeLobbyJoin( steamID, (PlayerGroupID_t) msg.Body().lobby_id() );
//		if ( msg.BIsExpectingReply() )
//		{
//			CProtoBufMsg<CMsgDOTAGenericResult> msgOut( k_EMsgGCPracticeLobbyResponse, msg );
//			msgOut.Body().set_eresult( bRet ? k_EResultOK : k_EResultFail );
//			GGCTF()->BReplyToMessage( msgOut, msg );
//		}
//
//		return true;
//	}
//};
//
//GC_REG_JOB( CGCTF, CGCJobPracticeLobbyJoin, "CGCJobPracticeLobbyJoin", k_EMsgGCPracticeLobbyJoin, k_EServerTypeGC );
//
////=============================================================================
////
//// Job - Game client wants to set game name, team name, etc. for a practice or tournament lobby
////
//class CGCJobPracticeLobbySetDetails : public CGCTFJob
//{
//public:
//
//	CGCJobPracticeLobbySetDetails( CGCTF *pGC ) : CGCTFJob( pGC )	{}
//	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
//	{
//		CProtoBufMsg<CMsgPracticeLobbySetDetails> msg( pNetPacket );
//
//		CSteamID steamID( msg.Hdr().client_steam_id() );	
//		if ( !steamID.BIndividualAccount() )
//			return false;
//
//		bool bRet = TFLobbyManager()->BYldRequestPracticeLobbySetDetails( steamID, msg );
//		if ( msg.BIsExpectingReply() )
//		{
//			CProtoBufMsg<CMsgDOTAGenericResult> msgOut( k_EMsgGCPracticeLobbyResponse, msg );
//			msgOut.Body().set_eresult( bRet ? k_EResultOK : k_EResultFail );
//			GGCTF()->BReplyToMessage( msgOut, msg );
//		}
//
//		return true;
//	}
//};
//
//GC_REG_JOB( CGCTF, CGCJobPracticeLobbySetDetails, "CGCJobPracticeLobbySetDetails", k_EMsgGCPracticeLobbySetDetails, k_EServerTypeGC );
//
////=============================================================================
////
//// Job - Return number of people searching in each matchgroup
////
//class CGCJobMatchmakingSearchCount : public CGCTFJob
//{
//public:
//
//	CGCJobMatchmakingSearchCount( CGCTF *pGC ) : CGCTFJob( pGC )	{}
//	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
//	{
//		CProtoBufMsg<CMsgMatchmakingSearchCountRequest> msg( pNetPacket );
//		CProtoBufMsg<CMsgMatchmakingSearchCountResponse> msgResponse( k_EMsgGCMatchmakingSearchCountResponse );
//		CSteamID steamID( msg.Hdr().client_steam_id() );
//
//		CTFMatchmaker* pMatchmaker = TFLobbyManager()->GetMatchmaker();
//		if ( pMatchmaker )
//		{
//			const CGCTF::MatchGroupVec_t &matchGroups = GGCTF()->GetMatchGroupVec();
//			FOR_EACH_VEC( matchGroups, groupIndex )
//			{
//				uint32 unGroup = matchGroups[ groupIndex ].m_group;
//				uint32 unCount = pMatchmaker->GetSearchingPlayerCountByMatchGroup( unGroup );
//				msgResponse.Body().add_searching_players_by_group( unCount );
//			}
//		}
//
//		GGCTF()->BReplyToMessage( msgResponse, msg );
//		return true;
//	}
//};
//
//GC_REG_JOB( CGCTF, CGCJobMatchmakingSearchCount, "CGCJobMatchmakingSearchCount", k_EMsgGCMatchmakingSearchCountRequest, k_EServerTypeGC );

//-----------------------------------------------------------------------------
class CGCJobReadyUpMsg : public CGCJob
{
public:
	CGCJobReadyUpMsg( CGCBase *pGC ) : CGCJob( pGC ) { }

	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg<CMsgReadyUp> msg( pNetPacket );

		// this user's party wants to start finding a match
		TFLobbyManager()->YldReadyUp( msg.Hdr().client_steam_id(), msg.Body().state() );

		return true;
	}
};
GC_REG_JOB( CGCBase, CGCJobReadyUpMsg, "CGCJobReadyUp", k_EMsgGCReadyUp, k_EServerTypeGC );

//-----------------------------------------------------------------------------
class CGCJobLeaverDetectedMsg : public CGCJob
{
public:
	CGCJobLeaverDetectedMsg( CGCBase *pGC ) : CGCJob( pGC ) { }

	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg<CMsgLeaverDetected> msg( pNetPacket );

		TFLobbyManager()->YldLeaverDetected( msg.Hdr().client_steam_id(), msg.Body().steam_id(), (TFLeaverStatus_t) msg.Body().leaver_status() );

		CProtoBufMsg<CMsgLeaverDetectedResponse> msgResponse( k_EMsgGCLeaverDetectedResponse );
		msgResponse.Body().set_result( k_EResultOK );
		GGCTF()->BReplyToMessage( msgResponse, msg );

		return true;
	}
};
GC_REG_JOB( CGCBase, CGCJobLeaverDetectedMsg, "CGCJobLeaverDetectedMsg", k_EMsgGCLeaverDetected, k_EServerTypeGC );

//-----------------------------------------------------------------------------
class CGCJobPlayerFailedToConnect : public CGCJob
{
public:
	CGCJobPlayerFailedToConnect( CGCBase *pGC ) : CGCJob( pGC ) { }

	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg<CMsgDOTAPlayerFailedToConnect> msg( pNetPacket );

		CSteamID steamID( msg.Hdr().client_steam_id() );	
		if ( !steamID.BGameServerAccount() )
			return false;

		TFLobbyManager()->YldPlayersFailedToLoad( steamID, msg.Body().failed_loaders().data(), msg.Body().failed_loaders_size() );

		return true;
	}
};
GC_REG_JOB( CGCBase, CGCJobPlayerFailedToConnect, "CGCJobPlayerFailedToConnect", k_EMsgGCPlayerFailedToConnect, k_EServerTypeGC );
