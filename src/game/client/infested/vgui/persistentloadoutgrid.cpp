#include "cbase.h"
#include "asw_inventory_manager.h"
#include "PersistentLoadoutGrid.h"
#include "PersistentLoadoutItemPanel.h"
#include "PersistentLoadoutPanel.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "c_asw_item_store.h"
#include "asw_persistent_marines.h"
#include "hud_basechat.h"
#include "asw_marine_profile.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_persistent_marines;
extern ConVar asw_money_gamble_free;

PersistentLoadoutGrid::PersistentLoadoutGrid( vgui::Panel *parent, const char *name, PersistentLoadoutPanel *pPersistentLoadoutPanel ) : BaseClass( parent, name )
{
	m_iNumSlots = 5;
	m_iNumSlotsPerRow = 5;
	m_iBag = BAG_BACKPACK;
	m_iSlotOffset = 0;
	m_pPersistentLoadoutPanel = pPersistentLoadoutPanel;
	m_flSlotScale = 0.75f;
}

PersistentLoadoutGrid::~PersistentLoadoutGrid()
{

}

void PersistentLoadoutGrid::PerformLayout()
{
	// layout children first
	int w = m_iBorder;
	int h = m_iBorder;
	for ( int i = 0 ; i < m_pItemPanel.Count() ; i++ )
	{
		m_pItemPanel[i]->InvalidateLayout( true );
		m_pItemPanel[i]->GetSize( w, h );
		int row = i / m_iNumSlotsPerRow;
		int column = i - row * m_iNumSlotsPerRow;
		m_pItemPanel[i]->SetPos( column * ( w + m_iSpacing ) + m_iBorder, row * ( h + m_iSpacing ) + m_iBorder );
	}
	int rows = ceil( (float) m_iNumSlots / (float) m_iNumSlotsPerRow );
	SetSize( m_iBorder + m_iNumSlotsPerRow * ( w + m_iSpacing ) - m_iSpacing + m_iBorder, m_iBorder + ( h + m_iSpacing ) * rows - m_iSpacing + m_iBorder );
}

void PersistentLoadoutGrid::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 2 );
	SetBgColor( GetSchemeColor( "LoadoutGrid.BgColor", Color( 55, 54, 52, 255 ) , pScheme ) );
}

void PersistentLoadoutGrid::OnThink()
{
	UpdateSlots();
}

void PersistentLoadoutGrid::UpdateSlots()
{
	if ( !ASWInventoryManager() )
		return;

	CBagInventory *pInventory = NULL;
	if ( m_iBag == BAG_BACKPACK )
	{
		pInventory = ASWInventoryManager()->GetLocalBackpack();
	}
	else if ( m_iBag == BAG_STORE )
	{
		pInventory = ASWInventoryManager()->GetLocalStore();
	}
	else
	{
		pInventory = ASWInventoryManager()->GetMarineInventory( m_iBag - BAG_MARINES_START );
	}

	for ( int i = 0; i < m_iNumSlots; i++ )
	{
		if ( m_pItemPanel.Count() <= i )
		{
			PersistentLoadoutItemPanel *pPanel = new PersistentLoadoutItemPanel( this, "PersistentLoadoutItemPanel" );
			pPanel->m_pPersistentLoadoutPanel = m_pPersistentLoadoutPanel;
			if ( m_bSquareSlots )
			{
				pPanel->m_bZoomSquare = true;
			}
			pPanel->m_flScale = m_flSlotScale;
			m_pItemPanel.AddToTail( pPanel );
		}
	}

	if ( !pInventory )
		return;

	for ( int i = 0; i < m_iNumSlots; i++ )
	{
		m_pItemPanel[i]->SetBackendPosition( ASWInventoryManager()->GetBackendPositionFor( m_iBag, i + m_iSlotOffset ) );
		if ( pInventory )
		{
			CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>( pInventory->GetItemByPosition( ASWInventoryManager()->GetBackendPositionFor( m_iBag, i + m_iSlotOffset ) ) );
			m_pItemPanel[i]->SetItem( pItem );
		}
		else
		{
			m_pItemPanel[i]->SetItem( NULL );
		}
	}
}

PersistentLoadoutItemPanel* PersistentLoadoutGrid::GetItemPanelUnderCursor()
{
	for ( int i = 0 ; i < m_pItemPanel.Count() ; i++ )
	{
		if ( m_pItemPanel[i]->IsVisible() && m_pItemPanel[i]->IsCursorOver() )
		{
			return m_pItemPanel[i];
		}
	}
	return NULL;
}

bool PersistentLoadoutGrid::FinishedDraggingItem( PersistentLoadoutItemPanel* pPanel )
{
	if ( !IsVisible() || GetAlpha() <= 0 )
		return false;

	PersistentLoadoutItemPanel *pPanelUnderCursor = GetItemPanelUnderCursor();		// the panel we dropped onto

	if ( pPanel->m_bStoreItem )		// dragged an item from the store onto us
	{
		// check if we dragged to an occupied slot
		if ( pPanelUnderCursor && pPanel->m_GlobalIndex != INVALID_ITEM_ID )
			return false;

		C_ASW_Item_Store *pStore = GetLocalItemStore();
		if ( !pStore )
			return false;

		CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>( pStore->GetScriptItem( pPanel->m_iBackendPosition ) );
		if ( !pItem )
			return false;

		// we dragged something from the store onto an empty slot in backpack/equip, so purchase this item
		int iBuyAmount = pItem->GetItemCost( true );
		int iMoney = ( asw_money_gamble_free.GetBool() ? 10000 : ASWPersistentMarines()->GetMoney() );
		if ( iBuyAmount <= iMoney )		// if we can afford the item
		{
			engine->ClientCmd( VarArgs( "cl_buy_store_item %d", pPanel->m_iBackendPosition ) );
			// TODO: don't play sound or spend money until server has confirmed item has gone into your inventory
			ASWPersistentMarines()->SpendMoney( iBuyAmount );

			const CASW_WeaponInfo *pInfo = ASWEquipmentList()->GetWeaponDataFor( pPanel->GetItemClass() );
			if ( pInfo )
			{
				if ( pInfo->m_szPickupSound && pInfo->m_szPickupSound[0] )
				{
					CLocalPlayerFilter filter;
					C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, pInfo->m_szPickupSound );
				}
			}
			return true;
		}		

		return false;
	}

	
	if ( pPanelUnderCursor && pPanel->m_GlobalIndex != INVALID_ITEM_ID && ASWInventoryManager() )
	{
		CBagInventory *pInventory = NULL;
		if ( m_iBag == BAG_BACKPACK )
		{
			pInventory = ASWInventoryManager()->GetLocalBackpack();
		}
		//else if ( m_iBag == BAG_STORE )
		//{
			//pInventory = ASWInventoryManager()->GetLocalStore();
		//}
		else
		{
			pInventory = ASWInventoryManager()->GetMarineInventory( m_iBag - BAG_MARINES_START );
		}

		if ( !pInventory )
			return false;

		CASWScriptCreatedItem *pMovingItem = static_cast<CASWScriptCreatedItem*>( ASWInventoryManager()->GetLocalInventory()->GetInventoryItemByGlobalIndex( pPanel->m_GlobalIndex ) );
		if ( pMovingItem )
		{
			if ( !pInventory->IsItemAllowedInPosition( pMovingItem, pPanelUnderCursor->m_iBackendPosition ) )
			{
				C_ASW_Player *pPlayer = CASW_Player::GetLocalASWPlayer();
				if ( pPlayer && ASWGameResource() )
				{
					C_ASW_Marine_Resource *pMR = ASWGameResource()->GetFirstMarineResourceForPlayer( pPlayer );
					if ( pMR )
					{
						CASW_Marine_Profile *pProfile = pMR->GetProfile();
						if ( pProfile && pProfile->GetLevel() < pMovingItem->GetRequiredLevel() )
						{
							CBaseHudChat *hudChat = CBaseHudChat::GetHudChat();
							if ( hudChat )
							{
								int iPlayerIndex = pPlayer->entindex();
								hudChat->ChatPrintf( iPlayerIndex, CHAT_FILTER_SERVERMSG, "%s", "You are not high enough Rank to equip this item.\n" );
							}
							CLocalPlayerFilter filter;
							C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "Inventory.Deny" );
						}
					}
				}
				return false;
			}
		}

		if ( ASWEquipmentList() )
		{
			const CASW_WeaponInfo *pInfo = ASWEquipmentList()->GetWeaponDataFor( pPanel->GetItemClass() );
			if ( pInfo )
			{
				// TODO: don't play sound until server has confirmed item has gone into your inventory
				if ( pInfo->m_szPickupSound && pInfo->m_szPickupSound[0] )
				{
					CLocalPlayerFilter filter;
					C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, pInfo->m_szPickupSound );
				}
			}
		}

		/*
		if ( m_iSlotOffset == PERSISTENT_LOADOUT_GRID_DELETE_SLOT_OFFSET )
		{
			SteamUserItems()->DeleteItem( pPanel->m_GlobalIndex );
		}
		else
		{
			*/
			// todo: send an inventory move command
			pInventory->MoveItemToPosition( pPanel->m_GlobalIndex, pPanelUnderCursor->m_iBackendPosition );
		//}
		
		return true;
	}
	return false;
}

PersistentLoadoutItemPanel* PersistentLoadoutGrid::GetItemPanel( int i )
{
	if ( i < 0 || i >= m_pItemPanel.Count() )
		return NULL;

	return m_pItemPanel[i];
}

void PersistentLoadoutGrid::OnUpdateDraggedItem( CASWScriptCreatedItem *pItem )
{
	if ( !pItem )
	{
		for ( int i = 0; i < m_pItemPanel.Count(); i++ )
		{
			m_pItemPanel[i]->HighlightAsDragTarget( false );
		}
	}
	else
	{
		CBagInventory *pInventory = NULL;
		if ( m_iBag == BAG_BACKPACK )
		{
			pInventory = ASWInventoryManager()->GetLocalBackpack();
		}
		else
		{
			pInventory = ASWInventoryManager()->GetMarineInventory( m_iBag - BAG_MARINES_START );
		}

		for ( int i = 0; i < m_pItemPanel.Count(); i++ )
		{
			m_pItemPanel[i]->HighlightAsDragTarget( pInventory ? pInventory->IsItemAllowedInPosition( pItem, m_pItemPanel[i]->m_iBackendPosition ) : false );
		}
	}
}