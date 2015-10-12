//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef REPLAYCLIENT_H
#define REPLAYCLIENT_H
#ifdef _WIN32
#pragma once
#endif

#include "baseclient.h"

class CReplayServer;

class CReplayClient : public CBaseClient
{
	typedef CBaseClient BaseClass;

public:
	CReplayClient(int slot, CBaseServer *pServer);
	virtual ~CReplayClient();

	// INetMsgHandler interface
	void ConnectionClosing( const char *reason );
	void ConnectionCrashed(const char *reason);

	void PacketStart(int incoming_sequence, int outgoing_acknowledged);
	void PacketEnd( void );

	void FileReceived( const char *fileName, unsigned int transferID, bool isReplayDemoFile );
	void FileRequested(const char *fileName, unsigned int transferID, bool isReplayDemoFile );
	void FileDenied(const char *fileName, unsigned int transferID, bool isReplayDemoFile );
	void FileSent(const char *fileName, unsigned int transferID, bool isReplayDemoFile );
	
	bool ProcessConnectionlessPacket( netpacket_t *packet );
	
	// IClient interface
	bool	ExecuteStringCommand( const char *s );
	void	SpawnPlayer( void );
	bool	ShouldSendMessages( void );
	void	SendSnapshot( CClientFrame * pFrame );
	bool	SendSignonData( void );
	
	void	SetRate( int nRate, bool bForce );
	void	SetUpdateRate(int udpaterate, bool bForce);
	void	UpdateUserSettings();
	
public: // IClientMessageHandlers
	
	PROCESS_NET_MESSAGE( SetConVar );

	PROCESS_CLC_MESSAGE( ClientInfo );
	PROCESS_CLC_MESSAGE( Move );
	PROCESS_CLC_MESSAGE( VoiceData );
	PROCESS_CLC_MESSAGE( ListenEvents );
	PROCESS_CLC_MESSAGE( RespondCvarValue );
	PROCESS_CLC_MESSAGE( FileCRCCheck );

public:
	CClientFrame *GetDeltaFrame( int nTick );
	
public:
	int		m_nLastSendTick;	// last send tick, don't send ticks twice
	double	m_fLastSendTime;	// last net time we send a packet
	char	m_szPassword[64];	// client password
	double	m_flLastChatTime;	// last time user send a chat text
	bool	m_bNoChat;			// if true don't send chat message to this client
	char	m_szChatGroup[64];	// client password
	CReplayServer *m_pReplay;
};


#endif // REPLAYCLIENT_H
