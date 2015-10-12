//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"
#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "ienginevgui.h"
#include "hudelement.h"
#include <vgui/ILocalize.h>
#include <vgui/ISurface.h>
#include <vgui/IVGUI.h>
#include <vgui_controls/EditablePanel.h>
#include "iclientmode.h"
#include "dota_in_main.h"
#include "dota_gamerules.h"
#include "in_buttons.h"
#include "c_dota_player.h"
#include "clientmode_dota.h"
#include "c_dota_base_ability.h"
#include "c_dota_npc_base.h"
#include "c_dota_npc_hero.h"
#include "c_dota_item.h"
#include "engine/IEngineSound.h"
#include "dota_button.h"
#include <vgui/IInput.h>


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;


class CHudDOTAInventoryButton : public CDOTAButton
{
public:
	DECLARE_CLASS_SIMPLE( CHudDOTAInventoryButton, CDOTAButton );
	CHudDOTAInventoryButton( Panel *parent, const char *panelName, const char *text, Panel *pActionSignalTarget, const char *pCmd ) : BaseClass( parent, panelName )
	{
		AddActionSignalTarget( this );
	}

	virtual void OnMousePressed(MouseCode code);
};


void CHudDOTAInventoryButton::OnMousePressed( MouseCode code )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return;

	C_DOTA_BaseNPC *pControlledUnit = ToDOTABaseNPC( GetLocalPlayerSelectedUnit() );

	KeyValues *pKV = GetCommand();

	int iIndex = atoi( pKV->GetString( "command", "0") );

	if ( code == MOUSE_RIGHT )
	{
		// If holding control down then sell the item
		if ( vgui::input()->IsKeyDown( KEY_LCONTROL ) )
		{
			char szStringToSend[512];
			Q_snprintf( szStringToSend, sizeof( szStringToSend ), "dota_inventory_sell %d", iIndex );

			engine->ClientCmd( szStringToSend );

			PlayUISound( "General.Buy" );
		}
		else
		{
			CDOTA_Item *pItem = pControlledUnit->GetInventory()->GetItemInSlot( iIndex );

			if ( pItem )
			{
				C_DOTAPlayer::GetLocalDOTAPlayer()->SetClickBehavior( DOTA_CLICK_BEHAVIOR_DROP_ITEM );
				C_DOTAPlayer::GetLocalDOTAPlayer()->SetActiveAbility( pItem );
			}
		}
	}
	else
	{
		if ( pControlledUnit )
		{
			CDOTA_Item *pItem = pControlledUnit->GetInventory()->GetItemInSlot( iIndex );

			if ( pItem  && pItem->AbilityReady() == true && pItem->CanBeExecuted() == true )
			{
				//Don't need a target for this ability to work, so just let it be cast.
				if ( pItem->GetBehavior() & DOTA_ABILITY_BEHAVIOR_NO_TARGET )
				{
					C_DOTAPlayer::GetLocalDOTAPlayer()->PrepareUnitOrders( DOTA_UNIT_ORDER_CAST_NO_TARGET, 0, vec3_origin, pItem->entindex() );
				}
				else
				{
					C_DOTAPlayer::GetLocalDOTAPlayer()->SetClickBehavior( DOTA_CLICK_BEHAVIOR_CAST );
					C_DOTAPlayer::GetLocalDOTAPlayer()->SetActiveAbility( pItem );
				}
			}
		}

		if ( C_DOTAPlayer::GetLocalDOTAPlayer()->GetClickBehaviors() == DOTA_CLICK_BEHAVIOR_DROP_ITEM )
		{
			C_DOTAPlayer::GetLocalDOTAPlayer()->PrepareUnitOrders( DOTA_UNIT_ORDER_MOVE_ITEM, iIndex, vec3_origin, C_DOTAPlayer::GetLocalDOTAPlayer()->GetActiveAbility()->entindex() );

			C_DOTAPlayer::GetLocalDOTAPlayer()->SetClickBehavior( DOTA_CLICK_BEHAVIOR_NONE );
			C_DOTAPlayer::GetLocalDOTAPlayer()->SetActiveAbility( NULL );
		}
	}
}

//-----------------------------------------------------------------------------

class CHudDOTAInventoryPanel : public ImagePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAInventoryPanel, ImagePanel );
public:
	CHudDOTAInventoryPanel(Panel *parent, const char *name, int index );

	void SetIndex( int index ) { m_iIndex = index; }

	virtual void OnMousePressed( MouseCode code );

private:

	int m_iIndex;
};

CHudDOTAInventoryPanel::CHudDOTAInventoryPanel( Panel *parent, const char *name, int index ) : ImagePanel( parent, name ), m_iIndex( index )
{
}

void CHudDOTAInventoryPanel::OnMousePressed( MouseCode code )
{
	if ( code == MOUSE_LEFT )
	{
		if ( C_DOTAPlayer::GetLocalDOTAPlayer()->GetClickBehaviors() == DOTA_CLICK_BEHAVIOR_DROP_ITEM )
		{
			C_DOTAPlayer::GetLocalDOTAPlayer()->PrepareUnitOrders( DOTA_UNIT_ORDER_MOVE_ITEM, m_iIndex, vec3_origin, C_DOTAPlayer::GetLocalDOTAPlayer()->GetActiveAbility()->entindex() );

			C_DOTAPlayer::GetLocalDOTAPlayer()->SetClickBehavior( DOTA_CLICK_BEHAVIOR_NONE );
			C_DOTAPlayer::GetLocalDOTAPlayer()->SetActiveAbility( NULL );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudDOTAInventoryOverflow : public CHudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAInventoryOverflow, vgui::EditablePanel );

public:
	CHudDOTAInventoryOverflow( const char *pElementName );

	virtual bool ShouldDraw( void );
	virtual void Paint( void );

	virtual void OnTick( void );

	virtual void LevelInit( void );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	void	SetupItemButtons( void );

private:

	CHudDOTAInventoryButton *m_pInventoryButton[DOTA_ITEM_STASH_SIZE]; // excluding the main inventory and the two transient slots
	CHudDOTAInventoryPanel *m_pInventoryBackground[DOTA_ITEM_STASH_SIZE];
	vgui::Label *m_pTitleLabel;
	int m_nWhiteMaterial;
	int m_nInventoryMaterial[DOTA_ITEM_STASH_SIZE];

	int m_iTargetExtension;
	int m_iBaseExtension;
};

DECLARE_HUDELEMENT( CHudDOTAInventoryOverflow );

//-----------------------------------------------------------------------------

CHudDOTAInventoryOverflow::CHudDOTAInventoryOverflow( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudDOTAInventoryOverflow" )
{	
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::SETUP_PANEL( this );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	m_iTargetExtension = 0;

	for ( int i = 0 ; i < DOTA_ITEM_STASH_SIZE ; i++ )
	{
		m_pInventoryButton[i] = new CHudDOTAInventoryButton( this, VarArgs( "InventoryButton_%d", i ), "", this, "castitem" );
		m_pInventoryBackground[i] = new CHudDOTAInventoryPanel( this, VarArgs( "InventoryButtonBackground_%d", i ), i + DOTA_ITEM_STASH_MIN );
	}

	m_pTitleLabel = new vgui::Label( this, "InventoryLabel", "" );
}

//-----------------------------------------------------------------------------

void CHudDOTAInventoryOverflow::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/HUD_InventoryOverflow.res" );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	int x;
	GetPos( x, m_iBaseExtension );
}


void CHudDOTAInventoryOverflow::LevelInit( void )
{
	CHudElement::LevelInit();

	vgui::surface()->DrawSetTextureFile( m_nWhiteMaterial, "vgui/white" , true, false );
	Q_memset( m_nInventoryMaterial, 0, sizeof( m_nInventoryMaterial ) );

	for ( int i = 0 ; i < DOTA_ITEM_STASH_SIZE ; i++ )
	{
		if ( m_pInventoryButton[i] )
		{
			m_pInventoryButton[i]->Reset();
			m_pInventoryButton[i]->SetUsesMana( true );
			m_pInventoryButton[i]->SetUsesCooldown( true );
		}
	}

}

void CHudDOTAInventoryOverflow::SetupItemButtons( void )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return;

	C_DOTA_BaseNPC *pControlledUnit = ToDOTABaseNPC( GetLocalPlayerSelectedUnit() );

	if ( pControlledUnit && pControlledUnit->IsControllableByPlayer( GetLocalPlayerIndex() ) )
	{
		bool bInRangeOfHomeShop = DOTAGameRules()->IsInRangeOfShop( pControlledUnit, DOTA_SHOP_HOME );
		bool bInRangeOfOtherShops = DOTAGameRules()->IsInRangeOfShop( pControlledUnit, DOTA_SHOP_SIDE ) || DOTAGameRules()->IsInRangeOfShop( pControlledUnit, DOTA_SHOP_SECRET );

		int iInvIndex = 0;
		int iInvSize = 0;
		if ( bInRangeOfHomeShop )
		{
			m_pTitleLabel->SetText( "#DOTA_InventoryStash" );
			iInvIndex = DOTA_ITEM_STASH_MIN;
			iInvSize = DOTA_ITEM_STASH_SIZE;
		}
		else if ( bInRangeOfOtherShops )
		{
			m_pTitleLabel->SetText( "#DOTA_InventoryOverflow" );
			iInvIndex = DOTA_ITEM_OVERFLOW_MIN;
			iInvSize = DOTA_ITEM_OVERFLOW_SIZE;
		}

		if ( bInRangeOfHomeShop || bInRangeOfOtherShops )
		{
			for ( int i = 0; i < iInvSize; i++ )
			{
				C_DOTA_Item *pItem = pControlledUnit->GetInventory()->GetItemInSlot( i + iInvIndex );

				m_pInventoryBackground[i]->SetIndex( i + iInvIndex );

				m_pInventoryButton[i]->SetVisible( pItem != NULL );
				m_pInventoryButton[i]->SetMouseClickEnabled( MOUSE_LEFT, true );

				if ( pItem != NULL )
				{
					pItem->SetButton( m_pInventoryButton[i] );
					pItem->PrepareButton( false, i + iInvIndex );
				}
			}
		}
	}
}


void CHudDOTAInventoryOverflow::OnTick( void )
{
	for ( int i = 0 ; i < DOTA_ITEM_STASH_SIZE ; i++ )
	{
		if ( m_pInventoryButton[i] )
		{
			m_pInventoryButton[i]->SetMouseClickEnabled( MOUSE_RIGHT, true );
			m_pInventoryButton[i]->SetMouseClickEnabled( MOUSE_LEFT, true );
		}
	}

	SetupItemButtons();
}

bool CHudDOTAInventoryOverflow::ShouldDraw( void )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return false;

	if ( !C_DOTAPlayer::GetLocalDOTAPlayer()->GetAssignedHero() )
		return false;

	return true;
}

void CHudDOTAInventoryOverflow::Paint()
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return;

	if ( !C_DOTAPlayer::GetLocalDOTAPlayer()->GetAssignedHero() )
		return;

	C_DOTA_BaseNPC *pControlledUnit = ToDOTABaseNPC( GetLocalPlayerSelectedUnit() );
	if ( !pControlledUnit || !pControlledUnit->IsControllableByPlayer( GetLocalPlayerIndex() ) )
		return;

	if ( m_pInventoryButton[0] == NULL )
		return;

	bool bInRangeOfHomeShop = DOTAGameRules()->IsInRangeOfShop( pControlledUnit, DOTA_SHOP_HOME );
	bool bInRangeOfAnyShop = bInRangeOfHomeShop || DOTAGameRules()->IsInRangeOfShop( pControlledUnit, DOTA_SHOP_SIDE ) || DOTAGameRules()->IsInRangeOfShop( pControlledUnit, DOTA_SHOP_SECRET );

	int iInvIndex = bInRangeOfHomeShop ? DOTA_ITEM_STASH_MIN : DOTA_ITEM_OVERFLOW_MIN;
	int iInvSize = bInRangeOfHomeShop ? DOTA_ITEM_STASH_SIZE : DOTA_ITEM_OVERFLOW_SIZE;

	int iLastUsedSlot = -1;
	for ( int i = 0 ; i < iInvSize ; i++ )
	{
		C_DOTA_Item *pItem = pControlledUnit->GetInventory()->GetItemInSlot( i + iInvIndex );
		if ( pItem )
		{
			iLastUsedSlot = i;
		}
	}

	if ( !bInRangeOfAnyShop || ( iLastUsedSlot == -1 ) )
	{
		int bx, by;
		m_pInventoryButton[0]->GetSize( bx, by );

		m_iTargetExtension = m_iBaseExtension;
	}
	else
	{
		int iLastRow = ( iLastUsedSlot / 3 ) + 1;
		iLastRow = MIN( bInRangeOfHomeShop ? 5 : 1, iLastRow );

		int bx, by;
		m_pInventoryButton[0]->GetSize( bx, by );

		// The extension is the base extension, plus how many rows we're showing (which are 10% bigger than just the button), plus a
		// bit more than a button's worth to show the title of the overflow panel
		m_iTargetExtension = m_iBaseExtension - ( iLastRow * by * 1.1f ) - by * 1.3f;
	}

	int x, y;
	GetPos( x, y );

	if ( m_iTargetExtension > y ) y += gpGlobals->frametime * 500;
	if ( m_iTargetExtension < y ) y -= gpGlobals->frametime * 500;

	if ( abs( m_iTargetExtension - y ) < gpGlobals->frametime * 500 )
	{
		y = m_iTargetExtension;

		// It hit its extension target, make sure all the proper backgrounds are showing
		int iLastColumn = ( iLastUsedSlot / 3 ) + 1;
		for ( int i = 0 ; i < iInvSize ; i++ )
		{
			if ( m_pInventoryBackground[i] )
			{
				int iColumn = ( i / 3 ) + 1;
				bool bVisible = iColumn <= iLastColumn;
				m_pInventoryBackground[i]->SetVisible( bVisible );
			}
		}		
	}

	SetPos( x, y );

}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudDOTAInventory : public CHudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAInventory, vgui::EditablePanel );

public:
	CHudDOTAInventory( const char *pElementName );

	virtual bool ShouldDraw( void );
	//	virtual void FireGameEvent( IGameEvent * event );
	virtual void Paint( void );

	virtual void OnTick( void );

	virtual void LevelInit( void );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	void	SetupItemButtons( void );

	CHudDOTAInventoryButton *GetButton( int iIndex ) { return m_pInventoryButton[iIndex]; }

private:

	CHudDOTAInventoryButton *m_pInventoryButton[DOTA_ITEM_INVENTORY_SIZE];
	CHudDOTAInventoryPanel *m_pInventoryBackground[DOTA_ITEM_INVENTORY_SIZE];
	int m_nWhiteMaterial;
	int m_nInventoryMaterial[DOTA_ITEM_INVENTORY_SIZE];
};

DECLARE_HUDELEMENT( CHudDOTAInventory );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDOTAInventory::CHudDOTAInventory( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudDOTAInventory" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::SETUP_PANEL( this );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	for ( int i = 0 ; i < DOTA_ITEM_INVENTORY_SIZE ; i++ )
	{
		m_pInventoryButton[i] = new CHudDOTAInventoryButton( this, VarArgs( "InventoryButton_%d", i ), "", this, "castitem" );
		m_pInventoryBackground[i] = new CHudDOTAInventoryPanel( this, VarArgs( "InventoryButtonBackground_%d", i ), i );
	}
}


void CHudDOTAInventory::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/HUD_Inventory.res" );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );
}

void CHudDOTAInventory::LevelInit( void )
{
	CHudElement::LevelInit();

	vgui::surface()->DrawSetTextureFile( m_nWhiteMaterial, "vgui/white" , true, false );
	Q_memset( m_nInventoryMaterial, 0, sizeof( m_nInventoryMaterial ) );

	for ( int i = 0 ; i < DOTA_ITEM_INVENTORY_SIZE ; i++ )
	{
		if ( m_pInventoryButton[i] )
		{
			m_pInventoryButton[i]->Reset();
			m_pInventoryButton[i]->SetUsesMana( true );
			m_pInventoryButton[i]->SetUsesCooldown( true );
		}
	}
}

void CHudDOTAInventory::SetupItemButtons( void )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return;

	C_DOTA_BaseNPC *pControlledUnit = ToDOTABaseNPC( GetLocalPlayerSelectedUnit() );

	if ( pControlledUnit && pControlledUnit->IsControllableByPlayer( GetLocalPlayerIndex() ) )
	{
		for ( int i = 0; i < DOTA_ITEM_INVENTORY_SIZE; i++ )
		{
			C_DOTA_Item *pItem = pControlledUnit->GetInventory()->GetItemInSlot( i );

			if ( pItem == NULL )
				continue;

			pItem->SetButton( m_pInventoryButton[i] );
			pItem->PrepareButton( false, i );
		}
	}
}


void CHudDOTAInventory::OnTick( void )
{
	for ( int i = 0 ; i < DOTA_ITEM_INVENTORY_SIZE ; i++ )
	{
		if ( m_pInventoryButton[i] )
		{
			m_pInventoryButton[i]->SetVisible( false );
			m_pInventoryButton[i]->SetMouseClickEnabled( MOUSE_RIGHT, true );
			m_pInventoryButton[i]->SetMouseClickEnabled( MOUSE_LEFT, true );
		}
	}

	SetupItemButtons();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudDOTAInventory::ShouldDraw( void )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return false;

	if ( !C_DOTAPlayer::GetLocalDOTAPlayer()->GetAssignedHero() )
		return false;

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAInventory::Paint( void )
{
	// fill the screen
	int iWidth, iTall;
	GetSize(iWidth, iTall);
	SetSize( iWidth, iTall );
}

void ITEM_Execute( const CCommand &args )
{
	if ( args.ArgC() != 2 )
		return;

	CHudDOTAInventory *pInventory = (CHudDOTAInventory*)GET_HUDELEMENT( CHudDOTAInventory );

	if ( pInventory )
	{
		int iIndex = atoi( args[1] );	

		if ( pInventory->GetButton( iIndex ) )
		{
			pInventory->GetButton( iIndex )->DoClick();
		}
	}
}

static ConCommand endpitcup( "dota_item_execute", ITEM_Execute );