#include "cbase.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/PanelListPanel.h>
#include <vgui_controls/AnimationController.h>
#include "swarmopedia_mini_entry.h"
#include "asw_marine_profile.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "asw_persistent_marines.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

#define LOOT_STATS_MAX_SWARMOPEDIA_UPDATES 32

SwarmopediaMiniEntry::SwarmopediaMiniEntry(vgui::Panel *parent, const char *name) : BaseClass( parent, name )
{
	m_pImage = new vgui::ImagePanel( this, "Image" );
	m_pNameLabel = new vgui::Label( this, "Name", "" );
	m_pLevelLabel = new vgui::Label( this, "Level", "" );
	m_pQualityLabel = new vgui::Label( this, "Quality", "" );
	m_pDescriptionLabel = new vgui::Label( this, "Description", "" );
}

void SwarmopediaMiniEntry::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	LoadControlSettings( "resource/UI/SwarmopediaMiniEntry.res" );
}

void SwarmopediaMiniEntry::PerformLayout()
{
	BaseClass::PerformLayout();

	// make sure this panel is tall enough to fit in the description
	m_pDescriptionLabel->SizeToContents();
	m_pDescriptionLabel->InvalidateLayout( true );

	int lx, ly;
	m_pDescriptionLabel->GetPos( lx, ly );
	SetTall( ly + m_pDescriptionLabel->GetTall() );
}

void SwarmopediaMiniEntry::OnThink()
{
	BaseClass::OnThink();
}

void SwarmopediaMiniEntry::InitFrom( const swarmopedia_entry_t *pEntry, const swarmopedia_data_t *pData )
{
	m_pImage->SetImage( pData->szImage );
	m_pNameLabel->SetText( pData->szName );
	m_pLevelLabel->SetText( VarArgs( "Level %i", pEntry->nLevel ) );		// TODO: Localize
	m_pQualityLabel->SetText( VarArgs( "Quality %i", pEntry->nQuality ) );		// TODO: Localize
	m_pDescriptionLabel->SetText( pData->szDescription );

	InvalidateLayout( true, true );
}

// ====================================================================================

SwarmopediaMiniList::SwarmopediaMiniList(vgui::Panel *parent, const char *name) : BaseClass( parent, name )
{
	m_TitleLabel = new vgui::Label( this, "Title", "" );
	m_pList = new vgui::PanelListPanel( this, "List" );
}

void SwarmopediaMiniList::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	LoadControlSettings( "resource/UI/SwarmopediaMiniList.res" );
}

void SwarmopediaMiniList::PerformLayout()
{
	BaseClass::PerformLayout();

	m_pList->SetFirstColumnWidth( 0 );
}

void SwarmopediaMiniList::OnThink()
{
	BaseClass::OnThink();
}

void SwarmopediaMiniList::InitDiscoveredAliens()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !ASWGameResource() || !pPlayer )
		return;

	C_ASW_Marine_Resource *pMR = ASWGameResource()->GetFirstMarineResourceForPlayer( pPlayer );
	if ( !pMR )
		return;
	
	// Get all the new swarmopedia entries
	CASW_Marine_Profile *pProfile = ( pMR->GetProfile() ? ASWPersistentMarines()->GetPersistentMarineByID( pMR->GetProfile()->GetPersistentMarineID() ) : NULL );
	if ( !pProfile )
		return;

	m_pList->DeleteAllItems();
	int nSwarmopediaEntries = 0;
	for ( int nEntry = 0; nEntry < pProfile->m_SwarmopediaEntries.Count() && nSwarmopediaEntries < LOOT_STATS_MAX_SWARMOPEDIA_UPDATES; ++nEntry )
	{
		swarmopedia_entry_t *pEntry = &(pProfile->m_SwarmopediaEntries[ nEntry ]);

		if ( pEntry && pEntry->bNew  )
		{
			pEntry->bNew = false;

			const swarmopedia_data_t *pData = GetSwarmopediaDataForEntry( pEntry );
			if ( !pData )
				continue;

			if ( nSwarmopediaEntries >= m_pList->GetItemCount() )
			{
				SwarmopediaMiniEntry *pPanel = new SwarmopediaMiniEntry( this, "Entry" );
				m_pList->AddItem( NULL, pPanel );
			}
			SwarmopediaMiniEntry *pPanel = static_cast<SwarmopediaMiniEntry*>( m_pList->GetItemPanel( nSwarmopediaEntries ) );
			pPanel->InitFrom( pEntry, pData );

			nSwarmopediaEntries++;
		}
	}
}

int SwarmopediaMiniList::GetNumEntries()
{
	return m_pList->GetItemCount();
}