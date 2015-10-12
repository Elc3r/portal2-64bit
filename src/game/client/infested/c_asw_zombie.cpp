#include "cbase.h"
#include "c_asw_zombie.h"
#include "c_asw_clientragdoll.h"
#include "asw_fx_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Zombie, DT_ASW_Zombie, CASW_Zombie)

END_RECV_TABLE()

C_ASW_Zombie::C_ASW_Zombie()
{
}


C_ASW_Zombie::~C_ASW_Zombie()
{
}

C_BaseAnimating * C_ASW_Zombie::BecomeRagdollOnClient( void )
{
	C_BaseAnimating* pEnt = BaseClass::BaseClass::BecomeRagdollOnClient();
	C_ASW_ClientRagdoll* pRagdoll = dynamic_cast<C_ASW_ClientRagdoll*>( pEnt );
	if ( pRagdoll )
	{
		pRagdoll->ParticleProp()->Create( "zombie_death", PATTACH_ABSORIGIN_FOLLOW );
	}
	return pEnt;
}

C_ClientRagdoll *C_ASW_Zombie::CreateClientRagdoll( bool bRestoring )
{
	return new C_ASW_ClientRagdoll( bRestoring );
}

void C_ASW_Zombie::DoClientsideBloodEffect( const CTakeDamageInfo &info, const Vector &vecDir, trace_t *ptr )
{
	UTIL_ASW_BloodDrips( ptr->endpos - vecDir * 4, -vecDir, BLOOD_COLOR_RED, 1 );
}