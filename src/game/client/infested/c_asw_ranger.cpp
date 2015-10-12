#include "cbase.h"
#include "c_baseentity.h"
#include "c_asw_ranger.h"
#include "c_asw_clientragdoll.h"
#include "asw_fx_shared.h"
#include "functionproxy.h"
#include "imaterialproxydict.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Ranger, DT_ASW_Ranger, CASW_Ranger)
END_RECV_TABLE()

C_ASW_Ranger::C_ASW_Ranger()
{
 
}


C_ASW_Ranger::~C_ASW_Ranger()
{
	
}

void C_ASW_Ranger::SpawnClientSideEffects()
{
	ParticleProp()->Create( "meatbug_death", PATTACH_POINT, "attach_explosion" );
}

C_BaseAnimating * C_ASW_Ranger::BecomeRagdollOnClient( void )
{
	SpawnClientSideEffects();	
	return BaseClass::BecomeRagdollOnClient();
}

C_ClientRagdoll *C_ASW_Ranger::CreateClientRagdoll( bool bRestoring )
{
	return new C_ASW_ClientRagdoll( bRestoring );
}
