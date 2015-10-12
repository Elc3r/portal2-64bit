#ifndef _INCLUDED_C_ASW_MEATBUG_FAST_H
#define _INCLUDED_C_ASW_MEATBUG__FAST_H

#include "c_asw_meatbug.h"

class C_ASW_Meatbug_Fast : public C_ASW_Meatbug
{
public:
	DECLARE_CLASS( C_ASW_Meatbug_Fast, C_ASW_Meatbug );
	DECLARE_CLIENTCLASS();

					C_ASW_Meatbug_Fast();
	virtual			~C_ASW_Meatbug_Fast();
		
	// death;
	virtual C_ClientRagdoll* CreateClientRagdoll( bool bRestoring = false );
	virtual C_BaseAnimating* BecomeRagdollOnClient( void );
	void SpawnClientSideEffects();

private:
	C_ASW_Meatbug_Fast( const C_ASW_Meatbug_Fast & ); // not defined, not accessible
};

#endif /* _INCLUDED_C_ASW_MEATBUG_FAST_H */