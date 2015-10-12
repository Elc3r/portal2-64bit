//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================


#include "cbase.h"
#include "gcsdk/gcsdk.h"
#include "dota_partymanager.h"
#include "dota_lobbymanager.h"
#include "dota_party.h"
#include "dota_gcjob_elo_test.h"

using namespace GCSDK;

CDOTAPartyManager* DOTAPartyManager()
{
	static CDOTAPartyManager PartyManager;
	return &PartyManager;
}

GCSDK::CPartyManager* GCSDK::PartyManager() { return DOTAPartyManager(); }

IPlayerGroup* CDOTAPartyManager::YldCreateAndLockPlayerGroup()
{
	CDOTAParty *pParty = new CDOTAParty();

	PlayerGroupID_t nID = YldGeneratePlayerGroupID();
	pParty->SetGroupID( nID );

	BYieldingLockGroup( nID );

	return pParty;
}

IPlayerGroup* CDOTAPartyManager::YldCreateAndLockPlayerGroupFromMemcached( const CUtlBuffer &buf )
{
	CDOTAParty *pParty = new CDOTAParty();

	pParty->BParseCreateFromMessage( buf );

	BYieldingLockGroup( pParty->GetGroupID() );

	return pParty;
}

void CDOTAPartyManager::YldStartFindingMatch( const CSteamID& steamID, const char *search_key )
{
	CDOTAParty *pParty = NULL;
	mapMembersToPlayerGroups_t::IndexType_t index = m_mapMemberToGroup.Find( steamID );
	if ( index == m_mapMemberToGroup.InvalidIndex() )
	{
		// player isn't in a party, make him into a party of one
		pParty = static_cast<CDOTAParty*>( YldCreateAndLockPlayerGroup() );
		m_mapGroups.Insert( pParty->GetGroupID(), pParty );
		if ( !BYldAddMemberToGroup( pParty->GetGroupID(), steamID ) )
			return;
		pParty->SetLeader( steamID );
	}
	else
	{
		pParty = static_cast<CDOTAParty*>( m_mapMemberToGroup.Element( index ) );
	}
	if ( !pParty )
		return;

	if ( search_key )
	{
		pParty->Obj().set_search_key( search_key );
	}

	// fill in rankings
	BYieldingLockGroup( pParty->GetGroupID() );
	pParty->Obj().clear_member_ranks();

	for ( int i = 0; i < pParty->GetNumMembers(); ++i )
	{
		const CSteamID memberSteamID = pParty->GetMember(i);

		uint32 rank = DOTA_STARTING_ELO;

		CGCSharedObjectCache *pSOCache = GGCDOTA()->YieldingFindOrLoadSOCache( memberSteamID );
		if ( pSOCache )
		{
			CDOTAGameAccountClient iSharedObject;
			iSharedObject.Obj().set_account_id( memberSteamID.GetAccountID() );
			CDOTAGameAccountClient *pPlayerSummary = static_cast<CDOTAGameAccountClient*>( pSOCache->FindSharedObject( iSharedObject ) );
			if ( pPlayerSummary )
			{
				rank = pPlayerSummary->GetRank();
			}
		}

		pParty->Obj().add_member_ranks( rank );
	}

	DOTALobbyManager()->YldStartFindingMatch( pParty->GetGroupID() );
}

void CDOTAPartyManager::YldStopFindingMatch( const CSteamID& steamID )
{
	CDOTAParty *pParty = static_cast<CDOTAParty*>( YldFindAndLockGroupByMemberID( steamID ) );
	if ( !pParty )
		return;

	if ( pParty->GetLeader() != steamID )
		return;

	DOTALobbyManager()->YldStopFindingMatch( pParty->GetGroupID() );
}

void CDOTAPartyManager::YldOnGroupDestroyed( IPlayerGroup *pPlayerGroup )
{
	CDOTAParty *pParty = static_cast<CDOTAParty*>( pPlayerGroup );
	PlayerGroupID_t nPlayerGroupID = pParty->GetGroupID();

	if ( pParty->GetState() == CSODOTAParty_State_FINDING_MATCH )
	{
		DOTALobbyManager()->YldStopFindingMatch( nPlayerGroupID );
	}

	BaseClass::YldOnGroupDestroyed( pParty );
}

void CDOTAPartyManager::YldOnGroupLoadedFromMemcached( GCSDK::IPlayerGroup *pPlayerGroup )
{
	CDOTAParty *pParty = static_cast<CDOTAParty*>( pPlayerGroup );
	PlayerGroupID_t nPlayerGroupID = pParty->GetGroupID();

	// if they were trying to find a match, start them over again
	if ( pParty->GetState() == CSODOTAParty_State_FINDING_MATCH )
	{
		pParty->SetState( CSODOTAParty_State_UI );
		DOTALobbyManager()->YldStartFindingMatch( nPlayerGroupID );
	}

	BaseClass::YldOnGroupLoadedFromMemcached( pParty );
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

		// this user's party wants to start finding a match
		DOTAPartyManager()->YldStartFindingMatch( msg.Hdr().client_steam_id(), msg.Body().has_key() ? msg.Body().key().c_str() : NULL );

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
		DOTAPartyManager()->YldStopFindingMatch( msg.Hdr().client_steam_id() );

		return true;
	}
};
GC_REG_JOB( CGCBase, CGCJobStopFindingMatch, "CGCJobStopFindingMatch", k_EMsgGCStopFindingMatch, k_EServerTypeGC );


