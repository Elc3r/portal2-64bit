#include "cbase.h"
#include "PersistentMenuPanel.h"
#include "MarineProfileCard.h"
#include "ImageButton.h"
#include <vgui/IVGui.h>
#include "asw_persistent_marines.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_persistent_marines;

PersistentMenuPanel::PersistentMenuPanel( vgui::Panel *parent, const char *name ) : Frame(parent, name) //vgui::EditablePanel( parent, name )
{
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);

	SetSizeable( false );
	SetMoveable( false );
	SetProportional(true);
	SetMenuButtonVisible( false );
	SetMinimizeButtonVisible( false );
	SetCloseButtonVisible( false );
	SetTitleBarVisible( false );

	m_pProfileCard = new MarineProfileCard( this, "MarineProfileCard", false );
	m_pChangeMarineButton = new ImageButton( this, "ChangeMarineButton", "" );
	m_pChangeMarineButton->SetCommand( new KeyValues( "Command", "command", "ChangeMarine" ) );
	m_pChangeMarineButton->AddActionSignalTarget( this );
	m_pChangeMarineButton->SetContentAlignment( vgui::Label::a_center );
	m_pChangeMarineButton->SetZPos( 2 );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );
	
	SetMouseInputEnabled( true );
	
	if ( !ASWPersistentMarines() )
		return;
}

PersistentMenuPanel::~PersistentMenuPanel()
{

}

void PersistentMenuPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetProportional( true );
	LoadControlSettings( "resource/UI/PersistentMenuPanel.res" );
}

void PersistentMenuPanel::PerformLayout()
{
	BaseClass::PerformLayout();
}

bool IsInLevel()
{
	const char *levelName = engine->GetLevelName();
	if (levelName && levelName[0] && !engine->IsLevelMainMenuBackground())
	{
		return true;
	}
	return false;
}

void PersistentMenuPanel::OnTick()
{
	BaseClass::OnTick();

	if ( !asw_persistent_marines.GetBool() || IsInLevel() || !ASWPersistentMarines() )
	{
		SetVisible( false );
		return;
	}

	if ( !IsVisible() )
	{
		SetVisible( true );
		InvalidateLayout( false, true );
	}
	

	CASW_Marine_Profile *pProfile = ASWPersistentMarines()->GetCurrentPersistentMarine();
	m_pProfileCard->SetMarineProfile( pProfile );
}

void PersistentMenuPanel::OnCommand( const char *command )
{
	if ( !stricmp( command, "ChangeMarine" ) )
	{
		ASWPersistentMarines()->GenerateRecruits();

		// Launch panel for recruiting/selecting persistent marine
		engine->ClientCmd( "asw_show_persistent_list" );
	}
	else
	{
		BaseClass::OnCommand( command );
	}
}