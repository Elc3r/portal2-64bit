//====== Copyright (C), Valve Corporation, All rights reserved. =======
//
// Purpose:  Dota specific party manager
//			
//=============================================================================

#ifndef DOTA_PARTY_MANAGER
#define DOTA_PARTY_MANAGER
#ifdef _WIN32
#pragma once
#endif

#include "partymanager.h"

class CTFPartyManager : public GCSDK::CPartyManager
{
	typedef GCSDK::CPartyManager BaseClass;
public:
	virtual void YldStartFindingMatch( const CSteamID& steamID, const char *search_key, uint32 matchgroups );
	virtual void YldStopFindingMatch( const CSteamID& steamID );

protected:
	virtual GCSDK::IPlayerGroupInvite* CreateInvite();
	virtual bool YldHasGroupInvite( const CSteamID &steamID, const GCSDK::PlayerGroupID_t nPlayerGroupID );
	virtual void YldRemovePendingInvite( GCSDK::PlayerGroupID_t nPlayerGroupID, const CSteamID &steamIDNewMember );

	virtual GCSDK::IPlayerGroup* YldCreateAndLockPlayerGroup();
	virtual GCSDK::IPlayerGroup *YldCreateAndLockPlayerGroupFromMemcached( const CUtlBuffer &buf );
	
	virtual void YldOnPlayerJoinedGroup( GCSDK::IPlayerGroup *pPlayerGroup, const CSteamID& steamIDNewMember );
	virtual void YldOnPlayerLeftGroup( GCSDK::IPlayerGroup *pPlayerGroup, const CSteamID& steamIDRemovingMember );

	virtual void YldOnGroupDestroyed( GCSDK::IPlayerGroup *pPlayerGroup );
	virtual void YldOnGroupLoadedFromMemcached( GCSDK::IPlayerGroup *pPlayerGroup );

	virtual int GetMaxGroupMembers();
};

inline CTFPartyManager *TFPartyManager()
{
	return static_cast<CTFPartyManager*>( g_pPartyManager );
}

#endif
