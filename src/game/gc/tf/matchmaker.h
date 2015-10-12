//====== Copyright (C), Valve Corporation, All rights reserved. =======
//
// Purpose: base matchmaker. This code compiles both in the dota gc,
// and in a standalone analysis tool, so don't make GC specific calls from this code.
//			
//=============================================================================

#ifndef MATCHMAKER_H
#define MATCHMAKER_H
#ifdef _WIN32
#pragma once
#endif

#include "tier1/utlmap.h"
#include "tier1/utlvector.h"
#include "matchmaker_messages.pb.h"

#define MATCHFLAGS_MAXRANGE 1
#define MATCHFLAGS_MATCHWAIT 2
#define MATCHFLAGS_LIMITEDPARTYSIZE 4

#define MATCH_SIZE_MAX 10
#define RANK_MIN 0
#define RANK_MAX 8192

class CMatchmaker
{
public:
	CMatchmaker();
	virtual ~CMatchmaker();

	void SetMatchmakerInit( const CMatchmakerInit &init );
	const CMatchmakerInit &GetMatchmakerInit() { return m_init; }
	bool AdvanceIndex( bool bForward = true, bool bReset = false );
	bool FindMatch( int matchGroup, uint32 rtimeCurrent, int nMatchSize, int *pnPlayerCount, CMatchDescription *pMatchDescription );
	bool AddMatchParty( const CMatchParty *pMatchParty );
	bool RemoveMatchParty( uint64 nPartyID );
	CMatchParty *GetCurrentMatchParty();
	const CMatchParty *GetMatchParty( uint64 nPartyID );
	virtual void Log( const char *pszFmt, ... ) {}
	static int FindQuantileIndex( uint32 nRank, uint32 *pnQuantiles, uint32 nQuantiles );

private:
	typedef CUtlRBTree< CMatchParty *, uint32, bool(*)( const CMatchParty *, const CMatchParty * ) > MatchPartiesMap_t;
	typedef CUtlMap< uint64, MatchPartiesMap_t::IndexType_t, uint32 > PartyIDMap_t;

	void CalcRankRange( int matchGroup, uint32 rtimeCurrent, const CMatchParty *pMatchParty, uint32 *pnRankLow, uint32 *pnRankHigh, int nSecondsWaited = -1, int nMemberCount = -1, bool bHasLowPriority = false );
	bool IsOptimalMatch( const CMatchParty *pMatchParty1, const CMatchParty *pMatchParty2, float flSearchFraction );
	float GetRelativeDifference( int nVal1, int nVal2, int nBaseScale );
	bool IsMatch( int matchGroup, uint32 rtimeCurrent, const CMatchParty *pMatchPartyMatch, const CUtlVectorFixed< const CMatchParty *, MATCH_SIZE_MAX > &candidates );
	bool CanMatch( int matchGroup, const CMatchParty *pMatchParty );
	bool CalcBalancedTeams( CMatchDescription *pMatchDescription );
	bool InitMatchDescription( int matchGroup, const CUtlVectorFixed< const CMatchParty *, MATCH_SIZE_MAX > &candidates, uint64 nPartyID, CMatchDescription *pMatchDescription );

	PartyIDMap_t m_mapPartyIDs;
	MatchPartiesMap_t m_mapMatchParties;
	MatchPartiesMap_t::IndexType_t m_indexCurrent;
	CMatchmakerInit m_init;
	const uint32 *m_pnQuantileRankLowList;
	const uint32 *m_pnQuantileRankHighList;
	uint32 m_nQuantiles;
};
#endif
