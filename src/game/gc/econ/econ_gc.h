//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef ECON_GC_H
#define ECON_GC_H
#ifdef _WIN32
#pragma once
#endif

#include "gcgamebase.h"
#include "econ_manager.h"
#include "econ_jobs.h"

class CGCEconStoreJob;
class CGCEconStoreJobHandler;
class CGCEconConsumableBehavior;

struct tPopularItem 
{
	uint32 itemDef;
	uint32 quantity;
};

class CPopularItemCompare
{
public:
	bool Less( const tPopularItem& lhs, const tPopularItem& rhs, void *pContext )
	{
		return lhs.quantity > rhs.quantity;
	}
};

class CGCEcon : public CGCGameBase
{
	typedef CGCGameBase Base;
public:
	CGCEcon();
	virtual ~CGCEcon();

	typedef CUtlSortVector< tPopularItem, CPopularItemCompare > tPopularItemsList;
	typedef CUtlMap<int, uint32>								tPeriodicScoreLastUpdateMap;

	// Class factories. These should be overridden by game specific GCs.
	virtual CGCUserSession* CreateUserSession( const CSteamID & steamID, CGCSharedObjectCache *pSOCache ) const;
	virtual CGCSharedObjectCache* CreateSOCache( const CSteamID &steamID );
	CGCEconStoreJobHandler* GetStoreJobHandler( );
	
	// Init & Shutdown
	virtual bool OnInit();
	virtual void OnUninit();
	virtual bool BYieldingFinishStartup();
	virtual bool BYieldingPostStartup();

	// Game & Server Connect / Disconnect
	virtual void YieldingSessionStartPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStopPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStartServer( CGCGSSession *pSession );
	virtual void YieldingSessionStopServer( CGCGSSession *pSession );

	virtual bool BYieldingLoadSOCache( CGCSharedObjectCache *pSOCache );
	virtual CEconSharedObjectCache *YieldingFindOrLoadEconSOCache( const CSteamID &steamID ) { return (CEconSharedObjectCache*) YieldingFindOrLoadSOCache( steamID ); }
	CEconSharedObjectCache *YieldingGetLockedEconSOCache( const CSteamID &steamID ) { return (CEconSharedObjectCache*) YieldingGetLockedSOCache( steamID ); }

	virtual bool OnMainLoopOncePerFrame( CLimitTimer &limitTimer );
	virtual void OnDailyUpdate( void );
	virtual void OnHourlyUpdate( void );

	// Sessions
	CEconUserSession* FindEconUserSession( const CSteamID & steamID ) const { return (CEconUserSession *)FindUserSession( steamID ); }
	CEconUserSession* YieldingGetLockedEconUserSession( const CSteamID & steamID ) { return (CEconUserSession *)YieldingGetLockedUserSession( steamID ); }
	CEconGSSession* FindEconGSSession( const CSteamID & steamID ) const { return (CEconGSSession *)FindGSSession( steamID ); }
	CEconGSSession* YieldingGetLockedEconGSSession( const CSteamID & steamID ) { return (CEconGSSession *)YieldingGetLockedGSSession( steamID ); }

	// Logging
	virtual void Dump() const;

	// Get a full HTTP URL, given the logical name (relative to the game directory),
	// and the SHA1.  It wil give you something like:
	//
	// http://media.steampowered.com/apps/810/relative/directory/filename.ext/sha1-digest
	//
	// Basically 'relative/directory/filename.ext' is the name of a file, relative to
	// (e.g.) game/tf
	//
	// Returns false if we don't know what CDN to use for this universe.
	bool FormatCDNHashedFileUrl( const char* szGameFilename, const char *szDigest, char *szOutResult, int cchResultSize );

	// Item Popularity Tracking
	const tPopularItemsList&	GetPopularItems( void ) const { return m_PopularItems; }
	void						UpdateItemPopularity( uint32 itemDef, uint32 quantity );
	void						ResortItemPopularities( void );
	void						ClearPopularItems( void );
	void						SeedPopularItems( void );

	// Periodic score accumulation tracking
	uint32	YieldingGetPeriodicScoreWinningAccountID( int iEventType, uint32 unTimePeriod ) const;
	bool	BYieldingIncrementPeriodicScore( GCSDK::CSQLAccess& pSQLAccess, uint32 unAccountID, eEconPeriodicScoreEvents eEventType, uint32 unScoreIncrement );

	uint32 GetPeriodicScoreCurrentTimePeriod( int iPeriodicScoreIndex ) const;		// accepts an index into the full list of events, not the event types (gifts, etc.)
	uint32 GetPeriodicScoreLastHandledTimePeriod( int iEventIndex ) const;			// what was the last time period ID we successfully processed for this event index?

	void   OnHandledPeriodicScoreTimePeriod( int iEventIndex, uint32 unTimePeriod );

protected:
	virtual bool BYieldingStartupCheck( const CSteamID & steamID );
	virtual CGCEconStoreJobHandler* CreateStoreJobHandler( );

	CGCEconStoreJobHandler *m_pStoreJobHandler;

	tPopularItemsList			m_PopularItems;
	tPeriodicScoreLastUpdateMap	m_mapPeriodicScores_PreviouslyHandledTimePeriods;

	CRTime m_rtLastUpdateTime;

	JobID_t	m_jobIDHourlyUpdate;
};

extern CGCEcon *GGCEcon();


#endif // ECON_GC_H