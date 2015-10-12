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
#include "in_buttons.h"
#include "c_dota_player.h"
#include "clientmode_dota.h"
#include "c_dota_npc_base.h"
#include "c_dota_npc_hero.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CDOTA_TeamSelection : public CHudElement, public EditablePanel
{
	DECLARE_CLASS_SIMPLE( CDOTA_TeamSelection, EditablePanel );

public:
	CDOTA_TeamSelection( const char *pElementName );
	virtual bool ShouldDraw( void );
	void ApplySchemeSettings( vgui::IScheme *pScheme );
	void OnCommand( const char* command );

	void Paint( void );

private:
	vgui::Button *m_pGoodTeamButton;
	vgui::Button *m_pBadTeamButton;
};

DECLARE_HUDELEMENT( CDOTA_TeamSelection );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CDOTA_TeamSelection::CDOTA_TeamSelection( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "TeamSelection" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::SETUP_PANEL( this );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	m_pGoodTeamButton = new vgui::Button( this, "TeamGoodButton", "", this, "dota_select_team good" );
	m_pBadTeamButton = new vgui::Button( this, "TeamBadButton", "", this, "dota_select_team bad" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CDOTA_TeamSelection::ShouldDraw( void )
{
	/*if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return false;

	if ( C_DOTAPlayer::GetLocalDOTAPlayer()->GetTeamNumber() >= DOTA_TEAM_FIRST )
		return false;

	return true;*/

	return false;
}

void CDOTA_TeamSelection::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/TeamSelection.res" );
	
	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );
}

void CDOTA_TeamSelection::OnCommand( const char* command )
{
	engine->ClientCmd( command );

	IGameEvent *pEvent = gameeventmanager->CreateEvent( "dota_player_update_hero_selection" );
	if ( pEvent )
	{
		gameeventmanager->FireEventClientSide( pEvent );
	}
}

void CDOTA_TeamSelection::Paint( void )
{
	SetBgColor( Color( 0, 0, 0, 255 ) );
	SetFgColor( Color( 0, 0, 0, 255 ) );

	SetZPos( 50 );

	if ( m_pGoodTeamButton  && m_pBadTeamButton )
	{
		m_pGoodTeamButton->SetDefaultColor( Color( 255, 255, 255, 255 ), Color( 0, 0, 0, 0 ) );
		m_pGoodTeamButton->SetArmedColor( Color( 255, 255, 255, 255 ), Color( 0, 0, 0, 100 ) );
		m_pGoodTeamButton->SetDepressedColor( Color( 125, 125, 125, 175 ), Color( 125, 125, 125, 96 ) );

		m_pBadTeamButton->SetDefaultColor( Color( 255, 255, 255, 255 ), Color( 0, 0, 0, 0 ) );
		m_pBadTeamButton->SetArmedColor( Color( 255, 255, 255, 255 ), Color( 0, 0, 0, 100 ) );
		m_pBadTeamButton->SetDepressedColor( Color( 125, 125, 125, 175 ), Color( 125, 125, 125, 96 ) );
	}
}