#ifndef _INCLUDED_C_ASW_ZOMBIE_H
#define _INCLUDED_C_ASW_ZOMBIE_H

#include "c_asw_alien.h"

class C_ASW_Zombie : public C_ASW_Alien
{
public:
	DECLARE_CLASS( C_ASW_Zombie, C_ASW_Alien );
	DECLARE_CLIENTCLASS();

					C_ASW_Zombie();
	virtual			~C_ASW_Zombie();
		
	// death;
	virtual C_ClientRagdoll* CreateClientRagdoll( bool bRestoring = false );
	virtual C_BaseAnimating* BecomeRagdollOnClient( void );

	virtual void DoClientsideBloodEffect( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr );

private:
	C_ASW_Zombie( const C_ASW_Zombie & ); // not defined, not accessible
};

#endif /* _INCLUDED_C_ASW_ZOMBIE_H */