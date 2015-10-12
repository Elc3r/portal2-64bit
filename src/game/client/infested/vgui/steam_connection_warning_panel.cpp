#include "cbase.h"
#include <vgui_controls/CircularProgressBar.h>
#include <vgui_controls/Label.h>
#include "steam_connection_warning_panel.h"
#include <vgui/IVgui.h>
#include "vprof.h"
#if !defined(NO_STEAM)
#include "steam/ISteamUserItems.h"
#include "steam/steam_api.h"
#endif
#include "item_inventory.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_debug_tooltips;

CSteam_Connection_Warning_Panel::CSteam_Connection_Warning_Panel( vgui::Panel *parent ) :
	BaseClass( parent, "SteamWarningPanel" )
{
	VPROF("CSteam_Connection_Warning_Panel ctor");

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);

	m_pSpinningCircle = new vgui::CircularProgressBar( this, "SpinningCircle" );
	m_pSpinningCircle->SetFgImage( "hud/LoadingCircle" );
	m_pWarningLabel = new vgui::Label( this, "WarningLabel", "" );
	m_pSteamWarningBackground = new vgui::Panel( this, "SteamWarningBackground" );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 1000 );
}

void CSteam_Connection_Warning_Panel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	LoadControlSettings( "resource/UI/SteamConnectionWarning.res" );

	SetVisible( false );
}

void CSteam_Connection_Warning_Panel::PerformLayout()
{
	BaseClass::PerformLayout();

	// position in upper right corner of screen
	SetPos( ScreenWidth() - ( GetWide() + 5 ), 0 );
}

void CSteam_Connection_Warning_Panel::OnTick()
{
#if !defined(NO_STEAM)
	bool bValidSteamConnection = SteamClient() && SteamUserItems();
	SetVisible( !bValidSteamConnection );
#else
	SetVisible( true );
#endif
}

void CSteam_Connection_Warning_Panel::OnThink()
{
	float flProgress = Plat_FloatTime() - ( (int) Plat_FloatTime() );
	m_pSpinningCircle->SetProgress( flProgress );
}