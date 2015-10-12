//========= Copyright (c) 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"
#include "fmtstr.h"
#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "ienginevgui.h"
#include "hudelement.h"
#include <vgui/ILocalize.h>
#include <vgui/ISurface.h>
#include <vgui/IVGUI.h>
#include <vgui_controls/EditablePanel.h>
#include <vgui_controls/TextEntry.h>
#include "iclientmode.h"
#include "dota_in_main.h"
#include "in_buttons.h"
#include "c_dota_player.h"
#include "clientmode_dota.h"
#include "c_dota_base_ability.h"
#include "c_dota_npc_base.h"
#include "c_dota_npc_hero.h"
#include "c_dota_item.h"
#include "c_dota_player_resource.h"
#include "dota_button.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

//=============================================================================

class CHudDOTAScoreboardEntryPanel : public CHudElement, public EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAScoreboardEntryPanel, EditablePanel );

public:

	// Constructor/Destructor.
	CHudDOTAScoreboardEntryPanel( Panel *pParent, const char *pElementName );
	~CHudDOTAScoreboardEntryPanel();

	// Init.
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	void Update( int iPlayerIndex );

private:

	Label *m_pPlayerName;
	Label *m_pHeroLevel;
	Label *m_pHeroName;
	Label *m_pKillsDeathsAssists;
	Label *m_pGold;
	Label *m_pRespawn;
};

//=============================================================================

CHudDOTAScoreboardEntryPanel::CHudDOTAScoreboardEntryPanel( Panel *pParent, const char *pElementName ) : CHudElement( pElementName ), BaseClass( pParent, "HudDOTAScoreboardEntryPanel" )
{
	vgui::SETUP_PANEL( this );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	m_pPlayerName = new Label( this, "PlayerName", "" );
	m_pHeroLevel = new Label( this, "Level", "" );
	m_pHeroName = new Label( this, "HeroName", "" );
	m_pKillsDeathsAssists = new Label( this, "KillsDeathsAssists", "" );
	m_pGold = new Label( this, "Gold", "" );
	m_pRespawn = new Label( this, "Respawn", "" );
}

//-----------------------------------------------------------------------------

CHudDOTAScoreboardEntryPanel::~CHudDOTAScoreboardEntryPanel()
{
}

//-----------------------------------------------------------------------------

void CHudDOTAScoreboardEntryPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	// Base class scheme settings.
	BaseClass::ApplySchemeSettings( pScheme );

	// Load the .res file.
	LoadControlSettings( "resource/UI/HUD_ScoreboardEntry.res" );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );
}

//-----------------------------------------------------------------------------

void CHudDOTAScoreboardEntryPanel::Update( int iPlayerIndex )
{
	if ( g_pDOTAPlayerResource == NULL )
		return;

	if ( iPlayerIndex > 0 )
	{
		bool bShowGold = GetLocalPlayerTeam() == g_pDOTAPlayerResource->GetTeam( iPlayerIndex );

		m_pPlayerName->SetText( STRING( g_pDOTAPlayerResource->GetPlayerName( iPlayerIndex ) ) );
		m_pHeroLevel->SetText( CFmtStr( "%d", g_pDOTAPlayerResource->GetLevel( iPlayerIndex ) ) );
		m_pHeroName->SetText( CFmtStr( "#%s", g_pDOTAPlayerResource->GetPlayerSelectedHero( iPlayerIndex ) ) );
		m_pHeroName->SetFgColor( g_pDOTAPlayerResource->GetPlayerColor( UTIL_PlayerByIndex( iPlayerIndex ) ) );
		m_pKillsDeathsAssists->SetText( CFmtStr( "( %d / %d / %d )", g_pDOTAPlayerResource->GetKills( iPlayerIndex ), g_pDOTAPlayerResource->GetDeaths( iPlayerIndex ), g_pDOTAPlayerResource->GetAssists( iPlayerIndex ) ) );
		m_pGold->SetText( bShowGold? CFmtStr( "%dg", g_pDOTAPlayerResource->GetGold( iPlayerIndex ) ) : "" );

		int time = g_pDOTAPlayerResource->GetRespawnSeconds( iPlayerIndex );
		if ( time > 0 )
		{
			int minutes = time / 60;
			int seconds = time % 60;
			m_pRespawn->SetText( CFmtStr( "%01d:%02d", minutes, seconds ) );
		}
		else
		{
			m_pRespawn->SetText( "" );
		}
	}
	else
	{
		m_pPlayerName->SetText("");
		m_pHeroLevel->SetText("");
		m_pHeroName->SetText("");
		m_pKillsDeathsAssists->SetText("");
		m_pGold->SetText("");
		m_pRespawn->SetText("");
	}
}

//=============================================================================

class CHudDOTAScoreboardPanel : public CHudElement, public EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAScoreboardPanel, EditablePanel );

public:

	// Constructor/Destructor.
	CHudDOTAScoreboardPanel( const char *pElementName );
	~CHudDOTAScoreboardPanel();

	virtual void Paint( void );

	virtual void OnTick( void );	

	// Init.
	virtual void LevelInit( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	// Enable/Disable.
	virtual bool ShouldDraw( void );

	// Commands.
	virtual void OnCommand( const char* command );

private:

	CHudDOTAScoreboardEntryPanel *m_pGoodGuys[5];
	CHudDOTAScoreboardEntryPanel *m_pBadGuys[5];

	Label *m_pGoodGuysLabel;
	Label *m_pBadGuysLabel;

};

DECLARE_HUDELEMENT( CHudDOTAScoreboardPanel );

//=============================================================================

CHudDOTAScoreboardPanel::CHudDOTAScoreboardPanel( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudDOTAScoreboardPanel" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::SETUP_PANEL( this );
	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	for ( int i = 0; i < 5; i ++ )
	{
		m_pGoodGuys[i] = new CHudDOTAScoreboardEntryPanel( this, CFmtStr( "ScoreboardEntry%d", i ) );
	}
	m_pGoodGuysLabel = new Label( this, "GoodGuysLabel", "" );

	for ( int i = 0; i < 5; i ++ )
	{
		m_pBadGuys[i] = new CHudDOTAScoreboardEntryPanel( this, CFmtStr( "ScoreboardEntry%d", i + 5 ) );
	}
	m_pBadGuysLabel = new Label( this, "BadGuysLabel", "" );

}

//-----------------------------------------------------------------------------

CHudDOTAScoreboardPanel::~CHudDOTAScoreboardPanel()
{
}

//-----------------------------------------------------------------------------

void CHudDOTAScoreboardPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	// Base class scheme settings.
	BaseClass::ApplySchemeSettings( pScheme );

	// Load the .res file.
	LoadControlSettings( "resource/UI/HUD_Scoreboard.res" );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );
}

//-----------------------------------------------------------------------------

void CHudDOTAScoreboardPanel::Paint( void )
{
	int iWide, iTall;
	int iBaseX, iBaseY;

	m_pGoodGuysLabel->GetSize( iWide, iTall );
	m_pGoodGuysLabel->GetPos( iBaseX, iBaseY );
	for ( int i = 0; i < 5 ; i++ )
	{
		m_pGoodGuys[i]->SetPos( iBaseX, iBaseY + ( iTall * 0.25f ) + ( iTall * ( i + 1 ) ) );
	}

	m_pBadGuysLabel->GetSize( iWide, iTall );
	m_pBadGuysLabel->GetPos( iBaseX, iBaseY );
	for ( int i = 0; i < 5 ; i++ )
	{
		m_pBadGuys[i]->SetPos( iBaseX, iBaseY + ( iTall * 0.25f ) + ( iTall * ( i + 1 ) ) );
	}
}

//-----------------------------------------------------------------------------

void CHudDOTAScoreboardPanel::OnTick( void )
{
	if ( g_pDOTAPlayerResource == NULL )
		return;

	int iGoodGuy = 0;
	int iBadGuy = 0;

	// Update all connected players, putting them on the right team
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		if ( g_pDOTAPlayerResource->IsConnected( i ) )
		{
			switch ( g_pDOTAPlayerResource->GetTeam( i ) )
			{
				case DOTA_TEAM_GOODGUYS:
					m_pGoodGuys[ iGoodGuy++ ]->Update( i );
					break;

				case DOTA_TEAM_BADGUYS:
					m_pBadGuys[ iBadGuy++ ]->Update( i );
					break;

				default:
					break;
			}
		}
	}
	
	// Fill in empty info for empty slots
	for ( int i = iGoodGuy; i < 5; i++ )
	{
		m_pGoodGuys[i]->Update( 0 );
	}
	for ( int i = iBadGuy; i < 5; i++ )
	{
		m_pBadGuys[i]->Update( 0 );
	}

}

//-----------------------------------------------------------------------------

void CHudDOTAScoreboardPanel::LevelInit( void )
{
}

//-----------------------------------------------------------------------------

bool CHudDOTAScoreboardPanel::ShouldDraw( void )
{
	return IsVisible();
}

//-----------------------------------------------------------------------------

void CHudDOTAScoreboardPanel::OnCommand( const char *command )
{
}

//=============================================================================
//
// Commands.
//

bool IsScoreboardVisible( void )
{
	Panel *pViewport = GetClientMode()->GetViewport();
	Panel *pScoreboardPanel = dynamic_cast< Panel* >( pViewport->FindChildByName( "HudDOTAScoreboardPanel" ) );
	return pScoreboardPanel->IsVisible();
}

void HUD_OpenScoreboard( const CCommand &args )
{
	Panel *pViewport = GetClientMode()->GetViewport();

	Panel *pShopPanel = dynamic_cast< Panel* >( pViewport->FindChildByName( "HudDOTAShopPanel" ) );
	pShopPanel->SetVisible( false );

	SetLocalPlayerQueryUnit( NULL );

	Panel *pScoreboardPanel = dynamic_cast< Panel* >( pViewport->FindChildByName( "HudDOTAScoreboardPanel" ) );
	pScoreboardPanel->SetVisible( true );
}


static ConCommand togglescoreboard( "openscoreboard", HUD_OpenScoreboard );

