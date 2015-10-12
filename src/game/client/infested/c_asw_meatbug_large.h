#ifndef _INCLUDED_C_ASW_MEATBUG_FAST_H
#define _INCLUDED_C_ASW_MEATBUG__FAST_H

#include "c_asw_meatbug.h"

class C_ASW_Meatbug_Large : public C_ASW_Meatbug
{
public:
	DECLARE_CLASS( C_ASW_Meatbug_Large, C_ASW_Meatbug );
	DECLARE_CLIENTCLASS();

					C_ASW_Meatbug_Large();
	virtual			~C_ASW_Meatbug_Large();
		
	// death;
	virtual C_ClientRagdoll* CreateClientRagdoll( bool bRestoring = false );
	virtual C_BaseAnimating* BecomeRagdollOnClient( void );
	void SpawnClientSideEffects();

private:
	C_ASW_Meatbug_Large( const C_ASW_Meatbug_Large & ); // not defined, not accessible
};

#endif /* _INCLUDED_C_ASW_MEATBUG_LARGE_H */