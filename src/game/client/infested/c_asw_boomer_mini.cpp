#include "cbase.h"
#include "c_asw_boomer_mini.h"
#include "c_asw_clientragdoll.h"
#include "asw_fx_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Boomer_Mini, DT_ASW_Boomer_Mini, CASW_Boomer_Mini)
END_RECV_TABLE()

C_ASW_Boomer_Mini::C_ASW_Boomer_Mini()
{
}


C_ASW_Boomer_Mini::~C_ASW_Boomer_Mini()
{
}

void C_ASW_Boomer_Mini::SpawnClientSideEffects()
{
	ParticleProp()->Create( "meatbugBoomer_explode", PATTACH_POINT, "attach_explosion" );
	ParticleProp()->Create( "boomer_low_leg_explode", PATTACH_POINT, "leg_1_explode" );
	ParticleProp()->Create( "boomer_low_leg_explode",  PATTACH_POINT, "leg_2_explode" );
	ParticleProp()->Create( "boomer_low_leg_explode",  PATTACH_POINT, "leg_3_explode" );
	ParticleProp()->Create( "boomer_up_leg_explode", PATTACH_POINT, "up_leg_1_explode" );
	ParticleProp()->Create( "boomer_up_leg_explode",  PATTACH_POINT, "up_leg_2_explode" );
	ParticleProp()->Create( "boomer_up_leg_explode",  PATTACH_POINT, "up_leg_3_explode" );

	if ( m_pQualityEffect )
	{
		m_pQualityEffect->StopEmission ( false, false, true);
	}
}

C_BaseAnimating * C_ASW_Boomer_Mini::BecomeRagdollOnClient( void )
{
	AddEffects( EF_NODRAW );
	SpawnClientSideEffects();

	BaseClass::BaseClass::BecomeRagdollOnClient();

	return NULL;
}

C_ClientRagdoll *C_ASW_Boomer_Mini::CreateClientRagdoll( bool bRestoring )
{
	return new C_ASW_ClientRagdoll( bRestoring );
}
