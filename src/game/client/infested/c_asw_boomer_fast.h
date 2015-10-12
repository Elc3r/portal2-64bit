#ifndef _INCLUDED_C_ASW_BOOMER_FAST_H
#define _INCLUDED_C_ASW_BOOMER__FAST_H

#include "c_asw_meatbug.h"

class C_ASW_Boomer_Fast : public C_ASW_Meatbug	
{
public:
	DECLARE_CLASS( C_ASW_Boomer_Fast, C_ASW_Meatbug )
	DECLARE_CLIENTCLASS();

					C_ASW_Boomer_Fast();
	virtual			~C_ASW_Boomer_Fast();
		
	// death;
	virtual C_ClientRagdoll* CreateClientRagdoll( bool bRestoring = false );
	virtual C_BaseAnimating* BecomeRagdollOnClient( void );
	void SpawnClientSideEffects();

private:
	C_ASW_Boomer_Fast( const C_ASW_Boomer_Fast & ); // not defined, not accessible
};

#endif /* _INCLUDED_C_ASW_BOOMER_FAST_H */