//============ Copyright (c) Valve Corporation, All rights reserved. ============
//
// Utility functions for building physics data for BSP files.
//
//===============================================================================

#include "cmdlib.h"
#include "keyvalues.h"
#include "utilmatlib.h"
#include "builddisp.h"

#include "physicsbuild.h"

//////////////////////////////////////////////////////////////////////////
// Helper implementations ripped from textures.cpp
//////////////////////////////////////////////////////////////////////////

static void LoadSurfacePropFile( IBaseFileSystem *pFileSystem, const char *pMaterialFilename, IPhysicsSurfaceProps *pPhysicsProperties )
{
	FileHandle_t fp = pFileSystem->Open( pMaterialFilename, "rb" );

	if ( fp == FILESYSTEM_INVALID_HANDLE )
	{
		return;
	}

	int len = pFileSystem->Size( fp );

	char *pText = new char[len];
	pFileSystem->Read( pText, len, fp );
	pFileSystem->Close( fp );

	// @TODO: This function appears to allocate data which it does not appear to free until process exit.
	// Approximately 4 allocations for a test level, totalling ~12k.
	pPhysicsProperties->ParseSurfaceData( pMaterialFilename, pText );

	delete[] pText;
}

void LoadSurfaceProperties( IBaseFileSystem *pFileSystem, IPhysicsSurfaceProps *pPhysicsProperties, const CSimpleMapFile *pMapFile, int *pSurfacePropertyList )
{
	const char *pSurfacePropManifestFile = "scripts/surfaceproperties_manifest.txt";
	KeyValues *pManifest = new KeyValues( pSurfacePropManifestFile );

	if ( pManifest->LoadFromFile( pFileSystem, pSurfacePropManifestFile, "GAME" ) )
	{
		for ( KeyValues *sub = pManifest->GetFirstSubKey(); sub != NULL; sub = sub->GetNextKey() )
		{
			if ( !Q_stricmp( sub->GetName(), "file" ) )
			{
				// Add
				LoadSurfacePropFile( pFileSystem, sub->GetString(), pPhysicsProperties );
				continue;
			}
		}
	}

	for ( int i = 0; i < pMapFile->GetTextureDataCount(); ++ i )
	{
		const MapTextureData_t *pTextureData = &pMapFile->GetTextureData()[i];
		bool found;
		MaterialSystemMaterial_t matID = FindMaterial( pTextureData->m_MaterialName, &found, true );
		int surfaceIndex = -1;

		if ( matID != MATERIAL_NOT_FOUND && found )
		{
			const char *pPropString = GetMaterialVar( matID, "$surfaceprop" );
			if ( pPropString != NULL )
			{
				surfaceIndex = pPhysicsProperties->GetSurfaceIndex( pPropString );
				if ( surfaceIndex < 0 )
				{
					Log_Warning( LOG_VBSP2, "Can't find surfaceprop %s for material %s, using default.\n", pPropString, pTextureData->m_MaterialName );
					surfaceIndex = pPhysicsProperties->GetSurfaceIndex( "default" );
				}
			}
		}

		pSurfacePropertyList[i] = surfaceIndex;
	}

	pManifest->deleteThis();
}


//////////////////////////////////////////////////////////////////////////
// Helper implementations ripped from ivp.cpp
//////////////////////////////////////////////////////////////////////////

CPhysConvexBuilder::CPhysConvexBuilder( 
	float flShrink, 
	MapBrushContentsFlags_t contentsMask,
	const CSimpleMapFile *pMapFile,
	IPhysicsCollision *pPhysicsCollision ) :
	m_ContentsMask( contentsMask ),
	m_flShrink( flShrink ),
	m_flTotalVolume( 0.0f ),
	pMapFile( pMapFile ),
	m_pPhysicsCollision( pPhysicsCollision )
{
}

void CPhysConvexBuilder::BuildConvexes( 
	int nNodeIndex,
	const CUtlVector< dnode_t > &nodeList, 
	const CUtlVector< dleaf_t > &leafList, 
	const CUtlVector< uint16 > &leafBrushList ) 
{ 
	VisitLeaves( nNodeIndex, nodeList, leafList, leafBrushList ); 
	AddBrushes(); 
}

int CPhysConvexBuilder::FindFirstReferencedBrush() const
{
	for ( int nBrushIndex = 0; nBrushIndex < pMapFile->GetBrushCount(); ++ nBrushIndex )
	{
		if ( m_IsBrushReferenced.IsBitSet( nBrushIndex ) )
		{
			return nBrushIndex;
		}
	}

	return -1;
}

void CPhysConvexBuilder::AddBrushes()
{
	for ( int nBrushIndex = 0; nBrushIndex < pMapFile->GetBrushCount(); ++ nBrushIndex )
	{
		if ( m_IsBrushReferenced.IsBitSet( nBrushIndex ) )
		{
			CPhysConvex *pBrushConvex = NULL;

			pBrushConvex = BuildConvexForBrush( nBrushIndex );

			if ( pBrushConvex != NULL )
			{
				m_pPhysicsCollision->SetConvexGameData( pBrushConvex, nBrushIndex );
				m_flTotalVolume += m_pPhysicsCollision->ConvexVolume( pBrushConvex );
				m_Convexes.AddToTail( pBrushConvex );
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Recursively walks the BSP to find all referenced brushes.
//-----------------------------------------------------------------------------
void CPhysConvexBuilder::VisitLeaves( 
	int nNodeIndex,
	const CUtlVector< dnode_t > &nodeList, 
	const CUtlVector< dleaf_t > &leafList, 
	const CUtlVector< uint16 > &leafBrushList )
{
	if ( nNodeIndex < 0 )
	{
		int nLeafIndex = -1 - nNodeIndex;
		int i;

		for ( i = 0; i < leafList[nLeafIndex].numleafbrushes; i++ )
		{
			int nBrushIndex = leafBrushList[leafList[nLeafIndex].firstleafbrush + i];
			if ( ( pMapFile->GetBrushes()[nBrushIndex].m_ContentsFlags & m_ContentsMask ) != 0 )
			{
				m_IsBrushReferenced.Set( nBrushIndex );
			}
		}
	}
	else
	{
		const dnode_t *pNode = &nodeList[nNodeIndex];

		VisitLeaves( pNode->children[0], nodeList, leafList, leafBrushList );
		VisitLeaves( pNode->children[1], nodeList, leafList, leafBrushList );
	}
}

//-----------------------------------------------------------------------------
// Builds a CPhysConvex for the given brush.
//-----------------------------------------------------------------------------
CPhysConvex *CPhysConvexBuilder::BuildConvexForBrush( int nBrushIndex )
{
	struct ListPlane_t
	{
		float flNormal[3];
		float flDistance;
	};

	ListPlane_t tempPlanes[MAX_POINTS_ON_POLYGON];
	int nPlaneCount = 0;

	const MapBrush_t *pBrush = &pMapFile->GetBrushes()[nBrushIndex];
	Assert( pBrush->m_nNumSides < MAX_POINTS_ON_POLYGON );
	for ( int i = 0; i < pBrush->m_nNumSides; i++ )
	{
		const MapBrushSide_t *pSide = pMapFile->GetBrushSides() + i + pBrush->m_nFirstSideIndex;

		const Plane_t *pPlane = &pMapFile->GetPlaneHash()->m_Planes[pSide->m_nPlaneIndex];

		// @TODO: exclude non-visible brush sides from the shrinkage to minimize unnecessary volume loss

		ListPlane_t shrunkPlane;
		shrunkPlane.flNormal[0] = pPlane->m_vNormal[0];
		shrunkPlane.flNormal[1] = pPlane->m_vNormal[1];
		shrunkPlane.flNormal[2] = pPlane->m_vNormal[2];
		shrunkPlane.flDistance = pPlane->m_flDistance - m_flShrink;
		tempPlanes[nPlaneCount ++] = shrunkPlane;
	}

	const float c_flMergeThreshold = 0.01f;
	return m_pPhysicsCollision->ConvexFromPlanes( (float *)tempPlanes, nPlaneCount, c_flMergeThreshold );
}

void CTextBuffer::WriteText( const char *pText )
{
	int len = strlen( pText );
	CopyData( pText, len );
}

void CTextBuffer::WriteIntKey( const char *pKeyName, int nOutputData )
{
	if ( Q_strlen( pKeyName ) > 1000 )
	{
		Log_Error( LOG_VBSP2, "Error writing collision data %s.\n", pKeyName );
	}
	else
	{
		char tmp[1024];

		sprintf( tmp, "\"%s\" \"%d\"\n", pKeyName, nOutputData );
		CopyData( tmp, strlen(tmp) );
	}
}

void CTextBuffer::WriteStringKey( const char *pKeyName, const char *pOutputData )
{
	CopyStringQuotes( pKeyName );
	CopyData( " ", 1 );
	CopyStringQuotes( pOutputData );
	CopyData( "\n", 1 );
}

void CTextBuffer::WriteFloatKey( const char *pKeyName, float flOutputData )
{
	if ( Q_strlen( pKeyName ) > 1000 )
	{
		Log_Error( LOG_VBSP2, "Error writing collision data %s.\n", pKeyName );
	}
	else
	{
		char tmp[1024];

		sprintf( tmp, "\"%s\" \"%f\"\n", pKeyName, flOutputData );
		CopyData( tmp, strlen(tmp) );
	}
}

void CTextBuffer::CopyStringQuotes( const char *pString )
{
	CopyData( "\"", 1 );
	CopyData( pString, Q_strlen( pString ) );
	CopyData( "\"", 1 );
}

void CTextBuffer::Terminate()
{
	CopyData( "\0", 1 );
}

void CTextBuffer::CopyData( const char *pData, int nLength )
{
	int nOffset = m_Buffer.AddMultipleToTail( nLength );
	Q_memcpy( m_Buffer.Base() + nOffset, pData, nLength );
}

CPhysCollisionEntry::CPhysCollisionEntry( CPhysCollide *pCollide )
{
	m_pCollide = pCollide;
}

void CPhysCollisionEntry::Cleanup( IPhysicsCollision *pPhysicsCollision )
{
	pPhysicsCollision->DestroyCollide( m_pCollide );
	m_pCollide = NULL;
}

unsigned int CPhysCollisionEntry::GetCollisionBinarySize( IPhysicsCollision *pPhysicsCollision ) 
{ 
	return pPhysicsCollision->CollideSize( m_pCollide ); 
}

unsigned int CPhysCollisionEntry::WriteCollisionBinary( IPhysicsCollision *pPhysicsCollision, byte *pDest ) 
{ 
	return pPhysicsCollision->CollideWrite( (char *)pDest, m_pCollide );
}

CPhysCollisionEntryStaticSolid::CPhysCollisionEntryStaticSolid( CPhysCollide *pCollide, MapBrushContentsFlags_t contentsMask ) :
	CPhysCollisionEntry( pCollide ), 
	m_ContentsMask( contentsMask )
{
}

void CPhysCollisionEntryStaticSolid::WriteToTextBuffer( CTextBuffer *pTextBuffer, int nCollideIndex )
{
	pTextBuffer->WriteText( "staticsolid {\n" );
	pTextBuffer->WriteIntKey( "index", nCollideIndex );
	pTextBuffer->WriteIntKey( "contents", m_ContentsMask );
	pTextBuffer->WriteText( "}\n" );
}

CPhysCollisionEntrySolid::CPhysCollisionEntrySolid( CPhysCollide *pCollide, const char *pMaterialName, float flMass, float flVolume ) :
	CPhysCollisionEntry( pCollide ),
	m_pMaterialName( pMaterialName ),
	m_flMass( flMass ),
	m_flVolume( flVolume )
{
}

void CPhysCollisionEntrySolid::WriteToTextBuffer( CTextBuffer *pTextBuffer, int nCollideIndex )
{
	pTextBuffer->WriteText( "solid {\n" );
	pTextBuffer->WriteIntKey( "index", nCollideIndex );
	pTextBuffer->WriteFloatKey( "mass", m_flMass );
	if ( m_pMaterialName )
	{
		pTextBuffer->WriteStringKey( "surfaceprop", m_pMaterialName );
	}
	if ( m_flVolume != 0.0f )
	{
		pTextBuffer->WriteFloatKey( "volume", m_flVolume );
	}
	pTextBuffer->WriteText( "}\n" );
}

CSimpleBSPDisplacementMeshEvent::CSimpleBSPDisplacementMeshEvent( unsigned short *pIndices, int nIndexCount, CCoreDispInfo *pDispInfo )
{
	m_pIndices = pIndices;
	m_nIndexCount = nIndexCount;
	int maxIndex = 0;
	for ( int i = 0; i < nIndexCount; i++ )
	{
		if ( pIndices[i] > maxIndex )
		{
			maxIndex = pIndices[i];
		}
	}
	for ( int i = 0; i < nIndexCount / 2; i++ )
	{
		V_swap( pIndices[i], pIndices[( nIndexCount - i ) - 1] );
	}
	int nCount = maxIndex + 1;
	m_Vertices.SetCount( nCount );
	for ( int i = 0; i < nCount; i++ )
	{
		m_Vertices[i] = pDispInfo->GetVert( i );
	}
}

void CSimpleBSPDisplacementMeshEvent::GetVirtualMesh( void *pUserData, virtualmeshlist_t *pList )
{
	Assert( pUserData == ( ( void * ) this ) );
	pList->pVerts = m_Vertices.Base();
	pList->indexCount = m_nIndexCount;
	pList->triangleCount = m_nIndexCount / 3;
	pList->vertexCount = m_Vertices.Count();
	pList->surfacePropsIndex = 0;	// doesn't matter here, reset at runtime
	pList->pHull = NULL;
	int nIndexMax = ARRAYSIZE( pList->indices );
	int nIndexCount = MIN( m_nIndexCount, nIndexMax );
	Assert( m_nIndexCount < nIndexMax );
	Q_memcpy( pList->indices, m_pIndices, sizeof( *m_pIndices ) * nIndexCount );
}

void CSimpleBSPDisplacementMeshEvent::GetWorldspaceBounds( void *pUserData, Vector *pMins, Vector *pMaxs )
{
	Assert( pUserData == ( ( void * ) this ) );
	ClearBounds( *pMins, *pMaxs );
	for ( int i = 0; i < m_Vertices.Count(); i++ )
	{
		AddPointToBounds( m_Vertices[i], *pMins, *pMaxs );
	}
}

void CSimpleBSPDisplacementMeshEvent::GetTrianglesInSphere( void *pUserData, const Vector &center, float radius, virtualmeshtrianglelist_t *pList )
{
	Assert( pUserData == ( ( void * ) this ) );
	pList->triangleCount = m_nIndexCount / 3;
	int nIndexMax = ARRAYSIZE( pList->triangleIndices );
	int nIndexCount = MIN( m_nIndexCount, nIndexMax );
	Assert(m_nIndexCount < MAX_VIRTUAL_TRIANGLES * 3 );
	Q_memcpy( pList->triangleIndices, m_pIndices, sizeof( *m_pIndices ) * nIndexCount );
}