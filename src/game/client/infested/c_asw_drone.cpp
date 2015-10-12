#include "cbase.h"
#include "c_baseentity.h"
#include "c_asw_drone.h"
#include "c_asw_clientragdoll.h"
#include "asw_fx_shared.h"
#include "functionproxy.h"
#include "imaterialproxydict.h"
#include "engine/ivdebugoverlay.h"
#include "takedamageinfo.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Drone, DT_ASW_Drone, CASW_Drone)
END_RECV_TABLE()

extern ConVar asw_drone_weak_from_behind;
extern ConVar asw_aimtarget_radius_offset_drone;

C_ASW_Drone::C_ASW_Drone()
{
 
}


C_ASW_Drone::~C_ASW_Drone()
{
	
}

Vector C_ASW_Drone::GetLocalAutoTargetRadiusPos()
{
	Vector vecAimTargetPos = GetAbsOrigin();
	vecAimTargetPos.z += asw_aimtarget_radius_offset_drone.GetInt();
	return vecAimTargetPos;
}

// hardcoded 55 to match with the gun offset in the marine's autoaim
//  this is to generally keep the marine's gun horizontal, so guns like the shotgun can more easily hit multiple enemies in one shot
const Vector& C_ASW_Drone::GetAimTargetPos(const Vector &vecFiringSrc, bool bWeaponPrefersFlatAiming)
{ 
	static Vector aim_pos;
	aim_pos = m_vecLastRenderedPos - (WorldSpaceCenter() - GetAbsOrigin());	// last rendered stores our worldspacecenter, so convert to back origin
	if ( bWeaponPrefersFlatAiming && !IsModelScaleFractional() )
	{		
		aim_pos.z += 55 ;
	}
	else
	{
		aim_pos.z += 48 * GetModelScale();  // aims in the middle of the drone's upper body

		//if (vecFiringSrc.DistToSqr(aim_pos) < 2500)	// if we're really close to the marine, move our position up a bit, since his gun tip will be above our head and we don't want it tilting down too much
		//aim_pos.z += 4;
	}

	return aim_pos;
}