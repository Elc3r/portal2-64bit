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
#include "clientmode_dota.h"
#include "filesystem.h"
#include "coordsize.h"
#include "viewrender.h"
#include "dota_main_profile.h"
#include "steam/steam_api.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;


CDOTAProfilePanel::CDOTAProfilePanel() : BaseClass( NULL, "DOTAProfilePanel" )
{
	SetScheme( "ClientScheme" );
	vgui::SETUP_PANEL( this );
}
//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDOTAProfilePanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/HUD_Profile.res");

	m_pModel = (CDOTA_Model_Panel*)FindChildByName( "ProfileLastPlayedModel" );
	m_pAvatarImagePanel = (CAvatarImagePanel*)FindChildByName( "Avatar" );

	UpdateModel();

	if ( steamapicontext->SteamUser() && steamapicontext->SteamFriends() )
	{
		const char *pszName = steamapicontext->SteamFriends()->GetFriendPersonaName( steamapicontext->SteamUser()->GetSteamID() );
		SetDialogVariable( "playername", pszName );

		if ( m_pAvatarImagePanel )
		{
			CSteamID id = steamapicontext->SteamUser()->GetSteamID();
			m_pAvatarImagePanel->SetAvatarBySteamID( &id );

			int wide, tall;
			m_pAvatarImagePanel->GetSize( wide, tall );
			((CAvatarImage*)m_pAvatarImagePanel->GetImage())->SetAvatarSize( wide, tall );
			((CAvatarImage*)m_pAvatarImagePanel->GetImage())->SetPos( -AVATAR_INDENT_X, -AVATAR_INDENT_Y );
		}
	}
}

void CDOTAProfilePanel::UpdateModel( void )
{
	if ( m_pModel == NULL )
		return;

	if ( RandomInt( 1, 10 ) != 1 )
	{
		m_pModel->SetModel( "models/heroes/pudge/pudge.mdl", 90 );
		m_pModel->SetModelAnim( "ACT_DOTA_IDLE" );
	}
	else
	{
		m_pModel->SetModel( "models/npc_minions/draft_ranged_minion_bad.mdl", 90 );
		m_pModel->SetModelAnim( "ACT_MELEE_ATTACK_SWING" );
	}
	
	
}
