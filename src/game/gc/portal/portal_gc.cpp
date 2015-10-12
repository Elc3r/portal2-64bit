//========= Copyright 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "portal_gc.h"
#include "tier1/interface.h"
#include "portal_gcmessages.h"
#include "gcsdk/sqlaccess/schemaupdate.h"
#include "filesystem.h"
#include "portal_game_account_client.h"

#include "tier1/tier1.h"
#include "tier2/tier2.h"
#include "tier1/netadr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

extern void InitGCPortalMessageTypes();


CPortalGC g_PortalGC;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CPortalGC, IGameCoordinator, GAMECOORDINATOR_INTERFACE_VERSION, g_PortalGC );

CPortalGC *GPortalGC()
{
	return &g_PortalGC;
}


CPortalGC::CPortalGC( ) 
{
}


CPortalGC::~CPortalGC()
{
}


//-----------------------------------------------------------------------------
// Purpose: Performs initialization of stuff that the game-specific GC needs to
//			init
//-----------------------------------------------------------------------------
bool CPortalGC::BInit( AppId_t unAppID, const char *pchAppPath, IGameCoordinatorHost *pHost )
{
	InitGCPortalMessageTypes();

	if( !Base::BInit( unAppID, pchAppPath, pHost ) )
		return false;

	PORTAL_GCSCHEMA::GenerateIntrinsicSQLSchema( GSchemaFull() );

	REG_SCHEMA_SHARED_OBJECT_SUBCLASS( CPortalGameAccount, 0 );
	REG_SCHEMA_SHARED_OBJECT_SUBCLASS( CPortalGameAccountClient, k_SOFlag_SendToUsers );
	
	CJobUpdateSchema *pUpdateJob = new CJobUpdateSchema( this, PORTAL_GCSCHEMA::ITABLE_STATS_BEGIN );
	pUpdateJob->StartJob( NULL );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Final step before the DLL is unloaded
//-----------------------------------------------------------------------------
void CPortalGC::Uninit( )
{
	Base::Uninit();
}


//-----------------------------------------------------------------------------
// Purpose: Called every frame. Mostly updates times and pulses the job manager
//-----------------------------------------------------------------------------
bool CPortalGC::BMainLoopOncePerFrame( uint64 ulLimitMicroseconds )
{
	bool bRet = CGCGameBase::BMainLoopOncePerFrame( ulLimitMicroseconds );

	return bRet;
}


//-----------------------------------------------------------------------------
// Purpose: Perform any post-SQL startup work
//-----------------------------------------------------------------------------
bool CPortalGC::BYieldingFinishStartup()
{
	return true;
}


//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
void CPortalGC::YieldingGracefulShutdown()
{
	if( !BWriteConfig() )
	{
		EmitError( SPEW_GC, "Unable to write gcconfig.vdf" );
	}

	// TODO: wait for jobs to finish

	// write all the caches out
	YieldingWritebackDirtyCaches( 0 );
}


//-----------------------------------------------------------------------------
// Purpose: Loads all TF shared objects into the cache
//-----------------------------------------------------------------------------
bool CPortalGC::BYieldingLoadSOCache( CSharedObjectCache *pSOCache )
{
	// game servers don't have anything in their caches.
	if( !pSOCache->GetOwner().BIndividualAccount() )
		return true;

	uint32 unAccountID = pSOCache->GetOwner().GetAccountID();

	// Build the query. We only need to do that once.
	static CFmtStr1024 sLoadQuery;
	if ( 0 == sLoadQuery.Length() )
	{
		sLoadQuery.Append( 
		"DECLARE @AccountID int "
		"SET @AccountID = ? " );

		// GameAccount
		CFmtStr1024 sStatement;
		BuildSelectStatementText( &sStatement, CSET_FULL( CSchGameAccount ) );
		sStatement.Append( " WHERE AccountID = @AccountID " );
		sLoadQuery.Append( sStatement );

		// GameAccountClient
		BuildSelectStatementText( &sStatement, CSET_FULL( CSchGameAccountClient ) );
		sStatement.Append( " WHERE AccountID = @AccountID " );
		sLoadQuery.Append( sStatement );
	}

	// Load the cache from SQL
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( unAccountID );
	if( !sqlAccess.BYieldingExecute( "CPortalGC::BYieldingLoadSOCache", sLoadQuery ) )
		return false;

	if ( sqlAccess.GetResultSetCount() != 2 )
		return false;

	// load the game account
	if ( !pSOCache->BYieldingLoadSchSingleton<CPortalGameAccount>( sqlAccess.GetResults()->GetResultSet(0), CSET_FULL( CSchGameAccount ), CPortalGameAccount( unAccountID ) ) )
		return false;

	// load the game client account
	if ( !pSOCache->BYieldingLoadSchSingleton<CPortalGameAccountClient>( sqlAccess.GetResults()->GetResultSet(1), CSET_FULL( CSchGameAccountClient ), CPortalGameAccountClient( unAccountID ) ) )
		return false;

	return true;
}


void CPortalGC::YieldingSessionStartPlaying( CGCUserSession *pSession )
{
	CGCBase::YieldingSessionStartPlaying( pSession );
//	EmitInfo( SPEW_GC, 3, 3, "SessionStartPlaying(%s)\n", pSession->GetSteamID().Render() );
	
	// subscribe the owner of the cache to its own cache
	pSession->GetSOCache()->AddSubscriber( pSession->GetSteamID() );

}


void CPortalGC::YieldingSessionStopPlaying( CGCUserSession *pSession )
{
	CGCBase::YieldingSessionStopPlaying( pSession );
//	EmitInfo( SPEW_GC, 3, 3, "SessionStopPlaying(%s)\n", pSession->GetSteamID().Render() );
	pSession->GetSOCache()->RemoveSubscriber( pSession->GetSteamID() );
}


void CPortalGC::YieldingSessionStartServer( CGCGSSession *pSession )
{
	CGCBase::YieldingSessionStartServer( pSession );
//	EmitInfo( SPEW_GC, 3, 3, "SessionStartServer(%s)\n", pSession->GetSteamID().Render() );
}


void CPortalGC::YieldingSessionStopServer( CGCGSSession *pSession )
{
	CGCBase::YieldingSessionStopServer( pSession );
	//	EmitInfo( SPEW_GC, 3, 3, "SessionStopServer(%s)\n", pSession->GetSteamID().Render() );
	RemoveSOCache( pSession->GetSteamID() );
	pSession->RemoveSOCache();
}


//-----------------------------------------------------------------------------
// Purpose: Creates a TF-specific subclass of CGCUserSession so it can store
//			extra stuff.
// Input  : steamID - the user to create a session for
//			pSOCache - the shared object cache of that user
//-----------------------------------------------------------------------------
CGCUserSession *CPortalGC::CreateUserSession( const CSteamID & steamID, CSharedObjectCache *pSOCache ) const
{
	CPortalUserSession *pSession = new CPortalUserSession( steamID, pSOCache );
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
// Purpose: Creates a TF-specific subclass of CGCUserSession so it can store
//			extra stuff.
// Input  : steamID - the user to create a session for
//			pSOCache - the shared object cache of that user
//-----------------------------------------------------------------------------
CGCGSSession *CPortalGC::CreateGSSession( const CSteamID & steamID, CSharedObjectCache *pSOCache, uint32 unServerAddr, uint16 usServerPort ) const
{
	return new CPortalGSSession( steamID, pSOCache, unServerAddr, usServerPort );
}

//-----------------------------------------------------------------------------
// Purpose: Find the CPortalGameAccountClient associated with the code (if any)
//			and mark it as deserving the new radio content.
// Input  : unRadioCode - Code retrived from the web gateway 
//-----------------------------------------------------------------------------
void CPortalGC::ValidateEntryCodeFromWG( const uint32 & unRadioCode )
{
	
}


