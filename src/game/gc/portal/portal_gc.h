//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef PortalGC_H
#define PortalGC_H
#ifdef _WIN32
#pragma once
#endif

#include "gcgamebase.h"


class CPortalUserSession;
class CPortalGSSession;

class CPortalGC : public CGCGameBase
{
public:
	CPortalGC( );
	virtual ~CPortalGC();

	typedef CGCGameBase Base;

	virtual bool BInit( AppId_t unAppID, const char *pchAppPath, IGameCoordinatorHost *pHost );
	virtual void Uninit( );
	virtual bool BMainLoopOncePerFrame( uint64 ulLimitMicroseconds );
	virtual bool BYieldingFinishStartup();
	virtual void YieldingGracefulShutdown();
	virtual bool BYieldingLoadSOCache( GCSDK::CSharedObjectCache *pSOCache );
	virtual void YieldingSessionStartPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStopPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStartServer( CGCGSSession *pSession );
	virtual void YieldingSessionStopServer( CGCGSSession *pSession );
	virtual CGCUserSession *CreateUserSession( const CSteamID & steamID, CSharedObjectCache *pSOCache ) const;
	virtual CGCGSSession *CreateGSSession( const CSteamID & steamID, CSharedObjectCache *pSOCache, uint32 unServerAddr, uint16 usServerPort ) const;

	CPortalUserSession *FindPortalUserSession( const CSteamID & steamID ) { return (CPortalUserSession *)FindUserSession( steamID ); }
	CPortalUserSession *YieldingGetLockedPortalUserSession( const CSteamID & steamID ) { return (CPortalUserSession *)YieldingGetLockedUserSession( steamID ); }
	CPortalGSSession *FindPortalGSSession( const CSteamID & steamID ) { return (CPortalGSSession *)FindGSSession( steamID ); }
	CPortalGSSession *YieldingGetLockedPortalGSSession( const CSteamID & steamID ) { return (CPortalGSSession *)YieldingGetLockedGSSession( steamID ); }

	void ValidateEntryCodeFromWG( const uint32 & unRadioCode ); 

private:

};

extern CPortalGC *GPortalGC();

//-----------------------------------------------------------------------------
// Purpose: Subclasses of CGCJob that track the CPortalGC object that the job
//			is running on
//-----------------------------------------------------------------------------
class CPortalGCJob : public CGCGameBaseJob
{
public:
	CPortalGCJob( CPortalGC *pGC ) : CGCGameBaseJob( pGC ), m_pPortalGC( pGC ) {}

protected:
	CPortalGC *m_pPortalGC;
};


class CGCWGPortalJob : public CGCGameBaseWGJob
{
public:
	CGCWGPortalJob( CPortalGC *pGC ) 
		: CGCGameBaseWGJob( pGC ), 
		m_pPortalGC( pGC ) {}

protected:
	CPortalGC *m_pPortalGC;
};



#endif // PortalGC_H
