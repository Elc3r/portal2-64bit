//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: A big ole singleton to hold all sorts of portal2 leaderboard data on the GC
//
//=============================================================================

#ifndef PORTAL2_LEADERBOARD_MANAGER_H
#define PORTAL2_LEADERBOARD_MANAGER_H
#ifdef _WIN32
#pragma once
#endif

#include "utlstringmap.h"
#include "portal2_leaderboard_bucketizer.h"

class CGCPortal2LeaderboardManager
{
public:
	CGCPortal2LeaderboardManager();
	~CGCPortal2LeaderboardManager();

	bool OnInit();
	void OnUninit();
	bool OnMainLoopOncePerFrame( CLimitTimer &limitTimer );
	void Dump() const;

	// for CGCJobBucketizeLeaderboards
	void OnJobStart();
	void InitLeaderboards( KeyValues *pKVLeaderboards );
	void YieldingBucketizeLeaderboards();
	void OnJobFinish();

	CLeaderboardBucketizer *GetBucketizedLeaderboard( const char* pLeaderboardName );
private:
	void ClearLeaderboardData();
	void ClearLeaderboardData( uint8 i );
	uint8 m_unActiveLeaderboards;
	CUtlStringMap< CLeaderboardBucketizer* > m_leaderboardsByName[2];
	CUtlVector< CLeaderboardBucketizer > m_leaderboards[2];

	RTime32 m_rtLastUpdate;
	RTime32 m_rtJobFinish;
};

extern CGCPortal2LeaderboardManager *GPortal2LeaderboardManager();

#endif // PORTAL2_LEADERBOARD_MANAGER_H
