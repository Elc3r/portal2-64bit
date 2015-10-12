#include "cbase.h"
#include "c_baseentity.h"
#include "c_asw_mortar_bug.h"
#include "c_asw_clientragdoll.h"
#include "asw_fx_shared.h"
#include "functionproxy.h"
#include "imaterialproxydict.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Mortar_Bug, DT_ASW_Mortar_Bug, CASW_Mortar_Bug)
END_RECV_TABLE()

C_ASW_Mortar_Bug::C_ASW_Mortar_Bug()
{
 
}


C_ASW_Mortar_Bug::~C_ASW_Mortar_Bug()
{
	
}

void C_ASW_Mortar_Bug::SpawnClientSideEffects()
{
	ParticleProp()->Create( "mortarbug_death", PATTACH_POINT, "attach_explosion" );
}

C_BaseAnimating * C_ASW_Mortar_Bug::BecomeRagdollOnClient( void )
{

	SpawnClientSideEffects();	
	return BaseClass::BecomeRagdollOnClient();

}

C_ClientRagdoll *C_ASW_Mortar_Bug::CreateClientRagdoll( bool bRestoring )
{
	return new C_ASW_ClientRagdoll( bRestoring );
}
