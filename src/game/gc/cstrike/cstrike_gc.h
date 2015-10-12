//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef CSTRIKE_GC_H
#define CSTRIKE_GC_H
#ifdef _WIN32
#pragma once
#endif

#include "econ\econ_gc.h"
#include "econ\econ_jobs.h"

#include "econ_gcmessages.h"

class CGCCStrike : public CGCEcon
{
public:
	CGCCStrike( );
	virtual ~CGCCStrike();

	typedef CGCEcon Base;

	// Initialization & Shutdown
	virtual bool OnInit();
	virtual void OnUninit();
	virtual bool BYieldingFinishStartup();
	virtual bool OnMainLoopOncePerFrame( CLimitTimer &limitTimer );
	virtual bool BYieldingLoadSOCache( GCSDK::CGCSharedObjectCache *pSOCache );

	// Game specific class accessors.

private:
};

extern CGCCStrike *GGCCStrike();

//-----------------------------------------------------------------------------
// Purpose: Subclasses of CGCJob that track the CGCCStrike object that the job
//			is running on
//-----------------------------------------------------------------------------
class CGCCStrikeJob : public CGCEconJob
{
public:
	CGCCStrikeJob( CGCCStrike *pGC ) : CGCEconJob( pGC ), m_pGCCStrike( pGC ) {}

protected:
	CGCCStrike *m_pGCCStrike;
};


class CGCWGCStrikeJob : public CGCWGEconJob
{
public:
	CGCWGCStrikeJob( CGCCStrike *pGC ) 
		: CGCWGEconJob( pGC ), 
		m_pGCCStrike( pGC ) {}

protected:
	CGCCStrike *m_pGCCStrike;
};


#endif // CSTRIKE_GC_H
