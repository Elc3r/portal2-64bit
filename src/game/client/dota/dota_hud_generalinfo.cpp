//=========== Copyright © Valve Corporation, All rights reserved. =============//
//
//
//
//=============================================================================//
#include "cbase.h"
#include <vgui_controls\HTML.h>
#include <filesystem.h>
#include "ienginevgui.h"
#include "iclientmode.h"
#include "dota_hud_generalinfo.h"
#include "c_dota_player.h"

CDOTAHUDGeneralInfo *s_pGeneralInfoPanel = NULL;

CDOTAHUDGeneralInfo *GeneralInfoPanel()
{
	return s_pGeneralInfoPanel;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pData - 
//			*pszToken - 
//			nSizeofToken - 
// Output : const char
//-----------------------------------------------------------------------------
const char *UTIL_Parse( const char *pData, char *pszToken, int nSizeofToken )
{
	pData = engine->ParseFile( pData, pszToken, nSizeofToken );
	return pData;
}

#define DOTA_HTML_START_PAGE	"quickstarts\\qs_front.html"

//-----------------------------------------------------------------------------
// Purpose: Constructor.
//-----------------------------------------------------------------------------
CDOTAHUDGeneralInfo::CDOTAHUDGeneralInfo( Panel *parent ) : BaseClass( parent, "HUDDotaGeneralInfo" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFileEx( enginevgui->GetPanel( PANEL_CLIENTDLL ), "resource/ClientScheme.res", "ClientScheme" );
	SetScheme( scheme );
	SetProportional( true );

	// Don't start open.
	m_bOpen = false;

	// Setup the html part of the panel.
	m_pHTMLPanel = new vgui::HTML( this, "HudDOTAGeneralInfo_HTML" );
	m_pHTMLPanel->SetVisible( false );

	char szGamePath[MAX_PATH];
	g_pFullFileSystem->GetSearchPath( "MOD", false, szGamePath, sizeof( szGamePath ) );
	V_snprintf( m_szHTMLPage, sizeof( m_szHTMLPage ), "file://%s%s", szGamePath, DOTA_HTML_START_PAGE );
}


//-----------------------------------------------------------------------------
// Purpose: Destructor.
//-----------------------------------------------------------------------------
CDOTAHUDGeneralInfo::~CDOTAHUDGeneralInfo()
{
	if ( m_pHTMLPanel )
	{
		m_pHTMLPanel->MarkForDeletion();
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure
//-----------------------------------------------------------------------------
void CDOTAHUDGeneralInfo::OpenPanel()
{
	// Make the panel visible.
	if ( !s_pGeneralInfoPanel )
		return;

	ShowPanel( true );
	SetOpen( true );

	// HACK - no panel is HTML.
	m_pHTMLPanel->OpenURL( m_szHTMLPage, "", true );

	// Make the panel visible.
	m_pHTMLPanel->SetVisible( true );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDOTAHUDGeneralInfo::ClosePanel()
{
	// HACK - no panel is HTML.
	m_pHTMLPanel->SetVisible( false );

	// Make the panel invisible.
	ShowPanel( false );
	SetOpen( false );
}

//-----------------------------------------------------------------------------
// Purpose: On URL changed handler
//-----------------------------------------------------------------------------
void CDOTAHUDGeneralInfo::OnURLChanged( const char *url )
{
	V_strncpy( m_szHTMLPage, url, sizeof( m_szHTMLPage ) );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDOTAHUDGeneralInfo::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	LoadControlSettings( "Resource/UI/HUD_GeneralInfo.res" );
	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( true );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDOTAHUDGeneralInfo::ShowPanel( bool bShow )
{
	SetMouseInputEnabled( bShow );
	SetKeyBoardInputEnabled( bShow );
	SetVisible( bShow );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : code - 
//-----------------------------------------------------------------------------
void CDOTAHUDGeneralInfo::OnKeyCodeTyped( vgui::KeyCode code )
{
	if ( code == KEY_F5 )
	{
		ToggleShow();
	}
	else
	{
		BaseClass::OnKeyCodeTyped( code );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void CDOTAHUDGeneralInfo::ToggleShow()
{
	// Toggle panel opened/closed.
	if ( !s_pGeneralInfoPanel->IsOpen() )
	{
		s_pGeneralInfoPanel->OpenPanel();
	}
	else
	{
		s_pGeneralInfoPanel->ClosePanel();
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : keynum - 
// Output : Returns true on success, false on failure
//-----------------------------------------------------------------------------
bool CheckGeneralInfoPanel( int nDown, ButtonCode_t keynum )
{
	if ( !s_pGeneralInfoPanel )
	{
		s_pGeneralInfoPanel = vgui::SETUP_PANEL( new CDOTAHUDGeneralInfo( NULL ) );
		s_pGeneralInfoPanel->InvalidateLayout( false, true );
	}

	if ( keynum == KEY_F5 && nDown == 1 )
	{
		s_pGeneralInfoPanel->ToggleShow();
		return true;
	}

	return false;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : &args - 
//-----------------------------------------------------------------------------
void DOTA_GeneralInfoPanel( const CCommand &args )
{
	if ( !s_pGeneralInfoPanel )
	{
		s_pGeneralInfoPanel = vgui::SETUP_PANEL( new CDOTAHUDGeneralInfo( NULL ) );
		s_pGeneralInfoPanel->InvalidateLayout( false, true );
	}

	// Get the local player.
	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();
	if ( !pPlayer )
		return;

	s_pGeneralInfoPanel->ToggleShow();
}

ConCommand dota_generalinfo_panel( "dota_generalinfo_panel", DOTA_GeneralInfoPanel, "In game DOTA general information (HTML)panel.\n" );
