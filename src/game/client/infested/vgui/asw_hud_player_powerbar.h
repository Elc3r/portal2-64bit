#ifndef _INCLUDED_ASW_PLAYER_POWERBAR_H
#define _INCLUDED_ASW_PLAYER_POWERBAR_H

#include "asw_hudelement.h"
#include "vgui_BasePanel.h"
#include <vgui_controls/Panel.h>
#include <vgui_controls/AnimationController.h>
#include "asw_hud_objective.h"
#include "asw_hud_minimap.h" // asw

namespace vgui
{
	class Label;
	class ImagePanel;
};

// This panel shows all the items in your persistent inventory for the current marine

class CASWPlayerPowerBar : public CASW_HudElement, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASWPlayerPowerBar, public vgui::Panel );
public:
	CASWPlayerPowerBar( const char *pElementName );

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void Paint();

	CPanelAnimationVarAliasType( int, m_nPowerBarFG, "PowerBarFG", "vgui/hud/PowerBar_fg", "textureid" );
	CPanelAnimationVarAliasType( int, m_nPowerBarMG, "PowerBarMG", "vgui/hud/PowerBar_mg", "textureid" );
	CPanelAnimationVarAliasType( int, m_nPowerBarGG, "PowerBarMG", "vgui/hud/PowerBar_gg", "textureid" );
	CPanelAnimationVarAliasType( int, m_nPowerBarBG, "PowerBarBG", "vgui/hud/PowerBar_bg", "textureid" );

	bool m_bLayoutInitialized;

	float m_flCurPowerPercent;
	float m_flPrevPowerPercent;
	float m_flLastPowerChangeTime;
	bool m_bFading;
private:

	CSoundPatch	*m_pChargeSound;
};

#endif // _INCLUDED_ASW_PLAYER_POWERBAR_H