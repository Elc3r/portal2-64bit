//========= Copyright © 1996-2007, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//

#include "cbase.h"
#include "tf_hud_escort.h"
#include <vgui/IVGUI.h>
#include "tf_hud_freezepanel.h"
#include "hud_controlpointicons.h"
#include "teamplayroundbased_gamerules.h"
#include "c_team_train_watcher.h"
#include "IClientMode.h"

using namespace vgui;

#define TF_ESCORT_RECEDE_COUNTDOWN	20.0f

ConVar hud_escort_interp( "hud_escort_interp", "0.2" );
ConVar hud_escort_test_progress( "hud_escort_test_progress", "-1" );
ConVar hud_escort_test_speed( "hud_escort_test_speed", "-1" );

//========================================================================================================================
// Escort status indicator that floats above the train when you are interacting with it
//========================================================================================================================
CEscortStatusTeardrop::CEscortStatusTeardrop(Panel *parent) : vgui::EditablePanel( parent, "EscortTeardrop" )
{
	m_pBarText = new vgui::Label( this, "ProgressText", "" );
	m_pTeardrop = new CIconPanel( this, "Teardrop" );
	m_pBlocked = new CIconPanel( this, "Blocked" );
	m_pCapping = new ImagePanel( this, "Capping" );
	m_iOrgHeight = 0;
	m_iMidGroupIndex = -1;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEscortStatusTeardrop::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	//LoadControlSettings( "resource/UI/EscortStatusTeardrop.res" );		/*//ControlPointProgressBar.res" );*/

	m_iOrgHeight = GetTall();

	m_iMidGroupIndex = GetHud().LookupRenderGroupIndexByName( "mid" );


}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CEscortStatusTeardrop::IsVisible( void )
{
	if ( IsInFreezeCam() == true )
		return false;

	if ( m_iMidGroupIndex != -1 && GetHud().IsRenderGroupLockedFor( NULL, m_iMidGroupIndex ) )
		return false;

	return BaseClass::IsVisible();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEscortStatusTeardrop::SetupForPoint( int iCPIndex )
{
	if ( !ObjectiveResource() )
		return;

	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer )
		return;

	if ( iCPIndex == -1 )
	{
		SetVisible( false );
		return;
	}

	bool bInWinState = TeamplayRoundBasedRules() ? TeamplayRoundBasedRules()->RoundHasBeenWon() : false;

	if ( !bInWinState )	
	{
		SetVisible( true );

		int iCappingTeam = ObjectiveResource()->GetCappingTeam( iCPIndex );
		int iOwnerTeam = ObjectiveResource()->GetOwningTeam( iCPIndex );
		int iPlayerTeam = pPlayer->GetTeamNumber();
		bool bCapBlocked = ObjectiveResource()->CapIsBlocked( iCPIndex );

		if ( !bCapBlocked && iCappingTeam != TEAM_UNASSIGNED && iCappingTeam != iOwnerTeam && iCappingTeam == iPlayerTeam )
		{
			// it's not blocked and we're capping

			m_pBlocked->SetVisible( false );

			// replace this with a capping icon
			m_pCapping->SetVisible( true );

			m_pBarText->SetVisible( false );
		}
		else
		{
			// not capping 

			m_pCapping->SetVisible( false );

			m_pBlocked->SetVisible( true );
			UpdateBarText( iCPIndex );
		}

		InvalidateLayout();
	}
	else
	{
		SetVisible( false );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEscortStatusTeardrop::UpdateBarText( int iCPIndex )
{
	if ( !ObjectiveResource() )
		return;

	// If we're not escorting the train we don't show text
	if ( iCPIndex == -1 )
	{
		m_pBarText->SetVisible( false );
		return;
	}

	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();
	if ( !pPlayer || !m_pBarText )
		return;

	m_pBarText->SetVisible( true );
	
	int iCappingTeam = ObjectiveResource()->GetCappingTeam( iCPIndex );
	int iPlayerTeam = pPlayer->GetTeamNumber();

	if ( !TeamplayGameRules()->PointsMayBeCaptured() )
	{
		m_pBarText->SetText( "#Team_Capture_NotNow" );
		return;
	}

	// Player is blocking an enemy capture
	if ( iCappingTeam != TEAM_UNASSIGNED && iCappingTeam != iPlayerTeam )
	{
		if ( ObjectiveResource()->IsCPBlocked( iCPIndex ) )
		{
			m_pBarText->SetText( "#Team_Blocking_Capture" );
			return;
		}
	}

	// player is standing on an already owned cap
	if ( ObjectiveResource()->GetOwningTeam( iCPIndex ) == iPlayerTeam )
	{
		m_pBarText->SetText( "#Team_Capture_OwnPoint" );
		return;
	}

	// disguised spies etc can't cap or block
	char szReason[256];
	if ( !TeamplayGameRules()->PlayerMayCapturePoint( pPlayer, iCPIndex, szReason, sizeof(szReason) ) )
	{
		m_pBarText->SetText( szReason );
		return;
	}

	// we can't capture because it's blocked
	if ( iCappingTeam == iPlayerTeam )
	{
		m_pBarText->SetText( "#Team_Capture_Blocked" );
		return;
	}

	m_pBarText->SetText( "" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CTFHudEscort::CTFHudEscort( Panel *parent, const char *name ) : EditablePanel( parent, name ), m_flProgressHistory("CTFHudEscort::m_flProgressHistory")
{
	m_flProgress = 0.0f;
	m_flProgressHistory.Setup( &m_flProgress, 0 );

	ListenForGameEvent( "escort_speed" );
	ListenForGameEvent( "escort_progress" );
	ListenForGameEvent( "escort_recede" );
	ListenForGameEvent( "controlpoint_initialized" );
	ListenForGameEvent( "controlpoint_updateimages" );
	ListenForGameEvent( "controlpoint_updatecapping" );
	ListenForGameEvent( "controlpoint_starttouch" );
	ListenForGameEvent( "controlpoint_endtouch" );

	m_pEscortItemPanel = new EditablePanel( this, "EscortItemPanel" );

	Assert( m_pEscortItemPanel );

	m_pSpeedBackwards = new ImagePanel( m_pEscortItemPanel, "Speed_Backwards" );
	m_pCapPlayerImage = new ImagePanel( m_pEscortItemPanel, "CapPlayerImage" );
	m_pCapNumPlayers = new CTFLabel( m_pEscortItemPanel, "CapNumPlayers", "" );

	m_pBlocked = new ImagePanel( m_pEscortItemPanel, "Blocked" );

	m_pCPTemplate = new ImagePanel( this, "SimpleControlPointTemplate" );

	// store the background bar so we can use its dimensions for CP placement
	m_pLevelBar = new ImagePanel( this, "LevelBar" );

	m_pStatus = new CEscortStatusTeardrop( m_pEscortItemPanel );

	m_pHilightSwoop = new CControlPointIconSwoop( this, "EscortHilightSwoop" );
	m_pHilightSwoop->SetParent( GetClientMode()->GetViewport() );
	m_pHilightSwoop->SetZPos( 10 );
	m_pHilightSwoop->SetShouldScaleImage( true );

	m_iCurrentCP = -1;

	m_flRecedeTime = 0;

	vgui::ivgui()->AddTickSignal( GetVPanel() );
}

CTFHudEscort::~CTFHudEscort()
{
	if ( m_pHilightSwoop )
	{
		m_pHilightSwoop->MarkForDeletion();
		m_pHilightSwoop = NULL;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Hide when we take a freeze cam shot
//-----------------------------------------------------------------------------
bool CTFHudEscort::IsVisible( void )
{
	if( IsTakingAFreezecamScreenshot() )
		return false;

	if ( IsInFreezeCam() )
		return false;

	if ( !m_bHaveValidPointPositions )
		return false;

	return BaseClass::IsVisible();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTFHudEscort::ApplySchemeSettings( IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	// load control settings...
	LoadControlSettings( "resource/UI/ObjectiveStatusEscort.res" );

	UpdateCPImages();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTFHudEscort::Reset()
{
	m_iCurrentCP = -1;
}

//-----------------------------------------------------------------------------
// Purpose: Update the escort image position
//-----------------------------------------------------------------------------
void CTFHudEscort::OnTick()
{
	// The escort item position approaches its actual pos
	int x, y, w, h;
	m_pEscortItemPanel->GetBounds( x, y, w, h );

	m_flProgressHistory.Interpolate( gpGlobals->curtime, hud_escort_interp.GetFloat() );

	float flProgress = m_flProgress;

	if ( hud_escort_test_progress.GetFloat() >= 0 )
	{
		flProgress = hud_escort_test_progress.GetFloat();
	}

	int iBarX, iBarY, iBarW, iBarH;
	m_pLevelBar->GetBounds( iBarX, iBarY, iBarW, iBarH );	

	int newX = iBarX + (int)( (float)(iBarW) * m_flProgress );

	int iSwoopX = newX - XRES(12);

	newX -= ( w / 2 );

	m_pEscortItemPanel->SetPos( newX, y );

	if ( m_bShowSwoop )
	{
		C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();

		// Tell the cap highlight image to fire up if it's our point being capped
		if ( m_pHilightSwoop && pPlayer && pPlayer->GetTeamNumber() > LAST_SHARED_TEAM )
		{
			if ( IsVisible() )
			{
				int parentX, parentY;
				GetPos( parentX, parentY );

				m_pHilightSwoop->SetPos( parentX + iSwoopX, parentY + iBarY - YRES(136) );
				m_pHilightSwoop->SetSize( XRES(24), YRES(100) );
				m_pHilightSwoop->SetVisible( true );
				m_pHilightSwoop->StartSwoop();
			}
		}

		m_bShowSwoop = false;
	}

	char value[64];

	// 5 second countdown to receding
	float flSecondsToRecede = MAX( 0, ( m_flRecedeTime <= 0 ) ? 0 : m_flRecedeTime - gpGlobals->curtime );
	if ( flSecondsToRecede > 0.0f && flSecondsToRecede <= TF_ESCORT_RECEDE_COUNTDOWN )
	{
		int iDisplaySeconds = (int)( flSecondsToRecede ) + 1;
		m_pEscortItemPanel->SetDialogVariable( "recede", VarArgs( "%d", iDisplaySeconds ) );
	}
	else
	{
		m_pEscortItemPanel->SetDialogVariable( "recede", "" );
	}

	// Debug string
	Q_snprintf( value, sizeof(value), "speed: %d  progress: %.3f recede %.1f\n", m_iSpeedLevel, flProgress, flSecondsToRecede );
	SetDialogVariable( "progress", value );
}


//-----------------------------------------------------------------------------
// Purpose: Receive messages about changes in state
//-----------------------------------------------------------------------------
void CTFHudEscort::FireGameEvent( IGameEvent *event )
{	
	int nSlot = vgui::ipanel()->GetMessageContextId( GetVPanel() );
	if ( nSlot != event->GetInt( "splitscreenplayer" ) )
		return;

	ACTIVE_SPLITSCREEN_PLAYER_GUARD( nSlot );

	const char *eventName = event->GetName();
	C_BasePlayer *pPlayer = C_BasePlayer::GetLocalPlayer();

	if ( !ObjectiveResource() )
		return;

	if ( FStrEq( eventName, "escort_progress" ) )
	{
		m_flProgress = event->GetFloat( "progress" );

		// so we don't interp back to the start position on reset
		if ( event->GetBool( "reset" ) )
		{
			m_flProgressHistory.ClearHistory();
		}

		m_flProgressHistory.NoteChanged( gpGlobals->curtime, gpGlobals->curtime, false );
	}
	else if ( FStrEq( eventName, "escort_speed" ) )
	{
		int iSpeedLevel = event->GetInt( "speed" );
		int nPlayers = event->GetInt( "players" );

		m_pSpeedBackwards->SetVisible( iSpeedLevel < 0 );

		bool bShowPlayers = ( iSpeedLevel > 0 ) && ( nPlayers > 0 );
		m_pCapPlayerImage->SetVisible( bShowPlayers );
		m_pCapNumPlayers->SetVisible( bShowPlayers );
		m_pEscortItemPanel->SetDialogVariable( "numcappers", nPlayers );

		m_pEscortItemPanel->InvalidateLayout();

		if ( iSpeedLevel > 0 && m_iSpeedLevel == 0 )
		{
			m_bShowSwoop = true;
		}

		m_iSpeedLevel = iSpeedLevel;
	}
	if ( FStrEq( eventName, "escort_recede" ) )
	{
		m_flRecedeTime = event->GetFloat( "recedetime" );
	}
	else if ( FStrEq( eventName, "controlpoint_initialized" ) )
	{
		UpdateCPImages();
	}
	else if ( FStrEq( eventName, "controlpoint_updateimages" ) )
	{
		// Update the images of our control point icons
		int iIndex = event->GetInt( "index" );

		bool bIsAnyCapBlocked = false;

		// Only invalidate the specified cap point
		// unless iIndex is -1, then do them all
		for (int i = 0; i < m_Icons.Count(); i++)
		{
			if ( iIndex != -1 && m_Icons[i]->GetCapIndex() != iIndex )
				continue;

			m_Icons[i]->UpdateImage();

			if ( ObjectiveResource()->CapIsBlocked( i ) )
			{
				bIsAnyCapBlocked = true;
			}
		}

		// update our teardrop status
		UpdateStatusTeardropFor( m_iCurrentCP );

		// Assume that there is only one cap area linked to the escort item
		m_pBlocked->SetVisible( bIsAnyCapBlocked );
	}
	else if ( FStrEq( "controlpoint_updatecapping", eventName ) )
	{
		// Update the capping status of our control point icons
		int iIndex = event->GetInt( "index" );		
		UpdateStatusTeardropFor( iIndex );
		return;
	}
	else if ( FStrEq( "controlpoint_starttouch", eventName ) )
	{
		int iPlayer = event->GetInt( "player" );
		if ( pPlayer && iPlayer == pPlayer->entindex() )
		{
			m_iCurrentCP = event->GetInt( "area" );
			UpdateStatusTeardropFor( m_iCurrentCP );
		}
	}
	else if ( FStrEq( "controlpoint_endtouch", eventName ) )
	{
		int iPlayer = event->GetInt( "player" );
		if ( pPlayer && iPlayer == pPlayer->entindex() )
		{
			m_iCurrentCP = -1;
			UpdateStatusTeardropFor( m_iCurrentCP );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTFHudEscort::UpdateStatusTeardropFor( int iIndex )
{
	if ( !ObjectiveResource() )
		return;

	if ( iIndex == -1 )
	{
		iIndex = m_iCurrentCP;
	}

	// Ignore requests to display progress bars for points we're not standing on
	if ( ( m_iCurrentCP != iIndex ) )
		return;

	if ( iIndex >= ObjectiveResource()->GetNumControlPoints() )
	{
		iIndex = -1;
	}

	if ( m_pStatus )
	{
		m_pStatus->SetupForPoint( iIndex );
	}
}

void CTFHudEscort::UpdateCPImages( void )
{
	if ( !ObjectiveResource() )
		return;

	// delete any existing control points
	int i;
	for (i = 0; i < m_Icons.Count(); i++)
	{
		m_Icons[i]->MarkForDeletion();
	}
	m_Icons.RemoveAll();

	Assert( m_pCPTemplate );

	// dummy pos
	int x, y, w, h;
	m_pCPTemplate->GetBounds( x, y, w, h );

	//bool bSetHome = false;

	int iValidPointPos = 0;		// hax, how many points are not at 0.0f

	// Create an icon for each visible control point in this miniround
	int iPoints = ObjectiveResource()->GetNumControlPoints();
	for ( int i = 0; i < iPoints; i++ )
	{
		if ( ObjectiveResource()->IsInMiniRound(i) && ObjectiveResource()->IsCPVisible(i) )
		{
			CSimpleControlPoint *pIcon = new CSimpleControlPoint( this, "SimpleControlPointTemplate", i );
			pIcon->SetName( VarArgs("cp_%d", i ) );

			m_Icons.AddToTail( vgui::SETUP_PANEL(pIcon) );

			float flDist = ObjectiveResource()->GetPathDistance(i);

			int iBarX, iBarY, iBarW, iBarH;
			m_pLevelBar->GetBounds( iBarX, iBarY, iBarW, iBarH );	

			int newX = iBarX + (int)( (float)iBarW * flDist );

			newX -= ( w / 2 );

			pIcon->SetBounds( newX, y, w, h );
			pIcon->SetZPos( 2 );
			pIcon->InvalidateLayout();

			if ( flDist > 0 )
			{
				iValidPointPos++;
			}

			/*
			if ( !bSetHome )
			{
				pIcon->SetAsHome();
				bSetHome = true;
			}
			*/

			pIcon->UpdateImage();
		}
		
	}

	// we don't want to draw if we havent got good point positions yet
	m_bHaveValidPointPositions = ( iValidPointPos > 0 );	
}