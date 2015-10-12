//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"
#include "dota_hud_unit_status.h"
#include "iclientmode.h"
#include "dota_in_main.h"
#include "in_buttons.h"
#include "c_dota_player.h"
#include "clientmode_dota.h"
#include "c_dota_npc_base.h"
#include "c_dota_npc_hero.h"
#include "filesystem.h"
#include "dota_model_panel.h"
#include "c_dota_player_resource.h"
#include "dota_filled_image.h"
#include "dota_button.h"
#include "c_dota_item.h"
#include "vgui_avatarimage.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudDOTAUnitQueryStatus : public CHudDOTAUnitStatus
{
	DECLARE_CLASS_SIMPLE( CHudDOTAUnitQueryStatus, CHudDOTAUnitStatus );

public:
	CHudDOTAUnitQueryStatus( const char *pElementName );

	virtual bool ShouldDraw( void );
	//	virtual void FireGameEvent( IGameEvent * event );
	virtual void Paint( void );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	virtual CBaseEntity *GetUnit( void );

	virtual const char *GetControlFileName( void ) { return "resource/UI/HUD_UnitQueryStatus.res"; }

	virtual void OnTick( void );

private:

	CDOTAButton *m_pInventoryButton[DOTA_ITEM_INVENTORY_SIZE];
	vgui::EditablePanel *m_pInventory;
	vgui::Label *m_pLevelLabel;

	vgui::Label *m_pPlayerNameLabel;
	CAvatarImagePanel* m_pAvatarImagePanel;
};

DECLARE_HUDELEMENT( CHudDOTAUnitQueryStatus );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDOTAUnitQueryStatus::CHudDOTAUnitQueryStatus( const char *pElementName ) : BaseClass( "HudUnitQueryStatus" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	SetName( "HudUnitQueryStatus" );

	vgui::SETUP_PANEL( this );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );
	
	ListenForGameEvent( "dota_player_update_selected_query_unit" );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 50 );

	m_pInventory = new EditablePanel( this, "HudDOTAQueryInventory" ); 
	m_pLevelLabel = new Label( this, "UnitLevel", "" );

	m_pPlayerNameLabel = new vgui::Label( this, "Name", "" );
	m_pAvatarImagePanel = new CAvatarImagePanel( this, "Avatar" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudDOTAUnitQueryStatus::ShouldDraw( void )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return false;

	if( GetUnit() == NULL )
		return false;

	return !GetUnit()->IsDormant();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAUnitQueryStatus::Paint( void )
{
	if ( GetUnit() == NULL )
		return;

	if ( m_pLevelLabel )
	{
		C_DOTA_BaseNPC *pSelectedUnit = ToDOTABaseNPC( GetUnit() );

		if ( pSelectedUnit->IsHero() )
		{
			m_pLevelLabel->SetVisible( true );
		}
		else
		{
			m_pLevelLabel->SetVisible( false );
		}
	}

	BaseClass::Paint();

	if ( m_pXPBar && m_pXPBarGlow && m_pXPBarGlowCap )
	{
		m_pXPBar->SetVisible( false );
		m_pXPBarGlow->SetVisible( false );
		m_pXPBarGlowCap->SetVisible( false );
	}

	if ( m_pHealthBarGlowCapLeft && m_pHealthBarGlowCapRight && m_pManaBarGlowCapLeft && m_pManaBarGlowCapRight )
	{
		m_pHealthBarGlowCapLeft->SetVisible( false );
		m_pHealthBarGlowCapRight->SetVisible( false );
		m_pManaBarGlowCapLeft->SetVisible( false );
		m_pManaBarGlowCapRight->SetVisible( false );
	}

}

CBaseEntity *CHudDOTAUnitQueryStatus::GetUnit( void )
{
	return GetLocalPlayerQueryUnit();
}

void CHudDOTAUnitQueryStatus::OnTick( void )
{
	for ( int i = 0 ; i < DOTA_ITEM_INVENTORY_SIZE ; i++ )
	{
		if ( m_pInventoryButton[i] )
		{
			m_pInventoryButton[i]->SetVisible( false );
			m_pInventoryButton[i]->SetMouseClickEnabled( MOUSE_RIGHT, false );
			m_pInventoryButton[i]->SetMouseClickEnabled( MOUSE_LEFT, false );
		}
	}

	if ( GetUnit() == NULL )
		return;

	C_DOTA_BaseNPC *pSelectedUnit = ToDOTABaseNPC( GetUnit() );

	if ( pSelectedUnit )
	{

		if ( pSelectedUnit->IsInventoryEnabled() )
		{
			m_pInventory->SetVisible( true );
		}
		else
		{
			m_pInventory->SetVisible( false );
		}

		if ( pSelectedUnit->IsHero() && pSelectedUnit->GetOwnerEntity() )
		{
			player_info_t pi;
			if ( engine->GetPlayerInfo( pSelectedUnit->GetOwnerEntity()->entindex(), &pi ) )
			{
				if ( pi.friendsID )
				{
					m_pAvatarImagePanel->SetPlayerByIndex( pSelectedUnit->GetOwnerEntity()->entindex() );
					m_pAvatarImagePanel->SetDrawColor( Color( 255, 255, 255, 255 ) );
					m_pAvatarImagePanel->SetVisible( true );

					int wide, tall;
					m_pAvatarImagePanel->GetSize( wide, tall );
					((CAvatarImage*)m_pAvatarImagePanel->GetImage())->SetAvatarSize( wide, tall );
					((CAvatarImage*)m_pAvatarImagePanel->GetImage())->SetPos( -AVATAR_INDENT_X, -AVATAR_INDENT_Y );

					if ( m_pPlayerNameLabel )
					{
						if ( !m_pPlayerNameLabel->IsVisible() )
						{
							m_pPlayerNameLabel->SetVisible( true );
						}
						
						m_pPlayerNameLabel->SetText( pi.name );
					}
				}
				else
				{
					m_pAvatarImagePanel->SetVisible( false );
					m_pPlayerNameLabel->SetVisible( false );
				}
			}
		}
		else
		{
			m_pAvatarImagePanel->SetVisible( false );
			m_pPlayerNameLabel->SetVisible( false );
		}

		for ( int i = 0; i < DOTA_ITEM_INVENTORY_SIZE; i++ )
		{
			C_DOTA_Item *pItem = pSelectedUnit->GetInventory()->GetItemInSlot( i );

			if ( pItem == NULL )
				continue;

			if ( m_pInventoryButton[i] )
			{
				m_pInventoryButton[i]->SetVisible( true );
				m_pInventoryButton[i]->SetTexture( VarArgs( "vgui/hud/itemicons/%s", pItem->GetAbilityName() ) );
				m_pInventoryButton[i]->SetTooltipText( GetItemTooltip( pItem->GetAbilityName() ) );
			}
		}
	}
}

void CHudDOTAUnitQueryStatus::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	for ( int i = 0 ; i < DOTA_ITEM_INVENTORY_SIZE ; i++ )
	{
		m_pInventoryButton[i] = (CDOTAButton *)m_pInventory->FindChildByName( VarArgs( "InventoryButton_%d", i ) );
	}
}