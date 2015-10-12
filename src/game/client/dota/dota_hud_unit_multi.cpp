//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"
#include <vgui/IInput.h>
#include "dota_hud_unit_multi.h"
#include "iclientmode.h"
#include "dota_in_main.h"
#include "in_buttons.h"
#include "c_dota_player.h"
#include "clientmode_dota.h"
#include "c_dota_npc_base.h"
#include "c_dota_npc_hero.h"
#include "filesystem.h"
#include "c_dota_player_resource.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

#define DOTA_MAX_MINIONS ( 12 )

//-----------------------------------------------------------------------------

DECLARE_HUDELEMENT( CHudDOTAUnitMulti );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDOTAUnitMulti::CHudDOTAUnitMulti( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudUnitMulti" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::SETUP_PANEL( this );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 50 );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	ListenForGameEvent( "dota_player_update_selected_unit" );

	for ( int i = 0; i < DOTA_MAX_MINIONS; i++ )
	{
		m_Minions.AddToTail( new CHudDOTAUnitMultiElem( "HudUnitMultiElem", this ) );

	}
}

void CHudDOTAUnitMulti::FireGameEvent( IGameEvent * event )
{
	const char *eventname = event->GetName();

	if ( Q_strcmp( "dota_player_update_selected_unit", eventname ) == 0 )
	{
		UpdatePortraits();
	}
}

void CHudDOTAUnitMulti::OnTick( void )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return;

/*	int nSelectedUnits = CDOTAPlayer::GetLocalDOTAPlayer()->GetNumSelectedUnits();

	SetVisible( nSelectedUnits > 0 );*/
	UpdatePortraits();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAUnitMulti::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( GetControlFileName() );

	UpdatePortraits();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudDOTAUnitMulti::ShouldDraw( void )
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
void CHudDOTAUnitMulti::Paint( void )
{
	UpdatePortraits();
}

void CHudDOTAUnitMulti::UpdatePortraits( void )
{
	if ( CDOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return;

	int sizeX, sizeY;
	GetSize( sizeX, sizeY );

	sizeX = 1;

	int nSelectedUnits = CDOTAPlayer::GetLocalDOTAPlayer()->GetNumSelectedUnits() - 1;

	for ( int i = 0; i < m_Minions.Count(); i++ )
	{
		m_Minions[i]->SetVisible( i < nSelectedUnits );

		if ( i < nSelectedUnits )
		{
			int x, y;
			m_Minions[i]->GetPos( x, y );
			m_Minions[i]->SetPos( i * m_Minions[i]->GetWide(), y );

			sizeX = (i + 1) * m_Minions[i]->GetWide();

			m_Minions[i]->UpdatePortrait( i + 1 );
		}
	}

	SetSize( sizeX, sizeY );
}


//-----------------------------------------------------------------------------


class CDOTASelectedButton : public CDOTAButton
{
	DECLARE_CLASS_SIMPLE( CDOTAButton, vgui::Button );

public:
	CDOTASelectedButton(vgui::Panel *parent, const char *panelName );

	virtual void DoClick( void );

	void SetSelectionIndex( int iIndex ) { m_iSelectionIndex = iIndex; }

private:

	int m_iSelectionIndex;

};

CDOTASelectedButton::CDOTASelectedButton(vgui::Panel *parent, const char *panelName ) : CDOTAButton( parent, panelName )
{
	m_iSelectionIndex = -1;
}

void CDOTASelectedButton::DoClick( void )
{
	if ( vgui::input()->IsKeyDown( KEY_LCONTROL ) || vgui::input()->IsKeyDown( KEY_RCONTROL ) )
	{
		C_DOTAPlayer::GetLocalDOTAPlayer()->DeselectUnit( C_DOTAPlayer::GetLocalDOTAPlayer()->GetSelectedUnitEntIndex( m_iSelectionIndex ) );
	}
	else
	{
		C_DOTAPlayer::GetLocalDOTAPlayer()->CycleToUnit( m_iSelectionIndex );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDOTAUnitMultiElem::CHudDOTAUnitMultiElem( const char *pElementName, vgui::Panel *pParent ) : CHudElement( pElementName ), BaseClass( pParent, "HudUnitMultiElem" )
{
	vgui::SETUP_PANEL( this );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	m_pUnitPortrait = new CDOTASelectedButton( this, "UnitPortraitModel" );
	m_pHealthBar = new CDOTAFilledImage( this, "UnitHealth" );

	ListenForGameEvent( "dota_player_update_selected_unit" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAUnitMultiElem::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( GetControlFileName() );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudDOTAUnitMultiElem::ShouldDraw( void )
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
void CHudDOTAUnitMultiElem::Paint( void )
{
}

void CHudDOTAUnitMultiElem::UpdatePortrait( int iUnitIndex )
{
	C_DOTAPlayer *pDotaPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( pDotaPlayer == NULL )
		return;

	C_DOTA_BaseNPC *pBaseNPC = ToDOTABaseNPC( GetUnit( iUnitIndex ) );

	if ( m_pUnitPortrait )
	{
		if ( pBaseNPC )
		{
			const model_t *model = pBaseNPC->GetModel();
			const char *pModelName = modelinfo->GetModelName( model );
			m_pUnitPortrait->SetModelImage( pModelName, 64.0f );

			m_pUnitPortrait->SetSelectionIndex( iUnitIndex );
		}

		Color color = g_pDOTAPlayerResource->GetPlayerColor( C_DOTAPlayer::GetLocalDOTAPlayer() );

		m_pUnitPortrait->SetModelAnim( "ACT_DOTA_IDLE" );
		m_pUnitPortrait->SetBgColor( Color( 0, 0, 0 ) );
	}

	if ( m_pHealthBar )
	{
		if ( pBaseNPC )
		{
			if ( pBaseNPC->IsAlive() )
			{
				m_pHealthBar->SetFraction( pBaseNPC->HealthFraction() );
			}
			else
			{
				m_pHealthBar->SetFraction( 0 );
			}
		}
	}
}

CBaseEntity * CHudDOTAUnitMultiElem::GetUnit( int iUnitIndex )
{
	return CDOTAPlayer::GetLocalDOTAPlayer()->GetSelectedUnit( iUnitIndex );
}