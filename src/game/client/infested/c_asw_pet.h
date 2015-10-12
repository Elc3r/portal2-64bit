#ifndef _C_ASW_PET_H
#define _C_ASW_PET_H

#if defined( _WIN32 )
#pragma once
#endif

#include "c_ai_basenpc.h"


class C_ASW_Pet : public C_AI_BaseNPC
{
public:
	DECLARE_CLASS( C_ASW_Pet, C_AI_BaseNPC );
	DECLARE_CLIENTCLASS();

	C_ASW_Pet();
	virtual			~C_ASW_Pet();

	virtual Class_T	Classify() { return (Class_T) CLASS_ASW_TECH_FLYING_PET; }

	virtual void ProcessMuzzleFlashEvent();
	float GetMuzzleFlashScale();
	int GetMuzzleAttachment();
	virtual void ASWPetTracer( const Vector &vecEnd );
	virtual void OnDataChanged( DataUpdateType_t updateType );

	// target painting
	void UpdatePaintEffect();
	CNetworkHandle( CBaseEntity, m_hPaintTarget );
	EHANDLE m_hLastPaintTarget;
	CUtlReference<CNewParticleEffect> m_pPaintEffect;

	virtual void UpdateOnRemove();
	virtual void RemoveEffects();

private:
	C_ASW_Pet( const C_ASW_Pet & ); // not defined, not accessible
};


#endif // _C_ASW_PET_H