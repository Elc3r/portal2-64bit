//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "soundenvelope.h"
#include "Sprite.h"
#include "physics.h"
#include "c_asw_tesla_trap.h"
#include "particle_parse.h"
#include "asw_gamerules.h"
#include "asw_util_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

enum
{
	TESLATRAP_STATE_DORMANT = 0,
	TESLATRAP_STATE_DEPLOY,		// Try to lock down and arm
	TESLATRAP_STATE_CHARGING,		// Held in the physgun
	TESLATRAP_STATE_CHARGED,		// Locked down and looking for targets
};

IMPLEMENT_CLIENTCLASS_DT( C_ASW_TeslaTrap, DT_ASW_TeslaTrap, CASW_TeslaTrap )
	RecvPropInt( RECVINFO( m_iTrapState )),
	RecvPropFloat( RECVINFO( m_flRadius )),
	RecvPropFloat( RECVINFO( m_flDamage )),
	RecvPropFloat( RECVINFO( m_flNextFullChargeTime )),
END_NETWORK_TABLE()

BEGIN_DATADESC( C_ASW_TeslaTrap )
	DEFINE_FIELD( m_iTrapState, FIELD_INTEGER ),
	DEFINE_FIELD( m_flRadius, FIELD_FLOAT ),
	DEFINE_FIELD( m_flDamage, FIELD_FLOAT ),
	DEFINE_FIELD( m_flNextFullChargeTime, FIELD_FLOAT ),
END_DATADESC()

C_ASW_TeslaTrap::C_ASW_TeslaTrap()
{
	//SetPredictionEligible( true );
	m_iTrapState = 0;
	m_flRadius = 120;
	m_flDamage = 140;
	m_flNextFullChargeTime = 0;
}


C_ASW_TeslaTrap::~C_ASW_TeslaTrap()
{
	if ( m_hEffects )
	{
		ParticleProp()->StopEmissionAndDestroyImmediately( m_hEffects );
		m_hEffects = NULL;
	}
}

void C_ASW_TeslaTrap::OnDataChanged( DataUpdateType_t type )
{	
	/*
	bool bPredict = ShouldPredict();
	if (bPredict)
	{
		SetPredictionEligible( true );
	}
	else
	{
		SetPredictionEligible( false );
	}
*/
	BaseClass::OnDataChanged( type );

	if ( type == DATA_UPDATE_CREATED )
	{
		// We want to think every frame.
		SetNextClientThink( CLIENT_THINK_ALWAYS );
	}

	UpdateEffects();
}

void C_ASW_TeslaTrap::ClientThink()
{
	if ( m_hEffects && m_iTrapState == TESLATRAP_STATE_CHARGING )
	{
		// TODO: fix this hardcoded recharge time limit
		// TODO: return this from a function so we don't duplicate in UpdateEffects
		float flAmount = 1.0f - ((m_flNextFullChargeTime - gpGlobals->curtime) / (3.0f * 1.5f) );
		m_hEffects->SetControlPoint( 1, Vector( flAmount, flAmount, 0 ) );
	}
}

//---------------------------------------------------------
//---------------------------------------------------------
void C_ASW_TeslaTrap::UpdateEffects( void )
{
	//m_iTrapState = iState;
	if ( !m_hEffects )
		m_hEffects = ParticleProp()->Create( "tesla_trap_fx", PATTACH_POINT_FOLLOW, "effects" );
	
	if ( m_hEffects )
	{
		switch( m_iTrapState )
		{
		case TESLATRAP_STATE_DORMANT:
			// off
			m_hEffects->SetControlPoint( 1, Vector( 0, 0, 0 ) );
			//UpdateLight( false, 0, 0, 0, 0 );
			break;

		case TESLATRAP_STATE_DEPLOY:
			// setting up (blue, no ring)
			m_hEffects->SetControlPoint( 1, Vector( 0, 0, 0 ) );
			//UpdateLight( true, 0, 0, 255, 190 );
			break;

		case TESLATRAP_STATE_CHARGING:
			{
				// searching (green glow, red ring)
				// TODO: fix this hardcoded recharge time limit
				// 3 seconds hardcoded charge time, plus extra time so the scale pops to full from charging so the state is more obvious
				float flAmount = 1.0f - ((m_flNextFullChargeTime - gpGlobals->curtime) / (3.0f * 1.5f) );
				m_hEffects->SetControlPoint( 1, Vector( flAmount, flAmount, 0 ) );
				//UpdateLight( false, 0, 255, 0, 255 );
				break;
			}

		case TESLATRAP_STATE_CHARGED:
			// found poetntial enemy (red glow, red ring)
			m_hEffects->SetControlPoint( 1, Vector( 1, 1, 0 ) );
			//UpdateLight( false, 255, 0, 0, 255 );
			break;

		default:
			DevMsg("**Unknown Trap State: %d\n", m_iTrapState );
			break;
		}
	}
}

