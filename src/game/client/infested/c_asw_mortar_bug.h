#ifndef _INCLUDED_C_ASW_MORTAR_BUG_H
#define _INCLUDED_C_ASW_MORTAR_BUG_H

#include "c_asw_alien.h"

class C_ASW_Mortar_Bug : public C_ASW_Alien
{
public:
	DECLARE_CLASS( C_ASW_Mortar_Bug, C_ASW_Alien );
	DECLARE_CLIENTCLASS();

					C_ASW_Mortar_Bug();
	virtual			~C_ASW_Mortar_Bug();

	virtual Class_T	Classify() { return (Class_T) CLASS_ASW_MORTAR_BUG; }
		
	// death;
	virtual C_ClientRagdoll* CreateClientRagdoll( bool bRestoring = false );
	virtual C_BaseAnimating* BecomeRagdollOnClient( void );
	void	SpawnClientSideEffects();
private:
	C_ASW_Mortar_Bug( const C_ASW_Mortar_Bug & ); // not defined, not accessible
};

#endif /* _INCLUDED_C_ASW_MORTAR_BUG_H */
