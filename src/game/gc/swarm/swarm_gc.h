//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef GCSWARM_H
#define GCSWARM_H
#ifdef _WIN32
#pragma once
#endif

#include "gcgamebase.h"

class CSwarmUserSession;
class CSwarmGSSession;

class CGCSwarm : public CGCGameBase
{
public:
	CGCSwarm( );
	virtual ~CGCSwarm();

	typedef CGCGameBase Base;

	virtual bool OnInit();
	virtual void OnUninit();
	virtual bool OnMainLoopOncePerFrame( CLimitTimer &limitTimer );

	virtual bool BYieldingFinishStartup();
	virtual bool BYieldingLoadSOCache( GCSDK::CSharedObjectCache *pSOCache );
	virtual void YieldingSessionStartPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStopPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStartServer( CGCGSSession *pSession );
	virtual void YieldingSessionStopServer( CGCGSSession *pSession );
	virtual void YieldingPreTestSetup();
	virtual CGCUserSession *CreateUserSession( const CSteamID & steamID, CSharedObjectCache *pSOCache ) const;
	virtual CGCGSSession *CreateGSSession( const CSteamID & steamID, CSharedObjectCache *pSOCache, uint32 unServerAddr, uint16 usServerPort ) const;

	CSwarmUserSession *FindSwarmUserSession( const CSteamID & steamID ) { return (CSwarmUserSession *)FindUserSession( steamID ); }
	CSwarmUserSession *YieldingGetLockedSwarmUserSession( const CSteamID & steamID ) { return (CSwarmUserSession *)YieldingGetLockedUserSession( steamID ); }
	CSwarmGSSession *FindSwarmGSSession( const CSteamID & steamID ) { return (CSwarmGSSession *)FindGSSession( steamID ); }
	CSwarmGSSession *YieldingGetLockedSwarmGSSession( const CSteamID & steamID ) { return (CSwarmGSSession *)YieldingGetLockedGSSession( steamID ); }

	KeyValues *GetAchievementConfig() { return m_kvAchievementConfig; }

private:

	KeyValuesAD m_kvAchievementConfig;
};

extern CGCSwarm *GGCSwarm();

//-----------------------------------------------------------------------------
// Purpose: Subclasses of CGCJob that track the CGCSwarm object that the job
//			is running on
//-----------------------------------------------------------------------------
class CGCSwarmJob : public CGCGameBaseJob
{
public:
	CGCSwarmJob( CGCSwarm *pGC ) : CGCGameBaseJob( pGC ), m_pGCSwarm( pGC ) {}

protected:
	CGCSwarm *m_pGCSwarm;
};


class CGCWGSwarmJob : public CGCGameBaseWGJob
{
public:
	CGCWGSwarmJob( CGCSwarm *pGC ) 
		: CGCGameBaseWGJob( pGC ), 
		m_pGCSwarm( pGC ) {}

protected:
	CGCSwarm *m_pGCSwarm;
};


//-----------------------------------------------------------------------------
// Purpose: Gets a notification when steam has refreshed metadata and reloads
//	the stats and achievements schema
//-----------------------------------------------------------------------------
class CGCJobAppInfoUpdated : public CGCSwarmJob
{
public:
	CGCJobAppInfoUpdated( CGCSwarm *pGC ) : CGCSwarmJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::CNetPacket *pNetPacket ) { return BYieldingRunGCJob(); }
	bool BYieldingRunGCJob();
};




#endif // GCSWARM_H
