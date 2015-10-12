//====== Copyright c 1996-2007, Valve Corporation, All rights reserved. =======//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#include "client_pch.h"

#include <vgui/isystem.h>
#include <vgui/isurface.h>
#include <vgui/ivgui.h>
#include <keyvalues.h>

#include <vgui_controls/buildgroup.h>
#include <vgui_controls/tooltip.h>
#include <vgui_controls/textimage.h>
#include <vgui_controls/checkbutton.h>
#include <vgui_controls/label.h>
#include <vgui_controls/propertysheet.h>
#include <vgui_controls/fileopendialog.h>
#include <vgui_controls/progressbar.h>
#include <vgui_controls/slider.h>
#include <vgui_controls/controls.h>
#include <vgui_controls/textentry.h>
#include <vgui_controls/listviewpanel.h>
#include <vgui/iinput.h>

#include "filesystem.h"

#include "cl_txviewpanel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;


TxViewPanel *g_pTxViewPanel = NULL;

void TxViewPanel::Install( vgui::Panel *parent )
{
	if ( g_pTxViewPanel )
		return;

	g_pTxViewPanel = new TxViewPanel( parent );
	Assert( g_pTxViewPanel );
}

TxViewPanel::TxViewPanel( vgui::Panel *parent ) : vgui::Frame( parent, "TxViewPanel" )
{
	m_pRefresh = new vgui::Button( this, "Refresh", "Refresh" );
	m_pView = new vgui::ListViewPanel( this, "Textures" );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 0 );

	LoadControlSettings( "Resource\\TxViewPanel.res" );

	SetVisible( false );
	SetSizeable( true );
	SetMoveable( true );
}

TxViewPanel::~TxViewPanel()
{
	;
}

void TxViewPanel::OnTick()
{
	BaseClass::OnTick();

	if ( !IsVisible() )
		return;

	;
}

void TxViewPanel::OnCommand( const char *command )
{
	if ( !Q_strcasecmp( command, "refresh" ) )
	{
		;
	}
	else
	{
		BaseClass::OnCommand( command );
	}
}

void TxViewPanel::OnMessage( const KeyValues *params, vgui::VPANEL fromPanel )
{
	BaseClass::OnMessage( params, fromPanel );
}

void TxViewPanel::OnFileSelected( const char *fullpath )
{
	if ( !fullpath || !fullpath[0] )
		return;

	;
}

void TxView_f()
{
	if ( !g_pTxViewPanel )
		return;

	if ( g_pTxViewPanel->IsVisible() )
	{
		g_pTxViewPanel->Close();
	}
	else
	{
		g_pTxViewPanel->Activate();
	}
}

// static ConCommand txview( "txview", TxView_f, "Show/hide the internal texture viewer.", FCVAR_DONTRECORD );
