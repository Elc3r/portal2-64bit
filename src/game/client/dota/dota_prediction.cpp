//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "prediction.h"
#include "c_baseplayer.h"
#include "dota_gamemovement.h"
#include "c_dota_player.h"
#include "dota_in_main.h"
#include "dota_gamerules.h"


static CMoveData g_MoveData;
CMoveData *g_pMoveData = &g_MoveData;

extern IGameMovement *g_pGameMovement;


class CDOTAPrediction : public CPrediction
{
DECLARE_CLASS( CDOTAPrediction, CPrediction );

public:
	virtual void	SetupMove( C_BasePlayer *player, CUserCmd *ucmd, IMoveHelper *pHelper, CMoveData *move );
	virtual void	FinishMove( C_BasePlayer *player, CUserCmd *ucmd, CMoveData *move );
	virtual void	RunCommand( C_BasePlayer *player, CUserCmd *ucmd, IMoveHelper *moveHelper );

private:

};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDOTAPrediction::SetupMove( C_BasePlayer *player, CUserCmd *ucmd, IMoveHelper *pHelper, 
	CMoveData *move )
{
	// Call the default SetupMove code.
	BaseClass::SetupMove( player, ucmd, pHelper, move );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CDOTAPrediction::FinishMove( C_BasePlayer *player, CUserCmd *ucmd, CMoveData *move )
{
	// Call the default FinishMove code.
	BaseClass::FinishMove( player, ucmd, move );
}

//-----------------------------------------------------------------------------
// Purpose: Predicts a single movement command for player
// Input  : *moveHelper - 
//			*player - 
//			*u - 
//-----------------------------------------------------------------------------
void CDOTAPrediction::RunCommand( C_BasePlayer *player, CUserCmd *ucmd, IMoveHelper *moveHelper )
{
#if !defined( NO_ENTITY_PREDICTION )

#if defined( _DEBUG )
	char sz[ 32 ];
	Q_snprintf( sz, sizeof( sz ), "runcommand%04d", ucmd->command_number );
	PREDICTION_TRACKVALUECHANGESCOPE( sz );
#endif
	StartCommand( player, ucmd );

	C_DOTAPlayer *pDOTAPlayer = ToDOTAPlayer( player );

	if ( pDOTAPlayer == NULL )
		return;

	// Set globals appropriately
	gpGlobals->curtime		= player->m_nTickBase * TICK_INTERVAL;
	gpGlobals->frametime	= TICK_INTERVAL;

	// Add and subtract buttons we're forcing on the player
	ucmd->buttons |= player->m_afButtonForced;
	// ucmd->buttons &= ~player->m_afButtonDisabled; // MAY WANT TO DO THIS LATER!!!

	g_pGameMovement->StartTrackPredictionErrors( player );
	// Latch in impulse.
	if ( ucmd->impulse )
	{
		player->m_nImpulse = ucmd->impulse;
	}

	// Get button states
	player->UpdateButtonState( ucmd->buttons );


	player->SetLocalViewAngles( ucmd->viewangles );

	g_pMoveData->m_vecAngles = ucmd->viewangles;

	CheckMovingGround( player, gpGlobals->frametime );

	// Call standard client pre-think
	RunPreThink( player );

	// Call Think if one is set
	RunThink( player, TICK_INTERVAL );

	// Setup input.
	SetupMove( player, ucmd, moveHelper, g_pMoveData );

	if ( pDOTAPlayer->GetMoveType() == MOVETYPE_NOCLIP )
	{
		g_pGameMovement->ProcessMovement( player, g_pMoveData );
	}
	else
	{
		CDOTAGameMovement *gm = dynamic_cast< CDOTAGameMovement * >( g_pGameMovement );

		if ( gm )
		{
			gm->PerformCameraMovement( ucmd->forwardmove, ucmd->sidemove, g_pMoveData );
		}
	}

	

	FinishMove( player, ucmd, g_pMoveData );

	// Let server invoke any needed impact functions
	moveHelper->ProcessImpacts();

	RunPostThink( player );
	g_pGameMovement->FinishTrackPredictionErrors( player );
	FinishCommand( player );

	player->m_nTickBase++;
#endif
}

// Expose interface to engine
static CDOTAPrediction g_Prediction;

EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CSDKPrediction, IPrediction, VCLIENT_PREDICTION_INTERFACE_VERSION, g_Prediction );

CPrediction *prediction = &g_Prediction;

