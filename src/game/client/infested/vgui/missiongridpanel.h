#ifndef _INCLUDED_MISSION_GRID_PANEL_H
#define _INCLUDED_MISSION_GRID_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui_controls/Frame.h>
#include "missionchooser/iasw_mission_chooser.h"

class LocationDetailsPanel;
class LocationDetailsTooltipPanel;
class LocationGroupDetailsPanel;
class MapGenerationProgressBar;
class MissionGridPanel;
class ImageButton;
class SelectedMarineListPanel;
namespace vgui
{
	class Button;
};

// ====================================================================================================
// a panel showing an individual location
class MissionGridLocationPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( MissionGridLocationPanel, vgui::Panel );
public:
	MissionGridLocationPanel( Panel *parent, const char *name );
	virtual ~MissionGridLocationPanel();

	virtual void OnThink();
	virtual void OnMouseReleased( vgui::MouseCode code );
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void OnCursorEntered();
	virtual void OnCursorExited();

	void SetLocationID( int i ) { m_iLocationID = i; }

	int m_iLocationID;

private:
	bool IsCursorOverHex();
	void UpdateHexColor();

	bool m_bCursorOverPanel;
	bool m_bCursorEntered;
	vgui::ImagePanel *m_pHexImage;
	vgui::Label	*m_pStoreMarker;
	MissionGridPanel *m_pMissionGridPanel;
};

// ====================================================================================================
// background panel for an individual location
class LocationBackgroundPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( LocationBackgroundPanel, vgui::Panel );
public:
	LocationBackgroundPanel( Panel *parent, const char *name );
	virtual ~LocationBackgroundPanel();

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void OnCursorEntered();
	virtual void OnCursorExited();

	void SetLocationID( int i ) { m_iLocationID = i; }

	int m_iLocationID;

private:
	bool IsCursorOverHex();
	void UpdateHexColor();
	bool m_bCursorEntered;

	vgui::ImagePanel *m_pHexImage;
};

// ====================================================================================================
// background panel for an individual location
class MissionGridLocationLinesPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( MissionGridLocationLinesPanel, vgui::Panel );
public:
	MissionGridLocationLinesPanel( Panel *parent, const char *name );
	virtual ~MissionGridLocationLinesPanel();

	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void Paint();

private:
	void DrawLineToParent();
};

// ====================================================================================================
// large panel containing the whole grid of locations
class MissionGridPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( MissionGridPanel, vgui::EditablePanel );
public:
	MissionGridPanel( Panel *parent, const char *name );
	virtual ~MissionGridPanel();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void OnCommand( const char *command );
	virtual void OnThink();

	void OnCursorOverLocationPanel( MissionGridLocationPanel *pLocationPanel );
	void OnCursorLeftLocationPanel( MissionGridLocationPanel *pLocationPanel );
	void CreateGridPanels();
	void SelectLocation( int iLocationID );
	int GetSelectedLocationID() { return m_iSelectedLocationID; }

	void ShowPrevButton( bool bShow );

private:
	void SetCurrentMissionComplete();		

	CUtlVector<MissionGridLocationPanel*> m_GridPanels;
	CUtlVector<LocationBackgroundPanel*> m_LocationBackgroundPanels;
	LocationDetailsPanel *m_pDetailsPanel;
	LocationDetailsTooltipPanel *m_pLocationTooltipPanel;
	vgui::Panel *m_pDetailsBlockerPanel;
	LocationGroupDetailsPanel *m_pGroupDetailsPanel;
	vgui::ImagePanel *m_pGridBackgroundPanel;
	MissionGridLocationLinesPanel *m_pLinesPanel;
	vgui::Label *m_pTitle;
	vgui::Label *m_pTitleBlur;
	int m_iSelectedLocationID;
	int m_iHighlightedLocationID;

	MapGenerationProgressBar *m_pMapGenerationProgressBar;

	vgui::Button *m_pPrevButton;
	bool bShowPrevButton;

	SelectedMarineListPanel *m_pSelectedMarineListPanel;

	vgui::ImagePanel *m_pCursorPos[ 4 ];
};

extern MissionGridPanel *g_pMissionGridPanel;

// ====================================================================================================

// shows a fullscreen frame containing the mission grid panel
class MissionGridFrame : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( MissionGridFrame, vgui::Frame );

	MissionGridFrame(Panel *parent, const char *panelName, bool showTaskbarIcon = true);
	virtual ~MissionGridFrame();

	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );

	MissionGridPanel *m_pMissionGridPanel;	
};

#endif // _INCLUDED_MISSION_GRID_PANEL_H