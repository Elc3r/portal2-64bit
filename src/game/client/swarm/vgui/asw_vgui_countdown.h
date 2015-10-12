#ifndef _INCLUDED_ASW_VGUI_COUNTDOWN_H
#define _INCLUDED_ASW_VGUI_COUNTDOWN_H
#ifdef _WIN32
#pragma once
#endif


#include <vgui_controls/Frame.h>
#include <vgui/IScheme.h>
#include "vgui_controls\PanelListPanel.h"
#include "vgui/IScheme.h"
#include "hudelement.h"

// This panel shows the countdown timer for a currently active asw_objective_countdown

namespace vgui
{
	class Label;
};
class C_ASW_Objective_Countdown;

class CASW_VGUI_Countdown_Panel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASW_VGUI_Countdown_Panel, vgui::Panel );

	CASW_VGUI_Countdown_Panel( vgui::Panel *pParent, const char *pElementName, C_ASW_Objective_Countdown *pCountdownObjective );
	virtual ~CASW_VGUI_Countdown_Panel();
	
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnThink();							// called every frame before painting, but only if panel is visible
	virtual void PaintBackground();
	virtual void PerformLayout();
	virtual void Paint();
	
	vgui::Label *m_pCountdownLabel;
	vgui::Label *m_pCountdownGlowLabel;


	bool m_bPlayed60, m_bPlayed30, m_bPlayed10;
	bool m_bCheckedInitialTime;
	int m_iTimeLeft;
	CHandle<C_ASW_Objective_Countdown> m_hCountdownObjective;
};

#endif /* _INCLUDED_ASW_VGUI_COUNTDOWN_H */