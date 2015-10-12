#include "cbase.h"
#include "asw_inventory_manager.h"
#include "item_store_grid.h"
#include "PersistentLoadoutItemPanel.h"
#include "PersistentLoadoutPanel.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "c_asw_item_store.h"
#include "asw_persistent_marines.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_persistent_marines;

ItemStoreGrid* g_pItemStoreGrid = NULL;
ItemStoreGrid* ASWItemStoreGrid() { return g_pItemStoreGrid; }

ItemStoreGrid::ItemStoreGrid( vgui::Panel *parent, const char *name, PersistentLoadoutPanel *pPersistentLoadoutPanel ) : BaseClass( parent, name )
{
	Assert( !g_pItemStoreGrid );
	g_pItemStoreGrid = this;
	m_iNumSlots = ASW_MAX_STORE_ITEMS;
	m_iNumSlotsPerRow = 3;
	m_pPersistentLoadoutPanel = pPersistentLoadoutPanel;

	for ( int i = 0; i < m_iNumSlots; i++ )
	{
		if ( m_pItemPanel.Count() <= i )
		{
			PersistentLoadoutItemPanel *pPanel = new PersistentLoadoutItemPanel( this, "PersistentLoadoutItemPanel" );
			pPanel->m_pPersistentLoadoutPanel = m_pPersistentLoadoutPanel;
			pPanel->m_bStoreItem = true;
			m_pItemPanel.AddToTail( pPanel );
		}
	}
}

ItemStoreGrid::~ItemStoreGrid()
{
	Assert( g_pItemStoreGrid == this );
	g_pItemStoreGrid = NULL;
}

void ItemStoreGrid::PerformLayout()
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
		m_pItemPanel[i]->SetPos( column * ( w + m_iBorder ) + m_iBorder, row * ( h + m_iBorder ) + m_iBorder );
	}
	int rows = ceil( (float) m_iNumSlots / (float) m_iNumSlotsPerRow );
	SetSize( m_iBorder + m_iNumSlotsPerRow * ( w + m_iBorder ), m_iBorder + ( h + m_iBorder ) * rows );
}

void ItemStoreGrid::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 2 );
	SetBgColor( GetSchemeColor( "LoadoutGrid.BgColor", Color( 55, 54, 52, 255 ) , pScheme ) );
}

void ItemStoreGrid::OnThink()
{
	UpdateSlots();
}

void ItemStoreGrid::UpdateSlots()
{
	C_ASW_Item_Store *pStore = GetLocalItemStore();
	if ( !pStore )
	{
		return;
	}

	for ( int i = 0; i < m_iNumSlots; i++ )
	{
		m_pItemPanel[i]->SetBackendPosition( i );
		
		CScriptCreatedItem *pItem = pStore->GetScriptItem( i );
		m_pItemPanel[i]->SetItem( static_cast<CASWScriptCreatedItem*>( pItem ) );
	}
}

PersistentLoadoutItemPanel* ItemStoreGrid::GetItemPanelUnderCursor()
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

bool ItemStoreGrid::FinishedDraggingItem( PersistentLoadoutItemPanel* pPanel )
{
	if ( !IsVisible() || GetAlpha() <= 0 )
		return false;

	if ( !pPanel || pPanel->m_bStoreItem )		// can't rearrange store items or abilities
		return false;

	// check we dragged onto this panel
	PersistentLoadoutItemPanel *pPanelUnderCursor = GetItemPanelUnderCursor();
	if ( !pPanelUnderCursor )
		return false;

	// check for dragging other items to the store for selling
	// NOTE: Currently not used, instead player will right click to sell
	if ( m_SoldItems.Find( pPanel->m_GlobalIndex ) == -1 && GetLocalItemStore() )
	{
		CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>( ASWInventoryManager()->GetLocalInventory()->GetInventoryItemByGlobalIndex( pPanel->m_GlobalIndex ) );
		if ( !pItem || pItem->IsSuitAbility() )
			return false;

		int iSellAmount = pItem->GetItemCost( false );

		// Keep a list of sold items so that a player can earn money from it multiple times before Steam responds and actually deletes the item
		ASWPersistentMarines()->AwardMoney( iSellAmount );
		m_SoldItems.AddToTail( pPanel->m_GlobalIndex );

		SteamUserItems()->DeleteItem( pPanel->m_GlobalIndex );

		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1, "Inventory.SellItem" );
	}

	/*
	PersistentLoadoutItemPanel *pPanelUnderCursor = GetItemPanelUnderCursor();
	if ( pPanelUnderCursor && pPanel->m_GlobalIndex != INVALID_ITEM_ID && ASWInventoryManager() )
	{
		if ( !pPanelUnderCursor->IsEmptyPanel() )
		{
			// Don't allow swapping items directly from store to backpack because the math/UI for that is funky
			if ( IsStore() != bOtherIsFromStore )
			{
				return false;
			}
		}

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

		if ( !pInventory )
			return false;

		if ( ASWEquipmentList() )
		{
			const CASW_WeaponInfo *pInfo = ASWEquipmentList()->GetWeaponDataFor( pPanel->GetItemClass() );
			if ( pInfo )
			{
				// TODO: don't play sound until server has confirmed item has gone into your inventory
				if ( pInfo->m_szPickupSound && pInfo->m_szPickupSound[0] )
				{
					CLocalPlayerFilter filter;
					C_BaseEntity::EmitSound( filter, -1, pInfo->m_szPickupSound );
				}
			}
		}

		if ( m_iSlotOffset == PERSISTENT_LOADOUT_GRID_DELETE_SLOT_OFFSET )
		{
			SteamUserItems()->DeleteItem( pPanel->m_GlobalIndex );
		}
		else
		{
			// todo: send an inventory move command
			pInventory->MoveItemToPosition( pPanel->m_GlobalIndex, pPanelUnderCursor->m_iBackendPosition );
		}
		
		return true;
	}
	*/
	return false;
}

PersistentLoadoutItemPanel* ItemStoreGrid::GetItemPanel( int i )
{
	if ( i < 0 || i >= m_pItemPanel.Count() )
		return NULL;

	return m_pItemPanel[i];
}