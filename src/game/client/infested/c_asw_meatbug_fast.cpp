#include "cbase.h"
#include "c_asw_meatbug_fast.h"
#include "c_asw_clientragdoll.h"
#include "asw_fx_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Meatbug_Fast, DT_ASW_Meatbug_Fast, CASW_Meatbug_Fast)

END_RECV_TABLE()

C_ASW_Meatbug_Fast::C_ASW_Meatbug_Fast()
{
}


C_ASW_Meatbug_Fast::~C_ASW_Meatbug_Fast()
{
}

void C_ASW_Meatbug_Fast::SpawnClientSideEffects()
{
 	ParticleProp()->Create( "meatbug_death", PATTACH_POINT, "attach_explosion" );
	if ( m_pQualityEffect )
	{
		m_pQualityEffect->StopEmission ( false, false, true);
	}
}

C_BaseAnimating * C_ASW_Meatbug_Fast::BecomeRagdollOnClient( void )
{
	AddEffects( EF_NODRAW );
	SpawnClientSideEffects();
	BaseClass::BaseClass::BecomeRagdollOnClient();
	return NULL;
}

C_ClientRagdoll *C_ASW_Meatbug_Fast::CreateClientRagdoll( bool bRestoring )
{
	return new C_ASW_ClientRagdoll( bRestoring );
}
