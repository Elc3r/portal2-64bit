//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CPortalGSSession object
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "convar.h"

using namespace GCSDK;

GCConVar cv_gs_session_stale_seconds( "gs_session_stale_seconds", "300" );

CPortalGSSession::CPortalGSSession( const CSteamID & steamID, CSharedObjectCache *pCache, uint32 unServerAddr, uint16 usServerPort ) 
: CGCGSSession( steamID, pCache, unServerAddr, usServerPort ), m_bIsRemovingAll( false )
{
	MarkAccess();
}


// -------------------------------------------------------------------------
// Purpose: Runs on each session once every five seconds.  If you have 
//			periodic work for the session to do, add it here. This does not
//			run as part of a job, so long-running work will need to run a 
//			job to perform that work.
// -------------------------------------------------------------------------
void CPortalGSSession::Run()
{
	// If we're locked try again later
	if ( GPortalGC()->IsSteamIDLocked( GetSteamID() ) )
		return;

	CGCGSSession::Run();

	// If the session is stale, check to see if it's still around on Steam
	if ( CRTime::RTime32TimeCur() > m_rTime32LastAccess &&
		 CRTime::RTime32TimeCur() - m_rTime32LastAccess > (uint32)cv_gs_session_stale_seconds.GetInt() )
	{
		CGCJob *pJob = new CGCJobVerifySession( GPortalGC(), GetSteamID() );
		pJob->StartJob( NULL );
	}
}


// -------------------------------------------------------------------------
// Purpose: Make a note that the session was accessed so that we can age
//			them out as appropriate.
// -------------------------------------------------------------------------
void CPortalGSSession::MarkAccess()
{
	m_rTime32LastAccess = CRTime::RTime32TimeCur();
}


// -----------------------------------------------------------------------------
// Purpose: Called when users are added or removed from the session
// -----------------------------------------------------------------------------
void CPortalGSSession::PreAddUser( const CSteamID &steamIDUser )
{
}


void CPortalGSSession::PreRemoveUser( const CSteamID &steamIDUser )
{
	if ( !m_bIsRemovingAll )
	{
	}
}


void CPortalGSSession::PreRemoveAllUsers()
{
	m_bIsRemovingAll = true;
}


void CPortalGSSession::PostRemoveAllUsers()
{
	m_bIsRemovingAll = false;
}

