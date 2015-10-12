#include "cbase.h"
#include "c_asw_egg.h"
#include "baseparticleentity.h"
#include "c_asw_generic_emitter_entity.h"
#include "asw_util_shared.h"
#include "functionproxy.h"
#include "imaterialproxydict.h"
#include "c_asw_fx.h"
#include "vgui\asw_hud_3dmarinenames.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


extern ConVar asw_target_health;
ConVar asw_egg_scale_acceleration( "asw_egg_scale_acceleration", "0.1", FCVAR_CHEAT, "Change in velocity per second." );
ConVar asw_egg_scale_max_velocity( "asw_egg_scale_max_velocity", "0.1", FCVAR_CHEAT, "Minimum change in scale per second." );
ConVar asw_egg_scale_max_bloat( "asw_egg_scale_max_bloat", "0.5f", FCVAR_CHEAT, "Maximum additional scale percentage that can be added." );


IMPLEMENT_CLIENTCLASS_DT(C_ASW_Egg, DT_ASW_Egg, CASW_Egg)
	RecvPropBool( RECVINFO( m_bOnFire ) ),
	RecvPropFloat( RECVINFO( m_fEggAwake ) ),
	RecvPropInt( RECVINFO( m_iHealth ) ),
	RecvPropInt( RECVINFO( m_iMaxHealth ) ),
END_RECV_TABLE()


C_ASW_Egg::C_ASW_Egg()
{
	m_bClientOnFire = false;
	m_pBurningEffect = NULL;
	m_fEggAwake = 0;
	m_fScaleStart = RandomFloat( 0.9f, 1.0f );
	m_fScaleBreathRate = RandomFloat( 0.3f, 0.5f );
	m_fCurrentScale = 1.0f;
	m_fCurrentScaleVelocity = 0.0f;
}

C_ASW_Egg::~C_ASW_Egg()
{
	m_bClientOnFire = false;
	UpdateFireEmitters();
}

void C_ASW_Egg::UpdateOnRemove()
{
	BaseClass::UpdateOnRemove();
	m_bOnFire = false;
	UpdateFireEmitters();
}

void C_ASW_Egg::ClientThink()
{
	BaseClass::ClientThink();

	if ( GetMaxHealth() <= 0 )
	{
		return;
	}

	// Change the desired scale based on their health
	float flDesiredScale = m_fScaleStart + ( 1.0f - ( static_cast<float>( GetHealth() ) / GetMaxHealth() ) ) * asw_egg_scale_max_bloat.GetFloat();

	// Have they're scale slowly pulse as they "breath
	flDesiredScale += sinf( gpGlobals->curtime * m_fScaleBreathRate ) * 0.08f;

	if ( flDesiredScale > m_fCurrentScale )
	{
		m_fCurrentScaleVelocity = asw_egg_scale_max_velocity.GetFloat() * 2.0f;
		m_fCurrentScale = Approach( flDesiredScale, m_fCurrentScale, asw_egg_scale_max_velocity.GetFloat() * 20.0f * gpGlobals->frametime );
	}
	else
	{
		m_fCurrentScaleVelocity = MAX( -asw_egg_scale_max_velocity.GetFloat(), m_fCurrentScaleVelocity - asw_egg_scale_acceleration.GetFloat() * gpGlobals->frametime );
		m_fCurrentScale = Approach( flDesiredScale, m_fCurrentScale, -m_fCurrentScaleVelocity * gpGlobals->frametime );
	}

	SetModelScale( m_fCurrentScale );
}

// IHealthTracked
void C_ASW_Egg::PaintHealthBar( CASWHud3DMarineNames *pSurface )
{
	if ( !asw_target_health.GetBool() )
		return;

	float flFraction = GetHealth() / (float)GetMaxHealth();

	if ( flFraction >= 1.0f || flFraction <= 0 )
		return;

	pSurface->PaintGenericBar( GetRenderOrigin() + Vector( 30, -14, 0 ), flFraction, Color( 255, 140, 64, 255 ), 0.5f );
}

void C_ASW_Egg::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );
	UpdateFireEmitters();

	if ( type == DATA_UPDATE_CREATED )
	{
		SetNextClientThink( CLIENT_THINK_ALWAYS );
	}
}

void C_ASW_Egg::UpdateFireEmitters()
{
	bool bOnFire = (m_bOnFire && !IsEffectActive(EF_NODRAW));
	if (bOnFire != m_bClientOnFire)
	{
		m_bClientOnFire = bOnFire;
		if (m_bClientOnFire)
		{
#ifdef INFESTED_FIRE
			// spawn some emitter(s) burning us
			// ASW_NUM_FIRE_EMITTERS
			for (int i=0;i<1;i++)
			{
				C_ASW_Emitter *pEmitter = new C_ASW_Emitter;
				if (pEmitter)
				{
					if (pEmitter->InitializeAsClientEntity( NULL, RENDER_GROUP_TRANSLUCENT_ENTITY ))
					{
						Q_snprintf(pEmitter->m_szTemplateName, sizeof(pEmitter->m_szTemplateName), "envfiresol");
						pEmitter->m_fScale = 0.5f;
						pEmitter->m_bEmit = true;
						pEmitter->CreateEmitter();
						pEmitter->SetAbsOrigin(GetAbsOrigin());				// WorldSpaceCenter()
						pEmitter->SetAbsAngles(QAngle(0,0,0));
						pEmitter->SetParent(this);
					}
					m_hFireEmitters[i] = pEmitter;
				}
			}
#endif
			if ( !m_pBurningEffect )
			{
				m_pBurningEffect = UTIL_ASW_CreateFireEffect( this );
			}
			EmitSound( "ASWFire.BurningFlesh" );
		}
		else
		{
#ifdef INFESTED_FIRE
			// get rid of our emitters
			for (int i=0;i<ASW_NUM_FIRE_EMITTERS;i++)
			{
				if (m_hFireEmitters[i].Get())
				{
					m_hFireEmitters[i]->m_bEmit = false;
					m_hFireEmitters[i]->SetDieTime(gpGlobals->curtime);
					m_hFireEmitters[i] = NULL;
				}
			}		
#endif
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

void C_ASW_Egg::TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr )
{
	Vector vecOrigin = ptr->endpos - vecDir * 4;

	FX_EggBlood( vecOrigin, -vecDir, 1 );
}


//-----------------------------------------------------------------------------
// Material proxy for egg line glow
//-----------------------------------------------------------------------------

// sinePeriod: time that it takes to go through whole sine wave in seconds (default: 1.0f)
// sineMax : the max value for the sine wave (default: 1.0f )
// sineMin: the min value for the sine wave  (default: 0.0f )
class CASW_Egg_Proxy : public CResultProxy
{
public:
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );

private:
	CFloatInput m_SinePeriod;
	CFloatInput m_SineMax;
	CFloatInput m_SineMin;
	CFloatInput m_SineTimeOffset;
};


bool CASW_Egg_Proxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;

	if (!m_SinePeriod.Init( pMaterial, pKeyValues, "sinePeriod", 1.0f ))
		return false;
	if (!m_SineMax.Init( pMaterial, pKeyValues, "sineMax", 1.0f ))
		return false;
	if (!m_SineMin.Init( pMaterial, pKeyValues, "sineMin", 0.0f ))
		return false;
	if (!m_SineTimeOffset.Init( pMaterial, pKeyValues, "timeOffset", 0.0f ))
		return false;

	return true;
}

void CASW_Egg_Proxy::OnBind( void *pC_BaseEntity )
{
	Assert( m_pResult );

	C_ASW_Egg *pEgg = static_cast<C_ASW_Egg*>( BindArgToEntity( pC_BaseEntity ) );

	float flValue;
	float flSineTimeOffset = m_SineTimeOffset.GetFloat();
	float flSineMax = m_SineMax.GetFloat();
	float flSineMin = m_SineMin.GetFloat();
	float flSinePeriod = m_SinePeriod.GetFloat();
	if (flSinePeriod == 0)
		flSinePeriod = 1;

	// get a value in [0,1]
	flValue = ( sin( 2.0f * M_PI * (gpGlobals->curtime - flSineTimeOffset) / flSinePeriod ) * 0.5f ) + 0.5f;
	// get a value in [min,max]	
	flValue = ( flSineMax - flSineMin ) * flValue + flSineMin;	

	flValue *= pEgg->m_fEggAwake;

	SetFloatResult( flValue );
}

EXPOSE_MATERIAL_PROXY( CASW_Egg_Proxy, EggAwakeSine );