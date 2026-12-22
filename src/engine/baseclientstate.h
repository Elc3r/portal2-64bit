//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef BASECLIENTSTATE_H
#define BASECLIENTSTATE_H
#ifdef _WIN32
#pragma once
#endif

#include <inetmsghandler.h>
#include <protocol.h>
#include <client_class.h>
#include <cdll_int.h>
#include <netadr.h>
#include "common.h"
#include "clockdriftmgr.h"
#include "convar.h"
#include "cl_bounded_cvars.h"
#include "tier1/utlstring.h"

#include "matchmaking/imatchasync.h"


 // Only send this many requests before timing out.
#define CL_CONNECTION_RETRIES		4 

// Mininum time gap (in seconds) before a subsequent connection request is sent.
#define CL_MIN_RESEND_TIME			1.5f   
// Max time.  The cvar cl_resend is bounded by these.
#define CL_MAX_RESEND_TIME			20.0f   

// In release, send commands at least this many times per second
#define MIN_CMD_RATE				10.0f
#define MAX_CMD_RATE				100.0f

extern ConVar cl_name;

// This represents a server's 
class C_ServerClassInfo
{
public:
				C_ServerClassInfo();
				~C_ServerClassInfo();

public:

	ClientClass	*m_pClientClass;
	char		*m_ClassName;
	char		*m_DatatableName;

	// This is an index into the network string table (GetBaseLocalClient().GetInstanceBaselineTable()).
	int			m_InstanceBaselineIndex; // INVALID_STRING_INDEX if not initialized yet.
};

#define EndGameAssertMsg( assertion, msg ) \
	if ( !(assertion) )\
		Host_EndGame msg


class CNetworkStringTableContainer;
class PackedEntity;
class INetworkStringTable;
class CEntityReadInfo;	

struct DeferredConnection_t
{
	DeferredConnection_t()
	{
		m_bActive = false;
		m_nChallenge = 0;
		m_nAuthprotocol = 0;
		m_unGSSteamID = 0ull;;
		m_unLobbyID = 0ull;
		m_bGSSecure = false;
		m_bRequiresPassword = false;
		memset( m_chLobbyType, 0, sizeof( m_chLobbyType ) );
	}

	bool	m_bActive;
	bool	m_bGSSecure;
	bool	m_bRequiresPassword;
	char	m_chLobbyType[16];

	int		m_nChallenge;
	int		m_nAuthprotocol;
	uint64	m_unGSSteamID;
	uint64	m_unLobbyID;
	netadr_t m_adrServerAddress;
};

// 0 == public, 1 == private, 2 == double NAT'd private (for  direct connection)
struct Remote_t
{
	bool Resolve();

	CUtlString	m_szAlias; // debugging: "public", "private", "direct"
	CUtlString	m_szRetryAddress;
	// Address for actual packets (may  differ from m_szRetryAddress)
	netadr_t	m_adrRemote;
};

class CAddressList
{
public:

	CAddressList() {}

	void RemoveAll();
	bool IsRemoteInList( char const *pchAdrCheck ) const;
	bool IsAddressInList( const netadr_t &adr ) const;

	// Only adds if not in list already
	void AddRemote( char const *pchAddress, char const *pchAlias );

	void Describe( CUtlString &str );

	int	Count() const;
	Remote_t &Get( int index );
	const Remote_t &Get( int index ) const;

private:

	CUtlVector< Remote_t > m_List;
};

abstract_class CBaseClientState :
	public INetChannelHandler,
	public IConnectionlessPacketHandler,
	public IServerMessageHandler
{
	
public:
	CBaseClientState();
	virtual ~CBaseClientState();

public: // IConnectionlessPacketHandler interface:
		
	virtual bool ProcessConnectionlessPacket(struct netpacket_s *packet);

public: // INetMsgHandler interface:
		
	virtual void ConnectionStart(INetChannel *chan);
	virtual void ConnectionClosing( const char *reason );
	virtual void ConnectionCrashed(const char *reason);

	virtual void PacketStart(int incoming_sequence, int outgoing_acknowledged) {};
	virtual void PacketEnd( void ) {};

	virtual void FileReceived( const char *fileName, unsigned int transferID, bool isReplayDemoFile );
	virtual void FileRequested(const char *fileName, unsigned int transferID, bool isReplayDemoFile );
	virtual void FileDenied(const char *fileName, unsigned int transferID, bool isReplayDemoFile );
	virtual void FileSent(const char *fileName, unsigned int transferID, bool isReplayDemoFile );

public: // IServerMessageHandlers
	
	PROCESS_NET_MESSAGE( Tick );
	PROCESS_NET_MESSAGE( StringCmd );
	PROCESS_NET_MESSAGE( SetConVar );
	PROCESS_NET_MESSAGE( SignonState );
	PROCESS_NET_MESSAGE( SplitScreenUser );

	PROCESS_SVC_MESSAGE( Print );
	PROCESS_SVC_MESSAGE( ServerInfo );
	PROCESS_SVC_MESSAGE( SendTable );
	PROCESS_SVC_MESSAGE( ClassInfo );
	PROCESS_SVC_MESSAGE( SetPause );
	PROCESS_SVC_MESSAGE( CreateStringTable );
	PROCESS_SVC_MESSAGE( UpdateStringTable );
	PROCESS_SVC_MESSAGE( SetView );
	PROCESS_SVC_MESSAGE( PacketEntities );
	PROCESS_SVC_MESSAGE( Menu );
	PROCESS_SVC_MESSAGE( GameEventList );
	PROCESS_SVC_MESSAGE( GetCvarValue );
	PROCESS_SVC_MESSAGE( SplitScreen );
	PROCESS_SVC_MESSAGE( CmdKeyValues );

public: // IMatchEventsSink
	virtual void OnEvent( KeyValues *pEvent );

public: 
	inline	bool IsActive( void ) const { return m_nSignonState == SIGNONSTATE_FULL; };
	inline	bool IsConnected( void ) const { return m_nSignonState >= SIGNONSTATE_CONNECTED; };
	inline	bool IsConnecting( void ) const { return m_nSignonState >= SIGNONSTATE_NONE; }
	virtual	void Clear( void );
	virtual void FullConnect( netadr_t &adr ); // a connection was established
	virtual void Connect( const char *pchPublicAddress, char const *pchPrivateAddress ); // start a connection challenge
	virtual void ConnectSplitScreen( const char *pchPublicAddress, char const *pchPrivateAddress, int numPlayers ); // start a connection challenge
	virtual bool SetSignonState ( int state, int count, NET_SignonState *msg );
	virtual void Disconnect( bool bShowMainMenu = true );
	virtual void SendConnectPacket ( const netadr_t &netAdrRemote, int challengeNr, int authProtocol, uint64 unGSSteamID, bool bGSSecure );
	virtual const char *GetCDKeyHash() { return "123"; }
	virtual void RunFrame ( void );
	virtual void CheckForResend ( bool bForceResendNow = false );
	virtual void CheckForReservationResend( void );
	virtual void ResendGameDetailsRequest( netadr_t &adr );
	virtual void InstallStringTableCallback( char const *tableName ) { }
	virtual bool HookClientStringTable( char const *tableName ) { return false; }
	virtual bool LinkClasses( void );
	virtual int  GetConnectionRetryNumber() const { return m_nRetryMax; }
	virtual const char *GetClientName() { return cl_name.GetString(); }
	virtual void ReserveServer( const netadr_t &netAdrPublic, const netadr_t &netAdrPrivate, uint64 nServerReservationCookie,
		KeyValues *pKVGameSettings, IMatchAsyncOperationCallback *pCallback, IMatchAsyncOperation **ppAsyncOperation );
	virtual void HandleReservationResponse( netadr_t &adr, bool bSuccess );
	virtual void HandleReserveServerChallengeResponse( int nChallengeNr );

	virtual void SetServerReservationCookie( uint64 nReservationCookie ) { m_nServerReservationCookie = nReservationCookie; }

	static ClientClass* FindClientClass(const char *pClassName);

	CClockDriftMgr& GetClockDriftMgr();
	
	int GetClientTickCount() const;	// Get the client tick count.
	void SetClientTickCount( int tick );

	int GetServerTickCount() const;
	void SetServerTickCount( int tick );

	void SetClientAndServerTickCount( int tick );

	INetworkStringTable *GetStringTable( const char * name ) const;
	
	PackedEntity *GetEntityBaseline( int iBaseline, int nEntityIndex );
	void SetEntityBaseline(int iBaseline, ClientClass *pClientClass, int index, char *packedData, int length);
	void CopyEntityBaseline( int iFrom, int iTo );
	void FreeEntityBaselines();
	bool GetClassBaseline( int iClass, void const **pData, int *pDatalen );
	ClientClass *GetClientClass( int i );

	void ForceFullUpdate( char const *pchReason );
	void SendStringCmd(const char * command);
	
	virtual void ReadPacketEntities( CEntityReadInfo &u ) = 0;

	int				GetViewEntity();
	void			HandleDeferredConnection();
	void			SetConnectionPassword( char const *pchCurrentPW );
protected:

	bool InternalProcessStringCmd( NET_StringCmd *msg, bool bIsHLTV );

private:
	bool PrepareSteamConnectResponse( uint64 unGSSteamID, bool bGSSecure, const netadr_t &adr, bf_write &msg );
	void SendReserveServerMsg();	
	void SendReserveServerChallenge();
	void BuildReserveServerPayload( bf_write &msg, int nChallengeNr );

	int FindSplitPlayerSlot( int nPlayerIndex );

	void ConnectInternal( const char *pchPublicAddress, char const *pchPrivateAddress, int numPlayers );

	void RememberIPAddressForLobby( uint64 unLobbyID, const netadr_t &adrRemote );
	bool IsRemoteInList( char const *pchAdrCheck ) const;
	bool ShouldUseDirectConnectAddress( const CAddressList &list ) const;

public:
	// Connection to server.			
	int				m_Socket;		// network socket 
	INetChannel		*m_NetChannel;		// Our sequenced channel to the remote server.
	bool			m_bSplitScreenUser;
	unsigned int	m_nChallengeNr;	// connection challenge number
	double			m_flConnectTime;	// If gap of connect_time to net_time > 3000, then resend connect packet
	int				m_nRetryNumber;	// number of retry connection attempts
	int				m_nRetryMax;	// max # of retry attempts allowed

	// Address for actual packets (may  differ from m_szRetryAddress)
	CAddressList	m_Remote;
	
	struct DirectConnectLobby_t
	{
		DirectConnectLobby_t() : m_flEndTime( -1 ), m_unLobbyID( 0ull ) {}

		float		m_flEndTime;
		netadr_t	m_adrRemote;
		uint64		m_unLobbyID;
	};

	DirectConnectLobby_t	m_DirectConnectLobby;

	uint64			m_ListenServerSteamID;

	int				m_nSignonState;    // see SIGNONSTATE_* definitions
	double			m_flNextCmdTime; // When can we send the next command packet?
	int				m_nServerCount;	// server identification for prespawns, must match the svs.spawncount which
									// is incremented on server spawning.  This supercedes svs.spawn_issued, in that
									// we can now spend a fair amount of time sitting connected to the server
									// but downloading models, sounds, etc.  So much time that it is possible that the
									// server might change levels again and, if so, we need to know that.
	int			m_nCurrentSequence;	// this is the sequence number of the current incoming packet	

	CClockDriftMgr m_ClockDriftMgr;

	int			m_nDeltaTick;		//	last valid received snapshot (server) tick
	bool		m_bPaused;			// send over by server
	int			m_nViewEntity;		// player point of view override

	int			m_nPlayerSlot;		// own player entity index-1. skips world. Add 1 to get cl_entitites index;
	int			m_nSplitScreenSlot;

	CUtlString	m_szLevelName;	// for display on solo scoreboard
	CUtlString	m_szLevelNameShort; // removes maps/ and .bsp extension
	CUtlString	m_szLastLevelNameShort; // stores the previous value of m_szLevelNameShort when that gets cleared

	int			m_nMaxClients;		// max clients on server
	int			m_nNumPlayersToConnect;	// number of clients to connect to server.

	class CAsyncOperation_ReserveServer : public IMatchAsyncOperation
	{
	public:
		explicit CAsyncOperation_ReserveServer( CBaseClientState *pParent ) : m_eState( AOS_RUNNING ), m_pParent( pParent ) {}

		virtual bool IsFinished() { return m_eState > AOS_ABORTING; }
		virtual AsyncOperationState_t GetState() { return m_eState; }
		virtual uint64 GetResult() { return m_eState == AOS_SUCCEEDED ? ( uint64 ) reinterpret_cast<uintp>( m_adr.ToString() ) : 0; }
		virtual void Abort() {}
		virtual void Release()
		{
			if ( m_pParent && m_pParent->m_pServerReservationOperation == this )
			{
				m_pParent->m_pServerReservationOperation = NULL;
				m_pParent->m_pServerReservationCallback = NULL;
			}
			delete this;
		}

	public:
		AsyncOperationState_t m_eState;
		netadr_t m_adr;
		CBaseClientState *m_pParent;
	};
	
	CAsyncOperation_ReserveServer *m_pServerReservationOperation;			// server reservation operation
	IMatchAsyncOperationCallback *m_pServerReservationCallback;		// callback for pending reservation request

	uint64 m_nServerReservationCookie;								// cookie to set during reservation and provide upon connection
	KeyValues *m_pKVGameSettings;									// game settings to request on reserved server
	double m_flReservationMsgSendTime;								// time we last sent reservation msg
	int m_nReservationMsgRetryNumber;								// # of times we've retried sending reservation msg
	CAddressList m_netadrReserveServer;									// netadr of server we're trying to reserve
	bool	m_bEnteredPassword;
	bool	m_bWaitingForPassword;
	bool	m_bWaitingForServerGameDetails;

	DeferredConnection_t			m_DeferredConnection;

	PackedEntity	*m_pEntityBaselines[2][MAX_EDICTS];	// storing entity baselines
		
	// This stuff manages the receiving of data tables and instantiating of client versions
	// of server-side classes.
	C_ServerClassInfo	*m_pServerClasses;
	int					m_nServerClasses;
	int					m_nServerClassBits;
	char				m_szEncryptionKey[STEAM_KEYSIZE];
	unsigned int		m_iEncryptionKeySize;

	CNetworkStringTableContainer *m_StringTableContainer;

	bool m_bRestrictServerCommands;	// If true, then the server is only allowed to execute commands marked with FCVAR_SERVER_CAN_EXECUTE on the client.
	bool m_bRestrictClientCommands;	// If true, then IVEngineClient::ClientCmd is only allowed to execute commands marked with FCVAR_CLIENTCMD_CAN_EXECUTE on the client.

	// tracks valid reception of server info
	bool m_bServerInfoProcessed;
};


inline CClockDriftMgr& CBaseClientState::GetClockDriftMgr()
{
	return m_ClockDriftMgr;
}


inline void CBaseClientState::SetClientTickCount( int tick )
{
	m_ClockDriftMgr.m_nClientTick = tick;
}

inline int CBaseClientState::GetClientTickCount() const
{
	return m_ClockDriftMgr.m_nClientTick;
}

inline int CBaseClientState::GetServerTickCount() const
{
	return m_ClockDriftMgr.m_nServerTick;
}

inline void CBaseClientState::SetServerTickCount( int tick )
{
	m_ClockDriftMgr.m_nServerTick = tick;
}

inline void CBaseClientState::SetClientAndServerTickCount( int tick )
{
	m_ClockDriftMgr.m_nServerTick = m_ClockDriftMgr.m_nClientTick = tick;
}

bool CL_ResolveWorkshopMapName( const char *pszMapName, char *pszOutMapName, int nOutSize );

#endif // BASECLIENTSTATE_H
