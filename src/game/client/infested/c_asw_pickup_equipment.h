#ifndef _DEFINED_C_ASW_PICKUP_EQUIPMENT_H
#define _DEFINED_C_ASW_PICKUP_EQUIPMENT_H

#include "c_asw_pickup_weapon.h"

class C_ASW_Pickup_Weapon_Medkit : public C_ASW_Pickup_Weapon
{
public:
	DECLARE_CLASS( C_ASW_Pickup_Weapon_Medkit, C_ASW_Pickup_Weapon );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeMedkit; }
	virtual const char* GetWeaponClass() { return "asw_weapon_medkit"; }
	C_ASW_Pickup_Weapon_Medkit();
};

class C_ASW_Pickup_Weapon_Sentry : public C_ASW_Pickup_Weapon
{
public:
	DECLARE_CLASS( C_ASW_Pickup_Weapon_Sentry, C_ASW_Pickup_Weapon );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeSentryCase; }
	virtual const char* GetWeaponClass() { return "asw_weapon_sentry"; }
	C_ASW_Pickup_Weapon_Sentry();
};

class C_ASW_Pickup_Weapon_Ammo_Bag : public C_ASW_Pickup_Weapon
{
public:
	DECLARE_CLASS( C_ASW_Pickup_Weapon_Ammo_Bag, C_ASW_Pickup_Weapon );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeAmmoBag; }
	virtual const char* GetWeaponClass() { return "asw_weapon_ammo_bag"; }
	C_ASW_Pickup_Weapon_Ammo_Bag();
};

class C_ASW_Pickup_Weapon_Medical_Satchel : public C_ASW_Pickup_Weapon
{
public:
	DECLARE_CLASS( C_ASW_Pickup_Weapon_Medical_Satchel, C_ASW_Pickup_Weapon );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeMedSatchel; }
	virtual const char* GetWeaponClass() { return "asw_weapon_medical_satchel"; }
	C_ASW_Pickup_Weapon_Medical_Satchel();
};

class C_ASW_Pickup_Weapon_Stim : public C_ASW_Pickup_Weapon
{
public:
	DECLARE_CLASS( C_ASW_Pickup_Weapon_Stim, C_ASW_Pickup_Weapon );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeStimPack; }
	virtual const char* GetWeaponClass() { return "asw_weapon_stim"; }
	C_ASW_Pickup_Weapon_Stim();
};

class C_ASW_Pickup_Weapon_Flares : public C_ASW_Pickup_Weapon
{
public:
	DECLARE_CLASS( C_ASW_Pickup_Weapon_Flares, C_ASW_Pickup_Weapon );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeFlares; }
	virtual const char* GetWeaponClass() { return "asw_weapon_flares"; }
	C_ASW_Pickup_Weapon_Flares();
};

class C_ASW_Pickup_Weapon_Mines : public C_ASW_Pickup_Weapon
{
public:
	DECLARE_CLASS( C_ASW_Pickup_Weapon_Mines, C_ASW_Pickup_Weapon );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeMines; }
	virtual const char* GetWeaponClass() { return "asw_weapon_mines"; }
	C_ASW_Pickup_Weapon_Mines();
};

class C_ASW_Pickup_Weapon_Flashlight : public C_ASW_Pickup_Weapon
{
public:
	DECLARE_CLASS( C_ASW_Pickup_Weapon_Flashlight, C_ASW_Pickup_Weapon );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeFlashlight; }
	virtual const char* GetWeaponClass() { return "asw_weapon_flashlight"; }
	C_ASW_Pickup_Weapon_Flashlight();
};

class C_ASW_Pickup_Weapon_Welder : public C_ASW_Pickup_Weapon
{
public:
	DECLARE_CLASS( C_ASW_Pickup_Weapon_Welder, C_ASW_Pickup_Weapon );
	DECLARE_CLIENTCLASS();

	virtual int GetUseIconTextureID() { BaseClass::GetUseIconTextureID(); return s_nUseIconTakeWelder; }
	virtual const char* GetWeaponClass() { return "asw_weapon_welder"; }
	C_ASW_Pickup_Weapon_Welder();
};

#endif /* _DEFINED_C_ASW_PICKUP_EQUIPMENT_H */