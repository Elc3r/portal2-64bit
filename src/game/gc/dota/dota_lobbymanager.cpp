//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================


#include "cbase.h"
#include "gcsdk/gcsdk.h"
#include "dota_lobbymanager.h"
#include "dota_lobby.h"
#include "dota_partymanager.h"
#include "dota_party.h"
#include "dota_matchmaker.h"

using namespace GCSDK;

CDOTALobbyManager* DOTALobbyManager()
{
	static CDOTALobbyManager LobbyManager;
	return &LobbyManager;
}

CLobbyManager* GCSDK::LobbyManager() { return DOTALobbyManager(); }

CDOTALobbyManager::CDOTALobbyManager()
{
	SetDefLessFunc( m_mapGameServersToLobbies );

	m_pMatchmakingJob = NULL;
	m_pSearchingPartiesLock = NULL;
	m_pMatchmaker = new CDOTAMatchmaker();

	m_pMatchmakingJob = new CGCJobMatchmaking( GGCDOTA() );
	m_pMatchmakingJob->StartJob( NULL );
}

CDOTALobbyManager::~CDOTALobbyManager()
{
	delete m_pMatchmaker;
}

GCSDK::IPlayerGroup* CDOTALobbyManager::YldCreateAndLockPlayerGroup()
{
	CDOTALobby *pLobby = new CDOTALobby();

	PlayerGroupID_t nID = YldGeneratePlayerGroupID();
	pLobby->SetGroupID( nID );

	BYieldingLockGroup( nID );

	return pLobby;
}

IPlayerGroup* CDOTALobbyManager::YldCreateAndLockPlayerGroupFromMemcached( const CUtlBuffer &buf )
{
	CDOTALobby *pLobby = new CDOTALobby();

	pLobby->BParseCreateFromMessage( buf );

	BYieldingLockGroup( pLobby->GetGroupID() );

	return pLobby;
}

// party wants to start finding a match
void CDOTALobbyManager::YldStartFindingMatch( GCSDK::PlayerGroupID_t nPartyGroupID )
{	
	CDOTAParty *pParty = static_cast<CDOTAParty*>( PartyManager()->YldFindAndLockParty( nPartyGroupID ) );
	if ( !pParty )
		return;

	// check this party isn't already searching
	if ( m_SearchingParties.Find( nPartyGroupID ) != m_SearchingParties.InvalidIndex() )
		return;

	// or playing
	if ( pParty->GetState() != CSODOTAParty_State_UI )
		return;

	pParty->SetState( CSODOTAParty_State_FINDING_MATCH );
	pParty->SetStartedMatchmakingTime( CRTime::RTime32TimeCur() );

	m_SearchingParties.AddToTail( nPartyGroupID );

	SendGroupStorageAndNetworkUpdate( pParty );
}

// party wants to stop finding a match
void CDOTALobbyManager::YldStopFindingMatch( GCSDK::PlayerGroupID_t nPartyGroupID )
{	
	CDOTAParty *pParty = static_cast<CDOTAParty*>( PartyManager()->YldFindAndLockParty( nPartyGroupID ) );
	if ( !pParty )
		return;

	Assert( pParty->GetState() == CSODOTAParty_State_FINDING_MATCH );
	pParty->SetState( CSODOTAParty_State_UI );

	// check this party is searching
	if ( m_SearchingParties.Find( nPartyGroupID ) == m_SearchingParties.InvalidIndex() )
		return;
	
	m_SearchingParties.FindAndFastRemove( nPartyGroupID );

	SendGroupStorageAndNetworkUpdate( pParty );
}

bool CDOTALobbyManager::BYieldingLockSearchingPartiesList()
{
	AssertRunningJob();

	if ( !m_pSearchingPartiesLock )
	{
		m_pSearchingPartiesLock = new CLock();
		m_pSearchingPartiesLock->SetName( "CDOTALobbyManager::m_pSearchingPartiesLock" );
		m_pSearchingPartiesLock->SetLockType( kSearchingPartiesLockType );
	}

	// we're already locking it
	if ( m_pSearchingPartiesLock->GetJobLocking() == &GJobCur() )
		return true;

	return GJobCur().BYieldingAcquireLock( m_pSearchingPartiesLock );
}

void CDOTALobbyManager::YldDoMatchmakingSweep()
{
	m_pMatchmaker->YldDoMatchmakingSweep();

	m_pMatchmaker->YldDoServerSweep();

	// update all parties with the current count of players searching

	// Count total people waiting
	int nPeopleWaiting = 0;
	for ( int p = 0; p < m_SearchingParties.Count(); p++ )
	{
		CDOTAParty *pParty = static_cast<CDOTAParty*>( PartyManager()->FindParty( m_SearchingParties[p] ) );
		if ( !pParty )
			continue;

		nPeopleWaiting += pParty->GetNumMembers();
	}

	// TODO: Update this lazily once we have lots of people searching (or have clients ask for this number periodically)
	for ( int p = 0; p < m_SearchingParties.Count(); p++ )
	{
		if ( p < m_SearchingParties.Count() )
		{
			CDOTAParty *pParty = static_cast<CDOTAParty*>( PartyManager()->YldFindAndLockParty( m_SearchingParties[p] ) );
			if ( !pParty )
				continue;

			pParty->SetNumSearchingPlayers( nPeopleWaiting );
			PartyManager()->SendGroupStorageAndNetworkUpdate( pParty );
			PartyManager()->UnlockGroupID( m_SearchingParties[p] );
		}
	}

}

void CDOTALobbyManager::YldCreateLobbyFromParties( CUtlVector<PlayerGroupID_t> *pTeams )
{
	// TODO: Stop parties from leaving matchmaking during any yields in this function.  Requires locking multiple parties at once?

	// remove members from their current lobby, if any
	CUtlVector<CSteamID> SteamIDs;
	CUtlString searchKey;
	for ( int t = 0; t < DOTA_GC_TEAMS; t++ )
	{
		for ( int p = 0; p < pTeams[t].Count(); p++ )
		{
			CDOTAParty *pParty = static_cast<CDOTAParty*>( DOTAPartyManager()->FindParty( pTeams[t][p] ) );
			if ( !pParty )
				continue;

			for ( int m = 0; m < pParty->GetNumMembers() && m < DOTA_MAX_TEAM; m++ )
			{
				SteamIDs.AddToTail( pParty->GetMember( m ) );
			}

			if ( pParty->Obj().has_search_key() )
			{
				searchKey = pParty->Obj().search_key().c_str();
			}
		}
	}

	for ( int i = 0; i < SteamIDs.Count(); i++ )
	{
		CDOTALobby *pLobby = static_cast<CDOTALobby*>( YldFindAndLockGroupByMemberID( SteamIDs[i] ) );
		if ( pLobby )
		{
			uint32 nLobbyID = pLobby->GetGroupID();
			YldRemoveMemberFromGroup( nLobbyID, SteamIDs[i] );
			UnlockGroupID( nLobbyID );
		}
	}

	CDOTALobby *pLobby = static_cast<CDOTALobby*>( YldCreateAndLockPlayerGroup() );
	if ( !pLobby )
		return;

	m_mapGroups.Insert( pLobby->GetGroupID(), pLobby );

	if ( !searchKey.IsEmpty() )
	{
		pLobby->Obj().mutable_gc_private()->set_search_key( searchKey.String() );
	}

	// add all party members to the lobby and change their party state
	for ( int t = 0; t < DOTA_GC_TEAMS; t++ )
	{
		for ( int p = 0; p < pTeams[t].Count(); p++ )
		{
			CDOTAParty *pParty = static_cast<CDOTAParty*>( DOTAPartyManager()->YldFindAndLockParty( pTeams[t][p] ) );
			if ( !pParty )
				continue;

			m_SearchingParties.FindAndFastRemove( pTeams[t][p] );
			pParty->SetState( CSODOTAParty_State_UI );

			for ( int m = 0; m < pParty->GetNumMembers() && m < DOTA_MAX_TEAM; m++ )
			{
				if ( BYldAddMemberToGroup( pLobby->GetGroupID(), pParty->GetMember( m ) ) )
				{
					pLobby->SetMemberTeam( pParty->GetMember( m ), t );
				}
			}

			SendGroupStorageAndNetworkUpdate( pParty );
			DOTAPartyManager()->UnlockGroupID( pParty->GetGroupID() );
		}
	}

	pLobby->SetState( CSODOTALobby_State_SERVERSETUP );
	PendingServerLobbyEntry_t &entry = m_PendingServerLobbies[ m_PendingServerLobbies.AddToTail() ];
	entry.m_LobbyID = pLobby->GetGroupID();

	SendGroupStorageAndNetworkUpdate( pLobby );

	UnlockGroupID( pLobby->GetGroupID() );
}

void CDOTALobbyManager::YldOnGroupLoadedFromMemcached( GCSDK::IPlayerGroup *pPlayerGroup )
{
	CDOTALobby *pLobby = static_cast<CDOTALobby*>( pPlayerGroup );
	CSteamID serverSteamID = pLobby->GetServerID();

	if ( serverSteamID.IsValid() )
	{
		m_mapGameServersToLobbies.InsertOrReplace( serverSteamID, pLobby->GetGroupID() );

		CGCSharedObjectCache *pSOCache = GGCDOTA()->YieldingGetLockedSOCache( serverSteamID );
		if ( pSOCache )
		{
			pSOCache->AddObject( pPlayerGroup->GetSharedObject() );
			pSOCache->SendAllNetworkUpdates();
			GGCDOTA()->UnlockSteamID( serverSteamID );
		}
	}

	// If you get a compile time assert here, you added a lobby state, you need to
	// update the switch below
	COMPILE_TIME_ASSERT( CSODOTALobby_State_State_MIN == CSODOTALobby_State_UI &&
						 CSODOTALobby_State_State_MAX == CSODOTALobby_State_POSTGAME );
	switch ( pLobby->GetState() )
	{
	case CSODOTALobby_State_UI :
		break; // no work

	case CSODOTALobby_State_SERVERSETUP :
		{
			// If the lobby was in server setup state, restore it to the list of lobbies looking for servers
			PendingServerLobbyEntry_t &entry = m_PendingServerLobbies[ m_PendingServerLobbies.AddToTail() ];
			entry.m_LobbyID = pLobby->GetGroupID();
		}
		break;

	case CSODOTALobby_State_RUN :
		break; // nothing here yet

	case CSODOTALobby_State_POSTGAME :
		// Check to see if everyone is gone and purge if needed
		BDestroyLobbyIfEmpty( pLobby->GetGroupID(), k_steamIDNil );
		break;
	}

	BaseClass::YldOnGroupLoadedFromMemcached( pPlayerGroup );
}

void CDOTALobbyManager::YldOnGroupDestroyed( IPlayerGroup* pPlayerGroup )
{
	CDOTALobby *pLobby = dynamic_cast< CDOTALobby * >( pPlayerGroup );
	if ( !pLobby )
	{
		return;
	}

	m_mapGameServersToLobbies.Remove( pLobby->GetServerID() );

	// A lobby has been destroyed. If it was attached to a gameserver, remove the object from the server's SO cache.
	CSteamID steamID = pLobby->GetServerID();
	if ( steamID.IsValid() )
	{
		CGCSharedObjectCache *pSOCache = GGCDOTA()->YieldingGetLockedSOCache( pLobby->GetServerID() );
		if ( pSOCache )
		{
			pSOCache->RemoveObject( *pPlayerGroup->GetSharedObject() );
			pSOCache->SendAllNetworkUpdates();
			GGCDOTA()->UnlockSteamID( pLobby->GetServerID() );
		}
	}
}

void CDOTALobbyManager::YieldingSessionStartPlaying( CGCUserSession *pSession )
{
	BaseClass::YieldingSessionStartPlaying( pSession );
}

void CDOTALobbyManager::YieldingSessionStopPlaying( CGCUserSession *pSession )
{
	// is this player in a lobby?
	IPlayerGroup *pPlayerGroup = FindGroupByMemberID( pSession->GetSteamID() );
	if ( !pPlayerGroup )
		return;

	BDestroyLobbyIfEmpty( pPlayerGroup->GetGroupID(), pSession->GetSteamID() );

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
			CDOTALobby *pLobby = static_cast<CDOTALobby*>( DOTALobbyManager()->FindGroup( m_nLobbyID ) );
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
			CDOTAGSSession *pSession = GGCDOTA()->FindDOTAGSSession( pLobby->GetServerID() );
			if ( pSession )
			{
				bDestroyLobby = false;
				break;
			}
		}

		if ( bDestroyLobby )
		{
			// if the lobby is still around, destroy it
			CDOTALobby *pLobby = static_cast<CDOTALobby*>( DOTALobbyManager()->FindGroup( m_nLobbyID ) );
			if ( pLobby )
			{
				CGCJobDestroyGroup *pJob = new CGCJobDestroyGroup( GGCBase(), DOTALobbyManager(), pLobby->GetGroupID() );
				pJob->StartJob( NULL );
			}
		}
		return true;
	}
private:
	PlayerGroupID_t m_nLobbyID;
};

void CDOTALobbyManager::YieldingSessionStopServer( CGCGSSession *pSession )
{
	// is this server in a lobby?
	CDOTALobby *pLobby = FindLobbyByServerID( pSession->GetSteamID() );
	if ( pLobby )
	{
		// If you get a compile time assert here, you added a lobby state, you need to
		// update the switch below
		COMPILE_TIME_ASSERT( CSODOTALobby_State_State_MIN == CSODOTALobby_State_UI &&
							 CSODOTALobby_State_State_MAX == CSODOTALobby_State_POSTGAME );
		switch ( pLobby->GetState() )
		{
		case CSODOTALobby_State_UI :
			break; // no work

		case CSODOTALobby_State_SERVERSETUP :
			break; // no work

		case CSODOTALobby_State_RUN :
			{
				// start a job to time the lobby out if the GS doesn't come back
				CGCJobTimeOutLobby *pJob = new CGCJobTimeOutLobby( GGCBase(), pLobby->GetGroupID() );
				pJob->StartJob( NULL );
			}
			break; // nothing here yet

		case CSODOTALobby_State_POSTGAME :
			// Check to see if everyone is gone and purge if needed
			BDestroyLobbyIfEmpty( pLobby->GetGroupID(), k_steamIDNil );
			break;
		}
	}

	BaseClass::YieldingSessionStopServer( pSession );
}

// Called when server sends a ServerAvailable message after it awakes from hibernation
// after seeing a Lobby object instanced on it
void CDOTALobbyManager::ServerAvailable( const CSteamID &serverSteamID )
{
	CDOTAGSSession *pGSSession = GGCDOTA()->FindDOTAGSSession( serverSteamID );
	if ( !pGSSession )
		return;

	CDOTALobby *pLobby = DOTALobbyManager()->YldFindAndLockLobbyByServerID( serverSteamID );
	if ( !pLobby )
		return;

	// Make sure this server is the one we assigned and we're in the right state
	if ( pLobby->GetServerID() != serverSteamID )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Received ServerAvailable from unknown server %s\n", serverSteamID.Render() );
		return;
	}

	if ( pLobby->GetState() != CSODOTALobby_State_SERVERSETUP )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Received ServerAvailable server %s with server in wrong state %s(%d)\n", serverSteamID.Render(), CSODOTALobby::State_Name( pLobby->GetState() ).c_str(), (int)pLobby->GetState() );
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

	if ( serverPublicIPAddr.GetIP() != serverPrivateIPAddr.GetIP() && serverPrivateIPAddr.GetIP() )
	{
		pLobby->SetConnect( CFmtStr( "%s %s", serverPublicIPAddr.ToString(), serverPrivateIPAddr.ToString() ) );
	}
	else
	{
		pLobby->SetConnect( CFmtStr( "%s", serverPublicIPAddr.ToString() ) );
	}
	pLobby->SetState( CSODOTALobby_State_RUN );

	// Now that the lobby has a connect string and is set to run, clients
	// will react to this and connect to the server
	SendGroupStorageAndNetworkUpdate( pLobby );
}

void CDOTALobbyManager::SendGroupStorageAndNetworkUpdate( IPlayerGroup *pPlayerGroup )
{
	// update the game server
	CDOTALobby *pLobby = static_cast<CDOTALobby*>( pPlayerGroup );
	if ( pLobby->GetServerID().IsValid() )
	{
		GCSDK::CGCGSSession *pGSSession = GGCDOTA()->FindGSSession( pLobby->GetServerID() );
		if ( pGSSession )
		{
			pGSSession->GetSOCache()->SendAllNetworkUpdates();
		}
	}

	BaseClass::SendGroupStorageAndNetworkUpdate( pPlayerGroup );
}

bool CDOTALobbyManager::BDestroyLobbyIfEmpty( uint32 nLobbyID, const CSteamID &steamIDExcludePlayer )
{
	CDOTALobby *pLobby = static_cast<CDOTALobby*>( FindGroup( nLobbyID ) );
	if ( !pLobby )
		return false;

	// This will only destroy the lobby if its in the POSTGAME start
	// it's to be called as players leave the game when its finished
	// server should kick them off after a while too
	if ( pLobby->GetState() != CSODOTALobby_State_POSTGAME )
	{
		return false;
	}

	// check if the lobby has nobody left online when this player leaves
	int nOtherPlayersOnline = 0;
	for ( int i = 0; i < pLobby->GetNumMembers(); i++ )
	{
		if ( pLobby->IsMemberConnected( pLobby->GetMember( i ) ) && pLobby->GetMember( i ) != steamIDExcludePlayer )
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

CDOTALobby* CDOTALobbyManager::FindLobbyByServerID( const CSteamID &serverSteamID )
{
	mapGameServersToLobbies_t::IndexType_t nIndex = m_mapGameServersToLobbies.Find( serverSteamID );
	if ( nIndex == m_mapGameServersToLobbies.InvalidIndex() )
		return NULL;

	return static_cast< CDOTALobby* >( FindGroup(m_mapGameServersToLobbies.Element( nIndex ) ) );
}

CDOTALobby* CDOTALobbyManager::YldFindAndLockLobbyByServerID( const CSteamID &serverSteamID )
{
	CDOTALobby *pLobby = FindLobbyByServerID( serverSteamID );
	if ( !pLobby )
		return NULL;

	pLobby = static_cast<CDOTALobby*>( YldFindAndLockGroup( pLobby->GetGroupID() ) );
	if ( !pLobby )
		return NULL;

	return pLobby;
}

void CDOTALobbyManager::YldOnMatchSignOut( const CSteamID &steamID )
{
	CDOTALobby *pLobby = YldFindAndLockLobbyByServerID( steamID );
	if ( !pLobby )
		return;

	// set lobby to finish state.  
	pLobby->SetState( CSODOTALobby_State_POSTGAME );
	SendGroupStorageAndNetworkUpdate( pLobby );
	BDestroyLobbyIfEmpty( pLobby->GetGroupID(), k_steamIDNil );
}

static bool IsPlayerConnected( const CSteamID &steamID, CMsgConnectedPlayers *pConnectedPlayers )
{
	if ( !pConnectedPlayers )
		return false;

	for ( int i = 0; i < pConnectedPlayers->steam_id_size(); i++ )
	{
		if ( pConnectedPlayers->steam_id( i ) == steamID.ConvertToUint64() )
			return true;
	}
	return false;
}

void CDOTALobbyManager::YldUpdateConnectedPlayers( const CSteamID &serverSteamID, CMsgConnectedPlayers *pConnectedPlayers )
{
	CDOTALobby *pLobby = YldFindAndLockLobbyByServerID( serverSteamID );
	if ( !pLobby )
		return;

	PlayerGroupID_t nLobbyID = pLobby->GetGroupID();

	// if the game is over, anyone not connected should be moved to the 'left_members' list
	if ( pLobby->GetState() >= CSODOTALobby_State_POSTGAME )
	{
		for ( int i = pLobby->GetNumMembers() - 1; i >= 0; i-- )
		{
			const CSteamID steamID = pLobby->GetMember( i );
			if ( !IsPlayerConnected( steamID, pConnectedPlayers ) )
			{
				pLobby->CopyMemberToLeftList( steamID );
				YldRemoveMemberFromGroup( nLobbyID, steamID );
			}
		}
	}
	else
	{
		// game is not over, just set their connected/disconnected flag
		for ( int i = pLobby->GetNumMembers() - 1; i >= 0; i-- )
		{
			const CSteamID steamID = pLobby->GetMember( i );
			bool bConnected = IsPlayerConnected( steamID, pConnectedPlayers );
			if ( bConnected != pLobby->IsMemberConnected( steamID ) )
			{
				pLobby->SetMemberConnected( steamID, bConnected );
			}
		}
	}
	SendGroupStorageAndNetworkUpdate( pLobby );
	BDestroyLobbyIfEmpty( pLobby->GetGroupID(), k_steamIDNil );
}

void CDOTALobbyManager::YldRequestAbandonCurrentGame( const CSteamID &steamID )
{
	CDOTALobby *pLobby = static_cast<CDOTALobby*>( YldFindAndLockGroupByMemberID( steamID ) );
	if ( !pLobby )
		return;

	pLobby->CopyMemberToLeftList( steamID );
	YldRemoveMemberFromGroup( pLobby->GetGroupID(), steamID );
	SendGroupStorageAndNetworkUpdate( pLobby );
	BDestroyLobbyIfEmpty( pLobby->GetGroupID(), k_steamIDNil );
}

void CDOTALobbyManager::YldOnPlayerLeftGroup( IPlayerGroup *pPlayerGroup, const CSteamID& steamIDRemovingMember )
{
	PlayerGroupID_t nLobbyID = pPlayerGroup->GetGroupID();
	BaseClass::YldOnPlayerLeftGroup( pPlayerGroup, steamIDRemovingMember );

	PartyManager()->YldOnPlayerLeftLobby( nLobbyID, steamIDRemovingMember );
}

// matchmaking timer
bool CGCJobMatchmaking::BYieldingRunGCJob()
{
	while ( true )
	{
		if ( !DOTALobbyManager() )
			continue;

		DOTALobbyManager()->YldDoMatchmakingSweep();

		// do another sweep after 5 seconds
		BYieldingWaitTime( 5 * k_nMillion );
	}
	return true;
}

//=============================================================================
//
// Job - Message from the game server to update connected/disconnected state of players.
//
class CGCJobConnectedPlayers : public CGCDOTAJob
{
public:

	CGCJobConnectedPlayers( CGCDOTA *pGC ) : CGCDOTAJob( pGC )	{}
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgConnectedPlayers> msg( pNetPacket );

		CSteamID steamID( msg.Hdr().client_steam_id() );	
		if ( !steamID.BGameServerAccount() )
			return false;

		DOTALobbyManager()->YldUpdateConnectedPlayers( steamID, &msg.Body() );
		return true;
	}
};

GC_REG_JOB( CGCDOTA, CGCJobConnectedPlayers, "CGCJobConnectedPlayers", k_EMsgGCConnectedPlayers, k_EServerTypeGC );


//=============================================================================
//
// Job - Game client wants to leave his current game
//
class CGCJobAbandonCurrentGame : public CGCDOTAJob
{
public:

	CGCJobAbandonCurrentGame( CGCDOTA *pGC ) : CGCDOTAJob( pGC )	{}
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgAbandonCurrentGame> msg( pNetPacket );

		CSteamID steamID( msg.Hdr().client_steam_id() );	
		if ( !steamID.BIndividualAccount() )
			return false;

		DOTALobbyManager()->YldRequestAbandonCurrentGame( steamID );
		return true;
	}
};

GC_REG_JOB( CGCDOTA, CGCJobAbandonCurrentGame, "CGCJobAbandonCurrentGame", k_EMsgGCAbandonCurrentGame, k_EServerTypeGC );
