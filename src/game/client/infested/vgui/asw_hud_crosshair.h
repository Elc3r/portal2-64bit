#ifndef _INCLUDED_ASW_HUD_CROSSHAIR_H
#define _INCLUDED_ASW_HUD_CROSSHAIR_H
#ifdef _WIN32
#pragma once
#endif

#include "asw_hudelement.h"
#include <vgui_controls/Panel.h>
#include "asw_circularprogressbar.h"

namespace vgui
{
	class IScheme;
};

#define ASW_MAX_TURRET_TARGETS 16

extern ConVar asw_draw_hud;

// shows the main crosshair, pen crosshair when over the minimap and various brackets when using a remote turret
class CASWHudCrosshair : public CASW_HudElement, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASWHudCrosshair, vgui::Panel );
public:
	CASWHudCrosshair( const char *pElementName );

	virtual void	Paint();
	virtual void	OnThink();
	virtual void	ApplySchemeSettings( vgui::IScheme *scheme );
	virtual bool	ShouldDraw( void ) { return asw_draw_hud.GetBool() && CASW_HudElement::ShouldDraw(); }

	enum ShowHealthType
	{
		NO_HEALTH,
		SHOW_HEALTH,
		SHOW_HEALTH_LIT,
	};

	
	void			SetShowGiveAmmo( bool b, int iAmmoType ) { m_bShowGiveAmmo = b; m_iShowGiveAmmoType = iAmmoType; }
	void			SetShowGiveHealth( ShowHealthType ShowHealth ) { m_ShowGiveHealth = ShowHealth; }
	int				GetShowGiveAmmoType() { return m_iShowGiveAmmoType; }
					
private:
	const char * GetAmmoName( int iAmmoType );
	int m_iShowGiveAmmoType;

	void	PaintTurretTextures();
	void	PaintReloadProgressBar();
	float	RescaleProgessForArt( float flProgress = 1.0f );
	void	DrawAttachedIcon(int iTexture, float &x, float &y, const wchar_t *text = 0);	
	void	DrawDirectionalCrosshair( int x, int y, int iSize );

	QAngle				m_vecCrossHairOffsetAngle;

	// for showing attached icons
	bool				m_bShowGiveAmmo;
	ShowHealthType		m_ShowGiveHealth;
	bool				m_bIsReloading;
	bool				m_bIsReloadProgressVisible;

	bool				m_bIsCastingSuitAbility;

	// showing ability icons alongside the cursor
	char				m_szAbilityTexture[ 256 ];
	vgui::IImage *m_pImage;

	vgui::ASWCircularProgressBar *m_pAmmoProgress;
	vgui::ASWCircularProgressBar *m_pActiveReloadBar;

	// for fancy brackets that close in on possible targets while in turret view mode
	EHANDLE m_TurretTarget[ASW_MAX_TURRET_TARGETS];
	float m_fTurretTargetLock[ASW_MAX_TURRET_TARGETS];

	// materials
	CPanelAnimationVarAliasType( int, m_nCrosshairTexture, "CrosshairTexture", "vgui/hud/as_crosshair_01", "textureid" );
	CPanelAnimationVarAliasType( int, m_nCrosshairTexture2, "CrosshairTexture2", "vgui/hud/bigCrosshair3", "textureid" );
	CPanelAnimationVarAliasType( int, m_nDirectCrosshairTexture, "DirectCrosshairTexture", "vgui/hud/as_directional_crosshair_01", "textureid" );
	CPanelAnimationVarAliasType( int, m_nMinimapDrawCrosshairTexture, "DrawCrosshairTexture", "vgui/swarm/HUD/ASWDrawcrosshair", "textureid" );
	CPanelAnimationVarAliasType( int, m_nGiveAmmoTexture, "GiveAmmoTexture", "vgui/swarm/HUD/GiveAmmoCrosshair", "textureid" );
	CPanelAnimationVarAliasType( int, m_nGiveHealthTexture, "GiveHealthTexture", "vgui/swarm/HUD/healcursorOFF", "textureid" );
	CPanelAnimationVarAliasType( int, m_nGiveHealthLitTexture, "GiveHealthLitTexture", "vgui/swarm/HUD/healcursorON", "textureid" );
	CPanelAnimationVarAliasType( int, m_nHandGrabTexture, "HandGrabTexture", "vgui/swarm/HUD/pickup_icon", "textureid" );
	CPanelAnimationVarAliasType( int, m_nTurretTexture, "TurretTexture", "vgui/swarm/Computer/TurretOverlay3", "textureid" );
	CPanelAnimationVarAliasType( int, m_nTurretBorder, "TurretBorder", "vgui/swarm/Computer/TurretOverlayBorder", "textureid" );
	CPanelAnimationVarAliasType( int, m_nAbilityTargetTexture, "AbilityTargetTexture", "vgui/hud/as_directional_crosshair_target_cant", "textureid" );
	CPanelAnimationVarAliasType( int, m_nAbilityTargetTextureEnemy, "AbilityTargetTextureEnemy", "vgui/hud/as_directional_crosshair_target_enemy", "textureid" );
	CPanelAnimationVarAliasType( int, m_nAbilityTargetTextureFriend, "AbilityTargetTextureFriend", "vgui/hud/as_directional_crosshair_target_friend", "textureid" );

	CPanelAnimationVarAliasType( int, m_nLeftBracketTexture, "LeftBracket", "vgui/swarm/Computer/TurretLeftBracket", "textureid" );
	CPanelAnimationVarAliasType( int, m_nRightBracketTexture, "RightBracket", "vgui/swarm/Computer/TurretRightBracket", "textureid" );
	CPanelAnimationVarAliasType( int, m_nLowerBracketTexture, "LowerBracket", "vgui/swarm/Computer/TurretLowerBracket", "textureid" );
	CPanelAnimationVarAliasType( int, m_nTurretCrosshair, "TurretCrosshair", "vgui/swarm/Computer/TurretCrosshair", "textureid" );

	CPanelAnimationVarAliasType( int, m_nBlackBarTexture, "BlackBarTexture", "vgui/swarm/HUD/ASWHUDBlackBar", "textureid" );
	CPanelAnimationVar( vgui::HFont, m_hGiveAmmoFont, "GiveAmmoFont", "Default" );
};


// Enable/disable crosshair rendering.
extern ConVar crosshair;


#endif // _INCLUDED_ASW_HUD_CROSSHAIR_H
