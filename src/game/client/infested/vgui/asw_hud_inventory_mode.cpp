#include "cbase.h"
#include "hud.h"
#include "hud_macros.h"
#include "asw_hud_inventory_mode.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "asw_marine_profile.h"
#include "iclientmode.h"
#include "c_asw_weapon.h"
#include "c_asw_ammo.h"
#include <vgui_controls/PHandle.h>
#include "WorldItemPanel.h"
#include "ItemDescriptionPanel.h"
#include "ability_description_panel.h"
#include "BeltPanel.h"
#include "asw_shareddefs.h"
#include <vgui/IInput.h>
#include "asw_input.h"
#include "EquippedPanel.h"
#include "suit_inventory_panel.h"
#include "suit_ability_inventory_panel.h"
#include "InventoryItemPanel.h"
#include "asw_weapon_parse.h"
#include "asw_gamerules.h"
#include "engine/IVDebugOverlay.h"
#include "asw_hud_floating_number.h"
#include <vgui_controls/Label.h>
#include "controller_focus.h"
#include "asw_hud_animated_pickup_icon.h"
#include "asw_persistent_item_system.h"
#include "asw_equipment_list.h"
#include "c_user_message_register.h"
#include "clientmode_asw.h"
#include "asw_usableobjectsenumerator.h"
#include "asw_hud_player_healthbar.h"
#include "asw_hud_money.h"

#include "asw_weapon_ability_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_draw_hud;
extern ConVar asw_item_hotbar_hud;
extern ConVar asw_use_item_identification;
extern ConVar asw_usable_weapons;

DECLARE_HUDELEMENT( CASWHudInventoryMode );

CASWHudInventoryMode::CASWHudInventoryMode( const char *pElementName ) : CASW_HudElement( pElementName ), vgui::Panel( GetClientMode()->GetViewport(), "ASWHudInventoryMode" )
{
	SetScheme( vgui::scheme()->LoadSchemeFromFile( "resource/swarm/SwarmScheme.res", "SwarmScheme" ) );
	m_pCursorPanel = NULL;
	m_hDraggingWorldItem = NULL;
	m_pDraggingFromInventoryPanel = NULL;
	m_pInventoryPanelUnderCursor = NULL;
	
	m_pBeltPanel = new BeltPanel( this, "BeltPanel" );
	m_pEquippedPanel = new EquippedPanel( this, "EquippedPanel" );
	m_pSuitInventoryPanel = new SuitInventoryPanel( this, "SuitInventory" );
	m_pSuitAbilityPanel = new SuitAbilityInventoryPanel( this, "SuitAbilityPanel" );
	m_pDraggingItemDisplay = new InventoryItemPanel( this, "DraggingItemPanel" );

	m_pItemDescriptionPanel = new CItemDescriptionPanel( this, "WorldItemDescriptionPanel" );
	m_pCompareItemDescriptionPanel = new CItemDescriptionPanel( this, "CompareItemDescriptionPanel" );
	m_pAbilityDescriptionPanel = new CAbilityDescriptionPanel( this, "AbilityDescriptionPanel" );
}

CASWHudInventoryMode::~CASWHudInventoryMode()
{

}

void CASWHudInventoryMode::Init()
{
	Reset();
}

void CASWHudInventoryMode::VidInit()
{
	Reset();
}

void CASWHudInventoryMode::Reset()
{
}

void CASWHudInventoryMode::OnThink()
{
	UpdateWorldItemPanels();

	UpdateWorldItemPanelUnderCursor();
	UpdateInventoryPanelUnderCursor();
	bool bHideItemPanel = true;	
	bool bAbilityPanel = false;

	// for showing tooltips in the inventory
	if ( ASWInput()->InventoryModeActive() && m_pInventoryPanelUnderCursor && m_pInventoryPanelUnderCursor->GetItemEntity() )
	{
		int px = 0, py = 0;
		m_pInventoryPanelUnderCursor->LocalToScreen( px, py );

		C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( m_pInventoryPanelUnderCursor->GetItemEntity() );
		if ( !pWeapon )
			return;

		CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>( pWeapon->GetAttributeContainer()->GetItem() );
		if ( pItem && pItem->IsSuitAbility() )
		{
			C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();
			if ( !pMarine || !pMarine->GetMarineProfile() )
				return;

			CASW_Weapon_Ability *pAbility = dynamic_cast<CASW_Weapon_Ability*>( pWeapon );
			if ( !pAbility )
				return;

			//CASW_Skill_Details *pDetails = MarineSkills()->GetSkillDetails(pMarine->GetMarineProfile()->GetMarineClass(), pWeapon->GetSkillIndex() );
			m_pItemDescriptionPanel->SetVisible( false );
			m_pAbilityDescriptionPanel->SetAbility( pMarine->GetMarineProfile()->GetMarineClass(), pAbility->GetSkillIndex() );
			m_pAbilityDescriptionPanel->SetVisible( true );
			m_pAbilityDescriptionPanel->SetAnchor( px, py - YRES( 3 ) );

			bAbilityPanel = true;
		}
		else
		{
			m_pAbilityDescriptionPanel->SetVisible( false );
			m_pItemDescriptionPanel->SetWeapon( pWeapon );
			m_pItemDescriptionPanel->SetVisible( true );
			
			int iDescW, iDescH;
			m_pItemDescriptionPanel->GetSize( iDescW, iDescH );
			// if the panel anchor position is too far right (panel goes off the screen), move it back
			if ( px + iDescW > ScreenWidth() )
				px -= (px + iDescW) - ScreenWidth() - YRES(1);

			m_pItemDescriptionPanel->SetAnchor( px, py - YRES( 3 ) );
		}
		
		m_pCompareItemDescriptionPanel->SetVisible( false );
		bHideItemPanel = false;
	}

	// showing tooltips of items in the world
	bool bCompareItem = false;

	C_BaseEntity *pWorldItem = GetWorldItem();
	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( pWorldItem );

	if ( bHideItemPanel && pWorldItem && !asw_usable_weapons.GetBool() )
	{
		bHideItemPanel = false;

		if ( pWeapon )
		{
			// if active item to compare to
			const CASW_WeaponInfo *pInfo = pWeapon->GetWeaponInfo();
			CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>( pWeapon->GetAttributeContainer()->GetItem() );
			if ( !pInfo || !pItem )
				return;

			int px, py;
			int comp_x, comp_y;
			m_pCursorPanel->GetPos( px, py );

			C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();
			if ( !pMarine )
				return;

			C_ASW_Weapon *pCompareWeapon = pMarine->GetActiveASWWeapon();

			// only compare when you're looking at an identified, non-offhand, non-special ability, wieldable, non-comsumable, non-ammo item 
			if ( pWeapon->IsIdentified() && !pInfo->m_bOffhandActivate && !pItem->IsSuitAbility() && 
				!pInfo->m_bNonActiveItem && !pWeapon->IsConsumable() && !pItem->IsAmmo() )
			{
				bool bCanUseItem = false;

				// we're also going to check whether you can use the weapon the player has his mouse over, if not, don't do the compare
				// TODO: do this decision inside ItemDescriptionPanel instead
				if ( pMarine->GetMarineResource() )
				{
					C_ASW_Marine_Resource *pMR = pMarine->GetMarineResource();
					bCanUseItem = pItem->IsUsableByMarineClass( pMR );
				}
				
				if ( bCanUseItem )	
					bCompareItem = true;		
			}
			
			CASWScriptCreatedItem *pCompareItem = static_cast<CASWScriptCreatedItem*>( pCompareWeapon ? pCompareWeapon->GetAttributeContainer()->GetItem() : NULL );
			m_pItemDescriptionPanel->SetAnchor( px, py - YRES( 3 ) );
			if ( bCompareItem && pItem && pCompareItem )
			{
				m_pItemDescriptionPanel->SetItemCompareTo( pItem, pCompareItem );

				// set the compare panel's compare weapon
				m_pCompareItemDescriptionPanel->SetIsComparePanel( pCompareItem, pItem );
				
				comp_x = m_pCompareItemDescriptionPanel->GetWide();
				comp_y = (py - YRES( 3 )) + ( m_pCompareItemDescriptionPanel->GetTall() - m_pItemDescriptionPanel->GetTall() ) - YRES(8);
				m_pCompareItemDescriptionPanel->SetAnchor( (px-comp_x)-YRES(6), comp_y );
			}
			else
			{
				m_pItemDescriptionPanel->SetWeapon( pWeapon );			
			}

			/*
			CScriptCreatedItem *pItem = pWeapon->GetAttributeContainer() ? pWeapon->GetAttributeContainer()->GetItem() : NULL;
			if ( pItem )
			{
				m_pItemDescriptionPanel->SetVisible( pItem->GetNumAttributes() > 0 );
			}
			else
			{
				m_pItemDescriptionPanel->SetVisible( false );
			}*/
		}
	}

	if ( m_hMouseOverWorldItem.Get() != pWorldItem )
	{
		m_hMouseOverWorldItem = pWorldItem;

		if ( pWeapon )
		{
			IGameEvent * event = gameeventmanager->CreateEvent( "mouse_over_world_item" );
			if ( event )
			{
				event->SetInt( "entindex", pWeapon->entindex() );
				event->SetString( "classname", pWeapon->GetWeaponInfo()->szClassName );

				gameeventmanager->FireEventClientSide( event );
			}
		}
	}

	if ( bHideItemPanel )
	{
		m_pItemDescriptionPanel->SetWeapon( NULL );
		m_pItemDescriptionPanel->SetVisible( false );
		m_pCompareItemDescriptionPanel->SetVisible( false );
		m_pAbilityDescriptionPanel->SetVisible( false );
	}
	else
	{
		if ( bAbilityPanel )
		{
			m_pAbilityDescriptionPanel->SetVisible( true );
		}
		else
		{
			m_pItemDescriptionPanel->SetVisible( true );
			if ( bCompareItem )	
				m_pCompareItemDescriptionPanel->SetVisible( true );
		}
	}

	if ( asw_item_hotbar_hud.GetBool() )
	{
		m_pBeltPanel->SetVisible( true );
		m_pEquippedPanel->SetVisible( true );
		m_pSuitInventoryPanel->SetVisible( true );
		m_pSuitAbilityPanel->SetVisible( true );
	}
	else
	{
		m_pBeltPanel->SetVisible( ASWInput()->InventoryModeActive() );
		m_pEquippedPanel->SetVisible( ASWInput()->InventoryModeActive() );
		m_pSuitInventoryPanel->SetVisible( ASWInput()->InventoryModeActive() );
		m_pSuitAbilityPanel->SetVisible( ASWInput()->InventoryModeActive() );
	}

	UpdateDraggingItems();
}

void CASWHudInventoryMode::UpdateDraggingItems()
{
	if ( m_hDraggingWorldItem.Get() || m_pDraggingFromInventoryPanel )
	{
		if ( !ASWInput()->InventoryModeActive() )
		{
			m_hDraggingWorldItem = NULL;
			m_pDraggingFromInventoryPanel = NULL;
		}
		else
		{
			m_pDraggingItemDisplay->SetVisible( true );
			m_pDraggingItemDisplay->SetItemEntity( m_hDraggingWorldItem.Get() );

			int mx, my, ux, uy;
			mx = 1;
			my = 1;

			if ( ASWInput()->ControllerModeActive() )
			{
				if ( GetControllerFocus() && GetControllerFocus()->GetFocusPanel() )
				{
					int x, y, w, h;
					x = y = 0;
					GetControllerFocus()->GetFocusPanel()->LocalToScreen( x, y );
					m_pDraggingItemDisplay->GetSize( w, h );
					m_pDraggingItemDisplay->SetPos( x + w * 0.25f, y + h * 0.25f );
				}
			}
			else
			{
				ASWInput()->GetSimulatedFullscreenMousePos(&mx, &my, &ux, &uy);
				int w, h;
				m_pDraggingItemDisplay->GetSize( w, h );
				m_pDraggingItemDisplay->SetPos( mx -w * 0.5f, my - h * 0.5f );

				if ( !vgui::input()->IsMouseDown( MOUSE_LEFT ) )	// if using a controller we don't drop the item until A button is pressed
				{
					FinishedDraggingItem( mx, my );
				}
			}
		}
	}
	else
	{
		m_pDraggingItemDisplay->SetVisible( false );
	}
}

void CASWHudInventoryMode::FinishedDraggingItem( int mx, int my )
{
	if ( m_hDraggingWorldItem.Get() )
	{
		if ( !m_pBeltPanel->FinishedDraggingWorldItem( m_hDraggingWorldItem.Get() ) )
		{
			if ( !m_pEquippedPanel->FinishedDraggingWorldItem( m_hDraggingWorldItem.Get() ) )
			{
				if ( !m_pSuitInventoryPanel->FinishedDraggingWorldItem( m_hDraggingWorldItem.Get() ) )
				{
					// if neither of the above panels claimed the item, check if we're dragging it onto our marine
					bool bDraggedOntoMarine = false;
					C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();							
					if ( pMarine )
					{
						Vector vecTopLeft, vecBottomRight;
						if ( GetScreenSpaceBounds( pMarine, YRES( 3 ), vecTopLeft, vecBottomRight ) )
						{
							if ( mx >= vecTopLeft.x && my >= vecTopLeft.y && mx < vecBottomRight.x && my < vecBottomRight.y )
							{
								bDraggedOntoMarine = true;
								AutoTakeWorldItem( m_hDraggingWorldItem.Get() );
							}
						}
					}
				}
			}
		}
	}
	else
	{
		if ( !m_pBeltPanel->FinishedDraggingInventoryItem( m_pDraggingFromInventoryPanel ) )
		{
			if ( !m_pEquippedPanel->FinishedDraggingInventoryItem( m_pDraggingFromInventoryPanel ) )
			{
				if ( !m_pSuitInventoryPanel->FinishedDraggingInventoryItem( m_pDraggingFromInventoryPanel ) )
				{
					DraggedItemToWorld( m_pDraggingFromInventoryPanel );
				}
			}
		}
	}

	m_hDraggingWorldItem = NULL;
	m_pDraggingFromInventoryPanel = NULL;
}

void CASWHudInventoryMode::DraggedItemToWorld( InventoryItemPanel* pDraggingPanel )
{
	// we're dragging into the world
	m_pBeltPanel->DraggedItemToWorld( pDraggingPanel );
	m_pEquippedPanel->DraggedItemToWorld( pDraggingPanel );
	m_pSuitInventoryPanel->DraggedItemToWorld( pDraggingPanel );
	m_pSuitAbilityPanel->DraggedItemToWorld( pDraggingPanel );
}

void CASWHudInventoryMode::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_WorldItemPanel.Purge();
	m_pItemDescriptionPanel->SetVisible( false );
	m_pBeltPanel->SetVisible( false );
	m_pEquippedPanel->SetVisible( false );
	m_pSuitInventoryPanel->SetVisible( false );
	m_pSuitAbilityPanel->SetVisible( false );
}

void CASWHudInventoryMode::PerformLayout()
{
	BaseClass::PerformLayout();

	int w, h;
	GetSize( w, h );

	if ( asw_item_hotbar_hud.GetBool() )
	{
		//m_pEquippedPanel->SetPos( ScreenWidth()-w-XRES(80), YRES(430) ); // sets up on its own
		//m_pEquippedPanel->SetBgColor( Color(0, 0, 0, 180) );
		m_pBeltPanel->SetPos( ScreenWidth()-w-XRES(2), ScreenHeight()/2 - YRES(100) );
		m_pBeltPanel->SetBgColor( Color(65, 74, 96, 0) );
		m_pSuitInventoryPanel->SetPos(  ScreenWidth()-w-XRES(80), YRES(480) );
		m_pSuitInventoryPanel->SetBgColor( Color(65, 74, 96, 0) );
		//m_pSuitAbilityPanel->SetPos(  XRES(90), ScreenHeight()-h-YRES(10) ); // sets up on its own
		m_pSuitAbilityPanel->SetBgColor( Color(0, 0, 0, 180) );
	}
	else
	{
		m_pBeltPanel->SetPos( ScreenWidth() * 0.3f, ScreenHeight() * 0.8f );
		m_pEquippedPanel->SetPos( 0.0f, ScreenHeight() * 0.65f );
		m_pSuitInventoryPanel->SetPos( 0.0f, ScreenHeight() * 0.5f );
		m_pSuitAbilityPanel->SetPos( 0.0f, ScreenHeight() * 0.5f );
	}
}

void CASWHudInventoryMode::Paint()
{
	BaseClass::Paint();
}

bool CASWHudInventoryMode::ShouldDraw()
{
	C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();
	if ( !pMarine )
		return false;

	return asw_draw_hud.GetBool() && CASW_HudElement::ShouldDraw();
}

#define WORLD_ITEM_PANEL_DISTANCE 400

void CASWHudInventoryMode::UpdateWorldItemPanels()
{
	C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();
	if ( !pMarine )
		return;

	int iPanel = 0;

	//if ( ASWInput()->InventoryModeActive() )
	if ( true )
	{
		// iterate all weapons that are nearby
		int iNumPickups = g_ClientPickups.Count();
		
		for ( int i = 0 ; i < iNumPickups ; i++ )
		{
			IASW_Client_Usable_Entity *pUsable = g_ClientPickups[i];
			if ( !pUsable || !pUsable->IsUsable( pMarine ) || !pUsable->GetEntity() )
				continue;

			float distance = pMarine->GetAbsOrigin().DistTo( pUsable->GetEntity()->GetAbsOrigin() );
			if ( distance > WORLD_ITEM_PANEL_DISTANCE )
				continue;

			if ( m_WorldItemPanel.Count() <= i )
			{
				WorldItemPanel *pPanel = new WorldItemPanel( this, "WorldItemPanel" );
				//vgui::DHANDLE<WorldItemPanel> hHandle = pPanel;
				m_WorldItemPanel.AddToTail( pPanel );
				//vgui::PHandle hPanel = pPanel;
			}

			m_WorldItemPanel[iPanel]->SetWorldItem( pUsable->GetEntity() );
			m_WorldItemPanel[iPanel]->SetVisible( true );
			iPanel++;
		}
	}

	for ( int i = iPanel; i < m_WorldItemPanel.Count(); i++ )
	{
		m_WorldItemPanel[i]->SetWorldItem( NULL );
		m_WorldItemPanel[i]->SetVisible( false );
	}
}

void CASWHudInventoryMode::UpdateInventoryPanelUnderCursor()
{
	m_pInventoryPanelUnderCursor = m_pBeltPanel->GetInventoryPanelUnderCursor();
	if ( m_pInventoryPanelUnderCursor == NULL )
	{
		m_pInventoryPanelUnderCursor = m_pEquippedPanel->GetInventoryPanelUnderCursor();
		if ( m_pInventoryPanelUnderCursor == NULL )
		{
			m_pInventoryPanelUnderCursor = m_pSuitInventoryPanel->GetInventoryPanelUnderCursor();
			if ( m_pInventoryPanelUnderCursor == NULL )
			{
				m_pInventoryPanelUnderCursor = m_pSuitAbilityPanel->GetInventoryPanelUnderCursor();
			}
		}
	}
}

void CASWHudInventoryMode::UpdateWorldItemPanelUnderCursor()
{
	if ( ASWInput()->ControllerModeActive() )
	{
		m_pCursorPanel = NULL;

		// find the nearest item to the marine
		C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();
		if ( !pMarine )
		{			
			return;
		}
		
		int iClosestPanel = -1;
		float flClosestDist = 30;
		for ( int i = 0; i < m_WorldItemPanel.Count(); i++ )
		{
			if ( !m_WorldItemPanel[i]->IsVisible() )
				continue;

			if ( !m_WorldItemPanel[i]->m_hWorldItem.Get() )
				continue;

			float dist = pMarine->GetAbsOrigin().DistTo( m_WorldItemPanel[i]->m_hWorldItem.Get()->WorldSpaceCenter() );
			if ( dist < flClosestDist )
			{
				flClosestDist = dist;
				iClosestPanel = i;
			}
		}

		if ( iClosestPanel != -1 )
		{
			m_pCursorPanel = m_WorldItemPanel[iClosestPanel];
		}
		return;
	}

	// go through all world item panels, find which one is nearest to the cursor
	CUtlVector<WorldItemPanel*> CursorOverPanel;
	for ( int i = 0; i < m_WorldItemPanel.Count(); i++ )
	{
		if ( !m_WorldItemPanel[i]->IsVisible() )
			continue;

		if ( m_WorldItemPanel[i]->IsCursorOver() )
		{
			CursorOverPanel.AddToTail( m_WorldItemPanel[i] );
		}
	}

	if ( CursorOverPanel.Count() <= 0 )
	{
		m_pCursorPanel = NULL;
		return;
	}

	if ( CursorOverPanel.Count() == 1 )
	{
		m_pCursorPanel = CursorOverPanel[0];
		return;
	}

	int cx, cy;
	vgui::input()->GetCursorPos( cx, cy );

	float fNearestDistance = -1;
	for ( int i = 0; i < CursorOverPanel.Count(); i++ )
	{
		int px, py, pw, pt;
		CursorOverPanel[i]->GetBounds( px, py, pw, pt );
		px += pw * 0.5f;
		py += pt * 0.5f;
		int xdiff = px - cx;
		int ydiff = py - cy;
		float fDistance = sqrt( (float) ( xdiff * xdiff ) + ( ydiff * ydiff ) );
		if ( fDistance < fNearestDistance || fNearestDistance == -1 )
		{
			fNearestDistance = fDistance;
			m_pCursorPanel = CursorOverPanel[i];
		}
	}
}

void CASWHudInventoryMode::StartedDraggingWorldItem( WorldItemPanel *pItemPanel )
{
	if ( !pItemPanel )
		return;

	m_hDraggingWorldItem = pItemPanel->m_hWorldItem;
}

void CASWHudInventoryMode::StartedDraggingInventoryItem( InventoryItemPanel *pItemPanel )
{
	if ( !pItemPanel || ( !pItemPanel->GetItemEntity() && pItemPanel->m_GlobalIndex != INVALID_ITEM_ID ) )
		return;

	m_pDraggingFromInventoryPanel = pItemPanel;
}

bool CASWHudInventoryMode::IsCursorOverEquippedInventoryPanel()
{
	return ( m_pInventoryPanelUnderCursor && m_pInventoryPanelUnderCursor->GetParent() && m_pInventoryPanelUnderCursor->GetParent() == m_pEquippedPanel );
}

C_BaseEntity* CASWHudInventoryMode::GetWorldItem( void )
{
	if ( !m_pCursorPanel )
		return NULL;

	return m_pCursorPanel->m_hWorldItem.Get();
}

bool CASWHudInventoryMode::AutoTakeWorldItem( C_BaseEntity *pWorldItem )
{
	if ( pWorldItem == NULL && m_pCursorPanel )
	{
		// see if any world item panel is under our cursor
		pWorldItem = GetWorldItem();
	}
	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( pWorldItem );
	if ( !pWeapon || !pWeapon->GetAttributeContainer() )
		return false;

	const CASW_WeaponInfo *pInfo = pWeapon->GetWeaponInfo();
	if ( !pInfo )
		return false;

	C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();
	if ( !pMarine )
		return false;

	bool bIsQuestItem = false;
	// always allow quest items to be picked up
	CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>(pWeapon->GetAttributeContainer()->GetItem());
	if ( pItem && pItem->IsQuestItem() )
		bIsQuestItem = true;

	bool bUsable = pItem->IsUsableByMarineClass( pMarine );
	C_ASW_Ammo* pAmmo = dynamic_cast<C_ASW_Ammo*>( pWeapon );
	//bool bIsAmmo = pAmmo ? true : false;
	if ( pAmmo && !bIsQuestItem )
	{
		return AutoTakeAmmoPickup( pAmmo );
	}

	bool bSuitUpgrade = false;
	bool bIsIdentified = pWeapon->IsIdentified();
	int iRequiredSuitSlot = 0;
	if ( pWeapon && pWeapon->GetAttributeContainer() && pWeapon->GetAttributeContainer()->GetItem() )
	{
		pItem = static_cast<CASWScriptCreatedItem*>( pWeapon->GetAttributeContainer()->GetItem() );
		KeyValues *pKeys = pItem->GetStaticData()->pKVItem;
		if ( pKeys )
		{
			KeyValues *pItemType = pKeys->FindKey( "item_type" );
			if ( pItemType )
			{
				for ( int i = SLOT_OFFSET_HELMET; i < ASW_SUIT_UPGRADE_SLOTS; i++ )
				{
					const char *szItemType = GetItemTypeForSuitSlot( (SuitSlotOffset_t) i );
					if ( szItemType && pItemType->GetInt( szItemType ) == 1 )
					{
						iRequiredSuitSlot = GetStartInventorySuitUpgradeSlot() + i;
						break;
					}
				}

				bSuitUpgrade = ( pItemType->GetInt( "suit_upgrade" ) == 1 );
			}
		}
	}

	// find first available free slot in the current marine's inventory
	int iMaxWeapons = GetInventoryBeltSlots() + GetInventoryEquipSlots() + GetInventorySuitUpgradeSlots();
	int iChosenSlot = -1;
	int iInitialSlot = 0;
	CUtlVector<int> slotsToSearch;
	if ( !bIsIdentified || ( bIsQuestItem ) )
	{
		// see if we are currently denyed by the class pickup delay
		if ( !pWeapon->AllowedToPickup( pMarine ) )
		{
			//TODO: play a deny sound here
			return false;
		}

		for ( int i = GetInventoryBeltSlots() + GetInventoryEquipSlots() - 1 ; i >= GetInventoryEquipSlots() ; i-- )		// for unidentified items, only try to put them in the belt panel
		{
			slotsToSearch.AddToTail( i );
		}
	}
	else if ( bSuitUpgrade )
	{
		for ( int i = GetStartInventorySuitUpgradeSlot(); i <= GetEndInventorySuitUpgradeSlot(); i++ )	// search suit slots first
		{
			slotsToSearch.AddToTail( i );
		}
		for ( int i = GetInventoryBeltSlots() + GetInventoryEquipSlots() - 1 ; i >= 0 ; i-- )		// search equipped and belt slots in reverse order
		{
			slotsToSearch.AddToTail( i );
		}
	}
	else
	{
		if ( asw_use_item_identification.GetBool() )
		{
			for ( int i = 0 ; i < GetInventoryEquipSlots() ; i++ )		// for regular items search equipped and belt slots
			{
				slotsToSearch.AddToTail( i );
			}
		}
		else
		{
			for ( int i = 0 ; i < GetInventoryBeltSlots() + GetInventoryEquipSlots() ; i++ )		// for regular items search equipped and belt slots
			{
				slotsToSearch.AddToTail( i );
			}
		}
	}

	int nCount = slotsToSearch.Count();
	int iEmptySlot = -1;
	for ( int i = 0; i < nCount ; i++ )
	{
		int iSlot = ( iInitialSlot + slotsToSearch[i] ) % iMaxWeapons;

		if ( bIsQuestItem )
		{
			C_ASW_Ammo* pInvClip = pMarine->GetASWEquippedAmmo( iSlot );
			// check if this is ammo, matches the same ammo type as the one we are trying to pick up and the inventory ammo is not at max stack size
			if ( pMarine->CanStackAmmo( pAmmo, pInvClip ) )
			{
				iChosenSlot = iSlot;
				break;
			}
			else if ( iEmptySlot == -1 && !pMarine->GetWeapon( iSlot ) )
			{
				iEmptySlot = iSlot;
				continue;
			}
		}

		// only suit upgrade parts can be placed into suit upgrade slots
		if ( iSlot >= GetStartInventorySuitUpgradeSlot() && iSlot <= GetEndInventorySuitUpgradeSlot() )
		{
			if ( !bSuitUpgrade )
				continue;

			if ( !bUsable )
				continue;

			if ( iSlot != iRequiredSuitSlot )
				continue;
		}

		if ( !pMarine->GetWeapon( iSlot ) )
		{
			iChosenSlot = iSlot;
			break;
		}
	}

	if ( iChosenSlot == -1 )
	{
		if ( bIsQuestItem && iEmptySlot > -1 )
			iChosenSlot = iEmptySlot;
	}

	if ( !bIsIdentified || bIsQuestItem )
	{
		m_pBeltPanel->PickedUpNewItem( iChosenSlot );
	}

	if ( iChosenSlot == -1 )		// no free slots for this item
	{
		CLocalPlayerFilter filter;
		filter.UsePredictionRules();
		if ( pMarine->GetMarineProfile() )
		{
			char buffer[128];
			Q_snprintf(buffer, sizeof(buffer), "%s%d", pMarine->GetMarineProfile()->m_Chatter[CHATTER_QUESTION], random->RandomInt(0, pMarine->GetMarineProfile()->m_iChatterCount[CHATTER_QUESTION] -1 ));
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, buffer );
		}

		IGameEvent *event = gameeventmanager->CreateEvent( "instructor_server_hint_create" );
		if ( event )
		{
			event->SetString( "hint_replace_key", "INVENTORY FULL" );
			event->SetInt( "hint_target", pWeapon->entindex() );
			event->SetInt( "hint_timeout", 3 );
			event->SetString( "hint_icon_onscreen", "icon_no" );
			event->SetString( "hint_caption", "#asw_inventory_full" );
			gameeventmanager->FireEventClientSide( event );
		}
		return false;
	}

	// request a pick up of this item
	engine->ClientCmd( VarArgs( "cl_pickup %d %d", pWeapon->entindex(), iChosenSlot ) );

	// TODO: don't play sound until server has confirmed item has gone into your inventory
	if ( pInfo->m_szPickupSound && pInfo->m_szPickupSound[0] )
	{
		CLocalPlayerFilter filter;
		filter.UsePredictionRules();
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, pInfo->m_szPickupSound );
	}
	return true;
}

bool CASWHudInventoryMode::AutoTakeAmmoPickup( C_ASW_Ammo* pAmmo )
{
	if ( !pAmmo )
		return false;

	const CASW_WeaponInfo *pInfo = pAmmo->GetWeaponInfo();
	if ( !pInfo )
		return false;

	C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();
	if ( !pMarine )
		return false;

	if ( !ASWGameRules()->MarineCanPickupAmmo( pMarine, pAmmo ) )
	{
		CLocalPlayerFilter filter;
		if ( pMarine->GetMarineProfile() )
		{
			char buffer[128];
			Q_snprintf(buffer, sizeof(buffer), "%s%d", pMarine->GetMarineProfile()->m_Chatter[CHATTER_QUESTION], random->RandomInt(0, pMarine->GetMarineProfile()->m_iChatterCount[CHATTER_QUESTION] -1 ));
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, buffer );
		}

		IGameEvent *event = gameeventmanager->CreateEvent( "instructor_server_hint_create" );
		if ( event )
		{
			// these are the things we need to set
			event->SetString( "hint_replace_key", "INVALID AMMO" );
			event->SetInt( "hint_target", pAmmo->entindex() );
			event->SetInt( "hint_timeout", 3 );
			event->SetString( "hint_icon_onscreen", "icon_no" );
			event->SetString( "hint_caption", ASWGameRules()->GetEquipDenialMessage() );
			gameeventmanager->FireEventClientSide( event );
		}
		return false;
	}

	// request a pick up of this item
	engine->ClientCmd( VarArgs( "cl_pickup %d %d", pAmmo->entindex(), 0 ) );

	// TODO: don't play sound until server has confirmed item has gone into your inventory
	if ( pInfo->m_szPickupSound && pInfo->m_szPickupSound[0] )
	{
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, pInfo->m_szPickupSound );
	}
	return true;
}

bool CASWHudInventoryMode::GetScreenSpaceBounds( C_BaseEntity *pEnt, int iPadding, Vector &topLeft, Vector &bottomRight )
{
	if ( !pEnt )
		return false;

	MDLCACHE_CRITICAL_SECTION();
	Vector mins, maxs;
	pEnt->GetRenderBoundsWorldspace( mins,maxs );


	// pull out all 8 corners of this volume
	Vector worldPos[8];
	Vector screenPos[8];
	worldPos[0] = mins;
	worldPos[1] = mins; worldPos[1].x = maxs.x;
	worldPos[2] = mins; worldPos[2].y = maxs.y;
	worldPos[3] = mins; worldPos[3].z = maxs.z;
	worldPos[4] = mins;
	worldPos[5] = maxs; worldPos[5].x = mins.x;
	worldPos[6] = maxs; worldPos[6].y = mins.y;
	worldPos[7] = maxs; worldPos[7].z = mins.z;

	// convert them to screen space
	for (int k=0;k<8;k++)
	{
		debugoverlay->ScreenPosition( worldPos[k], screenPos[k] );
	}

	// find the rectangle bounding all screen space points
	topLeft = screenPos[0];
	bottomRight = screenPos[0];
	for (int k=0;k<8;k++)
	{
		topLeft.x = MIN(screenPos[k].x, topLeft.x);
		topLeft.y = MIN(screenPos[k].y, topLeft.y);
		bottomRight.x = MAX(screenPos[k].x, bottomRight.x);
		bottomRight.y = MAX(screenPos[k].y, bottomRight.y);
	}

	// pad it a bit
	topLeft.x -= iPadding;
	topLeft.y -= iPadding;
	bottomRight.x += iPadding;
	bottomRight.y += iPadding;

	return true;
};

// auto-equips the weapon
bool CASWHudInventoryMode::AutoUseInventoryItem( C_ASW_Weapon *pWeapon )
{
	if ( !pWeapon )
		return false;

	const CASW_WeaponInfo* pWI = pWeapon->GetWeaponInfo();
	if ( !pWI )
		return false;

	C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();
	if ( !pMarine )
		return false;


	int iSlot = 0;
	if ( pMarine->GetWeapon( 1 ) == NULL )
	{
		iSlot = 1;
	}
	if ( pWI->m_bExtra )
	{
		iSlot = 2;
	}
	engine->ClientCmd( VarArgs( "cl_moveinventory %d %d", pWeapon->entindex(), iSlot ) );
	
	if ( pWI->m_szPickupSound && pWI->m_szPickupSound[0] )
	{
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, pWI->m_szPickupSound );
	}	

	return true;
}

void __MsgFunc_ASWPickupAmmoAnimate( bf_read &msg )
{
	// item id first
	int iItemId = msg.ReadShort();	
	asw_item_scriptfile_data *pStaticData = ASWItemSystem()->GetASWStaticDataForItem( iItemId );
	if ( !pStaticData )
		return;

	CASW_WeaponInfo* pInfo = ASWEquipmentList()->GetWeaponDataFor( pStaticData->m_pszItemClassname );
	if ( !pInfo )
		return;

	// then get the amount we gave
	int iAmmoGiven = msg.ReadShort();	

	// item position second
	Vector vecStartPos;
	vecStartPos.x = msg.ReadFloat();
	vecStartPos.y = msg.ReadFloat();
	vecStartPos.z = msg.ReadFloat();

	Vector vecScreenPos;
	debugoverlay->ScreenPosition( vecStartPos, vecScreenPos );

	// end pos
	CASWHudInventoryMode *pInventoryMode = dynamic_cast<CASWHudInventoryMode*>( GET_HUDELEMENT( CASWHudInventoryMode ) );
	if ( !pInventoryMode )
		return;

	int iEndX = 0, iEndY = 0;
	if ( pStaticData->m_bIsQuestItem )
	{
		// hack the position for quest items for now
		iEndX = ScreenWidth() - YRES(44);
		iEndY = ScreenHeight()/2;
	}
	else
	{
		int iWepX, iWepY;
		int iPanelX = 0, iPanelY = 0;
		pInventoryMode->GetEquippedPanel()->GetWeaponHudPos( 0, iWepX, iWepY );
		pInventoryMode->GetEquippedPanel()->LocalToScreen( iPanelX, iPanelY );
		iEndX = iPanelX + iWepX;
		iEndY = iPanelY - YRES(32);
	}

	animated_pickup_params_t params;
	params.iStartX = vecScreenPos[0] - YRES(16);
	params.iStartY = vecScreenPos[1] - YRES(16);
	params.iEndX = iEndX;
	params.iEndY = iEndY;
	params.pszIconImage = pInfo->szEquipIcon;
	params.iTall = YRES(32);
	params.iWide = YRES(32);
	params.flDuration = 0.65f;
	params.iAmount = iAmmoGiven;
	params.rgbColor = Color(228, 222, 202, 255);

	new CASWAnimatedPickupIcon( params, pInventoryMode );
}
USER_MESSAGE_REGISTER( ASWPickupAmmoAnimate );

void __MsgFunc_ASWPickupWeaponAnimate( bf_read &msg )
{
	// item id first
	int iItemId = msg.ReadShort();	
	asw_item_scriptfile_data *pStaticData = ASWItemSystem()->GetASWStaticDataForItem( iItemId );
	if ( !pStaticData )
		return;

	CASW_WeaponInfo* pInfo = ASWEquipmentList()->GetWeaponDataFor( pStaticData->m_pszItemClassname );
	if ( !pInfo )
		return;

	// item position second
	Vector vecStartPos;
	vecStartPos.x = msg.ReadFloat();
	vecStartPos.y = msg.ReadFloat();
	vecStartPos.z = msg.ReadFloat();

	Vector vecScreenPos;
	debugoverlay->ScreenPosition( vecStartPos, vecScreenPos );

	// end pos
	CASWHudInventoryMode *pInventoryMode = dynamic_cast<CASWHudInventoryMode*>( GET_HUDELEMENT( CASWHudInventoryMode ) );
	if ( !pInventoryMode )
		return;

	int iEndX = 0, iEndY = 0;
	int iWepX, iWepY;
	int iPanelX = 0, iPanelY = 0;
	pInventoryMode->GetBeltPanel()->GetNewItemHudPos( iWepX, iWepY );
	pInventoryMode->GetBeltPanel()->LocalToScreen( iPanelX, iPanelY );
	iEndX = iPanelX + iWepX;
	iEndY = iPanelY + iWepY;

	animated_pickup_params_t params;
	params.iStartX = vecScreenPos[0] - YRES(30);
	params.iStartY = vecScreenPos[1] - YRES(18);
	params.iEndX = iEndX - XRES(36);
	params.iEndY = iEndY;
	params.pszIconImage = pInfo->szEquipIcon;
	params.iWide = YRES(60);
	params.iTall = YRES(34);
	params.flDuration = 0.7f;
	params.bShowAmount = false;
	params.rgbColor = Color(228, 222, 202, 255);

	new CASWAnimatedPickupIcon( params, pInventoryMode );
}
USER_MESSAGE_REGISTER( ASWPickupWeaponAnimate );

void __MsgFunc_ASWPickupCrystalAnimate( bf_read &msg )
{
	// get the type of a crystal (0=health, 1=power, 2=money)
	int iCrystalType = msg.ReadShort();	
	int iAmount = msg.ReadShort();	

	// item position second
	Vector vecStartPos;
	vecStartPos.x = msg.ReadFloat();
	vecStartPos.y = msg.ReadFloat();
	vecStartPos.z = msg.ReadFloat();

	Vector vecScreenPos;
	debugoverlay->ScreenPosition( vecStartPos, vecScreenPos );

	//CASWHudMoney
	//CASWPlayerHealthBar
	//GetAbilityPanel

	CASWHudInventoryMode *pInventoryMode = dynamic_cast<CASWHudInventoryMode*>( GET_HUDELEMENT( CASWHudInventoryMode ) );
	if ( !pInventoryMode )
		return;	

	int iEndX = 0, iEndY = 0;
	int iPanelX = 0, iPanelY = 0;
	Color color = Color( 255, 255, 255, 255 );
	char *szIconName;
	int iSize = YRES(21);
	bool bShowAmount = true;

	// health
	if ( iCrystalType == 0 )
	{
		CASWPlayerHealthBar *pHealthbar = dynamic_cast<CASWPlayerHealthBar*>( GET_HUDELEMENT( CASWPlayerHealthBar ) );
		if ( !pHealthbar )
			return;

		int w = 0;
		int h = 0;
		pHealthbar->GetSize( w, h );
		pHealthbar->LocalToScreen( iPanelX, iPanelY );
		iEndX = iPanelX + (w/2);
		iEndY = iPanelY + (h/2);

		color = Color( 255, 120, 120, 255 );
		szIconName = "hud/icon_crystal_health";
		iSize = YRES(23);
	}
	// power
	else if ( iCrystalType == 1 )
	{
		int w = 0;
		int h = 0;
		pInventoryMode->GetAbilityPanel()->GetSize( w, h );
		pInventoryMode->GetAbilityPanel()->LocalToScreen( iPanelX, iPanelY );
		iEndX = iPanelX + (w/2);
		iEndY = iPanelY + (h/2);

		color = Color( 255, 195, 125, 255 );
		szIconName = "hud/icon_crystal_power";
		bShowAmount = false;
	}
	// money
	else
	{	
		CASWHudMoney *pHudMoney = dynamic_cast<CASWHudMoney*>( GET_HUDELEMENT( CASWHudMoney ) );
		if ( !pHudMoney )
			return;

		int w = 0;
		int h = 0;
		pHudMoney->GetSize( w, h );
		pHudMoney->LocalToScreen( iPanelX, iPanelY );
		iEndX = iPanelX + (w/2);
		iEndY = iPanelY + (h/2);

		color = Color( 130, 185, 255, 255 );
		szIconName = "hud/icon_crystal_money";
		iSize = YRES(13);
	}

	// end pos
	animated_pickup_params_t params;
	params.iStartX = vecScreenPos[0] - YRES(4);
	params.iStartY = vecScreenPos[1] - YRES(4);
	params.iEndX = iEndX;
	params.iEndY = iEndY;
	params.pszIconImage = szIconName;
	params.iTall = iSize;
	params.iWide = iSize;
	params.flDuration = 0.75f;
	params.bShowAmount = bShowAmount;
	params.iAmount = iAmount;
	params.rgbColor = color;
	params.rgbBgColor = Color( 0, 0, 0, 0 );

	new CASWAnimatedPickupIcon( params, pInventoryMode );
}
USER_MESSAGE_REGISTER( ASWPickupCrystalAnimate );