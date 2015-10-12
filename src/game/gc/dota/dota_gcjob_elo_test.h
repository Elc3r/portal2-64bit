#ifndef _INCLUDED_ELO_TEST_H
#define _INCLUDED_ELO_TEST_H
#ifdef _WIN32
#pragma once
#endif

#define DOTA_STARTING_ELO 1000
#define DOTA_MIN_ELO 1
#define DOTA_MAX_ELO 10000

class CEloTestMatch
{
public:
	uint32 unMatchID;
	uint32 unDate;
	bool bGoodGuysWin;

	uint32 m_unAccountID[DOTA_GC_TEAMS][DOTA_MAX_TEAM];
};

class CEloTestPlayer
{
public:
	CSteamID m_steamID;
	uint32 m_unWins;
	uint32 m_unLosses;
	uint32 m_unRank;
	char m_szPlayerName[64];
};

enum EloDebugFlags
{
	ELO_DEBUG_NONE					= 0,
	ELO_DEBUG_EMIT_INFO				= 1 << 0,
	ELO_DEBUG_EMAIL					= 1 << 1,
};

class CEloChangeResult
{
public:
	uint32 m_nPreviousRank[DOTA_GC_TEAMS][DOTA_MAX_TEAM];
	int m_nRankChange[DOTA_GC_TEAMS][DOTA_MAX_TEAM];
};

class CEloTest
{
public:
	CEloTest();
	~CEloTest();
		
	// given match signout data, calculates elo change for each player
	bool  BYldCalculateEloChangeForMatch( MsgGCGameMatchSignOut_t *pMatchSignOut, CEloChangeResult *pEloChangeResult );

	// given a list of players on each team, this fills in nEloChangeResult with the amount their elo should change
	bool  BCalculateEloChangeForMatch( CEloTestPlayer *pPlayers[DOTA_GC_TEAMS][DOTA_MAX_TEAM], CEloChangeResult *pEloChangeResult, int unWinningTeam, EloDebugFlags nDebugFlags );

	// ------------------------------------------------
	// these functions are used to do a full recalculation of each player's Elo (triggered via the GC console)
	unsigned int GetCurrentMatchNum() { return m_nCurrentMatch; }
	void ResetCurrentMatchNum();

	bool BYieldingBuildPlayerList();
	bool BYieldingBuildMatchList();
	bool BYieldingGetPlayersInMatch( uint32 unMatchID, uint32 unAccountID[DOTA_GC_TEAMS][DOTA_MAX_TEAM] );
	void YieldingStoreRanks();
	bool ProcessMatch( bool bVerbose );

	void YieldingPrintMatchList();
	void YieldingPrintPlayerList();
	// ------------------------------------------------

private:
	CUtlMap<uint32, CEloTestPlayer*, unsigned int> m_mapPlayers;
	CUtlMap<uint32, CEloTestMatch*, unsigned int> m_mapMatches;
	unsigned int m_nCurrentMatch;
};

CEloTest* EloTest();

#endif // _INCLUDED_ELO_TEST_H