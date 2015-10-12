//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "econ_gs_session.h"
#include "convar.h"
#include "rtime.h"
#include "econ/econ_user_session.h"
#include "econ/econ_sharedobjectcache.h"
#include "gcsdk/msgbase.h"

using namespace GCSDK;

IMPLEMENT_CLASS_MEMPOOL( CEconGSSession, 1000, CUtlMemoryPool::GROW_SLOW );

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// -----------------------------------------------------------------------------
// Purpose: Called when users are added or removed from the session
// -----------------------------------------------------------------------------
void CEconGSSession::PreAddUser( const CSteamID &steamIDUser )
{
	// We need to subscribe all existing users to the new user's cache,
	// and subscribe the new user all existing users' caches.
	CEconUserSession *pNewUserSession = GGCGameBase()->FindEconUserSession( steamIDUser );
	if ( pNewUserSession )
	{
		for ( int i = 0; i < GetUserCount(); i++ )
		{
			const CSteamID nUserID = GetUserID(i);
			CEconUserSession *pExistingUserSession = GGCGameBase()->FindEconUserSession( nUserID );
			if ( pExistingUserSession )
			{
				pExistingUserSession->GetSOCache()->AddSubscriber( steamIDUser );
				pNewUserSession->GetSOCache()->AddSubscriber( nUserID );
			}
		}
		// we can clear the cached message now, since we have taken advantage of it being built
		// for all the subscribers added
		pNewUserSession->GetSOCache()->ClearCachedSubscriptionMessage();
	}
}

// -----------------------------------------------------------------------------
// Purpose: Called when users are added or removed from the session
// -----------------------------------------------------------------------------
void CEconGSSession::PostRemoveUser( const CSteamID &steamIDUser )
{
	// We need to unsubscribe all existing users from the leaving user's cache,
	// and unsubscribe the leaving user from all existing users' caches.
	CEconUserSession *pLeavingUserSession = GGCGameBase()->FindEconUserSession( steamIDUser );
	if ( pLeavingUserSession )
	{
		for ( int i = 0; i < GetUserCount(); i++ )
		{
			const CSteamID nUserID = GetUserID(i);
			CEconUserSession *pExistingUserSession = GGCGameBase()->FindEconUserSession( nUserID );
			if ( pExistingUserSession )
			{
				pExistingUserSession->GetSOCache()->RemoveSubscriber( steamIDUser );
				pLeavingUserSession->GetSOCache()->RemoveSubscriber( nUserID );
			}
		}
	}
}
