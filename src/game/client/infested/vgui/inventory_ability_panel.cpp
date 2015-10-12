#include "cbase.h"
#include "inventory_ability_panel.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/ProgressBar.h>
#include <vgui_controls/AnimationController.h>
#include <vgui_controls/CircularProgressBar.h>
#include "vgui/ILocalize.h"
#include "hud.h"
#include "iclientmode.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "asw_persistent_items.h"
#include "c_asw_weapon.h"
#include "asw_input.h"
#include "asw_hud_inventory_mode.h"
#include "asw_hud_objective.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "c_asw_ammo.h"
#include "asw_gamerules.h"
#include "asw_ammodef.h"
#include "asw_persistent_marines.h"
#include "controller_focus.h"
#include "asw_model_panel.h"
#include "asw_marine_skills.h"
#include "asw_marine_profile.h"
#include "asw_weapon_ability_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_item_hotbar_hud;
extern ConVar asw_use_item_identification;

#define ASW_ABILITY_PANEL_HEIGHT	28
#define ASW_ABILITY_PANEL_WIDTH		28

static char const *s_KeyBindCommands[]={
	"+ability1",
	"+ability2",
	"+ability3",
	"+ability4",
	"+ability5",
};


InventoryAbilityPanel::InventoryAbilityPanel(vgui::Panel *parent, const char *name) : BaseClass( parent, name )
{
	m_iAbilityCost = 0;
	m_pAbility_Selected = NULL;
}

InventoryAbilityPanel::~InventoryAbilityPanel()
{
	if ( GetControllerFocus() )
	{
		//GetControllerFocus()->RemoveFromFocusList( this );
	}
}

void InventoryAbilityPanel::SetItemEntity( C_BaseEntity *pEntity )
{
	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( pEntity );
	if ( !pWeapon  || !pWeapon->GetAttributeContainer() )
	{
		SetItem( NULL );
		return;
	}

	if ( pEntity )
	{
		m_hEntity = pEntity;
		m_bRequiresEntity = true;
	}

	CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>(pWeapon->GetAttributeContainer()->GetItem());
	if ( pItem )
	{
		// set whether the item is identified or not
		m_bIsIdentified = true;
		SetItem( pItem, pWeapon->GetEquipIconName() );
	}

	UpdateColors( pItem );
	UpdateIconsAndInfo( pItem );
	UpdateAttributes( pItem );
}

void InventoryAbilityPanel::ResetBackgroundImagePanel()
{
	m_pBackgroundImagePanel->SetVisible( false );
}

void InventoryAbilityPanel::SetItem( CASWScriptCreatedItem *pItem, const char *pszIcon )
{
	if ( !pItem || !pItem->IsValid() )
	{
		m_hEntity = NULL;
		m_bRequiresEntity = false;
		m_GlobalIndex = INVALID_ITEM_ID;

		ResetBackgroundImagePanel();
		m_pItemImagePanel->SetVisible( false );
		m_pItemModelPanel->SetVisible( false );
		m_pAmmoBGLabel->SetVisible( false );
		m_pAmmoImage1Panel->SetVisible( false );
		m_pAmmoImage2Panel->SetVisible( false );
		for ( int i=0; i<ASW_MAX_ATTRIBUTES_ON_ITEM; i++ )
		{
			m_pAttribDots[i]->SetVisible( false );
		}
		m_pItemLevelLabel->SetVisible( false );
		m_pItemLevelBgImage->SetVisible( false );
		m_pAmmoCount1Label->SetVisible( false );
		m_pAmmoCount2Label->SetVisible( false );
		m_pKeyBindLabel->SetVisible( false );
		m_pRefireCircle->SetVisible(false);
		SetPaintBorderEnabled( false );

		m_pRefireCircle->SetVisible(false);
		SetPaintBorderEnabled( false );
		m_bIsAmmo = false;
		m_bIsQuestItem = false;
		m_bIsActiveWeapon = false;
		m_bIsConsumable = false;
		m_bIsIdentified = true;
		m_iAbilityCost = 0;
		m_bForceIdentified = false;
		m_iLastCount = -1;

		SetBgColor( Color( 0, 0, 0, 80 ) );
		return;
	}

	// ICON IMAGE
	const char *pszIconImage = "";
	if ( pItem->IsSuitAbility() )
	{
		C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
		if ( !pPlayer )
			return;

		C_ASW_Marine *pMarine = pPlayer->GetMarine();
		CASW_Weapon_Ability *pWeapon = dynamic_cast<CASW_Weapon_Ability*>( m_hEntity.Get() );
		if ( !pMarine || !pMarine->GetMarineProfile() || !pWeapon )
			return;

		CASW_Skill_Details *pDetails = MarineSkills()->GetSkillDetails(pMarine->GetMarineProfile()->GetMarineClass(), pWeapon->GetSkillIndex() );
		if ( pDetails )
			pszIconImage = pDetails->m_szTextureName;

		m_iAbilityCost = pWeapon->GetAbilityCost();
	}
	
	m_pItemImagePanel->SetImage( pszIconImage );
	m_pRefireCircle->SetFgImage( pszIconImage );

	if ( pItem->GetGlobalIndex() == m_GlobalIndex )
	{
		UpdateColors( pItem );
		UpdateIconsAndInfo( pItem );
		return;
	}

	m_GlobalIndex = pItem->GetGlobalIndex();
	m_hEntity = NULL;
	m_bRequiresEntity = false;

	m_pAmmoCount1Label->SetVisible( m_bIsIdentified );
	m_pItemImagePanel->SetVisible( true );

	// TODO: Set labels
	//m_pLevelLabel->SetVisible( false );

	InvalidateLayout();
	UpdateColors( pItem );
	UpdateIconsAndInfo( pItem );
}

void InventoryAbilityPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	//BaseClass::ApplySchemeSettings(pScheme);

	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 0 );

	m_pAbility_Selected =	pScheme->GetBorder("ASWInventorySelectWeapon");

	m_hVerySmallFont = pScheme->GetFont("Sansman8", true);
	m_hKeyBindFont = pScheme->GetFont("ItemKeybindFont", true);

	SetBorder(m_pAbility_Selected);
	SetPaintBorderEnabled(false);

	SetBgColor( Color( 0, 0, 0, 80 ) );

	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( m_hEntity.Get() );
	if ( pWeapon )
	{
		CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>(pWeapon->GetAttributeContainer()->GetItem());
		UpdateColors( pItem );
		UpdateIconsAndInfo( pItem );
	}	
}

void InventoryAbilityPanel::UpdateColors( CASWScriptCreatedItem *pItem )
{
	int height;
	int width;
	GetSize( width, height );

	SetPaintBorderEnabled(false);
	ResetBackgroundImagePanel();

	m_pItemImagePanel->SetDrawColor( Color( 64, 128, 255, 255 ) );
	m_pAmmoCount1Label->SetFgColor(Color(220,220,220,255));
	m_pAmmoCount2Label->SetFgColor(Color(220,220,220,255));
	m_pAmmoImage1Panel->SetDrawColor( Color( 64, 128, 255, 255 ) );
	
	m_pKeyBindLabel->SetFgColor(Color(255,255,230,255));
	m_pKeyBindLabel->SetFont(m_hKeyBindFont);
	m_pAmmoCount1Label->SetFont(m_hVerySmallFont);

	SetBgColor( Color( 0, 0, 0, 160 ) );
	
	bool bAbilityActivated = false;
	bool bAbilitySelected = false;
	int iSuitPower = 0;

	if ( GetItemEntity() )
	{
		C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
		if ( pPlayer && pPlayer->GetMarine() )
		{
			C_ASW_Marine *pMarine = pPlayer->GetMarine();
			if ( pMarine && pMarine->GetSelectedSuitAbility() == GetItemEntity() )  // this isn't being used anymore
			{
				bAbilitySelected = true;
				if ( pMarine->IsCastingSuitAbility() )
				{
					bAbilityActivated = true;
				}
				if ( ASWInput()->ControllerModeActive() || pMarine->IsCastingSuitAbility() )
				{
					SetPaintBorderEnabled( true );
				}
				
				//SetBorder(m_pAbility_Selected);
			}
			
			iSuitPower = pMarine->GetSuitPower();
		}	
	}
	else if ( !m_bRequiresEntity )  // this should only get called during the loadout screen - we don't have real entities at that point, only script items
	{
		// LOADOUT CODE GOES HERE
	}

	// do this on both the loadout screen and in the game inventory
	if ( pItem && pItem->IsValid() )
	{
		if ( ASWInput()->ControllerModeActive() )
		{
			// Highlighting scheme when using the controller
			if ( bAbilitySelected )
			{
				if ( m_iAbilityCost > iSuitPower )
					m_pItemImagePanel->SetDrawColor( Color( 255, 32, 32, 255 ) );
				else
					if ( bAbilityActivated )
						m_pItemImagePanel->SetDrawColor( Color( 255, 215, 255, 255 ) );
					else
						m_pItemImagePanel->SetDrawColor( Color( 255, 215, 74, 255 ) );
			}
			else
			{
				if ( m_iAbilityCost > iSuitPower )
					m_pItemImagePanel->SetDrawColor( Color( 128, 0, 0, 200 ) );
				else
					m_pItemImagePanel->SetDrawColor( Color( 135, 105, 60, 220 ) );
			}
		}
		else
		{
			// Highlighting scheme when using the mouse
			if ( bAbilityActivated )
			{
				if ( m_iAbilityCost > iSuitPower )
					m_pItemImagePanel->SetDrawColor( Color( 255, 32, 32, 255 ) );
				else
					m_pItemImagePanel->SetDrawColor( Color( 255, 215, 74, 255 ) );
			}
			else
			{
				if ( m_iAbilityCost > iSuitPower )
					m_pItemImagePanel->SetDrawColor( Color( 128, 0, 0, 200 ) );
				else
					m_pItemImagePanel->SetDrawColor( Color( 135, 105, 60, 220 ) );
			}
		}
	}
}

void InventoryAbilityPanel::UpdateIconsAndInfo( CASWScriptCreatedItem *pItem )
{
	m_pBackgroundImagePanel->SetVisible( false );
	m_pItemLevelLabel->SetVisible( false );
	m_pItemLevelBgImage->SetVisible( false );
	//m_pItemImagePanel->SetVisible( false );
	m_pItemModelPanel->SetVisible( false );
	m_pAmmoBGLabel->SetVisible( false );
	m_pAmmoImage1Panel->SetVisible( false );
	m_pAmmoImage2Panel->SetVisible( false );
	m_pAmmoCount1Label->SetVisible( false );
	m_pAmmoCount2Label->SetVisible( false );
	m_pSuitSlotLabel->SetVisible( false );
	m_pRefireCircle->SetVisible( false );

	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( GetItemEntity() );
	if ( !pWeapon )
	{
		//check if we just used an offhand weapon up
		//DisplaySelectOverlay( 0 );
		return;
	}

	if ( pWeapon->m_flNextPrimaryAttack >= gpGlobals->curtime )
	{
		float flTotal = pWeapon->GetFireRate();
		float flTimeLeft = pWeapon->m_flNextPrimaryAttack - gpGlobals->curtime;
		float flFraction = flTimeLeft / flTotal;
		if ( flFraction < 0.99 && flFraction > 0 )
		{
			//Msg( "Progress = %f\n", flFraction );
			m_pRefireCircle->SetBgColor( Color( 0, 0, 0, 0 ) );
			m_pRefireCircle->SetFgColor( Color( 10, 10, 10, 230 ) );
			m_pRefireCircle->SetVisible( true );
			m_pRefireCircle->SetProgress( flFraction );
		}
	}
}


void InventoryAbilityPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	int height = YRES( ASW_ABILITY_PANEL_HEIGHT );
	int width = YRES( ASW_ABILITY_PANEL_WIDTH );

	//int y_pos = -YRES(4);

	SetSize( width, height );

	UpdateKeyBindings();

	m_pItemImagePanel->SetBounds( 0, 0, width, height );
	m_pRefireCircle->SetBounds( 0, 0, width, height );

	if ( m_pBackgroundImagePanel )
	{
		int bgsize = width - YRES(10);
		// not sure we are going to use this or not
		m_pBackgroundImagePanel->SetBounds( (width/2)-(bgsize/2)-10, (height/2)-(bgsize/2)-10, bgsize+20, bgsize+20 );
	}

	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( m_hEntity.Get() );
	if ( pWeapon )
	{
		UpdateIconsAndInfo( static_cast<CASWScriptCreatedItem*>( pWeapon->GetAttributeContainer()->GetItem() ) );
	}
}

void InventoryAbilityPanel::OnThink()
{
	BaseClass::OnThink();

	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( m_hEntity.Get() );
	if ( pWeapon )
	{
		UpdateColors( static_cast<CASWScriptCreatedItem*>(pWeapon->GetAttributeContainer()->GetItem()) );
	}

}

bool InventoryAbilityPanel::MouseClick(int x, int y, bool bRightClick, bool bDown)
{
	return false;
}

/*
void InventoryAbilityPanel::OnMouseReleased( vgui::MouseCode code )
{
	// detect 360 controller presses
	if ( ASWInput() && ASWInput()->InventoryModeActive() && ASWInput()->ControllerModeActive() )
	{		
		CASWHudInventoryMode *pInventoryMode = GET_HUDELEMENT( CASWHudInventoryMode );
		if ( pInventoryMode )
		{
			if ( code == MOUSE_RIGHT )	// B button
			{
				// Drop weapon
				pInventoryMode->DraggedItemToWorld( this );
			}
			else			// A button
			{
				// if already dragging something around
				if ( pInventoryMode->m_pDraggingFromInventoryPanel )
				{
					pInventoryMode->FinishedDraggingItem( -1, -1 );
				}
				else
				{
					pInventoryMode->StartedDraggingInventoryItem( this );
				}
			}
			UpdateKeyBindings();
		}
	}
}
*/

void InventoryAbilityPanel::UpdateKeyBindings()
{
	m_pKeyBindLabel->SetVisible(false);

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;
	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine )
		return;
	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( GetItemEntity() );
	if ( !pWeapon )
		return;

	// bind the suit ability slot keys
	for ( int i=GetStartAbilitySlot() ; i <= GetEndAbilitySlot(); i++ )
	{
		if ( pWeapon == pMarine->GetASWWeapon(i) )
		{
			Q_snprintf(m_szUseKeyText, sizeof(m_szUseKeyText), "%s", ASW_FindKeyBoundTo(s_KeyBindCommands[i-GetStartAbilitySlot()]));
			// copy the found key into wchar_t format (localize it if it's a token rather than a normal keyname)
			wchar_t keybuffer[24];
			if (m_szUseKeyText[0] == '#')
			{
				const wchar_t *pLocal = g_pVGuiLocalize->Find(m_szUseKeyText);
				if (pLocal)
					wcsncpy(keybuffer, pLocal, 24);
				else
					g_pVGuiLocalize->ConvertANSIToUnicode(m_szUseKeyText, keybuffer, sizeof(keybuffer));
			}
			else
				g_pVGuiLocalize->ConvertANSIToUnicode(m_szUseKeyText, keybuffer, sizeof(keybuffer));

			m_pKeyBindLabel->SetText( keybuffer );
			// size and set visible the keybinding labels
			m_pKeyBindLabel->SetBounds( GetWide()-YRES(7), 0, YRES(7), YRES(7) );
			m_pKeyBindLabel->SetVisible(true);
			break;
		}
	}
}
