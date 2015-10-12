#include "cbase.h"
#include "MarineAttributesPanel.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/Button.h>
#include <vgui_controls/ImagePanel.h>
#include "BriefingPropertySheet.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "asw_marine_profile.h"
#include "asw_persistent_marines.h"
#include "BriefingPlayerList.h"
#include "SelectedMarineListPanel.h"
#include "RosterSkillTreePanel.h"
#include "controller_focus.h"
#include "missionchooser/iasw_mission_chooser.h"
#include "missionchooser/iasw_random_missions.h"
#include "asw_portrait_model_panel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;
extern ConVar asw_portrait_3D_face;

MarineAttributesPanel::MarineAttributesPanel( Panel *parent, const char *name ) : EditablePanel( parent, name )
{
	m_pTitle = new vgui::Label( this, "Title", "#asw_marine_attributes" );
	m_pBackButton = new vgui::Button( this, "BackButton", "#asw_back", this, "Back" );
	m_pNextButton = new vgui::Button( this, "NextButton", "#asw_next", this, "Next" );
	m_pBriefingPlayerList = NULL; //new BriefingPlayerList( this, "BriefingPlayerList" );
	m_pSelectedMarineListPanel = new SelectedMarineListPanel( this, "SelectedMarineList" );
	m_pFaceModelPanel = new CASW_Portrait_Model_Panel( this, "FaceModelPanel" );
	m_pFaceModelPanel->SetZPos( 2 );

	m_pMarineNameLabel = new vgui::Label( this, "MarineNameLabel", "" );
	m_pMarineRankLabel = new vgui::Label( this, "MarineRankLabel", "" );
	m_pMarineClassLabel = new vgui::Label( this, "MarineClassLabel", "" );
	m_pMarineBioLabel = new vgui::Label( this, "MarineBioLabel", "" );
	m_pRosterSkillTreePanel = new RosterSkillTreePanel( this, "RosterSkillTreePanel" );
	m_pLocationBackground = new vgui::Panel( this, "LocationBackground" );
	m_pLocationNameLabel = new vgui::Label( this, "LocationNameLabel", "" );
	m_pLocationDescriptionLabel = new vgui::Label( this, "LocationDescriptionLabel", "" );

	if ( GetControllerFocus() )
	{
		GetControllerFocus()->AddToFocusList( m_pBackButton );
		GetControllerFocus()->AddToFocusList( m_pNextButton );
	}
}
	
MarineAttributesPanel::~MarineAttributesPanel()
{
	if ( GetControllerFocus() )
	{
		GetControllerFocus()->RemoveFromFocusList( m_pBackButton );
		GetControllerFocus()->RemoveFromFocusList( m_pNextButton );
	}
}

void MarineAttributesPanel::OnThink()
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
				m_pLocationNameLabel->SetText( szMissionName );
				m_pLocationDescriptionLabel->SetText( szMissionDesc );	
			}
		}
	}

	CASW_Marine_Profile *pCurrentProfile = ASWPersistentMarines()->GetCurrentPersistentMarine();
	if ( pCurrentProfile )
	{
		m_pRosterSkillTreePanel->UpdateSkills( pCurrentProfile );
		m_pFaceModelPanel->SetVisible( asw_portrait_3D_face.GetBool() );
		m_pFaceModelPanel->InitFromProfile( pCurrentProfile );

		char buffer[256];
		ConstructFullName( pCurrentProfile, buffer, sizeof( buffer ) );
		m_pMarineRankLabel->SetText( VarArgs( "Rank %d", pCurrentProfile->GetLevel() ) ); // TODO: Localize
		m_pMarineNameLabel->SetText( buffer );
		m_pMarineBioLabel->SetText( pCurrentProfile->m_Bio );
		
		if ( pCurrentProfile->GetMarineClass() == MARINE_CLASS_TECH )
		{
			m_pMarineClassLabel->SetText( "#asw_short_tech" );
		}
		else if ( pCurrentProfile->GetMarineClass() == MARINE_CLASS_MEDIC )
		{
			m_pMarineClassLabel->SetText( "#asw_short_medic" );
		}
		else if ( pCurrentProfile->GetMarineClass() == MARINE_CLASS_NCO )
		{
			m_pMarineClassLabel->SetText( "#asw_short_officer" );
		}
		else if ( pCurrentProfile->GetMarineClass() == MARINE_CLASS_SPECIAL_WEAPONS )
		{
			m_pMarineClassLabel->SetText( "#asw_short_weaponspecialist" );
		}
	}
	else
	{
		// hide stuff
	}
}


void MarineAttributesPanel::PerformLayout()
{
	SetSize( ScreenWidth(), ScreenHeight() );
}

extern ConVar asw_briefing_style;

void MarineAttributesPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	LoadControlSettings( "resource/UI/MarineAttributesPanel.res" );

	if ( asw_briefing_style.GetInt() == 0 )
	{
		LoadControlSettings( "resource/UI/MarineAttributesPanel_blue.res" );
	}
}

void MarineAttributesPanel::OnCommand( const char* command )
{
	if ( !Q_stricmp( command, "Next" ) )
	{
		BriefingPropertySheet *pParent = dynamic_cast<BriefingPropertySheet*>( GetParent() );
		if ( pParent )
		{
			pParent->SetActivePage( pParent->GetPage( pParent->FindPage( this ) + 1 ) );
		}
	}
	else if ( !Q_stricmp( command, "Back" ) )
	{
		BriefingPropertySheet *pParent = dynamic_cast<BriefingPropertySheet*>( GetParent() );
		if ( pParent )
		{
			pParent->SetActivePage( pParent->GetPage( pParent->FindPage( this ) - 1 ) );
		}
	}
}

void MarineAttributesPanel::ConstructFullName( CASW_Marine_Profile *pProfile, char *pchBuffer, int iBufferSize )
{
	if ( !pProfile )
		return;

	// Clear out the buffer
	pchBuffer[ 0 ] = '\0';

	bool bHasPrefix = ( pProfile->m_PrefixName[0] != 0 );
	bool bHasSuffix = ( pProfile->m_SuffixName[0] != 0 );

	if ( bHasPrefix )
	{
		// Has a prefix (like Dr.)
		Q_strncat( pchBuffer, pProfile->m_PrefixName, iBufferSize );
		Q_strncat( pchBuffer, " ", iBufferSize );
	}

	if ( bHasSuffix && pProfile->m_bNickname )
	{
		// Has a long name... initial his first name
		int iLen = Q_strlen( pchBuffer );

		if ( iLen + 3 < iBufferSize )
		{
			pchBuffer[ iLen ] = pProfile->m_FirstName[ 0 ];
			pchBuffer[ iLen + 1 ] = '.';
			pchBuffer[ iLen + 2 ] = ' ';
			pchBuffer[ iLen + 3 ] = '\0';
		}
	}
	else if ( !( bHasPrefix && pProfile->m_bNickname ) )
	{
		// Add a full first name if it doesn't have a prefix and nick name
		Q_strncat( pchBuffer, pProfile->m_FirstName, iBufferSize );
		Q_strncat( pchBuffer, " ", iBufferSize );
	}

	if ( pProfile->m_bNickname )
	{
		// Has a cool nick name in quotes
		Q_strncat( pchBuffer, "'", iBufferSize );
		Q_strncat( pchBuffer, pProfile->m_NickName, iBufferSize );
		Q_strncat( pchBuffer, "' ", iBufferSize );
	}
	else if ( !bHasPrefix && !bHasSuffix && pProfile->m_bMiddleInitial )
	{
		// Has a short name, may as will add a middle initial
		int iLen = Q_strlen( pchBuffer );

		if ( iLen + 3 < iBufferSize )
		{
			pchBuffer[ iLen ] = pProfile->m_NickName[ 0 ];
			pchBuffer[ iLen + 1 ] = '.';
			pchBuffer[ iLen + 2 ] = ' ';
			pchBuffer[ iLen + 3 ] = '\0';
		}
	}

	// Add on the last name
	Q_strncat( pchBuffer, pProfile->m_LastName, iBufferSize );

	if ( bHasSuffix )
	{
		Q_strncat( pchBuffer, " ", iBufferSize );
		Q_strncat( pchBuffer, pProfile->m_SuffixName, iBufferSize );
	}
}