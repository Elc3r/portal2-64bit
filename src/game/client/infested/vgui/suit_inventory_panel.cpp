#include "cbase.h"
#include "suit_inventory_panel.h"
#include "asw_shareddefs.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include "iclientmode.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "c_asw_weapon.h"
#include "asw_persistent_items.h"
#include "InventoryItemPanel.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "asw_input.h"
#include "asw_persistent_marines.h"
#include "asw_marine_profile.h"
#include "controller_focus.h"
#include <vgui_controls/AnimationController.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_item_hotbar_hud;
extern ConVar asw_use_item_identification;

SuitInventoryPanel::SuitInventoryPanel(vgui::Panel *parent, const char *name) : BaseClass( parent, name )
{
	m_bInventoryOpen = false;
	m_bLayoutInitialized = false;
}

void SuitInventoryPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
}

void SuitInventoryPanel::PerformLayout()
{
	LayoutItemPanels();
}

void SuitInventoryPanel::OnThink()
{
	BaseClass::OnThink();

	if ( !m_bLayoutInitialized || ( m_bInventoryOpen && !ASWInput()->InventoryModeActive() ) )
	{
		m_bInventoryOpen = false;
		LayoutItemPanels();
		int w, h;
		GetSize( w, h );
		
		if ( asw_use_item_identification.GetBool() )
		{
			vgui::GetAnimationController()->RunAnimationCommand( this, "xpos", ScreenWidth()-w-XRES(80), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
			vgui::GetAnimationController()->RunAnimationCommand( this, "ypos", YRES(480), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
		}
		else
		{
			vgui::GetAnimationController()->RunAnimationCommand( this, "xpos", YRES(425), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
			vgui::GetAnimationController()->RunAnimationCommand( this, "ypos", YRES(480), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
		}

		m_bLayoutInitialized = true;
	}
	else if ( !m_bInventoryOpen && ASWInput()->InventoryModeActive() )
	{
		m_bInventoryOpen = true;
		LayoutItemPanels();
		int w, h;
		GetSize( w, h );

		if ( asw_use_item_identification.GetBool() )
		{
			vgui::GetAnimationController()->RunAnimationCommand( this, "xpos", ScreenWidth()-w-XRES(80), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
			vgui::GetAnimationController()->RunAnimationCommand( this, "ypos", ScreenHeight()/2 + YRES(138), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
		}
		else
		{
			vgui::GetAnimationController()->RunAnimationCommand( this, "xpos", YRES(425), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
			vgui::GetAnimationController()->RunAnimationCommand( this, "ypos", ScreenHeight()/2 + YRES(144), 0, 0.2f, vgui::AnimationController::INTERPOLATOR_LINEAR );
		}
		m_bLayoutInitialized = true;
	}
}

void SuitInventoryPanel::UpdateItems()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine )
		return;

	// pull out equipped items
	int iNumSlots = GetEndInventorySlot() - GetStartInventorySlot() + 1;
	for ( int i = 0; i < iNumSlots ; i++ )
	{
		if ( i >= m_ItemPanels.Count() )
		{
			InventoryItemPanel *pItemPanel = new InventoryItemPanel( this, "ItemPanel" );
			pItemPanel->m_bDragable = false;
			pItemPanel->SetSuitUpgradeSlot( i );
			m_ItemPanels.AddToTail( pItemPanel );
			InvalidateLayout();
		}

		m_ItemPanels[i]->SetItemEntity( pMarine->GetWeapon( i + GetStartInventorySlot() ) );
		m_ItemPanels[i]->SetIsInEquipPanel();
	}
}

bool SuitInventoryPanel::FinishedDraggingWorldItem( C_BaseEntity *pEntity )
{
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
			// Pick up the world item and put it into this particular slot
			C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( pEntity );
			if ( !pWeapon || !pWeapon->GetAttributeContainer() )
				continue;

			engine->ClientCmd( VarArgs( "cl_pickup %d %d", pEntity->entindex(), i + GetStartInventorySlot() ) );

			if ( pWeapon->GetWeaponInfo() && pWeapon->GetWeaponInfo()->m_szPickupSound && pWeapon->GetWeaponInfo()->m_szPickupSound[0] )
			{
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, pWeapon->GetWeaponInfo()->m_szPickupSound );
			}

			LayoutItemPanels();
			return true;
		}
	}
	return false;
}

bool SuitInventoryPanel::FinishedDraggingInventoryItem( InventoryItemPanel *pItemPanel )
{
	LayoutItemPanels();
	return BaseClass::FinishedDraggingInventoryItem( pItemPanel );
}

bool SuitInventoryPanel::DraggedItemToWorld( InventoryItemPanel *pItemPanel )
{
	int index = m_ItemPanels.Find( pItemPanel );
	if ( index == m_ItemPanels.InvalidIndex() )
		return false;

	engine->ClientCmd( VarArgs( "cl_drop %d", index + GetStartInventorySlot() ) );

	LayoutItemPanels();

	return true;
}

void SuitInventoryPanel::LayoutItemPanels()
{
	// lay out the item panels
	int w, h, x, y;
	w = h = x= y = 1;
	int x_pos = m_iBorder;
	int y_pos = m_iBorder;
	for ( int i = 0; i < m_ItemPanels.Count() ; i++ )
	{
		int row = i;
		 
		if ( asw_use_item_identification.GetBool() )
		{
			int column = i;

			//m_ItemPanels[i]->SetPos( m_iBorder, m_iBorder + ( row * ( h + m_iPadding ) ) );
			m_ItemPanels[i]->SetPos( m_iBorder + column * ( w + m_iPadding ), m_iBorder );
			m_ItemPanels[i]->InvalidateLayout( true );
			m_ItemPanels[i]->GetSize( w, h );
		}
		else
		{
			if ( asw_item_hotbar_hud.GetBool() )
				m_ItemPanels[i]->SetPos( x_pos, y_pos );
			else
				m_ItemPanels[i]->SetPos( x_pos, m_iBorder + row * ( h + m_iPadding ) );

			m_ItemPanels[i]->InvalidateLayout( true );
			m_ItemPanels[i]->GetSize( w, h );

			x_pos += w + m_iPadding;
			if ( i == 1 )
			{
				x_pos = m_iBorder;
				y_pos += h + m_iPadding;
			}
		}
	}

	// fit around all the item panels with a border
	if ( asw_use_item_identification.GetBool() )
	{
		SetSize( m_iBorder * 2 + 4 * w + ( 4 - 1 ) * m_iPadding,
			m_iBorder * 2 + h );
	}
	else if ( asw_item_hotbar_hud.GetBool() )
	{	
		SetSize( x_pos - m_iPadding + m_iBorder, y_pos + m_iBorder + h );
	}
	else
	{
		SetSize( m_iBorder * 2 + w,
			m_iBorder * 2 + h * 3 + 2 * m_iPadding );
		SetPos( 0, ScreenHeight() * 0.8f - GetTall() );
	}
}