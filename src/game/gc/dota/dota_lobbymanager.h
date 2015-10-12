//====== Copyright (C), Valve Corporation, All rights reserved. =======
//
// Purpose:  
//			
//=============================================================================

#ifndef DOTA_LOBBY_MANAGER
#define DOTA_LOBBY_MANAGER
#ifdef _WIN32
#pragma once
#endif

#include "lobbymanager.h"

class CGCJobMatchmaking;
class CDOTALobby;
class CDOTAMatchmaker;

class CDOTALobbyManager : public GCSDK::CLobbyManager
{
	typedef GCSDK::CLobbyManager BaseClass;

public:
	static const int kSearchingPartiesLockType = 100;

	CDOTALobbyManager();
	virtual ~CDOTALobbyManager();

	void YldStartFindingMatch( GCSDK::PlayerGroupID_t nPartyGroupID );
	void YldStopFindingMatch( GCSDK::PlayerGroupID_t nPartyGroupID );
	void YldDoMatchmakingSweep();

	CDOTALobby* YldFindAndLockLobbyByServerID( const CSteamID &serverSteamID );
	CDOTALobby* FindLobbyByServerID( const CSteamID &serverSteamID );
	virtual void ServerAvailable( const CSteamID &serverSteamID );

	virtual void YieldingSessionStartPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStopPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStopServer( CGCGSSession *pSession );

	void YldOnMatchSignOut( const CSteamID &steamID );	
	void YldUpdateConnectedPlayers( const CSteamID &serverSteamID, CMsgConnectedPlayers *pConnectedPlayers );
	void YldRequestAbandonCurrentGame( const CSteamID &steamID );
	
protected:
	bool BYieldingLockSearchingPartiesList();
	void YldCreateLobbyFromParties( CUtlVector<GCSDK::PlayerGroupID_t> *pTeams );
	virtual void YldOnGroupLoadedFromMemcached( GCSDK::IPlayerGroup *pPlayerGroup );
	virtual void YldOnGroupDestroyed( GCSDK::IPlayerGroup* pPlayerGroup );
	virtual void YldOnPlayerLeftGroup( GCSDK::IPlayerGroup *pPlayerGroup, const CSteamID& steamIDRemovingMember );
	bool BDestroyLobbyIfEmpty( uint32 nLobbyID, const CSteamID &steamIDExcludePlayer );
	virtual void SendGroupStorageAndNetworkUpdate( GCSDK::IPlayerGroup *pPlayerGroup );

	virtual GCSDK::IPlayerGroup* YldCreateAndLockPlayerGroup();			// create our dota specific lobby object
	virtual GCSDK::IPlayerGroup *YldCreateAndLockPlayerGroupFromMemcached( const CUtlBuffer &buf );
	
	typedef CUtlVector<GCSDK::PlayerGroupID_t> SearchingParties_t;
	SearchingParties_t m_SearchingParties;									// list of all partyIDs currently looking for a match

	struct PendingServerLobbyEntry_t
	{
		GCSDK::PlayerGroupID_t m_LobbyID;
		GCSDK::CJobTime m_time;
	};
	typedef CUtlVector<PendingServerLobbyEntry_t> PendingServerLobbies_t;
	PendingServerLobbies_t m_PendingServerLobbies;									// list of all partyIDs currently looking for a match

	GCSDK::CLock *m_pSearchingPartiesLock;
	CGCJobMatchmaking *m_pMatchmakingJob;

	typedef CUtlMap<CSteamID, GCSDK::PlayerGroupID_t, uint32> mapGameServersToLobbies_t;
	mapGameServersToLobbies_t m_mapGameServersToLobbies;							// map from game server's SteamID to IPlayerGroup

	typedef CUtlVector<GCSDK::PlayerGroupID_t> PartiesList_t;

	CDOTAMatchmaker *m_pMatchmaker;

	friend class CDOTAMatchmaker;
};

CDOTALobbyManager* DOTALobbyManager();

// this job runs constantly, to trigger a matchmaking sweep
class CGCJobMatchmaking : public GCSDK::CGCJob
{
public:
	CGCJobMatchmaking( GCSDK::CGCBase *pGC ) : GCSDK::CGCJob( pGC ) { }
	virtual bool BYieldingRunGCJob();
};

#endif
