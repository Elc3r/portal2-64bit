#include "cbase.h"
#include "BriefingPlayerList.h"
#include "BriefingPlayerListEntry.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


BriefingPlayerList::BriefingPlayerList( vgui::Panel *parent, const char *name ) : vgui::EditablePanel( parent, name )
{
	for ( int i = 0 ; i < NUM_MARINE_CLASSES; i++ )
	{
		m_pPlayerEntry[i] = new BriefingPlayerListEntry( this, VarArgs( "BriefingPlayerListEntry%d", i ) );
		m_pPlayerEntry[i]->SetPlayerSlot( i );
	}
}

BriefingPlayerList::~BriefingPlayerList()
{

}

extern ConVar asw_briefing_style;

void BriefingPlayerList::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/BriefingPlayerList.res" );
}

void BriefingPlayerList::PerformLayout()
{
	BaseClass::PerformLayout();
}

void BriefingPlayerList::OnThink()
{
	// TODO: Update labels for players who haven't yet picked a suit
}