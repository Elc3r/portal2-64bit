#ifndef _INCLUDED_ROSTER_SKILL_TREE_PANEL_H
#define _INCLUDED_ROSTER_SKILL_TREE_PANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui_controls/Label.h>
#include "WrappedLabel.h"

class CASW_Marine_Profile;
class RosterSkillButton;
class ImageButton;

#define ASW_NUM_SKILL_BUTTONS 9

// this panel shows the skill icons and various nearby labels
// used on the roster during briefing

class RosterSkillTreePanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( RosterSkillTreePanel, vgui::Panel );
public:
	RosterSkillTreePanel(vgui::Panel *parent, const char *name);
	virtual ~RosterSkillTreePanel();
	vgui::Label* MakeSkillsLabel();

	virtual void OnThink();							// called every frame before painting, but only if panel is visible
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnCommand(char const* command);
	virtual void PerformLayout();
	
	void UpdateSparePointsLabel();
	void UpdateSkills(CASW_Marine_Profile* pProfile);
	bool CanUndo();	// can local player undo skill point spendings on this marine?

	vgui::Label *m_pClassLabel;
	vgui::Label *m_pPointsLabel;
	ImageButton *m_pUndoButton;	

	void ShowMiscDependancyArrow(bool bShow);
	vgui::ImagePanel *m_pMiscDependancyArrow;

	RosterSkillButton *m_pSkillButtons[ASW_NUM_SKILL_BUTTONS];

	CASW_Marine_Profile *m_pMarineProfile;
};

#endif // _INCLUDED_ROSTER_SKILL_TREE_PANEL_H
