//======= Copyright (c) 1996-2009, Valve Corporation, All rights reserved. ======
//
// asw_effectvolume_shared.h
//
// Purpose: This entity is spawned by code to leave behind some sort of weapon
//          effect (electricity, radiation, etc). It's derived from the 
//			weapon_effectvolume, but does not retain a pointer to the marine or 
//			weapon; instead, all of its attributes are set at creation time.
//
//			This file contains the server-specific code.
//
//
//===============================================================================

#include "cbase.h"
#include "asw_effectvolume_shared.h"
#include "asw_shareddefs.h"
#include "asw_marine_skills.h"
#include "asw_marine_profile.h"
#include "asw_persistent_items.h"
#include "asw_gamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define SQRT2 (1.4142135623730950488016887242097f)

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


// EFF_DAMAGE_INTERVAL - how frequently we apply effects to entities inside our volume
static const float EFF_DAMAGE_INTERVAL = 1.0f;

// ASW_RAD_DAMAGE - radiation damage
static const float RAD_DAMAGE = 10.0f;

// ASW_SCORCH_DAMAGE - radiation damage
static const float ASW_SCORCH_DAMAGE = 40.0f;	// dps

// ASW_ELECTRICITY_DAMAGE - electrical damage
static const float ELECTRICITY_DAMAGE = 5.0f;

// ASW_WEV_FF_SCALE - friendly fire scale on effect volume damege
static const float FF_SCALE = 0.5;


CASW_EffectVolume::CASW_EffectVolume()
{
	m_nEffectType = 0;
	m_flDieTime = 0.0f;
	m_flNextBurnEffectTime = 0;
	m_flHoverBurnZPos = 0;
}

void CASW_EffectVolume::Spawn( void )
{
	BaseClass::Spawn();

	// make us invisible, a cube, non solid, but still firing touch triggers
	AddEffects( EF_NODRAW );
	SetSolid( SOLID_BBOX );

	SetNextThink( gpGlobals->curtime );

	SetNextClientThink( gpGlobals->curtime );
}

//
// ==================================== Client-only Portion ====================================
//
void CASW_EffectVolume::ClientThink()
{
	if ( m_nEffectType & ASW_WEV_SCORCH )
	{
		Vector vecOrigin = GetAbsOrigin();
		if ( m_flHoverBurnZPos == 0 )
			m_flHoverBurnZPos = vecOrigin.z; 

		if ( gpGlobals->curtime > m_flNextBurnEffectTime )
		{
			// attach some burning effect
			if ( !m_pEffect )
			{
				m_pEffect = ParticleProp()->Create( "immolate_hover_main", PATTACH_ABSORIGIN_FOLLOW );
				ParticleProp()->AddControlPoint( m_pEffect, 1, this, PATTACH_CUSTOMORIGIN );
				m_pEffect->SetControlPointEntity( 1, this );
			}
			
			if ( m_pEffect )
			{
				m_pEffect->SetControlPoint( 0, vecOrigin );

				// trace down to set the end of the effect
				trace_t tr;
				UTIL_TraceHull( vecOrigin + Vector( 0, 0, -10.0f ),
					vecOrigin + Vector( 0, 0, -300.0f ),
					Vector(-16,-16,0), Vector(16,16,0),
					MASK_PLAYERSOLID_BRUSHONLY,
					this,
					COLLISION_GROUP_NONE,
					&tr );

				m_flHoverBurnZPos = tr.endpos.z + 16;
			}
			m_flNextBurnEffectTime = gpGlobals->curtime + 0.1f;
		}

		if ( m_pEffect )
		{
			m_pEffect->SetControlPoint( 1, Vector( vecOrigin.x, vecOrigin.y, m_flHoverBurnZPos ) ); // - GetAbsOrigin()
		}
		SetNextClientThink( CLIENT_THINK_ALWAYS );
	}
	else if( !m_pEffect )
	{
		if ( m_nEffectType & ASW_WEV_ELECTRIC_BIG )
		{
			m_pEffect = ParticleProp()->Create( "electric_field_ground", PATTACH_ABSORIGIN );
			if ( m_pEffect )
			{
				m_pEffect->SetControlPoint( 0, GetAbsOrigin() );
				m_pEffect->SetControlPoint( 1, GetAbsOrigin() );
				m_pEffect->SetControlPoint( 2, Vector( SQRT2 * 128, 0, 0 ) );
			}
		}
	}
}
