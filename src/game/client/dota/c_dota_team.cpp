//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Client side C_CSTeam class
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "engine/IEngineSound.h"
#include "hud.h"
#include "recvproxy.h"
#include "c_dota_team.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


IMPLEMENT_CLIENTCLASS_DT(C_DOTATeam, DT_DOTATeam, CDOTATeam)
END_RECV_TABLE()

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
C_DOTATeam::C_DOTATeam()
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
C_DOTATeam::~C_DOTATeam()
{
}

int C_DOTATeam::GetPlayerTeamSlot( int iIndex )
{
	for( int i = 0; i < m_aPlayers.Count(); i++ )
	{
		if ( GetPlayer(i)->entindex() == iIndex )
			return i + 1;
	}
	
	return 1;
}