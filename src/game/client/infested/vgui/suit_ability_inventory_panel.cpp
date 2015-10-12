#include "cbase.h"
#include "suit_ability_inventory_panel.h"
#include "asw_shareddefs.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/ProgressBar.h>
#include "iclientmode.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "c_asw_weapon.h"
#include "asw_persistent_items.h"
#include "inventory_ability_panel.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "asw_input.h"
#include "asw_persistent_marines.h"
#include "asw_marine_profile.h"
#include "controller_focus.h"
#include <vgui_controls/AnimationController.h>
#include "asw_weapon_ability_shared.h"
#include "asw_hud_objective.h"
#include "asw_hud_minimap.h" // asw

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_item_hotbar_hud;
extern ConVar asw_use_item_identification;

SuitAbilityInventoryPanel::SuitAbilityInventoryPanel(vgui::Panel *parent, const char *name) : BaseClass( parent, name )
{
	m_bInventoryOpen = false;
	m_bLayoutInitialized = false;

	/*
	m_pSuitPowerChargingBar = new vgui::ProgressBar(this, "SuitPowerChargingBar");
	m_pSuitPowerChargingBar->SetProgress(0.0f);

	m_pSuitPowerBarBG = new vgui::ProgressBar(this, "SuitPowerBarBG");
	m_pSuitPowerBarBG->SetProgress(1.0f);
	m_pSuitPowerBarBG->SetPaintBackgroundEnabled( false );
	m_pSuitPowerBar = new vgui::ProgressBar(this, "SuitPowerBar");
	m_pSuitPowerBar->SetProgress(0.0f);

	//m_pSuitPowerBar->SetProgressDirection( 2 ); //NORTH
	*/
}

void SuitAbilityInventoryPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetPaintBackgroundEnabled(true);
	SetPaintBackgroundType(2);
}

void SuitAbilityInventoryPanel::PerformLayout()
{
	LayoutItemPanels();

	int w, h;
	GetSize( w, h );

	//
	int iMapH = 175;
	int iMapW = iMapH;
	int iBarWidth = YRES(ASW_HEALTHBAR_WIDTH);

	CASWHudMinimap* pMap = GET_HUDELEMENT( CASWHudObjective )->GetMinimap();
	if ( pMap )
		pMap->GetSize( iMapW, iMapH );

	SetPos( (ScreenWidth()/2 - iMapH/2 - iBarWidth) - w, ScreenHeight()-h-YRES(12));
}

void SuitAbilityInventoryPanel::UpdateInventoryAnimations( void )
{

}

void SuitAbilityInventoryPanel::OnThink()
{
	BaseClass::OnThink();

	if ( !m_bLayoutInitialized )
	{
		LayoutItemPanels();
		m_bLayoutInitialized = true;
	}

	/*
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine )
		return;

	// progress bar segement setup
	int gapFG = YRES(4);
	//int gapBG = YRES(2);
	float flMaxPower = float(pMarine->m_iMaxSuitPower);
	float flPower = float(pMarine->GetSuitPower());
	int iWide = m_pSuitPowerBar->GetWide();
	int segFG = MAX( 1, ( (iWide / flMaxPower) - gapFG ));
	//int segBG = MAX( 1, ( (iWide / flMaxPower) - gapBG ));

	m_pSuitPowerBar->SetSegmentInfo( gapFG, segFG-(gapFG/flMaxPower) );
	m_pSuitPowerBarBG->SetSegmentInfo( gapFG, segFG-(gapFG/flMaxPower)  );
	m_pSuitPowerChargingBar->SetSegmentInfo( 0, 1 );

	// get the progress of the bar for drawing (adjust by a small amount
	// to handle rounding error, e.g. values like 0.6999999)
	const float flProgressEpsilon = 0.001f;
	float flProgress = flPower / flMaxPower + flProgressEpsilon;
	

	m_pSuitPowerBar->SetBarInset( gapFG-YRES(1) );
	m_pSuitPowerBarBG->SetBarInset( gapFG-YRES(1) );
	m_pSuitPowerBar->SetProgress( flProgress );
	m_pSuitPowerBar->SetFgColor( Color( 235, 175, 54, 225 ) );
	//"effects/combine_binocoverlay"
	m_pSuitPowerBarBG->SetFgColor( Color( 82, 80, 90, 220 ) );

	m_pSuitPowerChargingBar->SetBarInset( 0 );
	m_pSuitPowerChargingBar->SetProgress( MIN( (gpGlobals->curtime - pMarine->GetSuitPowerRechargeStart()) / ASW_SUITPOWER_RECHARGE_DELAY, 1 ) );
	m_pSuitPowerChargingBar->SetFgColor( Color( 240, 180, 60, 50 ) );
	*/
}

void SuitAbilityInventoryPanel::UpdateItems()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine )
		return;

	// pull out equipped items
	char szItemPanelName[ 32 ];
	Q_strncpy( szItemPanelName, "ItemPanel1", sizeof(szItemPanelName) );
	int nItemPanelNameIndex = Q_strlen( szItemPanelName ) - 1;

	int iNumSlots = GetEndInventorySlot() - GetStartInventorySlot() + 1;
	for ( int i = 0; i < iNumSlots ; i++ )
	{
		if ( i >= m_ItemPanels.Count() )
		{
			szItemPanelName[ nItemPanelNameIndex ] = '1' + i;

			InventoryAbilityPanel *pItemPanel = new InventoryAbilityPanel( this, szItemPanelName );
			m_ItemPanels.AddToTail( pItemPanel );
			InvalidateLayout();
		}

		//m_ItemPanels[i]->SetIsInAbilityPanel();
		m_ItemPanels[i]->SetItemEntity( pMarine->GetWeapon( i + GetStartInventorySlot() ) );

		C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( pMarine->GetWeapon( i + GetStartInventorySlot() ) );
		if ( pWeapon && pWeapon == pMarine->GetSelectedSuitAbility() )
			m_ItemPanels[i]->SetVisible( true );
	}
}

bool SuitAbilityInventoryPanel::FinishedDraggingWorldItem( C_BaseEntity *pEntity )
{
	return false;
}

bool SuitAbilityInventoryPanel::FinishedDraggingInventoryItem( InventoryItemPanel *pItemPanel )
{
	return false;
	//LayoutItemPanels();
	//return BaseClass::FinishedDraggingInventoryItem( pItemPanel );
}

bool SuitAbilityInventoryPanel::DraggedItemToWorld( InventoryItemPanel *pItemPanel )
{
	return false;
}

void SuitAbilityInventoryPanel::LayoutItemPanels()
{
	// lay out the item panels
	int w, h, x, y;
	w = h = x= y = 1;
	//int iBarWidth = YRES(30);
	int x_pos = m_iBorder;
	int y_pos = m_iBorder;
	//int row = 4;
	int iPanels = m_ItemPanels.Count();
	for ( int i = 0; i < iPanels ; i++ )
	{
		//m_ItemPanels[i]->SetPos( x_pos, y_pos );
		//m_ItemPanels[i]->SetPos( x_pos + iBarWidth, y_pos + i * ( h + m_iPadding ) );
		m_ItemPanels[i]->SetPos( x_pos + i * ( w + m_iPadding ), y_pos );

		m_ItemPanels[i]->InvalidateLayout( true );
		m_ItemPanels[i]->GetSize( w, h );
	}

	/*
	m_pSuitPowerBar->SetBounds( x_pos, y_pos + h + YRES(2), ( iPanels - 1 ) * ( w + m_iPadding ) + w, h * 0.5 );
	m_pSuitPowerBarBG->SetBounds( x_pos, y_pos + h + YRES(2), ( iPanels - 1 ) * ( w + m_iPadding ) + w, h * 0.5 );
	//m_pSuitPowerChargingBar->SetBounds( x_pos, y_pos + h, ( iPanels - 1 ) * ( w + m_iPadding ) + w, m_iPadding/2 );
	m_pSuitPowerChargingBar->SetBounds( x_pos, y_pos + h + YRES(2), ( iPanels - 1 ) * ( w + m_iPadding ) + w, h * 0.5 );
	*/

	SetSize( x_pos + ( iPanels - 1 ) * ( w + m_iPadding*2 ) + w, h + m_iBorder*2 );
}
