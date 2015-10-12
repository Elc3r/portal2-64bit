//=========== Copyright (c), Valve Corporation, All rights reserved. ==========
//
//
//=============================================================================
#ifndef DOTA_GCJOB_MATCH_H
#define DOTA_GCJOB_MATCH_H
#ifdef _WIN32
#pragma once
#endif

class CEloTestPlayer;

#include "dota_gcjob_elo_test.h"

//=============================================================================
//
//  Handler for game server's signout message.
//  Stores match stats in the database and updates win/loss counts.
//
class CGCJobGameMatchSignOut : public CGCDOTAJob
{
public:
	CGCJobGameMatchSignOut( CGCDOTA *pGC ) : CGCDOTAJob( pGC )	{}
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );

private:
	bool BYieldingUpdateRecords( const CSteamID &serverSteamID, MsgGCGameMatchSignOut_t *pSignOutData );
	bool BYieldingModifyHeroStandings( GCSDK::CSQLAccess &sqlAccess, const CSteamID &steamIDPlayer, uint8 unHeroID, bool bWin );
	bool BYieldingModifyGameAccountClient( GCSDK::CSQLAccess &sqlAccess, const CSteamID &steamIDPlayer, bool bWin, int nEloChange );
	bool BYieldingStoreMatchHistory( bool bPrivateGame );

	CSteamID m_SteamGSID;
	uint32 m_unMatchID;
	MsgGCGameMatchSignOut_t m_SignOutData;
	bool m_bEloChange;
	CEloChangeResult m_EloChangeResult;
};

#endif // DOTA_GCJOB_MATCH_H