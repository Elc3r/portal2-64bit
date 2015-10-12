#ifndef _DEFINED_C_ASW_PICKUP_H
#define _DEFINED_C_ASW_PICKUP_H

#include "iasw_client_usable_entity.h"
#include "glow_outline_effect.h"

class C_ASW_Pickup : public C_BaseAnimating, public IASW_Client_Usable_Entity
{
	DECLARE_CLASS( C_ASW_Pickup, C_BaseAnimating );
	DECLARE_CLIENTCLASS();
public:
	C_ASW_Pickup();	
	virtual void	OnDataChanged( DataUpdateType_t updateType );
	virtual void ClientThink();
	const char* GetUseIconText();
	virtual int GetUseIconTextureID();

	virtual C_BaseEntity* GetEntity() { return this; }
	virtual bool IsUsable(C_BaseEntity *pUser);
	virtual bool GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser);
	virtual void CustomPaint(int ix, int iy, int alpha) { }
	virtual bool ShouldPaintBoxAround() { return true; }
	virtual bool AllowedToPickup(C_ASW_Marine *pMarine) { return true; }
	virtual bool NeedsLOSCheck() { return true; }

protected:
	C_ASW_Pickup( const C_ASW_Pickup & ); // not defined, not accessible
	
	char m_szUseIconText[32];

	static void LoadUseIconTexture(const char* szTextureName, int &textureID);
	static void LoadUseIconTextures();

	static bool s_bLoadedUseIconTextures;
	static int s_nUseIconTake;
	static int s_nUseIconTakeRifleAmmo;
	static int s_nUseIconTakeAutogunAmmo;
	static int s_nUseIconTakeShotgunAmmo;
	static int s_nUseIconTakeVindicatorAmmo;
	static int s_nUseIconTakeFlamerAmmo;
	static int s_nUseIconTakePistolAmmo;
	static int s_nUseIconTakeMiningLaserAmmo;
	static int s_nUseIconTakeRailgunAmmo;
	static int s_nUseIconTakePDWAmmo;
	
	static int s_nUseIconTakeMedkit;
	static int s_nUseIconTakeSentryCase;
	static int s_nUseIconTakeAmmoBag;
	static int s_nUseIconTakeAmmoSatchel;
	static int s_nUseIconTakeMedSatchel;
	static int s_nUseIconTakeStimPack;
	static int s_nUseIconTakeFlares;
	static int s_nUseIconTakeMines;
	static int s_nUseIconTakeHornetBarrage;
	static int s_nUseIconTakeWelder;
	static int s_nUseIconTakeRifle;
	static int s_nUseIconTakePRifle;
	static int s_nUseIconTakeAutogun;
	static int s_nUseIconTakeShotgun;
	static int s_nUseIconTakeVindicator;
	static int s_nUseIconTakeFlamer;
	static int s_nUseIconTakeFireExt;
	static int s_nUseIconTakeFlashlight;
	static int s_nUseIconTakeGrenades;
	static int s_nUseIconTakeMiningLaser;
	static int s_nUseIconTakeRailgun;
	static int s_nUseIconTakePDW;
	static int s_nUseIconTakeChainsaw;
	static int s_nUseIconTakePistol;

	static int s_nUseIconTakePowerup_FireB;
	static int s_nUseIconTakePowerup_FreezeB;
	static int s_nUseIconTakePowerup_ExplodeB;
	static int s_nUseIconTakePowerup_ElectricB;
	static int s_nUseIconTakePowerup_ChemicalB;
	static int s_nUseIconTakePowerup_Speed;

	CGlowObject m_GlowObject;
};

#endif /* _DEFINED_C_ASW_PICKUP_H */