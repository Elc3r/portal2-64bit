#include "cbase.h"
#include "controller_focus.h"
#include <vgui/IInput.h>
#include "MissionGridPanel.h"
#include "location_details_panel.h"
#include "location_group_details_panel.h"
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/Label.h>
#include "MapGenerationProgressBar.h"
#include "BriefingPropertySheet.h"
#include "FadeInPanel.h"
#include "clientmode_asw.h"
#include "vgui\BriefingImagePanel.h"
#include "ImageButton.h"
#include "asw_persistent_marines.h"
#include "asw_loading_panel.h"
#include "steam_connection_warning_panel.h"
#include "asw_gamerules.h"
#include "c_asw_game_resource.h"
#include "c_asw_player.h"
#include "missionchooser/iasw_random_missions.h"
#include "vprof.h"
#include "asw_shareddefs.h"
#include "c_asw_marine_resource.h"
#include "loot_stats_panel.h"
#include "SelectedMarineListPanel.h"
#include <vgui/ILocalize.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


ConVar asw_multicursors_debug("asw_multicursors_debug", "0", FCVAR_NONE );


MissionGridPanel *g_pMissionGridPanel = NULL;

MissionGridPanel::MissionGridPanel( Panel *parent, const char *name ) : BaseClass( parent, name )
{
	VPROF("MissionGridPanel ctor");

	// NOTE: this assumes that we only show the mission grid when the mission is successfully complete
	if ( ASWGameRules() && ASWGameRules()->GetMissionSuccess() )
	{
		SetCurrentMissionComplete();
	}

	m_iSelectedLocationID = -1;
	m_iHighlightedLocationID = -1;
	m_pGridBackgroundPanel = new vgui::ImagePanel( this, "GridBackground" );
	m_pGridBackgroundPanel->SetShouldScaleImage( true );
	m_pGridBackgroundPanel->SetImage( "briefing/map.vmt" );

	m_pLinesPanel = new MissionGridLocationLinesPanel( this, "MissionGridLocationLinesPanel" );

	m_pDetailsPanel = new LocationDetailsPanel( this, "LocationDetailsPanel" );
	m_pDetailsPanel->SetLocation( NULL );
	m_pLocationTooltipPanel = new LocationDetailsTooltipPanel( this, "LocationTooltipPanel" );
	m_pLocationTooltipPanel->SetLocation( NULL );
	m_pDetailsBlockerPanel = new vgui::Panel( this, "DetailsBlockerPanel" ); 
	m_pDetailsBlockerPanel->SetMouseInputEnabled( true );
	m_pGroupDetailsPanel = new LocationGroupDetailsPanel( this, "LocationGroupDetailsPanel" );
	m_pGroupDetailsPanel->SetGroup( NULL );
	m_pMapGenerationProgressBar = new MapGenerationProgressBar( this, "MapGenerationProgressBar" );	

	m_pSelectedMarineListPanel = new SelectedMarineListPanel( this, "SelectedMarineList" );

	m_pTitleBlur = new vgui::Label( this, "CampaignTitleBlur", "#asw_select_mission" );
	m_pTitleBlur->SetMouseInputEnabled( false );
	m_pTitle = new vgui::Label( this, "CampaignTitle", "#asw_select_mission" );
	m_pTitle->SetMouseInputEnabled( false );

	m_pPrevButton = new vgui::Button( this, "PrevButton", "#asw_stats_tab", this, "StatsTab" );
	bShowPrevButton = false;

	InitElements<vgui::ImagePanel>( this, "CursorPos1", m_pCursorPos, 4 );

	CreateGridPanels();

	g_pMissionGridPanel = this;
}

MissionGridPanel::~MissionGridPanel()
{
	g_pMissionGridPanel = NULL;
}

void MissionGridPanel::ShowPrevButton( bool bShow )
{
	bShowPrevButton = bShow;
	m_pPrevButton->SetVisible( bShowPrevButton );
}

void MissionGridPanel::SetCurrentMissionComplete()
{
	if ( !missionchooser || !missionchooser->LocationGrid() )
		return;

	// get the index of the current mission based on the map name
	char mapName[255];
	Q_FileBase( engine->GetLevelName(), mapName, sizeof(mapName) );	
	if ( Q_strnicmp( mapName, "gridrandom", 10 ) )
		return;

	const char* pCoordStart = mapName + 10;
	if ( *pCoordStart == 0 )
		return;

	int mission_id = atoi( pCoordStart );

	ASWPersistentMarines()->SetLocationComplete( mission_id );
	missionchooser->LocationGrid()->SetLocationComplete( mission_id );
}

void MissionGridPanel::PerformLayout()
{
	//int padding = ScreenWidth() * 0.05f;
	//SetSize(ScreenWidth() - padding * 2, ScreenHeight() * 0.9f - padding);
	//SetPos(padding, ScreenHeight() * 0.1f);
	SetBounds( 0, 0, ScreenWidth(), ScreenHeight() );

	// background image should fill the screen vertically and be at 16:10 ratio (so the sides get chopped off in 4:3)
	int h = ScreenHeight();
	int w = h * 1.6f;
	m_pGridBackgroundPanel->SetBounds( ScreenWidth() * 0.5f - w * 0.5f, 0, w, h );

	m_pMapGenerationProgressBar->SetPos( ScreenWidth() * 0.075f, ScreenHeight() * 0.7f );

	m_pPrevButton->SetVisible( bShowPrevButton );
	m_pDetailsBlockerPanel->SetVisible( false );
}

void MissionGridPanel::OnCursorOverLocationPanel( MissionGridLocationPanel *pLocationPanel )
{
	if ( !missionchooser || !missionchooser->LocationGrid() )
		return;

	if ( !CControllerFocus::IsPanelReallyVisible( pLocationPanel ) )
		return;
	
	if ( m_iHighlightedLocationID == pLocationPanel->m_iLocationID )
		return;

	if ( ASWPersistentMarines()->IsLocationLocked( pLocationPanel->m_iLocationID ) )
		return;

	if ( m_iSelectedLocationID != -1 )
	{
		m_pLocationTooltipPanel->SetVisible( false );
		return;
	}

	m_iHighlightedLocationID = pLocationPanel->m_iLocationID;
	IASW_Location *pLoc = missionchooser->LocationGrid()->GetLocationByID( m_iHighlightedLocationID );
	if ( pLoc )
	{
		m_pLocationTooltipPanel->SetLocation( pLoc );
		m_pLocationTooltipPanel->SetVisible( true );
		m_pLocationTooltipPanel->InvalidateLayout(true);
		int tw, th;
		m_pLocationTooltipPanel->GetSize( tw, th );

		int iOptionalY = 0;
		if ( pLoc->IsMissionOptional() )
			iOptionalY = YRES(4);

		int x, y, w, h;
		pLocationPanel->GetBounds( x, y, w, h );
		x += w + YRES( 14 );
		//int x = (YRES(pLoc->GetXPos()) + YRES(14)) + YRES( 14 );//- w/2;//- YRES(16)
		//int y = YRES(pLoc->GetYPos()) - YRES(18) + iOptionalY;
		if ( y + th > ScreenHeight() )
		{
			y = ScreenHeight() - th;
		}
		m_pLocationTooltipPanel->SetPos( x, y );
	}

}

void MissionGridPanel::OnCursorLeftLocationPanel( MissionGridLocationPanel *pLocationPanel )
{
	m_iHighlightedLocationID = -1;
	m_pLocationTooltipPanel->SetVisible( false );
}

void MissionGridPanel::ApplySchemeSettings(vgui::IScheme *scheme)
{
	BaseClass::ApplySchemeSettings(scheme);

	LoadControlSettings( "resource/UI/MissionGridPanel.res" );

	m_pGridBackgroundPanel->SetPaintBackgroundEnabled( true );
	m_pGridBackgroundPanel->SetPaintBackgroundType( 0 );
	m_pGridBackgroundPanel->SetBgColor( Color( 0, 0, 0, 255 ) );
}

void MissionGridPanel::CreateGridPanels()
{
	if ( !missionchooser || !missionchooser->LocationGrid() )
		return;

	int iCount = 0;
	for ( int i = 0; i < missionchooser->LocationGrid()->GetNumGroups(); i++ )
	{
		IASW_Location_Group *pGroup = missionchooser->LocationGrid()->GetGroup( i );
		if ( !pGroup )
			continue;

		for ( int k = 0; k < pGroup->GetNumLocations(); k++ )
		{
			if ( m_GridPanels.Count() <= iCount )
			{
				MissionGridLocationPanel *pPanel = new MissionGridLocationPanel( this, "GridLocation" );
				pPanel->SetZPos( 2 );
				m_GridPanels.AddToTail( pPanel );
				LocationBackgroundPanel *pBGPanel = new LocationBackgroundPanel( this, "LocationBackground" );
				pBGPanel->SetZPos( 3 );
				pBGPanel->SetMouseInputEnabled( false );
				m_LocationBackgroundPanels.AddToTail( pBGPanel );
				
			}
			m_GridPanels[iCount]->SetLocationID( pGroup->GetLocation( k )->GetID() );
			m_LocationBackgroundPanels[iCount]->SetLocationID( pGroup->GetLocation( k )->GetID() );
			iCount++;
		}
	}

	m_pLocationTooltipPanel->SetZPos( 4 );
}

void MissionGridPanel::SelectLocation( int iLocationID )
{
	if ( m_iSelectedLocationID == iLocationID )
		return;

	m_iSelectedLocationID = iLocationID;
	
	if ( !missionchooser || !missionchooser->LocationGrid() )
		return;
	IASW_Location *pLoc = missionchooser->LocationGrid()->GetLocationByID( m_iSelectedLocationID );
	m_pDetailsPanel->SetLocation( pLoc );
	m_pGroupDetailsPanel->SetGroup( pLoc ? pLoc->GetGroup() : NULL );
	m_pDetailsBlockerPanel->SetVisible( iLocationID >= 0 && pLoc && pLoc->GetMissionSettings() && pLoc->GetMissionDefinition() );

	// If he's the leader, show this to the other players
	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if ( !pGameResource )
		return;

	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();

	if ( pPlayer == pGameResource->GetLeader() )
	{
		// He's the leader!
		engine->ClientCmd( VarArgs( "cl_location_id %i", m_iSelectedLocationID ) );
	}
}

void MissionGridPanel::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "LaunchMission" ) )
	{
		if ( m_iSelectedLocationID == -1 )
			return;

		if ( ASWPersistentMarines()->IsLocationLocked( m_iSelectedLocationID ) )
			return;

		int nLastGridLocationID = -1;

		IASW_Random_Missions *pRandomMissions = missionchooser ? missionchooser->RandomMissions() : NULL;
		if ( pRandomMissions )
		{
			KeyValues *pGenerationOptions = pRandomMissions->GetGenerationOptions();
			if ( pGenerationOptions )
			{
				nLastGridLocationID = pGenerationOptions->GetInt( "GridLocationID", -1 );
			}
		}

		if ( m_iSelectedLocationID == nLastGridLocationID )
		{
			// This is the last mission we generated, so we're just going to restart it
			C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
			if ( player )
			{
				player->RequestMissionRestart();
				return;
			}
		}

		if ( missionchooser && missionchooser->LocationGrid() )
		{
			IASW_Location *pLoc = missionchooser->LocationGrid()->GetLocationByID( m_iSelectedLocationID );
			if ( pLoc && GASWLoadingPanel() )
			{
				GASWLoadingPanel()->SetGenerationOptions( pLoc->GetMissionSettings()->MakeCopy() );
			}
		}
		
		// send server a command to launch this mission
		engine->ServerCmd( VarArgs( "cl_gridmission %d", m_iSelectedLocationID ) );
		return;
	}
	else if ( !Q_stricmp( command, "CancelLocationDetailsPanel" ) )
	{
		m_pDetailsPanel->SetVisible( false );
		m_pDetailsBlockerPanel->SetVisible( false );

		C_ASW_Game_Resource *pGameResource = ASWGameResource();
		if ( !pGameResource )
			return;

		C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();

		if ( pPlayer == pGameResource->GetLeader() )
		{
			// Only leaders can cancel
			SelectLocation( -1 );
		}
	}
	else if ( !Q_stricmp( command, "StatsTab" ) )
	{
		BriefingPropertySheet *pParent = dynamic_cast<BriefingPropertySheet*>( GetParent() );
		if ( pParent )
		{
			pParent->SetActivePage( pParent->GetPage( pParent->FindPage( this ) - 1 ) );
		}
	}

	BaseClass::OnCommand( command );
}

void MissionGridPanel::OnThink()
{
	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if ( pGameResource )
	{
		int nCursor = 0;

		int iLeaderIndex = ASWGameResource() ? ASWGameResource()->GetLeaderEntIndex() : -1;
		C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
		bool bLeader = ( pPlayer && (pPlayer->entindex() == iLeaderIndex ) );

		if ( bLeader )
		{
			m_pTitle->SetText( "#asw_select_mission" );
			m_pTitleBlur->SetText( "#asw_select_mission" );
		}
		else
		{
			CASW_Player *pLeader = ASWGameResource()->GetLeader();
			if ( pLeader )
			{
				wchar_t string1[256];
				wchar_t wLeaderName[64];
				const char *szName = pLeader->GetPlayerName();
				if ( szName )
				{
					g_pVGuiLocalize->ConvertANSIToUnicode( szName, wLeaderName, sizeof(wLeaderName) );
					g_pVGuiLocalize->ConstructString( string1, sizeof(string1), g_pVGuiLocalize->Find( "#asw_waiting_select_mission" ), 1, wLeaderName );
					m_pTitle->SetText( string1 );
					m_pTitleBlur->SetText( string1 );
				}
			}
		}
		

		for ( int i = 0; i < ASWGameResource()->GetNumMarineResources() && nCursor < 4; ++i )
		{
			CASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource( i );
			if ( !pMR )
				continue;

			C_ASW_Player *pPlayer = pMR->GetCommander();
			if ( !pPlayer )
				continue;

			vgui::ImagePanel *pCursor = m_pCursorPos[ nCursor ];

			if ( pPlayer == C_BasePlayer::GetLocalPlayer() &&  !asw_multicursors_debug.GetBool() )
			{
				pCursor->SetAlpha( 0 );
			}
			else
			{
				// Show crosshair for remote player
				if ( pPlayer == pGameResource->GetLeader() )
				{
					pCursor->SetAlpha( 200 );
					pCursor->SetSize( 64, 64 );
				}
				else
				{
					pCursor->SetAlpha( 100 );
					pCursor->SetSize( 40, 40 );
				}

				int nX, nY;
				pCursor->GetPos( nX, nY );

				int nDesiredX = ( ScreenWidth() / 2 ) + ( pPlayer->m_fCursorPosX * ScreenHeight() );
				int nDesiredY = ( ScreenHeight() / 2 ) + ( pPlayer->m_fCursorPosY * ScreenHeight() );

				int nNewX = nX;
				if ( nX < nDesiredX )
				{
					nNewX = Approach( nDesiredX, nX, gpGlobals->frametime * 600.0f );

					if ( nNewX == nX )
					{
						nNewX++;
					}
				}
				else if ( nX > nDesiredX )
				{
					nNewX = Approach( nDesiredX, nX, gpGlobals->frametime * 600.0f );

					if ( nNewX == nX )
					{
						nNewX--;
					}
				}

				int nNewY = nY;
				if ( nY < nDesiredY )
				{
					nNewY = Approach( nDesiredY, nY, gpGlobals->frametime * 600.0f );

					if ( nNewY == nY )
					{
						nNewY++;
					}
				}
				else if ( nY > nDesiredY )
				{
					nNewY = Approach( nDesiredY, nY, gpGlobals->frametime * 600.0f );

					if ( nNewY == nY )
					{
						nNewY--;
					}
				}

				pCursor->SetPos( nNewX, nNewY );

				if ( asw_multicursors_debug.GetBool() )
				{
					DevMsg( "Cursor %i: %i, %i\n", nCursor, nNewX, nNewY );
				}
			}

			++nCursor;
		}
	}
}

// ====================================================================================================
MissionGridLocationLinesPanel::MissionGridLocationLinesPanel( Panel *parent, const char *name ) : BaseClass( parent, name )
{
}

MissionGridLocationLinesPanel::~MissionGridLocationLinesPanel()
{
}

void MissionGridLocationLinesPanel::PerformLayout()
{
	int w, h;
	GetParent()->GetSize( w, h );
	SetSize( w, h );
}

void MissionGridLocationLinesPanel::ApplySchemeSettings(vgui::IScheme *scheme)
{
	BaseClass::ApplySchemeSettings(scheme);
}

void MissionGridLocationLinesPanel::Paint()
{
	DrawLineToParent();
}

void MissionGridLocationLinesPanel::DrawLineToParent()
{
	if ( !missionchooser || !missionchooser->LocationGrid() )
		return;

	for ( int i = 0; i < missionchooser->LocationGrid()->GetNumGroups(); i++ )
	{
		IASW_Location_Group *pGroup = missionchooser->LocationGrid()->GetGroup( i );
		if ( !pGroup )
			continue;

		for ( int k = 0; k < pGroup->GetNumLocations(); k++ )
		{
			//pGroup->GetLocation( k )->GetID()
			IASW_Location *pLocation = missionchooser->LocationGrid()->GetLocationByID( pGroup->GetLocation( k )->GetID() );
			if ( !pLocation || pLocation->IsMissionOptional() || ASWPersistentMarines()->IsLocationLocked( pGroup->GetLocation( k )->GetID() ) )
				continue;

			int iParentID = pGroup->GetHighestUnlockMissionID();
			if ( iParentID <= 0 )
				continue;

			IASW_Location *pParentLoc = missionchooser->LocationGrid()->GetLocationByID( iParentID );
			if ( !pParentLoc )
				continue;

			int iBufferX = YRES(14);
			int iBufferY = YRES(26);
			// draw the line!
			int x1 = YRES( pLocation->GetXPos() ) + iBufferX;
			int y1 = YRES( pLocation->GetYPos() ) + iBufferY;
			int x2 = YRES( pParentLoc->GetXPos() ) + iBufferX;
			int y2 = YRES( pParentLoc->GetYPos() ) + iBufferY;

			vgui::surface()->DrawSetColor( Color( 255, 255, 255, 255 ) );
			vgui::surface()->DrawLine( x1, y1, x2, y2 );
		}
	}
}

// ====================================================================================================


MissionGridLocationPanel::MissionGridLocationPanel( Panel *parent, const char *name ) : BaseClass( parent, name )
{
	m_pMissionGridPanel = dynamic_cast<MissionGridPanel*>( parent );
	m_iLocationID = -1;
	m_bCursorOverPanel = false;
	m_pHexImage = new vgui::ImagePanel( this, "HexImage" );
	m_pStoreMarker = new vgui::Label( this, "StoreMarker", "$" ); // TODO: Localize
	m_pStoreMarker->SetVisible( false );
	m_bCursorEntered = false;
}

MissionGridLocationPanel::~MissionGridLocationPanel()
{
}

void MissionGridLocationPanel::OnThink()
{
	UpdateHexColor();

	if ( IsCursorOverHex() && m_pMissionGridPanel && IsVisible() )
	{
		m_pMissionGridPanel->OnCursorOverLocationPanel( this );
		m_bCursorOverPanel = true;
	}
	else if ( m_bCursorOverPanel )
	{
		m_pMissionGridPanel->OnCursorLeftLocationPanel( this );
		m_bCursorOverPanel = false;
	}
}

void MissionGridLocationPanel::OnCursorEntered()
{
	BaseClass::OnCursorEntered();

	m_bCursorEntered = true;
}

void MissionGridLocationPanel::OnCursorExited()
{
	BaseClass::OnCursorExited();

	m_bCursorEntered = false;
}

void MissionGridLocationPanel::OnMouseReleased( vgui::MouseCode code )
{
	if ( !IsCursorOverHex() || !m_pMissionGridPanel )
		return;

	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if ( !pGameResource )
		return;

	C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();

	if ( pPlayer != pGameResource->GetLeader() )
	{
		// Non leaders can't picke!
		return;
	}

	m_pMissionGridPanel->SelectLocation( m_iLocationID );	
}

bool MissionGridLocationPanel::IsCursorOverHex()
{
	if ( !m_bCursorEntered )
		return false;

	// TODO: a more accurate 'within hex' detection
	int current_posx, current_posy;
	vgui::input()->GetCursorPos( current_posx, current_posy );
	ScreenToLocal( current_posx, current_posy );
	// this is a hacky way to constraining the "click" location to match the current art, if we change the art, we should change the bounds
	if ( current_posx > GetWide() * 0.75f || current_posy > GetTall() * 0.85f )
		return false;

	return true;
}

void MissionGridLocationPanel::UpdateHexColor()
{
	if ( !missionchooser || !missionchooser->LocationGrid() )
		return;

	IASW_Location *pLocation = missionchooser->LocationGrid()->GetLocationByID( m_iLocationID );
	if ( !pLocation )
	{
		m_pHexImage->SetDrawColor( Color( 0, 0, 0, 0 ) );
		return;
	}

	bool bAnySelected = ( m_pMissionGridPanel && m_pMissionGridPanel->GetSelectedLocationID() >= 0 );
	bool bThisSelected = ( m_pMissionGridPanel && m_pMissionGridPanel->GetSelectedLocationID() == m_iLocationID );

	if ( ASWPersistentMarines()->IsLocationLocked( pLocation->GetID() ) )
	{
		m_pHexImage->SetVisible( false );
		return;
		//m_pHexImage->SetDrawColor( Color( 150, 160, 180, 240 ) );
		//m_pHexImage->SetImage( "briefing/map_icon_locked.vmt" );
	}

	int iAlpha = m_pHexImage->GetAlpha();
	if ( IsCursorOverHex() && !bAnySelected )
	{
		m_pHexImage->SetDrawColor( Color( 255, 255, 255, MIN( iAlpha+25, 255 ) ) );
	}
	else if ( bThisSelected )
	{
		m_pHexImage->SetDrawColor( Color( 255, 255, 0, 255 ) );
	}
	else if ( ASWPersistentMarines()->IsLocationComplete( pLocation->GetID() ) )
	{
		m_pHexImage->SetDrawColor( Color( 200, 200, 200, 190 ) );
		m_pHexImage->SetImage( "briefing/map_icon_completed.vmt" );
	}
	else
	{
		/*
		int iMarineLevel = ASWPersistentMarines()->GetCurrentPersistentMarine()->GetLevel();
		int iGridLevel = pLocation->GetDifficulty();
		int iDifficulty = (iGridLevel - iMarineLevel) + 3;
		Color color = Color( 0, 0, 192, 235 );
		if ( iDifficulty <= 1 )
			color = Color( 0, 90, 0, 235 );
		else if ( iDifficulty == 2 )
			color = Color( 80, 120, 0, 235 );
		else if ( iDifficulty == 3 )
			color = Color( 220, 220, 0, 235 );
		else if ( iDifficulty == 4 )
			color = Color( 180, 120, 0, 235 );
		else if ( iDifficulty >= 5 )
			color = Color( 180, 0, 0, 235 );

		m_pHexImage->SetDrawColor( color );
		*/
		int iMarineLevel = ASWPersistentMarines()->GetCurrentPersistentMarine()->GetLevel();
		int iGridLevel = pLocation->GetDifficulty();
		int iDifficulty = (iGridLevel - iMarineLevel) + 3;
		if ( iDifficulty > ASW_MISSION_LOCATION_DIFFICULTY_MAX )
		{
			m_pHexImage->SetDrawColor( Color( 150, 160, 180, 240 ) );
			m_pHexImage->SetImage( "briefing/map_icon_locked.vmt" );
		}
		else
		{
			m_pHexImage->SetImage( "briefing/map_icon_available.vmt" );
			m_pHexImage->SetDrawColor( Color( 225, 230, 240, 250 ) );
		}
	}

	// TODO:
	bool bLocationHasStore = false;	
	KeyValues *pKeys = pLocation->GetMissionSettings();
	if ( pKeys )
	{
		bLocationHasStore = pKeys->GetInt( "ShowItemStore", 0 ) == 1;
		m_pStoreMarker->SetFgColor( Color( 255, 255, 0, 192 ) );
	}
	m_pStoreMarker->SetVisible( bLocationHasStore );
	m_pHexImage->SetVisible( true );
}

void MissionGridLocationPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	int hex_size = YRES( 22 );
	
	if ( !missionchooser || !missionchooser->LocationGrid() )
		return;

	IASW_Location *pLocation = missionchooser->LocationGrid()->GetLocationByID( m_iLocationID );
	if ( !pLocation )
	{
		return;
	}

	float editor_width = 853;
	float editor_height = 480;
	float flXFraction = pLocation->GetXPos() / editor_width;
	float flYFraction = pLocation->GetYPos() / editor_height;

	// assumes map takes up the whole screen at 16:10
	int h = ScreenHeight();
	int w = h * 1.6f;
	int left_shift = ( ScreenWidth() - w ) * 0.5f;
	int x = flXFraction * w + left_shift;
	int y = flYFraction * h;

	if ( pLocation->GetID() == 21 )
	{
		Msg( "Loc21 x=%d y=%d sw=%d sh=%d xfrac=%f yfrac=%f edw=%f edh=%f left_shift=%d\n",
				x, y,
				ScreenWidth(), ScreenHeight(),
				flXFraction, flYFraction,
				editor_width, editor_height,
				left_shift);
	}

	int iShrink = 0;
	if ( pLocation->IsMissionOptional() )
		iShrink = hex_size * 0.2;

	SetBounds( x + iShrink, y + iShrink, hex_size - iShrink * 2, hex_size - iShrink * 2 );
	m_pHexImage->SetBounds( 0, 0, hex_size - iShrink * 2, hex_size - iShrink * 2 );
	m_pStoreMarker->SetBounds( YRES(2), YRES(2), hex_size - iShrink * 2, hex_size - iShrink * 2 );
}

void MissionGridLocationPanel::ApplySchemeSettings(vgui::IScheme *scheme)
{
	BaseClass::ApplySchemeSettings(scheme);

	m_pHexImage->SetImage( "briefing/map_icon_available.vmt" );
	m_pHexImage->SetShouldScaleImage( true );
	m_pHexImage->SetMouseInputEnabled( false );
	m_pStoreMarker->SetFgColor( Color( 255, 255, 0, 192 ) );
	m_pStoreMarker->SetMouseInputEnabled( false );
	m_pStoreMarker->SetContentAlignment( vgui::Label::a_center );
	m_pStoreMarker->SetFont( scheme->GetFont( "DefaultSmall" ) );
	UpdateHexColor();
}

// ====================================================================================================

MissionGridFrame::MissionGridFrame(Panel *parent, const char *panelName, bool showTaskbarIcon) :
		vgui::Frame(parent, panelName, showTaskbarIcon)
{
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);
	SetSize( ScreenWidth() + 1, ScreenHeight() + 1 );
	SetTitle("Campaign", true );
	SetPos(0,0);
	SetMoveable(false);
	SetSizeable(false);
	SetMenuButtonVisible(false);
	SetMaximizeButtonVisible(false);
	SetMinimizeToSysTrayButtonVisible(false);
	SetCloseButtonVisible(false);
	SetTitleBarVisible(false);
	SetAlpha(0.3f);
	SetPaintBackgroundEnabled(false);

	new BriefingImagePanel( this, "BriefingBackdrop" );
	m_pMissionGridPanel = new MissionGridPanel( this, "MissionGridPanel" );

	new CSteam_Connection_Warning_Panel( this );

	RequestFocus();
	SetVisible(true);
	SetEnabled(true);
	SetKeyBoardInputEnabled(false);
}

MissionGridFrame::~MissionGridFrame()
{
	FadeInPanel *pFadeIn = dynamic_cast<FadeInPanel*>(GetClientMode()->GetViewport()->FindChildByName("FadeIn", true));
	if (pFadeIn)
	{
		pFadeIn->MarkForDeletion();
	}
}

void MissionGridFrame::PerformLayout()
{
	BaseClass::PerformLayout();

	SetSize( ScreenWidth() + 1, ScreenHeight() + 1 );
	SetPos(0,0);
	Msg("MissionGridFrame::PerformLayout w=%d\n", ScreenWidth());
	m_pMissionGridPanel->InvalidateLayout(true);
}

void MissionGridFrame::ApplySchemeSettings(vgui::IScheme *scheme)
{
	BaseClass::ApplySchemeSettings(scheme);

	SetPaintBackgroundEnabled(false);
}

// ====================================================================================================

LocationBackgroundPanel::LocationBackgroundPanel( Panel *parent, const char *name ) : BaseClass( parent, name )
{
	m_iLocationID = -1;
	m_pHexImage = new vgui::ImagePanel( this, "HexImage" );
	m_pHexImage->SetShouldScaleImage( true );
	m_pHexImage->SetMouseInputEnabled( false );
	m_bCursorEntered = false;
}

LocationBackgroundPanel::~LocationBackgroundPanel()
{

}

void LocationBackgroundPanel::OnThink()
{
	UpdateHexColor();
}

void LocationBackgroundPanel::OnCursorEntered()
{
	BaseClass::OnCursorEntered();

	m_bCursorEntered = true;
}

void LocationBackgroundPanel::OnCursorExited()
{
	BaseClass::OnCursorExited();

	m_bCursorEntered = false;
}

bool LocationBackgroundPanel::IsCursorOverHex()
{
	if ( !m_bCursorEntered )
		return false;

	// TODO: a more accurate 'within hex' detection
	int current_posx, current_posy;
	vgui::input()->GetCursorPos( current_posx, current_posy );
	ScreenToLocal( current_posx, current_posy );
	// this is a hacky way to constraining the "click" location to match the current art, if we change the art, we should change the bounds
	if ( current_posx > GetWide() * 0.75f || current_posy > GetTall() * 0.85f )
		return false;

	return true;
}

void LocationBackgroundPanel::UpdateHexColor()
{
	if ( !missionchooser || !missionchooser->LocationGrid() )
		return;

	IASW_Location *pLocation = missionchooser->LocationGrid()->GetLocationByID( m_iLocationID );
	if ( !pLocation )
	{
		m_pHexImage->SetDrawColor( Color( 0, 0, 0, 0 ) );
		return;
	}

	IASW_Location_Group *pGroup = pLocation->GetGroup();
	if ( !pGroup || ASWPersistentMarines()->IsLocationComplete( pLocation->GetID() ) )
	{
		m_pHexImage->SetDrawColor( Color( 0, 0, 0, 0 ) );
		return;
	}
	else if ( ASWPersistentMarines()->IsLocationLocked( pLocation->GetID() ) )
	{
		m_pHexImage->SetDrawColor( Color( 0, 0, 0, 0 ) );
		return;
	}

	int iMarineLevel = ASWPersistentMarines()->GetCurrentPersistentMarine()->GetLevel();
	int iGridLevel = pLocation->GetDifficulty();
	int iDifficulty = (iGridLevel - iMarineLevel) + 3;
	Color color = Color( 0, 0, 192, 255 );
	if ( iDifficulty <= 0 )
		color = Color( 170, 200, 210, 240 );
	else if ( iDifficulty == 1 )
		color = Color( 0, 180, 0, 255 );
	else if ( iDifficulty == 2 )
		color = Color( 160, 220, 0, 255 );
	else if ( iDifficulty == 3 )
		color = Color( 255, 255, 0, 255 );
	else if ( iDifficulty == 4 )
		color = Color( 255, 200, 0, 255 );
	else if ( iDifficulty >= 5 )
		color = Color( 255, 0, 0, 255 );

	m_pHexImage->SetDrawColor( color );
	//m_pHexImage->SetDrawColor( pGroup->GetColor() );
}

void LocationBackgroundPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	int hex_size = YRES( 22 );

	if ( !missionchooser || !missionchooser->LocationGrid() )
		return;

	IASW_Location *pLocation = missionchooser->LocationGrid()->GetLocationByID( m_iLocationID );
	if ( !pLocation )
	{
		return;
	}

	float editor_width = 853;
	float editor_height = 480;
	float flXFraction = pLocation->GetXPos() / editor_width;
	float flYFraction = pLocation->GetYPos() / editor_height;

	// assumes map takes up the whole screen at 16:10
	int h = ScreenHeight();
	int w = h * 1.6f;
	int left_shift = ( ScreenWidth() - w ) * 0.5f;
	int x = flXFraction * w + left_shift;
	int y = flYFraction * h;

	int iShrink = 0;
	if ( pLocation->IsMissionOptional() )
		iShrink = hex_size * 0.2;

	SetBounds( x + iShrink, y + iShrink, hex_size - iShrink * 2, hex_size - iShrink * 2 );
	m_pHexImage->SetBounds( 0, 0, hex_size - iShrink * 2, hex_size - iShrink * 2 );
}

void LocationBackgroundPanel::ApplySchemeSettings(vgui::IScheme *scheme)
{
	BaseClass::ApplySchemeSettings(scheme);

	m_pHexImage->SetImage( "briefing/map_icon_circle.vmt" );
	UpdateHexColor();
}