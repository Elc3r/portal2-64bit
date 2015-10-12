#include "cbase.h"
#include "MarineProfileCard.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/MessageBox.h>
#include "asw_marine_profile.h"
#include "ImageButton.h"
#include "asw_persistent_marines.h"
#include <vgui/isurface.h>
#include "asw_portrait_model_panel.h"
#include "ClassIcon.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_portrait_3D_face;

MarineProfileCard::MarineProfileCard( vgui::Panel *parent, const char *name, bool bSmall ) : vgui::EditablePanel( parent, name )
{
	m_pMarineProfile = NULL;

	m_pNameLabel = new vgui::Label( this, "NameLabel", "" );
	m_pClassLabel = new vgui::Label( this, "ClassLabel", "" );
	m_pSkillPointsLabel = new vgui::Label( this, "SkillPointsLabel", "" );
	m_pFaceModelPanel = new CASW_Portrait_Model_Panel( this, "FaceModelPanel" );
	m_pFaceModelPanel->SetZPos( 2 );
	m_pTerminateButton = new ImageButton( this, "TerminateButton", "" );
	m_pTerminateButton->SetCommand( new KeyValues( "Command", "command", "Terminate" ) );
	m_pClassIcon = new ClassIcon( this, "ClassIcon" );
	m_bSmall = bSmall;

	//SetMouseInputEnabled( false );
}

MarineProfileCard::~MarineProfileCard()
{

}

void MarineProfileCard::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	if ( m_bSmall )
	{
		LoadControlSettings( "resource/UI/MarineProfileCardSmall.res" );
	}
	else
	{
		LoadControlSettings( "resource/UI/MarineProfileCard.res" );
	}

	if ( m_pMarineProfile )
	{
		m_pTerminateButton->SetVisible( !m_bSmall );
		m_pNameLabel->SetVisible( false );
		m_pClassLabel->SetVisible( true );
		m_pSkillPointsLabel->SetVisible( m_pMarineProfile->GetLevel() > 1 );
		m_pFaceModelPanel->SetVisible( asw_portrait_3D_face.GetBool() );
		m_pClassIcon->SetVisible( true );

		m_pNameLabel->SetText( m_pMarineProfile->GetShortName() );
		m_pSkillPointsLabel->SetText( VarArgs( "Rank %d", m_pMarineProfile->GetLevel() ) );		// TODO: Localize
		if ( m_pMarineProfile->GetMarineClass() == MARINE_CLASS_TECH )
		{
			m_pClassLabel->SetText( "#asw_short_tech" );
		}
		else if ( m_pMarineProfile->GetMarineClass() == MARINE_CLASS_MEDIC )
		{
			m_pClassLabel->SetText( "#asw_short_medic" );
		}
		else if ( m_pMarineProfile->GetMarineClass() == MARINE_CLASS_NCO )
		{
			m_pClassLabel->SetText( "#asw_short_officer" );
		}
		else if ( m_pMarineProfile->GetMarineClass() == MARINE_CLASS_SPECIAL_WEAPONS )
		{
			m_pClassLabel->SetText( "#asw_short_weaponspecialist" );
		}
		m_pFaceModelPanel->InitFromProfile( m_pMarineProfile );		
		m_pClassIcon->SetClass( m_pMarineProfile->GetMarineClass() );
	}
	else
	{
		m_pTerminateButton->SetVisible( false );
		m_pNameLabel->SetVisible( false );
		m_pClassLabel->SetVisible( false );
		m_pSkillPointsLabel->SetVisible( false );
		m_pFaceModelPanel->SetVisible( false );
		m_pClassIcon->SetVisible( false );
	}
}

void MarineProfileCard::PerformLayout()
{
	BaseClass::PerformLayout();

	
}

void MarineProfileCard::OnThink()
{
	BaseClass::OnThink();

	
}

void MarineProfileCard::SetMarineProfile( CASW_Marine_Profile *pMarineProfile )
{
	if ( pMarineProfile != m_pMarineProfile )
	{
		m_pMarineProfile = pMarineProfile;
		InvalidateLayout( true, true );
	}
}

void MarineProfileCard::OnCommand(char const* command)
{
	if (!stricmp(command, "Terminate"))
	{
		vgui::MessageBox *pDialog = new vgui::MessageBox( "CONFIRM TERMINATION", "Do you really want to terminate this marine?" );	// TODO: Localize
		pDialog->SetCommand( "TerminateConfirmed" );
		pDialog->AddActionSignalTarget( this );
		pDialog->SetCancelButtonVisible( true );
		pDialog->SetCancelButtonText( "Cancel" );
		pDialog->DoModal();
	}
	else if (!stricmp(command, "TerminateConfirmed"))
	{
		if ( m_pMarineProfile && ASWPersistentMarines() )
		{
			ASW_Voice_Type voice = m_pMarineProfile->GetVoiceType();
			if ( ASWPersistentMarines()->TerminateMarine( m_pMarineProfile->GetPersistentMarineID() ) )
			{
				switch ( voice )
				{
					case ASW_VOICE_SARGE:		vgui::surface()->PlaySound("vo/sarge/Conrad_2_PainDeath2.wav"); break;
					case ASW_VOICE_JAEGER:		vgui::surface()->PlaySound("vo/jaeger/death3.wav"); break;
					case ASW_VOICE_WILDCAT:		vgui::surface()->PlaySound("vo/wildcat/Wildcat_OnFire.wav"); break;
					case ASW_VOICE_WOLFE:		vgui::surface()->PlaySound("vo/wolfe/Wolfe_Death3.wav"); break;
					case ASW_VOICE_FAITH:		vgui::surface()->PlaySound("vo/faith/Faith_Death3.wav"); break;
					case ASW_VOICE_BASTILLE:	vgui::surface()->PlaySound("vo/bastille/Bastille_BastilleOnFire.wav"); break;
					case ASW_VOICE_CRASH:		vgui::surface()->PlaySound("vo/crash/dead01.wav"); break;
					case ASW_VOICE_FLYNN:		vgui::surface()->PlaySound("vo/flynn/OnFire1.wav"); break;
					case ASW_VOICE_VEGAS:		vgui::surface()->PlaySound("vo/vegas/Vegas_Death1.wav"); break;
				}
				
			}
		}
	}
	else
	{
		BaseClass::OnCommand( command );
	}
}