#ifndef _INCLUDED_ASW_PLAYER_HEALTHBAR_H
#define _INCLUDED_ASW_PLAYER_HEALTHBAR_H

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

class CASWPlayerHealthBar : public CASW_HudElement, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASWPlayerHealthBar, public vgui::Panel );
public:
	CASWPlayerHealthBar( const char *pElementName );

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void Paint();

	CPanelAnimationVarAliasType( int, m_nHealthbarFG, "HealthBarFG", "vgui/hud/healthbar_fg", "textureid" );
	CPanelAnimationVarAliasType( int, m_nHealthbarMG, "HealthBarMG", "vgui/hud/healthbar_mg", "textureid" );
	CPanelAnimationVarAliasType( int, m_nHealthbarBG, "HealthBarBG", "vgui/hud/healthbar_bg", "textureid" );
	CPanelAnimationVarAliasType( int, m_nHealthbarCB, "HealthBarCB", "vgui/hud/healthbar_bg", "textureid" );

	//vgui::Label *m_pCurHealthLabel;
	//vgui::Label *m_pMaxHealthLabel;

	bool m_bLayoutInitialized;

	float m_flCurHealthPercent;
	float m_flPrevHealthPercent;
	float m_flLastHealthChangeTime;
	bool m_bFading;

private:
	CSoundPatch	*m_pChargeSound;
};

#endif // _INCLUDED_ASW_PLAYER_HEALTHBAR_H