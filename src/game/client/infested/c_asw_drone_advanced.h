#ifndef _INLCUDE_C_ASW_DRONE_ADVANCED_H
#define _INLCUDE_C_ASW_DRONE_ADVANCED_H

#include "c_asw_alien.h"
#include "tier1/interpolatedvar.h"

class C_ASW_Drone_Advanced : public C_ASW_Alien
{
public:
	DECLARE_CLASS( C_ASW_Drone_Advanced, C_ASW_Alien );
	DECLARE_CLIENTCLASS();
	DECLARE_PREDICTABLE();

					C_ASW_Drone_Advanced();
	virtual			~C_ASW_Drone_Advanced();

	virtual Class_T	Classify() { return (Class_T) CLASS_ASW_DRONE; }

	float GetRunSpeed();
	virtual void ClientThink();
	virtual void OnDataChanged( DataUpdateType_t updateType );
	void UpdatePoseParams();	
	virtual const Vector& GetAimTargetPos(const Vector &vecFiringSrc, bool bWeaponPrefersFlatAiming);
	virtual void GetPoseParameters( CStudioHdr *pStudioHdr, float poseParameter[MAXSTUDIOPOSEPARAM]);

	// aim target interface
	virtual float GetRadius() { return 29; }
	virtual bool IsAimTarget() { return true; }
	virtual Vector GetLocalAutoTargetRadiusPos();

	virtual void TakeDamage( const CTakeDamageInfo &info );		// called when entity is damaged by predicted attacks

private:
	C_ASW_Drone_Advanced( const C_ASW_Drone_Advanced & ); // not defined, not accessible
	float m_flCurrentTravelYaw;
	float m_flCurrentTravelSpeed;
	float m_flClientPoseParameter[MAXSTUDIOPOSEPARAM];
};

#endif /* _INLCUDE_C_ASW_DRONE_ADVANCED_H */