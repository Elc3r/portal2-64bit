#include "cbase.h"
#include "c_asw_alien.h"
#include "eventlist.h"
#include "decals.h"
#include "SoundEmitterSystem/isoundemittersystembase.h"
#include "c_asw_generic_emitter_entity.h"
#include "c_asw_marine_resource.h"
#include "c_asw_marine.h"
#include "c_asw_game_resource.h"
#include "asw_shareddefs.h"
#include "tier0/vprof.h"
#include "c_asw_fx.h"
#include "datacache/imdlcache.h"
#include "baseparticleentity.h"
#include "c_asw_clientragdoll.h"
#include "asw_util_shared.h"
#include "asw_fx_shared.h"
#include "asw_alien_names.h"
#include "asw_hud_3dmarinenames.h"
#include "functionproxy.h"
#include "imaterialproxydict.h"
#include "proxyentity.h"
#include "materialsystem/IMaterialVar.h"
#include "materialsystem/itexture.h"
#include "c_asw_physics_prop_statue.h"
#include "c_asw_mesh_emitter_entity.h"
#include "c_asw_egg.h"
#include "idebugoverlaypanel.h"
#include "engine/IVDebugOverlay.h"
#include "asw_hud_floating_number.h"
#include "takedamageinfo.h"
#include "clientmode.h"
#include "c_user_message_register.h"
#include "asw_util_shared.h"
#include "prediction.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define ASW_GIB_ASAP 0.5f


ConVar asw_drone_gib_time_min("asw_drone_gib_time_min", "0.2", 0, "Minimum time a Swarm Drone ragdoll will stay around before gibbing");
ConVar asw_drone_gib_time_max("asw_drone_gib_time_max", "0.2", 0, "Maximum time a Swarm Drone ragdoll will stay around before gibbing");
ConVar asw_directional_shadows("asw_directional_shadows", "1", 0, "Whether aliens should have flashlight directional shadows");
ConVar asw_alien_shadows("asw_alien_shadows", "0", 0, "If set to one, aliens will always have shadows (WARNING: Big fps cost when lots of aliens are active)");
ConVar asw_alien_footstep_interval( "asw_alien_footstep_interval", "0.25", 0, "Minimum interval between alien footstep sounds. Used to keep them from piling up and preventing others from playing." );
extern ConVar asw_override_footstep_volume;
extern ConVar asw_target_health;
extern ConVar asw_damage_numbers;


// ASW_HEALTHBAR_DISPLAY_TIME - how long to display a healthbar over aliens that we damage, but aren't mousing over
#define ASW_HEALTHBAR_DISPLAY_TIME 0.25f


IMPLEMENT_AUTO_LIST( IClientAimTargetsAutoList );
IMPLEMENT_AUTO_LIST( IBossAliensAutoList );


IMPLEMENT_NETWORKCLASS_ALIASED( ASW_Alien, DT_ASW_Alien )

BEGIN_NETWORK_TABLE( CASW_Alien, DT_ASW_Alien )
	RecvPropBool( RECVINFO( m_bElectroStunned ) ),// not using ElectroStunned
	RecvPropBool( RECVINFO( m_bElectroShockSmall ) ),
	RecvPropBool( RECVINFO( m_bElectroShockBig ) ),
	RecvPropBool( RECVINFO( m_bOnFire ) ),
	RecvPropBool( RECVINFO( m_bScreaming ) ),
	RecvPropInt( RECVINFO( m_nDeathStyle ), SPROP_UNSIGNED ),
   	RecvPropInt( RECVINFO( m_iAlienQuality ) ),
	RecvPropInt( RECVINFO( m_iHealth ) ),
	RecvPropInt( RECVINFO( m_iMaxHealth ) ),
	RecvPropInt( RECVINFO( m_iAlienNameIndex ) ),
	RecvPropInt( RECVINFO( m_iLevel ) ),
	RecvPropEHandle( RECVINFO( m_hLastDamageInflictor ) ),
	RecvPropBool( RECVINFO( m_bWeakFront ) ),
	RecvPropBool( RECVINFO( m_bWeakBehind ) ),
END_RECV_TABLE()

PRECACHE_REGISTER_BEGIN( GLOBAL, ASW_Alien )
PRECACHE( MATERIAL, "effects/TiledFire/fire_tiled" )
PRECACHE( MATERIAL, "effects/model_layer_shock_1" )
PRECACHE( MATERIAL, "effects/model_layer_ice_1" )
PRECACHE( PARTICLE_SYSTEM, "damage_numbers" )
PRECACHE_REGISTER_END()

C_ASW_Alien::C_ASW_Alien()
	: IBossAliensAutoList( false )
{
	m_takedamage = DAMAGE_YES;
	m_bStepSideLeft = false;
	m_nLastSetModel = 0;
	m_fLastElectroStunEffect = 0;
	m_fLastCustomContribution = 0;
	m_vecLastCustomDir = vec3_origin;
	m_iLastCustomFrame = -1;
	m_bClientOnFire = false;
	m_vecLastRenderedPos = vec3_origin;
	m_vecAutoTargetRadiusPos = vec3_origin;
	m_pBurningEffect = NULL;
	m_pQualityEffect = NULL;
	m_flLastHurtTime = 0;

	// Screaming.
	m_bScreaming = false;
	m_bClientScreaming = false;
	m_pScreamingEffect = NULL;
	m_flHealthBarTime = 0.0f;
	m_nOldHealth = 0;
}


C_ASW_Alien::~C_ASW_Alien()
{
	m_bOnFire = false;
	UpdateFireEmitters();

	StopScreamingEffect();
}


void C_ASW_Alien::FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options )
{
	switch ( event )
	{
	case AE_ASW_FOOTSTEP: 
		/*
	case AE_DRONE_WALK_FOOTSTEP:
	case AE_DRONE_FOOTSTEP_SOFT:
	case AE_DRONE_FOOTSTEP_HEAVY:
		*/
		{
			Vector vel;
			EstimateAbsVelocity( vel );
			surfacedata_t *pSurface = GetGroundSurface();
			if (pSurface)
				AlienStepSound( pSurface, GetAbsOrigin(), vel );
			break;
		}
	case AE_REMOVE_CLIENT_AIM:
		{
			IASW_Client_Aim_Target::Remove( this );
			break;
		}
	default:
		break;
	}

	BaseClass::FireEvent(origin, angles, event, options);
}

void C_ASW_Alien::AlienStepSound( surfacedata_t *psurface, const Vector &vecOrigin, const Vector &vecVelocity )
{
	int	fWalking;
	float fvol;
	Vector knee;
	Vector feet;
	float height;
	float speed;
	float velrun;
	float velwalk;
	float flduck;
	int	fLadder;

	if ( GetFlags() & (FL_FROZEN|FL_ATCONTROLS))
		return;

	if ( GetMoveType() == MOVETYPE_NOCLIP || GetMoveType() == MOVETYPE_OBSERVER )
		return;

	if ( gpGlobals->curtime - sm_flLastFootstepTime < asw_alien_footstep_interval.GetFloat() )
		return;

	speed = VectorLength( vecVelocity );
	float groundspeed = Vector2DLength( vecVelocity.AsVector2D() );

	// determine if we are on a ladder
	fLadder = ( GetMoveType() == MOVETYPE_LADDER );

	// UNDONE: need defined numbers for run, walk, crouch, crouch run velocities!!!!	
	if ( ( GetFlags() & FL_DUCKING) || fLadder )
	{
		velwalk = 60;		// These constants should be based on cl_movespeedkey * cl_forwardspeed somehow
		velrun = 80;		
		flduck = 100;
	}
	else
	{
		velwalk = 90;
		velrun = 220;
		flduck = 0;
	}

	bool onground = true; //( GetFlags() & FL_ONGROUND );
	bool movingalongground = ( groundspeed > 0.0f );
	bool moving_fast_enough =  ( speed >= velwalk );

	// To hear step sounds you must be either on a ladder or moving along the ground AND
	// You must be moving fast enough
	//Msg("og=%d ma=%d mf=%d\n", onground, movingalongground, moving_fast_enough);
	if ( !moving_fast_enough || !(fLadder || ( onground && movingalongground )) )
			return;

//	MoveHelper()->PlayerSetAnimation( PLAYER_WALK );

	fWalking = speed < velrun;		

	VectorCopy( vecOrigin, knee );
	VectorCopy( vecOrigin, feet );

	height = 72.0f; // bad

	knee[2] = vecOrigin[2] + 0.2 * height;

	// find out what we're stepping in or on...
	if ( fLadder )
	{
		psurface = physprops->GetSurfaceData( physprops->GetSurfaceIndex( "ladder" ) );
		fvol = 0.5;
	}
	else if ( enginetrace->GetPointContents( knee ) & MASK_WATER )
	{
		static int iSkipStep = 0;

		if ( iSkipStep == 0 )
		{
			iSkipStep++;
			return;
		}

		if ( iSkipStep++ == 3 )
		{
			iSkipStep = 0;
		}
		psurface = physprops->GetSurfaceData( physprops->GetSurfaceIndex( "wade" ) );
		fvol = 0.65;
	}
	else if ( enginetrace->GetPointContents( feet ) & MASK_WATER )
	{
		psurface = physprops->GetSurfaceData( physprops->GetSurfaceIndex( "water" ) );
		fvol = fWalking ? 0.2 : 0.5;		
	}
	else
	{
		if ( !psurface )
			return;

		switch ( psurface->game.material )
		{
		default:
		case CHAR_TEX_CONCRETE:						
			fvol = fWalking ? 0.2 : 0.5;
			break;

		case CHAR_TEX_METAL:	
			fvol = fWalking ? 0.2 : 0.5;
			break;

		case CHAR_TEX_DIRT:
			fvol = fWalking ? 0.25 : 0.55;
			break;

		case CHAR_TEX_VENT:	
			fvol = fWalking ? 0.4 : 0.7;
			break;

		case CHAR_TEX_GRATE:
			fvol = fWalking ? 0.2 : 0.5;
			break;

		case CHAR_TEX_TILE:	
			fvol = fWalking ? 0.2 : 0.5;
			break;

		case CHAR_TEX_SLOSH:
			fvol = fWalking ? 0.2 : 0.5;
			break;
		}
	}

	// play the sound
	// 65% volume if ducking
	if ( GetFlags() & FL_DUCKING )
	{
		fvol *= 0.65;
	}

	if ( asw_override_footstep_volume.GetFloat() > 0 )
	{
		fvol = asw_override_footstep_volume.GetFloat();
	}

	PlayStepSound( feet, psurface, fvol, false );
}


surfacedata_t* C_ASW_Alien::GetGroundSurface()
{
	//
	// Find the name of the material that lies beneath the player.
	//
	Vector start, end;
	VectorCopy( GetAbsOrigin(), start );
	VectorCopy( start, end );

	// Straight down
	end.z -= 38; // was 64

	// Fill in default values, just in case.
	
	Ray_t ray;
	ray.Init( start, end, GetCollideable()->OBBMins(), GetCollideable()->OBBMaxs() );

	trace_t	trace;
	UTIL_TraceRay( ray, MASK_NPCSOLID_BRUSHONLY, this, COLLISION_GROUP_NPC, &trace );

	if ( trace.fraction == 1.0f )
		return NULL;	// no ground
	
	return physprops->GetSurfaceData( trace.surface.surfaceProps );
}

void C_ASW_Alien::PlayStepSound( Vector &vecOrigin, surfacedata_t *psurface, float fvol, bool force )
{
	if ( !psurface )
		return;

	unsigned short stepSoundName = m_bStepSideLeft ? psurface->sounds.runStepLeft : psurface->sounds.runStepRight;
	m_bStepSideLeft = !m_bStepSideLeft;

	if ( !stepSoundName )
		return;

	const char *pSoundName = physprops->GetString( stepSoundName );
	CSoundParameters params;
	if ( !CBaseEntity::GetParametersForSound( pSoundName, params, NULL ) )
		return;

	// do the surface dependent sound
	CLocalPlayerFilter filter;

	EmitSound_t ep;
	ep.m_nChannel = CHAN_BODY;
	ep.m_pSoundName = params.soundname;
	ep.m_flVolume = ( asw_override_footstep_volume.GetBool() ) ? fvol : params.volume;
	ep.m_SoundLevel = params.soundlevel;
	ep.m_nFlags = 0;
	ep.m_nPitch = params.pitch * 0.7f;	// drone plays 'deeper' footstep sounds
	ep.m_pOrigin = &vecOrigin;

	EmitSound( filter, entindex(), ep );	

	DoAlienFootstep(vecOrigin, fvol);
}

// plays alien type specific footstep sound
void C_ASW_Alien::DoAlienFootstep(Vector &vecOrigin, float fvol)
{
	CSoundParameters params;
	if ( !CBaseEntity::GetParametersForSound( "ASW_Drone.FootstepSoft", params, NULL ) )
		return;

	CLocalPlayerFilter filter;

	// do the alienfleshy foot sound
	EmitSound_t ep2;
	ep2.m_nChannel = CHAN_AUTO;
	ep2.m_pSoundName = params.soundname;
	ep2.m_flVolume = fvol;
	ep2.m_SoundLevel = params.soundlevel;
	ep2.m_nFlags = 0;
	ep2.m_nPitch = params.pitch;
	ep2.m_pOrigin = &vecOrigin;

	EmitSound( filter, entindex(), ep2 );

	sm_flLastFootstepTime = gpGlobals->curtime;
}

C_BaseAnimating * C_ASW_Alien::BecomeRagdollOnClient( void )
{
	//Msg("[C] C_ASW_Alien::BecomeRagdollOnClient on fire? %d / %d", ( GetFlags() & FL_ONFIRE ), m_bOnFire.Get());
	C_BaseAnimating* pEnt = BaseClass::BecomeRagdollOnClient();
	C_ASW_ClientRagdoll* pRagdoll = dynamic_cast<C_ASW_ClientRagdoll*>(pEnt);
	if (pRagdoll)
	{
		if ( m_pQualityEffect )
		{
			m_pQualityEffect->StopEmission( false, false, true );
		}
		pRagdoll->AddEffects(EF_NOSHADOW);

		// make this ragdoll gib after a short time
		if ( m_nDeathStyle == kDIE_INSTAGIB )
		{
			// force instant gib
			pRagdoll->m_fASWGibTime = ASW_GIB_ASAP;
		}
		else if ( m_bOnFire.Get() )
		{
			pRagdoll->m_fASWGibTime = gpGlobals->curtime + random->RandomFloat( 0.4f, 0.9f );
		}
		else if ( IsHurler() )
		{
			pRagdoll->m_fASWGibTime = gpGlobals->curtime + random->RandomFloat( 4, 9 );
		}
		else
		{
			pRagdoll->m_fASWGibTime = gpGlobals->curtime + random->RandomFloat(asw_drone_gib_time_min.GetFloat(), asw_drone_gib_time_max.GetFloat());
		}

		if (m_bOnFire.Get())
		{
			pRagdoll->AddFlag( FL_ONFIRE );

			CNewParticleEffect	*pBurningEffect = pRagdoll->ParticleProp()->Create( "ent_on_fire", PATTACH_ABSORIGIN_FOLLOW );
			if (pBurningEffect)
			{
				Vector vecOffest1 = (pRagdoll->WorldSpaceCenter() - pRagdoll->GetAbsOrigin()) + Vector( 0, 0, 16 );
				pRagdoll->ParticleProp()->AddControlPoint( pBurningEffect, 1, pRagdoll, PATTACH_ABSORIGIN_FOLLOW, NULL, vecOffest1 );
			}

			/*
			// spawn some emitter(s) burning us
			for (int i=0;i<ASW_NUM_FIRE_EMITTERS;i++)
			{
				C_ASW_Emitter *pEmitter = new C_ASW_Emitter;
				if (pEmitter)
				{
					if (pEmitter->InitializeAsClientEntity( NULL, false ))
					{
						Q_snprintf(pEmitter->m_szTemplateName, sizeof(pEmitter->m_szTemplateName), "envfireslow");
						pEmitter->m_fScale = 1.0f;
						pEmitter->m_bEmit = true;
						pEmitter->CreateEmitter();
						pEmitter->SetAbsOrigin(pRagdoll->WorldSpaceCenter());			
						pEmitter->SetAbsAngles(QAngle(0,0,0));
						pEmitter->SetDieTime(pRagdoll->m_fASWGibTime);						
						pEmitter->ClientAttach(pRagdoll, "corpsefire");
					}
				}
			}
			*/
		}
		else if (m_bElectroShockBig || m_bElectroShockSmall)
		{
			pRagdoll->m_bElectroShock = true;
		}
		else
		{
			// make it bleed
			int iNumBleeds = random->RandomInt(2,4);
			for (int i=0;i<iNumBleeds;i++)
			{
				C_ASW_Emitter *pEmitter = new C_ASW_Emitter;
				if (pEmitter)
				{
					if (pEmitter->InitializeAsClientEntity( NULL, false ))
					{
						// randomly pick a jet, a drip or a burst
						float f = random->RandomFloat();
						if (f < 0.33f)
							Q_snprintf(pEmitter->m_szTemplateName, sizeof(pEmitter->m_szTemplateName), "dronebloodjet");
						else if (f < 0.66f)
							Q_snprintf(pEmitter->m_szTemplateName, sizeof(pEmitter->m_szTemplateName), "dronebloodburst");
						else
							Q_snprintf(pEmitter->m_szTemplateName, sizeof(pEmitter->m_szTemplateName), "droneblooddroplets");
						pEmitter->m_fScale = 1.0f;
						pEmitter->m_bEmit = true;
						pEmitter->CreateEmitter();
						pEmitter->SetAbsOrigin(pRagdoll->WorldSpaceCenter());			
						pEmitter->SetAbsAngles(pRagdoll->GetAbsAngles());

						// randomly pick an attach point
						int iAttach = random->RandomInt(0, 7);
						switch (iAttach)
						{
							case 0: pEmitter->ClientAttach(pRagdoll, "bleed1"); break;
							case 1: pEmitter->ClientAttach(pRagdoll, "bleed2"); break;
							case 2: pEmitter->ClientAttach(pRagdoll, "bleed3"); break;
							case 3: pEmitter->ClientAttach(pRagdoll, "bleed4"); break;
							case 4: pEmitter->ClientAttach(pRagdoll, "bleed5"); break;
							case 5: pEmitter->ClientAttach(pRagdoll, "bleedjaw1"); break;
							case 6: pEmitter->ClientAttach(pRagdoll, "bleedleg1"); break;
							case 7: pEmitter->ClientAttach(pRagdoll, "bleedleg2"); break;
						}
						
						pEmitter->SetDieTime(pRagdoll->m_fASWGibTime);	// stop emitting once the ragdoll gibs
					}
					else
					{
						UTIL_Remove( pEmitter );
					}
				}
			}

			// if we're going to ragdoll, create a big blood spurt now so players get feedback about killing this alien
			if ( m_nDeathStyle != kDIE_INSTAGIB )
			{
				QAngle	vecAngles;
				VectorAngles( m_vecForce, vecAngles );
				Vector vecForward, vecRight, vecUp;
				AngleVectors( vecAngles, &vecForward, &vecRight, &vecUp );

				CUtlReference<CNewParticleEffect> pEffect;
				pEffect = pRagdoll->ParticleProp()->Create( GetDeathParticleEffectName(), PATTACH_ABSORIGIN_FOLLOW );
				pRagdoll->ParticleProp()->AddControlPoint( pEffect, 1, pRagdoll, PATTACH_CUSTOMORIGIN );
				pEffect->SetControlPoint( 1, WorldSpaceCenter() );//origin - pMarine->GetAbsOrigin()
				pEffect->SetControlPointOrientation( 1, vecForward, vecRight, vecUp );

				/*
				CNewParticleEffect	*pDeath = pRagdoll->ParticleProp()->Create( "drone_death", PATTACH_ABSORIGIN_FOLLOW );
				Vector vecVelocity = m_vecForce;
				VectorNormalize( vecVelocity );
				pDeath->SetControlPointForwardVector( 0, vecVelocity );
				*/

				if ( IsHurler() )
				{
					ASWHurlRagdollAtCamera( pRagdoll );
					pRagdoll->m_bShouldHurl = true;
				}
			}
		}
	}
	return pRagdoll;
}

C_ClientRagdoll *C_ASW_Alien::CreateClientRagdoll( bool bRestoring )
{
	return new C_ASW_ClientRagdoll( bRestoring );
}

// shadow direction test
bool C_ASW_Alien::GetShadowCastDirection( Vector *pDirection, ShadowType_t shadowType ) const			
{ 	
	VPROF_BUDGET( "C_ASW_Alien::GetShadowCastDistance", VPROF_BUDGETGROUP_ASW_CLIENT );

	if (!asw_directional_shadows.GetBool())
		return false;
	
	if (m_fLastCustomContribution > 0)
	{
		Vector vecDir = m_vecLastCustomDir;
		vecDir += (*pDirection) * (1.0f - m_fLastCustomContribution);
		vecDir.NormalizeInPlace();
		pDirection->x = vecDir.x;
		pDirection->y = vecDir.y;
		pDirection->z = vecDir.z;
		return true;
	}
	return false;	
}

ShadowType_t C_ASW_Alien::ShadowCastType()
{	
	if (asw_alien_shadows.GetBool())
		return BaseClass::ShadowCastType();
	float fContribution = 0;
	Vector vecDir = vec3_origin;
	GetShadowFromFlashlight(vecDir, fContribution);
	m_fLastCustomContribution = fContribution;
	m_vecLastCustomDir = vecDir;
	m_iLastCustomFrame = gpGlobals->framecount;
	if (m_fLastCustomContribution <= 0)
	{
		return SHADOWS_NONE;
	}
	return BaseClass::ShadowCastType();
}

void C_ASW_Alien::GetShadowFromFlashlight(Vector &vecDir, float &fContribution) const
{
	if (gpGlobals->framecount == m_iLastCustomFrame)
	{
		return;
	}
	
	if ( ASWGameResource() )
	{
		// go through all marines
		int iMaxMarines = ASWGameResource()->GetMaxMarineResources();
		for (int i=0;i<iMaxMarines;i++)
		{
			C_ASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource(i);
			C_ASW_Marine *pMarine = pMR ? pMR->GetMarineEntity() : NULL;
			if (pMarine && pMarine->m_pFlashlight)	// if this is a marine with a flashlight
			{
				Vector diff = WorldSpaceCenter() - pMarine->EyePosition();
				if (diff.Length() < 700.0f)
				{
					diff.NormalizeInPlace();
					Vector vecMarineFacing(0,0,0);
					AngleVectors(pMarine->GetAbsAngles(), &vecMarineFacing);
					float dot = vecMarineFacing.Dot(diff);
					if (dot > 0.2)	// if the flashlight is facing us
					{
						vecDir += dot * diff;
						fContribution += (dot - 0.2f) * 1.25f;
					}
				}
			}
		}
	}
}

void C_ASW_Alien::OnDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnDataChanged( updateType );

	if ( updateType == DATA_UPDATE_CREATED )
	{
		BuffManager()->InitializeAttributes( this );

		switch( GetAlienQuality() )
		{
			case NPC_QUALITY_CHAMPION:
			{
				//SetRenderColor( 190, 50, 50);
				if ( !m_pQualityEffect  )
				{
					m_pQualityEffect = ParticleProp()->Create( "champion_fx", PATTACH_ABSORIGIN_FOLLOW  );
				}
				break;
			}
		
			case NPC_QUALITY_ELITE:
			{
				//SetRenderColor( 50, 190, 50);
				if ( !m_pQualityEffect  )
				{
					m_pQualityEffect = ParticleProp()->Create( "elite_fx", PATTACH_ABSORIGIN_FOLLOW  );
				}
				break;
			}
		}
	}

	if ( m_iHealth != m_nOldHealth && m_iHealth != 0 && m_hLastDamageInflictor.Get() == C_ASW_Marine::GetLocalMarine() )
	{
		m_flHealthBarTime = gpGlobals->curtime + ASW_HEALTHBAR_DISPLAY_TIME;
		m_nOldHealth = m_iHealth;
	}

	BuffManager()->OnDataChanged( updateType );

	// Update the scream effect.
	UpdateScreamingEffect();
}

void C_ASW_Alien::PostDataUpdate( DataUpdateType_t updateType )
{	
	BaseClass::PostDataUpdate(updateType);
	// If this entity was new, then latch in various values no matter what.
	if ( updateType == DATA_UPDATE_CREATED )
	{
		if ( IsBoss() )
		{
			IBossAliensAutoList::Add( this );
		}

		BuffManager()->InitializeAttributes( this );

		// We want to think every frame.
		SetNextClientThink( CLIENT_THINK_ALWAYS );
	}
}

Vector C_ASW_Alien::GetLocalAutoTargetRadiusPos()
{
	// drone overrides this
	return m_vecLastRenderedPos;
}

void C_ASW_Alien::ClientThink()
{
	BaseClass::ClientThink();

	BuffManager()->Update( gpGlobals->frametime );

	m_vecLastRenderedPos = WorldSpaceCenter();
	m_vecAutoTargetRadiusPos = GetLocalAutoTargetRadiusPos();

	if (m_bElectroStunned && gpGlobals->curtime > m_fLastElectroStunEffect + 0.5f)
	{
		m_fLastElectroStunEffect = gpGlobals->curtime;
		// apply electro stun effect
		HACK_GETLOCALPLAYER_GUARD( "C_ASW_Alien::ClientThink FX_ElectroStun" );
		FX_ElectroStun(this);
	}

	UpdateFireEmitters();
}

void C_ASW_Alien::UpdateFireEmitters()
{
	bool bOnFire = (m_bOnFire.Get() && !IsEffectActive(EF_NODRAW));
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


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void C_ASW_Alien::UpdateScreamingEffect()
{
	// Current screaming state.
	bool bScreaming = ( m_bScreaming && !IsEffectActive( EF_NODRAW ) );

	// Start/Stop the screaming.
	if ( bScreaming != m_bClientScreaming )
	{
		if ( bScreaming )
		{
			StartScreamingEffect();
		}
		else
		{
			StopScreamingEffect();
		}

		// Screaming.
		m_bClientScreaming = bScreaming;
	}
}


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void C_ASW_Alien::StartScreamingEffect()
{
	if ( m_pScreamingEffect.GetObject() == NULL )
	{
		m_pScreamingEffect = ParticleProp()->Create( "ScreamingEffect", PATTACH_ABSORIGIN_FOLLOW );
	}
}


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void C_ASW_Alien::StopScreamingEffect()
{
	if ( m_pScreamingEffect )
	{
		ParticleProp()->StopEmission( m_pScreamingEffect );
		m_pScreamingEffect = NULL;
	}
}


void C_ASW_Alien::UpdateOnRemove( void )
{
	BaseClass::UpdateOnRemove();
	m_bOnFire = false;
	UpdateFireEmitters();
	StopScreamingEffect();
	if ( m_pQualityEffect )
	{
		m_pQualityEffect->StopEmission( false, false, true );
	}
}

const char *C_ASW_Alien::GetAlienName()
{
	if ( m_iAlienNameIndex == 0 )
		return "";

	return ASWAlienNames()->GetAlienName( m_iAlienNameIndex.Get() + 1 );
}

// IHealthTracked
void C_ASW_Alien::PaintHealthBar( CASWHud3DMarineNames *pSurface )
{
	if ( !asw_target_health.GetBool() )
		return;

	if ( this != ASWInput()->GetMouseOverEntity() && gpGlobals->curtime > m_flHealthBarTime )
		return;

	if ( IsBoss() )
	{
		// Boss health bars are drawn in a special way for now
		return;
	}

	float flFraction = GetHealth() / (float)GetMaxHealth();

	if ( flFraction >= 1.0f || flFraction <= 0 )
		return;

	char pText[ 8 ];
	Q_snprintf( pText, sizeof( pText ), "%d", GetLevel() );

	pSurface->PaintGenericBar(  GetRenderOrigin() + Vector( 30, -14, 0 ), flFraction, Color( 255, 140, 64, 255 ), 0.5f );
	pSurface->PaintGenericText( GetRenderOrigin() + Vector( -20, -10, 0 ), pText, Color( 140, 240, 240, 255 ), 1.0f  );
}

/*

int C_ASW_Alien::DrawModel( int flags, const RenderableInstance_t &instance )
{
	m_vecLastRenderedPos = WorldSpaceCenter();

	return BaseClass::DrawModel(flags, instance);
}*/

float C_ASW_Alien::sm_flLastFootstepTime = 0.0f;


//-----------------------------------------------------------------------------
// Material proxy for alien hurt flash
//-----------------------------------------------------------------------------

class CASW_Alien_Hit_Proxy : public CResultProxy
{
public:
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );

};


bool CASW_Alien_Hit_Proxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	return true;
}

ConVar asw_hurt_alien_flash_time( "asw_hurt_alien_flash_time", "0.03", FCVAR_NONE );
ConVar asw_hurt_alien_flash_scale( "asw_hurt_alien_flash_scale", "20.0", FCVAR_NONE );

void CASW_Alien_Hit_Proxy::OnBind( void *pC_BaseEntity )
{
	// crashing here because pC_BaseEntity is passed as null?
	if ( !pC_BaseEntity )
		return;

	Assert( m_pResult );

	C_ASW_Alien *pAlien = dynamic_cast<C_ASW_Alien*>( BindArgToEntity( pC_BaseEntity ) );
	if ( !pAlien )
	{
		SetFloatResult( 0 );
		return;
	}

	float flFlash = ( gpGlobals->curtime - pAlien->GetLastHurtTime() ) / asw_hurt_alien_flash_time.GetFloat();
	if ( flFlash > 1.0f )
	{
		SetFloatResult( 0 );
		return;
	}

	SetFloatResult( ( 1.0f - flFlash ) * asw_hurt_alien_flash_scale.GetFloat() );
}

EXPOSE_MATERIAL_PROXY( CASW_Alien_Hit_Proxy, AlienHurtFlash );

//-----------------------------------------------------------------------------
// Material proxy for changing the material of aliens
//-----------------------------------------------------------------------------

class CASW_Alien_Surface_FX : public CEntityMaterialProxy
{
public:
	CASW_Alien_Surface_FX( void );
	virtual				~CASW_Alien_Surface_FX( void );
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( C_BaseEntity *pEnt );
	void TextureTransform( float flSpeed = 0, float flScale = 6.0f );
	virtual IMaterial *	GetMaterial();

private:
	ITexture*	m_pFXTexture;

	//	"$detailscale" "5"
	//"$detailblendfactor" 1.0
	//	"$detailblendmode" 6
	IMaterialVar		*m_pDetailMaterial;
	IMaterialVar		*m_pDetailScale;
	IMaterialVar		*m_pDetailBlendFactor;
	IMaterialVar		*m_pDetailBlendMode;
	IMaterialVar		*m_pTextureScrollVar;
	bool m_bOnFire;
	bool m_bFrozen;
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CASW_Alien_Surface_FX::CASW_Alien_Surface_FX( void )
{
	m_pFXTexture = NULL;
	m_pDetailMaterial = NULL;
	m_pDetailScale = NULL;
	m_pDetailBlendFactor = NULL;
	m_pDetailBlendMode = NULL;
	m_pTextureScrollVar = NULL;
	m_bOnFire = false;
	m_bFrozen = false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CASW_Alien_Surface_FX::~CASW_Alien_Surface_FX( void )
{
}

bool CASW_Alien_Surface_FX::Init( IMaterial *pMaterial, KeyValues* pKeyValues )
{
	Assert( pMaterial );

	m_bFrozen = false;
	m_bOnFire = false;

	// Need to get the material var
	bool bDetail;
	m_pDetailMaterial = pMaterial->FindVar( "$detail", &bDetail );

	bool bScale;
	m_pDetailScale = pMaterial->FindVar( "$detailscale", &bScale );

	bool bBlendFact;
	m_pDetailBlendFactor = pMaterial->FindVar( "$detailblendfactor", &bBlendFact );

	bool bBlendMode;
	m_pDetailBlendMode = pMaterial->FindVar( "$detailblendmode", &bBlendMode );

	char const* pScrollVarName = pKeyValues->GetString( "texturescrollvar" );
	if( !pScrollVarName )
		return false;

	bool bScrollVar;
	m_pTextureScrollVar = pMaterial->FindVar( "$detailtexturetransform", &bScrollVar );

	return ( bDetail && bScale && bBlendFact && bBlendMode && bScrollVar );
}

void CASW_Alien_Surface_FX::OnBind( C_BaseEntity *pEnt )
{
	// crashing here because pC_BaseEntity is passed as null?
	if ( !pEnt )
		return;

	C_ASW_Mesh_Emitter *pGib = dynamic_cast<C_ASW_Mesh_Emitter*>( pEnt );
	if ( pGib && pGib->m_bFrozen )
	{
		m_pFXTexture = materials->FindTexture( "effects/model_layer_ice_1", TEXTURE_GROUP_MODEL );//
		if ( m_pFXTexture )
		{
			m_pDetailMaterial->SetTextureValue( m_pFXTexture );
		}
		m_pDetailBlendFactor->SetFloatValue( 0.4f );
		TextureTransform( 0 /*speed*/, 5.0f );
		return;
	}

	C_ASWStatueProp *pStatue = dynamic_cast<C_ASWStatueProp*>( pEnt );
	if ( pStatue )
	{
			m_pFXTexture = materials->FindTexture( "effects/model_layer_ice_1", TEXTURE_GROUP_MODEL );//
			if ( m_pFXTexture )
			{
				m_pDetailMaterial->SetTextureValue( m_pFXTexture );
			}
		m_pDetailBlendFactor->SetFloatValue( 0.4f );
		TextureTransform( 0 /*speed*/, 5.0f );
		return;
	}

	bool	bShockSml	= false;
	bool	bShockBig	= false;
	bool	bOnFire		= false;
	float	flFrozen	= 0;

	//C_ASW_ClientRagdoll
	C_ASW_Alien *pAlien = dynamic_cast<C_ASW_Alien*>( pEnt );
	C_ASW_Egg *pEgg = dynamic_cast<C_ASW_Egg*>( pEnt );
	C_ASW_ClientRagdoll *pRagDoll = dynamic_cast<C_ASW_ClientRagdoll*>( pEnt );
	if ( pAlien )
	{
		bShockSml	= pAlien->m_bElectroShockSmall;
		bShockBig	= pAlien->m_bElectroShockBig;
		bOnFire		= pAlien->m_bOnFire;
		flFrozen	= pAlien->GetFrozenAmount();
	}
	else if ( pEgg )
	{
		bOnFire		= pEgg->m_bOnFire;
		flFrozen	= pEgg->GetFrozenAmount();
	}
	else if ( pRagDoll )
	{
		bShockBig	= pRagDoll->m_bElectroShock;
		bOnFire		= !!(pRagDoll->GetFlags() & FL_ONFIRE);
	}
	else
	{
		m_pDetailBlendFactor->SetFloatValue( 0.0f );
		return;
	}

	if ( bShockSml || bShockBig || bOnFire || flFrozen > 0.0f )
	{
		if ( bShockSml || bShockBig )
		{
			m_pFXTexture = materials->FindTexture( "effects/model_layer_shock_1", TEXTURE_GROUP_MODEL );//
			if ( m_pFXTexture )
			{
				float flBlend = 0.4f;
				if ( bShockSml )
					flBlend = 0.2;
				m_pDetailBlendFactor->SetFloatValue( flBlend );
				m_pDetailMaterial->SetTextureValue( m_pFXTexture );
				TextureTransform( 80, 4.0f );
			}
		}
		else if ( flFrozen > 0.0f )
		{
			m_pFXTexture = materials->FindTexture( "effects/model_layer_ice_1", TEXTURE_GROUP_MODEL );//
			if ( m_pFXTexture )
			{
				m_pDetailBlendFactor->SetFloatValue( MIN( 0.4f, flFrozen/4) );
				m_pDetailMaterial->SetTextureValue( m_pFXTexture );
				TextureTransform( 0, 5.0f );
			}
		}
		else if ( bOnFire )
		{
			m_pFXTexture = materials->FindTexture( "effects/TiledFire/fire_tiled", TEXTURE_GROUP_MODEL );//
			if ( m_pFXTexture )
			{
				m_pDetailBlendFactor->SetFloatValue( 0.15f );
				m_pDetailMaterial->SetTextureValue( m_pFXTexture );
				TextureTransform( 16, 5.0f );
			}
		}
	}
	else
	{
		m_pDetailBlendFactor->SetFloatValue( 0.0f );
	}
}

void CASW_Alien_Surface_FX::TextureTransform( float flSpeed, float flScale )
{
	// scrolling of the detail material
	float flRate			= abs( flSpeed ) / 128.0;
	float flAngle			= (flSpeed >= 0) ? 180 : 0;

	float sOffset = gpGlobals->curtime * cos( flAngle * ( M_PI / 180.0f ) ) * flRate;
	float tOffset = gpGlobals->curtime * sin( flAngle * ( M_PI / 180.0f ) ) * flRate;

	// make sure that we are positive
	if( sOffset < 0.0f )
	{
		sOffset += 1.0f + -( int )sOffset;
	}
	if( tOffset < 0.0f )
	{
		tOffset += 1.0f + -( int )tOffset;
	}

	// make sure that we are in a [0,1] range
	sOffset = sOffset - ( int )sOffset;
	tOffset = tOffset - ( int )tOffset;

	if (m_pTextureScrollVar->GetType() == MATERIAL_VAR_TYPE_MATRIX)
	{
		VMatrix mat;
		MatrixBuildTranslation( mat, sOffset, tOffset, 0.0f );
		m_pTextureScrollVar->SetMatrixValue( mat );
	}
	else
	{
		m_pTextureScrollVar->SetVecValue( sOffset, tOffset, 0.0f );
	}

	m_pDetailScale->SetFloatValue( flScale );
}

IMaterial *CASW_Alien_Surface_FX::GetMaterial()
{
	if ( !m_pDetailMaterial )
		return NULL;

	return m_pDetailMaterial->GetOwningMaterial();
}

EXPOSE_MATERIAL_PROXY( CASW_Alien_Surface_FX, AlienSurfaceFX );

void C_ASW_Alien::TakeDamage( const CTakeDamageInfo &info )
{
	CTakeDamageInfo newInfo( info );

	if ( m_bWeakFront || m_bWeakBehind )
	{
		Vector		vRightNPC, vForwardNPC;
		AngleVectors( GetAbsAngles(), &vForwardNPC, &vRightNPC, NULL );

		//Vector vForwardEnemy = GetAbsOrigin() - info.GetDamagePosition();
		//vForwardEnemy.z = 0.0f;
		//vForwardEnemy.NormalizeInPlace();

		float		flResult = vForwardNPC.Dot( info.GetDamageForce().Normalized() );

		if ( m_bWeakBehind && flResult > 0.4f )		// double damage if shot behind
		{
			newInfo.ScaleDamage( 2.0f );
			int iDamCustom = info.GetDamageCustom();
			iDamCustom |= DAMAGE_FLAG_WEAKSPOT;
			newInfo.SetDamageCustom( iDamCustom );
		}
		else if ( m_bWeakFront && flResult < -0.4f )
		{
			newInfo.ScaleDamage( 2.0f );
			int iDamCustom = info.GetDamageCustom();
			iDamCustom |= DAMAGE_FLAG_WEAKSPOT;
			newInfo.SetDamageCustom( iDamCustom );
		}
	}
	
	if ( prediction->InPrediction() && prediction->IsFirstTimePredicted() )
	{
		UTIL_ASW_ClientFloatingDamageNumber( newInfo );
	}

	BaseClass::TakeDamage( newInfo );
}

void __MsgFunc_ASWDamageNumber( bf_read &msg )
{
	int iAmount = msg.ReadShort();
	int iFlags = msg.ReadShort();
	int iEntIndex = msg.ReadShort();		
	C_BaseEntity *pEnt = iEntIndex > 0 ? ClientEntityList().GetEnt( iEntIndex ) : NULL;
	if ( !pEnt )
		return;
	
	if ( asw_damage_numbers.GetInt() == 1 )
	{
		Vector vecPos;
		vecPos.x = msg.ReadFloat();
		vecPos.y = msg.ReadFloat();
		vecPos.z = msg.ReadFloat();

		if ( pEnt )
		{
			vecPos = pEnt->WorldSpaceCenter();
		}

		Vector screenPos;
		debugoverlay->ScreenPosition( vecPos, screenPos );

		floating_number_params_t params;
		params.x = 0;//screenPos.x;
		params.y = 0;// screenPos.y;
		params.bShowPlus = false;
		//params.hFont = m_fontLargeFloatingText;
		params.flMoveDuration = 0.85f;
		params.flFadeStart = 0.6f;
		params.flFadeDuration = 0.3f;
		params.rgbColor = Color( 200, 200, 200, 255 );
		if ( iFlags & DAMAGE_FLAG_WEAKSPOT )
		{
			params.rgbColor = Color( 255, 170, 150, 255 );
			params.flFadeStart = 0.65f;
			params.flFadeDuration = 0.4f;
			params.flMoveDuration = 0.95f;
		}

		params.alignment = vgui::Label::a_center;
		params.bWorldSpace = true;
		params.vecPos = vecPos;

		new CFloatingNumber( iAmount, params, GetClientMode()->GetViewport() );
	}
	else if ( asw_damage_numbers.GetInt() == 2 )
	{
		UTIL_ASW_ParticleDamageNumber( pEnt, pEnt->WorldSpaceCenter(), iAmount, iFlags, 1.25f );
	}
}
USER_MESSAGE_REGISTER( ASWDamageNumber );
