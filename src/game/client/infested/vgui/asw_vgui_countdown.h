#ifndef _INCLUDED_ASW_VGUI_COUNTDOWN_H
#define _INCLUDED_ASW_VGUI_COUNTDOWN_H
#ifdef _WIN32
#pragma once
#endif


#include <vgui_controls/EditablePanel.h>
#include "vgui/IScheme.h"
#include "hudelement.h"
#include "c_asw_objective.h"

// This panel shows the countdown timer for a currently active asw_objective_countdown

namespace vgui
{
	class Label;
};

// this clumsy construct is just a temporary hack so I can recycle the CASW_VGUI_Countdown_Panel
// for the escape timer. Of course the escape timer should get its own panel class eventually.
class C_ASW_Objective_WithCountdownPanel : public C_ASW_Objective
{
public:
	virtual float GetCountdownFinishTime() = 0;
};

class CASW_VGUI_Countdown_Panel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CASW_VGUI_Countdown_Panel, vgui::EditablePanel );
public:
	CASW_VGUI_Countdown_Panel( vgui::Panel *pParent, const char *pElementName, C_ASW_Objective_WithCountdownPanel *pCountdownObjective );
	
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnThink();							// called every frame before painting, but only if panel is visible
	void SlideOut( float flDelay );
	void ShowCountdown( bool bShow );
	
	vgui::Label *m_pCountdownLabel;
	vgui::Label *m_pCountdownGlowLabel;
	vgui::Label *m_pWarningGlowLabel;
	vgui::Label *m_pWarningLabel;

	vgui::Label *m_pDetonationGlowLabel;
	vgui::Label *m_pDetonationLabel;
	vgui::Panel *m_pBackgroundPanel;

	bool m_bPlayed60, m_bPlayed30, m_bPlayed10;
	bool m_bCheckedInitialTime;
	int m_iTimeLeft;
	CHandle<C_ASW_Objective_WithCountdownPanel> m_hCountdownObjective;
	bool m_bShown;
};

#endif /* _INCLUDED_ASW_VGUI_COUNTDOWN_H */