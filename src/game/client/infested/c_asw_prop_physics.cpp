//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//
#include "cbase.h"
#include "model_types.h"
#include "vcollide.h"
#include "vcollide_parse.h"
#include "solidsetdefaults.h"
#include "bone_setup.h"
#include "engine/ivmodelinfo.h"
#include "physics.h"
#include "view.h"
#include "c_asw_prop_physics.h"
#include "tier0/vprof.h"
#include "ivrenderview.h"
#include "c_asw_egg.h"
#include "baseparticleentity.h"
#include "asw_util_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Prop_Physics, DT_ASW_Prop_Physics, CASW_Prop_Physics)
	RecvPropBool( RECVINFO( m_bIsAimTarget ) ),
	RecvPropBool( RECVINFO( m_bOnFire ) ),
END_RECV_TABLE()

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
C_ASW_Prop_Physics::C_ASW_Prop_Physics( void )
	: IASW_Client_Aim_Target( false )
{
	m_bClientOnFire = false;
	m_flAimTargetRadius = 30;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
C_ASW_Prop_Physics::~C_ASW_Prop_Physics( void )
{
	UpdateFireEmitters();
}



// asw - potentially add the prop as an autoaim target
void C_ASW_Prop_Physics::OnDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnDataChanged( updateType );

	if ( updateType == DATA_UPDATE_CREATED )
	{
		if (m_bIsAimTarget && !m_bMadeAimTarget)
		{
			IASW_Client_Aim_Target::Add( this );
			m_bMadeAimTarget = true;

			// for calculating the aim target radius
			Vector vecSurroundMins, vecSurroundMaxs;
			vecSurroundMins = CollisionProp()->OBBMins();
			vecSurroundMaxs = CollisionProp()->OBBMaxs();

			m_flAimTargetRadius = (((vecSurroundMaxs.x - vecSurroundMins.x) + (vecSurroundMaxs.y - vecSurroundMins.y)) / 2) / 2;
			//(vecSurroundMaxs.z - vecSurroundMins.z)
		}
	}

	UpdateFireEmitters();
}

void C_ASW_Prop_Physics::UpdateFireEmitters()
{
	bool bOnFire = (m_bOnFire && !IsEffectActive(EF_NODRAW));
	if (bOnFire != m_bClientOnFire)
	{
		m_bClientOnFire = bOnFire;
		if (m_bClientOnFire)
		{
			if ( !m_pBurningEffect )
			{
				m_pBurningEffect = UTIL_ASW_CreateFireEffect( this );
			}
			EmitSound( "ASWFire.BurningFlesh" );
		}
		else
		{
			if ( m_pBurningEffect )
			{
				ParticleProp()->StopEmission( m_pBurningEffect );
				m_pBurningEffect = NULL;
			}
			StopSound("ASWFire.BurningFlesh");
			if ( C_BaseEntity::IsAbsQueriesValid() )
				EmitSound("ASWFire.StopBurning");
		}
	}
}

void C_ASW_Prop_Physics::UpdateOnRemove( void )
{
	BaseClass::UpdateOnRemove();
	m_bOnFire = false;
	UpdateFireEmitters();
}