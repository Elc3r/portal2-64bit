#include "cbase.h"
#include "c_asw_sentry_top.h"
#include "c_asw_sentry_base.h"
#include <vgui/ISurface.h>
#include <vgui_controls/Panel.h>
#include "c_te_legacytempents.h"
#include "c_asw_fx.h"
#include "c_user_message_register.h"
#include "ai_debug_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Sentry_Top, DT_ASW_Sentry_Top, CASW_Sentry_Top)
	RecvPropEHandle( RECVINFO( m_hSentryBase ) ),
	RecvPropInt( RECVINFO( m_iSentryAngle ) ),	
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Sentry_Top )

END_PREDICTION_DATA()

//---------------------------------------------------------
// Save/Restore
//---------------------------------------------------------
//BEGIN_DATADESC( C_ASW_Sentry_Top )
//	DEFINE_FIELD( m_hSentryBase, FIELD_EHANDLE ),
//END_DATADESC()

C_ASW_Sentry_Top::C_ASW_Sentry_Top()
{
	m_bSpawnedDisplayEffects = false;
}

C_ASW_Sentry_Top::~C_ASW_Sentry_Top()
{
	if ( m_hRadiusDisplay )
	{
		ParticleProp()->StopEmissionAndDestroyImmediately( m_hRadiusDisplay );
		m_hRadiusDisplay = NULL;
	}
}

void C_ASW_Sentry_Top::OnDataChanged( DataUpdateType_t updateType )
{
	if ( updateType == DATA_UPDATE_CREATED )
	{
		SetNextClientThink(gpGlobals->curtime);
	}

	BaseClass::OnDataChanged( updateType );
}

void C_ASW_Sentry_Top::ClientThink()
{
	BaseClass::ClientThink();

	Scan();

	SetNextClientThink( gpGlobals->curtime + 0.05f );
}

int C_ASW_Sentry_Top::GetMuzzleAttachment( void )
{
	return LookupAttachment( "muzzle" );
}

float C_ASW_Sentry_Top::GetMuzzleFlashScale( void )
{
	return 3.0f;
}

void C_ASW_Sentry_Top::ProcessMuzzleFlashEvent()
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
	
	int iBrassAttachment = LookupAttachment( "eject1" );
	if( iAttachment != -1 )
	{
		EjectParticleBrass( "weapon_shell_casing_rifle", iBrassAttachment );
	}
	BaseClass::ProcessMuzzleFlashEvent();
}

void C_ASW_Sentry_Top::ASWSentryTracer( const Vector &vecEnd )
{
	MDLCACHE_CRITICAL_SECTION();
	Vector vecStart;
	QAngle vecAngles;

	if ( IsDormant() )
		return;

	C_BaseAnimating::PushAllowBoneAccess( true, false, "ASWSentryTracer" );

	ProcessMuzzleFlashEvent();

	// Get the muzzle origin
	if ( !GetAttachment( 1, vecStart, vecAngles ) )
	{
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

	C_BaseAnimating::PopBoneAccess( "ASWSentryTracer" );
}

void __MsgFunc_ASWSentryTracer( bf_read &msg )
{
	int iSentry = msg.ReadShort();		
	C_ASW_Sentry_Top *pSentry = dynamic_cast<C_ASW_Sentry_Top*>( ClientEntityList().GetEnt( iSentry ) );		// turn iMarine ent index into the marine

	Vector vecEnd;
	vecEnd.x = msg.ReadFloat();
	vecEnd.y = msg.ReadFloat();
	vecEnd.z = msg.ReadFloat();

	if ( pSentry )
	{
		pSentry->ASWSentryTracer( vecEnd );
	}
}
USER_MESSAGE_REGISTER( ASWSentryTracer );

C_ASW_Sentry_Base* C_ASW_Sentry_Top::GetSentryBase()
{	
	return dynamic_cast<C_ASW_Sentry_Base*>(m_hSentryBase.Get());
}

int C_ASW_Sentry_Top::GetSentryAngle( void )
{ 
	return m_iSentryAngle;
}

void C_ASW_Sentry_Top::Scan()
{
	if ( !GetSentryBase() || GetSentryBase()->GetAmmo() <= 0 )
	{
		if ( m_hRadiusDisplay )
		{
			m_hRadiusDisplay->StopEmission(false, false , true);
			m_hRadiusDisplay = NULL;
		}
		return;
	}

	//if( gpGlobals->curtime >= m_flTimeNextScanPing )
	//{
	//	m_flTimeNextScanPing = gpGlobals->curtime + 1.0f;
	//}

	QAngle	scanAngle;
	Vector	forward;
	Vector	vecEye = GetSentryBase()->GetAbsOrigin() + Vector( 0, 0, 53 );// + m_vecLightOffset;

	if ( !m_hRadiusDisplay )
	{
		// this sets up the outter, "heavier" lines that make up the edges and the middle
		m_hRadiusDisplay = ParticleProp()->Create( "sentry_radius_display_beam", PATTACH_ABSORIGIN_FOLLOW, -1, vecEye - GetAbsOrigin() );
		//m_hRadiusDisplay->SetControlPoint( 0, vecEye );

		// Draw the outer extents
		scanAngle = GetSentryBase()->GetAbsAngles();
		scanAngle.y -= GetSentryAngle();
		AngleVectors( scanAngle, &forward, NULL, NULL );
		CreateRadiusBeamEdges( vecEye, forward, 1 );

		scanAngle = GetSentryBase()->GetAbsAngles();
		scanAngle.y += GetSentryAngle();
		AngleVectors( scanAngle, &forward, NULL, NULL );
		CreateRadiusBeamEdges( vecEye, forward, 2 );

		scanAngle = GetSentryBase()->GetAbsAngles();
		AngleVectors( scanAngle, &forward, NULL, NULL );
		CreateRadiusBeamEdges( vecEye, forward, 3 );

		// create the sweeping beam control points
		ParticleProp()->AddControlPoint( m_hRadiusDisplay, 4, this, PATTACH_CUSTOMORIGIN );
		m_hRadiusDisplay->SetControlPointEntity( 4, this );
		ParticleProp()->AddControlPoint( m_hRadiusDisplay, 5, this, PATTACH_CUSTOMORIGIN );
		m_hRadiusDisplay->SetControlPointEntity( 5, this );
	}

	if ( m_hRadiusDisplay )
	{
		// now move the sweeping beams
		scanAngle = GetSentryBase()->GetAbsAngles();
		scanAngle.y += GetSentryAngle() * sin( gpGlobals->curtime * 3.0f );

		Vector	vecBase = GetSentryBase()->GetAbsOrigin() + Vector( 0, 0, 2 );// + m_vecLightOffset;
		AngleVectors( scanAngle, &forward, NULL, NULL );

		m_hRadiusDisplay->SetControlPoint( 4, vecBase + forward * 190.0f );
		m_hRadiusDisplay->SetControlPoint( 5, vecBase + forward * 80.0f );
	}
}

void C_ASW_Sentry_Top::CreateRadiusBeamEdges( const Vector &vecStart, const Vector &vecDir, int iControlPoint )
{
	if ( !m_hRadiusDisplay )
		return;
	
	CTraceFilterSkipTwoEntities traceFilter( this, GetSentryBase(), COLLISION_GROUP_DEBRIS );

	trace_t tr;
	AI_TraceLine( vecStart, vecStart + vecDir * 500.0f, MASK_SHOT, &traceFilter, &tr );

	ParticleProp()->AddControlPoint( m_hRadiusDisplay, iControlPoint, this, PATTACH_ABSORIGIN_FOLLOW, NULL, tr.endpos - GetAbsOrigin() );
	//m_hRadiusDisplay->SetControlPointEntity( iControlPoint, this );
	//m_hRadiusDisplay->SetControlPoint( iControlPoint, tr.endpos );
}
