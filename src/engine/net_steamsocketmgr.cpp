//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: "Steam" based pseudo socket support (PC only)
//
// $NoKeywords: $
//
//=============================================================================//
#include "net_ws_headers.h"

#if !defined(_X360) && !defined(NO_STEAM) && !defined(DEDICATED)
#define USE_STEAM_SOCKETS
#endif

#if defined( USE_STEAM_SOCKETS )

#include "cl_steamauth.h"
#include "tier1/tokenset.h"
#include "utlmap.h"

// matchmaking
#include "matchmaking/imatchframework.h"
#include "matchmaking/iplayer.h"
#include "matchmaking/imatchtitle.h"
#include "matchmaking/mm_helpers.h"

// for INetSupport defines
#include "engine/inetsupport.h"


ConVar net_steamcnx_debug( "net_steamcnx_debug", "1", 0, "Show debug spew for steam based connections, 2 shows all network traffic for steam sockets." );
static ConVar net_steamcnx_enabled( "net_steamcnx_enabled", "1", FCVAR_RELEASE, "Use steam connections on listen server as a fallback, 2 forces use of steam connections instead of raw UDP." );
static ConVar net_steamcnx_allowrelay( "net_steamcnx_allowrelay", "1", FCVAR_RELEASE | FCVAR_ARCHIVE, "Allow steam connections to attempt to use relay servers as fallback (best if specified on command line:  +net_steamcnx_allowrelay 1)" );

#define STEAM_CNX_COLOR Color( 255, 255, 100, 255 )

extern ConVar cl_timeout;

static const tokenset_t< ESocketIndex_t > s_SocketIndexMap[] =
{						 
	{ "NS_CLIENT",		NS_CLIENT		},                          
	{ "NS_SERVER",		NS_SERVER		},                          
#ifdef _X360
	{ "NS_X360_SYSTEMLINK",	NS_X360_SYSTEMLINK	},
	{ "NS_X360_LOBBY",		NS_X360_LOBBY		},
	{ "NS_X360_TEAMLINK",	NS_X360_TEAMLINK	},
#endif
	{ "NS_HLTV",		NS_HLTV			},
	{ NULL,             (ESocketIndex_t)-1 }
};

static const tokenset_t< EP2PSessionError > s_EP2PSessionErrorIndexMap[] =
{
	{ "None", k_EP2PSessionErrorNone },
	{ "Not running app", k_EP2PSessionErrorNotRunningApp },					// target is not running the same game
	{ "No rights to app", k_EP2PSessionErrorNoRightsToApp },				// local user doesn't own the app that is running
	{ "User not logged in", k_EP2PSessionErrorDestinationNotLoggedIn },		// target user isn't connected to Steam
	{ "Timeout", k_EP2PSessionErrorTimeout }
};



// Why are there two Steam P2P channels instead of one client/server channel?
//
// We use a client receive channel and a server receive channel to simulate sockets. When a user is running a listen server, ::recvfrom will be called
// simultaneously by both the server & client objects. If we were only using one channel, we would need to parse each packet received on that channel,
// determine if really intended for the callers socket, and potentially store if for another socket.

// code in this file only handles two types of sockets
static inline bool IsSteamSocketType( ESocketIndex_t eSocketType )
{
	return (eSocketType == NS_CLIENT || eSocketType == NS_SERVER);	
}

// assumes you have already called IsSteamSocketType
static inline int GetChannelForSocketType( ESocketIndex_t eSocketType )
{
	return (eSocketType == NS_CLIENT) ? INetSupport::SP2PC_RECV_CLIENT : INetSupport::SP2PC_RECV_SERVER;
}

// each virtual socket we have open to another user
class CSteamSocket
{
public:
	explicit CSteamSocket( const CSteamID &steamIdRemote, ESocketIndex_t eSocketType, const netadr_t &addr );

	const CSteamID &GetSteamID() const { return m_steamID; }
	ESocketIndex_t GetSocketType() const { return m_eSocketType; }
	const netadr_t &GetNetAddress() const { return m_addr; }

	inline ESocketIndex_t GetRemoteSocketType() const
	{
		return ( m_eSocketType == NS_CLIENT ) ? NS_SERVER : NS_CLIENT;
	}

	inline int GetRemoteChannel() const
	{
		return GetChannelForSocketType( GetRemoteSocketType() );
	}

	inline int GetLocalChannel() const
	{
		return GetChannelForSocketType( m_eSocketType );
	}

private:
	CSteamID		m_steamID;			// SteamID of other user
	ESocketIndex_t	m_eSocketType;		// The socket type this connection was created on
	netadr_t		m_addr;				// The fake net address we have returned for this user
};

CSteamSocket::CSteamSocket( const CSteamID &steamIdRemote, ESocketIndex_t eSocketType, const netadr_t &addr ) :
	m_steamID( steamIdRemote ), 
	m_eSocketType( eSocketType ),
	m_addr( addr )
{
}


class CSteamSocketMgr : public ISteamSocketMgr
{
public:
	CSteamSocketMgr();
	~CSteamSocketMgr();

	virtual void Init();
	virtual void Shutdown();

	virtual ISteamSocketMgr::ESteamCnxType GetCnxType();

	virtual void OpenSocket( int s, int nModule, int nSetPort, int nDefaultPort, const char *pName, int nProtocol, bool bTryAny );
	virtual void CloseSocket( int nModule );

	virtual int sendto( int s, const char * buf, int len, int flags, const struct sockaddr * to, int tolen );
	virtual int recvfrom( int s, char * buf, int len, int flags, struct sockaddr * from, int * fromlen );

	virtual uint64 GetSteamIDForRemote( const netadr_t &remote );

	// client connection state
	STEAM_CALLBACK( CSteamSocketMgr, OnP2PSessionRequest, P2PSessionRequest_t, m_callbackP2PSessionRequest );
	STEAM_CALLBACK( CSteamSocketMgr, OnP2PSessionConnectFail, P2PSessionConnectFail_t, m_callbackP2PSessionConnectFail );

	CSteamSocket *InitiateConnection( ESocketIndex_t eSocketType, const CSteamID &steamID, const byte *data, size_t len );
	void DestroyConnection( ESocketIndex_t eSocketType, const CSteamID &steamID );

	void PrintStatus();

private:
	CSteamSocket *CreateConnection( ESocketIndex_t eSocketType, const CSteamID &steamID );
	void DestroyConnection( CSteamSocket *pSocket );	
	
	bool GetTypeForSocket( int s, ESocketIndex_t *peType );
	netadr_t GenerateRemoteAddress();

	CSteamSocket *FindSocketForAddress( const netadr_t &adr );
	CSteamSocket *FindSocketForUser( ESocketIndex_t eSocketType, const CSteamID &steamID );

	bool IsValid() const
	{
		return m_bInitialized && Steam3Client().SteamNetworking();
	}

	// For Remote clients
	CUtlVector< CSteamSocket * > m_vecRemoteSockets;
	CUtlMap< netadr_t, CSteamSocket * > m_mapAdrToSteamSocket;
	CUtlMap< int, ESocketIndex_t > m_mapSocketToESocketType;

	int			m_nNextRemoteAddress;
	bool		m_bInitialized;
};

CSteamSocketMgr::CSteamSocketMgr() : 
	m_bInitialized( false ),
	m_nNextRemoteAddress( 1 ),
	m_mapAdrToSteamSocket( 0, 0, DefLessFunc( netadr_t ) ),
	m_mapSocketToESocketType( 0, 0, DefLessFunc( int ) ),
	m_callbackP2PSessionRequest( this, &CSteamSocketMgr::OnP2PSessionRequest ),
	m_callbackP2PSessionConnectFail( this, &CSteamSocketMgr::OnP2PSessionConnectFail )
{
}

CSteamSocketMgr::~CSteamSocketMgr()
{
}

void CSteamSocketMgr::Init()
{
	m_bInitialized = true;
	if ( Steam3Client().SteamNetworking() )
		Steam3Client().SteamNetworking()->AllowP2PPacketRelay( net_steamcnx_allowrelay.GetBool() );
}

void CSteamSocketMgr::Shutdown()
{
	if ( !IsValid() )
		return;

	// Destroy remote sockets
	FOR_EACH_VEC_BACK( m_vecRemoteSockets, i )
	{
		CSteamSocket *pSocket = m_vecRemoteSockets[i];
		// this will delete pSocket
		DestroyConnection( pSocket );
	}
	m_vecRemoteSockets.RemoveAll();

	Assert( m_mapAdrToSteamSocket.Count() == 0 );
	m_mapAdrToSteamSocket.RemoveAll();
	m_mapSocketToESocketType.RemoveAll();

	m_bInitialized = false;
}

netadr_t CSteamSocketMgr::GenerateRemoteAddress()
{
	netadr_t ret( m_nNextRemoteAddress++, STEAM_CNX_PORT );
	return ret;
}

void CSteamSocketMgr::OpenSocket( int s, int nModule, int nSetPort, int nDefaultPort, const char *pName, int nProtocol, bool bTryAny )
{
	if ( !IsValid() )
		return;

	ESocketIndex_t eSocketType = ESocketIndex_t( nModule );

	if ( !IsSteamSocketType( eSocketType ) )
		return;	

	// make sure we dont have a socket for this type
	FOR_EACH_MAP_FAST( m_mapSocketToESocketType, i )
	{
		if ( m_mapSocketToESocketType[i] == eSocketType )
		{
			AssertMsg1( false, "Already have a socket for this type: %s", s_SocketIndexMap->GetNameByToken( eSocketType ) );
			return;
		}
	}

	// save socket
	m_mapSocketToESocketType.InsertOrReplace( s, eSocketType );

	if ( net_steamcnx_debug.GetBool() )
	{
		ConColorMsg( STEAM_CNX_COLOR, "Opened Steam Socket %s ( socket %d )\n", s_SocketIndexMap->GetNameByToken( eSocketType ), s );
	}
}

void CSteamSocketMgr::CloseSocket( int nModule )
{
	if ( !IsValid() )
		return;

	ESocketIndex_t eSocketType = ESocketIndex_t( nModule );
	if ( !IsSteamSocketType( eSocketType ) )
		return;

	if ( net_steamcnx_debug.GetBool() )
	{
		ConColorMsg( STEAM_CNX_COLOR, "Closed Steam Socket %s\n", s_SocketIndexMap->GetNameByToken( eSocketType ) );
	}

	FOR_EACH_VEC_BACK( m_vecRemoteSockets, i )
	{
		CSteamSocket *pSocket = m_vecRemoteSockets[i];
		if ( pSocket->GetSocketType() == eSocketType )
			DestroyConnection( pSocket );
	}
	
	FOR_EACH_MAP( m_mapSocketToESocketType, i )
	{
		if ( m_mapSocketToESocketType[ i ] == eSocketType )
		{
			m_mapSocketToESocketType.RemoveAt( i );
			break;
		}
	}
}

CSteamSocket *CSteamSocketMgr::InitiateConnection( ESocketIndex_t eSocketTypeFrom, const CSteamID &steamID, const byte *data, size_t len )
{
	CSteamSocket *pSocket = CreateConnection( eSocketTypeFrom, steamID );
	if ( !pSocket )
		return NULL;

	// don't have to wait for a connection to be established.. just send the packet
	if ( !Steam3Client().SteamNetworking()->SendP2PPacket( pSocket->GetSteamID(), data, len, k_EP2PSendReliable, pSocket->GetRemoteChannel() ) )
	{
		DestroyConnection( eSocketTypeFrom, steamID );
		return NULL;
	}

	return pSocket;
}

CSteamSocket *CSteamSocketMgr::CreateConnection( ESocketIndex_t eSocketType, const CSteamID &steamID )
{
	if ( !IsValid() )
		return NULL;

	// if we already have a socket for this user, return that
	CSteamSocket *pSocket = FindSocketForUser( eSocketType, steamID );
	if ( pSocket )
		return pSocket;

	netadr_t adrRemote = GenerateRemoteAddress();
	ConColorMsg( STEAM_CNX_COLOR, "Generated %s for %llx\n", adrRemote.ToString(), steamID.ConvertToUint64() );

	// create
	pSocket = new CSteamSocket( steamID, eSocketType, adrRemote );
	m_mapAdrToSteamSocket.Insert( adrRemote, pSocket );
	m_vecRemoteSockets.AddToTail( pSocket );

	if ( net_steamcnx_debug.GetBool() )
	{
		ConColorMsg( STEAM_CNX_COLOR, "Created %s connection to %llx\n", s_SocketIndexMap->GetNameByToken( eSocketType ), steamID.ConvertToUint64() );
	}

	return pSocket;
}

void CSteamSocketMgr::DestroyConnection( CSteamSocket *pSocket )
{
	if ( !IsValid() || !pSocket )
		return;	

	// remove from address map & vector
	m_mapAdrToSteamSocket.Remove( pSocket->GetNetAddress() );
	m_vecRemoteSockets.FindAndFastRemove( pSocket );

	// we can close both channels with this user, as we can only talk to his server or client. If their client is talking to our server,
	// our client shouldn't be talking to their server
	Steam3Client().SteamNetworking()->CloseP2PChannelWithUser( pSocket->GetSteamID(), pSocket->GetLocalChannel() );
	Steam3Client().SteamNetworking()->CloseP2PChannelWithUser( pSocket->GetSteamID(), pSocket->GetRemoteChannel() );

	// log
	if ( net_steamcnx_debug.GetBool() )
	{
		ConColorMsg( STEAM_CNX_COLOR, "Destroyed %s connection to %llx\n", s_SocketIndexMap->GetNameByToken( pSocket->GetSocketType() ), pSocket->GetSteamID().ConvertToUint64() );
	}
	
	// done with socket
	delete pSocket;
}

void CSteamSocketMgr::DestroyConnection( ESocketIndex_t eSocketType, const CSteamID &steamID )
{
	if ( !IsValid() )
		return;
	
	CSteamSocket *pSocket = FindSocketForUser( eSocketType, steamID );
	DestroyConnection( pSocket );	
}

CSteamSocket *CSteamSocketMgr::FindSocketForAddress( const netadr_t &adr )
{	
	int idx = m_mapAdrToSteamSocket.Find( adr );
	if ( idx == m_mapAdrToSteamSocket.InvalidIndex() )
		return NULL;
	return m_mapAdrToSteamSocket[ idx ];
}

CSteamSocket *CSteamSocketMgr::FindSocketForUser( ESocketIndex_t eSocketType, const CSteamID &steamID )
{
	FOR_EACH_VEC( m_vecRemoteSockets, i )
	{
		CSteamSocket *pSocket = m_vecRemoteSockets[i];
		if ( pSocket->GetSteamID() == steamID && pSocket->GetSocketType() == eSocketType )
			return pSocket;
	}

	return NULL;
}

void CSteamSocketMgr::OnP2PSessionRequest( P2PSessionRequest_t *pParam )
{

#ifndef DEDICATED

	// on listen servers, don't accept connections from others if they aren't in our matchmaking session
	if ( !g_pMatchFramework || !g_pMatchFramework->GetMatchSession() )
		return;
	
	if ( !SessionMembersFindPlayer( g_pMatchFramework->GetMatchSession()->GetSessionSettings(), pParam->m_steamIDRemote.ConvertToUint64() ) )
		return;

#endif

	// accept all connections
	Steam3Client().SteamNetworking()->AcceptP2PSessionWithUser( pParam->m_steamIDRemote );

	if ( net_steamcnx_debug.GetBool() )
	{
		ConColorMsg( STEAM_CNX_COLOR, "Accepted P2P connection with %llx\n", pParam->m_steamIDRemote.ConvertToUint64() );
	}
}

void CSteamSocketMgr::OnP2PSessionConnectFail( P2PSessionConnectFail_t *pParam )
{
	// log disconnect
	if ( net_steamcnx_debug.GetBool() )
	{
		const char *pchP2PError = s_EP2PSessionErrorIndexMap->GetNameByToken( (EP2PSessionError)pParam->m_eP2PSessionError );
		ConColorMsg( STEAM_CNX_COLOR, "Received connection fail for user %llx %s\n", pParam->m_steamIDRemote.ConvertToUint64(), pchP2PError );
	}

	// close all connections to this user
	FOR_EACH_VEC_BACK( m_vecRemoteSockets, i )
	{
		CSteamSocket *pSocket = m_vecRemoteSockets[i];
		if ( pSocket->GetSteamID() != pParam->m_steamIDRemote )
			continue;

		DestroyConnection( pSocket );
	}	
}

int CSteamSocketMgr::sendto( int s, const char * buf, int len, int flags, const struct sockaddr * to, int tolen )
{
	if ( IsValid() )
	{
		netadr_t adr;
		adr.SetFromSockadr( to );

		CSteamSocket *pSteamSocket = FindSocketForAddress( adr );
		if ( pSteamSocket )
		{
			Steam3Client().SteamNetworking()->SendP2PPacket( pSteamSocket->GetSteamID(), buf, len, k_EP2PSendUnreliable, pSteamSocket->GetRemoteChannel() );
			if ( net_steamcnx_debug.GetInt() >= 3 )
			{
				P2PSessionState_t p2pSessionState;
				Q_memset( &p2pSessionState, 0, sizeof( p2pSessionState ) );
				bool bSuccess = Steam3Client().SteamNetworking()->GetP2PSessionState( pSteamSocket->GetSteamID(), &p2pSessionState );

				ESocketIndex_t eType = NS_INVALID;
				GetTypeForSocket( s, &eType );

				ConColorMsg( STEAM_CNX_COLOR, "  Send to %llx %u bytes on %s (status %s - %s)\n", 
					pSteamSocket->GetSteamID().ConvertToUint64(), 
					len,
					s_SocketIndexMap->GetNameByToken( eType ),
					bSuccess ? "true" : "false",
					p2pSessionState.m_bConnectionActive ? "connected" :"not connected" );
			}

			return len;
		}
		else if ( adr.GetPort() == STEAM_CNX_PORT )
		{
			if ( net_steamcnx_debug.GetInt() >= 1 )
			{
				ConColorMsg( STEAM_CNX_COLOR, "  Attempted to send %u bytes on unknown steam socket address %s\n", len, adr.ToString() );
			}

			return len;
		}
	}

	if ( OnlyUseSteamSockets() )
	{
		Msg ("WARNING: sendto: CSteamSocketMgr isn't initialized and we aren't falling back to our own sockets\n");
		return -1;	// return socket_error
	}

	return ::sendto( s, buf, len, flags, to, tolen );
}

bool CSteamSocketMgr::GetTypeForSocket( int s, ESocketIndex_t *peType )
{
	int i = m_mapSocketToESocketType.Find( s );
	if ( i == m_mapSocketToESocketType.InvalidIndex() )
		return false;

	*peType = m_mapSocketToESocketType[i];
	return true;
}

int CSteamSocketMgr::recvfrom( int s, char * buf, int len, int flags, struct sockaddr * from, int * fromlen )
{
	// Check non-steam socket first
	if ( !OnlyUseSteamSockets() )
	{
		COMPILE_TIME_ASSERT( sizeof(socklen_t) == sizeof(int) );
		int iret = ::recvfrom( s, buf, len, flags, from, (socklen_t*)fromlen );	

		if ( iret > 0 )
			return iret;
	}
	

	if ( !IsValid() )
		return 0;

	// need to get data by socket type
	ESocketIndex_t eSocketType = NS_INVALID;
	if ( !GetTypeForSocket( s, &eSocketType ) )
		return 0;

	uint32 cubMsg = 0;
	CSteamID steamIDRemote;

	// if no data to read, will return false
	if ( !Steam3Client().SteamNetworking()->ReadP2PPacket( buf, len, &cubMsg, &steamIDRemote, GetChannelForSocketType( eSocketType ) ) || cubMsg == 0 )
		return 0;

	// We have the SteamID for a user who sent us a packet on the channel, but we dont know on what channel the sender is waiting for a response.
	// We could add the response channel to each packet, but because clients only communicate with servers, and vice versa, we can assume
	// that the sender is our opposite. This conversion is done in CSteamSocket::GetTargetSocketType()

	// could be a new connection from this user.. add if necessary
	CSteamSocket *pSocket = FindSocketForUser( eSocketType, steamIDRemote );
	if ( !pSocket )
	{
		pSocket = CreateConnection( eSocketType, steamIDRemote );
		Assert( pSocket );
	}

	// got data.. update params
	*fromlen = sizeof( sockaddr_in );
	pSocket->GetNetAddress().ToSockadr( from );

	if ( net_steamcnx_debug.GetInt() >= 3 )
	{
		ConColorMsg( STEAM_CNX_COLOR, "  Received from %llx %u bytes on %s\n", steamIDRemote.ConvertToUint64(), cubMsg, s_SocketIndexMap->GetNameByToken( eSocketType ) );
	}

	return cubMsg;
}

ISteamSocketMgr::ESteamCnxType CSteamSocketMgr::GetCnxType()
{
	return (ISteamSocketMgr::ESteamCnxType)clamp( net_steamcnx_enabled.GetInt(), (int)ESCT_NEVER, (int)ESCT_MAXTYPE - 1 );
}

uint64 CSteamSocketMgr::GetSteamIDForRemote( const netadr_t &remote )
{
	const CSteamSocket *pSocket = FindSocketForAddress( remote );
	if ( pSocket )
	{
		return pSocket->GetSteamID().ConvertToUint64();
	}
	return 0ull;
}

void CSteamSocketMgr::PrintStatus()
{
	ConColorMsg( STEAM_CNX_COLOR, "SteamSocketMgr Status\n" );

	if ( !IsValid() )
	{
		ConColorMsg( STEAM_CNX_COLOR, " Invalid (no Steam3Client API?)\n" );
		return;
	}

	// print socket info
	ConColorMsg( STEAM_CNX_COLOR, " %d connections\n", m_vecRemoteSockets.Count() );
	FOR_EACH_VEC( m_vecRemoteSockets, i )
	{	
		CSteamSocket *pSocket = m_vecRemoteSockets[i];

		P2PSessionState_t p2pSessionState;
		if ( !Steam3Client().SteamNetworking()->GetP2PSessionState( pSocket->GetSteamID(), &p2pSessionState ) )
		{
			ConColorMsg( STEAM_CNX_COLOR, " %d %llx, failed to get session state\n", i, pSocket->GetSteamID().ConvertToUint64() );
			continue;
		}

		ConColorMsg( STEAM_CNX_COLOR, " %d %llx, type(%s), psuedoAddr(%s), connected(%s), connecting(%s), relay(%s), bytesQueued(%d), packetsQueued(%d), lasterror(%s)\n", 
			i,
			pSocket->GetSteamID().ConvertToUint64(),
			s_SocketIndexMap->GetNameByToken( pSocket->GetSocketType() ),
			pSocket->GetNetAddress().ToString(),
			p2pSessionState.m_bConnectionActive ? "yes" : "no",
			p2pSessionState.m_bConnecting ? "yes" : "no",
			p2pSessionState.m_bUsingRelay ? "yes" : "no",
			p2pSessionState.m_nBytesQueuedForSend,
			p2pSessionState.m_nPacketsQueuedForSend,
			s_EP2PSessionErrorIndexMap->GetNameByToken( (EP2PSessionError)p2pSessionState.m_eP2PSessionError ) );
	}
}

#else

// For LINUX it's basically all stubbed
#ifdef _PS3
ASSERT_INVARIANT( sizeof( int ) == sizeof( socklen_t ) );
#endif

class CSteamSocketMgr : public ISteamSocketMgr
{
public:
	virtual void Init() {}
	virtual void Shutdown() {}

	ISteamSocketMgr::ESteamCnxType GetCnxType() { return ESCT_NEVER; }

	virtual void OpenSocket( int s, int nModule, int nSetPort, int nDefaultPort, const char *pName, int nProtocol, bool bTryAny ) {}
	virtual void CloseSocket( int nModule ) {}

	virtual int sendto( int s, const char * buf, int len, int flags, const struct sockaddr * to, int tolen )
	{
		return ::sendto( s, buf, len, flags, to, tolen );
	}

	virtual int recvfrom( int s, char * buf, int len, int flags, struct sockaddr * from, int * fromlen )
	{
		return ::recvfrom( s, buf, len, flags, from, ( socklen_t * )( fromlen ) );
	}

	virtual uint64 GetSteamIDForRemote( const netadr_t &remote )
	{
		return 0ull;
	}

	void PrintStatus()
	{
	}
};

#endif

CSteamSocketMgr g_SteamSocketMgr;
ISteamSocketMgr *g_pSteamSocketMgr = &g_SteamSocketMgr;

netadr_t NET_InitiateSteamConnection(int sock, uint64 uSteamID, const char *format, ...)
{
	netadr_t adr;
#if defined( USE_STEAM_SOCKETS )
	if ( uSteamID == 0ull )
	{
		Warning( "NET_InitiateSteamConnection called with uSteamID == 0\n" );
		return adr;
	}

	va_list		argptr;
	char		string[ MAX_ROUTABLE_PAYLOAD ];

	va_start( argptr, format );
	Q_vsnprintf( string, sizeof( string ), format, argptr );
	va_end( argptr );

	int length = Q_strlen( string );

	CUtlBuffer sendBuf;
	sendBuf.PutUnsignedInt( (unsigned int)-1 );
	sendBuf.Put( string, length );

	CSteamID steamID;
	steamID.SetFromUint64( uSteamID );

	if ( net_steamcnx_debug.GetBool() )
	{
		ConColorMsg( STEAM_CNX_COLOR, "Initiate %llx\n", uSteamID );
	}

	CSteamSocket *pSocket = g_SteamSocketMgr.InitiateConnection( (ESocketIndex_t)sock, steamID, (const byte *)sendBuf.Base(), sendBuf.TellPut() );
	if ( !pSocket )
	{
		Warning( "NET_InitiateSteamConnection failed to create a socket\n" );
		return adr;
	}

	adr = pSocket->GetNetAddress();
#endif
	return adr;
}

void NET_TerminateSteamConnection( int sock, uint64 uSteamID )
{
#if defined( USE_STEAM_SOCKETS )
	if ( uSteamID == 0ull )
		return;

	if ( net_steamcnx_debug.GetBool() )
	{
		ConColorMsg( STEAM_CNX_COLOR, "Terminate %llx\n", uSteamID );
	}

	g_SteamSocketMgr.DestroyConnection( (ESocketIndex_t)sock, uSteamID );
#endif
}

CON_COMMAND( net_steamcnx_status, "Print status of steam connection sockets." )
{
	g_SteamSocketMgr.PrintStatus();
}