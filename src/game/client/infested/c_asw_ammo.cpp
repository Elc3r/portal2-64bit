#include "cbase.h"
#include <vgui/ISurface.h>
#include <vgui_controls/Panel.h>
#include "c_asw_ammo.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "attribute_manager.h"
#include "asw_persistent_items.h"
#include "asw_gamerules.h"
#include "ammodef.h"
#include "functionproxy.h"
#include "imaterialproxydict.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

/*	LoadUseIconTexture("vgui/swarm/UseIcons/UseIconTakeRifleAmmo", s_nUseIconTake);
LoadUseIconTexture("vgui/swarm/UseIcons/UseIconTakeRifleAmmo", s_nUseIconTakeRifleAmmo);
LoadUseIconTexture("vgui/swarm/UseIcons/UseIconTakeAutogunAmmo", s_nUseIconTakeAutogunAmmo);
LoadUseIconTexture("vgui/swarm/UseIcons/UseIconTakeShotgunAmmo", s_nUseIconTakeShotgunAmmo);
LoadUseIconTexture("vgui/swarm/UseIcons/UseIconTakeVindicatorAmmo", s_nUseIconTakeVindicatorAmmo);
LoadUseIconTexture("vgui/swarm/UseIcons/UseIconTakeFlamerAmmo", s_nUseIconTakeFlamerAmmo);
LoadUseIconTexture("vgui/swarm/UseIcons/UseIconTakePistolAmmo", s_nUseIconTakePistolAmmo);
LoadUseIconTexture("vgui/swarm/UseIcons/UseIconTakeMiningLaserAmmo", s_nUseIconTakeMiningLaserAmmo);
LoadUseIconTexture("vgui/swarm/UseIcons/UseIconTakeRailgunAmmo", s_nUseIconTakeRailgunAmmo);
LoadUseIconTexture("vgui/swarm/UseIcons/UseIconTakePDWAmmo", s_nUseIconTakePDWAmmo);
*/

IMPLEMENT_NETWORKCLASS_ALIASED( ASW_Ammo, DT_ASW_Ammo )

BEGIN_NETWORK_TABLE( CASW_Ammo, DT_ASW_Ammo )
	RecvPropInt( RECVINFO( m_iClipCount ) ),
	RecvPropInt( RECVINFO( m_iMaxClipCount ) ),
END_NETWORK_TABLE()

C_ASW_Ammo::C_ASW_Ammo()
{
	m_flAmmoGlow = 0;
}

void C_ASW_Ammo::Spawn( void )
{
	BaseClass::Spawn( );

	// when the ammo spawns, check if this is ammo that can be used by a currently carried weapon for the local marine
	// if so, set the m_flAmmoGlow to 1 so it will flash
	C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();
	if ( !pMarine )
		return;

	for ( int i=GetStartInventoryEquipSlot() ; i <= GetEndInventoryEquipSlot(); i++ )
	{
		C_ASW_Weapon *pWeapon = pMarine->GetASWWeapon(i);
		if ( pWeapon && GetAmmoType() == pWeapon->GetPrimaryAmmoType() )
		{
			m_flAmmoGlow = 1.0f;
			break;
		}
	}
}

int C_ASW_Ammo::GetUseIconTextureID()
{
	if (m_nUseIconTextureID == -1)
	{
		m_nUseIconTextureID = vgui::surface()->CreateNewTextureID();
		//const char *szTexture = "vgui/swarm/UseIcons/UseIconTakeRifleAmmo";
		vgui::surface()->DrawSetTextureFile( m_nUseIconTextureID, m_szIconTexture, true, false);
	}

	return m_nUseIconTextureID;
}

bool C_ASW_Ammo::CanGiveClipToWeapon(C_ASW_Weapon *pWeapon)
{
	if (!pWeapon)
		return false;

	C_ASW_Marine *pMarine = dynamic_cast<C_ASW_Marine*>(pWeapon->GetOwner());
	if (!pMarine)
		return false;

	// grab the ammo type of the weapon
	int iAmmoType = pWeapon->GetPrimaryAmmoType();
	// check if we have that ammo here
	if ( iAmmoType != m_iAmmoIndex )
		return false;

	return true;
}

bool C_ASW_Ammo::ShouldShowUseBrackets( void )
{
	CAttributeContainer *pAttributeContainer = GetAttributeContainer();
	if ( !pAttributeContainer )
		return false;

	CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>( pAttributeContainer->GetItem() );
	if ( !pItem )
		return false;

	if ( pItem->IsQuestItem() )
		return true;

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer( 0 );
	if ( !pPlayer )
		return false;

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine )
		return false;

	// now check if we are carrying a weapon that uses this ammo
	bool bUseableAmmo = false;
	for ( int i=GetStartInventoryEquipSlot() ; i <= GetEndInventoryEquipSlot(); i++ )
	{
		C_ASW_Weapon *pWeapon = pMarine->GetASWWeapon(i);
		if ( pWeapon && m_iAmmoIndex == pWeapon->GetPrimaryAmmoType() )
		{
			bUseableAmmo = true;
			break;
		}
	}

	return bUseableAmmo;
}

//-----------------------------------------------------------------------------
// Material proxy for ammo glow
//-----------------------------------------------------------------------------

// sinePeriod: time that it takes to go through whole sine wave in seconds (default: 1.0f)
// sineMax : the max value for the sine wave (default: 1.0f )
// sineMin: the min value for the sine wave  (default: 0.0f )
class CASW_Ammo_Glow_Proxy : public CResultProxy
{
public:
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );

private:
	CFloatInput m_SinePeriod;
	CFloatInput m_SineMax;
	CFloatInput m_SineMin;
};

bool CASW_Ammo_Glow_Proxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	if (!m_SinePeriod.Init( pMaterial, pKeyValues, "sinePeriod", 1.0f ))
		return false;
	if (!m_SineMax.Init( pMaterial, pKeyValues, "sineMax", 1.0f ))
		return false;
	if (!m_SineMin.Init( pMaterial, pKeyValues, "sineMin", 0.0f ))
		return false;

	return true;
}

void CASW_Ammo_Glow_Proxy::OnBind( void *pC_BaseEntity )
{
	Assert( m_pResult );

	C_ASW_Ammo *pAmmo = static_cast<C_ASW_Ammo*>( BindArgToEntity( pC_BaseEntity ) );

	float flValue;
	float flSineMax = m_SineMax.GetFloat();
	float flSineMin = m_SineMin.GetFloat();
	float flSinePeriod = m_SinePeriod.GetFloat();
	if (flSinePeriod == 0)
		flSinePeriod = 1;

	// get a value in [0,1]
	flValue = ( sin( 2.0f * M_PI * gpGlobals->curtime / flSinePeriod ) * 0.5f ) + 0.5f;
	// get a value in [min,max]	
	flValue = ( flSineMax - flSineMin ) * flValue + flSineMin;	

	flValue *= pAmmo->m_flAmmoGlow;

	SetFloatResult( flValue );
}

EXPOSE_MATERIAL_PROXY( CASW_Ammo_Glow_Proxy, AmmoGlowSine );

//------------
// Rifle Ammo
//------------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Ammo_Rifle, DT_ASW_Ammo_Rifle, CASW_Ammo_Rifle )
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Ammo_Rifle )	
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( asw_ammo_rifle, C_ASW_Ammo_Rifle );

C_ASW_Ammo_Rifle::C_ASW_Ammo_Rifle()
{	
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_rifle_ammo");
	Q_snprintf(m_szNoGunText, sizeof(m_szNoGunText), "#asw_requires_rifle");
	Q_snprintf(m_szAmmoFullText, sizeof(m_szAmmoFullText), "#asw_rifle_ammo_full");	
	m_iAmmoIndex = GetAmmoDef()->Index("ASW_R");
	Q_snprintf(m_szIconTexture, sizeof(m_szIconTexture), "vgui/swarm/UseIcons/UseIconTakeRifleAmmo");
}

//------------
// Autogun Ammo
//------------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Ammo_Autogun, DT_ASW_Ammo_Autogun, CASW_Ammo_Autogun )
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Ammo_Autogun )	
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( asw_ammo_autogun, C_ASW_Ammo_Autogun );

C_ASW_Ammo_Autogun::C_ASW_Ammo_Autogun()
{	
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_autogun_ammo");
	Q_snprintf(m_szNoGunText, sizeof(m_szNoGunText), "#asw_requires_autogun");
	Q_snprintf(m_szAmmoFullText, sizeof(m_szAmmoFullText), "#asw_autogun_ammo_full");	
	m_iAmmoIndex = GetAmmoDef()->Index("ASW_AG");
	Q_snprintf(m_szIconTexture, sizeof(m_szIconTexture), "vgui/swarm/UseIcons/UseIconTakeAutogunAmmo");
}

//------------
// Shotgun Ammo
//------------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Ammo_Shotgun, DT_ASW_Ammo_Shotgun, CASW_Ammo_Shotgun )
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Ammo_Shotgun )	
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( asw_ammo_shotgun, C_ASW_Ammo_Shotgun );

C_ASW_Ammo_Shotgun::C_ASW_Ammo_Shotgun()
{	
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_shotgun_ammo");
	Q_snprintf(m_szNoGunText, sizeof(m_szNoGunText), "#asw_requires_shotgun");
	Q_snprintf(m_szAmmoFullText, sizeof(m_szAmmoFullText), "#asw_shotgun_ammo_full");
	m_iAmmoIndex = GetAmmoDef()->Index("ASW_SG");
	Q_snprintf(m_szIconTexture, sizeof(m_szIconTexture), "vgui/swarm/UseIcons/UseIconTakeShotgunAmmo");
}

//------------
// Fuel Ammo (flamer/chainsaw/fire ext)
//------------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Ammo_Fuel, DT_ASW_Ammo_Fuel, CASW_Ammo_Fuel )
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Ammo_Fuel )	
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( asw_ammo_fuel, C_ASW_Ammo_Fuel );

C_ASW_Ammo_Fuel::C_ASW_Ammo_Fuel()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_fuel_ammo");
	Q_snprintf(m_szNoGunText, sizeof(m_szNoGunText), "#asw_requires_flamer");
	Q_snprintf(m_szAmmoFullText, sizeof(m_szAmmoFullText), "#asw_fuel_ammo_full");	
	m_iAmmoIndex = GetAmmoDef()->Index("ASW_F");
	Q_snprintf(m_szIconTexture, sizeof(m_szIconTexture), "vgui/swarm/UseIcons/UseIconTakeFlamerAmmo");
}

//------------
// Pistol Ammo
//------------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Ammo_Pistol, DT_ASW_Ammo_Pistol, CASW_Ammo_Pistol )
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Ammo_Pistol )	
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( asw_ammo_pistol, C_ASW_Ammo_Pistol );

C_ASW_Ammo_Pistol::C_ASW_Ammo_Pistol()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_pistol_ammo");
	Q_snprintf(m_szNoGunText, sizeof(m_szNoGunText), "#asw_requires_pistol");
	Q_snprintf(m_szAmmoFullText, sizeof(m_szAmmoFullText), "#asw_pistol_ammo_full");	
	m_iAmmoIndex = GetAmmoDef()->Index("ASW_P");
	Q_snprintf(m_szIconTexture, sizeof(m_szIconTexture), "vgui/swarm/UseIcons/UseIconTakePistolAmmo");
}
//------------
// Railgun Ammo
//------------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Ammo_Railgun, DT_ASW_Ammo_Railgun, CASW_Ammo_Railgun )
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Ammo_Railgun )	
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( asw_ammo_railgun, C_ASW_Ammo_Railgun );

C_ASW_Ammo_Railgun::C_ASW_Ammo_Railgun()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_railgun_ammo");
	Q_snprintf(m_szNoGunText, sizeof(m_szNoGunText), "#asw_requires_railgun");
	Q_snprintf(m_szAmmoFullText, sizeof(m_szAmmoFullText), "#asw_railgun_ammo_full");	
	m_iAmmoIndex = GetAmmoDef()->Index("ASW_RG");
	Q_snprintf(m_szIconTexture, sizeof(m_szIconTexture), "vgui/swarm/UseIcons/UseIconTakeRailgunAmmo");
}

//------------
// PDW Ammo
//------------
/*
IMPLEMENT_CLIENTCLASS_DT( C_ASW_Ammo_PDW, DT_ASW_Ammo_PDW, CASW_Ammo_PDW )
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Ammo_PDW )	
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( asw_ammo_pdw, C_ASW_Ammo_PDW );

C_ASW_Ammo_PDW::C_ASW_Ammo_PDW()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_pdw_ammo");
	Q_snprintf(m_szNoGunText, sizeof(m_szNoGunText), "#asw_requires_pdw");
	Q_snprintf(m_szAmmoFullText, sizeof(m_szAmmoFullText), "#asw_pdw_ammo_full");	
	m_iAmmoIndex = GetAmmoDef()->Index("ASW_PDW");
	Q_snprintf(m_szIconTexture, sizeof(m_szIconTexture), "vgui/swarm/UseIcons/UseIconTakePDWAmmo");
}
*/
//------------
// Explosive Ammo
//------------

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Ammo_Explosive, DT_ASW_Ammo_Explosive, CASW_Ammo_Explosive )
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Ammo_Explosive )	
END_PREDICTION_DATA()

LINK_ENTITY_TO_CLASS( asw_ammo_explosive, C_ASW_Ammo_Explosive );

C_ASW_Ammo_Explosive::C_ASW_Ammo_Explosive()
{
	Q_snprintf(m_szUseIconText, sizeof(m_szUseIconText), "#asw_take_explosive_ammo");
	Q_snprintf(m_szNoGunText, sizeof(m_szNoGunText), "#asw_requires_explosive");
	Q_snprintf(m_szAmmoFullText, sizeof(m_szAmmoFullText), "#asw_explosive_ammo_full");	
	m_iAmmoIndex = GetAmmoDef()->Index("ASW_EXP");
	Q_snprintf(m_szIconTexture, sizeof(m_szIconTexture), "vgui/swarm/UseIcons/UseIconTakePDWAmmo");
}