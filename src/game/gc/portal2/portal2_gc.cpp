//========= Copyright 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "portal2_gc.h"
#include "tier1/interface.h"
//#include "portal2_gcmessages.h"
#include "gcsdk/sqlaccess/schemaupdate.h"
#include "gcsdk/accountdetails.h"
#include "filesystem.h"
#include "portal2_gs_session.h"

#include "tier1/tier1.h"
#include "tier2/tier2.h"

#include "portal2_gc_leaderboard_manager.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

CGCPortal2 g_GCPortal2;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CGCPortal2, IGameCoordinator, GAMECOORDINATOR_INTERFACE_VERSION, g_GCPortal2 );

CGCPortal2 *GGCPortal2()
{
	return &g_GCPortal2;
}


CGCPortal2::CGCPortal2( ) 
{
}


CGCPortal2::~CGCPortal2()
{
}


//-----------------------------------------------------------------------------
// Purpose: Performs initialization of stuff that the game-specific GC needs to
//			init
//-----------------------------------------------------------------------------
bool CGCPortal2::OnInit()
{
	if( !Base::OnInit() )
		return false;

	if ( !LoadKeyValuesFiles() )
		return false;

	PORTAL2_GCSCHEMA::GenerateIntrinsicSQLSchema( GSchemaFull() );

	CJobUpdateSchema *pUpdateJob = new CJobUpdateSchema( this, PORTAL2_GCSCHEMA::ITABLE_STATS_BEGIN );
	pUpdateJob->StartJob( NULL );

	GPortal2LeaderboardManager()->OnInit();

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Final step before the DLL is unloaded
//-----------------------------------------------------------------------------
void CGCPortal2::OnUninit( )
{
	Base::OnUninit();

	GPortal2LeaderboardManager()->OnUninit();
}

//-----------------------------------------------------------------------------
bool CGCPortal2::LoadKeyValuesFiles()
{
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Called every frame. Mostly updates times and pulses the job manager
//-----------------------------------------------------------------------------
bool CGCPortal2::OnMainLoopOncePerFrame( CLimitTimer &limitTimer )
{
	bool bRet = CGCGameBase::OnMainLoopOncePerFrame( limitTimer );

	GPortal2LeaderboardManager()->OnMainLoopOncePerFrame( limitTimer );

	return bRet;
}


//-----------------------------------------------------------------------------
// Purpose: Perform any post-SQL startup work
//-----------------------------------------------------------------------------
bool CGCPortal2::BYieldingFinishStartup()
{
	bool bSuccess = Base::BYieldingFinishStartup();

	bSuccess &= BYieldingInitLocalization( "resource/valve_", "GAME" );
	if ( !bSuccess )
	{
		EmitError( SPEW_GC, "Failed to load Valve localization files!\n" );
		return false;
	}

	bSuccess &= BYieldingInitLocalization( "resource/portal2_", "GAME" );
	if ( !bSuccess )
	{
		EmitError( SPEW_GC, "Failed to load Portal 2 localization files!\n" );
		return false;
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Loads all Portal2 shared objects into the cache
//-----------------------------------------------------------------------------
bool CGCPortal2::BYieldingLoadSOCache( CGCSharedObjectCache *pSOCache )
{
	return Base::BYieldingLoadSOCache( pSOCache );
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void CGCPortal2::YieldingPreTestSetup()
{
	CSQLAccess sqlAccess;
	for ( int iTable = PORTAL2_GCSCHEMA::ITABLE_STATS_BEGIN - 1; iTable >= 0; iTable-- )
	{
		CSchema &refSchema = GCSDK::GSchemaFull().GetSchema( iTable );

		// And it's policy is to wipe ...
		if ( refSchema.GetTestWipePolicy() != GCSDK::k_EWipePolicyPreserveAlways )
		{
			// Wipe the table.
			bool bSuccess = sqlAccess.BYieldingWipeTable( iTable );
			Assert( bSuccess );

			EmitInfo( SPEW_GC, 4, 4, "Wiping table %s ... %s\n", refSchema.GetPchName(), bSuccess ? "successful" : "failed" );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Creates a Portal2-specific subclass of CGCUserSession so it can store
//			extra stuff.
// Input  : steamID - the user to create a session for
//			pSOCache - the shared object cache of that user
//-----------------------------------------------------------------------------
CGCUserSession *CGCPortal2::CreateUserSession( const CSteamID & steamID, CGCSharedObjectCache *pSOCache ) const
{
	CPortal2UserSession *pSession = new CPortal2UserSession( steamID, pSOCache );
	if ( !pSession->BInit() )
	{
		delete pSession;
		return NULL;
	}
	else
	{
		return pSession;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Creates a Portal2-specific subclass of CGCUserSession so it can store
//			extra stuff.
// Input  : steamID - the user to create a session for
//			pSOCache - the shared object cache of that user
//-----------------------------------------------------------------------------
CGCGSSession *CGCPortal2::CreateGSSession( const CSteamID & steamID, CGCSharedObjectCache *pSOCache, uint32 unServerAddr, uint16 usServerPort ) const
{
	return new CPortal2GSSession( steamID, pSOCache, unServerAddr, usServerPort );
}


//-----------------------------------------------------------------------------
// Purpose: Dumps Portal2 GC stats
//-----------------------------------------------------------------------------
void CGCPortal2::Dump() const
{
	CGCGameBase::Dump();

	GPortal2LeaderboardManager()->Dump();
}

