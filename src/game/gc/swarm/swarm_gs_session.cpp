//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CSwarmGSSession object
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "convar.h"
#include "swarm_gs_session.h"

using namespace GCSDK;

GCConVar cv_gs_session_stale_seconds( "gs_session_stale_seconds", "300" );

CSwarmGSSession::CSwarmGSSession( const CSteamID & steamID, CSharedObjectCache *pCache, uint32 unServerAddr, uint16 usServerPort ) 
: CGCGSSession( steamID, pCache, unServerAddr, usServerPort )
{
	MarkAccess();
}


// -------------------------------------------------------------------------
// Purpose: Runs on each session once every five seconds.  If you have 
//			periodic work for the session to do, add it here. This does not
//			run as part of a job, so long-running work will need to run a 
//			job to perform that work.
// -------------------------------------------------------------------------
void CSwarmGSSession::Run()
{
	// If we're locked try again later
	if ( GGCSwarm()->IsSteamIDLocked( GetSteamID() ) )
		return;

	CGCGSSession::Run();

	// If the session is stale, check to see if it's still around on Steam
	if ( CRTime::RTime32TimeCur() > m_rTime32LastAccess &&
		 CRTime::RTime32TimeCur() - m_rTime32LastAccess > (uint32)cv_gs_session_stale_seconds.GetInt() )
	{
		CGCJob *pJob = new CGCJobVerifySession( GGCSwarm(), GetSteamID() );
		pJob->StartJob( NULL );
	}
}


// -------------------------------------------------------------------------
// Purpose: Make a note that the session was accessed so that we can age
//			them out as appropriate.
// -------------------------------------------------------------------------
void CSwarmGSSession::MarkAccess()
{
	m_rTime32LastAccess = CRTime::RTime32TimeCur();
}
