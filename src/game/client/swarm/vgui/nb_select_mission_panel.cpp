#include "cbase.h"
#include "nb_select_mission_panel.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/ImagePanel.h"
#include "nb_select_mission_entry.h"
#include "nb_horiz_list.h"
#include "nb_header_footer.h"
#include "missionchooser/iasw_mission_chooser.h"
#include "missionchooser/iasw_mission_chooser_source.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CNB_Select_Mission_Panel::CNB_Select_Mission_Panel( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	// == MANAGED_MEMBER_CREATION_START: Do not edit by hand ==
	m_pHeaderFooter = new CNB_Header_Footer( this, "HeaderFooter" );
	m_pHorizList = new CNB_Horiz_List( this, "HorizList" );
	// == MANAGED_MEMBER_CREATION_END ==
	
	m_pHeaderFooter->SetTitle( "" );
}

CNB_Select_Mission_Panel::~CNB_Select_Mission_Panel()
{

}

void CNB_Select_Mission_Panel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	
	LoadControlSettings( "resource/ui/nb_select_mission_panel.res" );

	m_pHorizList->m_pBackgroundImage->SetImage( "briefing/select_marine_list_bg" );
	m_pHorizList->m_pForegroundImage->SetImage( "briefing/horiz_list_fg" );
}

void CNB_Select_Mission_Panel::PerformLayout()
{
	BaseClass::PerformLayout();
}

void CNB_Select_Mission_Panel::OnThink()
{
	BaseClass::OnThink();

	IASW_Mission_Chooser_Source *pSource = missionchooser ? missionchooser->LocalMissionSource() : NULL;

	// TODO: If voting, then use:
	//IASW_Mission_Chooser_Source *pSource = GetVotingMissionSource();

	if ( !pSource )
	{
		//Warning( "Unable to select a mission as couldn't find an IASW_Mission_Chooser_Source\n" );
		return;
	}

	pSource->Think();

	int nMissions = pSource->GetNumMissions( true );
	for ( int i = 0; i < nMissions; i++ )
	{
		if ( m_pHorizList->m_Entries.Count() < i + 1 )
		{
			CNB_Select_Mission_Entry *pEntry = new CNB_Select_Mission_Entry( NULL, "Select_Mission_Entry" );
			m_pHorizList->AddEntry( pEntry );
		}
		CNB_Select_Mission_Entry *pEntry = dynamic_cast<CNB_Select_Mission_Entry*>( m_pHorizList->m_Entries[i].Get() );
		if ( pEntry )
		{
			pEntry->m_nMissionIndex = i;
		}
	}

	// empty out remaining slots
	for ( int i = nMissions; i < m_pHorizList->m_Entries.Count(); i++ )
	{
		CNB_Select_Mission_Entry *pEntry = dynamic_cast<CNB_Select_Mission_Entry*>( m_pHorizList->m_Entries[i].Get() );
		if ( pEntry )
		{
			pEntry->m_nMissionIndex = -1;
		}
	}
}

void CNB_Select_Mission_Panel::InitList()
{

}

void CNB_Select_Mission_Panel::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "BackButton" ) )
	{
		MarkForDeletion();
		return;
	}
	else if ( !Q_stricmp( command, "AcceptButton" ) )
	{

		CNB_Select_Mission_Entry *pHighlighted = dynamic_cast<CNB_Select_Mission_Entry*>( m_pHorizList->GetHighlightedEntry() );
		if ( pHighlighted )
		{
			// TODO: return the highlighted mission somehow

			MarkForDeletion();
		}
		return;
	}
	BaseClass::OnCommand( command );
}