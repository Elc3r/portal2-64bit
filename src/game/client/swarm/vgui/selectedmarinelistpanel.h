#ifndef SELECTEDMARINELISTPANEL_H
#define SELECTEDMARINELISTPANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui_controls/Label.h>
#include "vgui_controls/PanelListPanel.h"
#include "WrappedLabel.h"

class C_ASW_Player;
class SelectedMarinePanel;

// this panel shows the list of currently selected marines
// (used on the right side of the roster tab in briefing)

class SelectedMarineListPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( SelectedMarineListPanel, vgui::Panel );
public:
	SelectedMarineListPanel(vgui::Panel *parent, const char *name);
	virtual ~SelectedMarineListPanel();

	virtual void OnThink();							// called every frame before painting, but only if panel is visible
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	
	virtual void PerformLayout();
	bool StillNeedTech();

	void SetRosterPanel(RosterPanel* pRosterPanel) { m_pRosterPanel = pRosterPanel; }
	RosterPanel* m_pRosterPanel;
		
	vgui::Label *m_ListHeader;

	CUtlLinkedList<SelectedMarinePanel*, int>		m_MarinePanels;
	CUtlLinkedList<vgui::Label*, int>				m_PlayerLabels;
	CUtlLinkedList<vgui::Label*, int>				m_SpectatingLabels;

	void MakeNewLabel();
	void MakeNewMarinePanel();

	vgui::Label *m_pMarinesLeftLabel;
	vgui::Label *m_pTechReqLabel;
	vgui::HFont m_hSmallFont;
};

#endif // SELECTEDMARINELISTPANEL_H
