#include "cbase.h"
#include "BeltPanel.h"
#include "asw_shareddefs.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "c_asw_weapon.h"
#include "asw_persistent_items.h"
#include "InventoryItemPanel.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "asw_input.h"
#include "controller_focus.h"
#include "igameevents.h"
#include "iclientmode.h"
#include <vgui_controls/AnimationController.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


#define BELT_PANEL_STAY_OPEN_AFTER_ITEM_PICKUP_TIME 1.5f


extern ConVar asw_use_item_identification;

BeltPanel::BeltPanel(vgui::Panel *parent, const char *name) : BaseClass( parent, name )
{
	m_bInventoryMode = false;
	m_flItemPickupTime = 0.0f;
	m_flInventoryOpenTime = 0.0f;
}

void BeltPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetPaintBackgroundEnabled(true);
	SetPaintBackgroundType(2);
	SetBgColor(Color(65,74,96,220));
}

void BeltPanel::PerformLayout()
{
	// update items first so the m_ItemPanels are created
	UpdateItems();

	BaseClass::PerformLayout();

	// lay out the item panels
	int w, t;
	int iSlotsPerRow = ASW_BELT_SLOTS_PER_ROW;
	w = t = 1;
	for ( int i = 0; i < m_ItemPanels.Count() ; i++ )
	{
		if ( i == 0 )
		{
			m_ItemPanels[i]->InvalidateLayout( true );
			m_ItemPanels[i]->GetSize( w, t );
		}
		int row = i / iSlotsPerRow;
		int column = i - row * iSlotsPerRow;

		if ( asw_use_item_identification.GetBool() )
			m_ItemPanels[i]->SetPos( m_iBorder, m_iBorder + ( i * ( t + m_iPadding ) ) );
		else
			m_ItemPanels[i]->SetPos( m_iBorder + column * ( w + m_iPadding ), m_iBorder + row * ( t + m_iPadding ) );
			
	}

	// fit around all the item panels with a border
	int rows = ( m_ItemPanels.Count() / iSlotsPerRow );

	// fit around all the item panels with a border
	if ( asw_use_item_identification.GetBool() )
	{
		SetSize( m_iBorder * 2 + w,
			m_iBorder * 2 + ( m_ItemPanels.Count() * ( t + m_iPadding ) ) );
		SetPos( ScreenWidth(), ScreenHeight()/2 - YRES(100) );
	}
	else
	{
		SetSize( m_iBorder * 2 + iSlotsPerRow * w + ( iSlotsPerRow - 1 ) * m_iPadding,
			m_iBorder * 2 + t * rows + ( rows - 1 ) * m_iPadding );
	}
}

void BeltPanel::UpdateInventoryAnimations( void )
{
	bool bClosedByTimeout = false;

	if ( m_flItemPickupTime != 0 && gpGlobals->curtime > m_flItemPickupTime + BELT_PANEL_STAY_OPEN_AFTER_ITEM_PICKUP_TIME )
	{
		// We've held it open long enough
		m_flItemPickupTime = 0.0f;
		bClosedByTimeout = true;
	}

	bool bInventoryMode = ASWInput()->InventoryModeActive() || m_flItemPickupTime != 0.0f;
	if ( bInventoryMode != m_bInventoryMode )
	{
		int w, h;
		GetSize( w, h );

		if ( bInventoryMode )
		{
			if ( asw_use_item_identification.GetBool() )
			{
				vgui::GetAnimationController()->RunAnimationCommand( this, "xpos", ScreenWidth()-w-XRES(2), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
				vgui::GetAnimationController()->RunAnimationCommand( this, "ypos", ScreenHeight()/2 - YRES(100), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
			}
			else
			{
				vgui::GetAnimationController()->RunAnimationCommand( this, "xpos", YRES(180), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
				vgui::GetAnimationController()->RunAnimationCommand( this, "ypos", ScreenHeight()/2 + YRES(177), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
			}
		}
		else
		{
			if ( asw_use_item_identification.GetBool() )
			{
				vgui::GetAnimationController()->RunAnimationCommand( this, "xpos", ScreenWidth()+XRES(2), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
				vgui::GetAnimationController()->RunAnimationCommand( this, "ypos", ScreenHeight()/2 - YRES(100), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
			}
			else
			{
				vgui::GetAnimationController()->RunAnimationCommand( this, "xpos", YRES(180), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
				vgui::GetAnimationController()->RunAnimationCommand( this, "ypos", YRES(480), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
			}
		}

		m_bInventoryMode = bInventoryMode;

		if ( ASWInput()->InventoryModeActive() )
		{
			m_flInventoryOpenTime = gpGlobals->curtime;
		}
		else
		{
			m_flInventoryOpenTime = 0.0f;

			if ( !bClosedByTimeout )
			{
				IGameEvent * event = gameeventmanager->CreateEvent( "inventory_closed" );
				if ( event )
				{
					gameeventmanager->FireEventClientSide( event );
				}
			}
		}

		if ( GetControllerFocus() )		// when inventory pops up/down add those panels to the controller focus list
		{
			if ( bInventoryMode )
			{
				for ( int i = 0; i < m_ItemPanels.Count(); i++ )
				{
					GetControllerFocus()->AddToFocusList( m_ItemPanels[i] );
				}
				if ( !Q_stricmp( GetName(), "BeltPanel" ) )
				{
					GetControllerFocus()->SetFocusPanel( m_ItemPanels[ m_ItemPanels.Count() - 1 ] );
				}
			}
			else
			{
				for ( int i = 0; i < m_ItemPanels.Count(); i++ )
				{
					GetControllerFocus()->RemoveFromFocusList( m_ItemPanels[i] );
				}
			}
		}
	}

	if ( m_flInventoryOpenTime != 0.0f && gpGlobals->curtime > m_flInventoryOpenTime + 0.75f )
	{
		IGameEvent * event = gameeventmanager->CreateEvent( "inventory_held_open" );
		if ( event )
		{
			gameeventmanager->FireEventClientSide( event );
		}

		m_flInventoryOpenTime = 0.0f;
	}
}

void BeltPanel::OnThink()
{
	BaseClass::OnThink();

	UpdateItems();
	UpdateInventoryAnimations();
}

void BeltPanel::UpdateItems()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine )
		return;

	for ( int i = GetStartInventorySlot(); i <= GetEndInventorySlot() ; i++ )
	{
		int iIndex = i - GetStartInventorySlot();
		if ( iIndex >= m_ItemPanels.Count() )
		{
			InventoryItemPanel *pItemPanel = new InventoryItemPanel( this, "ItemPanel" );
			pItemPanel->m_bDragable = false;
			m_ItemPanels.AddToTail( pItemPanel );
			InvalidateLayout();
		}

		//DisplaySelectOverlay
		C_BaseCombatWeapon *pWeapon = pMarine->GetWeapon( i );

		m_ItemPanels[iIndex]->SetItemEntity( pWeapon );

		if ( i == m_nItemPickupSlot )
		{
			m_ItemPanels[iIndex]->DisplaySelectOverlay();

			m_nItemPickupSlot = -1;
		}
	}
}

bool BeltPanel::FinishedDraggingWorldItem( C_BaseEntity *pEntity )
{
	for ( int i = 0; i < m_ItemPanels.Count() ; i++ )
	{
		if ( m_ItemPanels[i]->IsCursorOver() )
		{
			C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( pEntity );
			if ( !pWeapon || !pWeapon->GetAttributeContainer() )
				continue;

			// request a pick up of this item
			engine->ClientCmd( VarArgs( "cl_pickup %d %d", pEntity->entindex(), i + GetStartInventorySlot() ) );

			// TODO: don't play sound until server has confirmed item has gone into your inventory
			if ( pWeapon->GetWeaponInfo() && pWeapon->GetWeaponInfo()->m_szPickupSound && pWeapon->GetWeaponInfo()->m_szPickupSound[0] )
			{
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, pWeapon->GetWeaponInfo()->m_szPickupSound );
			}

			return true;
		}
	}
	return false;
}

bool BeltPanel::FinishedDraggingInventoryItem( InventoryItemPanel *pItemPanel )
{
	// find our old slot
	int iTempInventorySlot = -1;
	for ( int i = 0; i < m_ItemPanels.Count() ; i++ )
	{
		if ( pItemPanel == m_ItemPanels[i] )
		{
			iTempInventorySlot = i;
			break;
		}
	}

	for ( int i = 0; i < m_ItemPanels.Count() ; i++ )
	{
		bool bCursorOver = false;
		if ( ASWInput()->ControllerModeActive() )
		{
			bCursorOver = GetControllerFocus() && GetControllerFocus()->GetFocusPanel() == m_ItemPanels[i];
		}
		else
		{
			bCursorOver = m_ItemPanels[i]->IsCursorOver();
		}
		if ( bCursorOver )
		{
			if ( pItemPanel == m_ItemPanels[i] )		// if we dragged onto ourself, then do nothing
			{
				return true;
			}

			C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( pItemPanel->GetItemEntity() );
			if ( !pWeapon )
				continue;

			// tell the server to put this weapon entity into the slot we dragged to
			engine->ClientCmd( VarArgs( "cl_moveinventory %d %d", pWeapon->entindex(), i + GetStartInventorySlot() ) );

			const CASW_WeaponInfo* pWI = pWeapon->GetWeaponInfo(); //ASWEquipmentList()->GetWeaponDataFor( pStaticData->m_pszItemClassname );
			if ( !pWI )
				continue;

			if ( pWI->m_szPickupSound && pWI->m_szPickupSound[0] )
			{
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, pWI->m_szPickupSound );
			}

			return true;
		}
	}
	return false;
}

bool BeltPanel::DraggedItemToWorld( InventoryItemPanel *pItemPanel )
{
	int index = m_ItemPanels.Find( pItemPanel );
	if ( index == m_ItemPanels.InvalidIndex() )
		return false;

	engine->ClientCmd( VarArgs( "cl_drop %d", index + GetStartInventorySlot() ) );
	return true;
}

InventoryItemPanel* BeltPanel::GetInventoryPanelUnderCursor()
{
	for ( int i = 0; i < m_ItemPanels.Count(); i++ )
	{
		if ( m_ItemPanels[i]->IsVisible() )
		{
			if ( ASWInput()->ControllerModeActive() && GetControllerFocus() )
			{
				if ( GetControllerFocus()->GetFocusPanel() == m_ItemPanels[i] )
				{
					return m_ItemPanels[i];
				}
			}
			else if ( m_ItemPanels[i]->IsCursorOver() )
			{
				return m_ItemPanels[i];
			}			
		}
	}
	return NULL;
}

void BeltPanel::PickedUpNewItem( int iChosenSlot )
{
	m_nItemPickupSlot = iChosenSlot;
	m_nLastItemPickupSlot = iChosenSlot;
	m_flItemPickupTime = gpGlobals->curtime;
}

void BeltPanel::GetNewItemHudPos( int &x, int &y )
{
	int iPosX = 0, iPosY = 0;
	int iIndex = m_nLastItemPickupSlot - GetStartInventorySlot();
	if ( iIndex >= 0 && iIndex < m_ItemPanels.Count() && m_ItemPanels[iIndex] )
		m_ItemPanels[iIndex]->GetPos( iPosX, iPosY );

	x = iPosX;
	y = iPosY;
}