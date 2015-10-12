//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef TF_GC_H
#define TF_GC_H
#ifdef _WIN32
#pragma once
#endif

#include "econ\econ_gc.h"
#include "econ\econ_jobs.h"

#include "econ_gcmessages.h"
#include "tf_gcmessages.h"
#include "tf_sharedobjectcache.h"

class CTFUserSession;
class CTFGSSession;
class CGCEconStoreJobHandler;
class CGCChat;
class CTFLobby;

class CTFMatchGroup
{
public:
	CUtlString m_name;
	CUtlString m_channel;
	CUtlString m_displayname;
	uint32 m_group;
	uint32 m_unMatchFlags;
};

enum eSpecialEventID
{
	kSpecialEventID_Halloween_2010,
	kSpecialEventID_Halloween_2011,
};

class CGCTF : public CGCEcon
{
public:
	CGCTF( );
	virtual ~CGCTF();

	typedef CGCEcon Base;
	typedef CUtlMap< uint32, CTFUserSession*, int > tCoachesMap;
	typedef CUtlMap< uint32, CSchGoldenWrench > tGoldenWrenchMapByUserAccountID;
	typedef CUtlMap< item_definition_index_t, uint32 > tCraftCountMap;
	typedef CUtlMap< uint32, CSteamID, int > tAuthenticatedGameServersMap;

	// Class factories.
	virtual CGCUserSession *CreateUserSession( const CSteamID & steamID, CGCSharedObjectCache *pSOCache ) const;
	virtual CGCGSSession *CreateGSSession( const CSteamID & steamID, CGCSharedObjectCache *pSOCache, uint32 unServerAddr, uint16 usServerPort ) const;
	virtual CGCSharedObjectCache* CreateSOCache( const CSteamID &steamID );
	
	// Initialization & Shutdown
	virtual bool OnInit();
	virtual void OnUninit();
	virtual bool BYieldingFinishStartup();
	virtual bool OnMainLoopOncePerFrame( CLimitTimer &limitTimer );
	virtual bool BYieldingLoadSOCache( GCSDK::CGCSharedObjectCache *pSOCache );

	// Session Start & Stop
	virtual void YieldingSessionStartPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStopPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStartServer( CGCGSSession *pSession );
	virtual void YieldingSessionStopServer( CGCGSSession *pSession );

	// Game specific class accessors.
	CTFUserSession *FindTFUserSession( const CSteamID & steamID ) const { return (CTFUserSession *)FindUserSession( steamID ); }
	CTFUserSession *YieldingGetLockedTFUserSession( const CSteamID & steamID ) { return (CTFUserSession *)YieldingGetLockedUserSession( steamID ); }
	CTFGSSession *FindTFGSSession( const CSteamID & steamID ) const { return (CTFGSSession *)FindGSSession( steamID ); }
	CTFGSSession *YieldingGetLockedTFGSSession( const CSteamID & steamID ) { return (CTFGSSession *)YieldingGetLockedGSSession( steamID ); }
	CTFSharedObjectCache *YieldingFindOrLoadTFSOCache( const CSteamID &steamID ) { return (CTFSharedObjectCache*) YieldingFindOrLoadSOCache( steamID ); }
	CTFSharedObjectCache *YieldingGetLockedTFSOCache( const CSteamID &steamID ) { return (CTFSharedObjectCache*) YieldingGetLockedEconSOCache( steamID ); }

	// TF-specific Data Access
	const tGoldenWrenchMapByUserAccountID& GetGoldenWrenches() const { return m_mapGoldenWrenches; };

	uint32 GetItemCraftCount( item_definition_index_t unItemDefId ) const;
	void SetItemCraftCount( item_definition_index_t unItemDefId, uint32 unNewCraftCount );

	// Coaching
	bool FindCoach( CTFUserSession &studentSession, CSteamID* pCoachSteamID );
	void RemoveFromCoaches( CTFUserSession &coachSession );	// Remove from coaches map
	void AddToCoaches( CTFUserSession& coachSession ); // Add to coaches map
	bool IsRegisteredToCoach( const CSteamID &steamID ) const; // @return true if the steam id is in the list of coaches

	// Holidays
	bool IsHolidayActive( EHoliday eHoliday ) const { return m_ActiveHolidays.IsBitSet( eHoliday ); }

	// Leaderboards
	uint32 Leaderboard_GetDuelWins() const;
	uint32 Leaderboard_GetForMapToken( uint32 unMapTokenDefIdx ) const;

	// Game Server Accounts
	bool IsGameServerAuthenticated( uint32 unAccountID ) const;
	void AddAuthenticatedGameServer( uint32 unAccountID, const CSteamID &steamID );
	void RemoveAuthenticatedGameServer( CTFGSSession *pGameSession );
	bool GetAuthenticatedServerSteamIDByAccountID( uint32 unAccountID, CSteamID &steamID );
	void NotifyGameServerChangedLevel( CTFGSSession *pGameSession, const char *pPreviousLevelName );
	uint32 GetNextGameServerAccountID() { return m_unNextGameServerAccountID++; }

	//
	// Matchmaking
	//
	uint32	GetLastMatchID();
	uint32	GetNextMatchID();
	void	SetHighestMatchID( int nMatchID );

	CGCChat* GetGCChat()			{ return m_pGCChat; }

	KeyValues *GetMatchGroupsKeyValues()				{ return m_pMatchGroupsKeyValues; }

	typedef CUtlVector< CTFMatchGroup > MatchGroupVec_t;
	const MatchGroupVec_t &GetMatchGroupVec() const;
	const CTFMatchGroup *GetMatchGroupByValue( uint32 MatchGroupValue ) const;


protected:
	virtual CGCEconStoreJobHandler* CreateStoreJobHandler( );

private:
	// Holiday, Internal
	void CalculateHolidays();
	bool ParseMatchGroups();

	uint32							m_unNextGameServerAccountID;
	tGoldenWrenchMapByUserAccountID m_mapGoldenWrenches;
	tCraftCountMap					m_mapCraftCount;
	tCoachesMap						m_mapCoaches;
	tAuthenticatedGameServersMap	m_mapAuthenticatedGameServers;
	uint32							m_unDuelWinsLeaderboardID;
	CUtlMap< uint32, uint32 >		m_mapMapTokenToLeaderboardID;

	CBitVec< kHolidayCount >		m_ActiveHolidays;

	uint32				m_nMatchCounter;
	CGCChat*			m_pGCChat;
	MatchGroupVec_t		m_MatchGroupVec;
	KeyValues*			m_pMatchGroupsKeyValues;
};

extern CGCTF *GGCTF();

//-----------------------------------------------------------------------------
// Purpose: Subclasses of CGCJob that track the CGCTF object that the job
//			is running on
//-----------------------------------------------------------------------------
class CGCTFJob : public CGCEconJob
{
public:
	CGCTFJob( CGCTF *pGC ) : CGCEconJob( pGC ), m_pGCTF( pGC ) {}

protected:
	CGCTF *m_pGCTF;
};


class CGCWGTFJob : public CGCWGEconJob
{
public:
	CGCWGTFJob( CGCTF *pGC ) 
		: CGCWGEconJob( pGC ), 
		m_pGCTF( pGC ) {}

protected:
	CGCTF *m_pGCTF;
};


#endif // TF_GC_H
