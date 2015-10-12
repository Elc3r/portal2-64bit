//====== Copyright © 1996-2006, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "c_asw_gamestats.h"


C_ASWGameStats C_ASW_GameStats;

//-----------------------------------------------------------------------------
// Purpose: Constructor, overrides the preexisting game stats object.
// Input  :  - 
//-----------------------------------------------------------------------------
C_ASWGameStats::C_ASWGameStats()
{
	gamestats = this;
}

// should be identical to CASWGameStats::ShouldSendDataOnLevelShutdown()
bool C_ASWGameStats::ShouldSendDataOnLevelShutdown()
{
	// servers send data at every level change and clients don't.
	// however, because a local listen server stores its stats on the client,
	// store the client's stats when it's local to a server.
#ifdef GAME_DLL
	return true;
#elif defined(CLIENT_DLL)
	return engine->IsClientLocalToActiveServer();
#else
#error("This file is neither server nor client; WTF?")
#endif
}