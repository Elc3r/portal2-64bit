#include "cbase.h"
#include "c_asw_item_crate_multi.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Item_Crate_TwoMan_Model, DT_ASW_Item_Crate_Multi_Model, CASW_Item_Crate_TwoMan_Model )
RecvPropBool( RECVINFO(m_bUsable) ),
RecvPropEHandle( RECVINFO(m_hSlot0User) ),
RecvPropEHandle( RECVINFO(m_hSlot1User) ),
END_RECV_TABLE()

void C_ASW_Item_Crate_TwoMan_Model::OnDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnDataChanged( updateType );	

	if ( updateType == DATA_UPDATE_CREATED)
	{
		InitializeEffects();
	}
	else if ( updateType == DATA_UPDATE_DATATABLE_CHANGED )
	{
		UpdateEffects();
	}
}



bool C_ASW_Item_Crate_TwoMan_Model::GetUseAction( ASWUseAction &action, C_ASW_Marine *pUser )
{
	// AssertMsg( false, "Not implemented" );
	return false;
}

bool C_ASW_Item_Crate_TwoMan_Model::IsUsable( C_BaseEntity *pUser )
{
	static ConVarRef asw_multicrate_use_radius("asw_multicrate_use_radius");
	return m_bUsable && 
		( this->GetAbsOrigin().DistToSqr( pUser->GetAbsOrigin() ) <= Sqr(asw_multicrate_use_radius.GetFloat()) );
}

void C_ASW_Item_Crate_TwoMan_Model::UpdateEffects()
{
	for ( int i = 0 ; i < 2 ; ++i )
	{
		CBaseEntity *pAttachedMarine = NULL;
		if ( i == 0 )
		{
			pAttachedMarine = m_hSlot0User.Get();
		}
		else
		{
			pAttachedMarine = m_hSlot1User.Get();
		}
		bool bMarineIsAttached = ( pAttachedMarine != NULL );
		if ( bMarineIsAttached != m_bShadowLightStatus[i] )
		{
			// kill the old effect
			if ( m_pParticleEffects[i] )
				ParticleProp()->StopEmissionAndDestroyImmediately( m_pParticleEffects[i] );
			// make the appropriate new effect
			
			CNewParticleEffect *pParticleEffect = ParticleProp()->Create( 
				bMarineIsAttached ? "multi_crate_on" : "multi_crate_off",
				PATTACH_POINT_FOLLOW,
				( i == 0 ? "light0" : "light1" ) );
			Assert( pParticleEffect );
			m_pParticleEffects[i] = pParticleEffect;
			m_bShadowLightStatus[i] = bMarineIsAttached;
		}
	}
}

void C_ASW_Item_Crate_TwoMan_Model::RemoveEffects()
{
	for ( int i = 0 ; i < 2 ; ++i )
	{
		if ( m_pParticleEffects[i] )
		{
			ParticleProp()->StopEmission( m_pParticleEffects[i] );
			m_pParticleEffects[i] = NULL;
		}
	}
}

void C_ASW_Item_Crate_TwoMan_Model::InitializeEffects()
{
	m_bShadowLightStatus[0] = false;
	m_bShadowLightStatus[1] = false;


	for ( int i = 0 ; i < 2 ; ++i )
	{
		CNewParticleEffect *pParticleEffect = ParticleProp()->Create( 
			"multi_crate_off",
			PATTACH_POINT_FOLLOW,
			( i == 0 ? "light0" : "light1" ) );
		Assert( pParticleEffect );
		m_pParticleEffects[i] = pParticleEffect;
	}
}


/////////// TEAM CRATE - will move to own file later //////////////////


IMPLEMENT_CLIENTCLASS_DT( C_ASW_Item_Crate_Team_Model, DT_ASW_Item_Crate_Team_Model, CASW_Item_Crate_Team_Model )
	RecvPropBool( RECVINFO(m_bUsable) ),
	RecvPropArray3( RECVINFO_ARRAY(m_hSlotUsers), RecvPropEHandle( RECVINFO( m_hSlotUsers[0] ) ) ),
	RecvPropArray3( RECVINFO_ARRAY(m_bEnabledSlots), RecvPropBool( RECVINFO( m_bEnabledSlots[0] ) ) ),
END_RECV_TABLE()

signed char C_ASW_Item_Crate_Team_Model::s_nLightAttachmentPoints[ kNumExpectedMaxPlayers ] = {-1,-1,-1,-1};

void C_ASW_Item_Crate_Team_Model::OnDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnDataChanged( updateType );	

	if ( updateType == DATA_UPDATE_CREATED)
	{
		InitializeStatics();
		InitializeEffects();
	}
	else if ( updateType == DATA_UPDATE_DATATABLE_CHANGED )
	{
		UpdateEffects();
	}
}

void C_ASW_Item_Crate_Team_Model::InitializeStatics()
{
	// initialized already?
	if (s_nLightAttachmentPoints[0] >= 0)
	{
		return;
	}

	Assert( LookupAttachment( "light3" ) < 256 );

	s_nLightAttachmentPoints[0] = LookupAttachment( "light0" );
	s_nLightAttachmentPoints[1] = LookupAttachment( "light1" );
	s_nLightAttachmentPoints[2] = LookupAttachment( "light2" );
	s_nLightAttachmentPoints[3] = LookupAttachment( "light3" );
}

bool C_ASW_Item_Crate_Team_Model::GetUseAction( ASWUseAction &action, C_ASW_Marine *pUser )
{
	// AssertMsg( false, "Not implemented" );
	return false;
}

bool C_ASW_Item_Crate_Team_Model::IsUsable( C_BaseEntity *pUser )
{
	static ConVarRef asw_multicrate_use_radius("asw_multicrate_use_radius");
	return m_bUsable && 
		( this->GetAbsOrigin().DistToSqr( pUser->GetAbsOrigin() ) <= Sqr(asw_multicrate_use_radius.GetFloat()) );
}

void C_ASW_Item_Crate_Team_Model::UpdateEffects()
{
	for ( int i = 0; i < kNumExpectedMaxPlayers ; ++i )
	{
		if ( m_bEnabledSlots[i] )
		{
			C_BaseEntity *pAttachedMarine = (m_hSlotUsers[i].Get());
			bool bMarineIsAttached = ( pAttachedMarine != NULL );
			if ( bMarineIsAttached != m_bShadowLightStatus[i] )
			{
				// kill the old effect
				if ( m_pParticleEffects[i] )
					ParticleProp()->StopEmissionAndDestroyImmediately( m_pParticleEffects[i] );
				// make the appropriate new effect

				CNewParticleEffect *pParticleEffect = ParticleProp()->Create( 
					bMarineIsAttached ? "multi_crate_on" : "multi_crate_off",
					PATTACH_POINT_FOLLOW,
					s_nLightAttachmentPoints[i] );
				Assert( pParticleEffect );
				m_pParticleEffects[i] = pParticleEffect;
				m_bShadowLightStatus[i] = bMarineIsAttached;
			}
		}
		else
		{
			// this slot is not enabled and should have no light.
			if ( m_pParticleEffects[i] )
				ParticleProp()->StopEmissionAndDestroyImmediately( m_pParticleEffects[i] );
		}
	}
}


void C_ASW_Item_Crate_Team_Model::RemoveEffects()
{
	for ( int i = 0 ; i < kNumExpectedMaxPlayers ; ++i )
	{
		if ( m_pParticleEffects[i] )
		{
			ParticleProp()->StopEmission( m_pParticleEffects[i] );
			m_pParticleEffects[i] = NULL;
		}
	}
}

void C_ASW_Item_Crate_Team_Model::InitializeEffects()
{
	Assert( sizeof(m_bShadowLightStatus) == 4 );
	memset( m_bShadowLightStatus, 0, sizeof(m_bShadowLightStatus) );

	for ( int i = 0 ; i < kNumExpectedMaxPlayers ; ++i )
	{
		if ( m_bEnabledSlots[i] )
		{
			CNewParticleEffect *pParticleEffect = ParticleProp()->Create( 
				"multi_crate_off",
				PATTACH_POINT_FOLLOW,
				s_nLightAttachmentPoints[i] );
			Assert( pParticleEffect );
			m_pParticleEffects[i] = pParticleEffect;
		}
	}
}
