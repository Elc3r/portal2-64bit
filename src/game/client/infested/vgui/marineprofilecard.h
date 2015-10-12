#ifndef _INCLUDED_MARINE_PROFILE_CARD_H
#define _INCLUDED_MARINE_PROFILE_CARD_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/EditablePanel.h>

namespace vgui
{
	class ImagePanel;
	class Label;
};
class ImageButton;
class CASW_Marine_Profile;
class CASW_Portrait_Model_Panel;
class ClassIcon;

// Shows details about a particular marine profile (identity card style)

class MarineProfileCard : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( MarineProfileCard, vgui::EditablePanel );
public:
	MarineProfileCard( vgui::Panel *parent, const char *name, bool bSmall );
	virtual ~MarineProfileCard();

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnCommand(const char* command);

	void SetMarineProfile( CASW_Marine_Profile *pMarineProfile );
	CASW_Marine_Profile* GetMarineProfile() { return m_pMarineProfile; }

private:
	CASW_Marine_Profile *m_pMarineProfile;

	vgui::Label *m_pNameLabel;
	vgui::Label *m_pClassLabel;
	vgui::Label *m_pSkillPointsLabel;
	CASW_Portrait_Model_Panel *m_pFaceModelPanel;
	ImageButton* m_pTerminateButton;
	ClassIcon *m_pClassIcon;

	bool m_bSmall;
};

#endif // _INCLUDED_MARINE_PROFILE_CARD_H