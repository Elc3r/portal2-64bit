//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//


#include "cbase.h"
#include "full_loadout_panel.h"
#include "vgui/isurface.h"
#include "c_tf_player.h"
#include "gamestringpool.h"
#include "iclientmode.h"
#include "item_inventory.h"
#include "ienginevgui.h"
#include <vgui/ILocalize.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CItemSelectionPanel::CItemSelectionPanel(Panel *parent, int iClass, int iSlot) : vgui::EditablePanel(parent, "ItemSelectionPanel")
{
	m_pItemContainer = vgui::SETUP_PANEL( new vgui::EditablePanel( this, "itemcontainer" ) );
	m_pItemContainerScroller = vgui::SETUP_PANEL( new vgui::ScrollableEditablePanel( this, m_pItemContainer, "itemcontainerscroller" ) );
	m_pButtonKV = NULL;
	m_pItemKV = NULL;
	m_pEquipLabelKV = NULL;
	m_pWeaponLabel = NULL;
	m_pEquipYourClassLabel = NULL;
	m_iClass = iClass;
	m_iSlot = iSlot;
	m_iSelected = 0;

	SetKeyBoardInputEnabled( true );
	SetMouseInputEnabled( true );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CItemSelectionPanel::~CItemSelectionPanel()
{
	if ( m_pButtonKV )
	{
		m_pButtonKV->deleteThis();
		m_pButtonKV = NULL;
	}
	if ( m_pItemKV )
	{
		m_pItemKV->deleteThis();
		m_pItemKV = NULL;
	}
	if ( m_pEquipLabelKV )
	{
		m_pEquipLabelKV->deleteThis();
		m_pEquipLabelKV = NULL;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "Resource/UI/ItemSelectionPanel.res" );

	m_pWeaponLabel = dynamic_cast<vgui::Label*>( FindChildByName("ItemSlotLabel") );
	m_pEquipYourClassLabel = dynamic_cast<vgui::Label*>( FindChildByName("EquipLabel") );

	m_pItemContainerScroller->GetScrollbar()->SetAutohideButtons( true );
	m_pCurrentlyEquippedLabel = dynamic_cast<vgui::Label*>( m_pItemContainer->FindChildByName("CurrentlyEquippedLabel") );
	m_pCurrentlyEquippedBackground = dynamic_cast<vgui::EditablePanel*>( m_pItemContainer->FindChildByName("CurrentlyEquippedBackground") );

	TFPlayerClassData_t *pData = GetPlayerClassData( m_iClass );
	SetDialogVariable( "loadoutclass", g_pVGuiLocalize->Find( pData->m_szLocalizableName ) );

	if ( m_pWeaponLabel )
	{
		m_pWeaponLabel->SetText( VarArgs( "#ItemSel_%s", g_szWeaponTypeSubstrings[m_iSlot] ) );
	}

	UpdateModelPanels();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::ApplySettings( KeyValues *inResourceData )
{
	BaseClass::ApplySettings( inResourceData );

	KeyValues *pItemKV = inResourceData->FindKey( "buttonskv" );
	if ( pItemKV )
	{
		if ( m_pButtonKV )
		{
			m_pButtonKV->deleteThis();
		}
		m_pButtonKV = new KeyValues("buttonkv");
		pItemKV->CopySubkeys( m_pButtonKV );
	}

	pItemKV = inResourceData->FindKey( "itemskv" );
	if ( pItemKV )
	{
		if ( m_pItemKV )
		{
			m_pItemKV->deleteThis();
		}
		m_pItemKV = new KeyValues("itemkv");
		pItemKV->CopySubkeys( m_pItemKV );
	}

	pItemKV = inResourceData->FindKey( "EquippedLabelKV" );
	if ( pItemKV )
	{
		if ( m_pEquipLabelKV )
		{
			m_pEquipLabelKV->deleteThis();
		}
		m_pEquipLabelKV = new KeyValues("equiplabelkv");
		pItemKV->CopySubkeys( m_pEquipLabelKV );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::PerformLayout( void ) 
{
	BaseClass::PerformLayout();

	// Need to lay these out before we start making item panels inside them
	m_pItemContainer->InvalidateLayout( true );
	m_pItemContainerScroller->InvalidateLayout( true );

	// Position the item panels
	for ( int i = 0; i < m_pItemPanels.Count(); i++ )
	{
		if ( m_pItemKV )
		{
			m_pItemPanels[i]->ApplySettings( m_pItemKV );
			m_pItemPanels[i]->InvalidateLayout();
		} 

		int iYDelta = m_pItemPanels[0]->GetTall() + m_iItemPanelYDelta;

		// Once we've setup our first item, we know how large to make the container
		if ( i == 0 )
		{
			m_pItemContainer->SetSize( m_pItemContainer->GetWide(), iYDelta * m_pItemPanels.Count() );
		}

		// Always indent the top one to make it look better.
		m_pItemPanels[i]->SetPos( m_iItemPanelXPos, m_iItemPanelYDelta + (iYDelta * i) );
	}

	// Position the equip buttons
	for ( int i = 0; i < m_pEquipButtons.Count(); i++ )
	{
		if ( m_pButtonKV )
		{
			m_pEquipButtons[i]->ApplySettings( m_pButtonKV );
		}

		int iX,iY;
		m_pItemPanels[i]->GetPos( iX, iY );
		iY += ((m_pItemPanels[i]->GetTall() - m_pEquipButtons[0]->GetTall()) * 0.5);
		m_pEquipButtons[i]->SetPos( m_iButtonXPos, iY );
	}

	// Position the currently equipped label
	if ( m_pCurrentlyEquippedLabel && m_pCurrentlyEquippedBackground )
	{
		m_pCurrentlyEquippedLabel->SetVisible( false );
		m_pCurrentlyEquippedBackground->SetVisible( false );

		for ( int i = 0; i < m_pItemPanels.Count(); i++ )
		{
			if ( !m_pItemPanels[i]->GetItem() )
				continue;

			CScriptCreatedItem *pCurItemData = InventoryManager()->GetItemInLoadoutForClass( m_iClass, m_iSlot );
			if ( pCurItemData->GetGlobalIndex() == m_pItemPanels[i]->GetItem()->GetGlobalIndex() )
			{
				int iX,iY;
				m_pCurrentlyEquippedLabel->GetPos( iX, iY );
				int iItemX,iItemY;
				m_pItemPanels[i]->GetPos( iItemX, iItemY );
				iY = iItemY + ((m_pItemPanels[i]->GetTall() - m_pCurrentlyEquippedLabel->GetTall()) * 0.5);
				m_pCurrentlyEquippedLabel->SetPos( iX, iY );
				m_pCurrentlyEquippedLabel->SetVisible( true );

				m_pEquipButtons[i]->SetText( "#Keep" );

				int iBgX,iBgY;
				iY = iItemY + ((m_pItemPanels[i]->GetTall() - m_pCurrentlyEquippedBackground->GetTall()) * 0.5);
				m_pCurrentlyEquippedBackground->GetPos( iBgX, iBgY );
				m_pCurrentlyEquippedBackground->SetPos( iBgX, iY );
				m_pCurrentlyEquippedBackground->SetVisible( true );
				break;
			}
		}
	}

	// Now that the container has been sized, tell the scroller to re-evaluate
	m_pItemContainerScroller->InvalidateLayout();

	// Force the class label to layout & resize, so we can align our title
	if ( m_pEquipYourClassLabel && m_pWeaponLabel )
	{
		m_pWeaponLabel->InvalidateLayout( true );
		m_pWeaponLabel->SizeToContents();
		int iXPos, iYPos;
		m_pWeaponLabel->GetPos( iXPos, iYPos );
		iXPos = (GetWide() - m_pWeaponLabel->GetWide()) * 0.5;
		m_pWeaponLabel->SetPos( iXPos, m_pWeaponLabel->GetTall() );
		m_pEquipYourClassLabel->SetPos( iXPos, iYPos - m_pEquipYourClassLabel->GetTall() );
	}

	CTFButton *pBackButton = dynamic_cast<CTFButton*>( FindChildByName( "BackButton" ) );
	int iWide, iTall, iContentWide, iContentTall;
	pBackButton->GetSize( iWide, iTall );
	pBackButton->GetContentSize( iContentWide, iContentTall );

	if ( iContentWide > iWide )
	{
		pBackButton->SizeToContents();
		pBackButton->SetTall( iTall );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::OnCommand( const char *command )
{
	if ( !Q_strnicmp( command, "back", 4 ) )
	{
		m_iSelected = 0;
		OnClose();
	}
	else if ( !Q_stricmp( command, "vguicancel" ) )
	{
		m_iSelected = 0;
		OnClose();
	}
	else if ( !Q_strnicmp( command, "item", 4 ) )
	{
		const char *pszNum = command+4;
		if ( pszNum && pszNum[0] )
		{
			int iWpn = atoi(pszNum);
			if ( iWpn >= 0 && iWpn < m_pEquipButtons.Count() )
			{
				m_iSelected = iWpn+1;
				OnClose();
			}
		}
	}
	else
	{
		engine->ClientCmd( const_cast<char *>( command ) );
	}

	BaseClass::OnCommand( command );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::OnClose( void )
{
	if ( m_iSelected <= 0 )
	{
		PostMessage( GetParent(), new KeyValues("SelectionReturned", "itemindex", m_iSelected ) );
	}
	else 
	{
		CScriptCreatedItem *pItemData = m_pItemPanels[m_iSelected-1]->GetItem();
		if ( pItemData && pItemData->IsValid() )
		{
			PostMessage( GetParent(), new KeyValues("SelectionReturned", "itemindex", pItemData->GetGlobalIndex() ) );
		}
	}

	BaseClass::OnClose();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::UpdateModelPanels( void )
{
	CUtlVector<CScriptCreatedItem*> pList;
	int iNumItems = InventoryManager()->GetAllUsableItemsForSlot( m_iClass, m_iSlot, &pList );

	int iButton = 0;
	for ( int i = 0; i < iNumItems; i++ )
	{
		SetButtonToItem( iButton, pList[i] );
		iButton++;
	}

	// Always leave a base item in the list
	CScriptCreatedItem *pBaseItem = InventoryManager()->GetBaseItemForClass( m_iClass, m_iSlot );
	if ( pBaseItem )
	{
		SetButtonToItem( iButton, pBaseItem );
		iButton++;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::SetButtonToItem( int iButton, CScriptCreatedItem *pItem )
{
	CItemModelPanel *pItemPanel;
	if ( iButton < m_pItemPanels.Count() )
	{
		pItemPanel = m_pItemPanels[iButton];
	}
	else
	{
		const char *pszCommand = VarArgs("itempanel%d",iButton);
		pItemPanel = new CItemModelPanel( m_pItemContainer, pszCommand );
		if ( m_pItemKV )
		{
			pItemPanel->ApplySettings( m_pItemKV );
		} 
		pItemPanel->MakeReadyForUse();
		m_pItemPanels.AddToTail( pItemPanel );

		pszCommand = VarArgs("item%d",iButton);
		CTFButton *pEquipButton = vgui::SETUP_PANEL( new CTFButton( m_pItemContainer, pszCommand, pszCommand, this, pszCommand ) );
		m_pEquipButtons.AddToTail( pEquipButton );
	}

	pItemPanel->SetItem( pItem );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CFullLoadoutPanel::CFullLoadoutPanel( vgui::Panel *parent ) : BaseClass(parent, PANEL_FULL_LOADOUT )
{
	SetParent( parent );

	// We don't want the gameui to delete us, or things get messy
	SetAutoDelete( false );

	// Use the client scheme
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFileEx( enginevgui->GetPanel( PANEL_CLIENTDLL ), "resource/ClientScheme.res", "ClientScheme");
	SetScheme(scheme);
	SetProportional( true );

	m_iCurrentClassIndex = TF_CLASS_UNDEFINED;
	m_iCurrentSlotIndex = -1;
	m_pPlayerModelPanel = NULL;
	m_pTitleLabel = NULL;
	m_pEquipYourClassLabel = NULL;
	m_pSelectionPanel = NULL;
	m_pBracketImage = NULL;

	for ( int i = 0; i < NUM_ITEM_PANELS_IN_LOADOUT; i++ )
	{
		m_pItemModelPanels[i] = vgui::SETUP_PANEL( new CItemModelPanel( this, VarArgs("modelpanel%d", i) ) );
	}

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( true );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CFullLoadoutPanel::~CFullLoadoutPanel()
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFullLoadoutPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "Resource/UI/FullLoadoutPanel.res" );

	m_pPlayerModelPanel = dynamic_cast<CBaseModelPanel*>( FindChildByName("classmodelpanel") );
	m_pTitleLabel = dynamic_cast<vgui::Label*>( FindChildByName("CharacterLoadout") );
	m_pEquipYourClassLabel = dynamic_cast<vgui::Label*>( FindChildByName("EquipLabel") );
	m_pBracketImage = dynamic_cast<vgui::ImagePanel*>( FindChildByName("BracketImage") );
	m_pNoItemsAvailableTitle = dynamic_cast<vgui::Label*>( FindChildByName("NoneAvailableTitle") );
	m_pNoItemsAvailableTitle2 = dynamic_cast<vgui::Label*>( FindChildByName("NoneAvailableTitle2") );
	m_pNoItemsAvailableReason = dynamic_cast<vgui::Label*>( FindChildByName("NoneAvailableReason") );

	for ( int i = 0; i < NUM_ITEM_PANELS_IN_LOADOUT; i++ )
	{
		m_pItemChangeButtons[i] = dynamic_cast<CTFButton*>( FindChildByName( VarArgs("ChangeButton%d",i) ) );
		m_pInventoryLabels[i] = dynamic_cast<vgui::Label*>( FindChildByName( VarArgs("InventoryCount%d",i) ) );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFullLoadoutPanel::PerformLayout( void ) 
{
	BaseClass::PerformLayout();

	// Force the class label to layout & resize, so we can align our title
	if ( m_pEquipYourClassLabel && m_pTitleLabel && m_pEquipYourClassLabel->IsVisible() )
	{
		m_pEquipYourClassLabel->InvalidateLayout( true );
		m_pEquipYourClassLabel->SizeToContents();
		int iXPos, iYPos;
		m_pEquipYourClassLabel->GetPos( iXPos, iYPos );
		iXPos = (GetWide() - m_pEquipYourClassLabel->GetWide()) * 0.5;
		m_pEquipYourClassLabel->SetPos( iXPos, m_pEquipYourClassLabel->GetTall() );
		m_pTitleLabel->SetPos( iXPos, iYPos - m_pTitleLabel->GetTall() );
	}

	int iVisibleButton = 0;
	for ( int i = 0; i < NUM_ITEM_PANELS_IN_LOADOUT; i++ )
	{
		if ( m_pItemModelPanels[i] )
		{
			bool bVisible = ( m_iCurrentClassIndex != TF_CLASS_UNDEFINED && m_pItemModelPanels[i]->HasItem() );
			m_pItemModelPanels[i]->SetVisible( bVisible );

			if ( bVisible )
			{
				int iCenter = GetWide() * 0.5;
				m_pItemModelPanels[i]->SetPos( iCenter + m_iItemXPosOffcenter, m_iItemYPos + (m_iItemYDelta * iVisibleButton) );
				m_pItemChangeButtons[i]->SetPos( iCenter + m_iButtonXPosOffcenter, m_iButtonYPos + (m_iButtonYDelta * iVisibleButton) );
				m_pInventoryLabels[i]->SetPos( iCenter + m_iButtonXPosOffcenter, m_iButtonYPos + (m_iButtonYDelta * iVisibleButton) + m_pItemChangeButtons[i]->GetTall() + YRES(2) );
				iVisibleButton++;
			}
		}
	}

	CTFButton *pBackButton = dynamic_cast<CTFButton*>( FindChildByName( "BackButton" ) );
	int iWide, iTall, iContentWide, iContentTall;
	pBackButton->GetSize( iWide, iTall );
	pBackButton->GetContentSize( iContentWide, iContentTall );

	if ( iContentWide > iWide )
	{
		pBackButton->SizeToContents();
		pBackButton->SetTall( iTall );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFullLoadoutPanel::ShowPanel(bool bShow)
{
	if ( bShow )
	{
		if ( m_pSelectionPanel )
		{
			m_pSelectionPanel->MarkForDeletion();
			m_pSelectionPanel = NULL;
		}

		m_iCurrentSlotIndex = TF_WPN_TYPE_PRIMARY;
		UpdateModelPanels();
		if ( m_pPlayerModelPanel )
		{
			m_pPlayerModelPanel->SetVisible( true );

			// Start by wielding the item in our first slot
			for ( int i = 0; i < NUM_ITEM_PANELS_IN_LOADOUT; i++ )
			{
				if ( m_pItemModelPanels[i] && m_pItemModelPanels[i]->HasItem() )
				{
					SetPlayerToHoldItemInSlot(i);
					break;
				}
			}
		}
	}
	
	SetVisible( bShow );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFullLoadoutPanel::SetPlayerToHoldItemInSlot( int iSlot )
{
	Assert( iSlot >= 0 && iSlot < NUM_ITEM_PANELS_IN_LOADOUT && m_pItemModelPanels[iSlot] && m_pItemModelPanels[iSlot]->HasItem() );

	if ( !m_pPlayerModelPanel || m_iCurrentClassIndex == TF_CLASS_UNDEFINED )
		return;

	const char *pszAttached = m_pItemModelPanels[iSlot]->GetItem()->GetPlayerDisplayModel();
	int iAnimSlot = m_pItemModelPanels[iSlot]->GetItem()->GetAnimationSlot();
	if ( iAnimSlot == -1 )
	{
		iAnimSlot = m_pItemModelPanels[iSlot]->GetItem()->GetLoadoutSlot();
	}

	TFPlayerClassData_t *pData = GetPlayerClassData( m_iCurrentClassIndex );
	m_pPlayerModelPanel->SetMDL( pData->GetModelName() );
	m_pPlayerModelPanel->ClearMergeMDLs();
	if ( pszAttached && pszAttached[0] )
	{
		m_pPlayerModelPanel->SetMergeMDL( pszAttached );
	}
	else
	{
		m_pPlayerModelPanel->ClearMergeMDLs();
	}
	int iAnim = m_pPlayerModelPanel->FindAnimByName( g_szWeaponTypeSubstrings[iAnimSlot] );
	m_pPlayerModelPanel->SetModelAnim( iAnim );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFullLoadoutPanel::OnCommand( const char *command )
{
	if ( !Q_strnicmp( command, "back", 4 ) )
	{
		PostMessage( GetParent()->GetParent()->GetParent(), new KeyValues("ClassUnselected") );
	}
	else if ( !Q_strnicmp( command, "change", 6 ) )
	{
		const char *pszNum = command+6;
		if ( pszNum && pszNum[0] )
		{
			int iSlot = atoi(pszNum);
			if ( iSlot >= 0 && iSlot < LOADOUT_POSITION_COUNT && m_iCurrentClassIndex != TF_CLASS_UNDEFINED )
			{
				if ( m_iCurrentSlotIndex != iSlot )
				{
					CScriptCreatedItem *pItemData = InventoryManager()->GetItemInLoadoutForClass( m_iCurrentClassIndex, iSlot );
					if ( pItemData && pItemData->IsValid() && m_pPlayerModelPanel )
					{
						m_iCurrentSlotIndex = iSlot;
					}
				}

				// Create the selection screen. It removes itself on close.
				m_pSelectionPanel = vgui::SETUP_PANEL( new CItemSelectionPanel( this, m_iCurrentClassIndex, iSlot ) );
				m_pSelectionPanel->MoveToFront();

				if ( m_pPlayerModelPanel )
				{
					m_pPlayerModelPanel->SetVisible( false );
				}

				PostMessage( GetParent(), new KeyValues("SelectionStarted") );
			}
		}
	}
	else
	{
		engine->ClientCmd( const_cast<char *>( command ) );
	}

	BaseClass::OnCommand( command );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFullLoadoutPanel::OnSelectionReturned( KeyValues *data )
{
	if ( data )
	{
		int iIndex = data->GetInt( "itemindex", -1 );
		if ( iIndex != 0 )
		{
			InventoryManager()->EquipItemInLoadout( m_iCurrentClassIndex, m_iCurrentSlotIndex, iIndex, NULL, true );

			IGameEvent *event = gameeventmanager->CreateEvent( "client_loadout_changed" );
			if ( event )
			{
				gameeventmanager->FireEventClientSide( event );
			}
		}

		UpdateModelPanels();

		SetPlayerToHoldItemInSlot( m_iCurrentSlotIndex );
	}

	PostMessage( GetParent(), new KeyValues("SelectionEnded") );
	OnCancelSelection();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFullLoadoutPanel::OnCancelSelection( void )
{
	if ( m_pSelectionPanel )
	{
		m_pSelectionPanel->MarkForDeletion();
		m_pSelectionPanel = NULL;
	}
	m_pPlayerModelPanel->SetVisible( true );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CFullLoadoutPanel::UpdateModelPanels( void )
{
	if ( m_iCurrentClassIndex == TF_CLASS_UNDEFINED )
		return;

	const char *pszAttached = NULL;

	TFPlayerClassData_t *pData = GetPlayerClassData( m_iCurrentClassIndex );
	if ( m_pPlayerModelPanel )
	{
		m_pPlayerModelPanel->SetMDL( pData->GetModelName() );
	}
	bool bItemsFound = false;

	// For now, fill them out with the local player's currently wielded items
	for ( int i = 0; i < NUM_ITEM_PANELS_IN_LOADOUT; i++ )
	{
		CScriptCreatedItem *pItemData = InventoryManager()->GetItemInLoadoutForClass( m_iCurrentClassIndex, i );
		m_pItemModelPanels[i]->SetItem( pItemData );

		if ( m_iCurrentSlotIndex == i && pItemData && pItemData->IsValid() )
		{
			pszAttached = pItemData->GetPlayerDisplayModel();
		}

		if ( m_pItemChangeButtons[i] )
		{
			CUtlVector<CScriptCreatedItem*> pList;
			int iNumItems = InventoryManager()->GetAllUsableItemsForSlot( m_iCurrentClassIndex, i, &pList );

			bool bVisible = iNumItems > 0;
			m_pItemChangeButtons[i]->SetEnabled( bVisible );
			m_pItemChangeButtons[i]->SetVisible( bVisible );
			m_pInventoryLabels[i]->SetVisible( bVisible );
			if ( bVisible )
			{
				bItemsFound = true;

				if ( iNumItems == 1 )
				{
					m_pInventoryLabels[i]->SetText( "#InventoryCountOne" );
				}
				else
				{
					wchar_t wzCount[10];
					_snwprintf( wzCount, ARRAYSIZE( wzCount ), L"%d", iNumItems );
					wchar_t	wTemp[32];
					g_pVGuiLocalize->ConstructString( wTemp, sizeof( wTemp ), g_pVGuiLocalize->Find("InventoryCountMany"), 1, wzCount );
					m_pInventoryLabels[i]->SetText( wTemp );
				}
			}
		}
	}

	m_pBracketImage->SetVisible( !bItemsFound );
	m_pNoItemsAvailableTitle->SetVisible( !bItemsFound );
	m_pNoItemsAvailableTitle2->SetVisible( !bItemsFound );
	m_pNoItemsAvailableReason->SetVisible( !bItemsFound );

	// PREITEMHACK: Only show Medic items for now
	if ( !bItemsFound )
	{
		if ( !ClassHasUnlockableWeapons( m_iCurrentClassIndex ) )
		{
			m_pNoItemsAvailableReason->SetText( "#NoItemsExistLong" );
		}
		else
		{
			m_pNoItemsAvailableReason->SetText( "#NoItemsFoundLong" );
		}
	}

	SetDialogVariable( "loadoutclass", g_pVGuiLocalize->Find( pData->m_szLocalizableName ) );

	// Now layout again to position our item buttons 
	InvalidateLayout();
}

