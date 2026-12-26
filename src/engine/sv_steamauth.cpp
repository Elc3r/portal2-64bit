//===== Copyright 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: steam state machine that handles authenticating steam users
//
//===========================================================================//

#ifdef _WIN32
#if !defined( _X360 )
#include "winlite.h"
#include <winsock2.h> // INADDR_ANY defn
#endif
#elif POSIX
#include <netinet/in.h>
#endif

#include "sv_steamauth.h"
#include "sv_filter.h"
#include "inetchannel.h"
#include "netadr.h"
#include "server.h"
#include "proto_oob.h"
#ifndef DEDICATED
#include "steam.h"
#endif
#include "host.h"
#include "sv_plugin.h"
#include "sv_log.h"
#include "filesystem_engine.h"
#include "filesystem_init.h"
#include "tier0/icommandline.h"
#include "steam/steam_gameserver.h"
#include "sv_master_legacy.h"
#include "hltvserver.h"
#if defined( REPLAY_ENABLED )
#include "replayserver.h"
#endif
#include "steam/steamclientpublic.h"
#include "mathlib/expressioncalculator.h"
#include "sys_dll.h"
#include "host_cmd.h"

extern EUniverse GetSteamUniverse( void );

extern ConVar sv_lan;

#if defined( _X360 )
#include "xbox/xbox_win32stubs.h"
#endif

#if defined( _PS3 )
#include "ps3/ps3_win32stubs.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#pragma warning( disable: 4355 ) // disables ' 'this' : used in base member initializer list'

ConVar sv_master_share_game_socket( "sv_master_share_game_socket", "1", 0, 
	"Use the game's socket to communicate to the master server. "
	"If this is 0, then it will create a socket on -steamport + 1 "
	"to communicate to the master server on." );


//-----------------------------------------------------------------------------
// Purpose: singleton accessor
//-----------------------------------------------------------------------------
static CSteam3Server s_Steam3Server;
CSteam3Server  &Steam3Server()
{
	return s_Steam3Server;
}


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CSteam3Server::CSteam3Server() 
#if !defined(NO_STEAM)
:
	m_CallbackLogonSuccess( this, &CSteam3Server::OnLogonSuccess ),
	m_CallbackLogonFailure( this, &CSteam3Server::OnLogonFailure ),
	m_CallbackLoggedOff( this, &CSteam3Server::OnLoggedOff ),
	m_CallbackGSClientApprove( this, &CSteam3Server::OnGSClientApprove ),
	m_CallbackGSClientDeny( this, &CSteam3Server::OnGSClientDeny ),
	m_CallbackGSClientKick( this, &CSteam3Server::OnGSClientKick ),
	m_CallbackGSPolicyResponse( this, &CSteam3Server::OnGSPolicyResponse )
#endif
{
	m_bHasActivePlayers = false;
	m_bLogOnResult = false;
	m_eServerMode = eServerModeInvalid;
    m_bWantsSecure = false;		// default to insecure currently, this may change
    m_bInitialized = false;
	m_bLogOnFinished = false;
	m_bMasterServerUpdaterSharingGameSocket = false;
	m_steamIDLanOnly.InstancedSet( 0,0, k_EUniversePublic, k_EAccountTypeInvalid );
	m_SteamIDGS.InstancedSet( 1, 0, k_EUniverseInvalid, k_EAccountTypeInvalid );
	m_QueryPort = 0;
}


//-----------------------------------------------------------------------------
// Purpose: detect current server mode based on cvars & settings
//-----------------------------------------------------------------------------
EServerMode CSteam3Server::GetCurrentServerMode()
{
	if ( sv_lan.GetBool() )
	{
		return eServerModeNoAuthentication;
	}
#ifdef _PS3
	else if ( MAX( XBX_GetNumGameUsers(), 1 ) >= sv.GetMaxClients() ) // PS3 local game
	{
		return eServerModeNoAuthentication;
	}
#endif
	else if ( CommandLine()->FindParm( "-insecure" ) )
	{
		return eServerModeAuthentication;
	}
	else 
	{
		return eServerModeAuthenticationAndSecure;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CSteam3Server::~CSteam3Server()
{
	Shutdown();
}


void CSteam3Server::Activate()
{
	// we are active, check if sv_lan changed
	if ( GetCurrentServerMode() == m_eServerMode )
	{
		// we are active and LANmode didnt change. done.
		return;
	}

	if ( BIsActive() )
	{
		// shut down before we change server mode
		Shutdown();
	}

	m_unIP = INADDR_ANY;
	m_usPort = 26900;

	int nPort = CommandLine()->FindParm( "-steamport" );
	if ( nPort )
	{
		char const *pPortNum = CommandLine()->GetParm( nPort + 1 );
		m_usPort = EvaluateExpression( pPortNum, 26900 );
	}

	ConVarRef ipname( "ip" );
	if ( ipname.IsValid() )
	{
		netadr_t ipaddr;
		NET_StringToAdr( ipname.GetString(), &ipaddr );
		if ( !ipaddr.IsLoopback() && !ipaddr.IsLocalhost() )
		{
			m_unIP = htonl( ipaddr.GetIP() );
		}
	}

	m_eServerMode = GetCurrentServerMode();

	char gamedir[MAX_OSPATH];
	Q_FileBase( com_gamedir, gamedir, sizeof( gamedir ) );

	// Figure out the game port. If we're doing a SrcTV relay, then ignore the NS_SERVER port and don't tell Steam that we have a game server.
	uint16 usGamePort;
#if defined( REPLAY_ENABLED )
	if ( (!hltv || ( hltv && ( !hltv->IsActive() || !hltv->IsTVRelay() ) ) ) ||
		 (!replay || ( replay && !replay->IsActive() ) ) )
#else
	if ( !hltv || ( hltv && ( !hltv->IsActive() || !hltv->IsTVRelay() ) ) )
#endif
		usGamePort = NET_GetUDPPort( NS_SERVER );
	else
		usGamePort = 0;
	
	uint16 usSpectatorPort = 0;
	if ( hltv && hltv->IsActive() )
		usSpectatorPort = NET_GetUDPPort( NS_HLTV );

#if defined( REPLAY_ENABLED )
	if ( replay && replay->IsActive() )
		usSpectatorPort = NET_GetUDPPort( NS_REPLAY );
#endif

	uint16 usMasterServerUpdaterPort;
	if ( IsUsingMasterLegacyMode() || sv_master_share_game_socket.GetBool() )
	{
		m_bMasterServerUpdaterSharingGameSocket = true;
		usMasterServerUpdaterPort = MASTERSERVERUPDATERPORT_USEGAMESOCKETSHARE;
		if ( sv.IsActive() )
			m_QueryPort = usGamePort;
		else
			m_QueryPort = usSpectatorPort;
	}
	else
	{
		m_bMasterServerUpdaterSharingGameSocket = false;
		usMasterServerUpdaterPort = m_usPort;
		m_QueryPort = m_usPort;
	}
	
	if ( NET_IsDedicatedForXbox() )
	{
		Warning( "************************************************\n" );
		Warning( "*  Dedicated Server for Xbox. Not using STEAM. *\n" );
		Warning( "*  This server will operate in LAN mode only.  *\n" );
		Warning( "************************************************\n" );
		m_eServerMode = eServerModeNoAuthentication;
		sv_lan.SetValue( true );
		return;
	}
	
#ifndef _X360
	#if defined( NO_STEAM )
	m_eServerMode = eServerModeNoAuthentication;
	sv_lan.SetValue( true );
	return;
	#else

	#ifdef _PS3
	extern SteamPS3Params_t g_EngineSteamPS3Params;
	const bool bStarted = SteamGameServer_Init( &g_EngineSteamPS3Params, m_unIP, m_usPort + 1,
	#else
	const bool bStarted = SteamGameServer_Init( m_unIP,
	#endif
		usGamePort, usMasterServerUpdaterPort, m_eServerMode, GetHostVersionString() );

	// Loading the runtime and resolving the SDK's server interfaces can fail independently.
	if ( !bStarted || !Init() )
	{
		if ( bStarted )
		{
			Clear();
			SteamGameServer_Shutdown();
		}
		Warning( "************************************************\n" );
		Warning( "*  Unable to load Steam support library.       *\n" );
		Warning( "*  This server will operate in LAN mode only.  *\n" );
		Warning( "************************************************\n" );
		m_eServerMode = eServerModeNoAuthentication;
		if ( !IsPS3() )
			sv_lan.SetValue( true );
		return;
	}

	if ( SteamGameServer() )
	{
		SteamGameServer()->SetModDir( gamedir );
		SteamGameServer()->SetDedicatedServer( sv.IsDedicated() );
		SteamGameServer()->SetProduct( Sys_GetProductString() );
		SteamGameServer()->SetGameDescription( serverGameDLL->GetGameDescription() );

		// Initiate logon
		SteamGameServer()->LogOnAnonymous();

		// Start advertising our server to the master server
		SteamGameServer()->SetAdvertiseServerActive( true );
	}

	#endif // NO_STEAM
#endif

	SendUpdatedServerDetails();
}


//-----------------------------------------------------------------------------
// Purpose: game server stopped, shutdown Steam game server session
//-----------------------------------------------------------------------------
void CSteam3Server::Shutdown()
{
	if ( !BIsActive() )
		return;
#if !defined( NO_STEAM )
	SteamGameServer_Shutdown();
#endif
	m_bHasActivePlayers = false;
	m_bLogOnResult = false;
	m_SteamIDGS = k_steamIDNotInitYetGS;
	m_eServerMode = eServerModeInvalid;

#if !defined( NO_STEAM )
	Clear(); // Steam API context shutdown
#endif
}


//-----------------------------------------------------------------------------
// Purpose: returns true if the userid's are the same
//-----------------------------------------------------------------------------
bool CSteam3Server::CompareUserID( const USERID_t & id1, const USERID_t & id2 )
{
	if ( id1.idtype != id2.idtype )
		return false;

	switch ( id1.idtype )
	{
	case IDTYPE_STEAM:
	case IDTYPE_VALVE:
		{
			return ( id1.uid.steamid.m_SteamInstanceID==id2.uid.steamid.m_SteamInstanceID && 
					 id1.uid.steamid.m_SteamLocalUserID.As64bits == id2.uid.steamid.m_SteamLocalUserID.As64bits);
		}
	default:
		break;
	}

	return false;
}


//-----------------------------------------------------------------------------
// Purpose: returns true if this userid is already on this server
//-----------------------------------------------------------------------------
bool CSteam3Server::CheckForDuplicateSteamID( const CBaseClient *client )
{
	// in LAN mode we allow reuse of SteamIDs
	if ( BLanOnly() ) 
		return false;

	// Compare connecting client's ID to other IDs on the server
	for ( int i=0 ; i< sv.GetClientCount() ; i++ )
	{
		const IClient *cl = sv.GetClient( i );

		// Not connected, no SteamID yet
		if ( !cl->IsConnected() || cl->IsFakeClient() )
			continue;

		if ( cl->GetNetworkID().idtype != IDTYPE_STEAM )
			continue;

		// don't compare this client against himself in the list
		if ( client == cl )
			continue;

		if ( !CompareUserID( client->GetNetworkID(), cl->GetNetworkID() ) )
			continue;

		// SteamID is reused
		return true;
	}

	return false;
}


//-----------------------------------------------------------------------------
// Purpose: Called when secure policy is set
//-----------------------------------------------------------------------------
const CSteamID &CSteam3Server::GetGSSteamID() const
{
	if ( BLanOnly() )
	{
		// return special LAN mode SteamID
		static CSteamID s_LAN = k_steamIDLanModeGS;
		return s_LAN; 
	}
	else
	{
		return m_SteamIDGS;
	}
}


#if !defined(NO_STEAM)
//-----------------------------------------------------------------------------
// Purpose: Called when spectator port changes
//-----------------------------------------------------------------------------
void CSteam3Server::UpdateSpectatorPort( unsigned short unSpectatorPort )
{
	ISteamGameServer *pGameServer = SteamGameServer();
	if ( pGameServer )
		pGameServer->SetSpectatorPort( unSpectatorPort );
}


//-----------------------------------------------------------------------------
// Purpose: Called when secure policy is set
//-----------------------------------------------------------------------------
void CSteam3Server::OnGSPolicyResponse( GSPolicyResponse_t *pPolicyResponse )
{
	if ( !BIsActive() )
		return;

	if ( SteamGameServer() && SteamGameServer()->BSecure() )
	{
		Msg( "   VAC secure mode is activated.\n" );
	}
	else
	{
		Msg( "   VAC secure mode disabled.\n" );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CSteam3Server::OnLogonSuccess( SteamServersConnected_t *pLogonSuccess )
{
	if ( !BIsActive() )
		return;

	if ( !m_bLogOnResult )
	{
		m_bLogOnResult = true;
		if ( !BLanOnly() )
		{
			Msg( "Connection to Steam servers successful.\n" );
		}
	}
	if ( SteamGameServer() )
	{
		m_SteamIDGS = SteamGameServer()->GetSteamID();
	}
	else
	{
		m_SteamIDGS = k_steamIDNotInitYetGS;
	}

	// send updated server details
	// OnLogonSuccess() gets called each time we logon, so if we get dropped this gets called
	// again and we get need to retell the AM our details
	SendUpdatedServerDetails();
}


//-----------------------------------------------------------------------------
// Purpose: callback on unable to connect to the steam3 backend
// Input  : eResult - 
//-----------------------------------------------------------------------------
void CSteam3Server::OnLogonFailure( SteamServerConnectFailure_t *pLogonFailure )
{
	if ( !BIsActive() )
		return;

	if ( !m_bLogOnResult )
	{
		if ( pLogonFailure->m_eResult == k_EResultServiceUnavailable )
		{
			if ( !BLanOnly() )
			{
				Msg( "Connection to Steam servers successful (SU).\n" );
			}
		}
		else
		{
			// we tried to be in secure mode but failed
			// force into insecure mode
			// eventually change this to set sv_lan as well
			if (  !BLanOnly() )
			{
				Msg( "Could not establish connection to Steam servers.\n" );
			}
		}
	}

	m_bLogOnResult = true;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : eResult - 
//-----------------------------------------------------------------------------
void CSteam3Server::OnLoggedOff( SteamServersDisconnected_t *pLoggedOff )
{
	if ( !BLanOnly() )
	{
		Msg( "Connection to Steam servers lost.\n" );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CSteam3Server::OnGSClientApprove( GSClientApprove_t *pGSClientApprove )
{
	//Msg("Steam backend:Got approval for %x\n", pGSClientApprove->m_SteamID.ConvertToUint64() );
	// We got the approval message from the back end.
    // Note that if we dont get it, we default to approved anyway
	// dont need to send anything back

	if ( !BIsActive() )
		return;

	CBaseClient *client = ClientFindFromSteamID( pGSClientApprove->m_SteamID );
	if ( !client )
		return;

	if ( Filter_IsUserBanned( client->GetNetworkID() ) )
	{
		sv.RejectConnection( client->GetNetChannel()->GetRemoteAddress(), "#Valve_Reject_Banned_From_Server" );
		client->Disconnect( va( "STEAM UserID %s is banned", client->GetNetworkIDString() ) );
	}
	else if ( CheckForDuplicateSteamID( client ) )
	{
		client->Disconnect(  "STEAM UserID %s is already\nin use on this server", client->GetNetworkIDString() );					
	}
	else
	{
		char msg[ 512 ];
		sprintf( msg, "\"%s<%i><%s><>\" STEAM USERID validated\n", client->GetClientName(), client->GetUserID(), client->GetNetworkIDString() );

		DevMsg( "%s", msg );
		g_Log.Printf( "%s", msg );

		g_pServerPluginHandler->NetworkIDValidated( client->GetClientName(), client->GetNetworkIDString() );

		// Tell IServerGameClients if its version is high enough.
		if ( g_iServerGameClientsVersion >= 4 )
		{
			serverGameClients->NetworkIDValidated( client->GetClientName(), client->GetNetworkIDString() );
		}
	}

	
	client->SetFullyAuthenticated();
	
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : steamID - 
//			eDenyReason - 
//-----------------------------------------------------------------------------
void CSteam3Server::OnGSClientDeny( GSClientDeny_t *pGSClientDeny )
{
	if ( !BIsActive() )
		return;

	CBaseClient *cl = ClientFindFromSteamID( pGSClientDeny->m_SteamID );
	if ( !cl )
		return;

	OnGSClientDenyHelper( cl, pGSClientDeny->m_eDenyReason, pGSClientDeny->m_rgchOptionalText );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : steamID - 
//			eDenyReason - 
//-----------------------------------------------------------------------------
void CSteam3Server::OnGSClientKick( GSClientKick_t *pGSClientKick )
{
	if ( !BIsActive() )
		return;

	CBaseClient *cl = ClientFindFromSteamID( pGSClientKick->m_SteamID );
	if ( cl )
	{
		// handle kick just like deny
		OnGSClientDenyHelper( cl, pGSClientKick->m_eDenyReason, NULL );
	}
}


//-----------------------------------------------------------------------------
// Purpose: helper for the two places that deny a user connect
// Input  : steamID - id to kick
//			eDenyReason - reason
//			pchOptionalText - some kicks also have a string with them
//-----------------------------------------------------------------------------
void CSteam3Server::OnGSClientDenyHelper( CBaseClient *cl, EDenyReason eDenyReason, const char *pchOptionalText )
{
	bool bBeta = (GetSteamUniverse() == k_EUniverseBeta) ? true : false;

	if ( bBeta )
	{
		Warning("Steam deny %s\n", pchOptionalText );
	}
	if ( !sv.IsMultiplayer() )
	{
		// Single player games that opt into Steam auth will be ignoring client deny
		return;
	}
	switch ( eDenyReason )
	{
		case k_EDenyInvalidVersion:
			cl->Disconnect( "Client version incompatible with server. \nPlease exit and restart" );
			break;
		case k_EDenyNotLoggedOn:
			if ( !BLanOnly() ) 
				cl->Disconnect( INVALID_STEAM_LOGON );
			break;
		case k_EDenyLoggedInElseWhere:
			if ( !BLanOnly() ) 
				cl->Disconnect( INVALID_STEAM_LOGGED_IN_ELSEWHERE );
			break;
		case k_EDenyNoLicense:
			cl->Disconnect( "This Steam account does not own this game. \nPlease login to the correct Steam account" );
			break;
		case k_EDenyCheater:
			if ( !BLanOnly() ) 
				cl->Disconnect( INVALID_STEAM_VACBANSTATE );
			break;
		case k_EDenyUnknownText:
			if ( pchOptionalText && pchOptionalText[0] )
			{
				cl->Disconnect( pchOptionalText );
			}
			else
			{
				cl->Disconnect( "Client dropped by server" );
			}
			break;
		case k_EDenyIncompatibleAnticheat:
			cl->Disconnect( "You are running an external tool that is\nincompatible with Secure servers" );
			break;
		case k_EDenyMemoryCorruption:
			cl->Disconnect( "Memory corruption detected" );
			break;
		case k_EDenyIncompatibleSoftware:
			cl->Disconnect( "You are running software that is\nnot compatible with Secure servers" );
			break;
		case k_EDenySteamConnectionLost:
			if ( !BLanOnly() ) 
				cl->Disconnect( INVALID_STEAM_LOGON );
			break;
		case k_EDenySteamConnectionError:
			if ( !BLanOnly() ) 
				cl->Disconnect( INVALID_STEAM_LOGON ); 
			break;
		case k_EDenySteamResponseTimedOut:
			// UNDONE: JAY: fix this before we ship
			if ( bBeta )
			{
				Warning("Ignoring steam deny message, please report to Alfred!!!\n");
			}
			else
			{
				cl->Disconnect( "Client timed out" );
			}
			break;
		case k_EDenySteamValidationStalled:
			if ( BLanOnly() ) 
			{
				cl->SetSteamID( CSteamID() ); // set invalid steamID
				break; // allow lan only users in
			}
			else
			{
				// do not disconnect player
				Msg("Server connection to steam has not responded.\n");
			}
			break;

		case k_EDenyGeneric:
		default:
			cl->Disconnect( "Client dropped by server" );
			break;
	}
}
#endif

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : steamIDFind - 
// Output : IClient
//-----------------------------------------------------------------------------
CBaseClient *CSteam3Server::ClientFindFromSteamID( CSteamID & steamIDFind )
{
	for ( int i=0 ; i< sv.GetClientCount() ; i++ )
	{
		CBaseClient *cl = (CBaseClient *)sv.GetClient( i );

		// Not connected, no SteamID yet
		if ( !cl->IsConnected() || cl->IsFakeClient() )
			continue;

		if ( cl->GetNetworkID().idtype != IDTYPE_STEAM )
			continue;

		USERID_t id = cl->GetNetworkID();
		CSteamID steamIDClient;
		steamIDClient.SetFromSteam2( &id.uid.steamid, steamIDFind.GetEUniverse() );
		if (steamIDClient == steamIDFind )
		{
			return cl;
		}
	}
	return NULL;
}


//-----------------------------------------------------------------------------
// Purpose: tell Steam that a new user connected
//-----------------------------------------------------------------------------
bool CSteam3Server::NotifyClientConnect( CBaseClient *client, uint32 unUserID, netadr_t & adr, const void *pvCookie, uint32 ucbCookie )
{
	if ( !BIsActive() ) 
		return true;

	if ( !client || client->IsFakeClient() )
		return false;

	CSteamID steamID;
	
	// Msg("S3: Sending client logon request for %x\n", steamIDClient.ConvertToUint64( ) );
	if ( !SteamGameServer()->SendUserConnectAndAuthenticate_DEPRECATED( adr.GetIP(), pvCookie, ucbCookie, &steamID ) )
		return false;

	// first checks ok, we know now the SteamID
	client->SetSteamID( steamID );

	SendUpdatedServerDetails();

	return true;
}

bool CSteam3Server::NotifyLocalClientConnect( CBaseClient *client )
{
	CSteamID steamID;

	if ( SteamGameServer() )
	{
		steamID = SteamGameServer()->CreateUnauthenticatedUserConnection();
	}
	
	client->SetSteamID( steamID );

	SendUpdatedServerDetails();

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *client - 
//-----------------------------------------------------------------------------
void CSteam3Server::NotifyClientDisconnect( CBaseClient *client )
{
	if ( !client || !BIsActive() || !client->IsConnected() || client->IsFakeClient() )
		return;

	// Bots still get reported with GSCreateUnauthenticatedUser.
	if ( client->IsFakeClient() )
	{
		SteamGameServer()->SendUserDisconnect_DEPRECATED( client->m_SteamID );
	}
	else
	{
		USERID_t id = client->GetNetworkID();
		if ( id.idtype != IDTYPE_STEAM )
			return;
	
		// Msg("S3: Sending client disconnect for %x\n", steamIDClient.ConvertToUint64( ) );
		SteamGameServer()->SendUserDisconnect_DEPRECATED( client->m_SteamID );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CSteam3Server::NotifyOfLevelChange()
{
	// we're changing levels, so we may not respond for a while
	if ( m_bHasActivePlayers )
	{
		m_bHasActivePlayers = false;
		SendUpdatedServerDetails();
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CSteam3Server::NotifyOfServerNameChange()
{
	SendUpdatedServerDetails();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CSteam3Server::RunFrame()
{
	bool bHasPlayers = ( sv.GetNumClients() > 0 );

	if ( m_bHasActivePlayers != bHasPlayers )
	{
		m_bHasActivePlayers = bHasPlayers;
		SendUpdatedServerDetails();
	}

	static double s_fLastRunCallback = 0.0f;
	double fCurtime = Plat_FloatTime();
	if ( fCurtime - s_fLastRunCallback > 0.1f )
	{
		s_fLastRunCallback = fCurtime;
#ifndef NO_STEAM
		SteamGameServer_RunCallbacks();
#endif
	}
}


//-----------------------------------------------------------------------------
// Purpose: lets the steam3 servers know our full details
// Input  : bChangingLevels - true if we're going to heartbeat slowly for a while
//-----------------------------------------------------------------------------
void CSteam3Server::SendUpdatedServerDetails()
{
	if ( !BIsActive() )
		return;

	int nHumans;
	int nMaxHumans;
	int nBots;

	sv.GetMasterServerPlayerCounts( nHumans, nMaxHumans, nBots );

	
	SteamGameServer()->SetMaxPlayerCount( nMaxHumans );
	SteamGameServer()->SetPasswordProtected( false );
	SteamGameServer()->SetServerName( hltv ? hltv->GetName() : sv.GetName() );
	SteamGameServer()->SetBotPlayerCount( nBots ); // optional, defaults to zero
	SteamGameServer()->SetMapName( (hltv && hltv->IsTVRelay()) ? hltv->GetMapName() : sv.GetMapName() );
}

bool CSteam3Server::IsMasterServerUpdaterSharingGameSocket()
{
	return m_bMasterServerUpdaterSharingGameSocket;
}

