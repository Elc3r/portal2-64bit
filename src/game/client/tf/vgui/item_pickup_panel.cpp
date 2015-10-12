//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//

#include "cbase.h"
#include "vgui/IInput.h"
#include <vgui/IVGUI.h>
#include <vgui/IScheme.h>
#include "item_pickup_panel.h"
#include "character_info_panel.h"
#include "iclientmode.h"
#include "baseviewport.h"
#include "item_base.h"
#include "c_tf_player.h"
#include "gamestringpool.h"
#include "vgui_controls/TextImage.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/Button.h"
#include "persistent_item_system.h"
#include "ienginevgui.h"
#include "achievementmgr.h"
#include "fmtstr.h"

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CItemPickupPanel::CItemPickupPanel( Panel *parent ) : BaseClass( parent, PANEL_ITEM_PICKUP )
{
	// Character info is parented to the game UI panel
	vgui::VPANEL gameuiPanel = enginevgui->GetPanel( PANEL_GAMEUIDLL );
	SetParent( gameuiPanel );

	// We don't want the gameui to delete us, or things get messy
	SetAutoDelete( false );

	SetMoveable( false );
	SetSizeable( false );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFileEx( enginevgui->GetPanel( PANEL_CLIENTDLL ), "resource/ClientScheme.res", "ClientScheme");
	SetScheme(scheme);
	SetProportional( true );

	m_pNextButton = new vgui::Button( this, "NextButton", "#Next" );	
	m_pPrevButton = new vgui::Button( this, "PrevButton", "#Prev" );	
	m_pModelPanelsKV = NULL;

	for ( int i = 0; i < ITEMPICKUP_NUM_MODELPANELS; i++ )
	{
		m_aModelPanels[i] = new CItemModelPanel( this, VarArgs("modelpanel%d", i) );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CItemPickupPanel::~CItemPickupPanel()
{
	if ( m_pModelPanelsKV )
	{
		m_pModelPanelsKV->deleteThis();
		m_pModelPanelsKV = NULL;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemPickupPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "Resource/UI/ItemPickupPanel.res" );

	m_pItemsFoundLabel = dynamic_cast<vgui::Label*>(FindChildByName( "ItemsFoundLabel" ));
	m_pReasonLabel1 = dynamic_cast<vgui::Label*>(FindChildByName( "ReasonLabel1" ));
	m_pReasonLabel2 = dynamic_cast<vgui::Label*>(FindChildByName( "ReasonLabel2" ));
	m_pReasonLabel3 = dynamic_cast<vgui::Label*>(FindChildByName( "ReasonLabel3" ));

	for ( int i = 0; i < ITEMPICKUP_NUM_MODELPANELS; i++ )
	{
		m_aModelPanels[i]->SetPaintBackgroundType( 2 );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemPickupPanel::ApplySettings( KeyValues *inResourceData )
{
	BaseClass::ApplySettings( inResourceData );

	KeyValues *pModelKV = inResourceData->FindKey( "modelpanelskv" );
	if ( pModelKV )
	{
		if ( m_pModelPanelsKV )
		{
			m_pModelPanelsKV->deleteThis();
		}
		m_pModelPanelsKV = new KeyValues("modelpanelkv");
		pModelKV->CopySubkeys( m_pModelPanelsKV );

		for ( int i = 0; i < ITEMPICKUP_NUM_MODELPANELS; i++ )
		{
			m_aModelPanels[i]->ApplySettings( m_pModelPanelsKV );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemPickupPanel::PerformLayout( void ) 
{
	if ( GetVParent() )
	{
		int w,h;
		vgui::ipanel()->GetSize( GetVParent(), w, h );
		SetBounds(0,0,w,h);
	}

	BaseClass::PerformLayout();

	// Now lay out our model panels
	for ( int i = 0; i < ITEMPICKUP_NUM_MODELPANELS; i++ )
	{
		int iPos = (i - ITEMPICKUP_MODELPANEL_CENTER);
		int iXPos = (GetWide() * 0.5) + (iPos * m_iModelPanelSpacing) + (iPos * m_iModelPanelW) - (m_iModelPanelW * 0.5);
		m_aModelPanels[i]->SetBounds( iXPos, m_iModelPanelY, m_iModelPanelW, m_iModelPanelH );
		m_aModelPanels[i]->SetVisible( m_aModelPanels[i]->HasItem() );
	}

	if ( m_pReasonLabel1 && m_pReasonLabel1->IsVisible() )
	{
		// Stack them all up against the left
		m_pReasonLabel1->SizeToContents();
		m_pReasonLabel2->SizeToContents();
		m_pReasonLabel3->SizeToContents();

		// Get the width of a space
		int a,b,c;
		vgui::surface()->GetCharABCwide( m_pReasonLabel1->GetFont(), ' ', a, b, c );

		int iX, iY;
		m_pReasonLabel1->GetPos( iX, iY );
		m_pReasonLabel2->SetPos( iX + m_pReasonLabel1->GetWide() + a+b+c, iY );
		m_pReasonLabel2->GetPos( iX, iY );
		m_pReasonLabel3->SetPos( iX + m_pReasonLabel2->GetWide() + a+b+c, iY );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemPickupPanel::ShowPanel(bool bShow)
{
	if ( bShow )
	{
		// Start with the first item centered, and the rest off to the right.
		m_iSelectedItem = 0;
		UpdateModelPanels();
	}
	else
	{
		m_aItems.Purge();
	}

	SetMouseInputEnabled( bShow );
	SetVisible( bShow );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemPickupPanel::FireGameEvent( IGameEvent *event )
{
	const char * type = event->GetName();

	if ( Q_strcmp(type, "gameui_hidden") == 0 )
	{
		ShowPanel( false );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemPickupPanel::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "vguicancel" ) )
	{
		ShowPanel( false );

		// If we're connected to a game server, we also close the game UI.
		if ( engine->IsInGame() )
		{
			engine->ClientCmd_Unrestricted( "gameui_hide" );
		}
	}
	else if ( !Q_stricmp( command, "changeloadout" ) )
	{
		ShowPanel( false );

		// Open the loadout panel with the current class already selected
		CCharacterInfoPanel *pCharInfo = OpenCharInfoPanel();

		// If we're in the game, start with the current class selected
		C_TFPlayer *pLocalPlayer = C_TFPlayer::GetLocalTFPlayer();
		if ( pLocalPlayer )
		{
			pCharInfo->OpenLoadoutToClass( pLocalPlayer->GetPlayerClass()->GetClassIndex() );
		}
	}
	else if ( !Q_stricmp( command, "nextitem" ) )
	{
		m_iSelectedItem = clamp( m_iSelectedItem+1, 0, m_aItems.Count()-1 );
		UpdateModelPanels();
	}
	else if ( !Q_stricmp( command, "previtem" ) )
	{
		m_iSelectedItem = clamp( m_iSelectedItem-1, 0, m_aItems.Count()-1 );
		UpdateModelPanels();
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
void CItemPickupPanel::UpdateModelPanels( void )
{
	for ( int i = 0; i < ITEMPICKUP_NUM_MODELPANELS; i++ )
	{
		int iPos = (i - ITEMPICKUP_MODELPANEL_CENTER);
		int iItem = m_iSelectedItem + iPos;
		if ( iItem < 0 || iItem >= m_aItems.Count() )
		{
			m_aModelPanels[i]->SetItem( NULL );
			m_aModelPanels[i]->SetVisible( false );
			continue;
		}

		m_aModelPanels[i]->SetItem( m_aItems[iItem] );
		m_aModelPanels[i]->SetVisible( true );
	}

	// Enable next & prev buttons if there are other items to the sides
	bool bCanScrollRight = (m_iSelectedItem + 1) < m_aItems.Count();
	m_pNextButton->SetVisible( bCanScrollRight );
	m_pNextButton->SetEnabled( bCanScrollRight );
	bool bCanScrollLeft = ((m_iSelectedItem - 1) >= 0) && m_aItems.Count();
	m_pPrevButton->SetVisible( bCanScrollLeft );
	m_pPrevButton->SetEnabled( bCanScrollLeft );

	if ( m_pItemsFoundLabel )
	{
		if ( m_aItems.Count() > 1 )
		{
			m_pItemsFoundLabel->SetText( "#NewItemsAcquired" );
			SetDialogVariable( "numitems", m_aItems.Count() );
		}
		else
		{
			m_pItemsFoundLabel->SetText( "#NewItemAcquired" );
		}
	}

	SetDialogVariable( "selecteditem", m_iSelectedItem+1 );

	// Fill out the reason for the find
	// PREITEMHACK: Work backwards from the item to find the achievement
	if ( m_pReasonLabel1 )
	{
		m_pReasonLabel1->SetVisible( false );
		m_pReasonLabel2->SetVisible( false );
		m_pReasonLabel3->SetVisible( false );
		if ( m_aModelPanels[2]->HasItem() )
		{
			CScriptCreatedItem *pItem = m_aModelPanels[2]->GetItem();
			for ( int i = 0; i < NUM_UNLOCKABLE_WEAPONS; i++ )
			{
				if ( !Q_stricmp( g_pszUnlockableWeaponItemNames[i], pItem->GetStaticData()->m_pszDefinitionName ) )
				{
					CAchievementMgr *pAchievementMgr = dynamic_cast<CAchievementMgr *>( engine->GetAchievementMgr() );
					if ( pAchievementMgr )
					{
						CBaseAchievement *pAchievement = pAchievementMgr->GetAchievementByName( g_pszAchievementsForUnlockables[i], GET_ACTIVE_SPLITSCREEN_SLOT() );
						if ( pAchievement )
						{
							int iAchievementID = pAchievement->GetAchievementID();
							int iClass = floor((iAchievementID - 1000) / 100.0) + 1;
							Assert( iClass >= TF_FIRST_NORMAL_CLASS && iClass <= TF_LAST_NORMAL_CLASS );

							if ( iClass >= TF_FIRST_NORMAL_CLASS && iClass <= TF_LAST_NORMAL_CLASS )
							{
								// First label is the class name
								m_pReasonLabel1->SetText( g_pVGuiLocalize->Find( g_aPlayerClassNames[iClass] ) );

								// Second label is the highlighted achievement name
								const wchar_t *pchLocalizedAchievement = ACHIEVEMENT_LOCALIZED_NAME_FROM_STR( pAchievement->GetName() );
								if ( pchLocalizedAchievement )
								{
									m_pReasonLabel2->SetText( pchLocalizedAchievement );
								}

								// Third label is the "achievement earned" text
								m_pReasonLabel3->SetText( "#ItemAcquireReason_Achievement" );
								
								// Make them all visible
								m_pReasonLabel1->SetVisible( true );
								m_pReasonLabel2->SetVisible( true );
								m_pReasonLabel3->SetVisible( true );
								InvalidateLayout();
								break;
							}
						}
					}
				}
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemPickupPanel::AddItem( CScriptCreatedItem *pItem )
{
	m_aItems.AddToTail( pItem );

	if ( IsVisible() )
	{
		UpdateModelPanels();
		InvalidateLayout();
	}
}

static vgui::DHANDLE<CItemPickupPanel> g_ItemPickupPanel;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CItemPickupPanel *OpenItemPickupPanel( void )
{
	if (!g_ItemPickupPanel.Get())
	{
		g_ItemPickupPanel = vgui::SETUP_PANEL( new CItemPickupPanel( NULL ) );
		g_ItemPickupPanel->InvalidateLayout( false, true );
	}

	engine->ClientCmd_Unrestricted( "gameui_activate" );
	g_ItemPickupPanel->ShowPanel( true );

	return g_ItemPickupPanel;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CItemPickupPanel *GetItemPickupPanel( void )
{
	return g_ItemPickupPanel.Get();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void Test_ItemPickupPanel( const CCommand &args )
{
	C_TFPlayer *pLocalPlayer = C_TFPlayer::GetLocalTFPlayer();
	if ( !pLocalPlayer )
		return;

	CItemPickupPanel *pItemPanel = OpenItemPickupPanel();
	g_ItemPickupPanel->InvalidateLayout( false, true );

	// Find the item
	bool bAllItems = (args.ArgC() <= 1);
	for ( int i = bAllItems ? 0 : clamp( atoi(args[1]), 0, 2 ); i <= 2; i++ )
	{
		CBaseAttributableItem *pItem = dynamic_cast<CBaseAttributableItem *>( pLocalPlayer->Weapon_GetWeaponByType( i ) );
		if ( !pItem )
			continue;

		pItemPanel->AddItem( pItem->GetAttributeContainer()->GetItem() );

		if ( !bAllItems )
			break;
	}
}

ConCommand test_itempickuppanel( "test_itempickuppanel", Test_ItemPickupPanel, "Debugging tool to test the item pickup panel. Usage: test_itempickuppanel <weapon name>\n   <weapon id>: 0 = primary, 1 = secondary, 2 = melee.", FCVAR_CHEAT );
