//====== Copyright (C), Valve Corporation, All rights reserved. =======
//
// Purpose:  
//			
//=============================================================================

#ifndef DOTA_MATCHMAKER_H
#define DOTA_MATCHMAKER_H
#ifdef _WIN32
#pragma once
#endif

#include "dota_lobbymanager.h"

// lightweight party representation
class CDOTACachedParty
{
public:

	GCSDK::PlayerGroupID_t m_nPartyID;
	CUtlVector<CSteamID> m_members;
	CUtlVector<uint32> m_ranks;
	uint32 m_nAverageRank;
};

class CDOTAMatchmaker
{
public:
	CDOTAMatchmaker();
	virtual ~CDOTAMatchmaker();

	void YldDoMatchmakingSweep();
	void YldDoServerSweep();

protected:
	bool FindBalancedTeams( int nDesiredTeamSize, CUtlVector<CDOTACachedParty*> *pChosenParties, CUtlVector<GCSDK::PlayerGroupID_t> *pTeams );

	CDOTALobbyManager::SearchingParties_t& SearchingParties() { return DOTALobbyManager()->m_SearchingParties; }
	CDOTALobbyManager::PendingServerLobbies_t& PendingServerLobbies() { return DOTALobbyManager()->m_PendingServerLobbies; }
	
	bool m_bLowHigh;
};
#endif
