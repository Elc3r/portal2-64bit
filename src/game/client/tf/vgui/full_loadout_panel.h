//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef FULL_LOADOUT_PANEL_H
#define FULL_LOADOUT_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/EditablePanel.h"
#include "tf_controls.h"
#include "tf_shareddefs.h"
#include "item_pickup_panel.h"
#include "vgui_controls/scrollableeditablepanel.h"

#define NUM_ITEM_PANELS_IN_LOADOUT		3

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CItemSelectionPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CItemSelectionPanel, vgui::EditablePanel );
public:
	CItemSelectionPanel(Panel *parent, int iClass, int iSlot);
	virtual ~CItemSelectionPanel();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void ApplySettings( KeyValues *inResourceData );
	virtual void PerformLayout( void );
	virtual void OnCommand( const char *command );
	virtual void OnClose( void );

	void		 UpdateModelPanels( void );
	void		 SetButtonToItem( int iButton, CScriptCreatedItem *pItem );

private:
	int								m_iClass;		// Class of the player we're selecting an item for
	int								m_iSlot;		// Slot on the player that we're selecting an item for
	int								m_iSelected;	// Slot that the player has currently selected

	vgui::EditablePanel				*m_pItemContainer;
	vgui::ScrollableEditablePanel	*m_pItemContainerScroller;
	CUtlVector<CTFButton*>			m_pEquipButtons;
	KeyValues						*m_pButtonKV;
	vgui::Label						*m_pWeaponLabel;
	vgui::Label						*m_pEquipYourClassLabel;
	vgui::Label						*m_pCurrentlyEquippedLabel;
	vgui::EditablePanel				*m_pCurrentlyEquippedBackground;

	KeyValues						*m_pItemKV;
	CUtlVector<CItemModelPanel	*>	m_pItemPanels;

	KeyValues						*m_pEquipLabelKV;

	CPanelAnimationVarAliasType( int, m_iItemPanelXPos, "itempanel_xpos", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iItemPanelYDelta, "itempanel_ydelta", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iButtonXPos, "button_xpos", "0", "proportional_int" );
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CFullLoadoutPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CFullLoadoutPanel, vgui::EditablePanel );
public:
	CFullLoadoutPanel( vgui::Panel *parent );
	virtual ~CFullLoadoutPanel();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout( void );
	virtual void OnCommand( const char *command );
	virtual void ShowPanel( bool bShow );
	void		 SetClass( int iClass ) { m_iCurrentClassIndex = iClass; }
	void		 SetPlayerToHoldItemInSlot( int iSlot );

	MESSAGE_FUNC_PARAMS( OnSelectionReturned, "SelectionReturned", data );
	MESSAGE_FUNC( OnCancelSelection, "CancelSelection" );

private:
	void		UpdateModelPanels( void );

private:
	int					m_iCurrentClassIndex;
	int					m_iCurrentSlotIndex;
	CBaseModelPanel		*m_pPlayerModelPanel;
	CItemModelPanel		*m_pItemModelPanels[NUM_ITEM_PANELS_IN_LOADOUT];
	CTFButton			*m_pItemChangeButtons[NUM_ITEM_PANELS_IN_LOADOUT];
	vgui::Label			*m_pInventoryLabels[NUM_ITEM_PANELS_IN_LOADOUT];
	vgui::Label			*m_pTitleLabel;
	vgui::Label			*m_pEquipYourClassLabel;
	CItemSelectionPanel	*m_pSelectionPanel;
	vgui::ImagePanel	*m_pBracketImage;
	vgui::Label			*m_pNoItemsAvailableTitle;
	vgui::Label			*m_pNoItemsAvailableTitle2;
	vgui::Label			*m_pNoItemsAvailableReason;

	CPanelAnimationVarAliasType( int, m_iItemXPosOffcenter, "item_xpos_offcenter", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iItemYPos, "item_ypos", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iItemYDelta, "item_ydelta", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iButtonXPosOffcenter, "button_xpos_offcenter", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iButtonYPos, "button_ypos", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iButtonYDelta, "button_ydelta", "0", "proportional_int" );
};

#endif // FULL_LOADOUT_PANEL_H
