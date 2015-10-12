#ifndef _INCLUDED_ABILITYDESCRIPTIONPANEL_H
#define _INCLUDED_ABILITYDESCRIPTIONPANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_BasePanel.h"
#include <vgui_controls/Panel.h>
#include <vgui_controls/AnimationController.h>
//#include "asw_weapon_parse.h"
//#include "asw_persistent_items.h"

namespace vgui
{
	class Label;
	class ImagePanel;
};

class C_ASW_Weapon;

class CAbilityStatsLineLabel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CAbilityStatsLineLabel, vgui::Panel );
public:
	CAbilityStatsLineLabel(vgui::Panel *pParent, const char *szPanelName );

	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );

	vgui::Label*		GetLeftLabel() { return m_pLeftLabel; }
	vgui::ImagePanel*	GetLeftImage() { return m_pLeftImage; }
	vgui::Label*		GetRightLabel() { return m_pRightLabel; }
	vgui::ImagePanel*	GetRightImage() { return m_pRightImage; }

	vgui::ImagePanel*	GetBgImage() { return m_pBgImage; }

	// this sets up the position, type and size of this planel and the elements within
	void			SetupAbilityStatsLineLayout( void );
	// this sets up the position and size of the icon and text AFTER the tooltip 
	// has been laid out because we need to right justify the compare image
	void			SetupAbilityStatsLineLayoutPost( int max_wide );

	vgui::Label *m_pLeftLabel;
	vgui::ImagePanel *m_pLeftImage;
	vgui::Label *m_pRightLabel;
	vgui::ImagePanel *m_pRightImage;

	vgui::ImagePanel *m_pBgImage;
};

class CAbilityDetailLabel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CAbilityDetailLabel, vgui::Panel );
public:
	CAbilityDetailLabel(vgui::Panel *pParent, const char *szPanelName );

	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void OnTick();

	void SetDetials( const wchar *pwchName, float flMin, float flMax, float flCurrent, float flNext);
	void SetMinText( const wchar *pwchText );
	void SetMaxText( const wchar *pwchText );
	void SetCurrentText( const wchar *pwchText );
	void SetNextText( const wchar *pwchText );

	vgui::Label *m_pLeftLabel;
	vgui::Label *m_pMinLabel;
	vgui::Label *m_pMaxLabel;
	vgui::Label *m_pCurrentLabel;
	vgui::Label *m_pNextLabel;
	vgui::Panel *m_pDetailProgressBG;
	vgui::Panel *m_pDetailProgressNext;
	vgui::Panel *m_pDetailProgressCurrent;

	float m_flCurrentPercent;
	float m_flNextPercent;
	bool m_bBlink;
};

class CAbilityDataPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CAbilityDataPanel, vgui::Panel );
public:
	CAbilityDataPanel(vgui::Panel *pParent, const char *szPanelName );

	virtual void UpdateLabels( ASW_Marine_Class iMarineClass = MARINE_CLASS_UNDEFINED, int iSkillIndex = -1 );
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );

	void SetupLayout( void );
	void SetupLayoutPost( int max_wide );

	CAbilityStatsLineLabel* GetStatLine( int nLine );

	void IsNextLevel( void ) { m_bNextPanel = true; }
	void IsFirstSkillPoint( bool bFirstPoint ) { m_bFirstPoint = bFirstPoint; }
	void SetSparePoints( int nSparePoints );

	CUtlVectorAutoPurge< CAbilityStatsLineLabel* > m_StatLines;
	vgui::Label *m_pDescriptionLabel;

	vgui::ImagePanel *m_pPreviewImage;

	CUtlVectorAutoPurge< CAbilityDetailLabel* > m_DetailLines;

	CPanelAnimationVarAliasType( int, m_iBorder, "border", "5", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iTextInset, "text_inset", "1", "proportional_int" );

private:
	int m_iMaxStatLines;
	bool m_bNextPanel;
	bool m_bFirstPoint;
	int m_nSparePoints;
};

// a particular marine portrait on the hud
class CAbilityDescriptionPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CAbilityDescriptionPanel, vgui::Panel );
public:
	CAbilityDescriptionPanel(vgui::Panel *pParent, const char *szPanelName );
	virtual ~CAbilityDescriptionPanel();

	virtual void UpdateLabels( ASW_Marine_Class iMarineClass = MARINE_CLASS_UNDEFINED, int iSkillIndex = -1 );
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void OnThink();							// called every frame before painting, but only if panel is visible

	virtual void SetAbility( ASW_Marine_Class iMarineClass = MARINE_CLASS_UNDEFINED, int iSkillIndex = -1, bool bIsInSkillTree = false, bool bGrowDown = false );

	void SetBriefingTooltip( vgui::Panel* pPanel, ASW_Marine_Class iMarineClass, int iSkillIndex,
		int iTooltipX, int iTooltipY, bool bShowNextLevel = false, bool bGrowUp = false );

	void ClearTooltip();
	vgui::DHANDLE< vgui::Panel > m_hTooltipPanel;

	vgui::Label *m_pInfoLabel;
	vgui::Label *m_pTitleLabel;
	vgui::Label *m_pTitleLabelGlow;
	vgui::Label *m_pLevelLabel;
	vgui::ImagePanel *m_pLevelImage;

	CAbilityDataPanel *m_pDataPanelBase;

	CPanelAnimationVarAliasType( int, m_iBorder, "border", "5", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iTextInset, "text_inset", "1", "proportional_int" );

	void SetAnchor( int x, int y, bool bGrowUpwards = true );
	int m_iAnchorX, m_iAnchorY;
	bool m_bGrowUpwards;

private:
	int m_iGlobalSkillIndex;
	int m_iGlobalPointsInSkill;
	bool m_bIsInSkillTree;
	bool m_bCanSpendPoint;
	bool m_bAtMaxPoints;
	bool m_bRequiresPoints;
	bool m_bFirstPoint;
};

extern vgui::DHANDLE<CAbilityDescriptionPanel> g_hBriefingAbilityTooltip;

#endif // _INCLUDED_ABILITYDESCRIPTIONPANEL_H