#include "cbase.h"
#include "PersistentLoadoutItemPanel.h"
#include "PersistentLoadoutPanel.h"
#include "EquippedPanel.h"
#include <vgui_controls/AnimationController.h>
#include "c_asw_item_store.h"
#include "asw_persistent_marines.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "asw_inventory_manager.h"
#include "item_store_grid.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

ConVar asw_persistent_item_panel_scale( "asw_persistent_item_panel_scale", "0.75", FCVAR_NONE, "Scale of item panels in loadout screen" );

PersistentLoadoutItemPanel::PersistentLoadoutItemPanel(vgui::Panel *parent, const char *name) : BaseClass(parent, name)
{
	m_pPersistentLoadoutPanel = NULL;
	m_flNextBlink = 0.0f;
	m_bStoreItem = false;
	m_flScale = asw_persistent_item_panel_scale.GetFloat();
}

PersistentLoadoutItemPanel::~PersistentLoadoutItemPanel()
{

}

void PersistentLoadoutItemPanel::PerformLayout()
{
	BaseClass::PerformLayout();
}

void PersistentLoadoutItemPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );
}

bool PersistentLoadoutItemPanel::MouseClick(int x, int y, bool bRightClick, bool bDown)
{
	return false;
}

extern ConVar asw_money_gamble_free;

void PersistentLoadoutItemPanel::OnMousePressed( vgui::MouseCode code )
{
	if ( m_bStoreItem )
	{
		if ( code == MOUSE_RIGHT )
		{
			// right clicking on a store item will purchase it
			C_ASW_Item_Store *pStore = GetLocalItemStore();
			if ( !pStore )
				return;

			CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>( pStore->GetScriptItem( m_iBackendPosition ) );
			if ( !pItem )
				return;

			// we dragged something from the store onto an empty slot in backpack/equip, so purchase this item
			int iBuyAmount = pItem->GetItemCost( true );
			int iMoney = ( asw_money_gamble_free.GetBool() ? 10000 : ASWPersistentMarines()->GetMoney() );
			if ( iBuyAmount <= iMoney )		// if we can afford the item
			{
				engine->ClientCmd( VarArgs( "cl_buy_store_item %d", m_iBackendPosition ) );
				// TODO: don't play sound or spend money until server has confirmed item has gone into your inventory
				ASWPersistentMarines()->SpendMoney( iBuyAmount );

				const CASW_WeaponInfo *pInfo = ASWEquipmentList()->GetWeaponDataFor( GetItemClass() );
				if ( pInfo )
				{
					if ( pInfo->m_szPickupSound && pInfo->m_szPickupSound[0] )
					{
						CLocalPlayerFilter filter;
						C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, pInfo->m_szPickupSound );
					}
				}
				return;
			}	
		}
		else if ( code == MOUSE_LEFT )
		{
			if ( m_pPersistentLoadoutPanel )
			{
				m_pPersistentLoadoutPanel->StartedDraggingLoadoutPanel( this );
			}
		}
	}
	else
	{
		if ( code == MOUSE_LEFT )
		{
			if ( m_pPersistentLoadoutPanel )
			{
				m_pPersistentLoadoutPanel->StartedDraggingLoadoutPanel( this );
			}
		}
		else if ( code == MOUSE_RIGHT && GetLocalItemStore() )		// right clicking an item when on a store mission will sell it
		{
			CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>( ASWInventoryManager()->GetLocalInventory()->GetInventoryItemByGlobalIndex( m_GlobalIndex ) );
			if ( !pItem || pItem->IsSuitAbility() )
				return;

			int iSellAmount = pItem->GetItemCost( false );

			// Keep a list of sold items so that a player can earn money from it multiple times before Steam responds and actually deletes the item
			ASWPersistentMarines()->AwardMoney( iSellAmount );
			ASWItemStoreGrid()->m_SoldItems.AddToTail( m_GlobalIndex );

			SteamUserItems()->DeleteItem( m_GlobalIndex );

			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, -1, "Inventory.SellItem" );
		}
	}
}

void PersistentLoadoutItemPanel::FlashNewItem()
{
	new PersistentItemHighlight( this );
}

void PersistentLoadoutItemPanel::HighlightAsDragTarget( bool bHighlight )
{
	if ( bHighlight )
	{
		if ( gpGlobals->curtime >= m_flNextBlink )
		{
			m_flNextBlink = gpGlobals->curtime + 1.0f;
			new PersistentItemHighlight( this );
		}
	}
}


//-----------------------------------------------------------------------------
//	PersistentItemHighlight
// 
//	creates a highlight pulse over the panel of an offhand item that has just been used
//
//-----------------------------------------------------------------------------
PersistentItemHighlight::PersistentItemHighlight( vgui::Panel* pItemPanel )
{
	SetPaintBackgroundEnabled( false );
	m_pItemPanel = NULL;
	m_bStarted = false;
	m_fScale = 1.1;

	if ( pItemPanel )
	{
		m_pItemPanel = pItemPanel;
		SetParent( m_pItemPanel->GetParent() );
		Initialize();
	}
	else
	{
		MarkForDeletion();
		SetVisible( false );
	}
}

void PersistentItemHighlight::Initialize()
{
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	

	m_pOverlayLabel = new vgui::ImagePanel( this, "SelectOverlayImage" );

	m_fStartTime = gpGlobals->curtime;

	int x = 0, y = 0;
	m_pItemPanel->GetPos( x, y );
	int w, h;
	m_pItemPanel->GetSize( w, h );

	SetPos( x - (w*m_fScale-w)/2, y - (h*m_fScale-h)/2 );
	SetSize( w*m_fScale, h*m_fScale );

	if ( m_pOverlayLabel )
	{
		m_pOverlayLabel->SetImage( "inventory/item_select_glow" );
		m_pOverlayLabel->SetShouldScaleImage( true );
		m_pOverlayLabel->SetAlpha( 255 );
		m_pOverlayLabel->SetPos( 0, 0 );
		m_pOverlayLabel->SetSize( w*m_fScale, h*m_fScale );

		m_bStarted = true;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Delete panel when highlight has faded out
//-----------------------------------------------------------------------------
void PersistentItemHighlight::OnThink()
{
	if ( m_pOverlayLabel && gpGlobals->curtime > m_fStartTime )
	{
		if ( m_bStarted )
		{
			m_bStarted = false;
			vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "alpha",	0,		0.21, 1.0f, vgui::AnimationController::INTERPOLATOR_DEACCEL );
		}
		else if ( m_pOverlayLabel->GetAlpha() <= 0 )
		{
			MarkForDeletion();
			SetVisible( false );
		}
	}
}