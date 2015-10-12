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

class CDOTAPartyManager : public GCSDK::CPartyManager
{
public:
	virtual void YldStartFindingMatch( const CSteamID& steamID, const char *search_key );
	virtual void YldStopFindingMatch( const CSteamID& steamID );

protected:
	virtual GCSDK::IPlayerGroup* YldCreateAndLockPlayerGroup();
	virtual GCSDK::IPlayerGroup *YldCreateAndLockPlayerGroupFromMemcached( const CUtlBuffer &buf );
	
	void YldOnGroupDestroyed( GCSDK::IPlayerGroup *pPlayerGroup );
	void YldOnGroupLoadedFromMemcached( GCSDK::IPlayerGroup *pPlayerGroup );
};

CDOTAPartyManager* DOTAPartyManager();

#endif
