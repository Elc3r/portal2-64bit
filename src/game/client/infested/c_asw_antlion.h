#ifndef _INCLUDED_C_ASW_ANTLION_H
#define _INCLUDED_C_ASW_ANTLION_H

#include "c_asw_alien.h"

class C_ASW_AntLion : public C_ASW_Alien
{
public:
	DECLARE_CLASS( C_ASW_AntLion, C_ASW_Alien );
	DECLARE_CLIENTCLASS();

					C_ASW_AntLion();
	virtual			~C_ASW_AntLion();

	virtual Class_T	Classify() { return (Class_T) CLASS_ASW_ANTLION; }
		
	// death;
	virtual C_ClientRagdoll* CreateClientRagdoll( bool bRestoring = false );
	virtual C_BaseAnimating* BecomeRagdollOnClient( void );
	void	SpawnClientSideEffects();
private:
	C_ASW_AntLion( const C_ASW_AntLion & ); // not defined, not accessible
};

#endif /* _INCLUDED_C_ASW_ANTLION_H */
