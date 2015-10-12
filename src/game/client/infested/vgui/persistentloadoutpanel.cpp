#include "cbase.h"
#include <vgui_controls/PanelListPanel.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/PropertySheet.h>
#include <vgui/IVgui.h>
#include "PersistentLoadoutPanel.h"
#include "SelectedMarineListPanel.h"
#include "asw_persistent_marines.h"
#include "PersistentLoadoutGrid.h"
#include "PersistentLoadoutItemPanel.h"
#include "asw_inventory_manager.h"
#include "asw_marine_profile.h"
#include "ItemDescriptionPanel.h"
#include "ImageButton.h"
#include "asw_input.h"
#include <vgui/IInput.h>
#include <vgui/ILocalize.h>
#include "BriefingPropertySheet.h"
#include "BriefingPlayerList.h"
#include "SelectedMarineListPanel.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include "ForceReadyPanel.h"
#include "asw_gamerules.h"
#include "asw_shareddefs.h"
#include "controller_focus.h"
#include "c_asw_weapon.h"
#include "c_asw_ammo.h"
#include "asw_suit_upgrade_shared.h"
#include "RosterSkillButton.h"
#include "item_store_grid.h"
#include "c_asw_item_store.h"
#include "asw_doll_model_panel.h"
#include "ClassIcon.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


#define BACKPACK_SLOTS_PER_ROW 4
#define SUIT_UPGRADES_SLOTS_PER_ROW 6
#define STORE_SLOTS_PER_ROW 3


ConVar asw_money_gamble_free( "asw_money_gamble_free", "0", FCVAR_CHEAT, "Gamble as much as you want!" );
ConVar asw_money_weapon_dice_value( "asw_money_weapon_dice_value", "20", FCVAR_CHEAT, "Value needed on dice to earn a weapon for your class." );
ConVar asw_money_suitupgrade_dice_value( "asw_money_suitupgrade_dice_value", "25", FCVAR_CHEAT, "Value needed on dice to earn a suit upgrade for your class." );
ConVar asw_autoready( "asw_autoready", "0", FCVAR_CHEAT, "Players get auto readied" );
ConVar asw_autoready_time( "asw_autoready_time", "15.0f", FCVAR_CHEAT, "Time of doing nothing before you auto-ready." );

extern ConVar asw_use_item_identification;

vgui::DHANDLE<PersistentLoadoutPanel> g_hPersistentLoadoutPanel;
PersistentLoadoutPanel* GetPersistentLoadoutPanel()
{
	return g_hPersistentLoadoutPanel.Get();
}

PersistentLoadoutPanel::PersistentLoadoutPanel(vgui::Panel *parent, const char *name) : vgui::EditablePanel(parent, name)
{
	g_hPersistentLoadoutPanel = this;

	m_bSkipSkillPointsWarning = false;
	m_pDraggingLoadoutPanel = NULL;

	m_pStashPropertySheet = new vgui::PropertySheet( this, "PropertySheet" );

	m_pStashGroup = new vgui::EditablePanel( this, "StashGroup" );
	m_pLoadoutGroup = new vgui::EditablePanel( this, "LoadoutGroup" );
	m_pStoreGroup = new vgui::EditablePanel( this, "StoreGroup" );
	m_pGamblingGroup = new vgui::EditablePanel( this, "GamblingGroup" );
	m_pSkillsGroup = new vgui::EditablePanel( this, "SkillsGroup" );
	
	m_pStashPropertySheet->AddPage( m_pStashGroup, "Stash" );	// TODO: Localize
	m_pStashPropertySheet->AddPage( m_pStoreGroup, "Store" );	// TODO: Localize
	m_pStashPropertySheet->AddPage( m_pGamblingGroup, "Gamble" );	// TODO: Localize

	//m_pStashPropertySheet->DisablePage( "Store" );

	m_pBriefingPlayerList = new BriefingPlayerList( this, "BriefingPlayerList" );
	//m_pSelectedMarineListPanel = new SelectedMarineListPanel( this, "SelectedMarineList" );

	for ( int i = 0; i < ASW_EQUIPPED_SLOTS; i++ )
	{
		m_pEquippedWeaponSlot[ i ] = new PersistentLoadoutGrid( m_pLoadoutGroup, VarArgs( "EquippedWeaponSlot%d", i ), this );
		m_pEquippedWeaponSlot[ i ]->SetNumSlots( 1, 1, i );
	
		m_pInteractiveItemGrids.AddToTail( m_pEquippedWeaponSlot[ i ] );
	}
	
	m_pSkillLoadoutPanel = new SkillLoadoutPanel( m_pSkillsGroup, "SkillLoadoutPanel" );
	m_pSelectedSkillsLabel = new vgui::Label( m_pSkillsGroup, "SelectedSkillsLabel", "Selected Skills" );

	int iSlotsPerGrid = GetInventorySuitUpgradeSlots() / ASW_SUIT_UPGRADE_GRIDS;		// NOTE: assumes suit upgrade slots divide equally by the number of grids
	for ( int k = 0; k < ASW_SUIT_UPGRADE_GRIDS; k++ )
	{
		m_pPersistentSuitUpgrades[ k ] = new PersistentLoadoutGrid( m_pLoadoutGroup, VarArgs( "PersistentSuitUpgrades%d", k ), this );
		m_pPersistentSuitUpgrades[ k ]->m_flSlotScale = 1.0f;
		m_pPersistentSuitUpgrades[ k ]->SetNumSlots( iSlotsPerGrid, 1, GetStartInventorySuitUpgradeSlot() + iSlotsPerGrid * k );
		m_pPersistentSuitUpgrades[ k ]->UpdateSlots();
		for ( int i = 0; i < m_pPersistentSuitUpgrades[ k ]->GetNumItemPanels(); i++ )		// mark these item panels as suit upgrade slots, so the background shows up
		{
			PersistentLoadoutItemPanel *pItem = m_pPersistentSuitUpgrades[ k ]->GetItemPanel( i );
			if ( !pItem )
				continue;

			pItem->SetSuitUpgradeSlot( i + iSlotsPerGrid * k );
		}		

		m_pInteractiveItemGrids.AddToTail( m_pPersistentSuitUpgrades[ k ] );
	}

	m_pDollModelPanel = new CASW_Doll_Model_Panel( m_pLoadoutGroup, "DollModelPanel" );
	m_pDollModelPanel->SetZPos( 2 );

	m_pPlayerNameLabel = new vgui::Label( m_pLoadoutGroup, "PlayerNameLabel", "" );
	m_pMarineRankLabel = new vgui::Label( m_pLoadoutGroup, "MarineRankLabel", "" );
	m_pMarineClassIcon = new ClassIcon( m_pLoadoutGroup, "MarineClassIcon" );
	m_pHealthLabel = new vgui::Label( m_pLoadoutGroup, "HealthLabel", "" );
	m_pHealthNumberLabel = new vgui::Label( m_pLoadoutGroup, "HealthNumberLabel", "" );
	m_pProtectionLabel = new vgui::Label( m_pLoadoutGroup, "ProtectionLabel", "" );
	m_pProtectionNumberLabel = new vgui::Label( m_pLoadoutGroup, "ProtectionNumberLabel", "" );

	m_pBackpackPanelList = new vgui::PanelListPanel( m_pStashGroup, "BackpackPanelList" );	
	m_pStorePanelList = new vgui::PanelListPanel( m_pStoreGroup, "StorePanelList" );	

	m_pMoneyLabel = new vgui::Label( m_pLoadoutGroup, "MoneyLabel", "" );
	m_pMoneyImage = new vgui::ImagePanel( m_pLoadoutGroup, "MoneyImage" );
	m_iWager = ASW_MONEY_WAGER_MIN;
	m_iNumHeld = 0;
	m_iDiceTotal = 0;
	m_bRolled = false;
	m_flRollCompleteTime = 0.0f;

	char szBuffer[ 128 ];
	Q_snprintf( szBuffer, sizeof( szBuffer ), "Roll (%i)", m_iWager ); // TODO: Localize
	m_pRollButton = new vgui::Button( m_pGamblingGroup, "RollButton", szBuffer, this, "GambleRoll" );

	m_pKeepButton = new vgui::Button( m_pGamblingGroup, "KeepButton", "Cash In!", this, "GambleKeep" );

	char szHoldButtonName[ 128 ];
	Q_strncpy( szHoldButtonName, "Hold1", sizeof( szHoldButtonName ) );
	int nHoldButtonNumberIndex = Q_strlen( szHoldButtonName ) - 1;

	char szDiceName[ 128 ];
	Q_strncpy( szDiceName, "Dice1", sizeof( szDiceName ) );
	int nDiceNumberIndex = Q_strlen( szDiceName ) - 1;

	for ( int iDice = 0; iDice < PERSISTENT_LOADOUT_NUM_DICE; ++iDice )
	{
		szHoldButtonName[ nHoldButtonNumberIndex ] = '1' + iDice;
		m_pHold[ iDice ] = new vgui::Button( m_pGamblingGroup, szHoldButtonName, "X", this, szHoldButtonName );

		szDiceName[ nDiceNumberIndex ] = '1' + iDice;
		m_pDiceImage[ iDice ] = new vgui::ImagePanel( m_pGamblingGroup, szDiceName );
		m_pDiceImage[ iDice ]->SetMouseInputEnabled( false );

		m_bHold[ iDice ] = false;
	}

	DiceRoll( false );

	m_pStashLabel = new vgui::Label( m_pStashGroup, "StashLabel", "" );
	m_pStoreLabel = new vgui::Label( m_pStoreGroup, "StoreLabel", "" );
	m_pArmorEarnLabel = new vgui::Label( m_pGamblingGroup, "ArmorEarnLabel", "" );
	m_pWeaponEarnLabel = new vgui::Label( m_pGamblingGroup, "WeaponEarnLabel", "" );
	m_pRandomEarnLabel = new vgui::Label( m_pGamblingGroup, "RandomEarnLabel", "" );
	m_pDiceValueLabel = new vgui::Label( m_pGamblingGroup, "DiceValueLabel", "0" );

	m_pGamblePointer = new vgui::ImagePanel( m_pGamblingGroup, "GamblePointer" );
	m_pGambleAwardBar = new vgui::ImagePanel( m_pGamblingGroup, "GambleAwardBar" );

	m_pBeltLabel = new vgui::Label( m_pLoadoutGroup, "LoadoutLabel", "Loadout" );
	m_pPersistentBackpack = NULL;
	m_pItemDescriptionPanel = new CItemDescriptionPanel( this, "WorldItemDescriptionPanel" );
	m_pItemDescriptionPanel->SetZPos( 5 );
	m_pCompareItemDescriptionPanel = new CItemDescriptionPanel( this, "CompareItemDescriptionPanel" );
	m_pCompareItemDescriptionPanel->SetZPos( 5 );
	m_pDraggingItemDisplay = new PersistentLoadoutItemPanel( this, "DraggingItemPanel" );

	m_pTitle = new vgui::Label( this, "Title", "#asw_equipment" );
	m_pBackButton = new vgui::Button( this, "BackButton", "#asw_back", this, "Back" );
	m_pNextButton = new vgui::Button( this, "NextButton", "#asw_next", this, "Next" );
	m_pCheckImage = new vgui::ImagePanel( this, "ReadyCheckImage" );

	m_flNextTimeToSpendMoney = gpGlobals->curtime;
	m_flAutoReadyTime = gpGlobals->curtime + asw_autoready_time.GetFloat();
	m_bAllPlayersReady = false;

	InitBackpack();
	
	m_pInteractiveItemGrids.AddToTail( m_pPersistentBackpack );
	m_pInteractiveItemGrids.AddToTail( m_pPersistentStore );	

	vgui::ivgui()->AddTickSignal( GetVPanel(), 10 );

	SetVisible( false );

	if ( GetControllerFocus() )
	{
		GetControllerFocus()->AddToFocusList( m_pBackButton );
		GetControllerFocus()->AddToFocusList( m_pNextButton );
		GetControllerFocus()->AddToFocusList( m_pRollButton );
		GetControllerFocus()->AddToFocusList( m_pKeepButton );

		for ( int iDice = 0; iDice < PERSISTENT_LOADOUT_NUM_DICE; ++iDice )
		{
			GetControllerFocus()->AddToFocusList( m_pHold[ iDice ] );
		}
	}
}

PersistentLoadoutPanel::~PersistentLoadoutPanel()
{
	if ( GetControllerFocus() )
	{
		GetControllerFocus()->RemoveFromFocusList( m_pBackButton );
		GetControllerFocus()->RemoveFromFocusList( m_pNextButton );
		GetControllerFocus()->RemoveFromFocusList( m_pRollButton );
		GetControllerFocus()->RemoveFromFocusList( m_pKeepButton );

		for ( int iDice = 0; iDice < PERSISTENT_LOADOUT_NUM_DICE; ++iDice )
		{
			GetControllerFocus()->RemoveFromFocusList( m_pHold[ iDice ] );
		}
	}
}

void PersistentLoadoutPanel::SetVisible( bool state )
{
	BaseClass::SetVisible( state );

	m_flAutoReadyTime = gpGlobals->curtime + asw_autoready_time.GetFloat();
}

void PersistentLoadoutPanel::PerformLayout()
{
	SetBounds( 0, 0, ScreenWidth(), ScreenHeight() );

	m_pBackpackPanelList->SetVerticalBufferPixels( YRES( 2 ) );
	m_pBackpackPanelList->SetFirstColumnWidth( 0 );

	m_pStorePanelList->SetVerticalBufferPixels( YRES( 2 ) );
	m_pStorePanelList->SetFirstColumnWidth( 0 );
}

void PersistentLoadoutPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/PersistentLoadoutPanel.res" );

	m_pItemDescriptionPanel->SetVisible( false );
	m_pCompareItemDescriptionPanel->SetVisible( false );
}

void PersistentLoadoutPanel::OnTick()
{
	// set our bag to match the bag of the currently selected persistent marine
	if ( ASWPersistentMarines() && ASWPersistentMarines()->GetCurrentPersistentMarine() )
	{
		for ( int i = 0; i < ASW_EQUIPPED_SLOTS; i++ )
		{
			m_pEquippedWeaponSlot[ i ]->SetBag( BAG_MARINES_START + ASWPersistentMarines()->GetCurrentPersistentMarine()->GetPersistentMarineID() );
			m_pEquippedWeaponSlot[ i ]->SetVisible( true );
		}
		for ( int k = 0; k < ASW_SUIT_UPGRADE_GRIDS; k++ )
		{
			m_pPersistentSuitUpgrades[ k ]->SetBag( BAG_MARINES_START + ASWPersistentMarines()->GetCurrentPersistentMarine()->GetPersistentMarineID() );	// TODO: how to store suit upgrades
			m_pPersistentSuitUpgrades[ k ]->SetVisible( true );
		}
		
		m_pBeltLabel->SetVisible( true );
	}
	else
	{
		for ( int i = 0; i < ASW_EQUIPPED_SLOTS; i++ )
		{
			m_pEquippedWeaponSlot[ i ]->SetBag( BAG_BACKPACK );
			m_pEquippedWeaponSlot[ i ]->SetVisible( false );
		}
		for ( int k = 0; k < ASW_SUIT_UPGRADE_GRIDS; k++ )
		{
			m_pPersistentSuitUpgrades[ k ]->SetVisible( false );
		}
		m_pBeltLabel->SetVisible( false );
	}
}

void PersistentLoadoutPanel::UpdateStoreVisibility()
{
	C_ASW_Item_Store *pStore = GetLocalItemStore();
	bool bVisible = ( pStore != NULL );
	
	// TODO: move store/gambling under some common parent panel that we can just turn on/off
	m_pStorePanelList->SetVisible( bVisible );
	m_pRollButton->SetVisible( bVisible );
	m_pKeepButton->SetVisible( bVisible );
	m_pStoreLabel->SetVisible( bVisible );
	for ( int i = 0; i < PERSISTENT_LOADOUT_NUM_DICE; i++ )
	{
		m_pHold[i]->SetVisible( bVisible );
		m_pDiceImage[i]->SetVisible( bVisible );
	}
	m_pArmorEarnLabel->SetVisible( bVisible );
	m_pWeaponEarnLabel->SetVisible( bVisible );
	m_pRandomEarnLabel->SetVisible( bVisible );
	m_pDiceValueLabel->SetVisible( bVisible );
	m_pGamblePointer->SetVisible( bVisible );
	m_pGambleAwardBar->SetVisible( bVisible );

	// hide paper doll when store is up, for now
	//m_pDollModelPanel->SetMouseInputEnabled( !bVisible );
	//m_pDollModelPanel->SetVisible( !bVisible );
}

#pragma warning(push)
#pragma warning(disable:4706)
void PersistentLoadoutPanel::OnThink()
{
	UpdateReadyButton();
	UpdateDraggingItems();
	UpdateStoreVisibility();

	// see if we have the mouse over any item panels
	PersistentLoadoutItemPanel *pPanel = NULL;//
	for ( int i = 0; i < m_pInteractiveItemGrids.Count(); i++ )
	{
		if ( m_pInteractiveItemGrids[ i ] == m_pPersistentBackpack && m_pStashPropertySheet->GetActivePage() != m_pStashGroup )
		{
			// Don't pick panels from the stash if it's not showing
			continue;
		}

		pPanel = m_pInteractiveItemGrids[ i ]->GetItemPanelUnderCursor();
		if ( pPanel )
			break;
	}

	CASWScriptCreatedItem *pItem = NULL;
	if ( pPanel && pPanel->m_GlobalIndex != INVALID_ITEM_ID && !g_hSkillSelectionMenu.Get() )
	{
		if ( pPanel->m_bStoreItem )
		{
			C_ASW_Item_Store *pStore = GetLocalItemStore();
			if ( pStore )
			{
				pItem = static_cast<CASWScriptCreatedItem*>( pStore->GetScriptItem( pPanel->m_iBackendPosition ) );
			}
		}
		else
		{
			if ( ASWInventoryManager() && ASWInventoryManager()->GetLocalInventory() )
			{
				pItem = static_cast<CASWScriptCreatedItem*>( ASWInventoryManager()->GetLocalInventory()->GetInventoryItemByGlobalIndex( pPanel->m_GlobalIndex ) );
			}
		}
	}
	if ( pItem )
	{
		//m_pItemDescriptionPanel->SetItem( pItem );
		int x = 0, y = 0;
		pPanel->LocalToScreen( x, y );
		int px = x;// + YRES( 10 ); 
		int py = y + pPanel->GetTall() + YRES(1);
		bool bGrowUp = false;
		if ( y > ScreenHeight()/2 )
		{
			bGrowUp = true;
			py = y;
		}

		Vector vecComparePanel = Vector( 0, 0, 0 );

		bool bIsInStore = pPanel->m_bStoreItem;

		bool bShouldCompare = false;
		int iComparePanel = 0;
		if ( pPanel->m_GlobalIndex == m_pEquippedWeaponSlot[ 0 ]->GetItemPanel( 0 )->m_GlobalIndex )		// if mouse is over the first weapon, then show the second weapon
		{
			iComparePanel = 1;
		}
		else if ( pPanel->m_GlobalIndex == m_pEquippedWeaponSlot[ 1 ]->GetItemPanel( 0 )->m_GlobalIndex )		// if mouse is over the second weapon, show the first
		{
			iComparePanel = 0;
		}
		else if ( pItem->IsWeapon() || pItem->IsMeleeWeapon() )			// mouse is over a weapon not in the equipped slots
		{
			// we default to comparing to the first slot, so just check to see if this weapon matches the the type of the second slot
			const char *szThisWepType;
			const char *szOtherWepType;
			asw_item_scriptfile_data *pThisScriptData = pItem->GetASWStaticData();
			if ( pThisScriptData )
			{
				szThisWepType = pThisScriptData->m_pszItemClassname;
				CASWScriptCreatedItem *pOtherItem = static_cast<CASWScriptCreatedItem*>( ASWInventoryManager()->GetLocalInventory()->GetInventoryItemByGlobalIndex( m_pEquippedWeaponSlot[ 1 ]->GetItemPanel( 0 )->m_GlobalIndex ) );
				asw_item_scriptfile_data *pOtherScriptData = NULL;
				if ( pOtherItem && (pOtherScriptData = pOtherItem->GetASWStaticData()) )
				{
					szOtherWepType = pOtherScriptData->m_pszItemClassname;

					if ( !Q_strcmp (  szThisWepType  ,  szOtherWepType )  )
						iComparePanel = 1;
				}
			}
		}
		else if ( pItem->IsSuitUpgrade() )
		{
			asw_item_scriptfile_data *pScriptData = pItem->GetASWStaticData();
			if ( pScriptData )
			{
				KeyValues *pKV = pScriptData->pKVItem;
				if ( pKV )
				{
					// all items should have an item_type now
					pKV = pKV->FindKey( "item_type", false );
					if ( pKV )
					{
						for ( int i = SLOT_OFFSET_HELMET; i < ASW_SUIT_UPGRADE_SLOTS; i++ )
						{
							const char *szItemType = GetItemTypeForSuitSlot( (SuitSlotOffset_t) i );
							if ( pKV->FindKey( szItemType, false ) )
							{
								iComparePanel = i;
								break;
							}
						}
					}
				}
			}
		}

		CASWScriptCreatedItem * pItemCompare = NULL;
		if ( pItem->IsWeapon() && m_pEquippedWeaponSlot[ iComparePanel ]->GetItemPanel( 0 )->m_GlobalIndex != INVALID_ITEM_ID && 
			 ( pItemCompare = static_cast<CASWScriptCreatedItem*>( ASWInventoryManager()->GetLocalInventory()->GetInventoryItemByGlobalIndex( m_pEquippedWeaponSlot[ iComparePanel ]->GetItemPanel( 0 )->m_GlobalIndex ) ) ) 
			)
		{
			PersistentLoadoutItemPanel *pOtherPanel = m_pEquippedWeaponSlot[ iComparePanel ]->GetItemPanel( 0 );

			bShouldCompare = true;
			m_pItemDescriptionPanel->SetItemCompareTo( pItem, pItemCompare, bIsInStore );

			// set the compare panel's compare weapon
			m_pCompareItemDescriptionPanel->SetIsComparePanel( pItem, pItemCompare );

			if ( pOtherPanel )
			{
				int PosX = 0, PosY = 0;
				pOtherPanel->LocalToScreen( PosX, PosY );
				vecComparePanel.x = PosX + pOtherPanel->GetWide()/2;
				vecComparePanel.y = PosY + pOtherPanel->GetTall()/2;
			}
		}
		else if ( pItem->IsSuitUpgrade() )
		{
			PersistentLoadoutItemPanel *pOtherPanel = NULL;
			// find the panel for the relevant suit piece in either the left or right suit piece grid
			if ( iComparePanel >= m_pPersistentSuitUpgrades[ 0 ]->GetNumItemPanels() )
			{
				pOtherPanel = m_pPersistentSuitUpgrades[ 1 ]->GetItemPanel( iComparePanel - m_pPersistentSuitUpgrades[ 0 ]->GetNumItemPanels() );
			}
			else
			{
				pOtherPanel = m_pPersistentSuitUpgrades[ 0 ]->GetItemPanel( iComparePanel );
			}
			if ( pOtherPanel && ( pItemCompare = static_cast<CASWScriptCreatedItem*>( ASWInventoryManager()->GetLocalInventory()->GetInventoryItemByGlobalIndex( pOtherPanel->m_GlobalIndex ) ) ) && pItem != pItemCompare )
			{
				bShouldCompare = true;
				m_pItemDescriptionPanel->SetItemCompareTo( pItem, pItemCompare, bIsInStore );

				// set the compare panel's compare weapon
				m_pCompareItemDescriptionPanel->SetIsComparePanel( pItem, pItemCompare );
			}
			else
			{
				m_pCompareItemDescriptionPanel->SetVisible( false );
				m_pItemDescriptionPanel->SetItem( pItem, bIsInStore );
			}

			if ( pOtherPanel )
			{
				int PosX = 0, PosY = 0;
				pOtherPanel->LocalToScreen( PosX, PosY );
				vecComparePanel.x = PosX + pOtherPanel->GetWide()/2;
				vecComparePanel.y = PosY + pOtherPanel->GetTall()/2;	
			}
		}
		else
		{
			m_pCompareItemDescriptionPanel->SetVisible( false );
			m_pItemDescriptionPanel->SetItem( pItem, bIsInStore );
		}

		int iDescW, iDescH;
		m_pItemDescriptionPanel->GetSize( iDescW, iDescH );
		// if the panel anchor position is too far right (panel goes off the screen), move it back
		if ( px + iDescW > ScreenWidth() )
			px -= (px + iDescW) - ScreenWidth() - YRES(1);

		if ( bShouldCompare )
		{
			int iCompW, iCompH;
			m_pCompareItemDescriptionPanel->GetSize( iCompW, iCompH );
			
			int iOffsetY = -YRES(7);
			int iOffsetX = iDescW+YRES(1);

			// if the panel anchor position is too far right (panel goes off the screen), move it back
			if ( px + iDescW + iCompW > ScreenWidth() )
			{
				int iExtraX = iCompW;
				if ( iComparePanel == 0 ) //second equipped weapon
				{
					iOffsetX = -(iCompW+YRES(1));
					iExtraX = 0;
				}
				px -= (px + iDescW + iExtraX) - ScreenWidth();
			}

			m_pCompareItemDescriptionPanel->SetComparePanelPos( vecComparePanel );

			if ( bGrowUp )
			{
				iOffsetY = ( m_pCompareItemDescriptionPanel->GetTall() - m_pItemDescriptionPanel->GetTall() ) - YRES(7);
				//iOffset = -YRES(7);
			}
			m_pCompareItemDescriptionPanel->SetAnchor( px + iOffsetX, py + iOffsetY, bGrowUp );
			m_pCompareItemDescriptionPanel->SetVisible( true );
			//m_pInteractiveItemGrids[i] - Vector( x, y, 0 );
		}

		m_pItemDescriptionPanel->SetAnchor( px, py, bGrowUp );
		m_pItemDescriptionPanel->SetVisible( true );
	}
	

	if ( !pItem )
	{
		m_pItemDescriptionPanel->SetVisible( false );
		m_pCompareItemDescriptionPanel->SetVisible( false );
	}

	if ( ASWPersistentMarines() )
	{
		m_iDiceTotal = 0;

		if ( m_bRolled )
		{
			for ( int iDice = 0; iDice < PERSISTENT_LOADOUT_NUM_DICE; ++iDice )
			{
				if ( !m_bHold[ iDice ] )
				{
					// Don't count non held dice
					continue;
				}

				m_iDiceTotal += m_iDiceValue[ iDice ];
			}
		}

		bool bAwardsVisible = m_bRolled;
		int iMoney = ( asw_money_gamble_free.GetBool() ? 10000 : ASWPersistentMarines()->GetMoney() );

		char szBuff[ 128 ];
		Q_snprintf( szBuff, sizeof( szBuff ), "%i", iMoney );
		m_pMoneyLabel->SetText( szBuff );
		
		Q_snprintf( szBuff, sizeof( szBuff ), "%i - %i = Suit-Upgrade", asw_money_suitupgrade_dice_value.GetInt(), PERSISTENT_LOADOUT_NUM_DICE * 6 );
		m_pArmorEarnLabel->SetText( szBuff );
		m_pArmorEarnLabel->SetFgColor( ( m_iDiceTotal >= asw_money_suitupgrade_dice_value.GetInt() ? Color(255,255,255,255) : Color(255,0,0,255) ) );
		m_pArmorEarnLabel->SetVisible( bAwardsVisible );

		Q_snprintf( szBuff, sizeof( szBuff ), "%i - %i = Class Weapon", asw_money_weapon_dice_value.GetInt(), asw_money_suitupgrade_dice_value.GetInt() - 1 );
		m_pWeaponEarnLabel->SetText( szBuff );
		m_pWeaponEarnLabel->SetFgColor( ( m_iDiceTotal < asw_money_suitupgrade_dice_value.GetInt() && m_iDiceTotal >= asw_money_weapon_dice_value.GetInt() ? Color(255,255,255,255) : Color(255,0,0,255) ) );
		m_pWeaponEarnLabel->SetVisible( bAwardsVisible );

		Q_snprintf( szBuff, sizeof( szBuff ), "%i - %i = Nothing :(", 0, asw_money_weapon_dice_value.GetInt() - 1 );
		m_pRandomEarnLabel->SetText( szBuff );
		m_pRandomEarnLabel->SetFgColor( ( m_iDiceTotal < asw_money_weapon_dice_value.GetInt() ? Color(255,255,255,255) : Color(255,0,0,255) ) );
		m_pRandomEarnLabel->SetVisible( bAwardsVisible );

		Q_snprintf( szBuff, sizeof( szBuff ), "%i", m_iDiceTotal );
		m_pDiceValueLabel->SetText( szBuff );
		m_pDiceValueLabel->SetVisible( bAwardsVisible );

		int nAwardBarX, nAwardBarY;
		m_pGambleAwardBar->GetPos( nAwardBarX, nAwardBarY );
		m_pGambleAwardBar->SetVisible( bAwardsVisible );

		m_pGamblePointer->SetPos( nAwardBarX + m_pGamblePointer->GetWide() * 1.3f, nAwardBarY + m_pGambleAwardBar->GetTall() - m_pGambleAwardBar->GetTall() * ( static_cast<float>( MAX( m_iDiceTotal, 5 ) - 5 ) / ( PERSISTENT_LOADOUT_NUM_DICE * 6 - 5 ) ) - m_pGamblePointer->GetTall() * 0.5f );
		m_pGamblePointer->SetVisible( bAwardsVisible );

		Q_snprintf( szBuff, sizeof( szBuff ), "Roll (%i)", m_iWager ); // TODO: Localize
		m_pRollButton->SetText( szBuff );

		if ( iMoney >= m_iWager )
		{
			m_pMoneyLabel->SetFgColor( Color(255,255,255,255) );
		}
		else
		{
			m_pMoneyLabel->SetFgColor( Color(255,0,0,255) );
		}

		for ( int iDice = 0; iDice < PERSISTENT_LOADOUT_NUM_DICE; ++iDice )
		{
			if ( m_bHold[ iDice ] )
			{
				m_pDiceImage[ iDice ]->SetDrawColor( Color( 255, 255, 0, 255 ) );
			}
			else if ( m_pHold[ iDice ]->IsArmed() )
			{
				m_pDiceImage[ iDice ]->SetDrawColor( Color( 255, 255, 255, 255 ) );
			}
			else
			{
				m_pDiceImage[ iDice ]->SetDrawColor( Color( 160, 160, 160, 255 ) );
			}
		}

		m_pRollButton->SetEnabled( iMoney >= m_iWager && m_iNumHeld < PERSISTENT_LOADOUT_NUM_DICE );
		m_pKeepButton->SetEnabled( m_bRolled && m_iDiceTotal >= asw_money_weapon_dice_value.GetInt() );

		for ( int iDice = 0; iDice < PERSISTENT_LOADOUT_NUM_DICE; ++iDice )
		{
			m_pHold[ iDice ]->SetEnabled( m_bRolled );
		}

		if ( m_flRollCompleteTime != 0.0f )
		{
			if ( gpGlobals->curtime >= m_flRollCompleteTime )
			{
				DiceRoll( true );
				m_flRollCompleteTime = 0.0f;

				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Appear" );
			}
			else
			{
				DiceRoll( false );
			}
		}
	}

	// Check if we should auto ready them
	if ( asw_autoready.GetBool() && gpGlobals->curtime >= m_flAutoReadyTime )
	{
		// They're not fiddling... ready them!
		AutoReady( true );
	}

	// Play sound effect when all players are ready
	bool bAllPlayersReady = ASWGameResource()->AreAllOtherPlayersReady( ASWGameResource()->GetLeader()->entindex() );

	if ( ASWGameResource()->AreThereOtherPlayers( ASWGameResource()->GetLeader()->entindex() ) && m_bAllPlayersReady != bAllPlayersReady )
	{
		if ( !m_bAllPlayersReady )
		{
			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "wildcat.Selection1" );
		}

		m_bAllPlayersReady = bAllPlayersReady;
	}

	CASW_Marine_Profile *pCurrentProfile = ASWPersistentMarines()->GetCurrentPersistentMarine();
	if ( pCurrentProfile )
	{
		//m_pDollModelPanel->SetVisible( asw_portrait_3D_face.GetBool() );
		m_pDollModelPanel->InitFromProfile( pCurrentProfile );

		C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
		if ( pPlayer )
		{
			m_pPlayerNameLabel->SetText( pPlayer->GetPlayerName() );
		}

		// update info about the marine
		wchar_t wszNum[ 16 ];
		g_pVGuiLocalize->ConvertANSIToUnicode( VarArgs( "%d", pCurrentProfile->GetLevel() ), wszNum, sizeof( wszNum ) );

		wchar_t wbuffer[128];
		g_pVGuiLocalize->ConstructString( wbuffer, sizeof(wbuffer),
			g_pVGuiLocalize->Find( "#asw_doll_rank_class" ), 2, wszNum,
			g_pVGuiLocalize->Find( GetMarineClassString( pCurrentProfile->GetMarineClass() ) ) );
		
		m_pMarineRankLabel->SetText( wbuffer );
		m_pMarineClassIcon->SetClass( pCurrentProfile->GetMarineClass() );
		float flHealth = pCurrentProfile->GetMaxHealth();
		// TODO: Add in health bonuses from equipment
		//CALL_ATTRIB_HOOK_INT( iHealth, mod_health );
		

		// go through all equip and add up protection/health values
		float flTotalProtection = 0;
		int iBag = BAG_MARINES_START + pCurrentProfile->GetPersistentMarineID();
		CBagInventory *pInventory = ASWInventoryManager()->GetMarineInventory( iBag - BAG_MARINES_START );
		if ( pInventory )
		{
			for ( int i = GetStartInventoryEquipSlot(); i <= GetEndInventoryEquipSlot(); i++ )
			{
				CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>( pInventory->GetItemByPosition( ASWInventoryManager()->GetBackendPositionFor( iBag, i ) ) );
				if ( pItem )
				{
					flTotalProtection += pItem->GetAppliedAttributeValue( pItem->GetBaseArmorValue(), "mod_armor" );
					flHealth = pItem->GetAppliedAttributeValue( flHealth, "mod_health" );
				}
			}
			for ( int i = GetStartInventorySuitUpgradeSlot(); i <= GetEndInventorySuitUpgradeSlot(); i++ )
			{
				CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>( pInventory->GetItemByPosition( ASWInventoryManager()->GetBackendPositionFor( iBag, i ) ) );
				if ( pItem )
				{
					flTotalProtection += pItem->GetAppliedAttributeValue( pItem->GetBaseArmorValue(), "mod_armor" );
					flHealth = pItem->GetAppliedAttributeValue( flHealth, "mod_health" );
				}
			}
		}

		int iValue = flTotalProtection;
		bool bInteger = ( iValue == flTotalProtection );
		if ( bInteger )
		{
			m_pProtectionNumberLabel->SetText( VarArgs( "%d", (int) flTotalProtection ) );
		}
		else
		{
			m_pProtectionNumberLabel->SetText( VarArgs( "%.1f", flTotalProtection ) );
		}

		iValue = flHealth;
		bInteger = ( iValue == flHealth );
		if ( bInteger )
		{
			m_pHealthNumberLabel->SetText( VarArgs( "%d", (int) flHealth ) );
		}
		else
		{
			m_pHealthNumberLabel->SetText( VarArgs( "%.1f", flHealth ) );
		}
	}
}
#pragma warning(pop)

void PersistentLoadoutPanel::OnCommand(const char* command)
{
	if ( !stricmp(command, "GambleRoll" ) )
	{
		m_flRollCompleteTime = gpGlobals->curtime + 0.75f;

		if ( !asw_money_gamble_free.GetBool() )
		{
			ASWPersistentMarines()->SpendMoney( m_iWager );
		}

		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASW_Loot.Identify" );	

		// They're fiddling... unready them!
		AutoReady( false );
	}
	if ( !stricmp(command, "GambleKeep" ) )
	{
		if ( gpGlobals->curtime >= m_flNextTimeToSpendMoney && ASWPersistentMarines() )
		{
			// Make me a random item!
			if ( m_iDiceTotal >= asw_money_suitupgrade_dice_value.GetInt() )
			{
				engine->ClientCmd( VarArgs( "cl_purchase_suitupgrade" ) );
			}
			else if ( m_iDiceTotal >= asw_money_weapon_dice_value.GetInt() )
			{
				engine->ClientCmd( VarArgs( "cl_purchase_weapon" ) );
			}
			else
			{
				// Nothing!
				//engine->ClientCmd( VarArgs( "cl_purchase_generic" ) );
			}

			m_iDiceTotal = 0;
			m_bRolled = false;

			for ( int iDice = 0; iDice < PERSISTENT_LOADOUT_NUM_DICE; ++iDice )
			{
				m_bHold[ iDice ] = false;
			}

			WagerUpdate();

			m_flNextTimeToSpendMoney = gpGlobals->curtime + 1.0f;
		}

		// They're fiddling... unready them!
		AutoReady( false );
	}
	else if ( StringHasPrefix( command, "Hold" ) )
	{
		int nNumberIndex = Q_strlen( command ) - 1;
		int nHold = command[ nNumberIndex ] - '1';

		m_bHold[ nHold ] = !m_bHold[ nHold ];

		WagerUpdate();

		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );

		// They're fiddling... unready them!
		AutoReady( false );
	}
	else if ( !Q_stricmp( command, "SkillLoadoutPanelInteraction" ) )
	{
		// They're fiddling... unready them!
		AutoReady( false );
	}
	else if ( !Q_stricmp( command, "Next" ) )
	{
		ReadyButtonClicked();

		C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
		if ( player )
		{
			// They're fiddling
			m_flAutoReadyTime = gpGlobals->curtime + asw_autoready_time.GetFloat();
		}
	}
	else if ( !Q_stricmp( command, "Back" ) )
	{
		BriefingPropertySheet *pParent = dynamic_cast<BriefingPropertySheet*>( GetParent() );
		if ( pParent )
		{
			pParent->SetActivePage( pParent->GetPage( pParent->FindPage( this ) - 1 ) );
		}
	}

	BaseClass::OnCommand(command);
}

// add one row until we cover the max backpack slots
void PersistentLoadoutPanel::InitBackpack()
{
	if ( !ASWInventoryManager() )
		return;

	m_pPersistentBackpack = new PersistentLoadoutGrid( this, "backpackrow", this );
	m_pPersistentBackpack->SetNumSlots( ASWInventoryManager()->GetMaxBackpackSlots(), BACKPACK_SLOTS_PER_ROW, 0 );
	m_pPersistentBackpack->SetBag( BAG_BACKPACK );
	m_pBackpackPanelList->AddItem( NULL, m_pPersistentBackpack );

	m_pPersistentStore = new ItemStoreGrid( this, "storerow", this );
	m_pStorePanelList->AddItem( NULL, m_pPersistentStore );

	// Clear out the store and repopulate it with goodies!
	engine->ClientCmd( VarArgs( "item_populate_store" ) );
}

void PersistentLoadoutPanel::StartedDraggingLoadoutPanel( PersistentLoadoutItemPanel *pPanel )
{
	if ( !pPanel )
		return;

	if ( !pPanel || pPanel->m_GlobalIndex == INVALID_ITEM_ID )
		return;

	m_pDraggingItemDisplay->SetItem( NULL );
	m_pDraggingLoadoutPanel = pPanel;
}

void PersistentLoadoutPanel::UpdateDraggingItems()
{
	if ( m_pDraggingLoadoutPanel && ASWInventoryManager() && ASWInventoryManager()->GetLocalInventory() )
	{
		// They're fiddling... unready them!
		AutoReady( false );

		m_pDraggingItemDisplay->SetVisible( true );
		CASWScriptCreatedItem *pItem = NULL;
		if ( m_pDraggingLoadoutPanel->m_bStoreItem )
		{
			C_ASW_Item_Store *pStore = GetLocalItemStore();
			if ( pStore )
			{
				pItem = static_cast<CASWScriptCreatedItem*>( pStore->GetScriptItem( m_pDraggingLoadoutPanel->m_iBackendPosition ) );
			}
		}
		else
		{
			pItem = static_cast<CASWScriptCreatedItem*>( ASWInventoryManager()->GetLocalInventory()->GetInventoryItemByGlobalIndex( m_pDraggingLoadoutPanel->m_GlobalIndex ) );
		}

		// notify equipped slots of the item we're dragging
		for ( int i = 0; i < ASW_EQUIPPED_SLOTS; i++ )
		{
			m_pEquippedWeaponSlot[i]->OnUpdateDraggedItem( pItem );
		}
		for ( int i = 0; i < ASW_SUIT_UPGRADE_GRIDS; i++ )
		{
			m_pPersistentSuitUpgrades[i]->OnUpdateDraggedItem( pItem );
		}

		if ( !pItem )
			return;

		m_pDraggingItemDisplay->SetItem( pItem );				

		int mx, my, ux, uy;
		mx = 1;
		my = 1;
		bool bHideCursor = false;
		if ( !vgui::surface()->IsCursorVisible() )
		{
			vgui::surface()->SetCursor( vgui::dc_arrow );
			bHideCursor = true;
		}
		ASWInput()->GetSimulatedFullscreenMousePos( &mx, &my, &ux, &uy );
		if ( bHideCursor )
		{
			vgui::surface()->SetCursor( vgui::dc_none );
		}
		int w, h;
		m_pDraggingItemDisplay->GetSize( w, h );
		int x = 0, y = 0;
		LocalToScreen( x, y );
		m_pDraggingItemDisplay->SetPos( ( mx -w * 0.5f ) - x, ( my - h * 0.5f ) - y );

		if ( !vgui::input()->IsMouseDown( MOUSE_LEFT ) )
		{
			// give each panel a chance to handle the released item
			for ( int i = 0; i < m_pInteractiveItemGrids.Count(); i++ )
			{
				if ( m_pInteractiveItemGrids[i]->FinishedDraggingItem( m_pDraggingLoadoutPanel ) )
					break;
			}
			m_pDraggingLoadoutPanel = NULL;
		}
	}
	else
	{
		m_pDraggingItemDisplay->SetVisible( false );

		// notify equipped slots of the item we're dragging
		for ( int i = 0; i < ASW_EQUIPPED_SLOTS; i++ )
		{
			m_pEquippedWeaponSlot[i]->OnUpdateDraggedItem( NULL );
		}
		for ( int i = 0; i < ASW_SUIT_UPGRADE_GRIDS; i++ )
		{
			m_pPersistentSuitUpgrades[i]->OnUpdateDraggedItem( NULL );
		}
	}
}

void PersistentLoadoutPanel::UpdateReadyButton()
{
	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player)
		return;

	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	bool bLeader = false; //(player == pGameResource->GetLeader());
	if ( bLeader )
	{
		m_pNextButton->SetText( "#asw_button_start" );
		m_pCheckImage->SetVisible( false );
	}
	else
	{
		int iSecondsTillAutoReady = ( m_flAutoReadyTime - gpGlobals->curtime ) + 1.0f;

		bool bReady = pGameResource->IsPlayerReady( player );
		if ( bReady )
		{
			m_pCheckImage->SetImage( "swarm/HUD/TickBoxTicked" );
			m_pNextButton->SetText( "#asw_button_ready" );
		}
		else
		{
			m_pCheckImage->SetImage( "swarm/HUD/TickBoxEmpty" );

			// Show how many seconds are left on the auto ready
			wchar_t *pReadyText = g_pVGuiLocalize->Find( "#asw_button_ready" );

			if ( pReadyText )
			{
				if ( !asw_autoready.GetBool() || iSecondsTillAutoReady <= 0 )
				{
					m_pNextButton->SetText( pReadyText );
				}
				else
				{
					char szNum[ 16 ];
					Q_snprintf( szNum, sizeof( szNum ), "%i", iSecondsTillAutoReady );

					wchar_t wszNum[ 16 ];
					g_pVGuiLocalize->ConvertANSIToUnicode( szNum, wszNum, sizeof( wszNum ) );

					wchar_t wszBuff[ 256 ];
					g_pVGuiLocalize->ConstructString( wszBuff, sizeof( wszBuff ), L"%s1 (%s2)", 2, pReadyText, wszNum );
					m_pNextButton->SetText( wszBuff );
				}
			}
		}
		m_pCheckImage->SetVisible( true );
	}	
}

extern ConVar asw_skill_points_warning;

void PersistentLoadoutPanel::ReadyButtonClicked()
{
	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player || !ASWGameResource())
		return;

	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if ( !pGameResource )
		return;

	bool bLeader = false; //(player == pGameResource->GetLeader());

	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );

	if ( bLeader )
	{
		if ( pGameResource->AreAllOtherPlayersReady( player->entindex() ) )
		{			
			player->StartReady();
		}
		else
		{
			// check for force ready
			engine->ClientCmd( "cl_wants_start" ); // notify other players that we're waiting on them
			new ForceReadyPanel( this, "ForceReady", "#asw_force_startm", ASW_FR_BRIEFING );
			return;
		}
	}
	else
	{
		player->StartReady();
	}
}

void PersistentLoadoutPanel::PlayInventoryEffect( int iBag, int iSlot, int iEffect )
{
	if ( iBag != BAG_BACKPACK )
		return;

	PersistentLoadoutItemPanel* pItem = m_pPersistentBackpack-> GetItemPanel( iSlot );
	if ( !pItem )
		return;

	pItem->FlashNewItem();
}

void PersistentLoadoutPanel::AutoReady( bool bReady )
{
	// auto ready disabled for now
	return;

	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if ( player )
	{
		player->StartReady( bReady );
		m_flAutoReadyTime = gpGlobals->curtime + asw_autoready_time.GetFloat();
	}
}

void PersistentLoadoutPanel::WagerUpdate( void )
{
	m_iNumHeld = 0;

	int nXPos, nYPos;
	m_pKeepButton->GetPos( nXPos, nYPos );

	nYPos = nYPos + m_pKeepButton->GetTall();

	for ( int iDice = 0; iDice < PERSISTENT_LOADOUT_NUM_DICE; ++iDice )
	{
		if ( m_bHold[ iDice ] )
		{
			int nDiceXPos, nDiceYPos;
			m_pHold[ iDice ]->GetPos( nDiceXPos, nDiceYPos );
			m_pHold[ iDice ]->SetPos( nDiceXPos, nYPos + m_pHold[ iDice ]->GetTall() );
			m_pHold[ iDice ]->SetText( "H" );

			m_pDiceImage[ iDice ]->SetPos( nDiceXPos, nYPos + m_pHold[ iDice ]->GetTall() );

			++m_iNumHeld;
		}
		else
		{
			int nDiceXPos, nDiceYPos;
			m_pHold[ iDice ]->GetPos( nDiceXPos, nDiceYPos );
			m_pHold[ iDice ]->SetPos( nDiceXPos, nYPos );
			m_pHold[ iDice ]->SetText( "X" );

			m_pDiceImage[ iDice ]->SetPos( nDiceXPos, nYPos );
		}
	}

	m_iWager = m_iNumHeld * ( ASW_MONEY_WAGER_MIN / 2 ) + ASW_MONEY_WAGER_MIN;
}

void PersistentLoadoutPanel::DiceRoll( bool bReal )
{
	char szDiceImageName[ 128 ];
	Q_strncpy( szDiceImageName, "swarm/Briefing/dice01", sizeof( szDiceImageName ) );
	int nDiceImageNumberIndex = Q_strlen( szDiceImageName ) - 1;

	for ( int iDice = 0; iDice < PERSISTENT_LOADOUT_NUM_DICE; ++iDice )
	{
		if ( m_bHold[ iDice ] )
		{
			// Don't roll held dice
			continue;
		}

		m_iDiceValue[ iDice ] = RandomInt( 1, 6 );

		szDiceImageName[ nDiceImageNumberIndex ] = '0' + m_iDiceValue[ iDice ];
		m_pDiceImage[ iDice ]->SetImage( szDiceImageName );
	}

	if ( bReal )
	{
		m_bRolled = true;
	}
}



void cc_edit_loadout_panel( const CCommand &args )
{
	if ( !GetPersistentLoadoutPanel() )
		return;

	GetPersistentLoadoutPanel()->ActivateBuildMode();
}
ConCommand edit_loadout_panel( "edit_loadout_panel", cc_edit_loadout_panel, "Edits loadout panel with build mode", FCVAR_CHEAT );