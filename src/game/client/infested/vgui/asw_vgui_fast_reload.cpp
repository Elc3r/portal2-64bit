#include "cbase.h"
#include "asw_vgui_fast_reload.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "c_asw_weapon.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


CASW_VGUI_Fast_Reload::CASW_VGUI_Fast_Reload( vgui::Panel *pParent, const char *pElementName ) 
:	vgui::Panel( pParent, pElementName )
{	
	m_pBar = new vgui::Panel(this, "Bar");
	m_pFastSection = new vgui::Panel(this, "FastSection");
	m_pProgress = new vgui::Panel(this, "Progress");
}

CASW_VGUI_Fast_Reload::~CASW_VGUI_Fast_Reload()
{
	
}

void CASW_VGUI_Fast_Reload::PerformLayout()
{
	int w, t;
	GetSize(w, t);
	m_pBar->SetBounds(0, 0, w, t);

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (!pPlayer)
		return;

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if (pMarine && pMarine->GetActiveASWWeapon())
	{
		C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();
		if (pWeapon)
			PositionBars(pWeapon);
	}	
}

void CASW_VGUI_Fast_Reload::PositionBars(C_ASW_Weapon *pWeapon)
{
	if (!pWeapon)
		return;
	
	float fStart = pWeapon->m_fReloadStart;
	float fNext = pWeapon->m_flNextPrimaryAttack;
	float fTotalTime = fNext - fStart;
	if (fTotalTime <= 0)
		fTotalTime = 0.1f;
	
	float fProgress = (gpGlobals->curtime - fStart) / fTotalTime;

	int w, t;
	GetSize(w, t);

	
	float fFastStart = (pWeapon->m_fFastReloadStart - fStart) / fTotalTime;
	float fFastEnd = (pWeapon->m_fFastReloadEnd - fStart) / fTotalTime;

	m_pProgress->SetBounds(0, 0, w * fProgress, t);
	m_pFastSection->SetBounds(w * fFastStart, 0, w * (fFastEnd - fFastStart), t*0.5f);
}

void CASW_VGUI_Fast_Reload::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	m_pBar->SetPaintBackgroundType(2);
	m_pBar->SetPaintBackgroundEnabled(true);
	m_pBar->SetBgColor( Color(16,16,16,192) );

	m_pFastSection->SetPaintBackgroundType(0);
	m_pFastSection->SetPaintBackgroundEnabled(true);
	m_pFastSection->SetBgColor( Color(66,142,192,192) );

	m_pProgress->SetPaintBackgroundType(0);
	m_pProgress->SetPaintBackgroundEnabled(true);
	m_pProgress->SetBgColor( Color(255,255,255,128) );
	
	SetMouseInputEnabled(false);
}

void CASW_VGUI_Fast_Reload::OnThink()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (!pPlayer)
		return;

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	SetAlpha(0);
	if (pMarine && pMarine->GetActiveASWWeapon())
	{
		C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();
		if (pWeapon && pWeapon->IsReloading())
		{
			PositionBars(pWeapon);
			SetAlpha(255);
		}
	}	
}