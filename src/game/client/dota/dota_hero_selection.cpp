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
#include "imagemouseoverbutton.h"
#include "c_dota_player_resource.h"
#include "c_team.h"
#include "dota_button.h"
#include "dota_gamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CDOTA_HeroSelection : public CHudElement, public EditablePanel
{
	DECLARE_CLASS_SIMPLE( CDOTA_HeroSelection, EditablePanel );

public:
	CDOTA_HeroSelection( const char *pElementName );
	~CDOTA_HeroSelection();

	virtual bool ShouldDraw( void );
	void ApplySchemeSettings( vgui::IScheme *pScheme );
	void OnCommand( const char* command );
	void LevelInit( void );
	void Reset( void );

	void Paint( void );

	void FireGameEvent( IGameEvent * event );
	void SetupHeroButtons( void );
	void SetupTeamPanels( void );
	void PerformLayout( void );

	void OnTick( void );

	virtual void ApplySettings( KeyValues *inResourceData );

private:

	vgui::EditablePanel *m_pBackground;

	vgui::EditablePanel *m_pGoodGuysPanel;
	vgui::EditablePanel *m_pBadGuysPanel;

	vgui::Button		*m_pDoneButton;

	KeyValues			*m_pButtonKV;
	CUtlVector<vgui::Button *>	m_pHeroButtons;

	bool m_bShow;

private:
	vgui::Button *m_pGoodTeamButton;
	vgui::Button *m_pBadTeamButton;
};

DECLARE_HUDELEMENT( CDOTA_HeroSelection );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CDOTA_HeroSelection::CDOTA_HeroSelection( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HeroSelection" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::SETUP_PANEL( this );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	ListenForGameEvent( "dota_player_update_hero_selection" );
	ListenForGameEvent( "dota_player_pick_hero" );

	m_pBackground = new vgui::EditablePanel( this, "SelectionBackground" );
	m_pDoneButton = new vgui::Button( this, "DoneButton", "", this, "done" );

	m_bShow = true;

	m_pButtonKV = NULL;

	m_pGoodTeamButton = new vgui::Button( this, "GoodGuys_TeamName", "", this, "dota_select_team good" );
	m_pBadTeamButton = new vgui::Button( this, "BadGuys_TeamName", "", this, "dota_select_team bad" );
}

CDOTA_HeroSelection::~CDOTA_HeroSelection()
{
	if ( m_pButtonKV )
	{
		m_pButtonKV->deleteThis();
		m_pButtonKV = NULL;
	}
}

void CDOTA_HeroSelection::OnTick( void )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() && ( ( g_pDOTAPlayerResource->HasPickedHero( GetLocalPlayerIndex() ) || (  C_DOTAPlayer::GetLocalDOTAPlayer()->GetTeamNumber() == TEAM_SPECTATOR ) ) ) )
	{
		m_bShow = false;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CDOTA_HeroSelection::ShouldDraw( void )
{
	return m_bShow;
}


#define DOTA_HERO_BUTTON_SIZE 30
#define DOTA_HERO_BUTTON_X 16
#define DOTA_HERO_BUTTON_Y 16
#define DOTA_HERO_ITEMS_PER_ROW 10

void CDOTA_HeroSelection::LevelInit( void )
{
	Reset();
}

void CDOTA_HeroSelection::Reset( void )
{
	m_pHeroButtons.PurgeAndDeleteElements();

	SetupHeroButtons();
	SetupTeamPanels();

	if ( C_DOTAPlayer::GetLocalDOTAPlayer() && g_pDOTAPlayerResource->HasPickedHero( GetLocalPlayerIndex() ) )
	{
		m_bShow = false;
	}
	else
	{
		m_bShow = true;
	}
}

void CDOTA_HeroSelection::FireGameEvent( IGameEvent * event )
{
	const char *eventname = event->GetName();

	if ( Q_strcmp( "dota_player_update_hero_selection", eventname ) == 0 )
	{
		SetupHeroButtons();
		SetupTeamPanels();
	}
}

void CDOTA_HeroSelection::SetupTeamPanels( void )
{
	m_pGoodGuysPanel =  dynamic_cast<vgui::EditablePanel*>( FindChildByName( "GoodGuysSection" ) ); 
	m_pBadGuysPanel =  dynamic_cast<vgui::EditablePanel*>( FindChildByName( "BadGuysSection" ) ); 

	vgui::EditablePanel *pPanel = m_pGoodGuysPanel;

	for ( int iTeam = DOTA_TEAM_FIRST; iTeam < DOTA_TEAM_COUNT; iTeam++ )
	{
		if ( pPanel == NULL )
			continue;

		C_Team *pTeam = GetGlobalTeam( iTeam );

		if ( pTeam )
		{
			int iPlayerCount = pTeam->GetNumPlayers();

			for ( int iPlayerTeamIndex = 0; iPlayerTeamIndex < iPlayerCount; iPlayerTeamIndex++ )
			{
				C_BasePlayer *pPlayer =	pTeam->GetPlayer( iPlayerTeamIndex );

				int iPlayerSlot = iPlayerTeamIndex + 1;

				vgui::EditablePanel *pInfoPanel =  dynamic_cast<vgui::EditablePanel*>( pPanel->FindChildByName( VarArgs( "PlayerInfo_%d", iPlayerSlot ) ) ); 
				
				if ( pPlayer && pInfoPanel )
				{
					pInfoPanel->SetVisible( true );

					pInfoPanel->SetDialogVariable( VarArgs( "playername_%d", iPlayerSlot ), g_pDOTAPlayerResource->GetPlayerName( pPlayer->entindex() ) );

					vgui::Panel *pNamePanel = pInfoPanel->FindChildByName( "PlayerName" );
					CDOTAButton *pImagePanel =  dynamic_cast<CDOTAButton*>( pInfoPanel->FindChildByName( VarArgs( "SelectedHeroImage_%d", iPlayerSlot ) ) ); 

					if ( pNamePanel )
					{
						pNamePanel->SetBgColor( g_pDOTAPlayerResource->GetPlayerColor( pPlayer ) );
					}
	
					if ( g_pDOTAPlayerResource->HasPickedHero( pPlayer->entindex() ) )
					{
						pInfoPanel->SetDialogVariable( VarArgs( "heroname_%d", iPlayerSlot ), g_pVGuiLocalize->Find( g_pDOTAPlayerResource->GetPlayerSelectedHero( pPlayer->entindex() ) ) );

						if ( pImagePanel )
						{
							char szPortrait[512];

							const char *pHeroName = g_pDOTAPlayerResource->GetPlayerSelectedHero( pPlayer->entindex() ) + Q_strlen( "npc_dota_hero_" );

							char filename[ 512 ];
							Q_StripExtension( pHeroName, filename, sizeof( filename ) );
							Q_snprintf( szPortrait, sizeof( szPortrait ), "models/heroes/%s.mdl", filename );
						
							pImagePanel->SetModelImage( szPortrait );
						}
					}
					else
					{
						if ( pImagePanel )
						{
							pImagePanel->SetTexture( "vgui/hud/heroportraits/portrait_picked" );
						}	

						pInfoPanel->SetDialogVariable( VarArgs( "heroname_%d", iPlayerSlot ), " " );
					}
				}
			}

			for ( int iDisable = iPlayerCount; iDisable <= MAX_PLAYERS; iDisable++ )
			{
				vgui::EditablePanel *pInfoPanel =  dynamic_cast<vgui::EditablePanel*>( pPanel->FindChildByName( VarArgs( "PlayerInfo_%d", iDisable + 1 ) ) ); 

				if ( pInfoPanel )
				{
					pInfoPanel->SetVisible( false );
				}
			}
		}

		pPanel = m_pBadGuysPanel;
	}

	if ( C_DOTAPlayer::GetLocalDOTAPlayer() && g_pDOTAPlayerResource->HasPickedHero( GetLocalPlayerIndex() ) )
	{
		m_pGoodTeamButton->SetEnabled( false );
		m_pBadTeamButton->SetEnabled( false );
	}
	else
	{
		m_pGoodTeamButton->SetEnabled( true );
		m_pBadTeamButton->SetEnabled( true );
	}
}

void CDOTA_HeroSelection::SetupHeroButtons( void )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return;

	if ( m_bShow == false )
		return;

	if ( m_pDoneButton )
	{
		if ( g_pDOTAPlayerResource && g_pDOTAPlayerResource->HasPickedHero( GetLocalPlayerIndex() ) )
		{
			m_pDoneButton->SetVisible( true );
		}
		else
		{
			m_pDoneButton->SetVisible( false );
		}
	}

	m_pBackground =  dynamic_cast<vgui::EditablePanel*>( FindChildByName( "SelectionBackground" ) ); 

	if ( m_pBackground == NULL )
		return;

/*	FileFindHandle_t fh;

	char path[ 512 ];
	Q_strncpy( path, "scripts/vscripts/npc/heroes/*.nut", sizeof( path ) );
	char const *fn = g_pFullFileSystem->FindFirstEx( path, "MOD", &fh );*/

	int iSlot = 0;

	KeyValues *pHeroes = new KeyValues ( "HeroSelection" );

	

	if ( pHeroes->LoadFromFile( ( IBaseFileSystem* )filesystem, DOTA_HERO_HEROES_FILE, "GAME" ) ) 
	{
		for ( KeyValues *pKeyValue = pHeroes->GetFirstSubKey(); pKeyValue != NULL; pKeyValue = pKeyValue->GetNextKey() )
		{
			if ( pKeyValue->GetBool( "Enabled", false ) == false )
				continue;

			int iPX, iPY;
			m_pBackground->GetPos( iPX, iPY );

			CDOTAButton *pButton = NULL;
			
			if ( m_pHeroButtons.Count() && m_pHeroButtons.IsValidIndex( iSlot ) )
			{
				pButton = (CDOTAButton*)m_pHeroButtons[iSlot];
			}
			
			if ( pButton == NULL )
			{
				CDOTAButton *pImageButton = new CDOTAButton( this, VarArgs( "HeroButton_%s", pKeyValue->GetName() ) );
				pImageButton->SetCommand( pKeyValue->GetName() );
								
				pButton = pImageButton;

				m_pHeroButtons.AddToTail( pButton );
			}

			if ( pButton )
			{
				char szPortrait[512];

				if ( g_pDOTAPlayerResource == NULL || g_pDOTAPlayerResource && g_pDOTAPlayerResource->IsHeroSelected( pKeyValue->GetName() ) == false )
				{
					const char *pHeroName = pKeyValue->GetName() + Q_strlen( "npc_dota_hero_" );

					char heroname[ 512 ];
					Q_StripExtension( pHeroName, heroname, sizeof( heroname ) );
							

					pButton->SetCommand( pKeyValue->GetName() );

					//pButton->SetTexture( szPortrait );
					pButton->SetModelImage( pKeyValue->GetString( "Model" ) );
					pButton->SetTooltipText( VarArgs( "#npc_dota_hero_%s", heroname ) );

					pButton->SetMouseClickEnabled( MOUSE_LEFT, true );
				}
				else
				{
					Q_strncpy( szPortrait, "vgui/hud/heroportraits/portrait_picked", sizeof ( szPortrait ) );
					pButton->SetCommand( " " );

					pButton->SetTexture( szPortrait );
					pButton->SetMouseClickEnabled( MOUSE_LEFT, false );
				}

				int iWide = XRES( m_pButtonKV->GetInt( "wide", 0 ) );
				int iTall = YRES( m_pButtonKV->GetInt( "tall", 0 ) );

				int iX = ( iPX + DOTA_HERO_BUTTON_X ) + ((iSlot % DOTA_HERO_ITEMS_PER_ROW) * iWide * 1.1 );
				int iY = ( iPY + DOTA_HERO_BUTTON_Y ) + ((iSlot / DOTA_HERO_ITEMS_PER_ROW) * iTall * 1.1 );
						
				pButton->AddActionSignalTarget( this );
				//pButton->InvalidateLayout( false, true );
				pButton->ApplySettings( m_pButtonKV );
				pButton->SetName( VarArgs( "HeroButton_%s", pKeyValue->GetName() ) );
			
				if( C_DOTAPlayer::GetLocalDOTAPlayer()->GetTeamNumber() < DOTA_TEAM_FIRST )
				{
					pButton->SetVisible( false );
				}
				else
				{
					pButton->SetVisible( true );
				}
				
				
				pButton->SetBounds( iX, iY, iWide, iTall );
			}

			iSlot++;
		}
	}

	SetupTeamPanels();
}

void CDOTA_HeroSelection::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( "resource/UI/HeroSelection.res" );

	BaseClass::ApplySchemeSettings( pScheme );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	SetupHeroButtons();
}	

void CDOTA_HeroSelection::ApplySettings( KeyValues *inResourceData )
{
	BaseClass::ApplySettings( inResourceData );

	KeyValues *pItemKV = inResourceData->FindKey( "HeroImageButton" );

	if ( pItemKV )
	{
		if ( m_pButtonKV )
		{
			m_pButtonKV->deleteThis();
		}

		m_pButtonKV = new KeyValues("HImageButton");

		pItemKV->CopySubkeys( m_pButtonKV );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDOTA_HeroSelection::PerformLayout( void ) 
{
	BaseClass::PerformLayout();
}

void CDOTA_HeroSelection::OnCommand( const char* command )
{
	if ( FStrEq( command, "done" ) )
	{
		m_bShow = false;
	}
	else if ( Q_strstr( command, "dota_select_team" ) )
	{
		engine->ClientCmd( command );
	}
	else
	{
		char filename[ 512 ];
		//Q_strncpy( filename, pszScriptName, sizeof( filename ) );
		Q_StripExtension( command, filename, sizeof( filename ) );

		// Strip out the unit name.
		char szUnitName[256];
		char *pszUnitNameStart = V_stristr( filename, "npc_" );
		V_strncpy( szUnitName, pszUnitNameStart, 256 );

		engine->ClientCmd( VarArgs( "dota_select_hero %s", szUnitName ) );
	}
}

void CDOTA_HeroSelection::Paint( void )
{
	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetFgColor( Color( 0, 0, 0, 0 ) );

	SetZPos( 50 );
}

void CDOTA_HeroSelectionDone( )
{
	CDOTA_HeroSelection *heroSelection = (CDOTA_HeroSelection*)GET_HUDELEMENT( CDOTA_HeroSelection );

	heroSelection->OnCommand( "done" );
}

static ConCommand toggleshop( "dota_select_hero_done", CDOTA_HeroSelectionDone );
