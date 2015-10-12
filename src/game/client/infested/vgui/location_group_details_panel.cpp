#include "cbase.h"
#include "location_group_details_panel.h"
#include <vgui_controls/Label.h>
#include "asw_marine_profile.h"
#include "asw_persistent_marines.h"
#include "vgui/ILocalize.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

LocationGroupDetailsPanel::LocationGroupDetailsPanel( Panel *parent, const char *name ) : BaseClass( parent, name )
{
	m_pGroupNameLabel = new vgui::Label( this, "GroupNameLabel", "" );
	m_pGroupDescriptionLabel = new vgui::Label( this, "GroupDescriptionLabel", "" );

	m_pGroup = NULL;
}

LocationGroupDetailsPanel::~LocationGroupDetailsPanel()
{

}

void LocationGroupDetailsPanel::PerformLayout()
{
	BaseClass::PerformLayout();
}

void LocationGroupDetailsPanel::ApplySchemeSettings(vgui::IScheme *scheme)
{
	LoadControlSettings( "resource/UI/LocationGroupDetailsPanel.res" );

	BaseClass::ApplySchemeSettings(scheme);

	SetGroup( m_pGroup );
}

void LocationGroupDetailsPanel::SetGroup( IASW_Location_Group *pGroup )
{
	m_pGroup = pGroup;
	if ( pGroup )
	{
		bool bLocked = false;
		CASW_Marine_Profile *pProfile = ASWPersistentMarines() ? ASWPersistentMarines()->GetCurrentPersistentMarine() : NULL;
		if ( pProfile )
		{
			bLocked = pGroup->IsGroupLocked( pProfile->m_CompletedMissionIDs );
		}

		if ( bLocked )
		{
			m_pGroupNameLabel->SetText( g_pVGuiLocalize->FindSafe( "#asw_mission_details_locked" ) );
			m_pGroupDescriptionLabel->SetText( "" );
		}
		else
		{
			m_pGroupNameLabel->SetText( pGroup->GetTitleText() );
			m_pGroupDescriptionLabel->SetText( pGroup->GetDescriptionText() );
		}
	}
	else
	{
		m_pGroupNameLabel->SetText( "LOCATION DETAILS" );	// TODO: Localize
		m_pGroupDescriptionLabel->SetText( g_pVGuiLocalize->FindSafe( "#asw_mission_details_select_msg" ) );
	}
}