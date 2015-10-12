#ifndef _INCLUDED_MISSION_COMPLETE_PANEL_H
#define _INCLUDED_MISSION_COMPLETE_PANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/ImagePanel.h>
#include "asw_shareddefs.h"

class RestartMissionButton;
class LootStatsPanel;
class ChatEchoPanel;
class BriefingPropertySheet;
class ExperienceReport;

namespace vgui
{
	class IScheme;
	class Button;
};

#define MAX_STAT_LINES 8

// this panel is shown when a mission ends (contains child elements for showing success/fail messages, stats, etc.)

class MissionCompletePanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( MissionCompletePanel, vgui::Panel );
public:
	MissionCompletePanel(vgui::Panel *parent, const char *name, bool bSuccess);
	virtual ~MissionCompletePanel();

	virtual void Think();
	//virtual void OnScreenSizeChanged(int iOldWide, int iOldTall);
	virtual void PerformLayout();
	void ApplySchemeSettings( vgui::IScheme *scheme );
	void ShowImageAndPlaySound();	
	//void OnCommand(const char *command);

	vgui::Panel* m_pMainElements;	// all the main elements of debrief are put into this subpanel to keep it behind the win screen

	vgui::ImagePanel *m_pBackDrop;
	vgui::ImagePanel *m_pResultImage;	// success/fail
	LootStatsPanel *m_pStatsPanel;
	vgui::HFont m_LargeFont;
	bool m_bSuccess;
	int m_iStage;
	float m_fNextStageTime;
	ChatEchoPanel *m_pChatEcho;		

	BriefingPropertySheet *m_PropertySheet;
	ExperienceReport *m_pExperienceReport;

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
