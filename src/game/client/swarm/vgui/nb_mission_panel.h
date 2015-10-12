#ifndef _INCLUDED_NB_MISSION_PANEL_H
#define _INCLUDED_NB_MISSION_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/EditablePanel.h>

// == MANAGED_CLASS_DECLARATIONS_START: Do not edit by hand ==
class vgui::Label;
class vgui::ImagePanel;
class vgui::Button;
class CNB_Header_Footer;
// == MANAGED_CLASS_DECLARATIONS_END ==
class ObjectiveListBox;
class ObjectiveDetailsPanel;
class ObjectiveMap;
class ObjectiveIcons;

class CNB_Mission_Panel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CNB_Mission_Panel, vgui::EditablePanel );
public:
	CNB_Mission_Panel( vgui::Panel *parent, const char *name );
	virtual ~CNB_Mission_Panel();
	
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout();
	virtual void OnThink();
	virtual void OnCommand( const char *command );
	
	// == MANAGED_MEMBER_POINTERS_START: Do not edit by hand ==
	CNB_Header_Footer *m_pHeaderFooter;
	vgui::Label	*m_pObjectivesTitle;
	vgui::Label	*m_pRetriesLabel;
	vgui::Button	*m_pBackButton;
	// == MANAGED_MEMBER_POINTERS_END ==

	ObjectiveListBox* m_pObjectiveList;
	ObjectiveDetailsPanel* m_pObjectiveDetails;
	ObjectiveMap* m_pObjectiveMap;
	bool m_bSelectedFirstObjective;
};

#endif // _INCLUDED_NB_MISSION_PANEL_H





