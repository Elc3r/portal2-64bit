#include "cbase.h"
#include "selectsuitpanel.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/ImagePanel.h>
#include "BriefingPropertySheet.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "asw_persistent_marines.h"
#include "controller_focus.h"
#include "missionchooser/iasw_mission_chooser.h"
#include "missionchooser/iasw_random_missions.h"
#include "asw_portrait_model_panel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

extern ConVar asw_portrait_3D_face;

SelectSuitPanel::SelectSuitPanel( Panel *parent, const char *name ) : EditablePanel( parent, name )
{
	m_pTitle = new vgui::Label( this, "Title", "#asw_select_suit" );
	m_pFaceModelPanel = new CASW_Portrait_Model_Panel( this, "FaceModelPanel" );

	for ( int i = 0 ; i < NUM_MARINE_CLASSES ; i++ )
	{
		m_pSelectSuitButton[i] = new vgui::Button( this, VarArgs( "SelectSuit%d", i ), "#asw_select", this, VarArgs( "SelectSuit%d", i ) );		
		m_pCancelSuitButton[i] = new vgui::Button( this, VarArgs( "CancelSuit%d", i ), "", this, "CancelSuit" );
		m_pSuitImage[i] = new vgui::ImagePanel( this, VarArgs( "SuitImage%d", i ) );
		m_pSuitAlreadySelectedPanel[i] = new vgui::Panel( this, "AlreadySelectedPanel" );
		m_pPlayerLabel[i] = new vgui::Label( this, VarArgs( "PlayerLabel%d", i ), "" );
		m_pGreySuitLabel[i] = new vgui::Label( this, VarArgs( "GreySuit%d", i ), "" );

		if ( GetControllerFocus() )
		{
			GetControllerFocus()->AddToFocusList( m_pSelectSuitButton[i] );
			GetControllerFocus()->AddToFocusList( m_pCancelSuitButton[i] );
		}
	}	
	m_pLocationBackground = new vgui::Panel( this, "LocationBackground" );
	m_pLocationNameLabel = new vgui::Label( this, "LocationNameLabel", "" );
	m_pLocationDescriptionLabel = new vgui::Label( this, "LocationDescriptionLabel", "" );
	m_pNextButton = new vgui::Button( this, "NextButton", "#asw_next", this, "Next" );
	if ( GetControllerFocus() )
	{
		GetControllerFocus()->AddToFocusList( m_pNextButton );
	}
}
	
SelectSuitPanel::~SelectSuitPanel()
{
	if ( GetControllerFocus() )
	{
		for ( int i = 0; i < NUM_MARINE_CLASSES; i++ )
		{
			GetControllerFocus()->RemoveFromFocusList( m_pSelectSuitButton[i] );
			GetControllerFocus()->RemoveFromFocusList( m_pCancelSuitButton[i] );
		}
		GetControllerFocus()->RemoveFromFocusList( m_pNextButton );
	}
}

void SelectSuitPanel::OnThink()
{
	BaseClass::OnThink();

	if ( !ASWGameResource() || !ASWPersistentMarines() )
		return;

	if ( missionchooser )
	{
		IASW_Random_Missions *pRandomMissions = missionchooser->RandomMissions();

		if ( pRandomMissions && pRandomMissions->ValidMapLayout() )
		{
			KeyValues *pGenerationOptions = pRandomMissions->GetGenerationOptions();
			if ( pGenerationOptions )
			{
				const char *szMissionName = pGenerationOptions->GetString( "MissionName" );
				const char *szMissionDesc = pGenerationOptions->GetString( "MissionDescription" );
				m_pLocationNameLabel->SetText( szMissionName );		// TODO: Localize
				m_pLocationDescriptionLabel->SetText( szMissionDesc );	
			}
		}
	}

	CASW_Marine_Profile *pCurrentProfile = ASWPersistentMarines()->GetCurrentPersistentMarine();
	if ( pCurrentProfile )
	{
		m_pFaceModelPanel->InitFromProfile( pCurrentProfile );
		m_pFaceModelPanel->SetVisible( asw_portrait_3D_face.GetBool() );
	}
	else
	{
		m_pFaceModelPanel->SetVisible( false );
	}

	bool bSuitOccupied[] = { false, false, false, false };
	int iLocalPlayerSelected = -1;

	// see which suits are available
	for ( int i = 0; i < ASWGameResource()->GetMaxMarineResources(); i++ )
	{
		CASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource( i );
		if ( !pMR || !pMR->GetProfile() || !pMR->GetCommander() )
			continue;

		CASW_Marine_Profile *pProfile = pMR->GetProfile();

		if ( pProfile && pProfile->GetMarineClass() != MARINE_CLASS_UNDEFINED )
		{
			if ( pMR->GetCommander() == C_ASW_Player::GetLocalASWPlayer() )
			{
				iLocalPlayerSelected = pProfile->GetMarineClass();
			}

			bSuitOccupied[ pProfile->GetMarineClass() ] = true;
			m_pPlayerLabel[ pProfile->GetMarineClass() ]->SetText( pMR->GetCommander()->GetPlayerName() );
		}
	}

	// hide/show select buttons, already selected panels, etc.
	for ( int i = 0 ; i < NUM_MARINE_CLASSES ; i++ )
	{
		m_pSelectSuitButton[i]->SetVisible( !bSuitOccupied[i] && ( iLocalPlayerSelected == -1 ) );
		m_pCancelSuitButton[i]->SetVisible( iLocalPlayerSelected == i );
		m_pSuitAlreadySelectedPanel[i]->SetVisible( bSuitOccupied[i] );
		m_pPlayerLabel[i]->SetVisible( bSuitOccupied[i] );
	}
	// can only proceed if we have a suit
	m_pNextButton->SetVisible( iLocalPlayerSelected != -1 );
}


void SelectSuitPanel::PerformLayout()
{
	SetSize( ScreenWidth(), ScreenHeight() );
}

extern ConVar asw_briefing_style;

void SelectSuitPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	LoadControlSettings( "resource/UI/SelectSuitPanel.res" );

	if ( asw_briefing_style.GetInt() == 0 )
	{
		LoadControlSettings( "resource/UI/SelectSuitPanel_blue.res" );
	}
}

void SelectSuitPanel::OnCommand( const char* command )
{
	if ( !Q_stricmp( command, "Next" ) )
	{
		BriefingPropertySheet *pParent = dynamic_cast<BriefingPropertySheet*>( GetParent() );
		if ( pParent )
		{
			pParent->SetActivePage( pParent->GetPage( pParent->FindPage( this ) + 1 ) );
		}
	}
	else if ( !Q_strnicmp( command, "SelectSuit", 10 ) )
	{
		int iSuit = atoi( command + 10 );
		engine->ClientCmd( VarArgs( "cl_selectsuit %d", iSuit ) );
	}
	else if ( !Q_stricmp( command, "CancelSuit" ) )
	{
		engine->ClientCmd( "cl_cancelsuit" );
	}
}

vgui::Button* SelectSuitPanel::GetFirstAvailableSuitButton()
{
	for ( int i = 0; i < NUM_MARINE_CLASSES; i++ )
	{
		if ( m_pSelectSuitButton[i]->IsVisible() )
			return m_pSelectSuitButton[i];
	}
	return NULL;
}