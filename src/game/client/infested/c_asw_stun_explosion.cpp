#include "cbase.h"
#include "c_asw_stun_explosion.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#define ASW_STUN_MODEL_NAME "models/swarm/PRifle/stungrenadefxmodel.mdl"
#define ASW_STUN_LIFETIME 0.40f
#define ASW_STUN_LIFETIME_SLOW 1.20f

C_ASW_Stun_Explosion::C_ASW_Stun_Explosion( void )
{
	m_fStartScale = 0.1f;
	m_fTargetScale = 0.65f;
	m_fStartTime = gpGlobals->curtime;
	SetSlowExplosion(false);	
}

void C_ASW_Stun_Explosion::SetSlowExplosion(bool bSlow)
{
	if (bSlow)
	{
		m_bSlow = true;
		m_fEndTime = gpGlobals->curtime + ASW_STUN_LIFETIME_SLOW;
	}
	else
	{
		m_bSlow = false;
		m_fEndTime = gpGlobals->curtime + ASW_STUN_LIFETIME;
	}
}
	
// scale us up over time
void C_ASW_Stun_Explosion::ApplyBoneMatrixTransform( matrix3x4_t& transform )
{
	BaseClass::ApplyBoneMatrixTransform( transform );

	float fDiff = m_fTargetScale - m_fStartScale;
	float fRange = (m_fEndTime - m_fStartTime);
	if (fRange > 0)
	{
		float fFraction = sin(((gpGlobals->curtime - m_fStartTime) / fRange) * 1.5708f);
		float fScale = m_fStartScale + fDiff * fFraction;

		VectorScale( transform[0], fScale, transform[0] );
		VectorScale( transform[1], fScale, transform[1] );
		VectorScale( transform[2], fScale, transform[2] );

		int iAlpha = 255.0f * 
					  ( (fFraction < 0.5f) ? 1.0f		// fully visible for first half of explosion
					  : (0.5f - (fFraction - 0.5f)) * 2.0f);		// linear fade out over second half
		if (m_bSlow)	// slow explosions are more faded out
			iAlpha *= 0.5f;
		SetRenderAlpha( iAlpha );
	}
}


C_ASW_Stun_Explosion *C_ASW_Stun_Explosion::CreateClientsideStunExplosion(Vector vecOrigin, bool bSlow)
{
	C_ASW_Stun_Explosion *pStun = new C_ASW_Stun_Explosion;

	if (!pStun)
		return NULL;

	if (!pStun->InitializeAsClientEntity( ASW_STUN_MODEL_NAME, false ))
	{
		pStun->Release();
		return NULL;
	}

	pStun->SetAbsOrigin( vecOrigin );	
	pStun->SetRenderMode( kRenderTransAlpha );
	pStun->SetSlowExplosion(bSlow);

	if (bSlow)
		pStun->SetNextClientThink(gpGlobals->curtime + ASW_STUN_LIFETIME_SLOW);
	else
		pStun->SetNextClientThink(gpGlobals->curtime + ASW_STUN_LIFETIME);

	return pStun;
}

void C_ASW_Stun_Explosion::ClientThink()
{
	Release();
}