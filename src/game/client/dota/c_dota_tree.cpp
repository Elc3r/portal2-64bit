//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "c_dota_tree.h"
#include "dota\c_dota_fog_of_war.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


#define TREE_RADIUS	128


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : 
// Output : 
//-----------------------------------------------------------------------------
bool C_DOTA_Tree::KeyValue( const char *szKeyName, const char *szValue )
{
	if ( FStrEq( szKeyName, "model" ) )
	{
		InitializeAsClientEntity( szValue, false );

		return true;
	}

	if ( FStrEq( szKeyName, "skin" ) )
	{
		SetSkin( V_atoi( szValue ) );

		return true;
	}


	return BaseClass::KeyValue( szKeyName, szValue );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : 
// Output : 
//-----------------------------------------------------------------------------
void C_DOTA_Tree::Spawn( void )
{
	BaseClass::Spawn();

	if ( m_nModelIndex == 0 )
	{
		InitializeAsClientEntity( "models/props_foliage/draft_tree001.mdl", false );
	}

	Vector min( -128, -128, 0 );
	Vector max( 128, 128, 256 );

	SetSolid( SOLID_BBOX );
	SetCollisionBounds( min, max );
	CollisionProp()->SetSurroundingBoundsType( USE_SPECIFIED_BOUNDS, &min, &max );
	AddSolidFlags( FSOLID_NOT_STANDABLE );
	SetMoveType( MOVETYPE_NONE );
	SetCollisionGroup( COLLISION_GROUP_NPC );

	UpdatePartitionListEntry();
	CollisionProp()->MarkPartitionHandleDirty();
	SetNetworkOrigin( GetAbsOrigin() );
	SetNetworkAngles( GetAbsAngles() );

#ifdef DOTA_TREE_USE_FOW
	m_nOccluderIndex = g_DOTAFogOfWarSystem.GetFoW()->AddOccluder( true );

	Vector vLocation = GetAbsOrigin();

	g_DOTAFogOfWarSystem.GetFoW()->UpdateOccluderSize( m_nOccluderIndex, TREE_RADIUS );
	g_DOTAFogOfWarSystem.GetFoW()->UpdateOccluderLocation( m_nOccluderIndex, vLocation );
	g_DOTAFogOfWarSystem.GetFoW()->UpdateOccluderHeightGroup( m_nOccluderIndex, g_DOTAFogOfWarSystem.FindHeightLevelForEntity( this ) );
#endif	// #ifdef DOTA_TREE_USE_FOW
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : 
// Output : 
//-----------------------------------------------------------------------------
void C_DOTA_Tree::SetActive( bool bActive, bool bCheckDirty )
{
	BaseClass::SetActive( bActive );

	if ( bActive == true )
	{
		RemoveEffects( EF_NODRAW );
	}
	else
	{
		AddEffects( EF_NODRAW );
	}
	UpdateVisibility();

#ifdef DOTA_TREE_USE_FOW
	g_DOTAFogOfWarSystem.GetFoW()->EnableOccluder( m_nOccluderIndex, bActive );
#endif // #ifdef DOTA_TREE_USE_FOW
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : 
// Output : 
//-----------------------------------------------------------------------------
void C_DOTA_Tree::GetColorModulation( float * color )
{
	BaseClass::GetColorModulation( color );

#if 0
	uint8 nInfo = g_DOTAFogOfWarSystem.GetFoW()->GetLocationInfo( 0, GetAbsOrigin() );
	float flVisibility = g_DOTAFogOfWarSystem.GetFoW()->GetLocationVisibilityDegree( 0, GetAbsOrigin(), TREE_RADIUS );

	if ( ( nInfo & FOW_VG_IS_VISIBLE ) != 0 || flVisibility > 0.0f )
	{
		flVisibility = 0.5f + ( flVisibility * 0.5f );
	}
	else if ( ( nInfo & FOW_VG_WAS_VISIBLE ) != 0 )
	{
		flVisibility = 0.5f;
	}
	else
	{
		flVisibility = 0.4f;
	}

	color[ 0 ] *= flVisibility;
	color[ 1 ] *= flVisibility;
	color[ 2 ] *= flVisibility;
#endif
}
