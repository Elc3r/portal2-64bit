//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef GCPORTAL2_H
#define GCPORTAL2_H
#ifdef _WIN32
#pragma once
#endif

#include "econ/econ_gc.h"

class CPortal2UserSession;
class CPortal2GSSession;
class CGCChat;

class CGCPortal2 : public CGCEcon
{
public:
	CGCPortal2( );
	virtual ~CGCPortal2();

	typedef CGCEcon Base;

	virtual bool OnInit();
	virtual void OnUninit( );
	virtual bool OnMainLoopOncePerFrame( CLimitTimer &limitTimer );

	virtual bool BYieldingFinishStartup();
	virtual bool BYieldingLoadSOCache( GCSDK::CGCSharedObjectCache *pSOCache );
	virtual void YieldingPreTestSetup();
	virtual CGCUserSession *CreateUserSession( const CSteamID & steamID, GCSDK::CGCSharedObjectCache *pSOCache ) const;
	virtual CGCGSSession *CreateGSSession( const CSteamID & steamID, GCSDK::CGCSharedObjectCache *pSOCache, uint32 unServerAddr, uint16 usServerPort ) const;

	CPortal2UserSession *FindPortal2UserSession( const CSteamID & steamID ) { return (CPortal2UserSession *)FindUserSession( steamID ); }
	CPortal2UserSession *YieldingGetLockedPortal2UserSession( const CSteamID & steamID ) { return (CPortal2UserSession *)YieldingGetLockedUserSession( steamID ); }
	CPortal2GSSession *FindPortal2GSSession( const CSteamID & steamID ) { return (CPortal2GSSession *)FindGSSession( steamID ); }
	CPortal2GSSession *YieldingGetLockedPortal2GSSession( const CSteamID & steamID ) { return (CPortal2GSSession *)YieldingGetLockedGSSession( steamID ); }

	virtual void Dump() const;
private:
	bool LoadKeyValuesFiles();
};

extern CGCPortal2 *GGCPortal2();

//-----------------------------------------------------------------------------
// Purpose: Subclasses of CGCJob that track the CGCPortal2 object that the job
//			is running on
//-----------------------------------------------------------------------------
class CGCPortal2Job : public CGCEconJob
{
public:
	CGCPortal2Job( CGCPortal2 *pGC ) : CGCEconJob( pGC ), m_pGCPortal2( pGC ) {}

protected:
	CGCPortal2 *m_pGCPortal2;
};


class CGCWGPortal2Job : public CGCWGEconJob
{
public:
	CGCWGPortal2Job( CGCPortal2 *pGC ) 
		: CGCWGEconJob( pGC ), 
		m_pGCPortal2( pGC ) {}

protected:
	CGCPortal2 *m_pGCPortal2;
};

class CGCJobFindHighestMatchID : public CGCPortal2Job
{
public:
	CGCJobFindHighestMatchID( CGCPortal2 *pGC ) : CGCPortal2Job( pGC )	{}
	bool BYieldingRunJob( void * );
};

#endif // GCPORTAL2_H
