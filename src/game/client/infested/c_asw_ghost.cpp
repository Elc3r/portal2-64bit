#include "cbase.h"
#include "c_asw_ghost.h"
#include "datacache/imdlcache.h"
#include "clientalphaproperty.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// this entity will copy its model/skin/pose from another entity

ConVar asw_ghost_alpha_scale( "asw_ghost_alpha_scale", "0.1", FCVAR_NONE, "Scale to ghostly trails" );
ConVar asw_ghost_velocity( "asw_ghost_velocity", "0", FCVAR_NONE, "Take on velocity from parent" );
ConVar asw_ghost_start_scale( "asw_ghost_start_scale", "1.0", FCVAR_NONE, "Scale at end" );
ConVar asw_ghost_end_scale( "asw_ghost_end_scale", "1.0", FCVAR_NONE, "Scale at end" );

C_ASW_Ghost *C_ASW_Ghost::CreateGhostEntity( C_BaseAnimatingOverlay *pSource, float flDieTime )
{
	C_ASW_Ghost *pGhost = new C_ASW_Ghost;

	if ( pGhost == NULL )
		return NULL;

	MDLCACHE_CRITICAL_SECTION();
	const model_t *model = pSource->GetModel();
	const char *pModelName = model ? modelinfo->GetModelName( model ) : NULL;
	if ( !pModelName || !pGhost->InitializeAsClientEntity( pModelName, false ) )
	{
		pGhost->Release();
		return NULL;
	}

	pGhost->InitFor( pSource );
	pGhost->SetDieTime( flDieTime );

	return pGhost;
}

void C_ASW_Ghost::InitFor( C_BaseAnimatingOverlay *pSource )
{
	m_flCreatedTime = gpGlobals->curtime;
	SetSequence( pSource->GetSequence() );
	// TODO: Extra animation layers
	SetCycle( pSource->GetCycle() );
	SetSkin( pSource->GetSkin() );
	SetAbsOrigin( pSource->GetAbsOrigin() );
	SetAbsAngles( pSource->GetAbsAngles() );
	SetModelScale( pSource->GetModelScale() );
	m_flStartScale = pSource->GetModelScale() * asw_ghost_start_scale.GetFloat();
	m_flEndScale = pSource->GetModelScale() * asw_ghost_end_scale.GetFloat();
	// TODO: Bodygroups
	SetCollisionGroup( COLLISION_GROUP_NONE );
	SetSolid( SOLID_NONE );
	AddSolidFlags( FSOLID_NOT_SOLID );
	RemoveEffects( EF_NODRAW );
	AddEffects( EF_NOSHADOW );
	SetRenderMode( kRenderTransAlpha );
	SetNextClientThink( CLIENT_THINK_ALWAYS );

	// copy animoverlay layeers
	SetNumAnimOverlays( pSource->GetNumAnimOverlays() );
	for ( int i = 0; i < pSource->GetNumAnimOverlays(); i++ )
	{
		CAnimationLayer *pSourceLayer = pSource->GetAnimOverlay( i );
		CAnimationLayer *pLayer = GetAnimOverlay( i );

		pLayer->SetOrder( CBaseAnimatingOverlay::MAX_OVERLAYS );
		pLayer->SetSequence( pSourceLayer->GetSequence() );
		pLayer->SetCycle( pSourceLayer->GetCycle() );
		pLayer->SetPrevCycle( pSourceLayer->GetPrevCycle() );
		//pLayer->SetPlaybackRate( float flPlaybackRate );
		pLayer->SetWeight( pSourceLayer->GetWeight() );
	}
	// pose params
	CStudioHdr *pStudioHdr = pSource->GetModelPtr();
	if ( pStudioHdr )
	{
		for ( int i = 0; i < pStudioHdr->GetNumPoseParameters(); i++ )
		{
			SetPoseParameter( i, pSource->GetPoseParameter( i ) );
		}
	}

	// TODO: Create ghosts of each of our children and parent them up

	if ( asw_ghost_velocity.GetFloat() != 0 )
	{
		SetMoveType( MOVETYPE_FLY );
		SetAbsVelocity( pSource->GetAbsVelocity() * asw_ghost_velocity.GetFloat() );
	}
}

void C_ASW_Ghost::ClientThink()
{
	BaseClass::ClientThink();

	float flProgress = ( gpGlobals->curtime - m_flCreatedTime ) / ( m_flDieTime - m_flCreatedTime );
	flProgress = clamp( flProgress, 0.0f, 1.0f );
	
	SetRenderAlpha( 255 * ( 1.0f - flProgress ) * asw_ghost_alpha_scale.GetFloat() );

	if ( flProgress >= 1.0f )
	{
		UTIL_Remove( this );
	}
	else
	{
		SetModelScale( m_flStartScale + flProgress * ( m_flEndScale - m_flStartScale ) );
		if ( asw_ghost_velocity.GetFloat() != 0 )
		{
			SetAbsOrigin( GetAbsOrigin() + GetAbsVelocity() * gpGlobals->frametime );
		}
	}
}
