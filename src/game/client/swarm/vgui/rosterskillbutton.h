#ifndef _INCLUDED_ROSTER_SKILL_BUTTON_H
#define _INCLUDED_ROSTER_SKILL_BUTTON_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Button.h>

class CASW_Marine_Profile;

namespace vgui
{
	class ImagePanel;
};

// skill button used during briefing to show how many skill points a marine has in a particular skill
// can be clicked to upgrade skill

class RosterSkillButton : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( RosterSkillButton, vgui::Panel );
public:
	RosterSkillButton(vgui::Panel *parent, const char *panelName);
	virtual ~RosterSkillButton();
	virtual void OnMouseReleased(vgui::MouseCode code);
	void ApplySchemeSettings(vgui::IScheme *pScheme);	
	virtual void OnThink();							// called every frame before painting, but only if panel is visible	
	void SetMarineProfile(CASW_Marine_Profile* pProfile);
	virtual void PerformLayout();
	void SetButtonImage(const char *szImage);
	virtual void GetJoypadCursorBounds(int &x, int &y, int &wide, int &tall);

	void GetSkillTooltipSubtext( wchar_t *pwchBuff, int nBuffSizeInBytes );		// returns the skill description and point spending/maxed status
	const char * GetSkillTooltipSubtext_desc();	// returns just the skill description
	void GetSkillTooltipTitle( wchar_t *pwchBuff, int nBuffSizeInBytes );		// returns skill name and points
	const char * GetSkillTooltipTitle_name();	// returns just the basic skill name
	bool CanSpendPoint();
	int GetMaxSkillPoints();
	int GetNumSkillPoints();
	bool HasSpareSkillPoints();
	void DoSpendPointAnimation();

	int m_iMarineIndex;
	CASW_Marine_Profile* m_pMarineProfile;

	// label used to show how many points are in this skill
	vgui::Label *m_pHeader;
	//  image panel for the icon
	vgui::ImagePanel *m_pIcon;
	// a small plus that appears over buttons that can be skilled up
	vgui::ImagePanel *m_pPlusIcon;
	//  5 image panels, one for each possible 'dot'   //  what about 1 point skills?
	vgui::ImagePanel *m_pPoints[5];	

	int m_iMaxSkillPoints;

	void SetTooltip();
	bool m_bMouseOver;

	void UpdateSkillPoints();
	void UpdateSkillPointLabel();

	char m_szButtonImageText[256];
	
	int m_iSkillButtonIndex;	// our position in the array of skill buttons shown on the player's screen
};

#endif // _INCLUDED_ROSTER_SKILL_BUTTON_H