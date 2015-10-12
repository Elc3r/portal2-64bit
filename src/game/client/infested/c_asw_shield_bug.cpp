#include "cbase.h"
#include "c_baseentity.h"
#include "c_asw_shield_bug.h"
#include "c_asw_clientragdoll.h"
#include "asw_fx_shared.h"
#include "functionproxy.h"
#include "imaterialproxydict.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Shield_Bug, DT_ASW_Shield_Bug, CASW_Shield_Bug)
END_RECV_TABLE()

C_ASW_Shield_Bug::C_ASW_Shield_Bug()
{
 
}


C_ASW_Shield_Bug::~C_ASW_Shield_Bug()
{
	
}

void C_ASW_Shield_Bug::SpawnClientSideEffects()
{
	ParticleProp()->Create( "meatbug_death", PATTACH_POINT, "attach_explosion" );
}

C_BaseAnimating * C_ASW_Shield_Bug::BecomeRagdollOnClient( void )
{
	C_BaseAnimating* pEnt = BaseClass::BaseClass::BecomeRagdollOnClient();
	C_ASW_ClientRagdoll* pRagdoll = dynamic_cast<C_ASW_ClientRagdoll*>( pEnt );
	if ( pRagdoll )
	{
		SpawnClientSideEffects();	
	}
	
	return pEnt;
}

C_ClientRagdoll *C_ASW_Shield_Bug::CreateClientRagdoll( bool bRestoring )
{
	return new C_ASW_ClientRagdoll( bRestoring );
}

/*
//-----------------------------------------------------------------------------
// Material proxy for Shaman's glow
//-----------------------------------------------------------------------------

class CASW_Shaman_Proxy : public CResultProxy
{
public:
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );

private:
	CFloatInput m_IllumTint1;
	CFloatInput m_IllumTint2;
	CFloatInput m_IllumTint3;
};


bool CASW_Shaman_Proxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;
	SetFloatResult( 1 );
	return true;
}

void CASW_Shaman_Proxy::OnBind( void *pC_BaseEntity )
{
	Assert( m_pResult );

	C_ASW_Shield_Bug *pShaman = static_cast<C_ASW_Shield_Bug*>( BindArgToEntity( pC_BaseEntity ) );

	if ( pShaman->m_bChampion )
		SetFloatResult( 4 );

}

EXPOSE_MATERIAL_PROXY( CASW_Shaman_Proxy, ChampionGlow );
*/
