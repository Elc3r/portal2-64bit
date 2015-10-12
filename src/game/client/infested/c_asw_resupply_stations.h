//===== Copyright © 1996-2010, Valve Corporation, All rights reserved. ======//
//
// Purpose: To enhance shareholder value
//
//===========================================================================//
#ifndef _DEFINED_C_ASW_RESUPPLY_STATIONS_H
#define _DEFINED_C_ASW_RESUPPLY_STATIONS_H
#ifdef _WIN32
#pragma once
#endif

#include "c_props.h"
#include "iasw_client_usable_entity.h"


// a box that dispenses ammunition (or theoretically health, but that is unimplemented at this time)
class C_ASW_Marine_Resupply_Object : public C_DynamicProp, public IASW_Client_Usable_Entity
{
public:
	DECLARE_CLASS( C_ASW_Marine_Resupply_Object, C_DynamicProp );
	DECLARE_CLIENTCLASS();

	// C_ASW_Marine_Resupply_Object();
	// virtual void Spawn();

#pragma region IASW_Client_Usable_Entity
	virtual C_BaseEntity* GetEntity() { return this; }
	virtual bool IsUsable(C_BaseEntity *pUser);
	virtual bool GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser);
	virtual void CustomPaint(int ix, int iy, int alpha) {}
	virtual bool ShouldPaintBoxAround() { return true; }
	virtual bool NeedsLOSCheck() { return true; }
#pragma endregion // IASW_Client_Usable_Entity

protected:
	const char* GetUseIconText();
	virtual int GetUseIconTextureID();
	static void LoadUseIconTextures();

	static int s_nUseIconTake; 

private:
	static bool IsFullOfAmmo( const C_ASW_Marine *pMarine );
};

#endif _DEFINED_C_ASW_RESUPPLY_STATIONS_H