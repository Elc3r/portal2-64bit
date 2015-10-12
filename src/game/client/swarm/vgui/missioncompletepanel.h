#ifndef _INCLUDED_MISSION_COMPLETE_PANEL_H
#define _INCLUDED_MISSION_COMPLETE_PANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/EditablePanel.h>
#include "asw_shareddefs.h"

class RestartMissionButton;
class ReturnCampaignMapButton;
class MissionStatsPanel;
class BriefingPropertySheet;
class CExperienceReport;
class StatsReport;
class BriefingStartButton;
namespace vgui
{
	class IScheme;
	class Button;
	class ImagePanel;
};

#define MAX_STAT_LINES 8
#define ASW_MAX_MISSION_COMPLETE_TABS 2

// this panel is shown when a mission ends (contains child elements for showing success/fail messages, stats, etc.)

class MissionCompletePanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( MissionCompletePanel, vgui::EditablePanel );
public:
	MissionCompletePanel(vgui::Panel *parent, const char *name, bool bSuccess);
	virtual ~MissionCompletePanel();

	virtual void Think();
	//virtual void OnScreenSizeChanged(int iOldWide, int iOldTall);
	virtual void PerformLayout();
	void ApplySchemeSettings( vgui::IScheme *scheme );
	void ShowImageAndPlaySound();	
	void OnCommand(const char *command);

	vgui::Panel* m_pMainElements;	// all the main elements of debrief are put into this subpanel to keep it behind the win screen

	vgui::Panel *m_pFooter;
	vgui::ImagePanel* m_pBackDrop;
	vgui::ImagePanel* m_pResultImage;	// success/fail
	vgui::Label* m_pFailAdvice;	// strat advice
	RestartMissionButton* m_pRestartButton;
	ReturnCampaignMapButton* m_pCampaignMapButton;
	BriefingStartButton* m_pReadyButton;
	StatsReport* m_pStatsPanel;
	vgui::HFont m_LargeFont;
	bool m_bSuccess;
	int m_iStage;
	float m_fNextStageTime;

	BriefingPropertySheet *m_PropertySheet;
	CExperienceReport *m_pExperienceReport;

	vgui::Button *m_pTab[ ASW_MAX_MISSION_COMPLETE_TABS ];

	enum
	{
		MCP_STAGE_INITIAL_DELAY,
		MCP_STAGE_FAILSUCCESS,
		MCP_STAGE_FAILSUCCESS_FADE,
		MCP_STAGE_STATS
	};

	bool m_bSetAlpha;
};


#endif // _INCLUDED_MISSION_COMPLETE_PANEL_H
