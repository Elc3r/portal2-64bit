//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Entity that propagates general data needed by clients for every player.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "c_dota_player_resource.h"
#include "c_team.h"
#include "gamestringpool.h"
#include <vgui_controls/Panel.h>
#include <vgui/isurface.h>
#include <vgui/ILocalize.h>
#include <vgui/IScheme.h>
#include "dota_shareddefs.h"
#include "c_dota_player.h"
#include "c_dota_team.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

void RecvProxy_SelectedHero( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	RecvProxy_StringToString( pData, pStruct, pOut );

	IGameEvent *pEvent = gameeventmanager->CreateEvent( "dota_player_update_hero_selection" );
	if ( pEvent )
	{
		gameeventmanager->FireEventClientSide( pEvent );
	}
}


IMPLEMENT_CLIENTCLASS_DT(C_DOTA_PlayerResource, DT_DOTA_PlayerResource, CDOTA_PlayerResource )
	RecvPropArray3( RECVINFO_ARRAY( m_iszSelectedHero ), RecvPropString( RECVINFO( m_iszSelectedHero[0]), 0, RecvProxy_SelectedHero ) ),
	RecvPropArray3( RECVINFO_ARRAY( m_iPlayerTeamSlot ), RecvPropInt( RECVINFO( m_iPlayerTeamSlot[0]) ) ),
	RecvPropArray3( RECVINFO_ARRAY(m_iKills), RecvPropInt( RECVINFO(m_iKills[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iDeaths), RecvPropInt( RECVINFO(m_iDeaths[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iAssists), RecvPropInt( RECVINFO(m_iAssists[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iRespawnSeconds), RecvPropInt( RECVINFO(m_iRespawnSeconds[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iGold), RecvPropInt( RECVINFO(m_iGold[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iLevel), RecvPropInt( RECVINFO(m_iLevel[0]))),
END_RECV_TABLE()

C_DOTA_PlayerResource *g_pDOTAPlayerResource;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
C_DOTA_PlayerResource::C_DOTA_PlayerResource()
{
	g_pDOTAPlayerResource = this;
	ListenForGameEvent( "dota_player_pick_hero" );

	//Cache the player colors so we don't have to go through the scheme every time
	for ( int i = 0; i < MAX_PLAYERS; i++ )
	{
		vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( vgui::scheme()->GetScheme( "ClientScheme" ) );

		char szColorName[512];
		Q_snprintf( szColorName, sizeof( szColorName ), "DOTA.PlayerColor%d", i );

		m_PlayerColors[i] = pScheme->GetColor( szColorName, Color(255,255,255,255) );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
C_DOTA_PlayerResource::~C_DOTA_PlayerResource()
{
	g_pDOTAPlayerResource = NULL;
}

void C_DOTA_PlayerResource::OnDataChanged(DataUpdateType_t updateType)
{
	BaseClass::OnDataChanged( updateType );
}

Color C_DOTA_PlayerResource::GetPlayerColor( int index )
{
	Assert( index >= 0 && index < MAX_PLAYERS );
	return m_PlayerColors[ index ];
}

Color C_DOTA_PlayerResource::GetPlayerColor( CBaseEntity *pPlayer )
{
	if ( pPlayer == NULL )
		return Color(255,255,255,255);


	// Players always see the same colors no matter what team they are on
	if( pPlayer->GetTeamNumber() >= DOTA_TEAM_FIRST && C_DOTAPlayer::GetLocalDOTAPlayer() )
	{
		int iSlot = m_iPlayerTeamSlot[pPlayer->entindex()];

		if ( pPlayer->GetTeamNumber() == DOTA_TEAM_BADGUYS )
		{
			iSlot += 5;
		}

		return m_PlayerColors[iSlot];
	}

	return Color(255,255,255,255);
}

const char	*C_DOTA_PlayerResource::GetPlayerSelectedHero( int iIndex )
{
	return m_iszSelectedHero[iIndex];
}

int C_DOTA_PlayerResource::GetKills( int index )
{
	Assert( index >= 0 && index < MAX_PLAYERS );
	return m_iKills[ index ];
}

int	C_DOTA_PlayerResource::GetDeaths( int index )
{
	Assert( index >= 0 && index < MAX_PLAYERS );
	return m_iDeaths[ index ];
}

int	C_DOTA_PlayerResource::GetAssists( int index )
{
	Assert( index >= 0 && index < MAX_PLAYERS );
	return m_iAssists[ index ];
}

int	C_DOTA_PlayerResource::GetGold( int index )
{
	Assert( index >= 0 && index < MAX_PLAYERS );
	return m_iGold[ index ];
}

int	C_DOTA_PlayerResource::GetLevel( int index )
{
	Assert( index >= 0 && index < MAX_PLAYERS );
	return m_iLevel[ index ];
}

int	C_DOTA_PlayerResource::GetRespawnSeconds( int index )
{
	Assert( index >= 0 && index < MAX_PLAYERS );
	return m_iRespawnSeconds[ index ];
}

bool C_DOTA_PlayerResource::HasPickedHero( int iIndex )
{
	return Q_strlen( m_iszSelectedHero[iIndex] ) > 0;
}

bool C_DOTA_PlayerResource::IsHeroSelected( const char *pHeroname )
{
	char filename[ 512 ];
	Q_StripExtension( pHeroname, filename, sizeof( filename ) );

	for( int i = 1; i < MAX_PLAYERS + 1; i++ )
	{
		if ( FStrEq( m_iszSelectedHero[i], filename ) )
			return true;
	}

	return false;
}

void C_DOTA_PlayerResource::SetSelectedHero( int iIndex, const char *pHeroName )
{
	Q_strncpy( m_iszSelectedHero[iIndex], pHeroName, sizeof ( m_iszSelectedHero[iIndex] ) );
}

void C_DOTA_PlayerResource::FireGameEvent( IGameEvent * event )
{

}

void C_DOTA_PlayerResource::TeamChanged( void )
{
	IGameEvent *pEvent = gameeventmanager->CreateEvent( "dota_player_update_hero_selection" );
	if ( pEvent )
	{
		gameeventmanager->FireEventClientSide( pEvent );
	}
}