#ifndef __INCLUDE_C_ASW_BOOMER_MINI_H
#define __INCLUDE_C_ASW_BOOMER_MINI_H

#include "c_asw_alien.h"

class C_ASW_Boomer_Mini : public C_ASW_Alien
{
public:
	DECLARE_CLASS( C_ASW_Boomer_Mini, C_ASW_Alien )
	DECLARE_CLIENTCLASS();

					C_ASW_Boomer_Mini();
	virtual			~C_ASW_Boomer_Mini();

	virtual Class_T	Classify() { return (Class_T) CLASS_ASW_BOOMERMINI; }
		
	// death;
	virtual C_ClientRagdoll* CreateClientRagdoll( bool bRestoring = false );
	virtual C_BaseAnimating* BecomeRagdollOnClient( void );
	void SpawnClientSideEffects();

private:
	C_ASW_Boomer_Mini ( const C_ASW_Boomer_Mini & ); // not defined, not accessible
};

#endif // __INCLUDE_C_ASW_BOOMER_MINI_H