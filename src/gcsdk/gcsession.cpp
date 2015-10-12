//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Holds the CGCSession class
//
//=============================================================================
#include "stdafx.h"
#include "gcsession.h"

#include "gcsdk_gcmessages.pb.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace GCSDK
{
//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CGCSession::CGCSession( const CSteamID & steamID, CGCSharedObjectCache *pSOCache )
: m_steamID( steamID ), 
  m_pSOCache( pSOCache ),
  m_bIsShuttingDown( false ),
  m_osType( k_eOSUnknown ),
  m_bIsTestSession( false ),
  m_unIPPublic( 0 )
{
}


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CGCSession::~CGCSession()
{
}


//-----------------------------------------------------------------------------
// Purpose: The run function is called on each session (user and gameserver) 
//			approximately every k_nUserSessionRunInterval microseconds (or 
//			k_nGSSessionRunInterval for GS Sessions)
//-----------------------------------------------------------------------------
void CGCSession::Run()
{
	// nothing to do here in the base class
}


//-----------------------------------------------------------------------------
// Purpose: Returns the type of OS this session is running from
//-----------------------------------------------------------------------------
EOSType CGCSession::GetOSType() const
{
	return m_osType;
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if this session is a test session
//-----------------------------------------------------------------------------
bool CGCSession::IsTestSession() const
{
	return m_bIsTestSession;
}

//-----------------------------------------------------------------------------
uint32 CGCSession::GetIPPublic() const
{
	return m_unIPPublic;
}

//-----------------------------------------------------------------------------
// Purpose: Claims all the memory for the session object
//-----------------------------------------------------------------------------
#ifdef DBGFLAG_VALIDATE
void CGCSession::Validate( CValidator &validator, const char *pchName )
{
	VALIDATE_SCOPE();
}
#endif // DBGFLAG_VALIDATE


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CGCUserSession::~CGCUserSession()
{
	if ( m_steamIDGS.BGameServerAccount() )
	{
		EmitError( SPEW_GC, "Destroying user %s while still connected to server %s\n", GetSteamID().Render(), GetSteamIDGS().Render() );
	}
}

bool CGCUserSession::BInit()
{
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Sets the session's game server to the given SteamID. This will
//	cause the session to leave the current server it's on, it any
// Returns: True if the user's session was added to the GS's session.
//			False if the session could not be found or if the user was already
//			on the server.
//-----------------------------------------------------------------------------
bool CGCUserSession::BSetServer( const CSteamID &steamIDGS )
{
	if ( steamIDGS == m_steamIDGS )
		return false;

	BLeaveServer();

	if( steamIDGS.IsValid() )
	{
		CGCGSSession *pGSSession = GGCBase()->FindGSSession( steamIDGS );
		if ( !pGSSession )
		{
			EmitError( SPEW_GC, "User %s attempting to join server %s which has no session\n", GetSteamID().Render(), steamIDGS.Render() );
			return false;
		}

		if ( !pGSSession->BAddUser( GetSteamID() ) )
		{
			EmitWarning( SPEW_GC, SPEW_ALWAYS, "Server %s already had user %s in its user list\n", steamIDGS.Render(), GetSteamID().Render() );
			// Fall through
		}
	}

	m_steamIDGS = steamIDGS;
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Removes the session from the given game server
// Returns: True if the user's session was removed from the GS's session.
//			False if the session could not be found or if the user was not found
//			on the server.
//-----------------------------------------------------------------------------
bool CGCUserSession::BLeaveServer()
{
	if( m_steamIDGS.IsValid() )
	{
		// Remember the last server we were connected to
		m_steamIDGSPrev = m_steamIDGS;

		CGCGSSession *pGSSession = GGCBase()->FindGSSession( m_steamIDGS );
		if ( pGSSession )
		{
			pGSSession->BRemoveUser( GetSteamID() );
		}
	}

	m_steamIDGS = CSteamID();
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Dumps useful information about this session
//-----------------------------------------------------------------------------
void CGCUserSession::Dump( bool bFull ) const
{
// this is ifdef'd out in Steam because GCSDK can't depend on steamid.cpp
#ifndef STEAM
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "User Session %s (%s)\n", GetSteamID().Render(), BIsShuttingDown() ? "SHUTTING DOWN" : "Active" );
	CJob *pJob = GGCBase()->PJobHoldingLock( GetSteamID() );
	if( pJob )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\t LOCKED BY: %s\n", pJob->GetName() );
	}
	if( bFull && GetSOCache() )
		GetSOCache()->Dump();
	if( GetSteamIDGS().BGameServerAccount() )
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tGameserver: %s\n", GetSteamIDGS().Render() );
#endif
}


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CGCGSSession::CGCGSSession( const CSteamID & steamID, CGCSharedObjectCache *pCache, uint32 unServerAddr, uint16 usServerPort ) 
: CGCSession( steamID, pCache ), m_unServerAddr( unServerAddr ), m_usServerPort( usServerPort )	
, m_bServerHibernating( false )
{	
	Assert( unServerAddr && usServerPort );

	m_unServerPublicIPAddr = 0;
	m_unServerPrivateIPAddr = 0;
	m_unServerPort = 0;
	m_unServerTVPort = 0;
	m_serverType = 0;
	m_region = 0;
}

//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CGCGSSession::~CGCGSSession()
{
	if ( m_vecUsers.Count() > 0 )
	{
		EmitError( SPEW_GC, "Destroying game server %s while %d users are still connected\n", GetSteamID().Render(), m_vecUsers.Count() );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Adds a user to the list of users active on the game server
// Returns: True if the user was added, false if the user was already on this
//	server.
//-----------------------------------------------------------------------------
bool CGCGSSession::BAddUser( const CSteamID &steamIDUser )
{
	if( m_vecUsers.HasElement( steamIDUser ) )
		return false;

	PreAddUser( steamIDUser );
	m_vecUsers.AddToTail( steamIDUser );
	PostAddUser( steamIDUser );
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Removes a user from the list of users active on the game server
// Returns: True if the user was added, false if the user was not already on 
//	this server.
//-----------------------------------------------------------------------------
bool CGCGSSession::BRemoveUser( const CSteamID &steamIDUser )
{
	int nIndex = m_vecUsers.Find( steamIDUser );
	if ( !m_vecUsers.IsValidIndex( nIndex ) )
		return false;

	PreRemoveUser( steamIDUser );
	m_vecUsers.Remove( nIndex );
	PostRemoveUser( steamIDUser );
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Removes all users from the list of game server users.
//-----------------------------------------------------------------------------
void CGCGSSession::RemoveAllUsers()
{
	if ( 0 == m_vecUsers.Count() )
		return;

	PreRemoveAllUsers();

	// Iterate all the users and tell them to leave this server.
	// Using back because the users will remove themselves from
	// this list during this function
	FOR_EACH_VEC_BACK( m_vecUsers, i )
	{
		CGCUserSession *pUserSession = GGCBase()->FindUserSession( m_vecUsers[i] );
		if ( pUserSession )
		{
			pUserSession->BLeaveServer();
		}
	}

	// Catch anyone we don't have a session for anymore
	m_vecUsers.RemoveAll();

	PostRemoveAllUsers();
}

#define iptod(x) ((x)>>24&0xff), ((x)>>16&0xff), ((x)>>8&0xff), ((x)&0xff)

//-----------------------------------------------------------------------------
// Purpose: Dumps useful information about this session
//-----------------------------------------------------------------------------
void CGCGSSession::Dump( bool bFull ) const
{
// this is ifdef'd out in Steam because GCSDK can't depend on steamid.cpp
#ifndef STEAM
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "GS Session %s\n", GetSteamID().Render() );
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tPublicIP: %u.%u.%u.%u  PrivateIP: %u.%u.%u.%u  Port: %u  TVPort: %u\n", 
			  iptod( m_unServerPublicIPAddr ), iptod( m_unServerPrivateIPAddr ), m_unServerPort, m_unServerTVPort );
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tKey: \"%s\"  %s\n", 
			  m_serverKey.String(), m_bServerHibernating ? "(hibernating)" : "(not hibernating)" );
	CJob *pJob = GGCBase()->PJobHoldingLock( GetSteamID() );
	if( pJob )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\t LOCKED BY: %s\n", pJob->GetName() );
	}
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\t%d users:\n", m_vecUsers.Count() );
	FOR_EACH_VEC( m_vecUsers, nUser )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\t\t%s\n", m_vecUsers[nUser].Render() );
	}
	if( GetSOCache() )
	{
		if ( bFull )
		{
			GetSOCache()->Dump();
		}
		else
		{
			EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\t SO Cache Versin: %llu\n", GetSOCache()->GetVersion() );
		}
	}
#endif
}


//-----------------------------------------------------------------------------
// Purpose: Claims all the memory for the session object
//-----------------------------------------------------------------------------
#ifdef DBGFLAG_VALIDATE
void CGCGSSession::Validate( CValidator &validator, const char *pchName )
{
	CGCSession::Validate( validator, pchName);

	VALIDATE_SCOPE();

	ValidateObj( m_vecUsers );
}
#endif // DBGFLAG_VALIDATE


//-----------------------------------------------------------------------------
// Purpose: Client says it needs the SO Cache
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCCacheSubscriptionRefresh: public CGCJob
{
public:
	CGCCacheSubscriptionRefresh( CGCBase *pGC ) : CGCJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCCacheSubscriptionRefresh::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgSOCacheSubscriptionRefresh> msg( pNetPacket );

	CSteamID steamID( msg.Hdr().client_steam_id() );

	CSteamID steamIDCacheOwner( msg.Body().owner() );
	CGCSharedObjectCache *pCache = m_pGC->FindSOCache( steamIDCacheOwner );
	if ( pCache == NULL || !pCache->BIsSubscribed( steamID ) )
	{
		return false;
	}

	pCache->SendSubscriberMessage( steamID );

	return true;
}

GC_REG_JOB( CGCBase, CGCCacheSubscriptionRefresh, "CGCCacheSubscriptionRefresh", k_ESOMsg_CacheSubscriptionRefresh, k_EServerTypeGC );

} // namespace GCSDK

