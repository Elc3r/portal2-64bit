//====== Copyright © 1996-2006, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
//=============================================================================//
#ifndef C_ASW_GAMESTATS_H
#define C_ASW_GAMESTATS_H
#ifdef _WIN32
#pragma once
#endif

#include "GameStats.h"
#include "asw_gamestats_shared.h"


//=============================================================================
//
// Infested Game Stats Class (client side). This overrides exactly one function from the base object.
//
class C_ASWGameStats : public CBaseGameStats
{
public:

	// Constructor/Destructor.
	C_ASWGameStats( void );

	virtual bool ShouldSendDataOnLevelShutdown();
};

// not referenced anywhere; we gather no unique stats on client.
// extern C_ASWGameStats C_ASW_GameStats;

#endif // C_ASW_GAMESTATS_H
