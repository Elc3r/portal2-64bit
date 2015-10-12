//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "soundenvelope.h"
#include "Sprite.h"
#include "physics.h"
#include "c_asw_hopper_mine.h"
#include "particle_parse.h"
#include "asw_gamerules.h"
#include "asw_util_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

enum
{
	HOPMINE_STATE_DORMANT = 0,
	HOPMINE_STATE_DEPLOY,		// Try to lock down and arm
	HOPMINE_STATE_CAPTIVE,		// Held in the physgun
	HOPMINE_STATE_ARMED,		// Locked down and looking for targets
	HOPMINE_STATE_DETECTED,		// I've detected an enemy in range
	HOPMINE_STATE_TRIGGERED,	// No turning back. I'm going to explode when I touch something.
	HOPMINE_STATE_LAUNCHED,	// Similar. Thrown from physgun.
};

IMPLEMENT_CLIENTCLASS_DT( C_ASW_HopperMine, DT_ASW_HopperMine, CASW_HopperMine )
	RecvPropInt( RECVINFO( m_iMineState )),
	RecvPropFloat( RECVINFO( m_flRadius )),
	RecvPropFloat( RECVINFO( m_flDamage )),
END_NETWORK_TABLE()

BEGIN_DATADESC( C_ASW_HopperMine )
	DEFINE_FIELD( m_iMineState, FIELD_INTEGER ),
	DEFINE_FIELD( m_flRadius, FIELD_FLOAT ),
	DEFINE_FIELD( m_flDamage, FIELD_FLOAT ),
END_DATADESC()

C_ASW_HopperMine::C_ASW_HopperMine()
{
	//SetPredictionEligible( true );
	m_iMineState = 0;
	m_flRadius = 120;
	m_flDamage = 140;
}


C_ASW_HopperMine::~C_ASW_HopperMine()
{
	if ( m_hEffects )
	{
		ParticleProp()->StopEmissionAndDestroyImmediately( m_hEffects );
		m_hEffects = NULL;
	}
}

void C_ASW_HopperMine::OnDataChanged( DataUpdateType_t type )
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

	UpdateEffects();
}

//---------------------------------------------------------
//---------------------------------------------------------
void C_ASW_HopperMine::UpdateEffects( void )
{
	//m_iMineState = iState;
	if ( !m_hEffects )
		m_hEffects = ParticleProp()->Create( "hopper_mine_fx", PATTACH_ABSORIGIN_FOLLOW, -1, Vector( 0, 0, 10 ) );
	
	if ( m_hEffects )
	{
		switch( m_iMineState )
		{
		case HOPMINE_STATE_DORMANT:
			// off
			m_hEffects->SetControlPoint( 1, Vector( 0, 0, 0 ) );
			m_hEffects->SetControlPoint( 2, Vector( 0, 0, 0 ) );
			//UpdateLight( false, 0, 0, 0, 0 );
			break;

		case HOPMINE_STATE_CAPTIVE:
			// not used
			//UpdateLight( true, 0, 0, 255, 190 );
			break;

		case HOPMINE_STATE_DEPLOY:
			// setting up (blue, no ring)
			m_hEffects->SetControlPoint( 1, Vector( 0, 0, 255 ) );
			m_hEffects->SetControlPoint( 2, Vector( 0, 0, 0 ) );
			//UpdateLight( true, 0, 0, 255, 190 );
			break;

		case HOPMINE_STATE_ARMED:
			// searching (green glow, red ring)
			m_hEffects->SetControlPoint( 1, Vector( 0, 255, 0 ) );
			m_hEffects->SetControlPoint( 2, Vector( m_flRadius, 255, 0 ) );
			//UpdateLight( false, 0, 255, 0, 255 );
			break;

		case HOPMINE_STATE_DETECTED:
			// found poetntial enemy (red glow, red ring)
			m_hEffects->SetControlPoint( 1, Vector( 255, 0, 0 ) );
			m_hEffects->SetControlPoint( 2, Vector( m_flRadius, 255, 0 ) );
			//UpdateLight( false, 255, 0, 0, 255 );
			break;

		case HOPMINE_STATE_TRIGGERED:
			// about to go off (red glow, ring off)
			m_hEffects->SetControlPoint( 1, Vector( 255, 0, 0 ) );
			m_hEffects->SetControlPoint( 2, Vector( 0, 0, 0 ) );
			//UpdateLight( true, 255, 0, 0, 255 );
			break;

		case HOPMINE_STATE_LAUNCHED:
			// blast off (red glow, ring off, trail ON)
			m_hEffects->SetControlPoint( 1, Vector( 255, 0, 0 ) );
			m_hEffects->SetControlPoint( 2, Vector( 0, 0, 0 ) );
			//UpdateLight( true, 255, 0, 0, 255 );
			break;

		default:
			DevMsg("**Unknown Mine State: %d\n", m_iMineState );
			break;
		}
	}
}

