//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//
//=============================================================================//

#include "cbase.h"
#include "c_dota_fog_of_war.h"
#include "c_dota_npc_base.h"
#include "c_dota_player.h"
#include "dota_camera.h"
#include "c_world.h"
#include <filesystem.h>
#include "vphysics/virtualmesh.h"
#include "usermessages.h"

// in an ideal and effecient world, if we are a listen server, we would probably want to use the FoW results from the server
// rather than recomputing it again on the client portion.

CDOTAFogOfWarSystem g_DOTAFogOfWarSystem;


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : 
// Output :	
//-----------------------------------------------------------------------------
static void MsgFunc_FOW_ViewArea( bf_read &msg )
{
	g_DOTAFogOfWarSystem.ViewArea( msg );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
CDOTAFogOfWarSystem::CDOTAFogOfWarSystem( ) :
	CAutoGameSystemPerFrame( "CDOTAFogOfWarSystem" )
{
	Q_memset( m_flHeightLevels, 0, sizeof( m_flHeightLevels ) );
	m_bHeightLevelsValid = false;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
bool CDOTAFogOfWarSystem::Init( )
{
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CDOTAFogOfWarSystem::Shutdown( )
{
	m_FoW.ClearState();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CDOTAFogOfWarSystem::LevelInitPreEntity( )
{
	usermessages->HookMessage( "FOW_ViewArea", MsgFunc_FOW_ViewArea );

	m_FoW.ClearState();
	m_FoW.SetNumberOfTeams( 1 );

	if ( m_bHeightLevelsValid == false )
	{
		ReadHeightLevels();
	}

	m_FoW.SetCustomVerticalLevels( m_flHeightLevels, DOTA_FOW_MAX_HEIGHT_LEVELS );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CDOTAFogOfWarSystem::LevelInitPostEntity( )
{
	C_World *pWorld = GetClientWorldEntity();
	if ( pWorld )
	{
		m_FoW.SetSize( pWorld->m_WorldMins, pWorld->m_WorldMaxs, 128, -1 );
	}
	else
	{
		Assert( 0 );
	}

	int nCount = enginetrace->GetNumDisplacements();
	for( int i = 0; i < nCount; i++ )
	{
		virtualmeshlist_t MeshTriList;

		enginetrace->GetDisplacementMesh( i, &MeshTriList );

		int nIndex = m_FoW.AddTriSoup();

		for ( int j = 0; j < MeshTriList.indexCount; j+=3 )
		{
			unsigned short i0 = MeshTriList.indices[ j + 0 ];
			unsigned short i1 = MeshTriList.indices[ j + 1 ];
			unsigned short i2 = MeshTriList.indices[ j + 2 ];

			Vector vPointA = MeshTriList.pVerts[ i0 ];
			Vector vPointB = MeshTriList.pVerts[ i1 ];
			Vector vPointC = MeshTriList.pVerts[ i2 ];

			m_FoW.AddTri( nIndex, vPointA, vPointB, vPointC );
		}
	}

	//	CPhysCollide	*pCollideable = enginetrace->GetCollidableFromDisplacementsInAABB( pWorld->m_WorldMins, pWorld->m_WorldMaxs );
	//	m_FoW.SetWorldCollision( pCollideable, physcollision );
	//	physcollision->DestroyCollide( pCollideable );

	//	g_pDispCollTrees
}


ConVar fow_client_debug( "fow_client_debug", "0", FCVAR_CHEAT, "" );	// FCVAR_DEVELOPMENTONLY
ConVar fow_client_show_viewers( "fow_client_show_viewers", "1", FCVAR_CHEAT, "" );	// FCVAR_DEVELOPMENTONLY
ConVar fow_client_show_occluders( "fow_client_show_occluders", "1", FCVAR_CHEAT, "" );	// FCVAR_DEVELOPMENTONLY
ConVar fow_client_show_grid( "fow_client_show_grid", "1", FCVAR_CHEAT, "" );	// FCVAR_DEVELOPMENTONLY


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CDOTAFogOfWarSystem::SetDebugInfo( )
{
	m_FoW.SetDebugVisibility( fow_client_debug.GetBool() );

	if ( fow_client_show_viewers.GetInt() > 0 )
	{
		m_FoW.EnableDebugFlags( ( fow_client_show_viewers.GetInt() == 1 ? FOW_DEBUG_SHOW_VIEWERS_TEAM_0 : FOW_DEBUG_SHOW_VIEWERS_TEAM_1 ) );
		m_FoW.DisableDebugFlags( ( fow_client_show_viewers.GetInt() == 1 ? FOW_DEBUG_SHOW_VIEWERS_TEAM_1 : FOW_DEBUG_SHOW_VIEWERS_TEAM_0 ) );
	}
	else
	{
		m_FoW.DisableDebugFlags( FOW_DEBUG_SHOW_VIEWERS_TEAM_0 | FOW_DEBUG_SHOW_VIEWERS_TEAM_1 );
	}

	if ( fow_client_show_occluders.GetBool() )
	{
		m_FoW.EnableDebugFlags( FOW_DEBUG_SHOW_OCCLUDERS );
	}
	else
	{
		m_FoW.DisableDebugFlags( FOW_DEBUG_SHOW_OCCLUDERS );
	}

	if ( fow_client_show_grid.GetBool() )
	{
		m_FoW.EnableDebugFlags( FOW_DEBUG_SHOW_GRID );
	}
	else
	{
		m_FoW.DisableDebugFlags( FOW_DEBUG_SHOW_GRID );
	}

	m_FoW.DrawDebugInfo( g_DOTACamera.GetCameraPosition(), 2000.0f );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
//After every entity has run its think function check visibility
void CDOTAFogOfWarSystem::Update( float frametime )
{
	if ( m_FoW.IsInitialized() == false )
	{
		return;
	}

	for ( C_BaseEntity *pEntity = ClientEntityList().FirstBaseEntity(); pEntity; pEntity = ClientEntityList().NextBaseEntity(pEntity) )
	{
		C_DOTA_BaseNPC *pNPC = dynamic_cast< C_DOTA_BaseNPC * >( pEntity );

		if ( pNPC && !pNPC->IsEnemy() )
		{
			int		FoWViewerID = pNPC->GetFoWViewerID();

			if ( FoWViewerID == FOW_ID_REMOVE_VIEWER || pNPC->GetDayTimeVisionRange() == 0.0f )
			{
				continue;
			}

			if ( FoWViewerID == FOW_ID_NEW_VIEWER )
			{
				FoWViewerID = m_FoW.AddViewer( 0 );
				pNPC->SetFoWViewerID( FoWViewerID );
				m_FoW.UpdateViewerSize( FoWViewerID, pNPC->GetDayTimeVisionRange() );
			}

			m_FoW.UpdateViewerLocation( FoWViewerID, pNPC->GetAbsOrigin() );
			m_FoW.UpdateViewerHeightGroup( FoWViewerID, FindHeightLevelForEntity( pNPC ) );
		}
	}

	for( int i = 0; i < m_TempViewers.Count(); i++ )
	{
		if ( m_TempViewers[ i ].flEndTime < gpGlobals->curtime )
		{
			m_FoW.RemoveViewer( m_TempViewers[ i ].nViewerID );
			m_TempViewers.Remove( i );
			i--;
		}
	}

//	Msg( "Client: " );
	m_FoW.SolveVisibility( frametime );

	SetDebugInfo();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CDOTAFogOfWarSystem::RemoveNPC( C_DOTA_BaseNPC *pNPC )
{
	int		FoWViewerID = pNPC->GetFoWViewerID();

	if ( FoWViewerID >= 0 )
	{
		m_FoW.RemoveViewer( FoWViewerID );
		pNPC->SetFoWViewerID( FOW_ID_REMOVE_VIEWER );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CDOTAFogOfWarSystem::AddNPC( C_DOTA_BaseNPC *pNPC )
{
	int		FoWViewerID = pNPC->GetFoWViewerID();

	if ( FoWViewerID == FOW_ID_REMOVE_VIEWER )
	{
		pNPC->SetFoWViewerID( FOW_ID_NEW_VIEWER );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CDOTAFogOfWarSystem::AddTempViewer( Vector &vLocation, float flRadius, float flDuration )
{
	TTempFoWViewer	TempViewer;

	TempViewer.nViewerID = m_FoW.AddViewer( 0 );
	m_FoW.UpdateViewerLocation( TempViewer.nViewerID, vLocation );
	m_FoW.UpdateViewerSize( TempViewer.nViewerID, flRadius );
	m_FoW.UpdateViewerHeightGroup( TempViewer.nViewerID, FindHeightLevel( vLocation ) );
	TempViewer.flEndTime = gpGlobals->curtime + flDuration;

	m_TempViewers.AddToTail( TempViewer );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CDOTAFogOfWarSystem::ViewArea( bf_read &msg )
{
	Vector	vLocation;
	float	flRadius;
	float	flDuration;

	msg.ReadBitVec3Coord( vLocation );
	flRadius = msg.ReadFloat();
	flDuration = msg.ReadFloat();

	AddTempViewer( vLocation, flRadius, flDuration );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CDOTAFogOfWarSystem::SetDebugVisibility( bool bVisible )
{
	m_FoW.SetDebugVisibility( bVisible );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CDOTAFogOfWarSystem::EnableDebugFlags( unsigned nFlags )
{
	m_FoW.EnableDebugFlags( nFlags );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CDOTAFogOfWarSystem::DisableDebugFlags( unsigned nFlags )
{
	m_FoW.DisableDebugFlags( nFlags );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CDOTAFogOfWarSystem::GenerateMap( )
{
	m_FoW.GenerateVMF( g_pFullFileSystem, "c:\\fow_client.vmf" );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
int CDOTAFogOfWarSystem::FindHeightLevelForEntity( CBaseEntity *pEntity )
{
	return FindHeightLevel( pEntity->GetAbsOrigin() );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
int CDOTAFogOfWarSystem::FindHeightLevel( const Vector &vLocation )
{
	if ( m_bHeightLevelsValid == false )
	{
		ReadHeightLevels();
	}

	for ( int iLevel = 0; iLevel < DOTA_FOW_MAX_HEIGHT_LEVELS; iLevel++ )
	{
		if ( vLocation.z < m_flHeightLevels[ iLevel ] )
		{
			return iLevel + 1;
		}
	}

	return DOTA_FOW_MAX_HEIGHT_LEVELS + 1;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CDOTAFogOfWarSystem::ReadHeightLevels( )
{
	m_bHeightLevelsValid = true;

	KeyValues *kv = new KeyValues( "heightfile" );
	Assert( kv );

	if ( !kv->LoadFromFile( g_pFullFileSystem, DOTA_HEIGHT_FILENAME, "MOD" ) )
	{
		Warning( "Unable to load height file! '%s'\n", DOTA_HEIGHT_FILENAME );
		return;
	}

	for ( int i = 0; i < DOTA_FOW_MAX_HEIGHT_LEVELS; i++ )
	{
		m_flHeightLevels[i] = kv->GetFloat( VarArgs( "%d", i ), 64.0f );
	}

	kv->deleteThis();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CC_FoW_ClientMap( void )
{
	g_DOTAFogOfWarSystem.GenerateMap();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input:	
// Output:	
//-----------------------------------------------------------------------------
void CC_FoW_ClientStats( void )
{
	g_DOTAFogOfWarSystem.GetFoW()->PrintStats();
}


static ConCommand fow_client_map( "fow_client_map", CC_FoW_ClientMap, "saves out a vmf of the fog of war", FCVAR_CHEAT );
static ConCommand fow_client_stats( "fow_client_stats", CC_FoW_ClientStats, "displays fog of war stats", FCVAR_CHEAT );
ConVar fow_client_visibility( "fow_client_visibility", "0", FCVAR_CHEAT, "0 = normal, 1 = off, 2 = never seen, 3 = seen" );	// FCVAR_DEVELOPMENTONLY


