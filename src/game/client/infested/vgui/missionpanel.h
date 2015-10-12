#ifndef MISSIONPANEL_H
#define MISSIONPANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui_controls/Frame.h>

class C_ASW_Player;
class PanelListPanel;
class ObjectiveListBox;
class ObjectiveDetailsPanel;
class ObjectiveMap;
class ObjectiveIcons;
class CASWHudMinimap;
class CASWHudPortraits;

// this is the mission page during briefing

class MissionPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( MissionPanel, vgui::Panel );
public:
	MissionPanel(vgui::Panel *parent, const char *name);
	virtual ~MissionPanel();

	virtual void OnThink();							// called every frame before painting, but only if panel is visible
	
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	vgui::PanelListPanel *m_ListPanel;

private:	
	ObjectiveListBox* m_pObjectiveList;
	ObjectiveDetailsPanel* m_pObjectiveDetails;
	ObjectiveMap* m_pObjectiveMap;
	ObjectiveIcons* m_pObjectiveIcons;
	bool m_bSelectedFirstObjective;
	
	vgui::Label* m_ListHeader;
	vgui::Label* m_pMissionTitle;
	vgui::Label* m_pRetriesLabel;
	vgui::HFont m_hTitleFont;
	vgui::HFont m_hObjectivesHeaderFont;

	CASWHudMinimap *m_pMiniMap;
	vgui::Panel *m_pMiniMapPreviousParent;
	int m_nMiniMapPrevXPos;
	int m_nMiniMapPrevYPos;
	int m_nMiniMapPrevWide;
	int m_nMiniMapPrevTall;

	CASWHudPortraits *m_pPortraits;
	vgui::Panel *m_pPortraitsPreviousParent;
	int m_nPortraitsPrevXPos;
	int m_nPortraitsPrevYPos;
};


class InGameMissionPanelFrame : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( InGameMissionPanelFrame, vgui::Frame );

	InGameMissionPanelFrame(Panel *parent, const char *panelName, bool showTaskbarIcon = true);
	virtual ~InGameMissionPanelFrame();

	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void PerformLayout();

private:
	int m_iAnimated;
};

#endif // MISSIONPANEL_H
