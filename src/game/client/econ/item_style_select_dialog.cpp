//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//


#include "cbase.h"
#include "vgui_controls/editablepanel.h"
#include "vgui_controls/textentry.h"
#include "vgui_controls/textimage.h"
#include "vgui/iinput.h"
#include "econ_item_system.h"
#include "econ_item_constants.h"
#include "item_style_select_dialog.h"
#include "econ_gcmessages.h"
#include "econ_item_inventory.h"
#include "backpack_panel.h"
#include <vgui/ilocalize.h>
#include "econ_ui.h"
#include "gc_clientsystem.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CStyleSelectDialog::CStyleSelectDialog( vgui::Panel *parent ) : vgui::EditablePanel( parent, "StyleSelectDialog" )
{
	CBackpackPanel* pBackpackParent = dynamic_cast<CBackpackPanel*>( parent );
	if ( pBackpackParent )
	{
		m_pPaintModelPanel = new CItemModelPanel( this, "paint_model" );
		m_pPaintModelPanel->SetItem( pBackpackParent->GetStyleSeletionItem() );
	}

	m_pStylesComboBox = new vgui::ComboBox( this, "StylesComboBox", 5, false );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CStyleSelectDialog::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( GetResFile());

	BaseClass::ApplySchemeSettings( pScheme );

	CBackpackPanel* pBackpackParent = dynamic_cast<CBackpackPanel*>( GetParent() );
	if ( pBackpackParent )
	{
		m_pPaintModelPanel->SetItem( pBackpackParent->GetStyleSeletionItem() );
	}

	m_pPaintModelPanel->SetActAsButton( true, false );

	if ( m_pStylesComboBox )
	{
		m_pStylesComboBox->RemoveAll();

		vgui::HFont hFont = pScheme->GetFont( "HudFontSmallestBold", true );
		m_pStylesComboBox->SetFont( hFont );

		CEconItemView* pItem = m_pPaintModelPanel->GetItem();
		Assert( pItem );

		if ( pItem->GetStaticData()->GetNumStyles() )
		{
			KeyValues *pKeyValues = new KeyValues( "data" );
			for ( style_index_t i=0; i<pItem->GetStaticData()->GetNumStyles(); i++ )
			{
				pKeyValues->SetInt( "style", i );
				m_pStylesComboBox->AddItem( pItem->GetStaticData()->GetStyleInfo( i )->GetName(), pKeyValues );
			}
			pKeyValues->deleteThis();

			m_pStylesComboBox->ActivateItemByRow( pItem->GetItemStyle() );
		}
		else
		{
			m_pStylesComboBox->ActivateItemByRow( 0 );
		}		

		m_pStylesComboBox->AddActionSignalTarget( this );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CStyleSelectDialog::PerformLayout()
{
	BaseClass::PerformLayout();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CStyleSelectDialog::OnCommand( const char *command )
{
	if ( !Q_strnicmp( command, "cancel", 6 ) )
	{
		TFModalStack()->PopModal( this );

		SetVisible( false );
		MarkForDeletion();
	}
	else if ( !Q_strnicmp( command, "apply", 7 ) )
	{
#if !defined( NO_STEAM ) && !defined( NO_STEAM_GAMECOORDINATOR ) 
		int iNewStyle = m_pStylesComboBox->GetActiveItem();
		CEconItemView* pItem = m_pPaintModelPanel->GetItem();

		if ( pItem )
		{
			const perteamvisuals_t* pVisData = pItem->GetStaticData()->GetPerTeamVisual( 0 );
			const char* pszStyleName = pVisData->m_Styles[iNewStyle]->GetName();

			// Tell the GC to update the style.
			GCSDK::CGCMsg< MsgGCSetItemStyle_t > msg( k_EMsgGCSetItemStyle );
			msg.Body().m_unItemID = pItem->GetItemID();
			msg.Body().m_iStyle = iNewStyle;
			GCClientSystem()->BSendMessage( msg );

			EconUI()->Gamestats_ItemTransaction( IE_ITEM_CHANGED_STYLE, pItem, pszStyleName /* stored unlocalized here intentionally */, iNewStyle );
		}
#endif
		TFModalStack()->PopModal( this );

		SetVisible( false );
		MarkForDeletion();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CStyleSelectDialog::Show()
{
	SetVisible( true );
	MakePopup();
	MoveToFront();
	SetKeyBoardInputEnabled( true );
	SetMouseInputEnabled( true );
	TFModalStack()->PushModal( this );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const char *CStyleSelectDialog::GetResFile()
{
	return "Resource/UI/StyleSelectDialog.res";
}

//-----------------------------------------------------------------------------
// Purpose: Called when text changes in combo box
//-----------------------------------------------------------------------------
void CStyleSelectDialog::OnTextChanged( KeyValues *data )
{
	if ( !m_pStylesComboBox )
		return;

	Panel *pPanel = reinterpret_cast<vgui::Panel *>( data->GetPtr("panel") );
	vgui::ComboBox *pComboBox = dynamic_cast<vgui::ComboBox *>( pPanel );

	if ( pComboBox == m_pStylesComboBox )
	{
		m_pPaintModelPanel->SetItemStyle( m_pStylesComboBox->GetActiveItem() );
		m_pPaintModelPanel->UpdatePanels();
	}
}
