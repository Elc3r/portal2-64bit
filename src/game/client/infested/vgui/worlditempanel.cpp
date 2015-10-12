#include "cbase.h"
#include "WorldItemPanel.h"
#include "engine/IVDebugOverlay.h"
#include "asw_input.h"
#include "c_asw_player.h"
#include "c_asw_weapon.h"
#include "c_asw_ammo.h"
#include "asw_gamerules.h"
#include "asw_hud_inventory_mode.h"
#include "asw_usableobjectsenumerator.h"
#include <vgui_controls/Label.h>
#include <vgui/ISurface.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_usable_weapons;

WorldItemPanel::WorldItemPanel( vgui::Panel *parent, const char *name ) : vgui::Panel( parent, name ), CASW_VGUI_Ingame_Panel()
{
	SetWorldPositionCurrentFrame( true );

	m_pFullAmmoLabel = new vgui::Label( this, "FullAmmoLabel", "" );
	m_pFullAmmoLabel->SetMouseInputEnabled( false );

	m_bDrawBrackets = true;
}

void WorldItemPanel::SetWorldItem( C_BaseEntity *pWorldItem )
{
	m_hWorldItem = pWorldItem;
	m_bDrawBrackets = true;
}

void WorldItemPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	m_pFullAmmoLabel->SetFont( pScheme->GetFont("DefaultSmall") );
	m_pFullAmmoLabel->SetContentAlignment( vgui::Label::a_center );
	m_pFullAmmoLabel->SetText( "FULL" );// TODO: localize!

	//SetPaintBackgroundEnabled( true );
	//SetPaintBackgroundType( 0 );
	//SetBgColor( Color( 255, 0, 0, 64 ) );
}

void WorldItemPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	// find bounds of our world item

	m_bDrawBrackets = true;
	bool bFullAmmo = false;

	C_BaseEntity *pWorldItem = m_hWorldItem.Get();
	if ( !pWorldItem || !GetParent() )
	{
		//SetVisible( false );
		//MarkForDeletion();
		return;
	}

	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( pWorldItem );
	if ( pWeapon )
	{
		m_bDrawBrackets = pWeapon->ShouldShowUseBrackets();
		// for ammo that we cannot pick up because we are full, show the image that displays this
		C_ASW_Ammo *pAmmo = dynamic_cast<C_ASW_Ammo*>( pWeapon );
		if ( pAmmo && m_bDrawBrackets )
		{
			C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
			if ( !pPlayer )
				return;

			C_ASW_Marine *pMarine = pPlayer->GetMarine();
			if ( !pMarine )
				return;

			bFullAmmo = !ASWGameRules()->MarineCanPickupAmmo( pMarine, pAmmo );
		}
	}
	
	MDLCACHE_CRITICAL_SECTION();
	Vector mins, maxs;
	pWorldItem->GetRenderBoundsWorldspace( mins,maxs );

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
	Vector topLeft = screenPos[0];
	Vector bottomRight = screenPos[0];
	for (int k=0;k<8;k++)
	{
		topLeft.x = MIN(screenPos[k].x, topLeft.x);
		topLeft.y = MIN(screenPos[k].y, topLeft.y);
		bottomRight.x = MAX(screenPos[k].x, bottomRight.x);
		bottomRight.y = MAX(screenPos[k].y, bottomRight.y);
	}
	int BracketSize = YRES( 3 );

	// pad it a bit
	topLeft.x -= BracketSize;
	topLeft.y -= BracketSize;
	bottomRight.x += BracketSize;
	bottomRight.y += BracketSize;

	// position ourselves around those bounds
	SetSize( bottomRight.x - topLeft.x, bottomRight.y - topLeft.y );
	int sx = topLeft.x;
	int sy = topLeft.y;
	GetParent()->ScreenToLocal( sx, sy );
	SetPos( sx, sy );

	if ( bFullAmmo )
	{
		int iCurW, iCurT;
		GetSize( iCurW, iCurT );
		m_pFullAmmoLabel->SetSize( iCurW, iCurT );
		m_pFullAmmoLabel->SetPos( 0, 0 );
		m_pFullAmmoLabel->SetFgColor( Color( 200, 0, 0, 255 ) );
	}
	m_pFullAmmoLabel->SetVisible( bFullAmmo );
}

void WorldItemPanel::OnThink()
{
	BaseClass::OnThink();
	
	// reposition ourselves over the world item
	InvalidateLayout( true );
}

bool WorldItemPanel::MouseClick(int x, int y, bool bRightClick, bool bDown)
{
	if ( ASWInput() && ASWInput()->InventoryModeActive() && bDown )
	{
		CASWHudInventoryMode *pInventoryMode = GET_HUDELEMENT( CASWHudInventoryMode );
		if ( !pInventoryMode )
			return false;

		if ( !bRightClick )
		{
			pInventoryMode->StartedDraggingWorldItem( this );
			return true;
		}
		else
		{
			pInventoryMode->AutoTakeWorldItem( m_hWorldItem.Get() );
			return true;
		}
	}
	return false;
}

void WorldItemPanel::Paint()
{
	if ( m_bDrawBrackets == false || asw_usable_weapons.GetBool() )
		return;

	Vector topLeft = Vector( 0, 0, 0 );
	Vector bottomRight = Vector( GetWide() - 1, GetTall() - 1, 0 );
	
	int BracketSize = YRES( 3 );

	vgui::surface()->DrawSetColor( Color( 255,255,255,192 ) );
	vgui::surface()->DrawLine( topLeft.x, topLeft.y, topLeft.x + BracketSize, topLeft.y );
	vgui::surface()->DrawLine( topLeft.x, topLeft.y, topLeft.x, topLeft.y + BracketSize );
	vgui::surface()->DrawLine( topLeft.x, bottomRight.y, topLeft.x + BracketSize, bottomRight.y );
	vgui::surface()->DrawLine( topLeft.x, bottomRight.y, topLeft.x, bottomRight.y - BracketSize );
	vgui::surface()->DrawLine( bottomRight.x, topLeft.y, bottomRight.x - BracketSize, topLeft.y );
	vgui::surface()->DrawLine( bottomRight.x, topLeft.y, bottomRight.x, topLeft.y + BracketSize );
	vgui::surface()->DrawLine( bottomRight.x, bottomRight.y, bottomRight.x, bottomRight.y - BracketSize );
	vgui::surface()->DrawLine( bottomRight.x, bottomRight.y, bottomRight.x - BracketSize, bottomRight.y );
}