#ifndef _C_ASW_AOEGREN_PROJECTILE_H
#define _C_ASW_AOEGREN_PROJECTILE_H
#pragma once

struct dlight_t;

#include "c_pixel_visibility.h"

class C_ASW_AOEGrenade_Projectile : public C_BaseCombatCharacter
{
public:
	DECLARE_CLASS( C_ASW_AOEGrenade_Projectile, C_BaseCombatCharacter );
	DECLARE_CLIENTCLASS();

	C_ASW_AOEGrenade_Projectile();
	virtual ~C_ASW_AOEGrenade_Projectile();

	void	OnDataChanged( DataUpdateType_t updateType );
	virtual void	ClientThink( void );
	void	NotifyDestroyParticle( Particle* pParticle );
	void	NotifyShouldTransmit( ShouldTransmitState_t state );
	void	RestoreResources( void );
	void	UpdateTargetAOEEffects( void );
	void	UpdatePingEffects( void );
	const Vector& GetEffectOrigin();
	virtual float GetEffectRadius( void ) { return m_flRadius.Get(); }

	virtual Color GetGrenadeColor( void ) { return Color( 16, 16, 80, 255 ); }
	virtual const char* GetLoopSoundName( void ) { return "ASW_BuffGrenade.BuffLoop"; }
	virtual const char* GetStartSoundName( void ) { return "ASW_BuffGrenade.StartBuff"; }
	virtual const char* GetActivateSoundName( void ) { return "ASW_BuffGrenade.GrenadeActivate"; }
	virtual const char* GetPingEffectName( void ) { return "buffgrenade_pulse"; }
	virtual const char* GetArcEffectName( void ) { return "buffgrenade_attach_arc"; }
	virtual const char* GetArcAttachmentName( void ) { return "beam_attach"; }

	float	m_flTimeBurnOut;
	float	m_flScale;
	bool	m_bSettled;
	dlight_t *m_pDLight;
	float	m_fStartLightTime;
	float	m_fLightRadius;

	pixelvis_handle_t m_queryHandle;

	// sound
	void SoundShutdown();
	void SoundInit();
	virtual void UpdateOnRemove();
	virtual void OnRestore();
	CSoundPatch		*m_pLoopedSound;

	bool m_bUpdateAOETargets;
	CUtlVector< CHandle<C_BaseEntity> > m_hAOETargets;

private:
	bool	m_bPlayingSound;
	CNetworkVar( float, m_flRadius );

	C_ASW_AOEGrenade_Projectile( const C_ASW_AOEGrenade_Projectile & );

	struct AOETargetEffects_t
	{
		C_BaseEntity		*pTarget;
		CUtlReference<CNewParticleEffect> pEffect;
#ifdef DEBUG
		AOETargetEffects_t * me;
		AOETargetEffects_t() { me = this; }
#endif
	};

	typedef CUtlFixedLinkedList<AOETargetEffects_t> AOEGrenTargetFXList_t;
	AOEGrenTargetFXList_t m_hAOETargetEffects;

	CUtlReference<CNewParticleEffect> m_pPulseEffect;
};


#endif // _C_ASW_AOEGREN_PROJECTILE_H