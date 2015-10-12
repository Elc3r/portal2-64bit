//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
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
#include "tf_controls.h"
#include "hud_basechat.h"
#include "c_team_objectiveresource.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudTeamGoal : public CHudElement, public EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudTeamGoal, EditablePanel );

public:
	CHudTeamGoal( const char *pElementName );

	virtual void	LevelInit( void );
	virtual void	ApplySchemeSettings( IScheme *scheme );
	virtual bool	ShouldDraw( void );

	void			SetupGoalPanel( const char *pszGoal );

	void			SetupStopWatchLabel( void );
	void			PrepareStopWatchString( wchar_t *pszString, CTFRichText	*pText );
	void			FireGameEvent( IGameEvent * event );

private:
	Label			*m_pSwitchLabel;
	Label			*m_pGoalLabel;
	CTFImagePanel	*m_pGoalImage;
	float			m_flHideAt;
	int				m_iGoalLabelOrgY;

	bool			m_bShown;

	EditablePanel	*m_pStopWatchGoal;
	CTFRichText		*m_pStopWatchGoalText;
	CTFRichText		*m_pStopWatchGoalText2;

	Panel			*m_pStopWatchGoalBGLarge;
	Panel			*m_pStopWatchGoalBGSmall;
	Panel			*m_pStopWatchGoalDivider;
	Panel			*m_pStopWatchGoalArrow;

	Panel			*m_pGoalBGImage;
	CUtlVector< TextRange > m_textRanges;
	wchar_t					*m_text;

	Color			m_cRegularColor;
	Color			m_cHighlightColor;

};

DECLARE_HUDELEMENT( CHudTeamGoal );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudTeamGoal::CHudTeamGoal( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudTeamGoal" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	SetHiddenBits( HIDEHUD_MISCSTATUS );

	m_flHideAt = 0;
	m_iGoalLabelOrgY = 0;

	RegisterForRenderGroup( "commentary" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTeamGoal::LevelInit( void )
{
	m_flHideAt = 0;

	ListenForGameEvent( "tournament_stateupdate" );
	ListenForGameEvent( "teamplay_round_start" );
}
C_TFTeam *GetTeamRoles( int iTeamRole )
{
	for ( int i = LAST_SHARED_TEAM+1; i < GetNumberOfTeams(); i++ )
	{
		C_TFTeam *pTeam = GetGlobalTFTeam( i );

		if ( pTeam )
		{
			if ( pTeam->GetRole() == iTeamRole )
			{
				return pTeam;
			}
		}
	}

	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTeamGoal::FireGameEvent( IGameEvent * event )
{
	const char *pEventName = event->GetName();

	if ( Q_strcmp( "tournament_stateupdate", pEventName ) == 0 )
	{
		m_flHideAt = 0;
	}

	if ( Q_strcmp( "teamplay_round_start", pEventName ) == 0 )
	{
		if ( TFGameRules() && TFGameRules()->IsInTournamentMode() && TFGameRules()->IsInStopWatch() )
		{
			C_TFTeam *pAttacker = GetTeamRoles( TEAM_ROLE_ATTACKERS );
			C_TFTeam *pDefender = GetTeamRoles( TEAM_ROLE_DEFENDERS );

			if( pAttacker == NULL || pDefender == NULL )
				return;

			if ( pAttacker->Get_Score() != 0 && pDefender->Get_Score() != 0 )
				return;
		
			m_bShown = false;
			m_flHideAt = 0;
			SetupStopWatchLabel();
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTeamGoal::ApplySchemeSettings( IScheme *pScheme )
{
	// load control settings...
	LoadControlSettings( "resource/UI/HudTeamGoal.res" );

	BaseClass::ApplySchemeSettings( pScheme );

	m_pSwitchLabel = dynamic_cast<Label *>( FindChildByName("SwitchLabel") );
	m_pGoalLabel = dynamic_cast<Label *>( FindChildByName("GoalLabel") );
	m_pGoalImage = dynamic_cast<CTFImagePanel *>( FindChildByName("GoalImage") );

	m_cRegularColor = pScheme->GetColor( "TanLight", Color( 0, 0, 0 ) );
	m_cHighlightColor = pScheme->GetColor( "GoalOrange", Color( 0, 0, 0 ) );

	m_pStopWatchGoal =   dynamic_cast<EditablePanel *>( FindChildByName( "HudStopWatchObjective" ) );
	m_pStopWatchGoalText = dynamic_cast<CTFRichText *>( m_pStopWatchGoal->FindChildByName( "HudStopWatchObjectiveText1" ) );
	m_pStopWatchGoalText->SetVisible( true );
	m_pStopWatchGoalText->InsertColorChange( m_cRegularColor );

	m_pStopWatchGoalText2 = dynamic_cast<CTFRichText *>( m_pStopWatchGoal->FindChildByName( "HudStopWatchObjectiveText2" ) );
	m_pStopWatchGoalText2->SetVisible( true );
	m_pStopWatchGoalText2->InsertColorChange( m_cRegularColor );

	m_pStopWatchGoalBGLarge = m_pStopWatchGoal->FindChildByName( "HudStopWatchObjectiveBG" );
	m_pStopWatchGoalBGSmall = m_pStopWatchGoal->FindChildByName( "HudStopWatchObjectiveBGSmall" );
	m_pStopWatchGoalDivider = m_pStopWatchGoal->FindChildByName( "HudStopWatchObjectiveShadedBar" );

	m_pGoalBGImage = FindChildByName( "HudTeamGoalBG" );

	m_pStopWatchGoalArrow = FindChildByName( "HudStopWatchObjectiveArrow" );
	
	if ( m_pGoalLabel )
	{
		int iIgnored;
		m_pGoalLabel->GetPos( iIgnored, m_iGoalLabelOrgY );
	}
}
inline wchar_t *CloneWString( const wchar_t *str );

enum
{
	STOPWATCH_COLOR_NORMAL = 1,
	STOPWATCH_COLOR_SUB = 3,
};


//-----------------------------------------------------------------------------
// Purpose: Prepares the string with the different colors
// This is kinda nasty since I just copied this code from the chat
// This should be abstracted and made all nice.
//-----------------------------------------------------------------------------
void CHudTeamGoal::PrepareStopWatchString( wchar_t *pszString, CTFRichText	*pText )
{
	if ( m_text )
	{
		delete[] m_text;
		m_text = NULL;
	}

	m_textRanges.RemoveAll();

	m_text = CloneWString( pszString );

	wchar_t *txt = m_text;
	int lineLen = wcslen( m_text );

	TextRange range;
	range.start = 0;
	range.end = wcslen( m_text );
	range.color = Color( 235, 226, 202 );
	m_textRanges.AddToTail( range );

	while ( txt && *txt )
	{
		TextRange range;

		switch ( *txt )
		{
		case STOPWATCH_COLOR_SUB:
		case STOPWATCH_COLOR_NORMAL:
			{
				// save this start
				range.start = (txt-m_text) + 1;

				if ( *txt == STOPWATCH_COLOR_NORMAL )
					range.color = m_cRegularColor;
				else
					range.color = m_cHighlightColor;

				range.end = lineLen;

				int count = m_textRanges.Count();
				if ( count )
				{
					m_textRanges[count-1].end = range.start - 1;
				}

				m_textRanges.AddToTail( range );
			}
			++txt;
			break;

		default:
			++txt;
		}
	}

	for ( int i=0; i<m_textRanges.Count(); ++i )
	{
		wchar_t * start = m_text + m_textRanges[i].start;
		if ( *start > 0 && *start < COLOR_MAX )
		{
			m_textRanges[i].start += 1;
		}
	}

	wchar_t wText[4096];
	Color color;
	for ( int i=0; i<m_textRanges.Count(); ++i )
	{
		wchar_t * start = m_text + m_textRanges[i].start;
		int len = m_textRanges[i].end - m_textRanges[i].start + 1;
		if ( len > 1 )
		{
			wcsncpy( wText, start, len );
			wText[len-1] = 0;
			color = m_textRanges[i].color;
			color[3] = 255;
			pText->InsertColorChange( color );
			pText->InsertString( wText );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTeamGoal::SetupStopWatchLabel( void )
{
	int iPoints = 0;

	if ( TFGameRules() == NULL )
		return;

	if ( ObjectiveResource() == NULL )
		return;

	C_TFTeam *pAttacker = GetTeamRoles( TEAM_ROLE_ATTACKERS );
	C_TFTeam *pDefender = GetTeamRoles( TEAM_ROLE_DEFENDERS );

	if( pAttacker == NULL || pDefender == NULL )
		return;

	int iActiveTimer = ObjectiveResource()->GetStopWatchTimer();

	CTeamRoundTimer *pTimer = dynamic_cast< CTeamRoundTimer* >( ClientEntityList().GetEnt( iActiveTimer ) );

	if ( pTimer == NULL )
		return;
		
	if ( pTimer->IsWatchingTimeStamps() == false )
	{
		iPoints = pDefender->Get_Score();
		m_pStopWatchGoal->SetVisible( true );
		m_pStopWatchGoalArrow->SetVisible( true );
	}
	else
	{
		m_pStopWatchGoal->SetVisible( false );
		m_pStopWatchGoalArrow->SetVisible( false );
		return;
	}

	C_TFPlayer *pLocalPlayer = C_TFPlayer::GetLocalTFPlayer();

	if ( !pLocalPlayer )
		return;

	wchar_t wzHelp[256];

	wchar_t wszAttackersName[8];
	wchar_t wszDefendersName[8];

	g_pVGuiLocalize->ConvertANSIToUnicode( TFGameRules()->GetTournamentTeamName( pAttacker->GetTeamNumber() ), wszAttackersName, sizeof(wszAttackersName) );
	g_pVGuiLocalize->ConvertANSIToUnicode( TFGameRules()->GetTournamentTeamName( pDefender->GetTeamNumber() ), wszDefendersName, sizeof(wszDefendersName) );

	wchar_t wszPoints[256];
	_snwprintf( wszPoints, sizeof( wszPoints ), L"%d %s", iPoints, iPoints == 1 ? g_pVGuiLocalize->Find( "Tournament_StopWatch_Point" ) : g_pVGuiLocalize->Find( "Tournament_StopWatch_Points" ) );

	wchar_t wszTime[256];
	wchar_t wszLabel[256];

	int iMinutes = pTimer->GetTimeRemaining() / 60;
	int iSeconds = ((int)pTimer->GetTimeRemaining()) % 60;

	if ( iMinutes > 0 )
	{
		_snwprintf( wszTime, sizeof( wszTime ), L"%d %s %d %s", iMinutes, iMinutes == 1 ? g_pVGuiLocalize->Find( "Tournament_WinConditionsMinute" ) : g_pVGuiLocalize->Find( "Tournament_WinConditionsMinutes" ), iSeconds, iSeconds == 1 ? g_pVGuiLocalize->Find( "Tournament_WinConditionsSecond" ) : g_pVGuiLocalize->Find( "Tournament_WinConditionsSeconds" ) );
	}
	else
	{
		_snwprintf( wszTime, sizeof( wszTime ), L"%d %s", iSeconds, iSeconds == 1 ? g_pVGuiLocalize->Find( "Tournament_WinConditionsSecond" ) : g_pVGuiLocalize->Find( "Tournament_WinConditionsSeconds" ) );
	}

	m_pStopWatchGoalText->SetText("");
	m_pStopWatchGoalText2->SetText("");
	m_pStopWatchGoal->SetDialogVariable( "objectivelabel", "" );	

	if ( pLocalPlayer->GetTeam() == pDefender )
	{
		g_pVGuiLocalize->ConstructString( wszLabel, sizeof( wszLabel ), g_pVGuiLocalize->Find( "Tournament_StopWatch_LabelDefender" ), 1, wszAttackersName );
		m_pStopWatchGoal->SetDialogVariable( "objectivelabel", wszLabel );	
	}
	
	//Attackers capped something last round case
	if ( iPoints > 0 )
	{
		g_pVGuiLocalize->ConstructString( wzHelp, sizeof( wzHelp ), g_pVGuiLocalize->Find( "Tournament_StopWatch_GoalTextPointsAndTime" ), 5, wszDefendersName, wszPoints, wszTime, wszAttackersName, wszPoints );

		PrepareStopWatchString( wzHelp, m_pStopWatchGoalText );

		if ( iPoints == ObjectiveResource()->GetNumControlPoints() )
		{
			m_pStopWatchGoalText2->SetVisible( false );
			m_pStopWatchGoalBGLarge->SetVisible( false );
			m_pStopWatchGoalBGSmall->SetVisible( true );
			m_pStopWatchGoalDivider->SetVisible( false );
		}
		else
		{
			m_pStopWatchGoalText2->SetVisible( true );
			m_pStopWatchGoalBGLarge->SetVisible( true );
			m_pStopWatchGoalBGSmall->SetVisible( false );
			m_pStopWatchGoalDivider->SetVisible( true );

			iPoints += 1;
			_snwprintf( wszPoints, sizeof( wszPoints ), L"%d %s", iPoints, iPoints == 1 ? g_pVGuiLocalize->Find( "Tournament_StopWatch_Point" ) : g_pVGuiLocalize->Find( "Tournament_StopWatch_Points" ) );
			g_pVGuiLocalize->ConstructString( wzHelp, sizeof( wzHelp ), g_pVGuiLocalize->Find( "Tournament_StopWatch_GoalTextPointsAndTime2" ), 4, wszAttackersName, wszDefendersName, wszAttackersName, wszPoints );

			PrepareStopWatchString( wzHelp, m_pStopWatchGoalText2 );
		}

		if ( pLocalPlayer->GetTeam() == pAttacker )
		{
			g_pVGuiLocalize->ConstructString( wszLabel, sizeof( wszLabel ), g_pVGuiLocalize->Find( "Tournament_StopWatch_TimeVictory" ), 1, wszDefendersName );
			m_pStopWatchGoal->SetDialogVariable( "objectivelabel", wszLabel );	
		}
	}
	else
	{
		m_pStopWatchGoalText2->SetVisible( false );
		m_pStopWatchGoalBGLarge->SetVisible( false );
		m_pStopWatchGoalBGSmall->SetVisible( true );
		m_pStopWatchGoalDivider->SetVisible( false );

		g_pVGuiLocalize->ConstructString( wzHelp, sizeof( wzHelp ), g_pVGuiLocalize->Find( "Tournament_StopWatch_GoalTextPoints" ), 4, wszDefendersName, wszAttackersName );

		PrepareStopWatchString( wzHelp, m_pStopWatchGoalText );

		if ( pLocalPlayer->GetTeam() == pAttacker )
		{
			g_pVGuiLocalize->ConstructString( wszLabel, sizeof( wszLabel ), g_pVGuiLocalize->Find( "Tournament_StopWatch_AttackerScore" ), 1, wszDefendersName );
			m_pStopWatchGoal->SetDialogVariable( "objectivelabel", wszLabel );	
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudTeamGoal::ShouldDraw( void )
{
	bool bCouldSee = ( TFGameRules() && TFGameRules()->ShouldShowTeamGoal() );
	
	bool bTournamentCouldSee = false;
	bool bTournamentAndStopWatch = false;
	
	if ( TFGameRules() && TFGameRules()->IsInTournamentMode() )
	{
		// turn off the old system
		bCouldSee = false;

		if ( TFGameRules()->IsInStopWatch() )
		{
			bTournamentAndStopWatch = true;

			if ( m_flHideAt < 0.0f )
				m_flHideAt = 0.0f;

			if ( TFGameRules()->State_Get() == GR_STATE_PREROUND || TFGameRules()->InSetup() )
			{
				bTournamentCouldSee = true;
			}
			else
			{
				return false;
			}

			if ( ObjectiveResource() && bTournamentAndStopWatch == true )
			{
				int iActiveTimer = ObjectiveResource()->GetStopWatchTimer();

				CTeamRoundTimer *pTimer = dynamic_cast< CTeamRoundTimer* >( ClientEntityList().GetEnt( iActiveTimer ) );

				if ( pTimer && pTimer->IsWatchingTimeStamps() == true )
					return false;
			}
		}
	}

	if ( m_flHideAt && m_flHideAt < gpGlobals->curtime )
	{
		if ( ( bCouldSee == false ) || ( bTournamentAndStopWatch == true && bTournamentCouldSee == false ) )
		{
			m_flHideAt = 0.0f;
			m_bShown = true;
		}

		return false;
	}

	if ( bCouldSee || bTournamentAndStopWatch )
	{
		C_TFPlayer *pPlayer = C_TFPlayer::GetLocalTFPlayer();
		if ( pPlayer && pPlayer->IsAlive() && pPlayer->GetTeamNumber() >= FIRST_GAME_TEAM )
		{
			const char *pszGoal = TFGameRules()->GetTeamGoalString( pPlayer->GetTeamNumber() );

			if ( CHudElement::ShouldDraw() )
			{
				if ( bTournamentAndStopWatch == true )
				{
					if ( m_bShown == true )
						return false;

					if ( !IsVisible() )
					{
						m_flHideAt = gpGlobals->curtime + 15.0;

						SetupGoalPanel( "nothing" );
					}

					SetupStopWatchLabel();
		
					CHudElement *pHudSwitch = GetHud().FindElement( "CHudTeamSwitch" );
					if ( pHudSwitch && pHudSwitch->ShouldDraw() )
						return false;
			
					return true;
				}
				else if ( pszGoal && pszGoal[0] )
				{
					if ( !IsVisible() )
					{
						// Once we've played a map 15 times, don't show team goals anymore.
						if ( UTIL_GetMapKeyCount( "viewed" ) > 15 )
						{
							m_flHideAt = -1;	// To prevent it rechecking until next level load
							return false;
						}

						SetupGoalPanel( pszGoal );

						// Show for 15 seconds
						m_flHideAt = gpGlobals->curtime + 15.0;
					}

					// Don't appear if the team switch alert is there
					CHudElement *pHudSwitch = GetHud().FindElement( "CHudTeamSwitch" );
					if ( pHudSwitch && pHudSwitch->ShouldDraw() )
						return false;

					return true;
				}
			}
		}
	}

	return false;
}

const char *pszTeamRoleIcons[NUM_TEAM_ROLES] =
{
	"../hud/hud_icon_capture",		// TEAM_ROLE_NONE = 0,
	"../hud/hud_icon_defend",		// TEAM_ROLE_DEFENDERS,
	"../hud/hud_icon_attack",		// TEAM_ROLE_ATTACKERS,
};

const char *pszTeamRoleSwitch[NUM_TEAM_ROLES] =
{
	" ",							// TEAM_ROLE_NONE = 0,
	"#TF_teamswitch_defenders",		// TEAM_ROLE_DEFENDERS,
	"#TF_teamswitch_attackers",		// TEAM_ROLE_ATTACKERS,
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudTeamGoal::SetupGoalPanel( const char *pszGoal )
{

	bool bTournamentAndStopWatch = ( TFGameRules() && TFGameRules()->IsInTournamentMode() );

	if ( bTournamentAndStopWatch == true )
	{
		m_pSwitchLabel->SetVisible( false );
		m_pGoalLabel->SetVisible( false );
		m_pGoalImage->SetVisible( false );
		m_pGoalBGImage->SetVisible( false );
		m_pStopWatchGoalArrow->SetVisible( false );

		return;
	}
	else
	{
		m_pStopWatchGoal->SetVisible( false );
		m_pStopWatchGoalArrow->SetVisible( false );
		m_pGoalLabel->SetVisible( true );
		m_pGoalImage->SetVisible( true );
		m_pGoalBGImage->SetVisible( true );
	}

	if ( m_pGoalLabel )
	{
		wchar_t *pszLocalizedGoal = g_pVGuiLocalize->Find( pszGoal );
		if ( pszLocalizedGoal )
		{
			m_pGoalLabel->SetText( pszLocalizedGoal );
		}
		else
		{
			m_pGoalLabel->SetText( pszGoal );
		}
	}

	if ( m_pSwitchLabel )
	{
		m_pSwitchLabel->SetVisible( false );
	}

	C_TFTeam *pLocalTeam = GetGlobalTFTeam( GetLocalPlayerTeam() );
	if ( pLocalTeam )
	{
		int iRole = pLocalTeam->GetRole();
		if ( iRole >= 0 && iRole < NUM_TEAM_ROLES )
		{
			m_pGoalImage->SetImage( pszTeamRoleIcons[iRole] );

			if ( m_pSwitchLabel )
			{
				if ( TFGameRules() && TFGameRules()->SwitchedTeamsThisRound() )
				{
					m_pSwitchLabel->SetText( g_pVGuiLocalize->Find( pszTeamRoleSwitch[iRole] ) );
					m_pSwitchLabel->SetVisible( true );
				}
			}
		}
	}

	if ( m_pGoalLabel && m_pSwitchLabel )
	{
		// If the switch label is invisible, move the goal label up to where it is.
		int iX, iY, iSwitchY, iIgnored;
		m_pGoalLabel->GetPos( iX, iY );
		m_pSwitchLabel->GetPos( iIgnored, iSwitchY );
		if ( m_pSwitchLabel->IsVisible() )
		{
			m_pGoalLabel->SetPos( iX, m_iGoalLabelOrgY );
		}
		else
		{
			m_pGoalLabel->SetPos( iX, iSwitchY );
		}
	}
}
