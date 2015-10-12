//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//


#include "cbase.h"
#include "base_loadout_panel.h"
#include "item_confirm_delete_dialog.h"
#include "vgui/isurface.h"
#include "gamestringpool.h"
#include "iclientmode.h"
#include "econ_item_inventory.h"
#include "ienginevgui.h"
#include <vgui/ilocalize.h>
#include "vgui_controls/textimage.h"
#include "vgui_controls/checkbutton.h"
#include "vgui_controls/combobox.h"
#include "vgui/iinput.h"
#include "econ_ui.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CBaseLoadoutPanel::CBaseLoadoutPanel( vgui::Panel *parent, const char *panelName ) : EditablePanel(parent, panelName )
{
	SetParent( parent );

	// Use the client scheme
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFileEx( enginevgui->GetPanel( PANEL_CLIENTDLL ), "resource/ClientScheme.res", "ClientScheme");
	SetScheme(scheme);
	SetProportional( true );

	m_pItemModelPanelKVs = NULL;
	m_pMouseOverItemPanel = vgui::SETUP_PANEL( new CItemModelPanel( this, "mouseoveritempanel" ) );
	m_pMouseOverTooltip = new CItemModelPanelToolTip( this );
	m_pMouseOverTooltip->SetupPanels( this, m_pMouseOverItemPanel );

	m_pItemPanelBeingMousedOver = NULL;
	m_pCaratLabel = NULL;
	m_pClassLabel = NULL;

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( true );

	ListenForGameEvent( "inventory_updated" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CBaseLoadoutPanel::~CBaseLoadoutPanel()
{
	if ( m_pItemModelPanelKVs )
	{
		m_pItemModelPanelKVs->deleteThis();
		m_pItemModelPanelKVs = NULL;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseLoadoutPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_pCaratLabel = dynamic_cast<vgui::Label*>( FindChildByName("CaratLabel") );
	m_pClassLabel = dynamic_cast<vgui::Label*>( FindChildByName("ClassLabel") );

	m_bReapplyItemKVs = true;
	for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
	{
		SetBorderForItem( m_pItemModelPanels[i], false );
	}

	m_pMouseOverItemPanel->SetBorder( pScheme->GetBorder("ItemSelectionBorder") );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseLoadoutPanel::ApplySettings( KeyValues *inResourceData )
{
	BaseClass::ApplySettings( inResourceData );

	KeyValues *pItemKV = inResourceData->FindKey( "modelpanels_kv" );
	if ( pItemKV )
	{
		if ( m_pItemModelPanelKVs )
		{
			m_pItemModelPanelKVs->deleteThis();
		}
		m_pItemModelPanelKVs = new KeyValues("modelpanels_kv");
		pItemKV->CopySubkeys( m_pItemModelPanelKVs );
	}
}

extern const char *g_szItemBorders[AE_MAX_TYPES][3];
extern ConVar cl_showbackpackrarities;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseLoadoutPanel::SetBorderForItem( CItemModelPanel *pItemPanel, bool bMouseOver )
{
	if ( !pItemPanel )
		return;

	const char *pszBorder = NULL;

	if ( pItemPanel->IsGreyedOut() )
	{
		pszBorder = "BackpackItemGrayedOut";
	}
	else
	{
		int iRarity = ( pItemPanel->HasItem() && cl_showbackpackrarities.GetBool() ) ? pItemPanel->GetItem()->GetItemQuality() : 0;
		if ( pItemPanel->IsSelected() )
		{
			pszBorder = g_szItemBorders[iRarity][2];
		}
		else if ( bMouseOver )
		{
			pszBorder = g_szItemBorders[iRarity][1];
		}
		else
		{
			pszBorder = g_szItemBorders[iRarity][0];
		}
	}

	vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( GetScheme() );
	pItemPanel->SetBorder( pScheme->GetBorder( pszBorder ) );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseLoadoutPanel::ApplyKVsToItemPanels( void )
{
	if ( m_pItemModelPanelKVs )
	{
		for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
		{
			m_pItemModelPanels[i]->ApplySettings( m_pItemModelPanelKVs );
			SetBorderForItem( m_pItemModelPanels[i], false );
			m_pItemModelPanels[i]->InvalidateLayout();
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseLoadoutPanel::PerformLayout( void ) 
{
	if ( m_bReapplyItemKVs )
	{
		m_bReapplyItemKVs = false;
		ApplyKVsToItemPanels();
	}

	BaseClass::PerformLayout();

	// If we're items only, we hide various elements
	if ( m_pCaratLabel )
	{
		m_pCaratLabel->SetVisible( !m_bItemsOnly );
	}

	if ( m_pClassLabel )
	{
		m_pClassLabel->SetVisible( !m_bItemsOnly );
	}

	if ( m_pMouseOverItemPanel->IsVisible() )
	{
		// The mouseover panel was visible. Fake a panel entry into the original panel to get it to show up again properly.
		if ( m_pItemPanelBeingMousedOver )
		{
			OnItemPanelEntered( m_pItemPanelBeingMousedOver );
		}
		else
		{
			HideMouseOverPanel();
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseLoadoutPanel::AddNewItemPanel( int iPanelIndex )
{
	CItemModelPanel *pPanel = vgui::SETUP_PANEL( new CItemModelPanel( this, VarArgs("modelpanel%d", iPanelIndex) ) );
	pPanel->SetActAsButton( true, true );
	m_pItemModelPanels.AddToTail( pPanel );

	pPanel->SetTooltip( m_pMouseOverTooltip, "" );

	Assert( iPanelIndex == (m_pItemModelPanels.Count()-1) );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseLoadoutPanel::CreateItemPanels( void )
{
	int iNumPanels = GetNumItemPanels();
	if ( m_pItemModelPanels.Count() < iNumPanels )
	{
		for ( int i = m_pItemModelPanels.Count(); i < iNumPanels; i++ )
		{
			AddNewItemPanel(i);
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseLoadoutPanel::ShowPanel( int iClass, bool bBackpack, bool bReturningFromArmory )
{
	bool bShow = (iClass != 0 || bBackpack);
	OnShowPanel( bShow, bReturningFromArmory );

	SetVisible( bShow );

	if ( bShow )
	{
		HideMouseOverPanel();

		CreateItemPanels();

		UpdateModelPanels();
	}

	if ( !bReturningFromArmory )
	{
		PostShowPanel( bShow );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseLoadoutPanel::OnCommand( const char *command )
{
	if ( !Q_strnicmp( command, "back", 4 ) )
	{
		// Return to the root econ UI
		EconUI()->OpenEconUI();
		return;
	}

	engine->ClientCmd( const_cast<char *>( command ) );

	BaseClass::OnCommand( command );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseLoadoutPanel::FireGameEvent( IGameEvent *event )
{
	// If we're not visible, ignore all events
	if ( !IsVisible() )
		return;

	const char *type = event->GetName();
	if ( Q_strcmp( "inventory_updated", type ) == 0 )
	{
		// We need to refresh our model panels, because the items may have changed.
		UpdateModelPanels();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseLoadoutPanel::OnItemPanelEntered( vgui::Panel *panel )
{
	CItemModelPanel *pItemPanel = dynamic_cast < CItemModelPanel * > ( panel );

	if ( pItemPanel && IsVisible() )
	{
		CEconItemView *pItem = pItemPanel->GetItem();
		if ( pItem && !IsIgnoringItemPanelEnters() && !pItemPanel->IsGreyedOut() )
		{
			m_pItemPanelBeingMousedOver = pItemPanel;
		}

		if ( !pItemPanel->IsSelected() )
		{
			SetBorderForItem( pItemPanel, true );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseLoadoutPanel::OnItemPanelExited( vgui::Panel *panel )
{
	CItemModelPanel *pItemPanel = dynamic_cast < CItemModelPanel * > ( panel );

	if ( pItemPanel && IsVisible() )
	{
		if ( !pItemPanel->IsSelected() )
		{
			SetBorderForItem( pItemPanel, false );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBaseLoadoutPanel::HideMouseOverPanel( void )
{
	if ( m_pMouseOverItemPanel->IsVisible() )
	{
		m_pMouseOverItemPanel->SetVisible( false );
		m_pItemPanelBeingMousedOver = NULL;
	}
}
