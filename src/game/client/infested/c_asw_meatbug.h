#ifndef _INCLUDED_C_ASW_MEATBUG_H
#define _INCLUDED_C_ASW_MEATBUG_H

#include "c_asw_alien.h"

class C_ASW_Meatbug : public C_ASW_Alien
{
public:
	DECLARE_CLASS( C_ASW_Meatbug, C_ASW_Alien );
	DECLARE_CLIENTCLASS();

					C_ASW_Meatbug();
	virtual			~C_ASW_Meatbug();

	virtual Class_T	Classify() { return (Class_T) CLASS_ASW_MEATBUG; }
		
	// death;
	virtual C_ClientRagdoll* CreateClientRagdoll( bool bRestoring = false );
	virtual C_BaseAnimating* BecomeRagdollOnClient( void );
	void	SpawnClientSideEffects();

	virtual float GetRadius() { return 34; }
	virtual Vector GetLocalAutoTargetRadiusPos();
	
private:
	C_ASW_Meatbug( const C_ASW_Meatbug & ); // not defined, not accessible
};

#endif /* _INCLUDED_C_ASW_MEATBUG_H */