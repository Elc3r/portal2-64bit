#include "cbase.h"
#include "c_asw_meatbug_large.h"
#include "c_asw_clientragdoll.h"
#include "asw_fx_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Meatbug_Large, DT_ASW_Meatbug_Large, CASW_Meatbug_Large)

END_RECV_TABLE()

C_ASW_Meatbug_Large::C_ASW_Meatbug_Large()
{
}


C_ASW_Meatbug_Large::~C_ASW_Meatbug_Large()
{
}

void C_ASW_Meatbug_Large::SpawnClientSideEffects()
{
 	ParticleProp()->Create( "meatbug_death", PATTACH_POINT, "attach_explosion" );
	if ( m_pQualityEffect )
	{
		m_pQualityEffect->StopEmission ( false, false, true);
	}
}

C_BaseAnimating * C_ASW_Meatbug_Large::BecomeRagdollOnClient( void )
{

	C_BaseAnimating* pEnt = BaseClass::BecomeRagdollOnClient();
	C_ASW_ClientRagdoll* pRagdoll = dynamic_cast<C_ASW_ClientRagdoll*>( pEnt );
	if ( pRagdoll )
	{
		SpawnClientSideEffects();	
	}

	return pEnt;
}

C_ClientRagdoll *C_ASW_Meatbug_Large::CreateClientRagdoll( bool bRestoring )
{
	return new C_ASW_ClientRagdoll( bRestoring );
}
