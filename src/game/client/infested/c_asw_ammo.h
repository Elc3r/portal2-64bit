#ifndef _DEFINED_C_ASW_AMMO_H
#define _DEFINED_C_ASW_AMMO_H
#ifdef _WIN32
#pragma once
#endif


#include "asw_ammo_shared.h"
#include "c_asw_weapon.h"
#include "asw_marine_shared.h"


class C_ASW_Ammo : public C_ASW_Weapon
{
public:	
	DECLARE_CLASS( C_ASW_Ammo, C_ASW_Weapon );
	DECLARE_CLIENTCLASS();
	
	C_ASW_Ammo();

	virtual void Spawn( void );

	virtual bool AllowedToPickup(C_ASW_Marine *pMarine);	
	virtual int GetUseIconTextureID();
	
	virtual bool IsOffensiveWeapon() { return false; }
	virtual bool ASWCanBeSelected() { return false; }

	bool CanGiveClipToWeapon(C_ASW_Weapon *pWeapon);

	virtual int GetClipCount() { return m_iClipCount; }
	virtual int GetMaxClipCount() { return m_iMaxClipCount; }
	virtual int GetAmmoType() { return m_iAmmoIndex; }

	virtual bool ShouldShowUseBrackets( void );
	virtual bool CanTouchToPickup()	{ return true; }

	CNetworkVar(int, m_iClipCount);
	CNetworkVar(int, m_iMaxClipCount);

	char m_szUseIconText[32];
	char m_szAmmoFullText[32];
	char m_szNoGunText[32];
	char m_szIconTexture[64];
	int m_iAmmoIndex;
	float m_flAmmoGlow;
};

class C_ASW_Ammo_Rifle : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Rifle, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	C_ASW_Ammo_Rifle();
};

class C_ASW_Ammo_Autogun : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Autogun, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	C_ASW_Ammo_Autogun();
};

class C_ASW_Ammo_Shotgun : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Shotgun, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	C_ASW_Ammo_Shotgun();
};

class C_ASW_Ammo_Fuel : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Fuel, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	C_ASW_Ammo_Fuel();
};

class C_ASW_Ammo_Pistol : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Pistol, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	C_ASW_Ammo_Pistol();
};

class C_ASW_Ammo_Railgun : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Railgun, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	C_ASW_Ammo_Railgun();
};

class C_ASW_Ammo_PDW : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_PDW, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	C_ASW_Ammo_PDW();
};

class C_ASW_Ammo_Explosive : public C_ASW_Ammo
{
public:
	DECLARE_CLASS( C_ASW_Ammo_Explosive, C_ASW_Ammo );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

	C_ASW_Ammo_Explosive();
};

#endif /* _DEFINED_C_ASW_AMMO_H */