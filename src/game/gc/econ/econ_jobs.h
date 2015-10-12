//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef ECON_JOBS_H
#define ECON_JOBS_H
#ifdef _WIN32
#pragma once
#endif

#include "gcsdk/sharedobjecttransaction.h"

#include "econ_gc.h"
#include "econ_gcmessages.h"

class CGCEcon;

//-----------------------------------------------------------------------------
// In-job utility func
//-----------------------------------------------------------------------------
#define RETURN_WITH_ERROR( pKVResults, errorStr, resultCode )			\
{																		\
	if ( ( pKVResults ) != NULL )										\
	{																	\
	CGCWGJobMgr::SetErrorMessage( ( pKVResults ), ( errorStr ), ( resultCode ) ); \
	}																	\
	else if ( k_EResultIgnored != ( resultCode ) )						\
	{																	\
	EmitError( SPEW_GC, "Error in job %s: %s\n", GJobCur().GetName(), ( errorStr ) ); \
	}																	\
	return;																\
}

//-----------------------------------------------------------------------------
// Jobs for econ item operations.
//-----------------------------------------------------------------------------
class CGCEconJob : public CGCGameBaseJob
{
public:
	CGCEconJob( CGCEcon *pGC );

protected:
	CGCEcon *m_pGCEcon;
};

class CGCWGEconJob : public CGCGameBaseWGJob
{
public:
	CGCWGEconJob( CGCEcon *pGC );

protected:
	CGCEcon *m_pGCEcon;
};

//-----------------------------------------------------------------------------
// Job class for tool operations.
//-----------------------------------------------------------------------------
class CGCToolJob : public CGCEconJob
{
public:
	CGCToolJob( CGCEcon *pGC );

	bool InitToolJob( CSteamID ownerID );
	CEconItem* GetValidatedOwnedItem( uint64 ulItemID );

protected:
	CSteamID			m_ownerID;
	CEconUserSession*	m_pSession;
};

//-----------------------------------------------------------------------------
// Start econ jobs that are not necessary for the GC to start
//-----------------------------------------------------------------------------
void YieldingStartPostStartupEconJobs();


#endif // ECON_JOBS_H