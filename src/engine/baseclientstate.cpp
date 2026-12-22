//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose:  baseclientstate.cpp: implementation of the CBaseClientState class.
//
//===========================================================================//

#include "client_pch.h"
#include "baseclientstate.h"
#include <inetchannel.h>
#include <netmessages.h>
#include <proto_oob.h>
#include <ctype.h>
#include "cl_main.h"
#include "net.h"
#include "dt_recv_eng.h"
#include "ents_shared.h"
#include "net_synctags.h"
#include "filesystem_engine.h"
#include "host_cmd.h"
#include "gameeventmanager.h"
#include "sv_rcon.h"
#include "cl_rcon.h"
#ifndef DEDICATED
#include "vgui_baseui_interface.h"
#include "cl_pluginhelpers.h"
#include "vgui_askconnectpanel.h"
#endif
#include "steam.h"
#include "sv_steamauth.h"
#include "tier0/icommandline.h"
#include "snd_audio_source.h"
#include "cl_splitscreen.h"
#include "cl_steamauth.h"
#include "server.h"
#include "cl_steamauth.h"
#if defined( REPLAY_ENABLED )
#include "replayserver.h"
#include "replayhistorymanager.h"
#endif
#include "filesystem/iqueuedloader.h"

#include "matchmaking/imatchframework.h"
#include "tier2/tier2.h"


#include "mathlib/icekey.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

void CL_NotifyRPTOfDisconnect( );

bool CL_ResolveWorkshopMapName( const char *pszMapName, char *pszOutMapName, int nOutSize )
{
	if ( !pszMapName || !pszMapName[0] || !pszOutMapName || nOutSize <= 0 )
		return false;

	char szClean[MAX_PATH];
	V_strncpy( szClean, pszMapName, sizeof( szClean ) );
	V_FixSlashes( szClean, '/' );

	const char *pRelName = szClean;
	if ( !V_strnicmp( pRelName, "maps/", 5 ) )
	{
		pRelName += 5;
	}

	char szNoExt[MAX_PATH];
	V_StripExtension( pRelName, szNoExt, sizeof( szNoExt ) );

	if ( modelloader->Map_IsValid( szNoExt, true ) )
	{
		V_strncpy( pszOutMapName, szNoExt, nOutSize );
		return true;
	}

	const char *pszBaseName = V_UnqualifiedFileName( szNoExt );
	if ( !pszBaseName || !pszBaseName[0] )
		return false;

	FileFindHandle_t findHandle = FILESYSTEM_INVALID_FIND_HANDLE;
	const char *pszEntry = g_pFileSystem->FindFirstEx( "maps/workshop/*", "GAME", &findHandle );
	bool bFound = false;
	while ( pszEntry )
	{
		if ( pszEntry[0] != '.' && g_pFileSystem->FindIsDirectory( findHandle ) )
		{
			char szCandidate[MAX_PATH];
			V_snprintf( szCandidate, sizeof( szCandidate ), "workshop/%s/%s", pszEntry, pszBaseName );
			if ( modelloader->Map_IsValid( szCandidate, true ) )
			{
				V_strncpy( pszOutMapName, szCandidate, nOutSize );
				bFound = true;
				break;
			}
		}
		pszEntry = g_pFileSystem->FindNext( findHandle );
	}
	if ( findHandle != FILESYSTEM_INVALID_FIND_HANDLE )
	{
		g_pFileSystem->FindClose( findHandle );
	}

	return bFound;
}

#if ( !defined( NO_STEAM ) && (!defined( DEDICATED ) ) )
void UpdateNameFromSteamID( IConVar *pConVar, CSteamID *pSteamID )
{
#if !defined( DEDICATED )   
	if ( !pConVar || !pSteamID || !Steam3Client().SteamFriends() )
		return;

	Assert( pSteamID->GetAccountID() != 0 || CommandLine()->FindParm( "-ignoreSteamAsserts" ) );
	const char *pszName = Steam3Client().SteamFriends()->GetFriendPersonaName( *pSteamID );
	pConVar->SetValue( pszName );
#endif
}

void SetNameToSteamIDName( IConVar *pConVar )
{
#if !defined( DEDICATED )
	if ( Steam3Client().SteamUtils() && Steam3Client().SteamFriends() && Steam3Client().SteamUser() )
	{
		CSteamID steamID = Steam3Client().SteamUser()->GetSteamID();
		UpdateNameFromSteamID( pConVar, &steamID );
	}
#endif
}
#endif

void CL_NameCvarChanged( IConVar *pConVar, const char *pOldString, float flOldValue )
{
	CSplitScreenAddedConVar *pCheck = dynamic_cast< CSplitScreenAddedConVar * >( pConVar );
	if ( pCheck )
		return;

#ifndef DEDICATED
#if !defined( NO_STEAM )
	static bool bPreventRent = false;
	if ( !bPreventRent )
	{
		bPreventRent = true;
		SetNameToSteamIDName( pConVar );
		bPreventRent = false;
	}
#endif
#endif

	ConVarRef var( pConVar );

	// store off the last known name, that isn't default, in the registry
	// this is a transition step so it can be used to display in friends
	if ( 0 != Q_stricmp( var.GetString(), var.GetDefault()  ) 
		&& 0 != Q_stricmp( var.GetString(), "player" ) )
	{
	    Sys_SetRegKeyValue( "Software\\Valve\\Steam", "LastGameNameUsed", (char *)var.GetString() );
	}
}



#ifndef DEDICATED
void askconnect_accept_f()
{
	char szHostName[256];
	if ( IsAskConnectPanelActive( szHostName, sizeof( szHostName ) ) )
	{
		char szCommand[512];
		V_snprintf( szCommand, sizeof( szCommand ), "connect %s", szHostName );
		Cbuf_AddText( Cbuf_GetCurrentPlayer(), szCommand );
		HideAskConnectPanel();
	}
}
ConCommand askconnect_accept( "askconnect_accept", askconnect_accept_f, "Accept a redirect request by the server.", FCVAR_DONTRECORD );
#endif

ConVar	cl_resend	( "cl_resend", "6", FCVAR_RELEASE, "Delay in seconds before the client will resend the 'connect' attempt", true, CL_MIN_RESEND_TIME, true, CL_MAX_RESEND_TIME );
ConVar	cl_resend_timeout	( "cl_resend_timeout", "60", FCVAR_RELEASE, "Total time allowed for the client to resend the 'connect' attempt", true, CL_MIN_RESEND_TIME, true, 1000 * CL_MAX_RESEND_TIME );
ConVar	cl_name		( "name","unnamed", FCVAR_ARCHIVE | FCVAR_USERINFO | FCVAR_SS | FCVAR_PRINTABLEONLY | FCVAR_SERVER_CAN_EXECUTE, "Current user name", CL_NameCvarChanged );
ConVar	password	( "password", "", FCVAR_ARCHIVE | FCVAR_SERVER_CANNOT_QUERY | FCVAR_DONTRECORD, "Current server access password" );
ConVar  cl_interpolate( "cl_interpolate", "1.0", FCVAR_USERINFO | FCVAR_DEVELOPMENTONLY, "Interpolate entities on the client." );

#ifdef _X360
ConVar	cl_networkid_force ( "networkid_force", "", FCVAR_USERINFO | FCVAR_SS | FCVAR_PRINTABLEONLY | FCVAR_SERVER_CAN_EXECUTE | FCVAR_DEVELOPMENTONLY, "Forceful value for network id (e.g. XUID)" );
#endif

static ConVar cl_failremoteconnections( "cl_failremoteconnections", "0", FCVAR_DEVELOPMENTONLY, "Force connection attempts to time out" );

static uint32 GetPrivateIPDelayMsecs()
{
	// Lesser of 1/2 cl_resend interval or 1000 msecs
	float flSeconds = clamp( cl_resend.GetFloat() * 0.5f, 0.0f, 1.0f );

	return (uint32)( flSeconds * 1000.0f );
}

// ---------------------------------------------------------------------------------------- //
// C_ServerClassInfo implementation.
// ---------------------------------------------------------------------------------------- //

C_ServerClassInfo::C_ServerClassInfo()
{
	m_ClassName = NULL;
	m_DatatableName = NULL;
	m_InstanceBaselineIndex = INVALID_STRING_INDEX;
}

C_ServerClassInfo::~C_ServerClassInfo()
{
	delete [] m_ClassName;
	delete [] m_DatatableName;
}

CBaseClientState::CBaseClientState()
{
	m_bSplitScreenUser = false;
	m_Socket = NS_CLIENT;
	m_pServerClasses = NULL;
	m_StringTableContainer = NULL;
	m_NetChannel = NULL;
	m_nSignonState = SIGNONSTATE_NONE;
	m_nChallengeNr = 0;
	m_flConnectTime = 0;
	m_nRetryNumber = 0;
	m_nRetryMax = CL_CONNECTION_RETRIES;
	m_nServerCount = 0;
	m_nCurrentSequence = 0;
	m_nDeltaTick = 0;
	m_bPaused = 0;
	m_nViewEntity = 0;
	m_nPlayerSlot = 0;
	m_nSplitScreenSlot = 0;
	m_nMaxClients = 0;
	m_nNumPlayersToConnect = 1;
	Q_memset( m_pEntityBaselines, 0, sizeof( m_pEntityBaselines ) );
	m_nServerClasses = 0;
	m_nServerClassBits = 0;
	m_ListenServerSteamID = 0ull;
	m_flNextCmdTime = -1.0f;
	m_szLevelName.Clear();
	m_szLevelNameShort.Clear();
	m_szLastLevelNameShort.Clear();
	m_iEncryptionKeySize = 0;
	Q_memset( m_szEncryptionKey, 0, sizeof( m_szEncryptionKey ) );

	m_bRestrictServerCommands = true;
	m_bRestrictClientCommands = true;
	m_bServerInfoProcessed = false;

	m_pServerReservationOperation = NULL;
	m_pServerReservationCallback = NULL;
	m_flReservationMsgSendTime = 0;
	m_nReservationMsgRetryNumber = 0;
	m_bEnteredPassword = false;
	m_bWaitingForPassword = false;
	m_bWaitingForServerGameDetails = false;
	m_nServerReservationCookie = 0;
	m_pKVGameSettings = NULL;
}

CBaseClientState::~CBaseClientState()
{
	if ( m_pKVGameSettings )
	{
		m_pKVGameSettings->deleteThis();
		m_pKVGameSettings = NULL;
	}
}

void CBaseClientState::Clear( void )
{
	m_nServerCount = -1;
	m_nDeltaTick = -1;
	
	m_ClockDriftMgr.Clear();

	m_nCurrentSequence = 0;
	m_nServerClasses = 0;
	m_nServerClassBits = 0;
	m_nPlayerSlot = 0;
	m_nSplitScreenSlot = 0;
	m_szLevelName.Clear();
	m_nMaxClients = 0;
	// m_nNumPlayersToConnect = 1; <-- when clearing state we need to preserve num players to properly "reconnect" to the server

	// Need to cache off the name of the current map before clearing it so we can use when doing a memory flush.
	if ( m_szLevelNameShort[0] )
	{
		m_szLastLevelNameShort = m_szLevelNameShort;
	}
	m_szLevelNameShort.Clear();

	if ( m_pServerClasses )
	{
		delete[] m_pServerClasses;
		m_pServerClasses = NULL;
	}

	if ( m_StringTableContainer  )
	{
#ifndef SHARED_NET_STRING_TABLES
		m_StringTableContainer->RemoveAllTables();
#endif
	
		m_StringTableContainer = NULL;
	}

	FreeEntityBaselines();

	if ( !m_bSplitScreenUser )
	{
		RecvTable_Term( false );
	}

	if ( m_NetChannel ) 
		m_NetChannel->Reset();
	
	m_bPaused = 0;
	m_nViewEntity = 0;
	m_nChallengeNr = 0;
	m_flConnectTime = 0.0f;

	m_bServerInfoProcessed = false;
}

void CBaseClientState::FileReceived( const char * fileName, unsigned int transferID, bool bIsReplayDemoFile )
{
	ConMsg( "CBaseClientState::FileReceived: %s.\n", fileName );
#if defined( REPLAY_ENABLED )
	if ( isReplayDemoFile )
	{
		CClientReplayHistoryEntryData *pEntry = static_cast< CClientReplayHistoryEntryData *>( g_pClientReplayHistoryManager->FindEntry( fileName ) );		Assert( pEntry );
		if ( pEntry )
		{
			pEntry->m_bTransferComplete = true;
			g_pClientReplayHistoryManager->FlushEntriesToDisk();
		}
	}
#endif
}

void CBaseClientState::FileDenied(const char *fileName, unsigned int transferID, bool bIsReplayDemoFile )
{
	ConMsg( "CBaseClientState::FileDenied: %s.\n", fileName );
}

void CBaseClientState::FileRequested(const char *fileName, unsigned int transferID, bool bIsReplayDemoFile )
{
	ConMsg( "File '%s' requested from %s.\n", fileName, m_NetChannel->GetAddress() );

	m_NetChannel->SendFile( fileName, transferID, bIsReplayDemoFile ); // CBaseClientState always sends file
}

void CBaseClientState::FileSent(const char *fileName, unsigned int transferID, bool bIsReplayDemoFile )
{
	ConMsg( "File '%s' sent.\n", fileName );
}

#define REGISTER_NET_MSG( name )				\
	NET_##name * p##name = new NET_##name();	\
	p##name->m_pMessageHandler = this;			\
	chan->RegisterMessage( p##name );			\

#define REGISTER_SVC_MSG( name )				\
	SVC_##name * p##name = new SVC_##name();	\
	p##name->m_pMessageHandler = this;			\
	chan->RegisterMessage( p##name );			\

void CBaseClientState::ConnectionStart(INetChannel *chan)
{
	REGISTER_NET_MSG( Tick );
	REGISTER_NET_MSG( StringCmd );
	REGISTER_NET_MSG( SetConVar );
	REGISTER_NET_MSG( SignonState );
	REGISTER_NET_MSG( SplitScreenUser );

	REGISTER_SVC_MSG( Print );
	REGISTER_SVC_MSG( ServerInfo );
	REGISTER_SVC_MSG( SendTable );
	REGISTER_SVC_MSG( ClassInfo );
	REGISTER_SVC_MSG( SetPause );
	REGISTER_SVC_MSG( CreateStringTable );
	REGISTER_SVC_MSG( UpdateStringTable );
	REGISTER_SVC_MSG( VoiceInit );
	REGISTER_SVC_MSG( VoiceData );
	REGISTER_SVC_MSG( Sounds );
	REGISTER_SVC_MSG( SetView );
	REGISTER_SVC_MSG( FixAngle );
	REGISTER_SVC_MSG( CrosshairAngle );
	REGISTER_SVC_MSG( BSPDecal );
	REGISTER_SVC_MSG( GameEvent );
	REGISTER_SVC_MSG( UserMessage );
	REGISTER_SVC_MSG( EntityMessage );
	REGISTER_SVC_MSG( PacketEntities );
	REGISTER_SVC_MSG( TempEntities );
	REGISTER_SVC_MSG( Prefetch );
	REGISTER_SVC_MSG( Menu );
	REGISTER_SVC_MSG( GameEventList );
	REGISTER_SVC_MSG( GetCvarValue );
	REGISTER_SVC_MSG( SplitScreen );
	REGISTER_SVC_MSG( CmdKeyValues );
	REGISTER_SVC_MSG( PaintmapData );
}

void CBaseClientState::ConnectionClosing( const char *reason )
{
	ConMsg( "Disconnect: %s.\n", reason?reason:"unknown reason" );
	Disconnect();
}

//-----------------------------------------------------------------------------
// Purpose: A svc_signonnum has been received, perform a client side setup
// Output : void CL_SignonReply
//-----------------------------------------------------------------------------
bool CBaseClientState::SetSignonState ( int state, int count, NET_SignonState *msg )
{
	//	ConDMsg ("CL_SignonReply: %i\n", GetBaseLocalClient().signon);

	if ( state < SIGNONSTATE_NONE || state > SIGNONSTATE_CHANGELEVEL )
	{
		ConMsg ("Received signon %i when at %i\n", state, m_nSignonState );
		Assert( 0 );
		return false;
	}

	if ( (state > SIGNONSTATE_CONNECTED) &&	(state <= m_nSignonState) && !m_NetChannel->IsPlayback() )
	{
		ConMsg ("Received signon %i when at %i\n", state, m_nSignonState);
		Assert( 0 );
		return false;
	}

	if ( (count != m_nServerCount) && (count != -1) && (m_nServerCount != -1) && !m_NetChannel->IsPlayback() )
	{
		ConMsg ("Received wrong spawn count %i when at %i\n", count, m_nServerCount );
		Assert( 0 );
		return false;
	}

	if ( m_nSignonState < SIGNONSTATE_CONNECTED && state >= SIGNONSTATE_CONNECTED )
	{
		// Reset direct connect lobby once client is in game
		m_DirectConnectLobby = DirectConnectLobby_t();
	}

	m_nSignonState = state;

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: called by CL_Connect and CL_CheckResend
// If we are in ca_connecting state and we have gotten a challenge
//   response before the timeout, send another "connect" request.
// Output : void CL_SendConnectPacket
//-----------------------------------------------------------------------------
void CBaseClientState::SendConnectPacket ( const netadr_t &netAdrRemote, int challengeNr, int authProtocol, uint64 unGSSteamID, bool bGSSecure )
{
	COM_TimestampedLog( "SendConnectPacket" );

	if ( !netAdrRemote.IsLoopback() )
	{
		bool bFound = m_Remote.IsAddressInList( netAdrRemote );
		if ( !bFound )
		{
			Warning( "Sending connect packet to unexpected address %s\n", netAdrRemote.ToString() );
		}
	}

	const char *CDKey = "NOCDKEY";
	
	char		msg_buffer[MAX_ROUTABLE_PAYLOAD];
	bf_write	msg( msg_buffer, sizeof(msg_buffer) );

	msg.WriteLong( CONNECTIONLESS_HEADER );
	msg.WriteByte( C2S_CONNECT );
	msg.WriteLong( GetHostVersion() );
	msg.WriteLong( authProtocol );
	msg.WriteLong( challengeNr );
	msg.WriteString( GetClientName() );	// Name
	msg.WriteString( password.GetString() );		// password

	//Send player info for main player and split screen players
	msg.WriteByte( m_nNumPlayersToConnect );
	for( int playerCount = 0; playerCount < m_nNumPlayersToConnect; ++playerCount )
	{
		CLC_SplitPlayerConnect splitMsg;
		if ( !playerCount )
		{
			Host_BuildUserInfoUpdateMessage( playerCount, splitMsg.m_UserInfo, false );
		}
		splitMsg.WriteToBuffer( msg );
	}

	// add the low violence setting
	msg.WriteOneBit( g_bLowViolence );

	// add the server reservation cookie, if we have one
	msg.WriteLongLong( m_nServerReservationCookie );

	msg.WriteByte( (uint8)CROSSPLAYPLATFORM_THISPLATFORM );

	switch ( authProtocol )
	{
		// Fall through, bogus protocol type, use CD key hash.
		case PROTOCOL_HASHEDCDKEY:	CDKey = GetCDKeyHash();
									msg.WriteString( CDKey );		// cdkey
									break;

		case PROTOCOL_STEAM:		if ( !PrepareSteamConnectResponse( unGSSteamID, bGSSecure, netAdrRemote, msg ) )
									{
										return;
									}
									break;

		default: 					Host_Error( "Unexepected authentication protocol %i!\n", authProtocol );
									return;
	}

	// Mark time of this attempt for retransmit requests
	m_flConnectTime = net_time;

	// remember challengenr for TCP connection
	m_nChallengeNr = challengeNr;

	// Send protocol and challenge value
	NET_SendPacket( NULL, m_Socket, netAdrRemote, msg.GetData(), msg.GetNumBytesWritten() );
}


//-----------------------------------------------------------------------------
// Purpose: append steam specific data to a connection response
//-----------------------------------------------------------------------------
bool CBaseClientState::PrepareSteamConnectResponse( uint64 unGSSteamID, bool bGSSecure, const netadr_t &adr, bf_write &msg )
{
	// X360TBD: Network - Steam Dedicated Server hack
	if ( IsX360() )
	{
		return true;
	}

#if !defined( NO_STEAM ) && !defined( DEDICATED )
	if ( !Steam3Client().SteamUser() )
	{
		COM_ExplainDisconnection( true, "The server requires that you be running Steam.\n" );
		Disconnect();
		return false;
	}
#endif
	
	netadr_t checkAdr = adr;
	if ( adr.GetType() == NA_LOOPBACK || adr.IsLocalhost() )
	{
		checkAdr.SetIP( net_local_adr.addr_ntohl() );
		if( checkAdr.GetPort() == 0 )
		{
			checkAdr.SetPort( NET_GetUDPPort( NS_SERVER ) );
		}
	}

	// If on a listen server and in the background map, playing "single player" (solo l4d) or otherwise hidden (commentary, etc), just
	//  early out here.
	if ( sv.IsActive() && ( sv.IsLevelMainMenuBackground() || sv.IsSinglePlayerGame() || sv.ShouldHideServer() ) )
	{
		checkAdr.Clear();
	}

#ifdef PORTAL2
	// Portal 2 doesn't support joining friends from Friends UI by IP:port, must go exclusively via lobby invites
	if ( GetSteamUniverse() != k_EUniverseBeta && GetSteamUniverse() != k_EUniverseInternal )
	{
		checkAdr.Clear();
	}
#endif

#ifndef DEDICATED
	// now append the steam3 cookie
	char steam3Cookie[ STEAM_KEYSIZE ];
	int steam3CookieLen = Steam3Client().InitiateConnection( steam3Cookie, sizeof(steam3Cookie), checkAdr.GetIP(), checkAdr.GetPort(), unGSSteamID, bGSSecure );
	msg.WriteShort( steam3CookieLen );
	if ( steam3CookieLen > 0 )
		msg.WriteBytes( steam3Cookie, steam3CookieLen );
#endif

	return true;
}


bool Remote_t::Resolve()
{
	if ( !NET_StringToAdr( m_szRetryAddress, &m_adrRemote ) )
	{
		return false;
	}

	if ( m_adrRemote.GetPort() == 0 )
	{
		m_adrRemote.SetPort( PORT_SERVER );
	}

	return true;
}

bool CAddressList::IsRemoteInList( char const *pchAdrCheck ) const
{
	for ( int i = 0; i < m_List.Count(); ++i )
	{
		if ( !Q_stricmp( pchAdrCheck, Get( i ).m_szRetryAddress.String() ) )
			return true;
	}
	return false;
}

bool CAddressList::IsAddressInList( const netadr_t &adr ) const
{
	for ( int i = 0; i < m_List.Count(); ++i )
	{
		if ( adr.CompareAdr( Get( i ).m_adrRemote ) )
			return true;
	}
	return false;
}

void CAddressList::RemoveAll()
{
	m_List.RemoveAll();
}

void CAddressList::Describe( CUtlString &str )
{
	for ( int i = 0; i < m_List.Count(); ++i )
	{
		str += va( "%s(%s) ", Get( i ).m_szAlias.String(), Get( i ).m_adrRemote.ToString() );
	}
}

int	CAddressList::Count() const
{
	return m_List.Count();
}

Remote_t &CAddressList::Get( int index )
{
	Assert( index >= 0 && index < m_List.Count() );
	return m_List[ index ];
}

const Remote_t &CAddressList::Get( int index ) const
{
	Assert( index >= 0 && index < m_List.Count() );
	return m_List[ index ];
}

void CAddressList::AddRemote( char const *pchAddress, char const *pchAlias )
{
	if ( IsRemoteInList( pchAddress ) )
		return;

	Remote_t remote;
	remote.m_szRetryAddress = pchAddress;
	remote.m_szAlias = pchAlias;
	remote.Resolve();

	m_List.AddToTail( remote );
}


void CBaseClientState::ConnectInternal( const char *pchPublicAddress, char const *pchPrivateAddress, int numPlayers )
{
#ifndef DEDICATED
#if !defined( NO_STEAM )
	if ( !IsX360() )	// X360 matchmaking sets the forced user info values
	{
		// Get our name from steam. Needs to be done before connecting
		// because we won't have triggered a check by changing our name.
		IConVar *pVar = g_pCVar->FindVar( "name" );
		if ( pVar )
		{
			SetNameToSteamIDName( pVar );
		}
	}
#endif
#endif

	m_Remote.RemoveAll();
	m_Remote.AddRemote( pchPublicAddress, "public" );
	m_Remote.AddRemote( pchPrivateAddress, "private" );

	if ( ShouldUseDirectConnectAddress( m_Remote ) )
	{
		ConColorMsg( Color( 0, 255, 0, 255 ), "Adding direct connect IP to connection %s\n",  m_DirectConnectLobby.m_adrRemote.ToString() );
		m_Remote.AddRemote( m_DirectConnectLobby.m_adrRemote.ToString(), "direct" );
	}

	//standard connect always connects one players.
	m_nNumPlayersToConnect = numPlayers;

	// For the check for resend timer to fire a connection / getchallenge request.
	SetSignonState( SIGNONSTATE_CHALLENGE, -1, NULL );

	// Force connection request to fire.
	m_flConnectTime = -FLT_MAX;  

	m_nRetryNumber = 0;

	// Retry for up to timeout seconds
	m_nRetryMax =  cl_resend_timeout.GetFloat() / cl_resend.GetFloat();	
}

void CBaseClientState::Connect( const char *pchPublicAddress, char const *pchPrivateAddress )
{
	ConnectInternal( pchPublicAddress, pchPrivateAddress, 1 );
}

void CBaseClientState::ConnectSplitScreen( const char *pchPublicAddress, char const *pchPrivateAddress, int numPlayers )
{
	ConnectInternal( pchPublicAddress, pchPrivateAddress, numPlayers );
}

INetworkStringTable *CBaseClientState::GetStringTable( const char * name ) const
{
	if ( !m_StringTableContainer )
	{
		Assert( m_StringTableContainer );
		return NULL;
	}

	return m_StringTableContainer->FindTable( name );
}

void CBaseClientState::ForceFullUpdate( char const *pchReason )
{
	if ( m_nDeltaTick == -1 )
		return;

	FreeEntityBaselines();
	m_nDeltaTick = -1;
	DevMsg( "Requesting full game update (%s)...\n", pchReason );
}

void CBaseClientState::FullConnect( netadr_t &adr )
{
	// Initiate the network channel
	
	COM_TimestampedLog( "CBaseClientState::FullConnect" );

	m_NetChannel = NET_CreateNetChannel( m_Socket, &adr, "CLIENT", this );

	Assert( m_NetChannel );
	
	m_NetChannel->StartStreaming( m_nChallengeNr );	// open TCP stream

	// Bump connection time to now so we don't resend a connection
	// Request	
	m_flConnectTime = net_time; 

	// We'll request a full delta from the baseline
	m_nDeltaTick = -1;

	// We can send a cmd right away
	m_flNextCmdTime = net_time;

	// If we used a server reservation cookie to connect, clear it
	m_nServerReservationCookie = 0;

	// Mark client as connected
	SetSignonState( SIGNONSTATE_CONNECTED, -1, NULL );
#if !defined(DEDICATED)
	RCONClient().SetAddress( m_NetChannel->GetRemoteAddress() );
#endif
}

void CBaseClientState::ConnectionCrashed(const char *reason)
{
	ConMsg( "Connection lost: %s.\n", reason?reason:"unknown reason" );
	Disconnect();
}

void CBaseClientState::Disconnect( bool bShowMainMenu )
{
	m_DeferredConnection.m_bActive = false;
	m_bWaitingForPassword = false;
	m_bWaitingForServerGameDetails = false;
	m_bEnteredPassword = false;
	m_flConnectTime = -FLT_MAX;
	m_nRetryNumber = 0;

	if ( m_nSignonState == SIGNONSTATE_NONE )
		return;

#ifndef DEDICATED
	CL_NotifyRPTOfDisconnect( );
#endif

	SetSignonState( SIGNONSTATE_NONE, -1, NULL );
	// Don't clear cookie here as this can get called as part of connection process if changing to new server, etc.
	// m_nServerReservationCookie = 0;		

	netadr_t adr;
	if ( m_NetChannel )
	{
		adr = m_NetChannel->GetRemoteAddress();
	}
	else if ( m_Remote.Count() > 0 )
	{
		NET_StringToAdr ( m_Remote.Get( 0 ).m_szRetryAddress, &adr);
	}

#ifndef DEDICATED
	netadr_t checkAdr = adr;
	if ( adr.GetType() == NA_LOOPBACK || adr.IsLocalhost() )
	{
		checkAdr.SetIP( net_local_adr.addr_ntohl() );
	}

	if ( m_ListenServerSteamID != 0ull && m_Remote.Count() > 0 )
	{
		Assert( g_pSteamSocketMgr->GetSteamIDForRemote( m_Remote.Get( 0 ).m_adrRemote ) == m_ListenServerSteamID );
		NET_TerminateSteamConnection( m_Socket, m_ListenServerSteamID );
		m_ListenServerSteamID = 0ull;
	}

#ifdef PORTAL2
	if ( GetSteamUniverse() != k_EUniverseBeta && GetSteamUniverse() != k_EUniverseInternal )
	{
		// Portal 2 doesn't initialize game server with valid IP:port, so avoid warning on termination
		Steam3Client().TerminateConnection( 0, 0 );
	}
	else
#else
	{
		Steam3Client().TerminateConnection( checkAdr.GetIP(), adr.GetPort() );
	}
#endif
#endif

	if ( m_NetChannel )
	{
		m_NetChannel->Shutdown("Disconnect by user.");
		m_NetChannel = NULL;
	}

#ifndef DEDICATED
	// Get rid of any whitelist in our filesystem and reload any files that the previous whitelist forced 
	// to come from Steam.
	// MD: This causes an annoying pause when you disconnect from a server, so just leave the last whitelist active
	// until you connect to a new server.
	//CL_HandlePureServerWhitelist( NULL );
#endif

#ifndef DEDICATED
	if ( m_bSplitScreenUser && 
		splitscreen->IsValidSplitScreenSlot( m_nSplitScreenSlot ) )
	{
		splitscreen->RemoveSplitScreenUser( m_nSplitScreenSlot, m_nPlayerSlot + 1 );
	}
#endif

#ifndef DEDICATED
	if ( m_bSplitScreenUser && 
		splitscreen->IsValidSplitScreenSlot( m_nSplitScreenSlot ) )
	{
		splitscreen->RemoveSplitScreenUser( m_nSplitScreenSlot, m_nPlayerSlot + 1 );
	}
#endif

}

void CBaseClientState::RunFrame (void)
{
	VPROF("CBaseClientState::RunFrame");
	if ( (m_nSignonState > SIGNONSTATE_NEW) && m_NetChannel && g_GameEventManager.HasClientListenersChanged() )
	{
		// assemble a list of all events we listening to and tell the server
		CLC_ListenEvents msg;
		g_GameEventManager.WriteListenEventList( &msg );
		m_NetChannel->SendNetMsg( msg );
	}

	if ( m_nSignonState == SIGNONSTATE_CHALLENGE )
	{
		CheckForResend();
	}

	CheckForReservationResend();
}

/*
=================
CL_CheckForResend

Resend a connect message if the last one has timed out
=================
*/
void CBaseClientState::CheckForResend ( bool bForceResendNow /* = false */ )
{
	// resend if we haven't gotten a reply yet
	// We only resend during the connection process.
	if ( m_nSignonState != SIGNONSTATE_CHALLENGE )
		return;

	if ( m_bWaitingForPassword )
		return;

	// Wait at least the resend # of seconds.
	if ( !bForceResendNow && ( ( net_time - m_flConnectTime ) < cl_resend.GetFloat() ) )
		return;

	// No addresses in list!
	if ( m_Remote.Count() <= 0 )
	{
		Assert( 0 );
		return;
	}

	for ( int i = 0; i < m_Remote.Count(); ++i )
	{
		if ( !m_Remote.Get( i ).Resolve() )
		{
			ConMsg( "Bad server address %s(%s)\n", m_Remote.Get( i ).m_szAlias.String(), m_Remote.Get( i ).m_szRetryAddress.String() );
			Disconnect();
			return;
		}
	}

	// Only retry so many times before failure.
	if ( m_nRetryNumber >= GetConnectionRetryNumber() )
	{
		COM_ExplainDisconnection( true, "Connection failed after %i retries.\n", GetConnectionRetryNumber() );
		// Host_Disconnect();
		Disconnect();
		return;
	}
	
	// Mark time of this attempt.
	m_flConnectTime = net_time;	// for retransmit requests

	// Display appropriate message
	if ( Q_strncmp( m_Remote.Get( 0 ).m_szRetryAddress, "localhost", 9 ) )
	{
		CUtlString desc;
		m_Remote.Describe( desc );
		ConMsg ("%s %s...\n", m_nRetryNumber == 0 ? "Connecting to" : "Retrying", desc.String() );
	}

#ifndef DEDICATED
	if ( m_bWaitingForServerGameDetails )
		// This is a special handler for when we need to fetch server game details
		// before we can connect to the server
	{
		for ( int i = 0; i < m_Remote.Count(); ++i )
		{
			Remote_t &remote = m_Remote.Get( i );
			ResendGameDetailsRequest( remote.m_adrRemote );
		}

		++m_nRetryNumber;
		return;
	}
#endif

	char payload[ 128 ];
	Q_snprintf( payload, sizeof( payload ), "%cconnect0x%08X", A2S_GETCHALLENGE, m_DeferredConnection.m_nChallenge );

	// Request another challenge value.
	ISteamSocketMgr::ESteamCnxType cnxType = g_pSteamSocketMgr->GetCnxType();

	bool bShouldSendSteamRetry = 
		( m_ListenServerSteamID != 0ull ) && 
		( m_nRetryNumber > 0 ) &&
		!( m_nRetryNumber & 0x1 );

	if ( m_ListenServerSteamID != 0ull &&
		cnxType == ISteamSocketMgr::ESCT_ALWAYS ) 
	{
		bShouldSendSteamRetry = true;
	}

	if ( IsX360() )
		bShouldSendSteamRetry = false;
 	else if ( m_ListenServerSteamID ) // PORTAL2-specific: force Steam cnx for P2P (todo: need latest Steam P2P APIs)
 		bShouldSendSteamRetry = true;

	if ( !bShouldSendSteamRetry )
	{
		for ( int i = 0; i < m_Remote.Count(); ++i )
		{
			const Remote_t &remote = m_Remote.Get( i );
			ConColorMsg( Color( 0, 255, 0, 255 ), "%.3f:  Sending UDP connect to %s IP %s\n", net_time, remote.m_szAlias.String(), remote.m_adrRemote.ToString() );
			NET_OutOfBandDelayedPrintf( m_Socket, remote.m_adrRemote, GetPrivateIPDelayMsecs() * i, payload, Q_strlen( payload ) + 1 );
		}
	}
	else if ( m_ListenServerSteamID )
	{
		Msg( "%.3f:  Sending Steam connect to %s %llx\n", net_time, m_Remote.Get( 0 ).m_szRetryAddress.String(), m_ListenServerSteamID );
		m_Remote.Get( 0 ).m_adrRemote = NET_InitiateSteamConnection( m_Socket, m_ListenServerSteamID, payload, Q_strlen( payload ) + 1 );
	}
	else
	{
		Warning( "%.3f:  Steam connection to unknown SteamId (%s) failed!\n", net_time, m_Remote.Get( 0 ).m_szRetryAddress.String() );
	}

	++m_nRetryNumber;
}

void CBaseClientState::ResendGameDetailsRequest( netadr_t &adr )
{
#ifndef DEDICATED
	g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( new KeyValues(
		"Client::ResendGameDetailsRequest", "to", adr.ToString() ) );
#endif
}

static void Read_S2A_INFO_SRC( const netadr_t *from, bf_read *msg )
{
	char str[ 1024 ];

	Msg( "Responder   : %s\n", from->ToString() );

	// read protocol version
	Msg( "Protocol    : %d\n", (int)msg->ReadByte() );

	msg->ReadString( str, sizeof( str ) );
	Msg( "Hostname    : %s\n", str );

	msg->ReadString( str, sizeof( str ) );
	Msg( "Map         : %s\n", str );

	msg->ReadString( str, sizeof( str ) );
	Msg( "Game        : %s\n", str );

	msg->ReadString( str, sizeof( str ) );
	Msg( "Description : %s\n", str );

	Msg( "AppID       : %u\n", (unsigned int)msg->ReadShort() );

	Msg( "Players      : %u\n", (unsigned int)msg->ReadByte() );
	Msg( "MaxPlayers   : %u\n", (unsigned int)msg->ReadByte() );
	Msg( "Bots         : %u\n", (unsigned int)msg->ReadByte() );

	char const *sType = "???";
	switch ( msg->ReadByte() )
	{
	default:
		break;
	case 'd':
		sType = "dedicated";
		break;
	case 'p':
		sType = "proxy";
		break;
	case 'l':
		sType = "listen";
		break;
	}
	Msg( "Server Type  : %s\n", sType );

	char const *osType = "???";
	switch ( msg->ReadByte() )
	{
	default:
		break;
	case 'l':
		osType = "Linux";
		break;
	case 'w':
		osType = "Windows";
		break;
	}

	Msg( "OS    Type   : %s\n", osType );

	Msg( "Password     : %s\n", msg->ReadByte() > 0 ? "yes" : "no" );
	Msg( "Secure       : %s\n", msg->ReadByte() > 0 ? "yes" : "no" );

	msg->ReadString( str, sizeof( str ) );
	Msg( "Version      : %s\n", str );

	if ( msg->GetNumBytesLeft() <= 0 )
		return;

	unsigned char infoByte = msg->ReadByte();
	if ( infoByte & S2A_EXTRA_DATA_HAS_GAME_PORT )
	{
		Msg( "Game Port    : %u\n", (unsigned short)msg->ReadShort() );
	}

	if ( infoByte & S2A_EXTRA_DATA_HAS_SPECTATOR_DATA )
	{
		Msg( "Spectator Port: %u\n", (unsigned short)msg->ReadShort() );
		msg->ReadString( str, sizeof( str ) );
		Msg( "SpectatorName : %s\n", str );
	}

	if ( infoByte & S2A_EXTRA_DATA_HAS_GAMETAG_DATA )
	{
		msg->ReadString( str, sizeof( str ) );
		Msg( "Public Tags   : %s\n", str );
	}
}

bool CBaseClientState::ProcessConnectionlessPacket( netpacket_t *packet )
{
	VPROF( "ProcessConnectionlessPacket" );

	Assert( packet );

	// NOTE: msg is a reference to packet->message, so reading
	// from "msg" will also advance read-pointer in "packet->message"!!!
	// ... and vice-versa, hence passing "packet" to a nested function
	// will make that function receive a modified message with advanced
	// read pointer.
	// [ this differs from server-side connectionless packet processing ]

	bf_read &msg = packet->message;	// handy shortcut 
	bf_read msgOriginal = packet->message;

	int c = msg.ReadByte();

	char string[MAX_ROUTABLE_PAYLOAD];

	// FIXME:  For some of these, we should confirm that the sender of 
	// the message is what we think the server is...

	switch ( c )
	{
		
	case S2C_CONNECTION:	
		if ( m_nSignonState == SIGNONSTATE_CHALLENGE )
		{
			// server accepted our connection request
			FullConnect( packet->from );
		}
		break;
		
	case S2C_CHALLENGE:		
		// Response from getchallenge we sent to the server we are connecting to

		if ( packet->from.IsLocalhost() || packet->from.IsLoopback() || !cl_failremoteconnections.GetBool() )
		{
			DeferredConnection_t &dc = m_DeferredConnection;

			dc.m_bActive = false;
			dc.m_adrServerAddress = packet->from;
			dc.m_nChallenge = msg.ReadLong();
			dc.m_nAuthprotocol = msg.ReadLong();
			dc.m_unGSSteamID = 0;
			dc.m_bGSSecure = false;
			if ( dc.m_nAuthprotocol == PROTOCOL_STEAM )
			{
				if ( msg.ReadShort() != 0 )
				{
					Msg("Invalid Steam key size.\n");
					Disconnect();
					return false;
				}
				dc.m_unGSSteamID = msg.ReadLongLong();
				dc.m_bGSSecure = msg.ReadByte() ? true : false;
			}
			else
			{
				msg.ReadShort();
				msg.ReadLongLong();
				msg.ReadByte();
			}

			if ( msg.IsOverflowed() )
			{
				Msg( "Invalid challenge packet.\n" );
				Disconnect();
				return false;
			}

			char context[ 256 ] = { 0 };
			msg.ReadString( context, sizeof( context ) );

			if ( !Q_strnicmp( context, "reserve", Q_strlen( "reserve" ) ) )
			{
				HandleReserveServerChallengeResponse( m_DeferredConnection.m_nChallenge );
			}
			else if ( !Q_strnicmp( context, "connect", Q_strlen( "connect" ) ) )
			{
				// Blow it off if we are not connected.
				if ( m_nSignonState != SIGNONSTATE_CHALLENGE )
				{
					return false;
				}

				dc.m_bActive = true;

				int nProto = msg.ReadLong();
				if ( nProto != GetHostVersion() )
				{
					Msg( "Invalid GetHostVersion(), expecting %d, got %d\n",
						GetHostVersion(), nProto );
					Disconnect();
					return false;
				}

				msg.ReadString( dc.m_chLobbyType, ARRAYSIZE( dc.m_chLobbyType ) - 1 );
				dc.m_bRequiresPassword = msg.ReadByte() == 1 ? 1 : 0;
				dc.m_unLobbyID = msg.ReadLongLong();

				Msg( "Server using '%s' lobbies, requiring pw %s, lobby id %llx\n",
					dc.m_chLobbyType[0] ? dc.m_chLobbyType : "<none>",
					dc.m_bRequiresPassword ? "yes" : "no",
					dc.m_unLobbyID );

				RememberIPAddressForLobby( dc.m_unLobbyID, dc.m_adrServerAddress );

				if ( !dc.m_chLobbyType[0] && !dc.m_unLobbyID && dc.m_bRequiresPassword &&
					( !m_bEnteredPassword || !password.GetString()[ 0 ] ) )
				{
					// Stop resending challenges while PW dialog is up
					m_bWaitingForPassword = true;
					// Show PW UI with current string
#ifndef DEDICATED
					SCR_EndLoadingPlaque();
					EngineVGui()->ShowPasswordUI( password.GetString() );
#endif
				}
				else if ( dc.m_chLobbyType[0] && !sv.IsActive() && !dc.m_unLobbyID &&
					m_nServerReservationCookie )
				{
					// Server protocol violation - client has reserved this server, but server
					// replies that it requires lobbies and doesn't yet have a lobby ID
					Warning( "Server error - failed to handle reservation request.\n" );
					Disconnect();
					return false;
				}
				else if ( !Q_strnicmp( context, "connect-retry", Q_strlen( "connect-retry" ) ) &&
						  dc.m_chLobbyType[0] && !sv.IsActive() && !dc.m_unLobbyID )
						  // Server tells us that we need to issue another "connect" with a valid
						  // challenge, then it will reserve itself for a brief period to
						  // let us create the required lobby
				{
					Msg( "Grace request retry for unreserved server...\n" );
					CheckForResend( true );	// force a resend with the correct challenge nr
				}
				else if ( Q_strnicmp( context, "connect-granted", Q_strlen( "connect-granted" ) ) &&
						  dc.m_chLobbyType[0] && !sv.IsActive() && !dc.m_unLobbyID )
						  // Server requires lobbies, but is unreserved at the moment, so
						  // we should keep waiting for "connect-granted" response before we
						  // procede and create a lobby
				{
					Msg( "Server did not approve grace request, retrying...\n" );
					CheckForResend( true );	// force a resend with the correct challenge nr
				}
				else
				{
					if ( dc.m_chLobbyType[0] && !sv.IsActive() && !dc.m_unLobbyID )
					{
						Msg( "Server approved grace request...\n" );
					}

					HandleDeferredConnection();
				}

			}
		}
		break;

	case A2A_PRINT:			
		if ( msg.ReadString( string, sizeof(string) ) )
		{
			ConMsg ( "%s\n", string );
		}
		break;

	case S2C_CONNREJECT:	
		if ( m_nSignonState == SIGNONSTATE_CHALLENGE )
		{
			msg.ReadString( string, sizeof(string) );
			// Force failure dialog to come up now.
			COM_ExplainDisconnection( true, string );
			Disconnect();
			// Host_Disconnect();
		}
		break;

	case A2A_PING:			
		NET_OutOfBandPrintf( m_Socket, packet->from, "%c00000000000000", A2A_ACK );
		break;

	case A2A_ACK:			
		ConMsg ("A2A_ACK from %s\n", packet->from.ToString() );
		break;

	case A2A_CUSTOM:
		break;	// TODO fire local game event

	case S2A_RESERVE_RESPONSE: 
		if ( msg.ReadLong() == GetHostVersion() )
		{
			HandleReservationResponse( packet->from, msg.ReadOneBit() ? true : false );
		}
		break;

#ifndef DEDICATED
	case 0:
		{
			// Feed into matchmaking
			packet->message = msgOriginal;
			KeyValues *notify = new KeyValues( "OnNetLanConnectionlessPacket" );
			notify->SetPtr( "rawpkt", packet );

			g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( notify );
		}
		return true;
#endif

#if defined( _X360 )
	case M2A_SERVER_BATCH:
		{
			// skip \n
			msg.ReadByte();

			const void *pvData = msg.GetBasePointer() + ( msg.GetNumBitsRead() >> 3 );
			int numBytes = msg.GetNumBytesLeft();

			KeyValues *notify = new KeyValues( "M2A_SERVER_BATCH" );
			notify->SetPtr( "ptr", const_cast< void * >( pvData ) );
			notify->SetInt( "size", numBytes );

			g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( notify );
		}
		break;

	case A2A_KV_CMD:
		{
			int nVersion = msg.ReadByte();
			if ( nVersion == A2A_KV_VERSION )
			{
				int nHeader = msg.ReadLong();
				int nReplyId = msg.ReadLong();
				int nChallenge = msg.ReadLong();
				int nExtra = msg.ReadLong();
				int numBytes = msg.ReadLong();

				KeyValues *kvData = NULL;
				if ( numBytes > 0 && numBytes <= MAX_ROUTABLE_PAYLOAD )
				{
					void *pvBytes = stackalloc( numBytes );
					if ( msg.ReadBytes( pvBytes, numBytes ) )
					{
						kvData = new KeyValues( "" );
						CUtlBuffer buf( pvBytes, numBytes, CUtlBuffer::READ_ONLY );
						buf.ActivateByteSwapping( !CByteswap::IsMachineBigEndian() );
						if ( !kvData->ReadAsBinary( buf ) )
						{
							kvData->deleteThis();
							kvData = NULL;
						}
					}
				}

				KeyValues *notify = new KeyValues( "A2A_KV_CMD" );
				if ( kvData )
					notify->AddSubKey( kvData );

				notify->SetInt( "version", nVersion );
				notify->SetInt( "header", nHeader );
				notify->SetInt( "replyid", nReplyId );
				notify->SetInt( "challenge", nChallenge );
				notify->SetInt( "extra", nExtra );
				notify->SetInt( "size", numBytes );

				g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( notify );
			}
		}
		break;
#endif

	case S2A_INFO_SRC:
		{
			// Handle pingserver response
			Read_S2A_INFO_SRC( &packet->from, &msg );
		}
		return true;
	// Unknown?
	default:			
		// Otherwise, don't do anything.
		ConDMsg( "Bad connectionless packet ( CL '%c') from %s.\n", c, packet->from.ToString() );
		return false;
	}

	return true;
}

void CBaseClientState::OnEvent( KeyValues *pEvent )
{
	char const *szEvent = pEvent->GetName();
	
	if ( !Q_stricmp( "OnNetLanConnectionlessPacket", szEvent ) )
	{
		if ( KeyValues *pGameDetailsServer = pEvent->FindKey( "GameDetailsServer" ) )
		{
			char const *szDetailsAdr = pGameDetailsServer->GetString( "ConnectServerDetailsRequest/server" );
			if ( !m_bWaitingForServerGameDetails ||
				 !szDetailsAdr || !*szDetailsAdr )
				return;

			int idxRemoteReconnect = -1;
			for ( int i = 0; i < m_Remote.Count(); ++i )
			{
				const netadr_t &adr = m_Remote.Get( i ).m_adrRemote;
				if ( !Q_stricmp( adr.ToString(), szDetailsAdr ) )
				{
					idxRemoteReconnect = i;
					break;
				}
			}

			if ( idxRemoteReconnect >= 0 )
			{
				// This is our direct connect probe response
				m_bWaitingForServerGameDetails = false;
				Msg( "Received game details information from %s...\n",
					m_Remote.Get( idxRemoteReconnect ).m_szRetryAddress.String() );
				Disconnect();	// disconnect the current attempt, will retry with reservation

				//
				// Prepare the settings
				//
				pGameDetailsServer->SetName( "settings" );

				if ( KeyValues *kvLanSearch = pGameDetailsServer->FindKey( "ConnectServerDetailsRequest" ) )
				{
					// LanSearch is not needed for the sessions
					pGameDetailsServer->RemoveSubKey( kvLanSearch );
					kvLanSearch->deleteThis();
				}

				Disconnect( true );
				g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( new KeyValues(
					"OnEngineLevelLoadingSession", "reason", "CreateSession" ) );
				g_pMatchFramework->CreateSession( pGameDetailsServer );
			}

		}
	}
}

void CBaseClientState::SetConnectionPassword( char const *pchCurrentPW )
{
	if ( !pchCurrentPW || !*pchCurrentPW )
	{
		m_bWaitingForPassword = false;
		m_bEnteredPassword = false;

		Msg( "Connection to %s failed, server requires a password\n", m_DeferredConnection.m_adrServerAddress.ToString() );
		Disconnect();
		return;
	}

#ifndef DEDICATED
	SCR_BeginLoadingPlaque();
#endif

	m_bWaitingForPassword = false;
	m_bEnteredPassword = true;
	password.SetValue( pchCurrentPW );
	HandleDeferredConnection();
}

void CBaseClientState::RememberIPAddressForLobby( uint64 unLobbyID, const netadr_t &adrRemote )
{
	ConColorMsg( Color( 0, 255, 0, 255 ), "RememberIPAddressForLobby: lobby %llx from address %s\n", unLobbyID, adrRemote.ToString() );

	m_DirectConnectLobby.m_unLobbyID = unLobbyID;
	m_DirectConnectLobby.m_adrRemote = adrRemote;
	// Keep valid for 1 minute
	m_DirectConnectLobby.m_flEndTime = realtime + 60.0f;
}

void CBaseClientState::HandleDeferredConnection()
{
	DeferredConnection_t &dc = m_DeferredConnection;
	if ( !dc.m_bActive )
		return;
	dc.m_bActive = false;

#ifndef DEDICATED
	// If we started a listen server then we should connect no matter what
	if ( ( dc.m_chLobbyType[0] || dc.m_unLobbyID ) && !sv.IsActive() )
	{
		if ( dc.m_unLobbyID )
		{
			IMatchSession *pMatchSession = g_pMatchFramework->GetMatchSession();
			KeyValues *pSessionSysData = pMatchSession ? pMatchSession->GetSessionSystemData() : NULL;
			uint64 xuidSessionReservation = pSessionSysData ? pSessionSysData->GetUint64( "xuidReserve" ) : 0ull;
			if ( xuidSessionReservation == dc.m_unLobbyID )
			{
				SendConnectPacket ( dc.m_adrServerAddress, dc.m_nChallenge, dc.m_nAuthprotocol, dc.m_unGSSteamID, dc.m_bGSSecure );
			}
			else
			{
				KeyValues *pSettings = new KeyValues( "settings" );
				KeyValues::AutoDelete autodelete( pSettings );
				pSettings->SetString( "system/network", "LIVE" );
				pSettings->SetString( "options/action", "joinsession" );
				pSettings->SetUint64( "options/sessionid", dc.m_unLobbyID );

				Disconnect( true );
				g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( new KeyValues(
					"OnEngineLevelLoadingSession", "reason", "MatchSession" ) );
				g_pMatchFramework->MatchSession( pSettings );
			}
		}
		else
		{
			// Server has no lobby but needs one, we need to enter through the UI.
			Msg( "Retrying connection to %s, server requires lobby reservation but is unreserved.\n", dc.m_adrServerAddress.ToString() );

			// Prevent resending the challenges to the server
			m_bWaitingForServerGameDetails = true;
			ResendGameDetailsRequest( dc.m_adrServerAddress );
		}
	}
	else
#endif
	{
		SendConnectPacket ( dc.m_adrServerAddress, dc.m_nChallenge, dc.m_nAuthprotocol, dc.m_unGSSteamID, dc.m_bGSSecure );
	}
}

bool CBaseClientState::ProcessTick( NET_Tick *msg )
{
	VPROF( "ProcessTick" );

	m_NetChannel->SetRemoteFramerate( msg->m_flHostFrameTime, msg->m_flHostFrameTimeStdDeviation );

	// Note: CClientState separates the client and server clock states and drifts
	// the client's clock to match the server's, but right here, we keep the two clocks in sync.
	SetClientTickCount( msg->m_nTick );
	SetServerTickCount( msg->m_nTick );

	if ( m_StringTableContainer )
	{
		m_StringTableContainer->SetTick( GetServerTickCount() );
	}

	return (GetServerTickCount()>0);
}

void CBaseClientState::SendStringCmd(const char * command)
{
	if ( m_NetChannel) 
	{
		NET_StringCmd stringCmd( command );
		m_NetChannel->SendNetMsg( stringCmd );

		if ( strstr( command, "disconnect" ) )
		{
			// When client requests a disconnect this is last moment to
			// push any data into secure network, forcefully transmit netchannel
			m_NetChannel->Transmit();
		}
	}
}

bool CBaseClientState::ProcessStringCmd( NET_StringCmd *msg )
{
	VPROF( "ProcessStringCmd" );

	return InternalProcessStringCmd( msg, false );
}


bool CBaseClientState::InternalProcessStringCmd( NET_StringCmd *msg, bool bIsHLTV )
{
	// Don't restrict commands from the server in single player or if cl_restrict_stuffed_commands is 0.
	if ( !m_bRestrictServerCommands || sv.IsActive() )
	{
		Cbuf_AddText ( Cbuf_GetCurrentPlayer(), msg->m_szCommand );
		return true;	
	}

	CCommand args;
	args.Tokenize( msg->m_szCommand );

	if ( args.ArgC() <= 0 )
		return true;

	// HLTV servers may need to put us on a different server
	// so HLTV is allowed to execute the connect command in any case.
	if ( bIsHLTV && Q_stricmp( args[0], "Connect" ) == 0 )
	{
		// We let HLTV servers move us to other ones.
		Cbuf_AddText ( Cbuf_GetCurrentPlayer(), msg->m_szCommand );
		return true;
	}

	// Run the command, but make sure the command parser knows to only execute commands marked with FCVAR_SERVER_CAN_EXECUTE.
	Cbuf_AddExecutionMarker( Cbuf_GetCurrentPlayer(), eCmdExecutionMarker_Enable_FCVAR_SERVER_CAN_EXECUTE );
	Cbuf_AddText( Cbuf_GetCurrentPlayer(), msg->m_szCommand );
	Cbuf_AddExecutionMarker( Cbuf_GetCurrentPlayer(), eCmdExecutionMarker_Disable_FCVAR_SERVER_CAN_EXECUTE );

	return true;
}


bool CBaseClientState::ProcessSetConVar( NET_SetConVar *msg )
{
	VPROF( "ProcessSetConVar" );

	// Never process on local client, since the ConVar is directly linked here
	if ( m_NetChannel->IsLoopback() )
		return true;

	for ( int i=0; i<msg->m_ConVars.Count(); i++ )
	{
		const char *name = msg->m_ConVars[i].name;
		const char *value = msg->m_ConVars[i].value;

		// De-constify
		ConVarRef var( name );

		if ( !var.IsValid() )
		{
			ConMsg( "SetConVar: No such cvar ( %s set to %s), skipping\n",
				name, value );
			continue; 
		}

		// Make sure server is only setting replicated game ConVars
		if ( !var.IsFlagSet( FCVAR_REPLICATED ) )
		{
			ConMsg( "SetConVar: Can't set server cvar %s to %s, not marked as FCVAR_REPLICATED on client\n",
				name, value );
			continue;
		}

		// Set value directly ( don't call through cv->DirectSet!!! )
		if ( !sv.IsActive() )
		{
			var.SetValue( value );
			DevMsg( "SetConVar: %s = \"%s\"\n", name, value );
		}
	}

	return true;
}

bool CBaseClientState::ProcessSignonState( NET_SignonState *msg )
{
	VPROF( "ProcessSignonState" );

	return SetSignonState( msg->m_nSignonState, msg->m_nSpawnCount, msg ) ;	
}

bool CBaseClientState::ProcessPrint( SVC_Print *msg )
{
	VPROF( "ProcessPrint" );

	ConMsg( "%s", msg->m_szText );
	return true;
}

bool CBaseClientState::ProcessMenu( SVC_Menu *msg )
{
	VPROF( "ProcessMenu" );

#if !defined(DEDICATED)
	PluginHelpers_Menu( msg );	
#endif
	return true;
}

bool CBaseClientState::ProcessServerInfo( SVC_ServerInfo *msg )
{
	VPROF( "ProcessServerInfo" );

#ifndef DEDICATED
	EngineVGui()->UpdateProgressBar(PROGRESS_PROCESSSERVERINFO);
#endif

	COM_TimestampedLog( " CBaseClient::ProcessServerInfo" );
	
	if ( msg->m_nProtocol != GetHostVersion() )
	{
		ConMsg ( "Server returned version %i, expected %i.\n", msg->m_nProtocol, GetHostVersion() );
		return false; 
	}

	// Parse servercount (i.e., # of servers spawned since server .exe started)
	// So that we can detect new server startup during download, etc.
	m_nServerCount = msg->m_nServerCount;

	m_nMaxClients = msg->m_nMaxClients;

	m_nServerClasses = msg->m_nMaxClasses;
	m_nServerClassBits = Q_log2( m_nServerClasses ) + 1;
	
	if ( m_nMaxClients < 1 || m_nMaxClients > ABSOLUTE_PLAYER_LIMIT )
	{
		ConMsg ("Bad maxclients (%u) from server.\n", m_nMaxClients);
		return false;
	}

	if ( m_nServerClasses < 1 || m_nServerClasses > MAX_SERVER_CLASSES )
	{
		ConMsg ("Bad maxclasses (%u) from server.\n", m_nServerClasses);
		return false;
	}

#ifndef DEDICATED
	if ( !sv.IsActive() && 
		!( m_NetChannel->IsLoopback() || m_NetChannel->IsNull() || m_NetChannel->GetRemoteAddress().IsLocalhost() ) )
	{
		// reset server enforced cvars
		g_pCVar->RevertFlaggedConVars( FCVAR_REPLICATED );	

		// Cheats were disabled; revert all cheat cvars to their default values.
		// This must be done heading into multiplayer games because people can play
		// demos etc and set cheat cvars with sv_cheats 0.
		g_pCVar->RevertFlaggedConVars( FCVAR_CHEAT );

		DevMsg( "FCVAR_CHEAT cvars reverted to defaults.\n" );
	}
#endif

	// clear all baselines still around from last game
	FreeEntityBaselines();

	// force changed flag to being reset
	g_GameEventManager.HasClientListenersChanged( true );
	
#ifndef DEDICATED
	splitscreen->AddBaseUser( 0, msg->m_nPlayerSlot + 1 );
#endif
	m_nPlayerSlot = msg->m_nPlayerSlot;
	m_nViewEntity = msg->m_nPlayerSlot + 1; 
	
	if ( msg->m_fTickInterval < MINIMUM_TICK_INTERVAL ||
		 msg->m_fTickInterval > MAXIMUM_TICK_INTERVAL )
	{
		ConMsg ("Interval_per_tick %f out of range [%f to %f]\n",
			msg->m_fTickInterval, MINIMUM_TICK_INTERVAL, MAXIMUM_TICK_INTERVAL );
		return false;
	}
	
	if ( !COM_CheckGameDirectory( msg->m_szGameDir ) )
	{
		return false;
	}

	m_szLevelName.Format( "maps/%s%s.bsp", msg->m_szMapName, GetPlatformExt() );
	m_szLevelNameShort = msg->m_szMapName;

#if !defined(DEDICATED)
	EngineVGui()->SetProgressLevelName( m_szLevelNameShort );
	audiosourcecache->LevelInit( m_szLevelNameShort );
#endif

	ConVarRef skyname( "sv_skyname" );
	if ( skyname.IsValid() )
	{
		skyname.SetValue( msg->m_szSkyName );
	}

	m_nDeltaTick = -1;	// no valid snapshot for this game yet
	
	// fire a client side event about server data
	IGameEvent *pEvent = g_GameEventManager.CreateEvent( "server_spawn" );
	if ( pEvent )
	{
		pEvent->SetString( "hostname", msg->m_szHostName );
		pEvent->SetString( "address", m_NetChannel->GetRemoteAddress().ToString( true )	);
		pEvent->SetInt(    "port", m_NetChannel->GetRemoteAddress().GetPort() );
		pEvent->SetString( "game", msg->m_szGameDir );
		pEvent->SetString( "mapname", msg->m_szMapName );
		pEvent->SetInt(    "maxplayers", msg->m_nMaxClients );
		pEvent->SetInt(	   "password", 0 );				// TODO
		pEvent->SetString( "os", va("%c", toupper( msg->m_cOS ) ) );
		pEvent->SetBool(    "dedicated", msg->m_bIsDedicated );

		g_GameEventManager.FireEventClientSide( pEvent );
	}
	
	// must be set BEFORE loading bsp which indicates above dependent code has completed
	m_bServerInfoProcessed = true;

	if ( !sv.IsActive() )
	{
		// For a non-local connection, the bsp needs to be loaded first, BEFORE any server string table
		// callbacks occur.  These occur after this function and before the SIGNONSTATE_NEW,
		// causing unexpected out of order issues. The server material string table of precached
		// materials has bsp dependencies (i.e. due to cubemap patching) so bsp load must be first.
		// This also lets (fixes) the queued loader batch fast load the resources instead of the callbacks
		// loading them via the slower synchronous method.
		if ( IsGameConsole() && g_pQueuedLoader->IsMapLoading() )
		{
			Msg( "New SVC_ServerInfo message - loading map %s. Forcing current map load to end.\n", msg->m_szMapName );
			g_pQueuedLoader->EndMapLoading( true );
		}

		SV_CheckForFlushMemory( m_szLastLevelNameShort, m_szLevelNameShort );
		SV_FlushMemoryIfMarked();

		// A map is about to be loaded into memory
		HostState_Pre_LoadMapIntoMemory();

		// INFESTED_DLL	 - disable loading the map before sign on, as randomly generated maps don't get created until the .layout has been downloaded from the destination server. TODO: Wrap this around a call to the game dll interface
		static char gamedir[MAX_OSPATH];
		Q_FileBase( com_gamedir, gamedir, sizeof( gamedir ) );
		if ( Q_stricmp( gamedir, "infested" ) )
		{
			char szResolvedMapName[MAX_PATH];
			if ( !CL_ResolveWorkshopMapName( msg->m_szMapName, szResolvedMapName, sizeof( szResolvedMapName ) ) )
			{
				Warning( "Missing map maps/%s.bsp, disconnecting\n", msg->m_szMapName );
				return false;
			}

			if ( V_stricmp( szResolvedMapName, m_szLevelNameShort ) )
			{
				m_szLevelName.Format( "maps/%s%s.bsp", szResolvedMapName, GetPlatformExt() );
				m_szLevelNameShort = szResolvedMapName;
			}

			char bspModelName[MAX_PATH];
			Q_snprintf( bspModelName, sizeof( bspModelName ), "maps/%s.bsp", szResolvedMapName );
			modelloader->GetModelForName( bspModelName, IModelLoader::FMODELLOADER_CLIENT );
		}

		// If we connect to a dedicated server, we need to load up the dictionary file
		if ( !g_pStringTableDictionary->OnLevelLoadStart( msg->m_szMapName, &msg->m_nStringTableCRC ) )
		{
			// Allow us to continue with a mismatch string table
			// this can occur with slighty different versisons
			Warning( "***String table CRC mismatch, may need to rebuild bsp if model oddities occur!\n" );
		}

		// Client needs an opportunity to write all profile information
		g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( new KeyValues(
			"OnProfilesWriteOpportunity", "reason", "checkpoint"
			) );
	}

	COM_TimestampedLog( "CBaseClient::ProcessServerInfo(done)" );

	return true;
}

bool CBaseClientState::ProcessSendTable( SVC_SendTable *msg )
{
	VPROF( "ProcessSendTable" );

	if ( !RecvTable_RecvClassInfos( &msg->m_DataIn, msg->m_bNeedsDecoder ) )
	{
		Host_EndGame(true, "ProcessSendTable: RecvTable_RecvClassInfos failed.\n" );
		return false;
	}

	return true;
}

bool CBaseClientState::ProcessClassInfo( SVC_ClassInfo *msg )
{
	VPROF( "ProcessClassInfo" );

	COM_TimestampedLog( " CBaseClient::ProcessClassInfo" );

	if ( msg->m_bCreateOnClient )
	{
		ConMsg ( "Can't create class tables.\n");
		Assert( 0 );
		return false;
	}

	if( m_pServerClasses )
	{
		delete [] m_pServerClasses;
	}

	m_nServerClasses = msg->m_Classes.Count();
	m_pServerClasses = new C_ServerClassInfo[m_nServerClasses];

	if ( !m_pServerClasses )
	{
		Host_EndGame(true, "ProcessClassInfo: can't allocate %d C_ServerClassInfos.\n", m_nServerClasses);
		return false;
	}

	// copy class names and class IDs from message to CClientState
	for (int i=0; i<m_nServerClasses; i++)
	{
		SVC_ClassInfo::class_t * svclass = &msg->m_Classes[ i ];

		if( svclass->classID >= m_nServerClasses )
		{
			Host_EndGame(true, "ProcessClassInfo: invalid class index (%d).\n", svclass->classID);
			return false;
		}

		C_ServerClassInfo * svclassinfo = &m_pServerClasses[svclass->classID];

		int len = Q_strlen(svclass->classname) + 1;
		svclassinfo->m_ClassName = new char[ len ];
		Q_strncpy( svclassinfo->m_ClassName, svclass->classname, len );
		len = Q_strlen(svclass->datatablename) + 1;
		svclassinfo->m_DatatableName = new char[ len ];
		Q_strncpy( svclassinfo->m_DatatableName,svclass->datatablename, len );
	}

	COM_TimestampedLog( " CBaseClient::ProcessClassInfo(done)" );

	return LinkClasses();	// link server and client classes
}

bool CBaseClientState::ProcessSetPause( SVC_SetPause *msg )
{
	VPROF( "ProcessSetPause" );

	m_bPaused = msg->m_bPaused;
	return true;
}


bool CBaseClientState::ProcessCreateStringTable( SVC_CreateStringTable *msg )
{
	VPROF( "ProcessCreateStringTable" );

#ifndef DEDICATED
	EngineVGui()->UpdateProgressBar(PROGRESS_PROCESSSTRINGTABLE);
#endif

	COM_TimestampedLog( " CBaseClient::ProcessCreateStringTable(%s)", msg->m_szTableName );
	m_StringTableContainer->AllowCreation( true );

    int startbit = msg->m_DataIn.GetNumBitsRead();

#ifndef SHARED_NET_STRING_TABLES

	CNetworkStringTable *table = (CNetworkStringTable*)
		m_StringTableContainer->CreateStringTable( msg->m_szTableName, msg->m_nMaxEntries, msg->m_nUserDataSize, msg->m_nUserDataSizeBits, msg->m_nFlags );

	Assert ( table );

	table->SetTick( GetServerTickCount() ); // set creation tick

	HookClientStringTable( msg->m_szTableName );

	// TERROR: un-bzip the stringtable data if necessary
	if ( msg->m_bDataCompressed )
	{
		unsigned int msgUncompressedSize = msg->m_DataIn.ReadLong();
		unsigned int msgCompressedSize = msg->m_DataIn.ReadLong();
		unsigned int uncompressedSize = msgUncompressedSize;

		// allocate buffer for uncompressed data, align to 4 bytes boundary
		char *uncompressedBuffer = new char[PAD_NUMBER( msgUncompressedSize, 4 )];
		char *compressedBuffer = new char[PAD_NUMBER( msgCompressedSize, 4 )];

		msg->m_DataIn.ReadBits( compressedBuffer, msgCompressedSize * 8 );

		// uncompress data
		NET_BufferToBufferDecompress( uncompressedBuffer, &uncompressedSize, compressedBuffer, msgCompressedSize );

		Assert( uncompressedSize == msgUncompressedSize );

		bf_read data( uncompressedBuffer, uncompressedSize );
		table->ParseUpdate( data, msg->m_nNumEntries );

		delete[] uncompressedBuffer;
		delete[] compressedBuffer;
	}
	else
	{
		table->ParseUpdate( msg->m_DataIn, msg->m_nNumEntries );
	}

#endif

	m_StringTableContainer->AllowCreation( false );

	int endbit = msg->m_DataIn.GetNumBitsRead();

	COM_TimestampedLog( " CBaseClient::ProcessCreateStringTable(%s)-done", msg->m_szTableName );

	return ( endbit - startbit ) == msg->m_nLength;	
}

bool CBaseClientState::ProcessUpdateStringTable( SVC_UpdateStringTable *msg )
{
	VPROF( "ProcessUpdateStringTable" );

	int startbit = msg->m_DataIn.GetNumBitsRead();

#ifndef SHARED_NET_STRING_TABLES

	//m_StringTableContainer is NULL on level transitions, Seems to be caused by a UpdateStringTable packet comming in before the ServerInfo packet
	//  I'm not sure this is safe, but at least we won't crash. The realy odd thing is this can happen on the server as well.//tmauer
	if(m_StringTableContainer != NULL)
	{
		CNetworkStringTable *table = (CNetworkStringTable*)
			m_StringTableContainer->GetTable( msg->m_nTableID );

		table->ParseUpdate( msg->m_DataIn, msg->m_nChangedEntries );
	}
	else
	{
		Warning("m_StringTableContainer is NULL in CBaseClientState::ProcessUpdateStringTable\n");
	}

#endif

	int endbit = msg->m_DataIn.GetNumBitsRead();

	return ( endbit - startbit ) == msg->m_nLength;
}



bool CBaseClientState::ProcessSetView( SVC_SetView *msg )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();

	VPROF( "ProcessSetView" );
	m_nViewEntity = msg->m_nEntityIndex;
	return true;
}

bool CBaseClientState::ProcessPacketEntities( SVC_PacketEntities *msg )
{
	VPROF( "ProcessPacketEntities" );

	// First update is the final signon stage where we actually receive an entity (i.e., the world at least)

	if ( m_nSignonState < SIGNONSTATE_SPAWN )
	{
		ConMsg("Received packet entities while connecting!\n");
		return false;
	}
	
	if ( m_nSignonState == SIGNONSTATE_SPAWN )
	{
		if ( !msg->m_bIsDelta )
		{
			// We are done with signon sequence.
			SetSignonState( SIGNONSTATE_FULL, m_nServerCount, NULL );
		}
		else
		{
			ConMsg("Received delta packet entities while spawing!\n");
			return false;
		}
	}

	// overwrite a -1 delta_tick only if packet was uncompressed
	if ( (m_nDeltaTick >= 0) || !msg->m_bIsDelta )
	{
		// we received this snapshot successfully, now this is our delta reference
		m_nDeltaTick = GetServerTickCount();
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pHead - 
//			*pClassName - 
// Output : static ClientClass*
//-----------------------------------------------------------------------------
ClientClass* CBaseClientState::FindClientClass(const char *pClassName)
{
	for(ClientClass *pCur=ClientDLL_GetAllClasses(); pCur; pCur=pCur->m_pNext)
	{
		if( Q_stricmp(pCur->m_pNetworkName, pClassName) == 0)
			return pCur;
	}

	return NULL;
}


bool CBaseClientState::LinkClasses()
{
	// Verify that we have received info about all classes.
	for ( int i=0; i < m_nServerClasses; i++ )
	{
		if ( !m_pServerClasses[i].m_DatatableName )
		{
			Host_EndGame(true, "CL_ParseClassInfo_EndClasses: class %d not initialized.\n", i);
			return false;
		}
	}

	// Match the server classes to the client classes.
	for ( int i=0; i < m_nServerClasses; i++ )
	{
		C_ServerClassInfo *pServerClass = &m_pServerClasses[i];

		// (this can be null in which case we just use default behavior).
		pServerClass->m_pClientClass = FindClientClass(pServerClass->m_ClassName);

		if ( pServerClass->m_pClientClass )
		{
			// If the class names match, then their datatables must match too.
			// It's ok if the client is missing a class that the server has. In that case,
			// if the server actually tries to use it, the client will bomb out.
			const char *pServerName = pServerClass->m_DatatableName;
			const char *pClientName = pServerClass->m_pClientClass->m_pRecvTable->GetName();

			if ( Q_stricmp( pServerName, pClientName ) != 0 )
			{
				Host_EndGame( true, "CL_ParseClassInfo_EndClasses: server and client classes for '%s' use different datatables (server: %s, client: %s)",
					pServerClass->m_ClassName, pServerName, pClientName );
				
				return false;
			}

			// copy class ID
			pServerClass->m_pClientClass->m_ClassID = i;
		}
		else
		{
			Msg( "Client missing DT class %s\n", pServerClass->m_ClassName );
		}
	}

	return true;
}

PackedEntity *CBaseClientState::GetEntityBaseline(int iBaseline, int nEntityIndex)
{
	Assert( (iBaseline == 0) || (iBaseline == 1) );
	return m_pEntityBaselines[iBaseline][nEntityIndex];
}

void CBaseClientState::FreeEntityBaselines()
{
	for ( int i=0; i<2; i++ )
	{
		for ( int j=0; j<MAX_EDICTS; j++ )
		if ( m_pEntityBaselines[i][j] )
		{
			delete m_pEntityBaselines[i][j];
			m_pEntityBaselines[i][j] = NULL;
		}
	}
}

void CBaseClientState::SetEntityBaseline(int iBaseline, ClientClass *pClientClass, int index, char *packedData, int length)
{
	Assert( index >= 0 && index < MAX_EDICTS );
	Assert( pClientClass );
	Assert( (iBaseline == 0) || (iBaseline == 1) );
	
	PackedEntity *entitybl = m_pEntityBaselines[iBaseline][index];

	if ( !entitybl )
	{
		entitybl = m_pEntityBaselines[iBaseline][index] = new PackedEntity();
	}

	entitybl->m_pClientClass = pClientClass;
	entitybl->m_nEntityIndex = index;
	entitybl->m_pServerClass = NULL;

	// Copy out the data we just decoded.
	entitybl->AllocAndCopyPadded( packedData, length );
}

void CBaseClientState::CopyEntityBaseline( int iFrom, int iTo )
{
	Assert ( iFrom != iTo );
	

	for ( int i=0; i<MAX_EDICTS; i++ )
	{
		PackedEntity *blfrom = m_pEntityBaselines[iFrom][i];
		PackedEntity *blto = m_pEntityBaselines[iTo][i];

		if( !blfrom )
		{
			// make sure blto doesn't exists
			if ( blto )
			{
				// ups, we already had this entity but our ack got lost
				// we have to remove it again to stay in sync
				delete m_pEntityBaselines[iTo][i];
				m_pEntityBaselines[iTo][i] = NULL;
			}
			continue;
		}

		if ( !blto )
		{
			// create new to baseline if none existed before
			blto = m_pEntityBaselines[iTo][i] = new PackedEntity();
			blto->m_pClientClass = NULL;
			blto->m_pServerClass = NULL;
			blto->m_ReferenceCount = 0;
		}

		Assert( blfrom->m_nEntityIndex == i );
		Assert( !blfrom->IsCompressed() );

		blto->m_nEntityIndex	= blfrom->m_nEntityIndex; 
		blto->m_pClientClass	= blfrom->m_pClientClass;
		blto->m_pServerClass	= blfrom->m_pServerClass;
		blto->AllocAndCopyPadded( blfrom->GetData(), blfrom->GetNumBytes() );
	}
}

ClientClass *CBaseClientState::GetClientClass( int index )
{
	Assert( index < m_nServerClasses );
	return m_pServerClasses[index].m_pClientClass;
}

bool CBaseClientState::GetClassBaseline( int iClass, void const **pData, int *pDatalen )
{
	ErrorIfNot( 
		iClass >= 0 && iClass < m_nServerClasses, 
		("GetDynamicBaseline: invalid class index '%d'", iClass) );

	// We lazily update these because if you connect to a server that's already got some dynamic baselines,
	// you'll get the baselines BEFORE you get the class descriptions.
	C_ServerClassInfo *pInfo = &m_pServerClasses[iClass];

	INetworkStringTable *pBaselineTable = GetStringTable( INSTANCE_BASELINE_TABLENAME );

	ErrorIfNot( pBaselineTable != NULL,	("GetDynamicBaseline: NULL baseline table" ) );

	if ( pInfo->m_InstanceBaselineIndex == INVALID_STRING_INDEX )
	{
		// The key is the class index string.
		char str[64];
		Q_snprintf( str, sizeof( str ), "%d", iClass );

		pInfo->m_InstanceBaselineIndex = pBaselineTable->FindStringIndex( str );

		ErrorIfNot( 
			pInfo->m_InstanceBaselineIndex != INVALID_STRING_INDEX,
			("GetDynamicBaseline: FindStringIndex(%s-%s) failed.", str, pInfo->m_ClassName );
			);
	}
	*pData = pBaselineTable->GetStringUserData( pInfo->m_InstanceBaselineIndex,	pDatalen );

	return *pData != NULL;
}

bool CBaseClientState::ProcessGameEventList( SVC_GameEventList *msg )
{
	VPROF( "ProcessGameEventList" );

	return g_GameEventManager.ParseEventList( msg );
}


bool CBaseClientState::ProcessGetCvarValue( SVC_GetCvarValue *msg )
{
	VPROF( "ProcessGetCvarValue" );

	// Prepare the response.
	CLC_RespondCvarValue returnMsg;
	
	returnMsg.m_iCookie = msg->m_iCookie;
	returnMsg.m_szCvarName = msg->m_szCvarName;
	returnMsg.m_szCvarValue = "";
	returnMsg.m_eStatusCode = eQueryCvarValueStatus_CvarNotFound;

	char tempValue[256];
	
	// Does any ConCommand exist with this name?
	const ConVar *pVar = g_pCVar->FindVar( msg->m_szCvarName );
	if ( pVar )
	{
		if ( pVar->IsFlagSet( FCVAR_SERVER_CANNOT_QUERY ) )
		{
			// The server isn't allowed to query this.
			returnMsg.m_eStatusCode = eQueryCvarValueStatus_CvarProtected;
		}
		else
		{
			returnMsg.m_eStatusCode = eQueryCvarValueStatus_ValueIntact;
			
			if ( pVar->IsFlagSet( FCVAR_NEVER_AS_STRING ) )
			{
				// The cvar won't store a string, so we have to come up with a string for it ourselves.
				if ( fabs( pVar->GetFloat() - pVar->GetInt() ) < 0.001f )
				{
					Q_snprintf( tempValue, sizeof( tempValue ), "%d", pVar->GetInt() );
				}
				else
				{
					Q_snprintf( tempValue, sizeof( tempValue ), "%f", pVar->GetFloat() );
				}
				returnMsg.m_szCvarValue = tempValue;
			}
			else
			{
				// The easy case..
				returnMsg.m_szCvarValue = pVar->GetString();
			}
		}				
	}
	else
	{
		if ( g_pCVar->FindCommand( msg->m_szCvarName ) )
			returnMsg.m_eStatusCode = eQueryCvarValueStatus_NotACvar; // It's a command, not a cvar.
		else
			returnMsg.m_eStatusCode = eQueryCvarValueStatus_CvarNotFound;
	}

	// Send back.
	m_NetChannel->SendNetMsg( returnMsg );
	return true;
}

bool CBaseClientState::ProcessSplitScreen( SVC_SplitScreen *msg )
{
#ifndef DEDICATED
	switch ( msg->m_Type )
	{
	default:
		Assert( 0 );
		break;
	case SVC_SplitScreen::MSG_ADDUSER:
		{
			splitscreen->AddSplitScreenUser( msg->m_nSlot, msg->m_nPlayerIndex );
		}
		break;
	case SVC_SplitScreen::MSG_REMOVEUSER:
		{
			splitscreen->RemoveSplitScreenUser( msg->m_nSlot, msg->m_nPlayerIndex );
		}
		break;
	}
#endif

	return true;
}

bool CBaseClientState::ProcessSplitScreenUser( NET_SplitScreenUser *msg )
{
#ifndef DEDICATED
	Assert( splitscreen->IsValidSplitScreenSlot( msg->m_nSlot ) );
	if ( !splitscreen->IsValidSplitScreenSlot( msg->m_nSlot ) )
		return true;

	// Msg( "Networking changing slot to %d\n", msg->m_nSlot );
	splitscreen->SetActiveSplitScreenPlayerSlot( msg->m_nSlot );
#endif
	return true;
}

bool CBaseClientState::ProcessCmdKeyValues( SVC_CmdKeyValues *msg )
{
#ifndef DEDICATED
	KeyValues *pEvent = new KeyValues( "Client::CmdKeyValues" );
	pEvent->AddSubKey( msg->GetKeyValues()->MakeCopy() );
	pEvent->SetInt( "slot", m_nSplitScreenSlot );
	g_pMatchFramework->GetEventsSubscription()->BroadcastEvent( pEvent );
#endif
	return true;
}

int CBaseClientState::GetViewEntity()
{
	return m_nViewEntity;
}


bool CBaseClientState::ShouldUseDirectConnectAddress( const CAddressList &list ) const
{
	// Expired?
	if ( realtime > m_DirectConnectLobby.m_flEndTime )
		return false;
	// No server IP?
	if ( !m_DirectConnectLobby.m_adrRemote.GetIP() )
		return false;
	// Either joining unreserved server or same lobby ID
	if ( m_DirectConnectLobby.m_unLobbyID != 0ull && m_DirectConnectLobby.m_unLobbyID != m_nServerReservationCookie )
		return false;
	// Already in list
	if ( list.IsAddressInList( m_DirectConnectLobby.m_adrRemote ) )											
		return false;
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Sends a message to game server to reserve it for members of our
//			lobby for a short time to ensure everyone in lobby will be able to join.  
//			Server will send response accepting or denying reservation.  It will only
//			accept if it is empty and unreserved.
//-----------------------------------------------------------------------------
void CBaseClientState::ReserveServer( const netadr_t &netAdrPublic, const netadr_t &netAdrPrivate, uint64 nServerReservationCookie,
									  KeyValues *pKVGameSettings, IMatchAsyncOperationCallback *pCallback, IMatchAsyncOperation **ppAsyncOperation )
{
	NET_SetMutiplayer( true );

	// Should not already have a reservation in progress -- should only attempt one reservation at a time
	Assert( !m_pServerReservationCallback );
	if ( m_pServerReservationCallback )
	{
		HandleReservationResponse( m_netadrReserveServer.Get( 0 ).m_adrRemote, false );
	}

	if ( ppAsyncOperation )
	{
		m_pServerReservationOperation = new CAsyncOperation_ReserveServer( this );
		*ppAsyncOperation = m_pServerReservationOperation;
	}

	m_pServerReservationCallback = pCallback;
	m_nServerReservationCookie = nServerReservationCookie;
	m_pKVGameSettings = pKVGameSettings->MakeCopy();
	
	m_flReservationMsgSendTime = FLT_MIN;
	m_nReservationMsgRetryNumber = 0;
	m_bEnteredPassword = false;
	m_netadrReserveServer.RemoveAll();
	m_netadrReserveServer.AddRemote( netAdrPublic.ToString(), "public" );
	
	if ( netAdrPrivate.GetType() == NA_IP )	// if we have a valid private address specified
		m_netadrReserveServer.AddRemote( netAdrPrivate.ToString(), "private" );

	if ( ShouldUseDirectConnectAddress( m_netadrReserveServer ) )
	{
		ConColorMsg( Color( 0, 255, 0, 255 ), "Adding direct connect IP to reservation %s\n", m_DirectConnectLobby.m_adrRemote.ToString() );
		m_netadrReserveServer.AddRemote( m_DirectConnectLobby.m_adrRemote.ToString(), "direct" );
	}

	// send the reservation message
	SendReserveServerMsg();
}

//-----------------------------------------------------------------------------
// Purpose: Handles response from game server to reservation request
//-----------------------------------------------------------------------------
void CBaseClientState::HandleReservationResponse( netadr_t &adr, bool bSuccess )
{
	// Is this the address we expect?  (It might not if this is a very delayed response
	// from an earlier game server we tried to reserve on and subsequently gave up on.)
	bool bAddressMatches = ( adr.IsLoopback() || m_netadrReserveServer.IsAddressInList( adr ) );
	if ( !bAddressMatches )
		return;

	IMatchAsyncOperationCallback *pCallback = m_pServerReservationCallback;
	m_pServerReservationCallback = NULL;
	
	if ( m_pKVGameSettings )
	{
		m_pKVGameSettings->deleteThis();
		m_pKVGameSettings = NULL;
	}

	if ( !pCallback )
		return;

	// If we are expecting a response (have a callback to call) and the address matches what 
	// we expect, call the callback then clear it.
	
	if ( m_pServerReservationOperation )
	{
		m_pServerReservationOperation->m_eState = bSuccess ? AOS_SUCCEEDED : AOS_FAILED;
		m_pServerReservationOperation->m_adr = adr;
	}

	pCallback->OnOperationFinished( m_pServerReservationOperation );
}

//-----------------------------------------------------------------------------
// Purpose: Resend a server reservation request if necessary
//-----------------------------------------------------------------------------
void CBaseClientState::CheckForReservationResend()
{
	const float RESERVATION_RESEND_INTERVAL=3.0f;
	const float MAX_RESERVATION_RETRIES=2;

	if ( m_bWaitingForPassword )
		return;

	// do we have a reservation in progress?
	if ( !m_pServerReservationCallback )
		return;

	// is it time to resend?
	if ( ( net_time - m_flReservationMsgSendTime ) < RESERVATION_RESEND_INTERVAL ) 
		return;

	// fail if too many resends
	if ( m_nReservationMsgRetryNumber >= MAX_RESERVATION_RETRIES )
	{
		CUtlString desc;
		m_netadrReserveServer.Describe( desc );
		DevMsg( "Attempt to reserve server %s failed; timed out after %d attempts\n", desc.String(), m_nReservationMsgRetryNumber + 1 );
		HandleReservationResponse( m_netadrReserveServer.Get( 0 ).m_adrRemote, false );
		return;
	}

	m_nReservationMsgRetryNumber++;

	SendReserveServerMsg();
}

void CBaseClientState::SendReserveServerChallenge()
{
	// Send to master asking for a challenge #
	for ( int i = 0; i < m_netadrReserveServer.Count(); ++i )
	{
		NET_OutOfBandDelayedPrintf( m_Socket, m_netadrReserveServer.Get( i ).m_adrRemote, GetPrivateIPDelayMsecs() * i, "%creserve0000000", A2S_GETCHALLENGE );
	}

	// Mark time of this attempt.
	m_flReservationMsgSendTime = net_time;	// for retransmit requests
}

void CBaseClientState::HandleReserveServerChallengeResponse( int nChallengeNr )
{
	if ( !m_pServerReservationCallback )
		return;

	char	buffer[MAX_OOB_KEYVALUES+128];
	bf_write msg(buffer,sizeof(buffer));

	msg.WriteLong( CONNECTIONLESS_HEADER );
	msg.WriteByte( A2S_RESERVE );
	msg.WriteLong( GetHostVersion() );

	BuildReserveServerPayload( msg, nChallengeNr );

	for ( int i = 0; i < m_netadrReserveServer.Count(); ++i )
	{
		NET_SendPacket( NULL, m_Socket, m_netadrReserveServer.Get( i ).m_adrRemote, msg.GetData(), msg.GetNumBytesWritten() );
	}
}

//-----------------------------------------------------------------------------
// Purpose: encrypts an 8-byte sequence
//-----------------------------------------------------------------------------
inline void Encrypt8ByteSequence( IceKey& cipher, const unsigned char *plainText, unsigned char *cipherText)
{
	cipher.encrypt(plainText, cipherText);
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void EncryptBuffer( IceKey& cipher, unsigned char *bufData, uint bufferSize)
{
	unsigned char *cipherText = bufData;
	unsigned char *plainText = bufData;
	uint bytesEncrypted = 0;

	while (bytesEncrypted < bufferSize)
	{
		// encrypt 8 byte section
		Encrypt8ByteSequence( cipher, plainText, cipherText);
		bytesEncrypted += 8;
		cipherText += 8;
		plainText += 8;
	}
}

void CBaseClientState::BuildReserveServerPayload( bf_write &msg, int nChallengeNr )
{
	char	buffer[MAX_OOB_KEYVALUES+128];
	bf_write payload(buffer,sizeof(buffer));

	if ( !IsX360() )
	{
		// Magic # to ensure icey decrypt worked
		payload.WriteLong( 0xfeedbeef );
	}

	// send the cookie that everyone in the joining party will provide to let them into the reserved server
	payload.WriteLongLong( m_nServerReservationCookie );

	int nSettingsLength = 0;
	CUtlBuffer buf;
	//this buffer needs to be endian compliant sot he X360 can talk correctly to the PC Dedicated server.
	if( buf.IsBigEndian() )
	{
		buf.SetBigEndian( false );
	}
	if ( m_pKVGameSettings )
	{
		// if we have KeyValues with game settings, convert to binary blob
		m_pKVGameSettings->WriteAsBinary( buf );
		nSettingsLength = buf.TellPut();
		// make sure it's not going to overflow one UDP packet
		Assert( nSettingsLength <= MAX_OOB_KEYVALUES );
		if ( nSettingsLength > MAX_OOB_KEYVALUES )
		{
			HandleReservationResponse( m_netadrReserveServer.Get( 0 ).m_adrRemote, false );
			return;
		}
	}

	// write # of bytes in game settings keyvalues
	payload.WriteLong( nSettingsLength );
	if ( nSettingsLength > 0 )
	{
		// write game setting keyvalues
		payload.WriteBytes( buf.Base(), nSettingsLength );
	}

	if ( !IsX360() )
	{
		// Pad it to multiple of 8 bytes
		while ( payload.GetNumBytesWritten() % 8 )
		{
			payload.WriteByte( 0 );
		}

		IceKey cipher(1); /* medium encryption level */
		unsigned char ucEncryptionKey[8] = { 0 };
		*( int * )&ucEncryptionKey[ 0 ] = nChallengeNr ^ 0x5ef8ce12;
		*( int * )&ucEncryptionKey[ 4 ] = nChallengeNr ^ 0xaa98e42c;

		cipher.set( ucEncryptionKey );

		EncryptBuffer( cipher, (byte *)payload.GetBasePointer(), payload.GetNumBytesWritten() );
		msg.WriteLong( payload.GetNumBytesWritten() );
	}

	msg.WriteBytes( payload.GetBasePointer(), payload.GetNumBytesWritten() );
}

//-----------------------------------------------------------------------------
// Purpose: Sends a server reservation request
//-----------------------------------------------------------------------------
void CBaseClientState::SendReserveServerMsg()
{
	if ( !IsX360() )
	{
		// The PC uses a more complicated challenge response system to prevent DDoS style attacks
		SendReserveServerChallenge();
		return;
	}

	Assert( m_pServerReservationCallback );

	char	buffer[MAX_OOB_KEYVALUES+128];
	bf_write msg(buffer,sizeof(buffer));

	msg.WriteLong( CONNECTIONLESS_HEADER );
	msg.WriteByte( A2S_RESERVE );
	msg.WriteLong( GetHostVersion() );

	BuildReserveServerPayload( msg, 0 );

	for ( int i = 0; i < m_netadrReserveServer.Count(); ++i )
	{
		NET_SendPacket( NULL, m_Socket, m_netadrReserveServer.Get( i ).m_adrRemote, msg.GetData(), msg.GetNumBytesWritten() );
	}

	// Mark time of this attempt.
	m_flReservationMsgSendTime = net_time;	// for retransmit requests
}


#ifndef DEDICATED
CSetActiveSplitScreenPlayerGuard::CSetActiveSplitScreenPlayerGuard( char const *pchContext, int nLine, int slot )
{
	m_pchContext = pchContext;
	m_nLine = nLine;
	m_nSaveSlot = splitscreen->SetActiveSplitScreenPlayerSlot( slot );
	m_bResolvable = splitscreen->SetLocalPlayerIsResolvable( pchContext, nLine, true );
}

CSetActiveSplitScreenPlayerGuard::~CSetActiveSplitScreenPlayerGuard()
{
	splitscreen->SetActiveSplitScreenPlayerSlot( m_nSaveSlot );
	splitscreen->SetLocalPlayerIsResolvable( m_pchContext, m_nLine, m_bResolvable );
}
#endif
