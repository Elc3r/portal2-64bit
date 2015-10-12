#ifndef _INCLUDED_C_ASW_EGG_H
#define _INCLUDED_C_ASW_EGG_H

#include "iasw_client_aim_target.h"

class CNewParticleEffect;

class C_ASW_Egg : public C_BaseAnimating, public IASW_Client_Aim_Target, public IHealthTracked
{
public:
	DECLARE_CLASS( C_ASW_Egg, C_BaseAnimating );
	DECLARE_CLIENTCLASS();

					C_ASW_Egg();
	virtual			~C_ASW_Egg();

	virtual Class_T	Classify() { return (Class_T) CLASS_ASW_EGG; }

	virtual void TraceAttack( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );
	virtual void OnDataChanged( DataUpdateType_t type );
	virtual void UpdateFireEmitters();
	virtual void UpdateOnRemove();

	virtual void ClientThink();

	// aim target interface
	IMPLEMENT_AUTO_LIST_GET();
	virtual float GetRadius() { return 28; }
	virtual bool IsAimTarget() { return GetHealth() > 0; }
	virtual const Vector& GetAimTargetPos(const Vector &vecFiringSrc, bool bWeaponPrefersFlatAiming) { return WorldSpaceCenter(); }
	virtual const Vector& GetAimTargetRadiusPos(const Vector &vecFiringSrc) { return WorldSpaceCenter(); }

	// IHealthTracked
	virtual void PaintHealthBar( class CASWHud3DMarineNames *pSurface );

	// health
	virtual int	GetHealth() const { return m_iHealth; }
	int GetMaxHealth( void ) const { return m_iMaxHealth; }
	int  m_iMaxHealth;

	bool m_bClientOnFire;
	CNetworkVar(bool, m_bOnFire);
	CUtlReference<CNewParticleEffect> m_pBurningEffect;
	float m_fEggAwake;	// controls green lines on the outside

	float m_fScaleBreathRate;
	float m_fScaleStart;
	float m_fCurrentScale;
	float m_fCurrentScaleVelocity;

private:
	C_ASW_Egg( const C_ASW_Egg & ); // not defined, not accessible
};

#endif // _INCLUDED_C_ASW_EGG_H