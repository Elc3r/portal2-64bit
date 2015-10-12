//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef ITEM_PICKUP_PANEL_H
#define ITEM_PICKUP_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Panel.h>
#include <vgui_controls/Frame.h>
#include "GameEventListener.h"
#include "basemodel_panel.h"
#include "basemodelpanel.h"
#include "tf_shareddefs.h"
#include "item_inventory.h"
#include "persistent_items.h"
#include "item_model_panel.h"

class CScriptCreatedItem;

#define ITEMPICKUP_NUM_MODELPANELS		5	// 1 in the center of the screen, 2 to each side to handle smooth sliding.
#define ITEMPICKUP_MODELPANEL_CENTER	2	// Panel that's in the center of the queue

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CItemPickupPanel : public vgui::Frame, public CGameEventListener
{
	DECLARE_CLASS_SIMPLE( CItemPickupPanel, vgui::Frame );
public:
	CItemPickupPanel( Panel *parent );
	virtual ~CItemPickupPanel();

	virtual void	ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void	ApplySettings( KeyValues *inResourceData );
	virtual void	PerformLayout( void );
	virtual void	OnCommand( const char *command );
	virtual void	ShowPanel( bool bShow );
	virtual void	FireGameEvent( IGameEvent *event );

	void			AddItem( CScriptCreatedItem *pItem );

private:
	void			UpdateModelPanels( void );

private:
	int								m_iSelectedItem;
	CUtlVector<CScriptCreatedItem*>	m_aItems;
	CItemModelPanel					*m_aModelPanels[ITEMPICKUP_NUM_MODELPANELS];
	vgui::Button					*m_pNextButton;
	vgui::Button					*m_pPrevButton;
	vgui::Label						*m_pItemsFoundLabel;
	vgui::Label						*m_pReasonLabel1;
	vgui::Label						*m_pReasonLabel2;
	vgui::Label						*m_pReasonLabel3;
	KeyValues						*m_pModelPanelsKV;

	CPanelAnimationVarAliasType( float, m_iModelPanelSpacing, "modelpanels_spacing", "40", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_iModelPanelW, "modelpanels_width", "128", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_iModelPanelH, "modelpanels_height", "80", "proportional_float" );
	CPanelAnimationVarAliasType( float, m_iModelPanelY, "modelpanels_ypos", "120", "proportional_float" );
};

CItemPickupPanel *OpenItemPickupPanel( void );
CItemPickupPanel *GetItemPickupPanel( void );

#endif // ITEM_PICKUP_PANEL_H
