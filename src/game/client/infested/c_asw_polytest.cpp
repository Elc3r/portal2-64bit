//========= Copyright © 1996-2001, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================
#include "cbase.h"
#include "c_asw_polytest.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_PolyTest, DT_ASW_PolyTest, CASW_PolyTest)

END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_PolyTest )

END_PREDICTION_DATA()

C_ASW_PolyTest::C_ASW_PolyTest()
{
	Msg("Client poly test created\n");
}


C_ASW_PolyTest::~C_ASW_PolyTest()
{
	Msg("Client poly test destroyed\n");
}

bool C_ASW_PolyTest::ShouldDraw()			// we don't draw the player at all (only the npc's that he's remote controlling)
{
	return true;
	//return true;
}

int C_ASW_PolyTest::DrawModel( int flags, const RenderableInstance_t &instance )
{
	int d = BaseClass::DrawModel(flags, instance);

	return d;
}