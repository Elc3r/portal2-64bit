//====== Copyright (C), Valve Corporation, All rights reserved. =======
//
// Purpose:  
//			
//=============================================================================

#ifndef LOBBY_MANAGER_H
#define LOBBY_MANAGER_H
#ifdef _WIN32
#pragma once
#endif

#include "playergroupmanager.h"
#include "lobby.h"

namespace GCSDK
{

class CLobbyManager : public CPlayerGroupManager
{
	typedef CPlayerGroupManager BaseClass;

public:
	CLobbyManager();
	virtual ~CLobbyManager();
	
	static const int kLobbyLockType = 3;
	virtual int GetGroupLockType() { return kLobbyLockType; }

	virtual void ServerAvailable( const CSteamID &serverSteamID ) {}
	
	virtual void YieldingSessionStartPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStopPlaying( CGCUserSession *pSession );

	void DestroyAllLobbies();
		
protected:
	virtual IPlayerGroupInvite* CreateInvite();
	virtual void YldRemovePendingInvite( PlayerGroupID_t nPlayerGroupID, const CSteamID &steamIDNewMember );
	virtual bool YldHasGroupInvite( const CSteamID &steamID, const PlayerGroupID_t nPlayerGroupID );

	virtual const char *GetMemcachedIdentityKey() const { return "LOBBY"; }

	virtual bool BDoRemoveOnEmpty( IPlayerGroup *group ) { return true; }
};

}

extern GCSDK::CLobbyManager *g_pLobbyManager;
inline GCSDK::CLobbyManager *LobbyManager()
{
	return g_pLobbyManager;
}

#endif
