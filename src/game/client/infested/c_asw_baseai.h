//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======//
//
// Purpose:	Alien Swarm Base AI
//
//=============================================================================//
#ifndef C_ASW_BASEAI_H
#define C_ASW_BASEAI_H
#ifdef _WIN32
#pragma once
#endif

#include "c_ai_basenpc.h"

//=============================================================================//
//
//
//
class C_ASW_BaseAI : public C_AI_BaseNPC
{

	DECLARE_CLASS( C_ASW_BaseAI, C_AI_BaseNPC );
	DECLARE_CLIENTCLASS();

public:

	// Constructor/Destructor.
	C_ASW_BaseAI();
	virtual ~C_ASW_BaseAI();

private:
};

#endif // ASW_BASEAI_H