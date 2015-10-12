#ifndef _INCLUDED_NB_MAIN_PANEL_H
#define _INCLUDED_NB_MAIN_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/EditablePanel.h>
#include "vgui_bitmapbutton.h"

// == MANAGED_CLASS_DECLARATIONS_START: Do not edit by hand ==
class vgui::Label;
class vgui::Panel;
class vgui::Button;
class vgui::ImagePanel;
class CNB_Lobby_Row;
class CNB_Lobby_Row_Small;
class CNB_Lobby_Tooltip;
class CNB_Mission_Summary;
// == MANAGED_CLASS_DECLARATIONS_END ==

class CNB_Main_Panel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CNB_Main_Panel, vgui::EditablePanel );
public:
	CNB_Main_Panel( vgui::Panel *parent, const char *name );
	virtual ~CNB_Main_Panel();
	
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout();
	virtual void OnThink();
	virtual void OnCommand( const char *command );

	void ChangeMarine( int nLobbySlot );
	void ChangeWeapon( int nLobbySlot, int nInventorySlot );
	void SpendSkillPointsOnMarine( int nProfileIndex );
	void ShowMissionDetails();
	void ShowMissionOptions();

	vgui::DHANDLE<vgui::Panel> m_hSubScreen;
	
	// == MANAGED_MEMBER_POINTERS_START: Do not edit by hand ==
	vgui::Label	*m_pTitle;
	vgui::Label	*m_pLeaderLabel;
	vgui::Panel	*m_pTopBar;
	vgui::Panel	*m_pTopBarLine;
	vgui::Panel	*m_pBottomBar;
	vgui::Panel	*m_pBottomBarLine;
	vgui::Button	*m_pReadyButton;
	vgui::Button	*m_pOptionsButton;
	vgui::ImagePanel	*m_pReadyCheckImage;
	CNB_Lobby_Row	*m_pLobbyRow0;
	CNB_Lobby_Row_Small	*m_pLobbyRow1;
	CNB_Lobby_Row_Small	*m_pLobbyRow2;
	CNB_Lobby_Row_Small	*m_pLobbyRow3;
	CNB_Lobby_Tooltip	*m_pLobbyTooltip;
	CNB_Mission_Summary	*m_pMissionSummary;
	// == MANAGED_MEMBER_POINTERS_END ==

	bool m_bLocalLeader;
};

#endif // _INCLUDED_NB_MAIN_PANEL_H














