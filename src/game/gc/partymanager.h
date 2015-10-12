//====== Copyright (C), Valve Corporation, All rights reserved. =======
//
// Purpose:  Parties are a specific type of CPlayerGroup with a leader that can invite and kick members.
//           An instance of this class is used to store all the parties and manage invites/kicks.
//			
//=============================================================================

#ifndef PARTY_MANAGER_H
#define PARTY_MANAGER_H
#ifdef _WIN32
#pragma once
#endif

#include "playergroupmanager.h"
#include "party.h"

namespace GCSDK
{

class CPartyManager : public CPlayerGroupManager
{
	typedef CPlayerGroupManager BaseClass;
public:

	CPartyManager();
	virtual ~CPartyManager();

	static const int kPartyLockType = 2;
	virtual int GetGroupLockType() { return kPartyLockType; }

	IParty* YldFindAndLockParty( PlayerGroupID_t nPlayerGroupID ) { return static_cast<IParty*>( BaseClass::YldFindAndLockGroup( nPlayerGroupID ) ); }
	IParty* YldFindAndLockPartyByMemberID( const CSteamID &steamID ) { return static_cast<IParty*>( BaseClass::YldFindAndLockGroupByMemberID( steamID ) ); }
	IParty* FindParty( PlayerGroupID_t nPlayerGroupID ) { return static_cast<IParty*>( BaseClass::FindGroup( nPlayerGroupID ) ); }

	virtual void YieldingSessionStopPlaying( CGCUserSession *pSession );
	
protected:
	virtual IPlayerGroupInvite* CreateInvite();
	virtual void YldRemovePendingInvite( PlayerGroupID_t nPlayerGroupID, const CSteamID &steamIDNewMember );
	virtual bool YldHasGroupInvite( const CSteamID &steamID, const PlayerGroupID_t nPlayerGroupID );

	virtual const char *GetMemcachedIdentityKey() const { return "PARTY"; }
};

}

extern GCSDK::CPartyManager *g_pPartyManager;
inline GCSDK::CPartyManager *PartyManager()
{
	return g_pPartyManager;
}


#endif
