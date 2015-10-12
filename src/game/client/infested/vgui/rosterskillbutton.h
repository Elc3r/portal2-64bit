#ifndef _INCLUDED_ROSTER_SKILL_BUTTON_H
#define _INCLUDED_ROSTER_SKILL_BUTTON_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/EditablePanel.h>
#include "vgui_controls/phandle.h"

class CASW_Marine_Profile;
class SkillSelectionMenu;
class CAbilityDescriptionPanel;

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

	virtual void OnMouseReleased( vgui::MouseCode code );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ShowSkillButton( bool bVisible );

	void SetMarineProfile( CASW_Marine_Profile* pProfile );
	void SetSkillIndex( int i ) { m_iSkillButtonIndex = i; }
	int  GetSkillIndex() { return m_iSkillButtonIndex; }
	
	virtual void GetJoypadCursorBounds( int &x, int &y, int &wide, int &tall );

	const wchar_t* GetSkillTooltipSubtext();		// returns the skill description and point spending/maxed status
	const char * GetSkillTooltipSubtext_desc();	// returns just the skill description
	const wchar_t* GetSkillTooltipTitle();		// returns skill name and points
	const char * GetSkillTooltipTitle_name();	// returns just the basic skill name
	virtual bool CanSpendPoint();
	virtual bool ShouldHighlight();
	int GetMaxSkillPoints();
	int GetNumSkillPoints();
	bool HasSpareSkillPoints();

	bool m_bPositionSelf;
	
protected:
	void DoSpendPointAnimation();

	CASW_Marine_Profile* m_pMarineProfile;

	vgui::Label *m_pHeader;				// label used to show how many points are in this skill
	vgui::ImagePanel *m_pIcon;			//  image panel for the icon
	vgui::Panel *m_pIconHighlight;
	vgui::ImagePanel *m_pPlusIcon;		// a small plus that appears over buttons that can be skilled up
	vgui::ImagePanel *m_pPoints[5];		//  5 image panels, one for each possible 'dot'   // TODO: Support up to 20?

	int m_iMaxSkillPoints;

	void SetButtonImage( const char *szImage );
	virtual void SetTooltip();
	bool m_bMouseOver;

	void UpdateSkillPoints();
	void UpdateSkillPointLabel();

	char m_szButtonImageText[256];
	float m_flScale;
	
	int m_iSkillButtonIndex;	// which skill index we display
};

// a single skill on your skill loadout panel
class SkillLoadoutButton : public RosterSkillButton
{
	DECLARE_CLASS_SIMPLE( SkillLoadoutButton, RosterSkillButton );
public:
	SkillLoadoutButton( vgui::Panel *parent, const char *panelName );
	virtual ~SkillLoadoutButton();

	virtual void OnMouseReleased( vgui::MouseCode code );
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual bool ShouldHighlight() { return true; }
	virtual bool CanSpendPoint() { return false; }
	virtual void ShowSkillButton( bool bVisible );
	virtual void SetTooltip();

	int m_iSkillSlot;
};

// this panel shows all the skills you have selected to take into the mission
class SkillLoadoutPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( SkillLoadoutPanel, vgui::EditablePanel );
public:
	SkillLoadoutPanel( vgui::Panel *parent, const char *panelName );
	virtual ~SkillLoadoutPanel();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnThink();
	virtual void PerformLayout();
	virtual void OnSkillButtonPressed( SkillLoadoutButton *pButton );

	virtual SkillLoadoutButton* AddSkillButton();
	virtual void UpdateSkillButtons();

	CASW_Marine_Profile* GetMarineProfile();

	CUtlVector< SkillLoadoutButton* > m_pSkillButtons;
	vgui::DHANDLE< SkillSelectionMenu >	m_hSkillSelectionMenu;

	int m_iNumSlotsPerRow;
	int m_iNumSlots;
	CPanelAnimationVarAliasType( int, m_iBorder, "Border", "5", "proportional_int" );
};

// shows a list of all active skills
class SkillSelectionMenu : public SkillLoadoutPanel
{
	DECLARE_CLASS_SIMPLE( SkillSelectionMenu, SkillLoadoutPanel );
public:
	SkillSelectionMenu( vgui::Panel *parent, const char *panelName, vgui::Panel *pAlignPanel );
	virtual ~SkillSelectionMenu();

	virtual void PerformLayout();
	virtual void OnSkillButtonPressed( SkillLoadoutButton *pButton );

	virtual SkillLoadoutButton* AddSkillButton();
	virtual void UpdateSkillButtons();

	vgui::DHANDLE< vgui::Panel>	m_hAlignPanel;
	int m_iSkillSlot;	// the slot that will be set when we pick from this menu
	bool m_bMouseWasReleased;
};

extern vgui::DHANDLE< SkillSelectionMenu > g_hSkillSelectionMenu;

#endif // _INCLUDED_ROSTER_SKILL_BUTTON_H