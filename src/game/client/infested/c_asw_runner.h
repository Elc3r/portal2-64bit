#ifndef _INCLUDED_C_ASW_RUNNER_H
#define _INCLUDED_C_ASW_RUNNER_H

#include "c_asw_alien.h"

class C_ASW_Runner : public C_ASW_Alien
{
public:
	DECLARE_CLASS( C_ASW_Runner, C_ASW_Alien );
	DECLARE_CLIENTCLASS();

					C_ASW_Runner();
	virtual			~C_ASW_Runner();

	Class_T		Classify( void ) { return (Class_T) CLASS_ASW_RUNNER; }
		
	// death;
	virtual C_ClientRagdoll* CreateClientRagdoll( bool bRestoring = false );
	virtual C_BaseAnimating* BecomeRagdollOnClient( void );
	void	SpawnClientSideEffects();

	const char *GetDeathParticleEffectName( void ) { return "minidrone_death"; }
private:
	C_ASW_Runner( const C_ASW_Runner & ); // not defined, not accessible
};

#endif /* _INCLUDED_C_ASW_RUNNER_H */
