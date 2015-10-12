#include "cbase.h"
#include "c_asw_pet.h"
#include "c_asw_fx.h"
#include "c_user_message_register.h"
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


IMPLEMENT_CLIENTCLASS_DT( C_ASW_Pet, DT_ASW_Pet, CASW_Pet )
	RecvPropEHandle	( RECVINFO( m_hPaintTarget ) ),
END_RECV_TABLE()


C_ASW_Pet::C_ASW_Pet()
{
	
}

C_ASW_Pet::~C_ASW_Pet()
{

}

int C_ASW_Pet::GetMuzzleAttachment( void )
{
	int iPoint = LookupAttachment( "muzzle" );
	if ( iPoint <= 0 )
	{
		iPoint = LookupAttachment( "eyes" );
	}
	return iPoint;
}

float C_ASW_Pet::GetMuzzleFlashScale( void )
{
	return 2.0f;
}

void C_ASW_Pet::ProcessMuzzleFlashEvent()
{
	// attach muzzle flash particle system effect
	int iAttachment = GetMuzzleAttachment();		

	if ( iAttachment > 0 )
	{		
		float flScale = GetMuzzleFlashScale();
		FX_ASW_MuzzleEffectAttached( flScale, GetRefEHandle(), iAttachment, NULL, false );	
	}
	Vector attachOrigin;
	QAngle attachAngles;

	int iBrassAttachment = LookupAttachment( "eject" );
	if( iAttachment < 0 )
	{
		iBrassAttachment = LookupAttachment( "light" );
	}
	if( iAttachment != -1 )
	{
		EjectParticleBrass( "weapon_shell_casing_rifle", iBrassAttachment );
	}
	BaseClass::ProcessMuzzleFlashEvent();
}

void C_ASW_Pet::ASWPetTracer( const Vector &vecEnd )
{
	MDLCACHE_CRITICAL_SECTION();
	Vector vecStart;
	QAngle vecAngles;

	if ( IsDormant() )
		return;

	C_BaseAnimating::PushAllowBoneAccess( true, false, "ASWPetTracer" );

	ProcessMuzzleFlashEvent();

	// Get the muzzle origin
	if ( !GetAttachment( GetMuzzleAttachment(), vecStart, vecAngles ) )
	{
		Msg( "Failed to find muzzle flash attachment for pet\n" );
		return;
	}

	FX_ASWTracer( vecStart, vecEnd, 3000, false, false );

	// do a trace to the hit surface for impacts
	trace_t tr;
	Vector diff = vecStart - vecEnd;
	diff.NormalizeInPlace();
	diff *= 6;	// go 6 inches away from surfaces
	CTraceFilterSimple traceFilter( this, COLLISION_GROUP_NONE );
	UTIL_TraceLine(vecEnd + diff, vecEnd - diff, MASK_SHOT, &traceFilter, &tr);
	// do impact effect
	UTIL_ImpactTrace( &tr, DMG_BULLET );

	C_BaseAnimating::PopBoneAccess( "ASWPetTracer" );
}

void __MsgFunc_ASWPetTracer( bf_read &msg )
{
	int iEntIndex = msg.ReadShort();		
	C_ASW_Pet *pPet = dynamic_cast<C_ASW_Pet*>( ClientEntityList().GetEnt( iEntIndex ) );		// turn iMarine ent index into the marine

	Vector vecEnd;
	vecEnd.x = msg.ReadFloat();
	vecEnd.y = msg.ReadFloat();
	vecEnd.z = msg.ReadFloat();

	if ( pPet )
	{
		pPet->ASWPetTracer( vecEnd );
	}
}
USER_MESSAGE_REGISTER( ASWPetTracer );


void C_ASW_Pet::OnDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnDataChanged( updateType );

	if ( m_hPaintTarget.Get() != m_hLastPaintTarget.Get() )
	{
		UpdatePaintEffect();
		m_hLastPaintTarget = m_hPaintTarget.Get();
	}
}

void C_ASW_Pet::UpdatePaintEffect()
{
	CLocalPlayerFilter filter;
	if ( !m_hPaintTarget.Get() )
	{
		if ( m_pPaintEffect )
		{
			ParticleProp()->StopEmission( m_pPaintEffect );
			m_pPaintEffect = NULL;
		}
		StopSound( "ASW_Flying_Bot.PaintTargetLoop" );
		return;
	}
	if ( !m_pPaintEffect )
	{
		m_pPaintEffect = ParticleProp()->Create( "target_paint", PATTACH_POINT_FOLLOW, GetMuzzleAttachment() );
		EmitSound( filter, entindex(), "ASW_Flying_Bot.PaintTargetLoop" );
	}
	ParticleProp()->AddControlPoint( m_pPaintEffect, 1, m_hPaintTarget, PATTACH_ABSORIGIN_FOLLOW, NULL, Vector( 0,0,20 ) );
}

void C_ASW_Pet::UpdateOnRemove()
{
	BaseClass::UpdateOnRemove();

	RemoveEffects();
}

void C_ASW_Pet::RemoveEffects()
{
	if ( m_pPaintEffect )
	{
		ParticleProp()->StopEmission( m_pPaintEffect );
		m_pPaintEffect = NULL;
	}
	StopSound( "ASW_Flying_Bot.PaintTargetLoop" );
}