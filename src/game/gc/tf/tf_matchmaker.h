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

#include "gcsdk/gcsdk.h"
#include "steam/steamclientpublic.h"
#include "tf_gcmessages.h"
#include "matchmaker.h"
#include "playergroup.h"

#define STATS_MINUTES 60
#define QUANTILE_COUNT 100

struct PartyStats_t
{
	int m_nIncomingCount;
	int m_nMatchCount;
	int m_nMatchWaitTimeTotal;
	int m_nMatchTeamRankDeltaTotal;
};

//struct QuantileStats_t
//{
//	PartyStats_t m_aPartyStats[ QUANTILE_COUNT ][ DOTA_MAX_TEAM ];
//};
//typedef CUtlLinkedList< QuantileStats_t * > QuantileStatsList_t;

class CGroupStats
{
public:
	CGroupStats();
	~CGroupStats();

//	void RotateStats();

	uint32 m_nCountPlaying;
//	QuantileStats_t *m_pQuantileStats;
//	QuantileStatsList_t m_statsHistoryList;
};
typedef CUtlMap< int, CGroupStats * > GroupStatsMap_t;

class CTFParty;
class CGCJobMatchmaking;
class CTFMatchmaker : CMatchmaker
{
public:
	CTFMatchmaker();
	virtual ~CTFMatchmaker();

	void YldRunMatchmaking();
	bool YldAddSearchingParty( GCSDK::PlayerGroupID_t nPartyID );
	bool RemoveSearchingParty( GCSDK::PlayerGroupID_t nPartyID );
	//uint32 GetSearchingPlayerCountByMatchGroup( int nMatchGroup );
//	const QuantileStatsList_t *GetQuantileStats( int nMatchgroup );
	void GenerateTestStats();

private:
	void Init();
	void CheckReinit();
	void SetupMatchmakerInit();
	bool YldCreateMatch( const CMatchDescription &description );
	void UpdateCurrentPartyStats( int nPlayerCount );
	void YldInitMatchParty( const CTFParty *pParty, CMatchParty *pMatchParty );
	void YldRunMatchmakingMaxRange();
	void RotateStatsHistory();
	virtual void Log( const char *pszFmt, ... );

	bool m_bInitialized;
	CGCJobMatchmaking *m_pJobMatchmaking;
	GroupStatsMap_t m_mapGroupStats;
};

// Matchmaking job
class CGCJobMatchmaking : public GCSDK::CGCJob
{
public:
	CGCJobMatchmaking( GCSDK::CGCBase *pGC, CTFMatchmaker *pMatchmaker ) : GCSDK::CGCJob( pGC ), m_pMatchmaker( pMatchmaker ) { }
	virtual bool BYieldingRunGCJob() { m_pMatchmaker->YldRunMatchmaking(); return true; }
private:
	CTFMatchmaker *m_pMatchmaker;
};

#endif
