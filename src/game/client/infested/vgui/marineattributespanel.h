#ifndef _INCLUDED_MARINE_ATTRIBUTES_PANEL_H
#define _INCLUDED_MARINE_ATTRIBUTES_PANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/EditablePanel.h>

namespace vgui
{
	class Button;
	class ImagePanel;
	class Label;
};
class RosterDetailsPanel;
class BriefingPlayerList;
class SelectedMarineListPanel;
class RosterSkillTreePanel;
class CASW_Marine_Profile;
class CASW_Portrait_Model_Panel;

// this shows the generic attributes for your marine

class MarineAttributesPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( MarineAttributesPanel, vgui::EditablePanel );
public:
	MarineAttributesPanel( vgui::Panel *parent, const char *name );
	virtual ~MarineAttributesPanel();

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnCommand( const char *command );

private:
	void ConstructFullName( CASW_Marine_Profile *pProfile, char *pchBuffer, int iBufferSize );

	vgui::Label* m_pTitle;
	vgui::Button* m_pNextButton;
	vgui::Button* m_pBackButton;
	//RosterDetailsPanel* m_pRosterDetailsPanel;
	RosterSkillTreePanel* m_pRosterSkillTreePanel;
	CASW_Portrait_Model_Panel *m_pFaceModelPanel;
	BriefingPlayerList* m_pBriefingPlayerList;
	SelectedMarineListPanel* m_pSelectedMarineListPanel;
	vgui::Label* m_pMarineNameLabel;
	vgui::Label* m_pMarineRankLabel;
	vgui::Label* m_pMarineClassLabel;
	vgui::Label* m_pMarineBioLabel;

	vgui::Panel *m_pLocationBackground;
	vgui::Label *m_pLocationNameLabel;
	vgui::Label *m_pLocationDescriptionLabel;
};

#endif // _INCLUDED_MARINE_ATTRIBUTES_PANEL_H