#include "cbase.h"
#include "c_baseentity.h"
#include "c_asw_runner.h"
#include "c_asw_clientragdoll.h"
#include "asw_fx_shared.h"
#include "functionproxy.h"
#include "imaterialproxydict.h"
#include "engine/ivdebugoverlay.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Runner, DT_ASW_Runner, CASW_Runner)
END_RECV_TABLE()

ConVar asw_runner_gib_time("asw_runner_gib_time", "0.15", 0, "Minimum time a Runner ragdoll will stay around before gibbing");

C_ASW_Runner::C_ASW_Runner()
{
 
}


C_ASW_Runner::~C_ASW_Runner()
{
	
}

void C_ASW_Runner::SpawnClientSideEffects()
{
	ParticleProp()->Create( "meatbug_death", PATTACH_POINT, "attach_explosion" );
}

C_BaseAnimating * C_ASW_Runner::BecomeRagdollOnClient( void )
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

C_ClientRagdoll *C_ASW_Runner::CreateClientRagdoll( bool bRestoring )
{
	return new C_ASW_ClientRagdoll( bRestoring );
}

/*
//-----------------------------------------------------------------------------
// Material proxy for Shaman's glow
//-----------------------------------------------------------------------------

class CASW_Shaman_Proxy : public CResultProxy
{
public:
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );

private:
	CFloatInput m_IllumTint1;
	CFloatInput m_IllumTint2;
	CFloatInput m_IllumTint3;
};


bool CASW_Shaman_Proxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;
	SetFloatResult( 1 );
	return true;
}

void CASW_Shaman_Proxy::OnBind( void *pC_BaseEntity )
{
	Assert( m_pResult );

	C_ASW_Runner *pShaman = static_cast<C_ASW_Runner*>( BindArgToEntity( pC_BaseEntity ) );

	if ( pShaman->m_bChampion )
		SetFloatResult( 4 );

}

EXPOSE_MATERIAL_PROXY( CASW_Shaman_Proxy, ChampionGlow );
*/
