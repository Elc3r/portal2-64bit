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
#include "tf_matchmaker.h"
#include "tf_lobby.h"

// this job runs constantly, to trigger a server sweep
class CGCJobServerSweep : public GCSDK::CGCJob
{
public:
	CGCJobServerSweep( GCSDK::CGCBase *pGC ) : GCSDK::CGCJob( pGC ) { }
	virtual bool BYieldingRunGCJob();
};

// this job runs constantly, to handle ready ups
class CGCJobReadyUp : public GCSDK::CGCJob
{
public:
	CGCJobReadyUp( GCSDK::CGCBase *pGC ) : GCSDK::CGCJob( pGC ) { }
	virtual bool BYieldingRunGCJob();
};

// this job runs when a lobby was supposed to ready up and failed, re-enters them into the match queue
class CGCJobReadyUpFailure : public GCSDK::CGCJob
{
public:
	CGCJobReadyUpFailure( GCSDK::CGCBase *pGC ) : GCSDK::CGCJob( pGC ) { }
	virtual bool BYieldingRunGCJob();
};

//=============================================================================
class CTFLobbyManager : public GCSDK::CLobbyManager
{
	typedef GCSDK::CLobbyManager BaseClass;

public:
	static const int kSearchingPartiesLockType = 100;

	CTFLobbyManager();
	virtual ~CTFLobbyManager();

	void YldStartFindingMatch( GCSDK::PlayerGroupID_t nPartyGroupID );
	void YldStopFindingMatch( GCSDK::PlayerGroupID_t nPartyGroupID );
	void YldDoServerSweep();
	void YldDoReadyUp();
	void YldDoReadyUpFailure();

	void YldReadyUp( CSteamID const &steamId, TFLobbyReadyState state );

	void YldLeaverDetected( const CSteamID &serverSteamID, const CSteamID &playerSteamID, TFLeaverStatus_t nLeaverStatus );

	CTFLobby* YldFindAndLockLobbyByServerID( const CSteamID &serverSteamID );
	CTFLobby* FindLobbyByServerID( const CSteamID &serverSteamID );
	virtual void ServerAvailable( const CSteamID &serverSteamID );

	virtual void YieldingSessionStartPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStopPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStartServer( CGCGSSession *pSession );
	virtual void YieldingSessionStopServer( CGCGSSession *pSession );

	void YldOnMatchSignOut( const CSteamID &steamID, uint32 unMatchID, uint32 unReplaySalt );	
	void YldUpdateConnectedPlayers( const CSteamID &serverSteamID, CMsgConnectedPlayers *pConnectedPlayers );
	void YldRequestAbandonCurrentGame( const CSteamID &steamID );

	// @FD Dota stuff
	//bool BYldRequestPracticeLobbyCreate( const CSteamID &steamIDLobbyLeader, const char *szSearchKey, const char *szPassKey, bool bTournamentGame, uint32 unTournamentID, uint16 unTournamentGameID );
	//bool BYldRequestPracticeLobbySetTeamSlot( const CSteamID &steamID, GCSDK::CProtoBufMsg<CMsgPracticeLobbySetTeamSlot> &msg );
	//bool BYldRequestPracticeLobbyKick( const CSteamID &steamID, GCSDK::CProtoBufMsg<CMsgPracticeLobbyKick> &msg );
	//bool BYldRequestPracticeLobbyLeave( const CSteamID &steamID );
	//bool BYldRequestPracticeLobbyLaunch( const CSteamID &steamID, GCSDK::CProtoBufMsg<CMsgPracticeLobbyLaunch> &msg );
	//bool BYldRequestPracticeLobbyList( const CSteamID &steamID, bool bTournamentGames, const char *szPassKey, GCSDK::CProtoBufMsg<CMsgPracticeLobbyListResponse> &msgResponse );
	//bool BYldRequestPracticeLobbyJoin( const CSteamID &steamID, GCSDK::PlayerGroupID_t nLobbyID );	
	//bool BYldRequestPracticeLobbySetDetails( const CSteamID &steamID, GCSDK::CProtoBufMsg<CMsgPracticeLobbySetDetails> &msg );
	//void YldRequestTutorialLobbyCreateAndLaunch( const CSteamID &steamID, const char *szSearchKey, uint32 unTutorialLesson );
	
	// @FD Dota stuff
	//void SetTournament( GCSDK::PlayerGroupID_t ulLobbyID, GCSDK::CSDORef<class CDOTASDOTournament> &hSDO, uint16 unGameID );
	//void ClearTournament( GCSDK::PlayerGroupID_t ulLobbyID );

	void YldAddPendingPlayerReport( uint32 unReporterAccountID, RTime32 unDate );

	CTFMatchmaker* GetMatchmaker() { return m_pMatchmaker; }

	void YldPlayersFailedToLoad( CSteamID &serverSteamID, const uint64 *pSteamIDs, int numSteamIDs );

	void UpdateJoinableLobbyLists( CTFLobby *pLobby );

	// Methods for managing and finding available SourceTV games
	class AvgRankDescLess
	{
	public:
		bool Less( const GCSDK::PlayerGroupID_t& lhs, const GCSDK::PlayerGroupID_t& rhs, void *pCtx );
	};
	typedef CUtlSortVector<GCSDK::PlayerGroupID_t, AvgRankDescLess> SourceTVGamesVec_t;

// @FD Dota stuff
//	struct SourceTVGameInfo_t
//	{
//		SourceTVGameInfo_t();
//		~SourceTVGameInfo_t();
//		SourceTVGameInfo_t( const SourceTVGameInfo_t &that );
//		SourceTVGameInfo_t &operator=( const SourceTVGameInfo_t &that );
//		void Init();
//
//		uint32		m_avgRank;
//		CUtlString	m_searchKey;
//		int32		m_nTournamentID;
//		bool		m_bAdminOnly;
//		CSourceTVGame *m_pCachedGame;
//		RTime32		m_rtimeCached;
//	};
//
//	void SetAvailableForSourceTV( const CTFLobby *pLobby );
//	void RemoveAvailableForSourceTV( const CTFLobby *pLobby );

	// Not doing tournaments for now. Tournament lobbies are not in use
	// at the moment and the permission model will probably change before we
	// put them back in use
	// const CUtlSortVector<uint32> *GetAllTournamentIDs() const;
	// const SourceTVGamesVec_t *GetTournamentGames( int32 nTournamentID ) const;

// @FD Dota stuff
//	const SourceTVGamesVec_t *GetSourceTVGamesForKey( const char *pszSearchKey ) const;
//	const SourceTVGamesVec_t *GetAvailableSourceTVGames() const;
//	const SourceTVGamesVec_t *GetAdminOnlyGetSourceTVGames() const;
//	const SourceTVGameInfo_t *GetCachedGetSourceTVGameInfo( GCSDK::PlayerGroupID_t lobbyID );

	void MemcachedUpdateServerAssocation( GCSDK::PlayerGroupID_t nPlayerGroupID, const CSteamID &steamID );
	void MemcachedRemoveServerAssocation( GCSDK::PlayerGroupID_t nPlayerGroupID, const CSteamID &steamID );

protected:
	void YldFailLobbyReady( GCSDK::PlayerGroupID_t nLobbyID );
	bool YldCreateLobbyFromParties( const CMatchDescription &description );
	virtual void YldOnGroupLoadedFromMemcached( GCSDK::IPlayerGroup *pPlayerGroup );
	virtual void YldOnGroupDestroyed( GCSDK::IPlayerGroup* pPlayerGroup );
	virtual void YldOnPlayerLeftGroup( GCSDK::IPlayerGroup *pPlayerGroup, const CSteamID& steamIDRemovingMember );
	bool BDestroyLobbyIfEmpty( GCSDK::PlayerGroupID_t nLobbyID, const CSteamID &steamIDExcludePlayer = k_steamIDNil );
	virtual void SendGroupStorageAndNetworkUpdate( GCSDK::IPlayerGroup *pPlayerGroup );
	void AddLobbyToServerSweep( CTFLobby *pLobby );

	virtual GCSDK::IPlayerGroup* YldCreateAndLockPlayerGroup();			// create our dota specific lobby object
	virtual GCSDK::IPlayerGroup *YldCreateAndLockPlayerGroupFromMemcached( const CUtlBuffer &buf );

	virtual void YldOnPlayerJoinedGroup( GCSDK::IPlayerGroup *pPlayerGroup, const CSteamID& steamIDNewMember );

	void RemoveLobbyFromPasswordLists( GCSDK::PlayerGroupID_t nGroupID );

	typedef CUtlVector<GCSDK::PlayerGroupID_t> SearchingParties_t;
	SearchingParties_t m_SearchingParties;									// list of all partyIDs currently looking for a match

	// Server sweep
	#define MAX_LOBBY_REGIONS 8

	struct PendingServerLobbyEntry_t
	{
		GCSDK::PlayerGroupID_t m_LobbyID;
		CUtlVectorFixed< int, MAX_LOBBY_REGIONS > m_regionVec;
		GCSDK::CJobTime m_time;
	};
	typedef CUtlVector<PendingServerLobbyEntry_t> PendingServerLobbies_t;
	PendingServerLobbies_t m_PendingServerLobbies;									// list of all partyIDs currently looking for a match
	CGCJobServerSweep *m_pServerSweepJob;

	// Ready up
	struct ReadyUpLobbyEntry_t
	{
		GCSDK::PlayerGroupID_t m_LobbyID;
		float m_time;
	};
	typedef CUtlVector<ReadyUpLobbyEntry_t> ReadyUpLobbyEntries_t;
	ReadyUpLobbyEntries_t m_readyUpLobbyEntries; 
	CGCJobReadyUp *m_pReadyUpJob;

	// Ready up failure queue
	ReadyUpLobbyEntries_t m_readyUpFailureLobbyEntries; 
	CGCJobReadyUpFailure *m_pJobReadyUpFailure;

	typedef CUtlMap<CSteamID, GCSDK::PlayerGroupID_t, uint32> mapGameServersToLobbies_t;
	mapGameServersToLobbies_t m_mapGameServersToLobbies;							// map from game server's SteamID to IPlayerGroup

	typedef CUtlVector<GCSDK::PlayerGroupID_t> PartiesList_t;

	CTFMatchmaker *m_pMatchmaker;
	uint32 m_unLimitedPartySizeGroupMask;

//	mapPlayerGroups_t m_mapPotentiallyJoinablePracticeLobbies;
//	mapPlayerGroups_t m_mapPotentiallyJoinableTournamentLobbies;
	
//	typedef CUtlMap<CSteamID, bool, int> PracticeLobbyListActiveMap_t;
//	PracticeLobbyListActiveMap_t m_practiceLobbyListActiveMap;

//	typedef CUtlDict<CCopyableUtlVector<GCSDK::PlayerGroupID_t>> mapPasswordToLobbyList_t;
//	mapPasswordToLobbyList_t m_mapPasswordedPracticeLobbies;

//	typedef CUtlMap<GCSDK::PlayerGroupID_t, mapPasswordToLobbyList_t::IndexType_t, uint32> mapLobbyToPassword_t;
//	mapLobbyToPassword_t m_mapLobbyToPasswordMap;

	friend class CTFMatchmaker;

//	// Data structures to manager SourceTV games
//	CUtlHashMapLarge<GCSDK::PlayerGroupID_t, SourceTVGameInfo_t> m_hashSourceTVLobbies;

	// Again, not doing tournaments right now
	// CUtlSortVector<uint32> m_vecTournamentIDs;
	// CUtlMap<int32, GamesVec_t *> m_mapTournamentGames;

	CUtlDict<SourceTVGamesVec_t *> m_dictSourceTVSearchKeyGames;
	SourceTVGamesVec_t m_vecAvailableSourceTVGames;
	SourceTVGamesVec_t m_vecAdminOnlySourceTVGames;
};

inline CTFLobbyManager *TFLobbyManager()
{
	return static_cast<CTFLobbyManager*>( g_pLobbyManager );
}



#endif
