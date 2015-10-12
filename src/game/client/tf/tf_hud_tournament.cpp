//========= Copyright 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"
#include "c_tf_player.h"
#include "iclientmode.h"
#include "ienginevgui.h"
#include <vgui/ILocalize.h>
#include <vgui/ISurface.h>
#include <vgui/IVGUI.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/EditablePanel.h>
#include "tf_imagepanel.h"
#include "tf_gamerules.h"
#include "c_tf_team.h"
#include "vgui/tf_controls.h"
#include <vgui_controls/TextEntry.h>
#include "vgui_controls/AnimationController.h"
#include "hud_basechat.h"
#include "clientmode_shared.h"
#include "c_playerresource.h"
#include "c_tf_playerresource.h"
#include "tf_hud_objectivestatus.h"
#include "c_team_objectiveresource.h"
#include "c_tf_team.h"
#include "tf_clientscoreboard.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

#define TOURNAMENT_PANEL_UPDATE_INTERVAL 0.25f

extern ConVar mp_timelimit;
extern ConVar mp_winlimit;
extern ConVar mp_maxrounds;

class CHudChat;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudTournament : public CHudElement, public EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudTournament, EditablePanel );

public:
	CHudTournament( const char *pElementName );

	virtual void	Init( void );
	virtual void	OnTick( void );
	virtual void	LevelInit( void );
	virtual void	ApplySchemeSettings( IScheme *scheme );
	virtual void	SetVisible( bool state );

	virtual void	FireGameEvent( IGameEvent * event );

	void			PreparePanel( void );
	void			PlaySounds( float flTime );

private:
	Label			*m_pTournamentLabel;
	Label			*m_pReasonLabel;
	float			m_flHideAt;

	float			m_flNextUpdate;

	bool			m_bFire5SecRemain;
	bool			m_bFire4SecRemain;
	bool			m_bFire3SecRemain;
	bool			m_bFire2SecRemain;
	bool			m_bFire1SecRemain;

	bool			m_bTeamReady[MAX_TEAMS];
};

DECLARE_HUDELEMENT( CHudTournament );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudTournament::CHudTournament( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudTournament" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	SetHiddenBits( HIDEHUD_MISCSTATUS );

	m_flHideAt = 0;
	vgui::ivgui()->AddTickSignal( GetVPanel() );

	m_flNextUpdate = gpGlobals->curtime;

	m_bFire5SecRemain = true;
	m_bFire4SecRemain = true;
	m_bFire3SecRemain = true;
	m_bFire2SecRemain = true;
	m_bFire1SecRemain = true;

	for ( int i = 0; i < MAX_TEAMS; i++ )
	{
		m_bTeamReady[i] = false;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTournament::Init( void )
{
	// listen for events
	ListenForGameEvent( "tournament_stateupdate" );

	SetVisible( false );
	CHudElement::Init();
	m_flNextUpdate = gpGlobals->curtime;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTournament::PlaySounds( float flTime  )
{
	C_TFPlayer *pLocalPlayer = C_TFPlayer::GetLocalTFPlayer();

	if ( !pLocalPlayer )
		return;

	if ( flTime <= 5.0 && m_bFire5SecRemain )
	{
		m_bFire5SecRemain = false;
		pLocalPlayer->EmitSound( "Announcer.RoundBegins5Seconds" );
	}
	else if ( flTime <= 4.0 && m_bFire4SecRemain )
	{
		m_bFire4SecRemain = false;
		pLocalPlayer->EmitSound( "Announcer.RoundBegins4Seconds" );
	}
	else if ( flTime <= 3.0 && m_bFire3SecRemain )
	{
		m_bFire3SecRemain = false;
		pLocalPlayer->EmitSound( "Announcer.RoundBegins3Seconds" );
	}
	else if ( flTime <= 2.0 && m_bFire2SecRemain )
	{
		m_bFire2SecRemain = false;
		pLocalPlayer->EmitSound( "Announcer.RoundBegins2Seconds" );
	}
	else if ( flTime <= 1.0 && m_bFire1SecRemain )
	{
		m_bFire1SecRemain = false;
		pLocalPlayer->EmitSound( "Announcer.RoundBegins1Seconds" );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTournament::PreparePanel( void )
{
	if ( m_flNextUpdate > gpGlobals->curtime )
		return;

	wchar_t szTeamString[32];
	wchar_t szTeamName[16];

	if ( TFGameRules()->IsInPreMatch() == true )
	{
		if ( TFGameRules()->IsWaitingForTeams() || TFGameRules()->GetRoundRestartTime() < 0 )
		{
			SetDialogVariable( "tournamentstatelabel", g_pVGuiLocalize->Find( "Tournament_WaitingForTeams" ) );
		}
		else
		{
			float flTime = TFGameRules()->GetRoundRestartTime() - gpGlobals->curtime;

			PlaySounds( flTime );
			
			wchar szCountdown[64];
			wchar_t wzVal[16];

			swprintf( wzVal, ARRAYSIZE( wzVal ), L"%d", ceil( flTime ) );

			g_pVGuiLocalize->ConstructString( szCountdown, sizeof( szCountdown ), g_pVGuiLocalize->Find( "Tournament_Countdown" ), 1, wzVal );

			SetDialogVariable( "tournamentstatelabel", szCountdown );
		}
	}
	
	
	g_pVGuiLocalize->ConvertANSIToUnicode( TFGameRules()->GetTournamentTeamName( TF_TEAM_BLUE ) , szTeamString, sizeof( szTeamString ) );
	_snwprintf( szTeamName, ARRAYSIZE( szTeamName), L"%s:", szTeamString );
	SetDialogVariable( "bluenamelabel", szTeamName );

	g_pVGuiLocalize->ConvertANSIToUnicode( TFGameRules()->GetTournamentTeamName( TF_TEAM_RED ) , szTeamString, sizeof( szTeamString ) );
	_snwprintf( szTeamName, ARRAYSIZE( szTeamName), L":%s", szTeamString );
	SetDialogVariable( "rednamelabel", szTeamName );

	SetDialogVariable( "bluestate", TFGameRules()->IsTeamReady( TF_TEAM_BLUE ) ? g_pVGuiLocalize->Find( "Tournament_TeamReady" ) : g_pVGuiLocalize->Find( "Tournament_TeamNotReady" ) );
	SetDialogVariable( "redstate", TFGameRules()->IsTeamReady( TF_TEAM_RED ) ? g_pVGuiLocalize->Find( "Tournament_TeamReady" ) : g_pVGuiLocalize->Find( "Tournament_TeamNotReady" ) );

	if ( m_bTeamReady[TF_TEAM_BLUE] != TFGameRules()->IsTeamReady( TF_TEAM_BLUE ) || m_bTeamReady[TF_TEAM_RED] != TFGameRules()->IsTeamReady( TF_TEAM_RED ) )
	{
		C_TFPlayer *pLocalPlayer = C_TFPlayer::GetLocalTFPlayer();

		if ( pLocalPlayer )
		{
			pLocalPlayer->EmitSound( "Hud.Hint" );
		}
	}

	m_bTeamReady[TF_TEAM_BLUE] = TFGameRules()->IsTeamReady( TF_TEAM_BLUE );
	m_bTeamReady[TF_TEAM_RED] = TFGameRules()->IsTeamReady( TF_TEAM_RED );

	wchar_t szWindConditions[1024];
	_snwprintf( szWindConditions, sizeof( szWindConditions ), L"%s", g_pVGuiLocalize->Find( "Tournament_WinConditions" ) );
	
	if ( mp_timelimit.GetInt() > 0 || mp_winlimit.GetInt() > 0 || mp_maxrounds.GetInt() )
	{
		bool bPrev = false;

		if ( mp_timelimit.GetInt() > 0 )
		{
			_snwprintf( szWindConditions, sizeof( szWindConditions ), L"%s%d %s", szWindConditions, mp_timelimit.GetInt(), mp_timelimit.GetInt() == 1 ? g_pVGuiLocalize->Find( "Tournament_WinConditionsMinute" ) : g_pVGuiLocalize->Find( "Tournament_WinConditionsMinutes" ) );
			bPrev = true;
		}

		if ( mp_winlimit.GetInt() > 0 )
		{
			if ( bPrev == true )
			{
				_snwprintf( szWindConditions, sizeof( szWindConditions ), L"%s, ", szWindConditions );
			}

			_snwprintf( szWindConditions, sizeof( szWindConditions ), L"%s%d %s", szWindConditions, mp_winlimit.GetInt(), mp_winlimit.GetInt() == 1 ? g_pVGuiLocalize->Find( "Tournament_WinConditionsWin" ) : g_pVGuiLocalize->Find( "Tournament_WinConditionsWins" ) );
			bPrev = true;
		}

		if ( mp_maxrounds.GetInt() > 0 )
		{
			if ( bPrev == true )
			{
				_snwprintf( szWindConditions, sizeof( szWindConditions ), L"%s, ", szWindConditions );
			}

			_snwprintf( szWindConditions, sizeof( szWindConditions ), L"%s%d %s", szWindConditions, mp_maxrounds.GetInt(), mp_maxrounds.GetInt() == 1 ? g_pVGuiLocalize->Find( "Tournament_WinConditionsRound" ) : g_pVGuiLocalize->Find( "Tournament_WinConditionsRounds" ) );
		}
	}
	else
	{
		_snwprintf( szWindConditions, sizeof( szWindConditions ), L"%s%s", szWindConditions, g_pVGuiLocalize->Find( "Tournament_WinConditionsNone" ) );
	}

	SetDialogVariable( "winconditions", szWindConditions );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTournament::FireGameEvent( IGameEvent * event )
{
	const char *pEventName = event->GetName();
	CBaseHudChat *pHUDChat = (CBaseHudChat *)GET_HUDELEMENT( CHudChat );

	if ( Q_strcmp( "tournament_stateupdate", pEventName ) == 0 )
	{
		if ( TFGameRules()->IsInTournamentMode() && TFGameRules()->IsInWaitingForPlayers() )
		{
			m_bFire5SecRemain = true;
			m_bFire4SecRemain = true;
			m_bFire3SecRemain = true;
			m_bFire2SecRemain = true;
			m_bFire1SecRemain = true;

			m_flNextUpdate = gpGlobals->curtime;
		}

		C_TF_PlayerResource *tf_PR = dynamic_cast<C_TF_PlayerResource *>( g_PR );
		if ( !tf_PR )
			return;

		if ( !pHUDChat )
			return;

		wchar_t wszLocalized[100];

		bool bNameChange = event->GetBool( "namechange" );
		int iTeamState = event->GetInt( "readystate", -1 );
		int iIndex = event->GetInt("userid");

		const char *pszName = tf_PR->GetPlayerName( iIndex );
	
		wchar_t wszPlayerName[MAX_PLAYER_NAME_LENGTH];
		g_pVGuiLocalize->ConvertANSIToUnicode( pszName, wszPlayerName, sizeof(wszPlayerName) );

		if ( bNameChange == true )
		{
			wchar_t wszTeam[16];
			g_pVGuiLocalize->ConvertANSIToUnicode( event->GetString( "newname" ), wszTeam, sizeof(wszTeam) );
		
			g_pVGuiLocalize->ConstructString( wszLocalized, sizeof( wszLocalized ), g_pVGuiLocalize->Find( "#Tournament_TeamName_Change" ), 2, wszPlayerName, wszTeam );
		}
		else
		{
			g_pVGuiLocalize->ConstructString( wszLocalized, sizeof( wszLocalized ), g_pVGuiLocalize->Find( "#Tournament_ReadyState_Change" ), 2, wszPlayerName, iTeamState == 1 ? g_pVGuiLocalize->Find( "#Tournament_TeamReady" ) : g_pVGuiLocalize->Find( "#Tournament_TeamNotReady" ) );
		}

		char szLocalized[100];
		g_pVGuiLocalize->ConvertUnicodeToANSI( wszLocalized, szLocalized, sizeof(szLocalized) );

		pHUDChat->ChatPrintf( iIndex, CHAT_FILTER_NONE, "%s ", szLocalized );

	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void CHudTournament::OnTick( void )
{
	C_TFPlayer *pLocalPlayer = C_TFPlayer::GetLocalTFPlayer();

	if ( pLocalPlayer == NULL )
		return;

	if ( TFGameRules() )
	{
		if ( TFGameRules()->IsInTournamentMode() )
		{
			if ( TFGameRules()->IsInWaitingForPlayers() )
			{
				PreparePanel();

				if ( TFGameRules()->IsInArenaMode() == false )
				{
					if ( pLocalPlayer->IsAlive() == false && IsVisible() == true )
					{
						SetVisible( false );
					}
				}
			}
			else if ( IsVisible() == true )
			{
				SetVisible( false );
			}
		}
		else
		{
			if ( IsVisible() == true )
			{
				SetVisible( false );
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTournament::LevelInit( void )
{
	m_flHideAt = 0;
	SetVisible( false );
	Init();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTournament::SetVisible( bool state )
{
	// we can only turn on tournament mode if we're in prematch
	if ( state == true )
	{
		if ( TeamplayRoundBasedRules() && !TeamplayRoundBasedRules()->IsInPreMatch() )
			return;
	}

	BaseClass::SetVisible( state );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTournament::ApplySchemeSettings( IScheme *pScheme )
{
	// load control settings...
	LoadControlSettings( "resource/UI/HudTournament.res" );

	BaseClass::ApplySchemeSettings( pScheme );
}


///////

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudTournamentSetup : public CHudElement, public EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudTournamentSetup, EditablePanel );

public:
	CHudTournamentSetup( const char *pElementName );

	virtual void	Init( void );
	virtual void	OnTick( void );
	virtual void	LevelInit( void );
	virtual void	ApplySchemeSettings( IScheme *scheme );
	virtual bool	ShouldDraw( void );

	virtual void	FireGameEvent( IGameEvent * event );
	void			EnableInput( void );
	void			DisableInput( void );
	bool			ToggleState( ButtonCode_t code );
	virtual void	OnCommand( const char *command );

	virtual void OnKeyCodeTyped(vgui::KeyCode code)
	{
		if ( code == KEY_ESCAPE  || code == KEY_F4  || code == KEY_ENTER )
		{
			ToggleState( code );
		}
		else
		{
			BaseClass::OnKeyCodeTyped( code );
		}
	}

private:
	TextEntry *m_pNameEntry;
	CTFImagePanel *m_pEntryBG;
	CTFButton *m_pReadyButton;
	CTFButton *m_pNotReadyButton;
	vgui::Label	  *m_pTeamNameLabel;


	float	m_flNextThink;
};

DECLARE_HUDELEMENT( CHudTournamentSetup );

bool TournamentHudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	CHudTournamentSetup *pTournamentPanel = ( CHudTournamentSetup * )GET_HUDELEMENT( CHudTournamentSetup );

	if ( pTournamentPanel && down == 1 )
	{
		return pTournamentPanel->ToggleState( keynum );
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudTournamentSetup::CHudTournamentSetup( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudTournamentSetup" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	SetHiddenBits( HIDEHUD_MISCSTATUS );

	vgui::ivgui()->AddTickSignal( GetVPanel() );

	m_pNameEntry = new TextEntry(this, "TournamentNameEdit" );
	m_pEntryBG = new CTFImagePanel(this, "HudTournamentNameBG" );
	m_pReadyButton = new CTFButton(this, "TournamentReadyButton", "" );
	m_pNotReadyButton = new CTFButton(this, "TournamentNotReadyButton", "" );

	m_pTeamNameLabel = NULL;
	m_flNextThink = gpGlobals->curtime;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTournamentSetup::Init( void )
{
	SetVisible( false );
	CHudElement::Init();

	DisableInput();
	
	m_pNameEntry->SetText( g_pVGuiLocalize->Find( "Tournament_TeamNameNotSet" ) );

	m_flNextThink = gpGlobals->curtime;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTournamentSetup::OnCommand( const char *command )
{
	if ( !Q_strcmp( command, "teamready" ) )
	{
		char szText[64];
		m_pNameEntry->GetText( szText, sizeof( szText ) );

		char szTeamName[64];
		Q_snprintf ( szTeamName, sizeof( szTeamName ), "tournament_teamname %s", szText );
		engine->ClientCmd_Unrestricted( szTeamName );

		engine->ClientCmd_Unrestricted( "tournament_readystate 1" );
		DisableInput();
	}
	else if ( !Q_strcmp( command, "teamnotready" ) )
	{
		engine->ClientCmd_Unrestricted( "tournament_readystate 0" );
		DisableInput();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudTournamentSetup::ToggleState( ButtonCode_t code )
{
	if ( IsVisible() == false )
		return false;

	if ( code == KEY_F4 )
	{
		if ( IsMouseInputEnabled() == true )
		{
			DisableInput();
			return true;
		}
		else
		{
			EnableInput();
			return true;
		}
	}

	if ( IsMouseInputEnabled() == true )
	{
		if ( code == KEY_ESCAPE || code == KEY_ENTER )
		{
			if ( code == KEY_ENTER )
			{
				char szText[64];
				m_pNameEntry->GetText( szText, sizeof( szText ) );

				char szTeamName[64];
				Q_snprintf ( szTeamName, sizeof( szTeamName ), "tournament_teamname %s", szText );
				engine->ClientCmd_Unrestricted( szTeamName );

				m_flNextThink = gpGlobals->curtime + TOURNAMENT_PANEL_UPDATE_INTERVAL;
			}

			DisableInput();
			return true;
		}
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTournamentSetup::FireGameEvent( IGameEvent * event )
{
	const char *pEventName = event->GetName();

	if ( Q_strcmp( "tournament_stateupdate", pEventName ) == 0 )
	{
		if ( TFGameRules()->IsInTournamentMode() && TFGameRules()->IsInWaitingForPlayers() )
		{
			m_flNextThink = gpGlobals->curtime;
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void CHudTournamentSetup::OnTick( void )
{
	C_TFPlayer *pLocalPlayer = C_TFPlayer::GetLocalTFPlayer();

	if ( pLocalPlayer == NULL )
		return;

	if ( pLocalPlayer->GetTeamNumber() <= LAST_SHARED_TEAM )
	{
		SetVisible( false );
		return;
	}

	if ( TFGameRules() )
	{
		if ( TFGameRules()->IsInTournamentMode() == true && TFGameRules()->IsInWaitingForPlayers() == true )
		{
			if ( IsVisible() == false )
			{
				SetVisible( true );
			}
		}
		else
		{
			if ( IsVisible() == true )
			{
				SetVisible( false );
			}
		}
	}

	if ( m_flNextThink <= gpGlobals->curtime )
	{
		if ( IsMouseInputEnabled() == false )
		{
			m_pNameEntry->SetText( TFGameRules()->GetTournamentTeamName( pLocalPlayer->GetTeamNumber() ) );
		}

		SetDialogVariable( "tournamentstatelabel", TFGameRules()->IsTeamReady( pLocalPlayer->GetTeamNumber() ) ? g_pVGuiLocalize->Find( "Tournament_TeamSetupReady" ) : g_pVGuiLocalize->Find( "Tournament_TeamSetupNotReady" ) );

		m_flNextThink = gpGlobals->curtime + TOURNAMENT_PANEL_UPDATE_INTERVAL;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTournamentSetup::EnableInput( void )
{
	SetVisible( true );
	vgui::SETUP_PANEL( this );
	SetKeyBoardInputEnabled( true );
	SetMouseInputEnabled( true );
	m_pNameEntry->SetVisible( true );
	vgui::surface()->CalculateMouseVisible();
	m_pNameEntry->RequestFocus();
	m_pNameEntry->SetPaintBorderEnabled( true );
	m_pNameEntry->SetMouseInputEnabled( true );
	m_pNameEntry->SetKeyBoardInputEnabled( true );
	MakePopup();

	m_pEntryBG->SetVisible( true );
	m_pReadyButton->SetVisible( true );
	m_pReadyButton->SetMouseInputEnabled( true );
	m_pNotReadyButton->SetVisible( true );
	m_pNotReadyButton->SetMouseInputEnabled( true );

	m_pTeamNameLabel->SetVisible( true );

	engine->ClientCmd_Unrestricted( "gameui_preventescapetoshow\n" );

	GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "HudTournamentSetupPanelOpen" );
}
//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTournamentSetup::DisableInput( void )
{
	SetKeyBoardInputEnabled( false );
	SetMouseInputEnabled( false );

	m_pNameEntry->SetMouseInputEnabled( false );
	m_pNameEntry->SetKeyBoardInputEnabled( false );
	
	engine->ClientCmd_Unrestricted( "gameui_allowescapetoshow\n" );

	GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "HudTournamentSetupPanelClose" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTournamentSetup::LevelInit( void )
{
	SetVisible( false );
	Init();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudTournamentSetup::ShouldDraw( void )
{
	return ( IsVisible() );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTournamentSetup::ApplySchemeSettings( IScheme *pScheme )
{
	// load control settings...
	LoadControlSettings( "resource/UI/HudTournamentSetup.res" );

	BaseClass::ApplySchemeSettings( pScheme );

	m_pNameEntry->SetFont( pScheme->GetFont( "HudFontSmallest", IsProportional() ) );
	m_pTeamNameLabel = dynamic_cast<Label *>( FindChildByName( "TournamentTeamNameLabel" ) );
}

///////

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudStopWatch : public CHudElement, public EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudStopWatch, EditablePanel );

public:
	CHudStopWatch( const char *pElementName );

	virtual void	LevelInit( void );
	virtual void	ApplySchemeSettings( IScheme *pScheme );
	virtual void	OnTick( void );

private:

	CTFHudTimeStatus *m_pTimePanel;
	CTFLabel		 *m_pStopWatchLabel;
	CTFLabel		 *m_pStopWatchScore;
	CTFLabel		 *m_pStopWatchPointsLabel;
	ImagePanel		 *m_pStopWatchImage;
	CTFLabel		 *m_pStopWatchDescriptionLabel;
	Panel		 *m_pStopWatchDescriptionBG;

};

DECLARE_HUDELEMENT( CHudStopWatch );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudStopWatch::CHudStopWatch( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudStopWatch" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	SetHiddenBits( HIDEHUD_MISCSTATUS );

	vgui::ivgui()->AddTickSignal( GetVPanel() );

	m_pTimePanel = new CTFHudTimeStatus( this, "ObjectiveStatusTimePanel" );
	m_pStopWatchLabel = new CTFLabel( this, "StopWatchLabel", "sup?" );
	m_pStopWatchScore = new CTFLabel( this, "StopWatchScoreToBeat", "sup?" );
	m_pStopWatchPointsLabel = new CTFLabel( this, "StopWatchPointsLabel", "sup?" );
	m_pStopWatchImage = new ImagePanel( this, "StopWatchImageCaptureTime" );
	m_pStopWatchDescriptionLabel = new CTFLabel( this, "StopWatchDescriptionLabel", "sup?" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudStopWatch::LevelInit( void )
{
	SetVisible( true );
	
	if ( m_pTimePanel )
	{
		m_pTimePanel->SetVisible( true );
		m_pTimePanel->Reset();
	}

	m_pStopWatchLabel->SetVisible( false );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudStopWatch::ApplySchemeSettings( IScheme *pScheme )
{
	// load control settings...
	LoadControlSettings( "resource/UI/HudStopWatch.res" );

	BaseClass::ApplySchemeSettings( pScheme );

	m_pStopWatchDescriptionBG = FindChildByName( "HudStopWatchDescriptionBG" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudStopWatch::OnTick( void )
{
	BaseClass::OnTick();

	if ( TFGameRules() == NULL )
		return;

	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();

	if ( pPlayer == NULL )
		return;

	bool bInFreezeCam = ( pPlayer && pPlayer->GetObserverMode() == OBS_MODE_FREEZECAM );

	if ( TFGameRules()->IsInTournamentMode() == false || TFGameRules()->IsInPreMatch() == true || TFGameRules()->IsInStopWatch() == false || bInFreezeCam == true  )
	{
		SetVisible( false );
		return;
	}
	else
	{
		SetVisible( true );
	}

	if ( m_pTimePanel && ObjectiveResource() )
	{
		int iActiveTimer = ObjectiveResource()->GetStopWatchTimer();
		m_pTimePanel->SetTimerIndex( iActiveTimer );

		C_TFTeam *pAttacker = NULL;
		C_TFTeam *pDefender = NULL;

		for ( int i = LAST_SHARED_TEAM+1; i < GetNumberOfTeams(); i++ )
		{
			C_TFTeam *pTeam = GetGlobalTFTeam( i );

			if ( pTeam )
			{
				if ( pTeam->GetRole() == TEAM_ROLE_DEFENDERS )
				{
					pDefender = pTeam;
				}

				if ( pTeam->GetRole() == TEAM_ROLE_ATTACKERS )
				{
					pAttacker = pTeam;
				}
			}
		}

		if ( pAttacker == NULL || pDefender == NULL )
			return;

		if ( TFGameRules()->GetStopWatchState() == STOPWATCH_CAPTURE_TIME_NOT_SET )
		{
			m_pTimePanel->SetVisible( false );
			m_pStopWatchLabel->SetVisible( true );
			m_pStopWatchScore->SetVisible( false );
			m_pStopWatchPointsLabel->SetVisible( false );
			m_pStopWatchDescriptionBG->SetVisible( false );
			m_pStopWatchDescriptionLabel->SetVisible( false );

			m_pStopWatchImage->SetImage( "../hud/ico_time_none" );

			SetDialogVariable( "stopwatchlabel", g_pVGuiLocalize->Find( "Tournament_StopWatchNoCap" ) );
		}
		else if ( TFGameRules()->GetStopWatchState() == STOPWATCH_RUNNING )
		{
			m_pTimePanel->SetVisible( true );
			m_pStopWatchLabel->SetVisible( false );
			m_pStopWatchScore->SetVisible( true );
			m_pStopWatchPointsLabel->SetVisible( true );

			m_pStopWatchImage->SetImage( "../hud/ico_time_10" );

			CTeamRoundTimer *pTimer = dynamic_cast< CTeamRoundTimer* >( ClientEntityList().GetEnt( iActiveTimer ) );

			int iPoints = 0;
		
			if ( pTimer )
			{
				if ( pTimer->IsWatchingTimeStamps() == true )
				{
					iPoints = pAttacker->Get_Score();
				}
				else
				{
					iPoints = pDefender->Get_Score() - pAttacker->Get_Score();
				}
			}

			wchar_t wzScoreVal[128];
			static wchar_t wzScore[128];
			wchar_t *pszPoints = NULL;
			_snwprintf( wzScoreVal, ARRAYSIZE( wzScoreVal ), L"%i", iPoints );

			if ( 1 == iPoints ) 
			{
				pszPoints = g_pVGuiLocalize->Find( "#Tournament_StopWatch_Point" );
			}
			else
			{
				pszPoints = g_pVGuiLocalize->Find( "#Tournament_StopWatch_Points" );
			}
			
			SetDialogVariable( "pointslabel", pszPoints );
			SetDialogVariable( "scoretobeat", wzScoreVal );

			wchar_t wzHelp[128];
			const char *pTeamName = TFGameRules()->GetTournamentTeamName( pDefender->GetTeamNumber() );
			wchar_t wszTeam[16];

			g_pVGuiLocalize->ConvertANSIToUnicode( pTeamName, wszTeam, sizeof(wszTeam) );

			if ( pPlayer->GetTeam() == pAttacker )
			{
				g_pVGuiLocalize->ConstructString( wzHelp, sizeof( wzHelp ), g_pVGuiLocalize->Find( "Tournament_StopWatch_TimeVictory" ), 1, wszTeam );
			}
			else
			{
				g_pVGuiLocalize->ConstructString( wzHelp, sizeof( wzHelp ), g_pVGuiLocalize->Find( "Tournament_StopWatch_TimeVictoryDefender" ), 1, wszTeam );
			}

			SetDialogVariable( "descriptionlabel", wzHelp );

			if ( pTimer && pTimer->IsWatchingTimeStamps() == false )
			{
				m_pStopWatchDescriptionBG->SetVisible( true );
				m_pStopWatchDescriptionLabel->SetVisible( true );
			}
			else
			{
				m_pStopWatchDescriptionBG->SetVisible( false );
				m_pStopWatchDescriptionLabel->SetVisible( false );
			}
		}
		else if ( TFGameRules()->GetStopWatchState() == STOPWATCH_OVERTIME )
		{
			m_pTimePanel->SetVisible( false );
			m_pStopWatchLabel->SetVisible( true );
			m_pStopWatchScore->SetVisible( false );
			m_pStopWatchPointsLabel->SetVisible( false );

			m_pStopWatchDescriptionBG->SetVisible( false );
			m_pStopWatchDescriptionLabel->SetVisible( false );

			SetDialogVariable( "descriptionlabel", g_pVGuiLocalize->Find( "#Tournament_StopWatch_CapVictory" ) );

			m_pStopWatchImage->SetImage( "../hud/ico_time_60" );

			wchar_t wzScoreVal[128];

			int iPoints = (pDefender->Get_Score() - pAttacker->Get_Score()) + 1;
			wchar_t wzVal[16];

			swprintf( wzVal, ARRAYSIZE( wzVal ), L"%x", iPoints );
			
			if ( pPlayer->GetTeam() == pAttacker )
			{
				g_pVGuiLocalize->ConstructString( wzScoreVal, sizeof( wzScoreVal ), g_pVGuiLocalize->Find( "Tournament_StopWatchPointCaptureAttacker" ), 2, wzVal, iPoints == 1 ? g_pVGuiLocalize->Find( "#Tournament_StopWatch_Point" ) : g_pVGuiLocalize->Find( "#Tournament_StopWatch_Points" )  );
			}
			else if ( pPlayer->GetTeam() == pDefender )
			{
				g_pVGuiLocalize->ConstructString( wzScoreVal, sizeof( wzScoreVal ), g_pVGuiLocalize->Find( "Tournament_StopWatchPointCaptureDefender" ), 2, wzVal, iPoints == 1 ? g_pVGuiLocalize->Find( "#Tournament_StopWatch_Point" ) : g_pVGuiLocalize->Find( "#Tournament_StopWatch_Points" )  );
			}
			else
			{
				g_pVGuiLocalize->ConstructString( wzScoreVal, sizeof( wzScoreVal ), g_pVGuiLocalize->Find( "Tournament_StopWatchPointCaptureSpectator" ), 2, wzVal, iPoints == 1 ? g_pVGuiLocalize->Find( "#Tournament_StopWatch_Point" ) : g_pVGuiLocalize->Find( "#Tournament_StopWatch_Points" )  );
			}

			SetDialogVariable( "stopwatchlabel", wzScoreVal );	
		}
	}
}
