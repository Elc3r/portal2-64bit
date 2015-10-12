//========= Copyright 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "cstrike_gc.h"

#include "tier1/interface.h"
#include "tier1/tier1.h"
#include "tier2/tier2.h"
#include "tier1/netadr.h"

#include "shared_gcmessages.h"

#include "gcsdk/sqlaccess/schemaupdate.h"
#include "gcsdk/accountdetails.h"
#include "gcsdk/gcleaderboardapi.h"
#include "gcsdk/sharedobjecttransaction.h"

#include "econ_game_account_client.h"
#include "econ_item.h"
#include "econ/econ_sharedobjectcache.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

extern void InitGCCStrikeMessageTypes();

// -------------------------------------------------------------------------
// Global Accessor
// -------------------------------------------------------------------------

CGCCStrike g_GCCStrike;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CGCCStrike, IGameCoordinator, GAMECOORDINATOR_INTERFACE_VERSION, g_GCCStrike );


CGCCStrike *GGCCStrike()
{
	return &g_GCCStrike;
}


// -------------------------------------------------------------------------
// CGCCStrike
// -------------------------------------------------------------------------

CGCCStrike::CGCCStrike( ) 
{
	KeyValues::SetUseGrowableStringTable( true );
}


CGCCStrike::~CGCCStrike()
{
}

//-----------------------------------------------------------------------------
// Purpose: Performs initialization of stuff that the game-specific GC needs to
//			init
//-----------------------------------------------------------------------------
bool CGCCStrike::OnInit()
{
	if ( !Base::OnInit() )
		return false;

	CSTRIKE_GCSCHEMA::GenerateIntrinsicSQLSchema( GSchemaFull() );

	CJobUpdateSchema *pUpdateJob = new CJobUpdateSchema( this, CSTRIKE_GCSCHEMA::ITABLE_STATS_BEGIN );
	pUpdateJob->StartJob( NULL );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Final step before the DLL is unloaded
//-----------------------------------------------------------------------------
void CGCCStrike::OnUninit( )
{
	Base::OnUninit();
}


//-----------------------------------------------------------------------------
// Purpose: Called every frame. Mostly updates times and pulses the job manager.
//-----------------------------------------------------------------------------
bool CGCCStrike::OnMainLoopOncePerFrame( CLimitTimer &limitTimer )
{
	bool bRet = Base::OnMainLoopOncePerFrame( limitTimer );

	if ( !BIsStartupComplete() )
		return bRet;

	return bRet;
}

//-----------------------------------------------------------------------------
// Purpose: Perform any post-SQL startup work
//-----------------------------------------------------------------------------
bool CGCCStrike::BYieldingFinishStartup()
{
	bool bSuccess = Base::BYieldingFinishStartup();

	bSuccess &= BYieldingInitLocalization( "resource/cstrike_", "GAME" );
	if ( !bSuccess )
	{
		EmitError( SPEW_GC, "Failed to load localization files!\n" );
		return false;
	}

	return bSuccess;
}


//-----------------------------------------------------------------------------
// Purpose: Loads all TF shared objects into the cache.
//-----------------------------------------------------------------------------
bool CGCCStrike::BYieldingLoadSOCache( CGCSharedObjectCache *pSOCache )
{
	if ( !Base::BYieldingLoadSOCache( pSOCache ) )
		return false;

	return true;
}


