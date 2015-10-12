#include "cbase.h"
#include "c_baseentity.h"
#include "c_asw_antlion.h"
#include "c_asw_clientragdoll.h"
#include "asw_fx_shared.h"
#include "functionproxy.h"
#include "imaterialproxydict.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_AntLion, DT_ASW_AntLion, CASW_AntLion)
END_RECV_TABLE()

C_ASW_AntLion::C_ASW_AntLion()
{
 
}


C_ASW_AntLion::~C_ASW_AntLion()
{
	
}

void C_ASW_AntLion::SpawnClientSideEffects()
{
	//ParticleProp()->Create( "meatbug_death", PATTACH_POINT, "attach_explosion" );
}

C_BaseAnimating * C_ASW_AntLion::BecomeRagdollOnClient( void )
{
	SpawnClientSideEffects();	
	return BaseClass::BecomeRagdollOnClient();
}

C_ClientRagdoll *C_ASW_AntLion::CreateClientRagdoll( bool bRestoring )
{
	return new C_ASW_ClientRagdoll( bRestoring );
}
