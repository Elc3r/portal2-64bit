//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================


#include "cbase.h"
#include "gcsdk/gcsdk.h"
#include "tf_partymanager.h"
#include "tf_lobbymanager.h"
#include "tf_party.h"
//#include "dota_gcjob_elo_test.h"

using namespace GCSDK;

GCConVar tf_max_party_members( "tf_max_party_members", "6", 0, "Max number of players in a party" );

IPlayerGroupInvite* CTFPartyManager::CreateInvite()
{
	return new CTFPartyInvite();
}

IPlayerGroup* CTFPartyManager::YldCreateAndLockPlayerGroup()
{
	CTFParty *pParty = new CTFParty();

	PlayerGroupID_t nID = GeneratePlayerGroupID();
	pParty->SetGroupID( nID );

	BYieldingLockGroupID( nID );

	return pParty;
}

IPlayerGroup* CTFPartyManager::YldCreateAndLockPlayerGroupFromMemcached( const CUtlBuffer &buf )
{
	CTFParty *pParty = new CTFParty();

	pParty->BParseCreateFromMessage( buf );

	BYieldingLockGroupID( pParty->GetGroupID() );

	return pParty;
}

void CTFPartyManager::YldStartFindingMatch( const CSteamID& steamID, const char *search_key, uint32 matchgroups )
{
	if ( IsPlayerWaitingForMemcache( steamID ) )
	{
		return;
	}

	if ( search_key != NULL )
	{
		EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "StartFindingMatch steam id: %s, search key \"%s\"\n", steamID.Render(), search_key );
	}
	else
	{
		EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "StartFindingMatch steam id: %s\n", steamID.Render() );
	}

	CTFParty *pParty = NULL;
	mapMembersToPlayerGroups_t::IndexType_t index = m_mapMemberToGroup.Find( steamID );
	if ( index == m_mapMemberToGroup.InvalidIndex() )
	{
		// player isn't in a party, make him into a party of one
		pParty = static_cast<CTFParty*>( YldCreateAndLockPlayerGroup() );
		m_mapGroups.Insert( pParty->GetGroupID(), pParty );
		if ( !BYldAddMemberToGroup( pParty->GetGroupID(), steamID ) )
		{
			YldDestroyGroup( pParty->GetGroupID() );
			return;
		}
		pParty->SetLeader( steamID );
	}
	else
	{
		pParty = static_cast<CTFParty*>( m_mapMemberToGroup.Element( index ) );
	}
	if ( !pParty )
		return;

	if ( search_key )
	{
		pParty->SetSearchKey( search_key );
	}

	// fill in rankings
	pParty = static_cast<CTFParty*>( YldFindAndLockGroup( pParty->GetGroupID() ) );
	if ( !pParty )
		return;

// @FD !FIXME!
//	// Update the IP location information for any members that need it
//	{
//		CUtlVector<CSteamID> vecSteamIds;
//		vecSteamIds.EnsureCapacity( pParty->GetNumMembers() );
//
//		for ( int i = 0; i < pParty->GetNumMembers(); ++i )
//		{
//			vecSteamIds.AddToTail( pParty->GetMember(i) );
//		}
//
//		GGCTF()->BYieldingUpdateGeoLocation( vecSteamIds );
//	}

	pParty->Obj().set_matchgroups( matchgroups );

	TFLobbyManager()->YldStartFindingMatch( pParty->GetGroupID() );
}

void CTFPartyManager::YldStopFindingMatch( const CSteamID& steamID )
{
	CTFParty *pParty = static_cast<CTFParty*>( YldFindAndLockGroupByMemberID( steamID ) );
	if ( !pParty )
		return;

	if ( pParty->GetLeader() != steamID )
		return;

	if ( pParty->GetState() == CSOTFParty_State_FINDING_MATCH )
	{
		TFLobbyManager()->YldStopFindingMatch( pParty->GetGroupID() );
	}
}

void CTFPartyManager::YldOnGroupDestroyed( IPlayerGroup *pPlayerGroup )
{
	CTFParty *pParty = static_cast<CTFParty*>( pPlayerGroup );

	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Party %016llx YldOnGroupDestroyed\n", pParty->GetGroupID() ) ;

	PlayerGroupID_t nPlayerGroupID = pParty->GetGroupID();

	if ( pParty->GetState() == CSOTFParty_State_FINDING_MATCH )
	{
		TFLobbyManager()->YldStopFindingMatch( nPlayerGroupID );
	}

	BaseClass::YldOnGroupDestroyed( pParty );
}

void CTFPartyManager::YldOnGroupLoadedFromMemcached( GCSDK::IPlayerGroup *pPlayerGroup )
{
	CTFParty *pParty = static_cast<CTFParty*>( pPlayerGroup );

	EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Party %016llx YldOnGroupLoadedFromMemcached\n", pParty->GetGroupID() ) ;
	for ( int i = 0; i < pParty->GetNumMembers(); ++i )
	{
		EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Party %016llx YldOnGroupLoadedFromMemcached Member(%s)\n", pParty->GetGroupID(), pParty->GetMember(i).Render() ) ;
	}

	// Put the party back in the matchmaker, if it is in that state.
	if ( pParty->GetState() == CSOTFParty_State_FINDING_MATCH )
	{
		if ( !TFLobbyManager()->GetMatchmaker()->YldAddSearchingParty( pParty->GetGroupID() ) )
		{
			pParty->SetState( CSOTFParty_State_UI );
			EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Party group id: %016llx AddSearchingParty failed.\n", pParty->GetGroupID() );
		}
	}

	pParty->UpdatePreventMatchmakingDate();

	BaseClass::YldOnGroupLoadedFromMemcached( pParty );
}

// cancel matchmaking if the party changes
void CTFPartyManager::YldOnPlayerJoinedGroup( GCSDK::IPlayerGroup *pPlayerGroup, const CSteamID& steamIDNewMember )
{
	BaseClass::YldOnPlayerJoinedGroup( pPlayerGroup, steamIDNewMember );

	CTFParty *pParty = static_cast<CTFParty*>( pPlayerGroup );
	if ( pParty->GetState() == CSOTFParty_State_FINDING_MATCH )
	{
		TFLobbyManager()->YldStopFindingMatch( pParty->GetGroupID() );
	}
}

// cancel matchmaking if the party changes
void CTFPartyManager::YldOnPlayerLeftGroup( IPlayerGroup *pPlayerGroup, const CSteamID& steamIDRemovingMember )
{
	BaseClass::YldOnPlayerLeftGroup( pPlayerGroup, steamIDRemovingMember );

	CTFParty *pParty = static_cast<CTFParty*>( pPlayerGroup );
	if ( pParty->GetState() == CSOTFParty_State_FINDING_MATCH )
	{
		TFLobbyManager()->YldStopFindingMatch( pParty->GetGroupID() );
	}
}

bool CTFPartyManager::YldHasGroupInvite( const CSteamID &steamID, const PlayerGroupID_t nPlayerGroupID )
{
	CGCSharedObjectCache *pCache = GGCBase()->YieldingGetLockedSOCache( steamID );
	if ( pCache )
	{
		CTFPartyInvite iSharedObject;
		iSharedObject.Obj().set_group_id( nPlayerGroupID );
		return pCache->FindSharedObject( iSharedObject ) != NULL;
	}
	return false;
}

void CTFPartyManager::YldRemovePendingInvite( PlayerGroupID_t nPlayerGroupID, const CSteamID &steamIDNewMember )
{
	CPlayerGroupManager::YldRemovePendingInvite( nPlayerGroupID, steamIDNewMember );

	CGCSharedObjectCache *pCache = GGCBase()->YieldingGetLockedSOCache( steamIDNewMember );
	if ( pCache )
	{
		CTFPartyInvite searchObject;
		searchObject.Obj().set_group_id( nPlayerGroupID );

		bool bDestroying = true;
		int nDestroyed = 0;
		while ( bDestroying )
		{
			bDestroying = ( pCache->BDestroyObject( searchObject, false ) );
			if ( bDestroying )
			{
				nDestroyed++;
			}
		}
		if ( nDestroyed <= 0 )
		{
			CProtoBufMsg<CMsgGCError> msg( k_EMsgGCError );
			msg.Body().set_error_text( CFmtStr( "Failed to find a pending invite in your SO cache when trying to remove pending invite for party ID %llu.", nPlayerGroupID ) );
			GGCBase()->BSendGCMsgToClient( steamIDNewMember, msg );

			EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "CPartyManager::YldRemovePendingInvite Failed to find a pending invite in SO cache %s, party %016llx   Dump:\n", steamIDNewMember.Render(), nPlayerGroupID );
			pCache->Dump();
		}
	}
	else
	{
		EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "CPartyManager::YldRemovePendingInvite Failed to lock SO cache for player %s, party %016llx\n", steamIDNewMember.Render(), nPlayerGroupID );
	}
	GGCBase()->UnlockSteamID( steamIDNewMember );
}

int CTFPartyManager::GetMaxGroupMembers()
{
	return tf_max_party_members.GetInt();
}

//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCStartFindingMatch message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobStartFindingMatch : public CGCJob
{
public:
	CGCJobStartFindingMatch( CGCBase *pGC ) : CGCJob( pGC ) { }

	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg<CMsgStartFindingMatch> msg( pNetPacket );
		CSteamID steamID( msg.Hdr().client_steam_id() );
		if ( !steamID.IsValid() )
			return true;

// @FD
//		if ( !GGCGameBase()->BYieldingVerifyClientVersion( msg.Body().client_version(), msg.Hdr().client_steam_id() ) )
//			return true;

		CTFUserSession *pSession = GGCTF()->FindTFUserSession( steamID );
		if ( !pSession )
		{
			EmitInfo( SPEW_GC, MATCHMAKING_SPEWLEVEL4, LOG_ALWAYS, "Ignoring k_EMsgGCStartFindingMatch from member: %s as he has no user session\n", steamID.Render() );
			return true;
		}

		// this user's party wants to start finding a match
		TFPartyManager()->YldStartFindingMatch( msg.Hdr().client_steam_id(), msg.Body().has_key() ? msg.Body().key().c_str() : NULL, msg.Body().matchgroups() );

		return true;
	}
};
GC_REG_JOB( CGCBase, CGCJobStartFindingMatch, "CGCJobStartFindingMatch", k_EMsgGCStartFindingMatch, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCStopFindingMatch message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobStopFindingMatch : public CGCJob
{
public:
	CGCJobStopFindingMatch( CGCBase *pGC ) : CGCJob( pGC ) { }

	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg<CMsgStopFindingMatch> msg( pNetPacket );

		// this user's party wants to start finding a match
		TFPartyManager()->YldStopFindingMatch( msg.Hdr().client_steam_id() );

		return true;
	}
};
GC_REG_JOB( CGCBase, CGCJobStopFindingMatch, "CGCJobStopFindingMatch", k_EMsgGCStopFindingMatch, k_EServerTypeGC );


