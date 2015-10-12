#ifndef _INCLUDED_MISSION_GRID_DETAILS_PANEL_H
#define _INCLUDED_MISSION_GRID_DETAILS_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/EditablePanel.h>
#include "missionchooser/iasw_mission_chooser.h"

class ImageButton;
namespace vgui
{
	class Label;
	class ImagePanel;
};

class StoryScenePanel;


class LocationDetailsPanelDifficulty : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( LocationDetailsPanelDifficulty, vgui::EditablePanel );
public:
	LocationDetailsPanelDifficulty(vgui::Panel *pParent, const char *szPanelName );

	virtual void	PerformLayout();
	void			LayoutStars();
	virtual void	ApplySchemeSettings( vgui::IScheme *scheme );

	void		SetDifficulty( int iDifficulty, int iRelativeDifficulty );
	Color		GetColorForDifficulty( int iRelativeDifficulty );

	CUtlVector<vgui::ImagePanel*> m_Stars;
	vgui::Label *m_pDifficultyLabel;
	vgui::Label *m_pLevelLabel;
	vgui::Panel *m_pBackground;
};

class LocationDetailsPanelRewards : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( LocationDetailsPanelRewards, vgui::Panel );
public:
	LocationDetailsPanelRewards(vgui::Panel *pParent, const char *szPanelName );

	virtual void	PerformLayout();
	void			LayoutRewards();
	virtual void	ApplySchemeSettings( vgui::IScheme *scheme );

	void		SetRewards( IASW_Location *pLocation );

	CUtlVector<vgui::ImagePanel*> m_Icons;
	CUtlVector<vgui::Label*> m_Labels;
	vgui::Label* m_pCompensationLabel;
};

// the mini tooltip that shows minimal info when you mouseover a location
class LocationDetailsTooltipPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( LocationDetailsTooltipPanel, vgui::EditablePanel );
public:
	LocationDetailsTooltipPanel( vgui::Panel *pParent, const char *szPanelName );

	virtual void SetLocation( IASW_Location *pMission );
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );

private:
	vgui::Label *m_pMissionNameLabel;
	LocationDetailsPanelDifficulty *m_pDifficultyStarPanel;
	LocationDetailsPanelRewards *m_pRewardsPanel;
	vgui::Panel *m_pBackgroundPanel;
	vgui::Label *m_pContractOwnerLabel;
	vgui::ImagePanel* m_pContractorImage;
	vgui::Panel *m_pContractorBackground;
	vgui::Panel *m_pDifficultyBackground;
	vgui::Panel *m_pRewardBackground;
	vgui::Panel *m_pRewardBackgroundSquare;

	IASW_Location *m_pMission;
};

// shows details about a particular mission on the grid
class LocationDetailsPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( LocationDetailsPanel, vgui::EditablePanel );
public:
	LocationDetailsPanel( Panel *parent, const char *name );
	virtual ~LocationDetailsPanel();

	virtual void SetLocation( IASW_Location *pMission );
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );

private:
	//vgui::Label *m_pMissionNameLabel;
	vgui::Label *m_pMissionDescriptionLabel;
	StoryScenePanel *m_pStoryScenePanel;
	//vgui::Label *m_pLocationNameLabel;
	//vgui::Label *m_pCompanyNameLabel;
	//vgui::Label *m_pDifficultyTitle;
	//LocationDetailsPanelDifficulty *m_pDifficultyStarPanel;
	//vgui::Label *m_pDifficultyLabel;
	//vgui::Label *m_pTooDifficultLabel;
	//vgui::Label *m_pSizeTitle;
	//vgui::Label *m_pSizeLabel;
	//vgui::Label *m_pOptionsLabel;
	//vgui::Label *m_pOptionsTitle;
	//LocationDetailsPanelRewards *m_pRewardsPanel;
	vgui::ImagePanel *m_pLocationImage;
	ImageButton *m_pLaunchMissionButton;
	ImageButton *m_pCancelButton;
	LocationDetailsTooltipPanel *m_pTooltip;
	vgui::Panel *m_pBackground;
	vgui::Panel *m_pLeftBackground;
	vgui::Panel *m_pLeftSquareBackground;
	vgui::Panel *m_pMiddleBackground;
	vgui::Panel *m_pMiddleSquareBackground;
	vgui::Panel *m_pLowerRightBackground;

	IASW_Location *m_pMission;
};

#endif // _INCLUDED_MISSION_GRID_DETAILS_PANEL_H
