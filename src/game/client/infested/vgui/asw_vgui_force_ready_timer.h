#ifndef _INCLUDED_ASW_VGUI_FORCE_READY_H
#define _INCLUDED_ASW_VGUI_FORCE_READY_H
#ifdef _WIN32
#pragma once
#endif


#include <vgui_controls/EditablePanel.h>
#include "vgui/IScheme.h"
#include "hudelement.h"

// This panel shows the countdown timer for a currently active asw_objective_countdown

namespace vgui
{
	class Label;
};

class CASW_VGUI_Force_Ready_Timer : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CASW_VGUI_Force_Ready_Timer, vgui::EditablePanel );
public:
	CASW_VGUI_Force_Ready_Timer( vgui::Panel *pParent, const char *pElementName );
	
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnTick();							// called every frame before painting, but only if panel is visible
	virtual void OnCommand(const char* command);
	
	vgui::Label *m_pCountdownLabel;
	vgui::Label *m_pCountdownGlowLabel;

	vgui::Button *m_pNotReadyButton;

	vgui::Label *m_pDetonationGlowLabel;
	vgui::Label *m_pDetonationLabel;
	vgui::Panel *m_pBackgroundPanel;
	int m_iTimeLeft;
};

#endif /* _INCLUDED_ASW_VGUI_FORCE_READY_H */