#ifndef _INCLUDED_ROSTER_MARINE_STATUS_PANEL_H
#define _INCLUDED_ROSTER_MARINE_STATUS_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>

#define ASW_MAX_STATUSES 3

enum ASW_MarineStatusType
{
	ASW_MST_NONE = 0,
	ASW_MST_RESERVED,
	ASW_MST_WOUNDED,
	ASW_MST_DEAD,
};

// this panel overlays icons describing a marine's status (wounded, reserved, dead)

class RosterMarineStatusPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( RosterMarineStatusPanel, vgui::Panel );
public:
	RosterMarineStatusPanel(vgui::Panel *parent, const char *name);
	virtual ~RosterMarineStatusPanel();
	
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnThink();
	virtual void PerformLayout();
	void SetSlotStatus(int i, ASW_MarineStatusType status);
	void SetTooltip(vgui::Panel *pPanel, const char *main, const char *subtext);

	vgui::Panel *m_pOutline[ASW_MAX_STATUSES];
	vgui::ImagePanel *m_pIcon[ASW_MAX_STATUSES];
	vgui::Label *m_pLabel[ASW_MAX_STATUSES];
	ASW_MarineStatusType m_Status[ASW_MAX_STATUSES];
};

#endif // _INCLUDED_ROSTER_MARINE_STATUS_PANEL_H