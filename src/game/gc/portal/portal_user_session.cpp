//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CPortalUserSession object
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include <time.h>
#include "convar.h"
#include "rtime.h"

using namespace GCSDK;

GCConVar cv_user_session_stale_seconds( "user_session_stale_seconds", "300" );



CPortalUserSession::CPortalUserSession( const CSteamID & steamID, GCSDK::CSharedObjectCache *pCache ) 
: CGCUserSession( steamID, pCache ),
	m_pGameAccount( NULL )
{
}


bool CPortalUserSession::BInit()
{
	if ( NULL == GetSOCache() )
		return false;

	CSharedObjectTypeCache *pTypeCache = GetSOCache()->GetTypeCache( CSchGameAccount::k_iTable );
	Assert( pTypeCache && pTypeCache->GetCount() == 1 );
	if( !pTypeCache || pTypeCache->GetCount() != 1 )
	{
		EmitError( SPEW_GC, "Game account load failed. Session for %s will be thrown out.\n", GetSteamID().Render() );
		return false;
	}

	m_pGameAccount = (CPortalGameAccount*)pTypeCache->GetObject( 0 );

	pTypeCache = GetSOCache()->GetTypeCache( CSchGameAccountClient::k_iTable );
	Assert( pTypeCache && pTypeCache->GetCount() == 1 );
	if( !pTypeCache || pTypeCache->GetCount() != 1 )
	{
		EmitError( SPEW_GC, "Game account client load failed. Session for %s will be thrown out.\n", GetSteamID().Render() );
		return false;
	}

	m_pGameAccountClient = (CPortalGameAccountClient*)pTypeCache->GetObject( 0 );

	MarkAccess();

	return true;
}


bool CPortalUserSession::BSetServer( const CSteamID &steamIDGS )
{
	if ( CGCUserSession::BSetServer( steamIDGS ) )
	{
		if( steamIDGS.IsValid() )
		{
			GetSOCache()->AddSubscriber( steamIDGS );
		}
		return true;
	}

	return false;
}


bool CPortalUserSession::BLeaveServer()
{
	if ( GetSteamIDGS().BGameServerAccount() )
	{
		GetSOCache()->RemoveSubscriber( GetSteamIDGS() );
	}

	return CGCUserSession::BLeaveServer();
}


// -------------------------------------------------------------------------
// Purpose: Runs on each session once every five seconds.  If you have 
//			periodic work for the session to do, add it here. This does not
//			run as part of a job, so long-running work will need to run a 
//			job to perform that work.
// -------------------------------------------------------------------------
void CPortalUserSession::Run()
{
	// If we're locked try again later
	if ( GPortalGC()->IsSteamIDLocked( GetSteamID() ) )
		return;

	CGCUserSession::Run();

	// If the session is stale, check to see if it's still around on Steam
	if ( CRTime::RTime32TimeCur() > m_rTime32LastAccess &&
		CRTime::RTime32TimeCur() - m_rTime32LastAccess > (uint32)cv_user_session_stale_seconds.GetInt() )
	{
		CGCJob *pJob = new CGCJobVerifySession( GPortalGC(), GetSteamID() );
		pJob->StartJob( NULL );
	}
}


// -------------------------------------------------------------------------
// Purpose: Make a note that the session was accessed so that we can age
//			them out as appropriate.
// -------------------------------------------------------------------------
void CPortalUserSession::MarkAccess()
{
	m_rTime32LastAccess = CRTime::RTime32TimeCur();
}


// -------------------------------------------------------------------------
// Purpose: Dumps useful information about the TF user session
// -------------------------------------------------------------------------
void CPortalUserSession::Dump() const
{
	CGCUserSession::Dump();
}
