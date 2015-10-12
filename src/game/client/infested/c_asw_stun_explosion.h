#ifndef _INCLUDED_C_ASW_STUN_EXPLOSION_H
#define _INCLUDED_C_ASW_STUN_EXPLOSION_H
#ifdef _WIN32
#pragma once
#endif

class C_ASW_Stun_Explosion : public C_BaseAnimating
{
	DECLARE_CLASS( C_ASW_Stun_Explosion, C_BaseAnimating );	

public:

	C_ASW_Stun_Explosion();

	void ApplyBoneMatrixTransform( matrix3x4_t& transform );
	virtual void ClientThink();
	void SetSlowExplosion(bool bSlow);
	virtual RenderableTranslucencyType_t ComputeTranslucencyType( ) { return RENDERABLE_IS_TRANSLUCENT; }

	static C_ASW_Stun_Explosion *CreateClientsideStunExplosion(Vector vecOrigin, bool bSlow);

	float m_fStartScale;
	float m_fTargetScale;
	float m_fStartTime;
	float m_fEndTime;
	bool m_bSlow;
};

#endif //_INCLUDED_C_ASW_STUN_EXPLOSION_H