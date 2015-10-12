#include "cbase.h"
#include "c_asw_pickup_weapon.h"
#include "asw_gamerules.h"
#include "c_asw_marine.h"
#include "c_asw_marine_resource.h"
#include "c_asw_weapon.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//--------------------
// Base weapon pickup
//--------------------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon, DT_ASW_Pickup_Weapon, CASW_Pickup_Weapon )
	RecvPropInt		(RECVINFO(m_iBulletsInGun)),
	RecvPropInt		(RECVINFO(m_iClips)),
	RecvPropInt		(RECVINFO(m_iSecondary)),
END_RECV_TABLE()

C_ASW_Pickup_Weapon::C_ASW_Pickup_Weapon()
{
	
}

bool C_ASW_Pickup_Weapon::GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser)
{
	if ( BaseClass::GetUseAction( action, pUser ) )
	{
		if ( action.bShowUseKey )
		{
			action.iInventorySlot = pUser->GetWeaponPositionForPickup(GetWeaponClass());
		}
		return true;
	}
	return false;
}


//---------
// Rifle
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_Rifle, DT_ASW_Pickup_Weapon_Rifle, CASW_Pickup_Weapon_Rifle )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_Rifle::C_ASW_Pickup_Weapon_Rifle()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_rifle");
}

//---------
// Prototype Rifle
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_PRifle, DT_ASW_Pickup_Weapon_PRifle, CASW_Pickup_Weapon_PRifle )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_PRifle::C_ASW_Pickup_Weapon_PRifle()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_prifle");
}

//---------
// Autogun
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_Autogun, DT_ASW_Pickup_Weapon_Autogun, CASW_Pickup_Weapon_Autogun )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_Autogun::C_ASW_Pickup_Weapon_Autogun()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_autogun");
}

//---------
// Shotgun
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_Shotgun, DT_ASW_Pickup_Weapon_Shotgun, CASW_Pickup_Weapon_Shotgun )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_Shotgun::C_ASW_Pickup_Weapon_Shotgun()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_shotgun");
}

//---------
// Assault Shotgun
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_Assault_Shotgun, DT_ASW_Pickup_Weapon_Assault_Shotgun, CASW_Pickup_Weapon_Assault_Shotgun )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_Assault_Shotgun::C_ASW_Pickup_Weapon_Assault_Shotgun()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_vindicator");
}

//---------
// Flamer
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_Flamer, DT_ASW_Pickup_Weapon_Flamer, CASW_Pickup_Weapon_Flamer )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_Flamer::C_ASW_Pickup_Weapon_Flamer()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_flamer");
}

//---------
// Railgun
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_Railgun, DT_ASW_Pickup_Weapon_Railgun, CASW_Pickup_Weapon_Railgun )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_Railgun::C_ASW_Pickup_Weapon_Railgun()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_railgun");
}

//---------
// Ricochet
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_Ricochet, DT_ASW_Pickup_Weapon_Ricochet, CASW_Pickup_Weapon_Ricochet )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_Ricochet::C_ASW_Pickup_Weapon_Ricochet()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "Take Ricochet");
}

//---------
// Flechette
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_Flechette, DT_ASW_Pickup_Weapon_Flechette, CASW_Pickup_Weapon_Flechette )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_Flechette::C_ASW_Pickup_Weapon_Flechette()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "Take Flechette Launcher");
}


//---------
// Fire Extinguisher
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_FireExtinguisher, DT_ASW_Pickup_Weapon_FireExtinguisher, CASW_Pickup_Weapon_FireExtinguisher )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_FireExtinguisher::C_ASW_Pickup_Weapon_FireExtinguisher()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_fire_ext");
}

//---------
// Pistol
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_Pistol, DT_ASW_Pickup_Weapon_Pistol, CASW_Pickup_Weapon_Pistol )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_Pistol::C_ASW_Pickup_Weapon_Pistol()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_pistol");
}


//---------
// Mining Laser
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_Mining_Laser, DT_ASW_Pickup_Weapon_Mining_Laser, CASW_Pickup_Weapon_Mining_Laser )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_Mining_Laser::C_ASW_Pickup_Weapon_Mining_Laser()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_mining_laser");
}


//---------
// Chainsaw
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_Chainsaw, DT_ASW_Pickup_Weapon_Chainsaw, CASW_Pickup_Weapon_Chainsaw )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_Chainsaw::C_ASW_Pickup_Weapon_Chainsaw()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_chainsaw");
}

//---------
// PDW
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_PDW, DT_ASW_Pickup_Weapon_PDW, CASW_Pickup_Weapon_PDW )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_PDW::C_ASW_Pickup_Weapon_PDW()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_pdw");
}

//---------
// Grenades
//---------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pickup_Weapon_Grenades, DT_ASW_Pickup_Weapon_Grenades, CASW_Pickup_Weapon_Grenades )
END_RECV_TABLE()

C_ASW_Pickup_Weapon_Grenades::C_ASW_Pickup_Weapon_Grenades()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_grenades");
}