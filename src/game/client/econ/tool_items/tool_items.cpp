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
#include "econ_gcmessages.h"
#include "econ_ui.h"
#include "tool_items.h"
#include "econ_item_tools.h"
#include <vgui/ilocalize.h>

#ifdef TF_CLIENT_DLL
#include "character_info_panel.h"
#include "c_tf_gamestats.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CBaseToolUsageDialog::CBaseToolUsageDialog( vgui::Panel *parent, const char *panelName, CEconItemView *pTool, CEconItemView *pToolSubject ) : vgui::EditablePanel( parent, panelName )
{
	m_pToolModelPanel = new CItemModelPanel( this, "tool_modelpanel" );
	m_pToolModelPanel->SetActAsButton( true, true );
	m_pSubjectModelPanel = new CItemModelPanel( this, "subject_modelpanel" );
	m_pSubjectModelPanel->SetActAsButton( true, true );
	m_pMouseOverItemPanel = vgui::SETUP_PANEL( new CItemModelPanel( this, "mouseoveritempanel" ) );

	m_pMouseOverTooltip = new CItemModelPanelToolTip( this );
	m_pMouseOverTooltip->SetupPanels( this, m_pMouseOverItemPanel );
	m_pToolModelPanel->SetTooltip( m_pMouseOverTooltip, "" );
	m_pSubjectModelPanel->SetTooltip( m_pMouseOverTooltip, "" );

	m_pToolModelPanel->SetItem( pTool );
	m_pToolModelPanel->SetShowEquipped( true );
	m_pSubjectModelPanel->SetItem( pToolSubject );
	m_pSubjectModelPanel->SetShowEquipped( true );

	m_pTitleLabel = NULL;
	m_pszInternalPanelName = panelName ? panelName : "unknown";
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CBaseToolUsageDialog::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetDialogVariable( "oldname", m_pSubjectModelPanel->GetItem()->GetItemName() );

	m_pTitleLabel = dynamic_cast<vgui::Label*>( FindChildByName("TitleLabel") );
	if ( m_pTitleLabel )
	{
		wchar_t	*pszBaseString = g_pVGuiLocalize->Find( "ToolDialogTitle" );
		if ( pszBaseString )
		{
			wchar_t	wTemp[256];
			g_pVGuiLocalize->ConstructString( wTemp, sizeof( wTemp ), pszBaseString, 2, m_pToolModelPanel->GetItem()->GetItemName(), m_pSubjectModelPanel->GetItem()->GetItemName() );
			m_pTitleLabel->SetText( wTemp );

			// Now go through the string and find the escape characters telling us where the color changes are
			m_pTitleLabel->GetTextImage()->ClearColorChangeStream();

			// We change the title's text color to match the colors of the matching model panel backgrounds
			wchar_t *txt = wTemp;
			int iWChars = 0;
			Color colCustom;
			while ( txt && *txt )
			{
				switch ( *txt )
				{
				case 0x01:	// Normal color
					m_pTitleLabel->GetTextImage()->AddColorChange( Color(235,226,202,255), iWChars );
					break;
				case 0x02:	// Item 1 color
					m_pTitleLabel->GetTextImage()->AddColorChange( Color(112,176,74,255), iWChars );
					break;
				case 0x03:	// Item 2 color
					m_pTitleLabel->GetTextImage()->AddColorChange( Color(71,98,145,255), iWChars );
					break;
				default:
					break;
				}
				txt++;
				iWChars++;
			}
		}
	}

	vgui::Panel *pToolIcon = FindChildByName( "tool_icon" );
	if ( pToolIcon )
	{
		pToolIcon->SetMouseInputEnabled( false );
		pToolIcon->SetKeyBoardInputEnabled( false );
	}
	vgui::Panel *pSubjectIcon = FindChildByName( "subject_icon" );
	if ( pSubjectIcon )
	{
		pSubjectIcon->SetMouseInputEnabled( false );
		pSubjectIcon->SetKeyBoardInputEnabled( false );
	}	

	// @note Tom Bui: because the children have already applied their scheme settings and/or performed their layout before
	// this dialog has had a chance to load its res file, we need to manually invalidate the layout of these children
	// to make sure that the settings are valid with respect to what the parent wants
	m_pToolModelPanel->UpdatePanels();
	m_pSubjectModelPanel->UpdatePanels();
	m_pMouseOverItemPanel->SetBorder( pScheme->GetBorder("LoadoutItemPopupBorder") );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CBaseToolUsageDialog::PerformLayout()
{
	BaseClass::PerformLayout();
	// if ( m_pMouseOverItemPanel->IsVisible() )
	// {
	// 	// The mouseover panel was visible. Fake a panel entry into the original panel to get it to show up again properly.
	// 	if ( m_pItemPanelBeingMousedOver )
	// 	{
	// 		OnItemPanelEntered( m_pItemPanelBeingMousedOver );
	// 	}
	// 	else
	// 	{
	// 		HideMouseOverPanel();
	// 	}
	// }
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CBaseToolUsageDialog::OnCommand( const char *command )
{
	// in any case, our dialog is going away
	TFModalStack()->PopModal( this );
	SetVisible( false );
	MarkForDeletion();

#ifdef TF_CLIENT_DLL
	const char *pSubjectBaseName = m_pSubjectModelPanel && m_pSubjectModelPanel->GetItem() && m_pSubjectModelPanel->GetItem()->GetItemDefinition()
								 ? m_pSubjectModelPanel->GetItem()->GetItemDefinition()->GetItemBaseName()
								 : "n/a";
#endif

	if ( !Q_stricmp( command, "apply" ) )
	{
#ifdef TF_CLIENT_DLL
		C_CTFGameStats::ImmediateWriteInterfaceEvent( CFmtStr( "tool_usage_proceed(%s)", m_pszInternalPanelName ).Access(),
													  pSubjectBaseName );
#endif

		Apply();
	}
	else // "cancel"
	{
#ifdef TF_CLIENT_DLL
		C_CTFGameStats::ImmediateWriteInterfaceEvent( CFmtStr( "tool_usage_cancel(%s)", m_pszInternalPanelName ).Access(),
													  pSubjectBaseName );
#endif

		EconUI()->SetPreventClosure( false );

		IGameEvent *event = gameeventmanager->CreateEvent( "inventory_updated" );
		if ( event )
		{
			gameeventmanager->FireEventClientSide( event );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Utility function
//-----------------------------------------------------------------------------
void MakeModalAndBringToFront( vgui::EditablePanel *dialog )
{
	dialog->SetVisible( true );
	if ( dialog->GetParent() == NULL )
	{
		dialog->MakePopup();
	}
	dialog->SetZPos( 10000 );
	dialog->MoveToFront();
	dialog->SetKeyBoardInputEnabled( true );
	dialog->SetMouseInputEnabled( true );
	TFModalStack()->PushModal( dialog );

	EconUI()->SetPreventClosure( true );
}

//-----------------------------------------------------------------------------
//
// Given a tool and an item to apply the tool's effects upon,
// gather required information from the user and
// send a change request to the GC.
//
bool ApplyTool( vgui::Panel *pParent, CEconItemView *pTool, CEconItemView *pToolSubject )
{
	if ( !pTool || !pToolSubject )
		return false;

	if ( !CEconSharedToolSupport::ToolCanApplyTo( pTool, pToolSubject ) )
		return false;

	// this tool can be applied to this subject item
	const IEconTool *pEconTool = pTool->GetStaticData()->GetEconTool();
	if ( !pEconTool )
		return false;

	pEconTool->OnClientApplyTool( pTool, pToolSubject, pParent );
	return true;
}