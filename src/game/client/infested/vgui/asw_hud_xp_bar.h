#ifndef _INCLUDED_ASW_XP_BAR_H
#define _INCLUDED_ASW_XP_BAR_H
#ifdef _WIN32
#pragma once
#endif

#include "asw_hudelement.h"
#include "vgui_BasePanel.h"
#include <vgui_controls/Panel.h>
#include <vgui_controls/AnimationController.h>

namespace vgui
{
	class Label;
	class ImagePanel;
};

class C_ASW_Marine_Resource;
class CASWHudPortraits;
class CASW_HUD_Health_Cross;
class ClassIcon;
class CASW_Portrait_Model_Panel;
struct floating_number_params_t;

extern ConVar asw_draw_hud;

// a particular marine portrait on the hud
class ASWHudXPBar : public CASW_HudElement, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( ASWHudXPBar, vgui::Panel );
public:
	ASWHudXPBar( const char *pElementName );

	virtual void OnThink();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void PerformLayout();
	void LayoutXPBars();

	void ShowMessage( const char *pchMessage, const floating_number_params_t &params );
	vgui::HFont GetLargeFont( void ) { return m_fontLargeFloatingText; }
	
private:

	vgui::HFont m_fontLargeFloatingText;

	vgui::ImagePanel *m_pXPBarBackground;
	vgui::ImagePanel *m_pXPBarCurrent;		// yellow part of XP bar - shows total current XP
	vgui::ImagePanel *m_pXPBar;				// grey part of XP bar - draws on top and shows slightly lagged XP value (so the yellow portion left visible shows recently picked up XP)
	vgui::Label *m_pXPLabel;
	vgui::Label *m_pXPAddLabel;
	float m_flPreviousXPInterp;
	float m_flBarInterp;
	int m_nLevelUpValue;
};

#endif // _INCLUDED_ASW_XP_BAR_H