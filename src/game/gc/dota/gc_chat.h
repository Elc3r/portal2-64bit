//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef _INCLUDED_GC_CHAT_H
#define _INCLUDED_GC_CHAT_H
#ifdef _WIN32
#pragma once
#endif

#include "dota_shareddefs.h"

class CGCChatChannel;

struct CGCChatUser
{
	CUtlSymbol m_sPersonaName;
	int m_nPermissions;
};

//---------------------------------------------------------------------------------
// Purpose: DotA GC chat
//---------------------------------------------------------------------------------
class CGCChat
{
public:

	CGCChat();
	~CGCChat();
	
	CGCChatChannel* BJoinChannel( const CSteamID &steamIDUser, const char *pszPersonaName, const char *pszChannelName, const char *pszPassword );
	bool BLeaveChannel( const CSteamID &steamIDUser, const char *pszChannelName );
	
	CGCChatChannel* FindChannel( const char *pszChannelName );

	void OnUserStoppedPlaying( const CSteamID &steamIDUser );
	
private:
	unsigned int CreateChannel( CUtlSymbol sChannelName, CUtlSymbol sPassword );

	uint64 GetNextChatChannelID()	{ return m_nChatChannelCounter++; }
	
	CUtlMap<CUtlSymbol, CGCChatChannel*, unsigned int> m_mapChannels;
	uint64 m_nChatChannelCounter;
};

//---------------------------------------------------------------------------------
// Purpose: GC representation of a chat channel
//---------------------------------------------------------------------------------
class CGCChatChannel
{
public:

	CGCChatChannel();
	~CGCChatChannel();

	void SetChannelName( CUtlSymbol sChannelName ) { m_sChannelName = sChannelName; }
	CUtlSymbol GetChannelName() { return m_sChannelName; }

	void SetPassword( CUtlSymbol sPassword ) { m_sPassword = sPassword; }
	CUtlSymbol GetPassword() { return m_sPassword; }

	void SetChatID( uint64 unChatID )				{ m_unChatID = unChatID; }
	uint64 GetChatID()								{ return m_unChatID; }

	int GetUserCount() const { return m_mapUsers.Count(); }
	int GetMaxUsers() const { return m_unMaxUsers; }

	bool BAddUser( const CSteamID &steamIDUser, CUtlSymbol sPersonaName, const int nPermissions );
	bool BRemoveUser( const CSteamID &steamIDUser );

	CUtlMap<CSteamID, CGCChatUser, unsigned int> m_mapUsers;

private:
	// Current Match data.
	uint64 m_unChatID;
	CUtlSymbol m_sChannelName;
	CUtlSymbol m_sPassword;
	unsigned int m_unMaxUsers;
};



#endif // _INCLUDED_GC_CHAT_H