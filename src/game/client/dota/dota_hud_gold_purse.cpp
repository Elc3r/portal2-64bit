//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"
#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "ienginevgui.h"
#include "hudelement.h"
#include <vgui/ILocalize.h>
#include <vgui/ISurface.h>
#include <vgui/IVGUI.h>
#include <vgui_controls/EditablePanel.h>
#include "iclientmode.h"
#include "dota_in_main.h"
#include "in_buttons.h"
#include "c_dota_player.h"
#include "clientmode_dota.h"
#include "c_dota_npc_base.h"
#include "c_dota_npc_hero.h"
#include "filesystem.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudDOTAGoldPurse : public CHudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAGoldPurse, vgui::EditablePanel );

public:
	CHudDOTAGoldPurse( const char *pElementName );

	virtual bool ShouldDraw( void );
	//	virtual void FireGameEvent( IGameEvent * event );
	virtual void Paint( void );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnTick( void );
	virtual void OnCommand( const char* command );
};

DECLARE_HUDELEMENT( CHudDOTAGoldPurse );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDOTAGoldPurse::CHudDOTAGoldPurse( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudDOTAGoldPurse" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::SETUP_PANEL( this );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAGoldPurse::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/GoldUI.res" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudDOTAGoldPurse::ShouldDraw( void )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return false;

	if ( !C_DOTAPlayer::GetLocalDOTAPlayer()->GetAssignedHero() )
		return false;

	return true; 
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAGoldPurse::Paint( void )
{
	// fill the screen
	int iWidth, iTall;
	GetSize(iWidth, iTall);
	SetSize( iWidth, iTall );

	BaseClass::Paint();
}

void CHudDOTAGoldPurse::OnTick( void )
{
	C_DOTAPlayer *pDotaPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( pDotaPlayer == NULL )
		return;

	char szGold[512];
	Q_snprintf( szGold, sizeof( szGold ), "%d", pDotaPlayer->GetGoldInPurse() );

	SetDialogVariable( "goldlabeltext", szGold );
}

void CHudDOTAGoldPurse::OnCommand( const char* command )
{
	C_DOTAPlayer *pDotaPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( pDotaPlayer == NULL )
		return;

	if ( pDotaPlayer->m_ActiveClickBehavior == DOTA_CLICK_BEHAVIOR_DROP_ITEM )
	{
		if ( pDotaPlayer->ProcessItemSell() )
		{
			pDotaPlayer->m_ActiveClickBehavior = DOTA_CLICK_BEHAVIOR_NONE;
		}
	}
	else
	{
		engine->ClientCmd( command );
	}
}