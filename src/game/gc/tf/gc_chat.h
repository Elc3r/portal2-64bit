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

//#include "dota_shareddefs.h"
#include "tf_gcmessages.h"

class CGCChatChannel;

//---------------------------------------------------------------------------------
// Purpose: DotA GC chat
//---------------------------------------------------------------------------------
class CGCChat
{
public:

	CGCChat();
	~CGCChat();
	
	CGCChatChannel* BYldJoinChannel( const CSteamID &steamIDUser, const char *pszChannelName, const char *pszPassword, ChatChannelType_t nChannelType );
	bool BLeaveChannel( const CSteamID &steamIDUser, const char *pszChannelName );
	
	CGCChatChannel* FindChannel( const char *pszChannelName );

	void OnUserStoppedPlaying( const CSteamID &steamIDUser );
	void SendChannelList( const CSteamID &steamIDRecipient );
	
private:
	int CreateChannel( const char *szChannelName, const char *szPassword, ChatChannelType_t nChannelType );

	uint64 GetNextChatChannelID()	{ return m_nChatChannelCounter++; }
	
	typedef CUtlDict< CGCChatChannel* > dictChatChannels_t;
	dictChatChannels_t m_dictChannels;
	uint64 m_nChatChannelCounter;

	dictChatChannels_t m_dictJoinableChannels;		// list of channels people can manually join (i.e. just regional + custom ones, not lobby/party ones)
};

//---------------------------------------------------------------------------------
// Purpose: GC representation of a chat channel
//---------------------------------------------------------------------------------
class CGCChatChannel
{
public:

	CGCChatChannel();
	~CGCChatChannel();

	void SetPassword( const char* szPassword ) { m_sPassword.Set( szPassword ); }
	const char* GetPassword() { return m_sPassword.Get(); }

	void SetChatID( uint64 unChatID )				{ m_unChatID = unChatID; }
	uint64 GetChatID()								{ return m_unChatID; }

	void SetChannelType( ChatChannelType_t nChannelType )			{ m_nChannelType = nChannelType; }
	ChatChannelType_t GetChannelType()								{ return m_nChannelType; }

	int GetUserCount() const { return m_vecUsers.Count(); }

	bool BAddUser( const CSteamID &steamIDUser, const char *szPersonaName, const int nPermissions );
	bool BRemoveUser( const CSteamID &steamIDUser );

	CUtlSortVector<uint32> m_vecUsers;

private:
	// Current Match data.
	uint64 m_unChatID;
	CUtlString m_sPassword;
	unsigned int m_unMaxUsers;
	ChatChannelType_t m_nChannelType;
};



#endif // _INCLUDED_GC_CHAT_H