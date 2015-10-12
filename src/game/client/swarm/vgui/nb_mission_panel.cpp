#include "cbase.h"
#include "nb_mission_panel.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/Button.h"
#include <vgui/ILocalize.h>
#include "ObjectivePanel.h"
#include "ObjectiveListBox.h"
#include "ObjectiveDetailsPanel.h"
#include "ObjectiveMap.h"
#include "ObjectiveIcons.h"
#include "asw_hud_minimap.h"
#include "asw_gamerules.h"
#include "c_asw_campaign_save.h"
#include "nb_header_footer.h"

using namespace vgui;

#define MAP_SIZE 0.66666f


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CNB_Mission_Panel::CNB_Mission_Panel( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	// == MANAGED_MEMBER_CREATION_START: Do not edit by hand ==
	m_pHeaderFooter = new CNB_Header_Footer( this, "HeaderFooter" );
	m_pObjectivesTitle = new vgui::Label( this, "ObjectivesTitle", "" );
	m_pRetriesLabel = new vgui::Label( this, "RetriesLabel", "" );
	m_pBackButton = new vgui::Button( this, "BackButton", "", this, "BackButton" );
	// == MANAGED_MEMBER_CREATION_END ==

	m_pHeaderFooter->SetTitle( "#nb_mission_details" );

	m_pObjectiveList = new ObjectiveListBox(this, "objectivelistbox");
	m_pObjectiveDetails = new ObjectiveDetailsPanel(this, "objectivedetails");
	m_pObjectiveMap = new ObjectiveMap(this, "objectivemap");

	m_pObjectiveMap->SetDetailsPanel(m_pObjectiveDetails);
	m_pObjectiveList->SetDetailsPanel(m_pObjectiveDetails);
	m_pObjectiveList->SetMapPanel(m_pObjectiveMap);

	m_bSelectedFirstObjective = false;
}

CNB_Mission_Panel::~CNB_Mission_Panel()
{

}

void CNB_Mission_Panel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	
	LoadControlSettings( "resource/ui/nb_mission_panel.res" );
}

void CNB_Mission_Panel::PerformLayout()
{
	BaseClass::PerformLayout();
}

void CNB_Mission_Panel::OnThink()
{
	BaseClass::OnThink();

	// HACK HACK!!! FIXME: Need to set the alpha to make marines on mission map visible!
	SetAlpha( 255 );

	if (!m_bSelectedFirstObjective && GetAlpha()>=200)
	{
		m_bSelectedFirstObjective = true;
		m_pObjectiveList->ClickFirstTitle();
	}

	CASWHudMinimap *pMap = GET_HUDELEMENT( CASWHudMinimap );
	if ( pMap )
	{
		wchar_t wszMissionTitle[ 128 ];
		if ( pMap->m_szMissionTitle[0] == '#' )
		{
			_snwprintf( wszMissionTitle, sizeof( wszMissionTitle ), L"%s", g_pVGuiLocalize->FindSafe( pMap->m_szMissionTitle ) );
		}
		else
		{
			g_pVGuiLocalize->ConvertANSIToUnicode( pMap->m_szMissionTitle, wszMissionTitle, sizeof( wszMissionTitle ) );
		}
		wchar_t wszTitleText[ 255 ];
		g_pVGuiLocalize->ConstructString( wszTitleText, sizeof( wszTitleText ), g_pVGuiLocalize->Find( "#nb_mission_details" ), 1, wszMissionTitle );

		m_pHeaderFooter->SetTitle( wszTitleText );
	}
	if (ASWGameRules() && ASWGameRules()->IsCampaignGame() && ASWGameRules()->GetCampaignSave())
	{
		int iRetries = ASWGameRules()->GetCampaignSave()->GetRetries();
		if (iRetries > 0)
		{
			m_pRetriesLabel->SetVisible(true);
			char buffer[24];
			Q_snprintf(buffer, sizeof(buffer), "Retries: %d", iRetries);
			m_pRetriesLabel->SetText(buffer);
		}
		else
			m_pRetriesLabel->SetVisible(false);
	}
	else
	{	
		m_pRetriesLabel->SetVisible(false);
	}
}

void CNB_Mission_Panel::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "BackButton" ) )
	{
		MarkForDeletion();
		return;
	}
	BaseClass::OnCommand( command );
}