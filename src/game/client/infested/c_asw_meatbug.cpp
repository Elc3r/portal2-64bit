#include "cbase.h"
#include "c_baseentity.h"
#include "c_asw_meatbug.h"
#include "c_asw_clientragdoll.h"
#include "asw_fx_shared.h"
#include "functionproxy.h"
#include "imaterialproxydict.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Meatbug, DT_ASW_Meatbug, CASW_Meatbug)
END_RECV_TABLE()

C_ASW_Meatbug::C_ASW_Meatbug()
{
 
}


C_ASW_Meatbug::~C_ASW_Meatbug()
{
}

void C_ASW_Meatbug::SpawnClientSideEffects()
{
	ParticleProp()->Create( "meatbug_death", PATTACH_POINT, "attach_explosion" );
}

C_BaseAnimating * C_ASW_Meatbug::BecomeRagdollOnClient( void )
{

	SpawnClientSideEffects();	
	return BaseClass::BecomeRagdollOnClient();
}

C_ClientRagdoll *C_ASW_Meatbug::CreateClientRagdoll( bool bRestoring )
{
	return new C_ASW_ClientRagdoll( bRestoring );
}

Vector C_ASW_Meatbug::GetLocalAutoTargetRadiusPos()
{
	Vector vecAimTargetPos = GetAbsOrigin();
	vecAimTargetPos.z += 44;
	return vecAimTargetPos;
}

/*
//-----------------------------------------------------------------------------
// Material proxy for meatbug's glow
//-----------------------------------------------------------------------------

class CASW_Meatbug_Proxy : public CResultProxy
{
public:
	virtual bool Init( IMaterial *pMaterial, KeyValues *pKeyValues );
	virtual void OnBind( void *pC_BaseEntity );

private:
	CFloatInput m_IllumTint1;
	CFloatInput m_IllumTint2;
	CFloatInput m_IllumTint3;
};


bool CASW_Meatbug_Proxy::Init( IMaterial *pMaterial, KeyValues *pKeyValues )
{
	if (!CResultProxy::Init( pMaterial, pKeyValues ))
		return false;
	SetFloatResult( 1 );
	return true;
}

void CASW_Meatbug_Proxy::OnBind( void *pC_BaseEntity )
{
	Assert( m_pResult );

	C_ASW_Meatbug *pMeatbug = static_cast<C_ASW_Meatbug*>( BindArgToEntity( pC_BaseEntity ) );

	if ( pMeatbug->m_bChampion )
		SetFloatResult( 4 );

}

EXPOSE_MATERIAL_PROXY( CASW_Meatbug_Proxy, ChampionGlow );
*/