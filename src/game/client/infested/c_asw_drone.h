#ifndef _INCLUDED_C_ASW_DRONE_H
#define _INCLUDED_C_ASW_DRONE_H

#include "c_asw_alien.h"

class C_ASW_Drone : public C_ASW_Alien
{
public:
	DECLARE_CLASS( C_ASW_Drone, C_ASW_Alien );
	DECLARE_CLIENTCLASS();

					C_ASW_Drone();
	virtual			~C_ASW_Drone();

	Class_T		Classify( void ) { return (Class_T) CLASS_ASW_DRONE; }
		
	virtual const Vector&	GetAimTargetPos(const Vector &vecFiringSrc, bool bWeaponPrefersFlatAiming);
	Vector					GetLocalAutoTargetRadiusPos();

private:
	C_ASW_Drone( const C_ASW_Drone & ); // not defined, not accessible
};

#endif /* _INCLUDED_C_ASW_DRONE_H */
