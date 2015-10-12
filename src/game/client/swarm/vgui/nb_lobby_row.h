#ifndef _INCLUDED_NB_LOBBY_ROW_H
#define _INCLUDED_NB_LOBBY_ROW_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/EditablePanel.h>
#include "asw_shareddefs.h"

// == MANAGED_CLASS_DECLARATIONS_START: Do not edit by hand ==
class vgui::ImagePanel;
class vgui::Label;
class StatsBar;
class vgui::Panel;
// == MANAGED_CLASS_DECLARATIONS_END ==
class CBitmapButton;
class CNB_Lobby_Tooltip;

class CNB_Lobby_Row : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CNB_Lobby_Row, vgui::EditablePanel );
public:
	CNB_Lobby_Row( vgui::Panel *parent, const char *name );
	virtual ~CNB_Lobby_Row();
	
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout();
	virtual void OnThink();
	virtual void OnCommand( const char *command );

	virtual void UpdateDetails();
	virtual void CheckTooltip( CNB_Lobby_Tooltip *pTooltip );
	
	// == MANAGED_MEMBER_POINTERS_START: Do not edit by hand ==
	vgui::ImagePanel	*m_pBackground;
	vgui::Panel	*m_pBackgroundWeapon0;
	vgui::Panel	*m_pBackgroundWeapon1;
	vgui::Panel	*m_pBackgroundWeapon2;
	vgui::ImagePanel	*m_pAvatarImage;
	vgui::Label	*m_pNameLabel;
	vgui::Label	*m_pLevelLabel;
	StatsBar	*m_pXPBar;
	vgui::Label	*m_pClassLabel;
	// == MANAGED_MEMBER_POINTERS_END ==
	CBitmapButton	*m_pPortraitButton;
	CBitmapButton	*m_pWeaponButton0;
	CBitmapButton	*m_pWeaponButton1;
	CBitmapButton	*m_pWeaponButton2;

	char m_szLastWeaponImage[ ASW_NUM_INVENTORY_SLOTS ][ 255 ];
	char m_szLastPortraitImage[ 255 ];

	int m_nLobbySlot;
};

#endif // _INCLUDED_NB_LOBBY_ROW_H










