#include "cbase.h"
#include "c_asw_resupply_stations.h"
#include "c_asw_marine.h"
#include "asw_shareddefs.h"
#include "asw_gamerules.h"
#include "asw_util_shared.h"
#include "ammodef.h"
#include "c_asw_pickup.h"
#include "c_asw_weapon.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Marine_Resupply_Object, DT_ASW_Marine_Resupply_Object, CASW_Marine_Resupply_Object )
END_RECV_TABLE()


int C_ASW_Marine_Resupply_Object::s_nUseIconTake = -1; 

bool C_ASW_Marine_Resupply_Object::IsUsable( C_BaseEntity *pUser )
{
	return ( pUser && 
			 pUser->GetAbsOrigin().DistToSqr(GetAbsOrigin()) < (ASW_MARINE_USE_RADIUS*ASW_MARINE_USE_RADIUS) &&	// near enough?
			 !IsFullOfAmmo( assert_cast<C_ASW_Marine *>(pUser) ) );
}


bool C_ASW_Marine_Resupply_Object::GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser)
{
	action.iUseIconTexture = GetUseIconTextureID();
	TryLocalize( GetUseIconText(), action.wszText, sizeof( action.wszText ) );
	action.UseTarget = this;
	action.fProgress = -1;
	action.iInventorySlot = -1;

	if (true) // can always pick up ammo ( if it usable at all )
	{
		action.UseIconRed = 255;
		action.UseIconGreen = 255;
		action.UseIconBlue = 255;
		action.bShowUseKey = true;	
	}
	else
	{
		action.UseIconRed = 255;
		action.UseIconGreen = 0;
		action.UseIconBlue = 0;
		action.TextRed = 164;
		action.TextGreen = 164;
		action.TextBlue = 164;
		action.bTextGlow = false;
		if (ASWGameRules())
			TryLocalize( ASWGameRules()->GetEquipDenialMessage(), action.wszText, sizeof( action.wszText ) );
		action.bShowUseKey = false;
	}

	return true;
}

int C_ASW_Marine_Resupply_Object::GetUseIconTextureID()
{
	static bool bLoadedUseTextures = false;
	if ( !bLoadedUseTextures )
	{
		// load in each of the textures used by pickups
		LoadUseIconTextures();	
		bLoadedUseTextures = true;
	}

	return s_nUseIconTake;
}

const char* C_ASW_Marine_Resupply_Object::GetUseIconText()
{
	return "#asw_take_ammo_bag";
}

void C_ASW_Marine_Resupply_Object::LoadUseIconTextures()
{
	C_ASW_Pickup::LoadUseIconTexture("vgui/swarm/UseIcons/UseIconTakeRifleAmmo", &s_nUseIconTake);
}

bool C_ASW_Marine_Resupply_Object::IsFullOfAmmo( const C_ASW_Marine *pMarine )
{
	for (int k=0;k<CASW_Marine::MAX_MARINE_CARRIED_WEAPONS;k++)
	{
		CASW_Weapon * RESTRICT pWeapon = pMarine->GetASWWeapon(k);
		if (!pWeapon)
			continue;

		const int nAmmoType = pWeapon->GetPrimaryAmmoType();
		if ( pWeapon->m_iClip1					< pWeapon->GetMaxClip1() ||
			pWeapon->m_iClip2					< pWeapon->GetMaxClip2() ||
			pMarine->GetAmmoCount( nAmmoType ) < GetAmmoDef()->MaxCarry( nAmmoType, pMarine ) 	)
			return false;
	}

	return true;
}