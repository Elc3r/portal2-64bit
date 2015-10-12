#include "cbase.h"
#include "c_baseentity.h"
#include "c_asw_flock.h"
#include "c_asw_clientragdoll.h"
#include "asw_fx_shared.h"
#include "engine/ivdebugoverlay.h"
#include "model_types.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( ASW_Flock, DT_ASW_Flock )

// void RecvProxy_FlockSimulationTime( const CRecvProxyData *pData, void *pStruct, void *pOut )
// {
// 	C_ASW_Flock *pFlock = ( C_ASW_Flock * )pStruct;
// 	Assert( pOut == &pFlock->m_flFlockSimulationTime );
// 
// 	int t;
// 	int tickbase;
// 	int addt;
// 
// 	// Unpack the data.
// 	addt	= pData->m_Value.m_Int;
// 
// 	// Note, this needs to be encoded relative to packet timestamp, not raw client clock
// 	tickbase = gpGlobals->GetNetworkBase( gpGlobals->tickcount, pFlock->entindex() );
// 
// 	t = tickbase;
// 	//  and then go back to floating point time.
// 	t += addt;				// Add in an additional up to 256 100ths from the server
// 
// 	// center m_flFlockSimulationTime around current time.
// 	while (t < gpGlobals->tickcount - 127)
// 		t += 256;
// 	while (t > gpGlobals->tickcount + 127)
// 		t -= 256;
// 
// 	pFlock->m_flFlockSimulationTime = ( t * TICK_INTERVAL );
// }

BEGIN_NETWORK_TABLE( CASW_Flock, DT_ASW_Flock )
	//RecvPropInt( RECVINFO(m_flFlockSimulationTime), 0, RecvProxy_FlockSimulationTime ),
	RecvPropArray3( RECVINFO_ARRAY(m_iOffsetX), RecvPropInt(RECVINFO(m_iOffsetX[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iOffsetY), RecvPropInt(RECVINFO(m_iOffsetY[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iOffsetZ), RecvPropInt(RECVINFO(m_iOffsetZ[0]))),
	RecvPropArray3( RECVINFO_ARRAY(m_iMemberHealth), RecvPropInt(RECVINFO(m_iMemberHealth[0]))),
	//RecvPropVector( RECVINFO_NAME( m_vecNetworkFlockCenter, m_vecFlockCenter ) ),
	RecvPropVector( RECVINFO( m_vecFlockCenter ) ),
	RecvPropInt( RECVINFO( m_iPositionParity ) ),
	RecvPropInt( RECVINFO( m_iFlockLeaderState ) ),
END_RECV_TABLE()

extern ConVar asw_runner_gib_time;
ConVar asw_flock_draw_center( "asw_flock_draw_center", "0", FCVAR_CHEAT, "Draw flock members at center rather than using individual offsets" );
ConVar asw_flock_shadows( "asw_flock_shadows", "0", FCVAR_CHEAT, "Draw shadows on flock members" );

C_ASW_Flock::C_ASW_Flock()
{
	m_iLastFlockLeaderState = -1;
	InitFlockParams();
	for( int i = 0; i < MAX_FLOCK_MEMBERS; i++ )
	{
		m_vecInterpolatedPosition[ i ].Setup( &m_vecPosition[ i ], LATCH_SIMULATION_VAR );
		m_vecInterpolatedPosition[ i ].SetInterpolationAmount( ASW_FLOCK_INTERPOLATION_TIME );
		m_iLastMemberHealth[ i ] = 0;
	}
	m_vecInterpolatedFlockCenter.Setup( &m_vecFlockCenter, LATCH_SIMULATION_VAR );
	m_vecInterpolatedFlockCenter.SetInterpolationAmount( ASW_FLOCK_INTERPOLATION_TIME );

	m_iPositionParity = 0;
	m_iOldPositionParity = 0;
	//m_flFlockSimulationTime = 0;
}


C_ASW_Flock::~C_ASW_Flock()
{
	
}

void C_ASW_Flock::SpawnClientSideEffects()
{
	ParticleProp()->Create( "meatbug_death", PATTACH_POINT, "attach_explosion" );
}

C_BaseAnimating * C_ASW_Flock::BecomeRagdollOnClient( void )
{
	C_BaseAnimating* pEnt = BaseClass::BaseClass::BecomeRagdollOnClient();
	C_ASW_ClientRagdoll* pRagdoll = dynamic_cast<C_ASW_ClientRagdoll*>( pEnt );
	if ( pRagdoll )
	{
		// spawn the death effects inside here because we need the ragdoll to do so
		//SpawnClientSideEffects();	

		pRagdoll->m_fASWGibTime = gpGlobals->curtime + asw_runner_gib_time.GetFloat();

		Vector vecOrigin = WorldSpaceCenter();

		//debugoverlay->AddBoxOverlay( vecOrigin, Vector( -10, -10, 0 ), Vector( 10, 10, 10 ), GetAbsAngles(), 0, 0, 255, true, 5 );

		QAngle	vecAngles;
		VectorAngles( m_vecForce, vecAngles );
		Vector vecForward, vecRight, vecUp;
		AngleVectors( vecAngles, &vecForward, &vecRight, &vecUp );

		CUtlReference<CNewParticleEffect> pEffect;
		pEffect = pRagdoll->ParticleProp()->Create( GetDeathParticleEffectName(), PATTACH_ABSORIGIN_FOLLOW );
		pRagdoll->ParticleProp()->AddControlPoint( pEffect, 1, pRagdoll, PATTACH_CUSTOMORIGIN );
		pEffect->SetControlPoint( 1, vecOrigin );//origin - pMarine->GetAbsOrigin()
		pEffect->SetControlPointOrientation( 1, vecForward, vecRight, vecUp );

		// skip the blood decal for now because we always get red blood.
		// this happens because the blood color info comes from the .nut file which doesn't run on the client
		// so the client never gets its blood color set properly.  We can fix this by networking the blood color, but I'm just going to disable it for now
		/*
		trace_t Bloodtr;
		UTIL_TraceLine( vecOrigin, vecOrigin - Vector( 0, 0, 64), MASK_SOLID_BRUSHONLY & ~CONTENTS_GRATE, pRagdoll, COLLISION_GROUP_NONE, &Bloodtr);
		if ( Bloodtr.fraction != 1.0 )
		{
			UTIL_BloodDecalTrace( &Bloodtr, pEnt->BloodColor() );
		}
		*/
	}
	
	return pRagdoll;
}

C_ClientRagdoll *C_ASW_Flock::CreateClientRagdoll( bool bRestoring )
{
	return new C_ASW_ClientRagdoll( bRestoring );
}

// ======================================================================

CStudioHdr *C_ASW_Flock::OnNewModel()
{
	CStudioHdr *pResult = BaseClass::OnNewModel();

	m_bCanUseFastPath = false;

	return pResult;
}

int C_ASW_Flock::InternalDrawModel( int flags, const RenderableInstance_t &instance )
{
	VPROF( "C_ASW_Flock::InternalDrawModel" );

	if ( !GetModel() )
		return 0;

	if ( !asw_flock_shadows.GetBool() && ( flags & STUDIO_SHADOWDEPTHTEXTURE ) )
		return 0;

	// This should never happen, but if the server class hierarchy has bmodel entities derived from CBaseAnimating or does a
	//  SetModel with the wrong type of model, this could occur.
	if ( modelinfo->GetModelType( GetModel() ) != mod_studio )
	{
		return BaseClass::DrawModel( flags, instance );
	}

	// Make sure hdr is valid for drawing
	if ( !GetModelPtr() )	
		return 0;	

	float flInterpTime = gpGlobals->curtime - ASW_FLOCK_INTERPOLATION_TIME;
	for ( int i = 0; i < MAX_FLOCK_MEMBERS; i++ )
	{
		m_vecInterpolatedPosition[ i ].Interpolate( flInterpTime - 0.2f );
		Vector vecOldPosition = m_vecPosition[ i ];
		
		m_vecInterpolatedPosition[ i ].Interpolate( flInterpTime );
		m_vecVelocity[ i ] = ( m_vecPosition[ i ] - vecOldPosition ) / 0.2f;
		QAngle angFacing;
		VectorAngles( m_vecVelocity[ i ], angFacing );
		m_iYaw[ i ] = angFacing[ YAW ];

		UpdateAttackingEffect( i );
	}
	m_vecInterpolatedFlockCenter.Interpolate( flInterpTime );

	if ( IsEffectActive( EF_ITEM_BLINK ) )
	{
		flags |= STUDIO_ITEM_BLINK;
	}

	flags |= STUDIO_SKIP_DECALS;
	flags |= STUDIO_NOSHADOWS;

	ModelRenderInfo_t sInfo;
	sInfo.flags = flags;
	sInfo.pRenderable = this;
	sInfo.instance = GetModelInstance();
	sInfo.entity_index = index;
	sInfo.pModel = GetModel();
	sInfo.origin = GetRenderOrigin();
	sInfo.angles = GetRenderAngles();
	sInfo.skin = m_nSkin;
	sInfo.body = m_nBody;
	sInfo.hitboxset = m_nHitboxSet;

	Vector vecPreDrawPos = GetAbsOrigin();
	QAngle angPreDrawAngles = GetAbsAngles();

	int drawn = 0;

	// draw AI leader blinking
	//sInfo.flags |= STUDIO_ITEM_BLINK;
	//drawn += modelrender->DrawModelEx( sInfo );
	//sInfo.flags &= ~STUDIO_ITEM_BLINK;

	for ( int i = 0; i < MAX_FLOCK_MEMBERS; i++ )
	{
		if ( m_iMemberHealth[ i ] <= 0 )
			continue;

		InvalidateBoneCaches();
		if ( asw_flock_draw_center.GetBool() )
		{
			SetAbsOrigin( m_vecFlockCenter + (i % 8) * Vector( 20, 0, 0 )+ int( i / 8 ) * Vector( 0, 20, 0 ) );
			SetAbsAngles( QAngle( 0, 0, 0 ) );
		}
		else
		{
			SetAbsOrigin( m_vecPosition[ i ] );
			SetAbsAngles( QAngle( 0, m_iYaw[ i ], 0 ) );
		}		
		
		sInfo.origin = GetAbsOrigin();
		sInfo.angles = GetAbsAngles();
		drawn += modelrender->DrawModelEx( sInfo );
	}

	SetAbsOrigin(vecPreDrawPos);
	SetAbsAngles(angPreDrawAngles);


	if (drawn > 0)
	{
		drawn = 1;
	}

	return drawn;
}


void C_ASW_Flock::PostDataUpdate( DataUpdateType_t updateType )
{
	BaseClass::PostDataUpdate( updateType );

	//float flChangeTime = m_flFlockSimulationTime;
	float flChangeTime = GetLastChangeTime( LATCH_SIMULATION_VAR );
	if ( m_iPositionParity != m_iOldPositionParity)
	{
		m_iOldPositionParity = m_iPositionParity;

		for ( int i = 0; i < MAX_FLOCK_MEMBERS; i++ )
		{
			m_vecPosition[ i ] = GetPosition( i );
			m_vecInterpolatedPosition[ i ].NoteChanged( gpGlobals->curtime, flChangeTime, true );
		}
		//m_vecFlockCenter = m_vecNetworkFlockCenter;
		//if ( m_vecFlockCenter != m_vecNetworkFlockCenter )
		//m_vecInterpolatedFlockCenter.NoteChanged( gpGlobals->curtime, flChangeTime, true );
	}
	if ( m_vecFlockCenter != m_vecNetworkFlockCenter )
	{
		m_vecNetworkFlockCenter = m_vecFlockCenter;
		m_vecInterpolatedFlockCenter.NoteChanged( gpGlobals->curtime, flChangeTime, true );
	}

	for ( int i = 0; i < MAX_FLOCK_MEMBERS; i++ )
	{
		if ( m_iLastMemberHealth[ i ] != m_iMemberHealth[ i ] )
		{
			m_iLastMemberHealth[ i ] = m_iMemberHealth[ i ];
			if ( m_iLastMemberHealth[ i ] == 0 )
			{
				OnFlockMemberDied( i );
			}
		}
	}

	if ( m_iLastFlockLeaderState != m_iFlockLeaderState )
	{
		m_iLastFlockLeaderState = m_iFlockLeaderState;
		//Msg( "m_iFlockLeaderState = %d ASW_FL_CHARGING = %d\n", m_iFlockLeaderState, ASW_FL_CHARGING );
	}
}

void C_ASW_Flock::UpdateAttackingEffect( int i )
{
	if ( m_iFlockLeaderState == ASW_FL_CHARGING )
	{
		if ( m_iMemberHealth[ i ] > 0 )
		{
			if ( !m_pAttackingEmitter[ i ] )
			{
				//m_pAttackingEmitter[ i ] = ParticleProp()->Create( "flock_glow", PATTACH_CUSTOMORIGIN );
				m_pAttackingEmitter[ i ] = ParticleProp()->Create( "flock_glow", PATTACH_CUSTOMORIGIN  );	// PATTACH_ABSORIGIN_FOLLOW
				//ParticleProp()->AddControlPoint( m_pAttackingEmitter[ i ], 1, this, PATTACH_CUSTOMORIGIN );
				m_pAttackingEmitter[ i ]->SetControlPoint( 0, m_vecPosition[ i ] );
			}
			else
			{
				m_pAttackingEmitter[ i ]->SetControlPoint( 0, m_vecPosition[ i ] );
			}
		}
		else
		{
			if ( m_pAttackingEmitter[ i ] )
			{
				m_pAttackingEmitter[ i ]->StopEmission( false, true, true );
				m_pAttackingEmitter[ i ] = NULL;
			}
		}
	}
	else
	{	
		if ( m_pAttackingEmitter[ i ] )
		{
			m_pAttackingEmitter[ i ]->StopEmission( false, true, true );
			m_pAttackingEmitter[ i ] = NULL;
		}
	}
}

Vector C_ASW_Flock::GetPosition( int iMember )
{
	Vector vecPos = m_vecFlockCenter;
	vecPos.x += m_iOffsetX[ iMember ] * 4.0f;
	vecPos.y += m_iOffsetY[ iMember ] * 4.0f;
	vecPos.z += m_iOffsetZ[ iMember ] * 4.0f;
	return vecPos;
}

void C_ASW_Flock::OnFlockMemberDied( int iMember )
{
	Vector vecOrigin = GetPosition( iMember );

	//debugoverlay->AddBoxOverlay( vecOrigin, Vector( -10, -10, 0 ), Vector( 10, 10, 10 ), GetAbsAngles(), 0, 0, 255, true, 5 );

	QAngle	vecAngles = vec3_angle;
	vecAngles[ YAW ] = m_iYaw[ iMember ];
	
	Vector vecForward, vecRight, vecUp;
	AngleVectors( vecAngles, &vecForward, &vecRight, &vecUp );

	CUtlReference<CNewParticleEffect> pEffect;
	pEffect = ParticleProp()->Create( GetDeathParticleEffectName(), PATTACH_CUSTOMORIGIN );
	ParticleProp()->AddControlPoint( pEffect, 1, this, PATTACH_CUSTOMORIGIN );
	pEffect->SetControlPoint( 1, vecOrigin );
	pEffect->SetControlPointOrientation( 1, vecForward, vecRight, vecUp );
}

// TODO: Adjust to real size
void C_ASW_Flock::GetRenderBounds( Vector& theMins, Vector& theMaxs )
{
	theMins = Vector( -1024.0f, -1024.0f, -1024.0f );
	theMaxs = Vector( 1024.0f, 1024.0f, 1024.0f );
}

void cc_asw_flock_list_offsets_client( const CCommand &args )
{
	C_ASW_Flock *pFlock = dynamic_cast<C_ASW_Flock*>( C_BaseEntity::Instance( atoi( args[1] ) ) );
	if ( pFlock )
	{
		Msg( "Client listing offsets:\n" );
		for ( int i = 0; i < MAX_FLOCK_MEMBERS; i++ )
		{
			if ( pFlock->m_iMemberHealth[ i ] > 0 )
			{
				Msg( "Client %d offset = %d %d %d last = %d %d %d\n",
					i, pFlock->m_iOffsetX[ i ], pFlock->m_iOffsetY[ i ], pFlock->m_iOffsetZ[ i ],
					pFlock->m_iLastOffsetX[ i ], pFlock->m_iLastOffsetY[ i ], pFlock->m_iLastOffsetZ[ i ]
					);
			}
		}
	}
}

ConCommand asw_flock_list_offsets_client( "asw_flock_list_offsets_client", cc_asw_flock_list_offsets_client, "List flock offsets", FCVAR_CHEAT );
