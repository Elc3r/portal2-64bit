//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Entity that propagates general data needed by clients for every player.
//
// $NoKeywords: $
//=============================================================================//

#ifndef C_DOTA_PLAYER_RESOURCE_H
#define C_DOTA_PLAYER_RESOURCE_H
#ifdef _WIN32
#pragma once
#endif

#include "shareddefs.h"
#include "c_playerresource.h"
#include "GameEventListener.h"

class C_DOTA_PlayerResource : public C_PlayerResource, public CGameEventListener
{
	DECLARE_CLASS( C_DOTA_PlayerResource, C_PlayerResource );
public:
	DECLARE_CLIENTCLASS();

					C_DOTA_PlayerResource();
	virtual			~C_DOTA_PlayerResource();

	virtual void OnDataChanged(DataUpdateType_t updateType);

	Color		GetPlayerColor( CBaseEntity *pPlayer );
	Color		GetPlayerColor( int iIndex );
	const char	*GetPlayerSelectedHero( int iIndex );

	int			GetKills( int index );
	int			GetDeaths( int index );
	int			GetAssists( int index );

	int			GetGold( int index );
	int			GetLevel( int index );
	int			GetRespawnSeconds( int index );

	bool		IsHeroSelected( const char *pHeroname );

	void		SetSelectedHero( int iIndex, const char *pHeroName );

	bool		HasPickedHero( int iIndex );

	void FireGameEvent( IGameEvent * event );

	void		TeamChanged( void );

private:

	char	m_iszSelectedHero[MAX_PLAYERS+1][MAX_PATH];
	int		m_iPlayerTeamSlot[MAX_PLAYERS+1];
	Color	m_PlayerColors[MAX_PLAYERS+1];
	int		m_iKills[MAX_PLAYERS+1];
	int		m_iDeaths[MAX_PLAYERS+1];
	int		m_iAssists[MAX_PLAYERS+1];
	int		m_iGold[MAX_PLAYERS+1];
	int		m_iLevel[MAX_PLAYERS+1];
	int     m_iRespawnSeconds[MAX_PLAYERS+1];

};

extern C_DOTA_PlayerResource *g_pDOTAPlayerResource;

#endif // C_DOTA_PLAYER_RESOURCE_H
