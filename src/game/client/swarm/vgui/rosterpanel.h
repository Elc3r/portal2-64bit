#ifndef _INCLUDED_ROSTER_PANEL_H
#define _INCLUDED_ROSTER_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui_controls/Label.h>
#include "vgui_controls\PanelListPanel.h"
#include "WrappedLabel.h"

class C_ASW_Player;
class SelectedMarineListPanel;
class RosterDetailsPanel;
class SkillAnimPanel;
class ExperienceBar;

// shows available marines and their details

class RosterPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( RosterPanel, vgui::Panel );
public:
	RosterPanel(vgui::Panel *parent, const char *name);
	virtual ~RosterPanel();

	virtual void OnThink();							// called every frame before painting, but only if panel is visible
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	void SetASWPlayer(C_ASW_Player* p);	
	virtual void PerformLayout();
	
	vgui::PanelListPanel *m_ListPanel;
	vgui::Label *m_ListHeader;
	SelectedMarineListPanel *m_MarineListPanel;
	RosterDetailsPanel *m_RosterDetailsPanel;
	SkillAnimPanel *m_pSkillAnim;
	vgui::Label *m_pClassLabel[4];
	ExperienceBar *m_pExperienceBar;

	float m_fNextPlaySoundTime;
	float m_fPlayViewSoundTime;

private:
	C_ASW_Player* aswplayer;
	bool m_bSelectedInitial;
	int m_iClassHeader;
};

#endif // _INCLUDED_ROSTER_PANEL_H
