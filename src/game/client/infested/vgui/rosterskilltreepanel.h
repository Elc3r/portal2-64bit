#ifndef _INCLUDED_ROSTER_SKILL_TREE_PANEL_H
#define _INCLUDED_ROSTER_SKILL_TREE_PANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/EditablePanel.h>
#include "asw_marine_skills.h"

namespace vgui
{
	class ImagePanel;
	class Label;
	class PropertySheet;
};
class CASW_Marine_Profile;
class RosterSkillButton;
class ImageButton;

// panel showing one tree
class SkillTreePage : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( SkillTreePage, vgui::Panel );
public:
	SkillTreePage( vgui::Panel *parent, const char *name, int iTree );
	virtual ~SkillTreePage();

	virtual void OnThink();							// called every frame before painting, but only if panel is visible
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnCommand(char const* command);
	virtual void PerformLayout();
	void UpdateSkills( CASW_Marine_Profile* pProfile );	
	virtual void Paint();

	RosterSkillButton *m_pSkillButtons[ ASW_MAX_SKILLS_PER_TREE ];
	CASW_Marine_Profile *m_pMarineProfile;
	int m_iTree;
	//CPanelAnimationVarAliasType( int, m_nSkillPointerTexture, "SkillPointerTexture", "vgui/swarm/HUD/MarinePointer", "textureid" );
	CPanelAnimationVarAliasType( int, m_nSkillPointerTexture, "SkillPointerTexture", "vgui/swarm/skillbuttons/selectarrowbigshadow", "textureid" );
};

// this panel shows all 3 skill trees (on tabs) and various nearby labels
// used during briefing

class RosterSkillTreePanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( RosterSkillTreePanel, vgui::EditablePanel );
public:
	RosterSkillTreePanel( vgui::Panel *parent, const char *name );
	virtual ~RosterSkillTreePanel();

	virtual void OnThink();							// called every frame before painting, but only if panel is visible
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnCommand( char const* command );
	virtual void PerformLayout();	
	
	void UpdateSparePointsLabel();
	void UpdateXPLabel();
	void UpdateSkills( CASW_Marine_Profile* pProfile );	

	vgui::Label *m_pPointsLabel;
	vgui::Label *m_pXPLabel;	
	SkillTreePage* m_pSkillPages[ ASW_SKILL_TREES_PER_CLASS ];
	vgui::PropertySheet* m_pPropertySheet;

	CASW_Marine_Profile *m_pMarineProfile;
};

#endif // _INCLUDED_ROSTER_SKILL_TREE_PANEL_H
