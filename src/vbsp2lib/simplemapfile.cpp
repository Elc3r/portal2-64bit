//============ Copyright (c) Valve Corporation, All rights reserved. ============
//
// Class & functions to parse and represent a VMF file.
//
//===============================================================================

// file IO debugging stuff
#include "filesystem.h"
#include "cmdlib.h"

#include "fgdlib/gamedata.h"
#include "keyvalues.h"
#include "bspfile.h"
#include "bspflags.h"
#include "builddisp.h"
#include "utilmatlib.h"
#include "worldsize.h"
#include "instancing_helper.h"
#include "simplemapfile.h"

DEFINE_LOGGING_CHANNEL_NO_TAGS( LOG_VBSP2, "VBSP2", 0, LS_WARNING, Color( 192, 192, 128, 255 ) );

//////////////////////////////////////////////////////////////////////////
// Local Type Definitions
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------------
// A structure used for context only during the entity loading process.
//-----------------------------------------------------------------------------
struct EntityLoadingInfo_t
{
	CSimpleMapFile *m_pMapFile;

	// Since these pointers come from growable arrays, it is important that new entries
	// not be added to the original array while this info structure is in use.
	MapEntity_t *m_pEntity;
	MapBrushContentsFlags_t m_BaseContentsFlags;
};

//-----------------------------------------------------------------------------
// A structure used for context only during the brush loading process.
//-----------------------------------------------------------------------------
struct BrushSideLoadingInfo_t
{
	CSimpleMapFile *m_pMapFile;

	// Since these pointers come from growable arrays, it is important that new entries
	// not be added to the originals array while this info structure is in use.
	MapBrush_t *m_pBrush;
	MapBrushSide_t *m_pBrushSide;
	Vector m_vPlanePoints[3];
	MapBrushTexture_t m_Texture;	
	MapBrushContentsFlags_t m_BaseContentsFlags;
};

//-----------------------------------------------------------------------------
// A structure used for context only during the displacement loading process.
//-----------------------------------------------------------------------------
struct DisplacementLoadingInfo_t
{
	CSimpleMapFile *m_pMapFile;

	CMapDisplacement *m_pDisplacement;
	int m_nMultiBlendColorChannel;
};

//////////////////////////////////////////////////////////////////////////
// Forward Declarations
//////////////////////////////////////////////////////////////////////////

static qboolean StringIsTrue( const char *pStr );

//////////////////////////////////////////////////////////////////////////
// Public Implementation
//////////////////////////////////////////////////////////////////////////

const MapEntityKeyValuePair_t *FindPair( const char *pKeyName, const MapEntityKeyValuePair_t *pPairs, int nNumPairs )
{
	for ( int i = 0; i < nNumPairs; ++ i )
	{
		if ( Q_stricmp( pPairs[i].m_pKey, pKeyName ) == 0 )
		{
			return &pPairs[i];
		}
	}
	return NULL;
}

MapEntityKeyValuePair_t *FindPair( const char *pKeyName, MapEntityKeyValuePair_t *pPairs, int nNumPairs )
{
	for ( int i = 0; i < nNumPairs; ++ i )
	{
		if ( Q_stricmp( pPairs[i].m_pKey, pKeyName ) == 0 )
		{
			return &pPairs[i];
		}
	}
	return NULL;
}

const char *GetPairValue( const MapEntityKeyValuePair_t *pPair )
{
	if ( pPair != NULL )
	{
		if ( pPair->m_pValue != NULL )
		{
			return pPair->m_pValue;
		}
	}

	return "";
}

CMapDisplacement::CMapDisplacement() :
	m_nPower( 0. ),
	m_nOriginalBrushSide( -1 ),
	m_nFlags( 0 ),
	m_ContentsFlags( 0 ),
	m_vStartPosition( 0.0f, 0.0f, 0.0f )
{
}

void CMapDisplacement::MoveFrom( CMapDisplacement *pOther )
{
	m_nPower = pOther->m_nPower;
	m_nOriginalBrushSide = pOther->m_nOriginalBrushSide;
	m_nFlags = pOther->m_nFlags;
	m_ContentsFlags = pOther->m_ContentsFlags;
	m_vStartPosition = pOther->m_vStartPosition;

	m_Vertices.Swap( pOther->m_Vertices );
	m_TriangleTags.Swap( pOther->m_TriangleTags );
}

void CSimpleMapFile::AddFuncInstance( const char *pFilename, QAngle angles, Vector vOrigin, MapEntityKeyValuePair_t *pExtraKeyValues, int nExtraKeyValues )
{
	char anglesString[128], originString[128], idString[128];
	Q_snprintf( anglesString, 128, "%f %f %f", angles.x, angles.y, angles.z );
	Q_snprintf( originString, 128, "%f %f %f", vOrigin.x, vOrigin.y, vOrigin.z );
	int nID = ++ m_nHighestID;
	Q_snprintf( idString, 128, "%d", nID );
	
	MapEntity_t *pEntity = AllocateNewEntity();
	pEntity->m_nFirstBrushIndex = 0;
	pEntity->m_nNumBrushes = 0;
	pEntity->m_nFirstKVPairIndex = GetKeyValuePairCount();
	pEntity->m_nNumKVPairs = 0;
	pEntity->m_vOrigin = vOrigin;

	MapEntityKeyValuePair_t *pPair;
	
	pPair = AllocateNewKeyValuePair();
	pPair->m_pKey = m_KeyValueStringPool.Allocate( "hammerid" );
	pPair->m_pValue = m_KeyValueStringPool.Allocate( idString );
	++ pEntity->m_nNumKVPairs;

	pPair = AllocateNewKeyValuePair();
	pPair->m_pKey = m_KeyValueStringPool.Allocate( "classname" );
	pPair->m_pValue = m_KeyValueStringPool.Allocate( "func_instance" );
	++ pEntity->m_nNumKVPairs;

	pPair = AllocateNewKeyValuePair();
	pPair->m_pKey = m_KeyValueStringPool.Allocate( "angles" );
	pPair->m_pValue = m_KeyValueStringPool.Allocate( anglesString );
	++ pEntity->m_nNumKVPairs;

	pPair = AllocateNewKeyValuePair();
	pPair->m_pKey = m_KeyValueStringPool.Allocate( "file" );
	pPair->m_pValue = m_KeyValueStringPool.Allocate( pFilename );
	++ pEntity->m_nNumKVPairs;

	pPair = AllocateNewKeyValuePair();
	pPair->m_pKey = m_KeyValueStringPool.Allocate( "origin" );
	pPair->m_pValue = m_KeyValueStringPool.Allocate( originString );
	++ pEntity->m_nNumKVPairs;

	// Add extra optional key values such as "replace", "targetname", etc.
	for ( int i = 0; i < nExtraKeyValues; ++ i )
	{
		pPair = AllocateNewKeyValuePair();
		pPair->m_pKey = m_KeyValueStringPool.Allocate( pExtraKeyValues[i].m_pKey );
		pPair->m_pValue = m_KeyValueStringPool.Allocate( pExtraKeyValues[i].m_pValue );
		++ pEntity->m_nNumKVPairs;
	}
}

int CSimpleMapFile::FindEntity( const char *pClassName, const char *pKeyName, const char *pValue, int nStartingIndex )
{
	for ( int i = nStartingIndex; i < m_Entities.Count(); ++ i )
	{
		MapEntityKeyValuePair_t *pEntityPairs = GetKeyValuePairs() + m_Entities[i].m_nFirstKVPairIndex;
		int nEntityPairCount = m_Entities[i].m_nFirstKVPairIndex;
		const char *pEntityClassName = GetPairValue( FindPair( "classname", pEntityPairs, nEntityPairCount ) );
		if ( pEntityClassName == NULL )
		{
			// This shouldn't really happen
			continue;
		}

		// If class name matches or no class name specified...
		if ( pClassName == NULL || Q_stricmp( pClassName, pEntityClassName ) == 0 )
		{
			// No key specified, just looking for a class match
			if ( pKeyName == NULL )
			{
				return i;
			}

			MapEntityKeyValuePair_t *pPair = FindPair( pKeyName, pEntityPairs, nEntityPairCount );
			if ( pKeyName != NULL && ( pValue == NULL || Q_stricmp( pPair->m_pValue, pValue ) == 0 ) )
			{
				// Found a pair match
				return i;
			}
		}
	}

	return -1;
}

void CSimpleMapFile::RemoveEntity( int nEntityIndex )
{
	AssertMsg( m_Entities[nEntityIndex].m_nNumBrushes == 0, "Removing brush-based entities is not supported." );
	AssertMsg( nEntityIndex > 0, "Removing the world entity is not supported." );

	m_Entities.Remove( nEntityIndex );
}

bool CSimpleMapFile::ResolveInstances( ResolveInstanceFlags_t instanceFlags, PostLoadInstanceHandler_t pPostLoadInstanceHandler, void *pHandlerContext )
{
	char gameInfoPath[MAX_PATH];

	if ( !m_pFileSystem->RelativePathToFullPath( "gameinfo.txt", "MOD", gameInfoPath, MAX_PATH ) )
	{
		Log_Error( LOG_VBSP2, "Failed to find gameinfo.txt; required to look up InstancePath.\n" );
	}

	KeyValues *pGameInfoKV = new KeyValues( gameInfoPath );
	if ( !pGameInfoKV->LoadFromFile( m_pFileSystem, gameInfoPath ) )
	{
		Log_Error( LOG_VBSP2, "Failed to load gameinfo.txt; required to look up InstancePath.\n" );
		pGameInfoKV->deleteThis();
		return false;
	}

	const char *pInstanceDirectory = pGameInfoKV->GetString( "InstancePath", NULL );
	char fixedInstanceDirectory[MAX_PATH];
	if ( pInstanceDirectory != NULL )
	{
		Q_strncpy( fixedInstanceDirectory, pInstanceDirectory, MAX_PATH );
		Q_strlower( fixedInstanceDirectory );
		Q_FixSlashes( fixedInstanceDirectory );
	}
	else
	{
		fixedInstanceDirectory[0] = '\0';
	}

	const char *pGameDataFilename = pGameInfoKV->GetString( "GameData", NULL );
	if ( pGameDataFilename == NULL )
	{
		Log_Error( LOG_VBSP2, "Failed to load GameData key in %s.\n", gameInfoPath );
		pGameInfoKV->deleteThis();
		return false;
	}

	char gameDataFilePath[MAX_PATH];
	if ( !m_pFileSystem->RelativePathToFullPath( pGameDataFilename, "EXECUTABLE_PATH", gameDataFilePath, MAX_PATH ) )
	{
		if ( !m_pFileSystem->RelativePathToFullPath( pGameDataFilename, "", gameDataFilePath, MAX_PATH ) )
		{
			Log_Error( LOG_VBSP2, "Could not find GameData file %s.\n", pGameDataFilename );
			pGameInfoKV->deleteThis();
			return false;
		}
	}

	// Done with the gameinfo key-values file
	pGameInfoKV->deleteThis();

	bool		bFoundInstances = false;
	GameData	gameDataFile;
	gameDataFile.Load( gameDataFilePath );

	PreLoadInstances( &gameDataFile );

	gameDataFile.BeginInstancing( 1 );

	for ( int i = 0; i < m_Entities.Count(); ++ i )
	{
		MapEntityKeyValuePair_t *pFirstPair = m_KeyValuePairs.Base() + m_Entities[i].m_nFirstKVPairIndex;
		const char *pEntityType = GetPairValue( FindPair( "classname", pFirstPair, m_Entities[i].m_nNumKVPairs ) );
		if ( Q_stricmp( pEntityType, "func_instance" ) == 0 )
		{
			const char *pInstanceFilename = GetPairValue( FindPair( "file", pFirstPair, m_Entities[i].m_nNumKVPairs ) );
			if ( pInstanceFilename[0] != '\0' )
			{
				char resolvedInstancePath[MAX_PATH];
				if ( !CInstancingHelper::ResolveInstancePath( g_pFullFileSystem, m_pFilename, pInstanceFilename, fixedInstanceDirectory, resolvedInstancePath, MAX_PATH ) )
				{
					Log_Error( LOG_VBSP2, "Could not find instance %s.\n", pInstanceFilename );
					return false;
				}

				CSimpleMapFile *pInstanceMapFile = NULL;
				CSimpleMapFile::LoadFromFile( m_pFileSystem, resolvedInstancePath, &pInstanceMapFile, instanceFlags );
				
				if ( pInstanceMapFile == NULL )
				{
					Log_Error( LOG_VBSP2, "Failed to load instance file %s.\n", resolvedInstancePath );
					return false;
				}

				if ( pPostLoadInstanceHandler != NULL )
				{
					// Call the specified handler which may manipulate the instance
					pPostLoadInstanceHandler( pHandlerContext, pInstanceMapFile, pFirstPair, m_Entities[i].m_nNumKVPairs );
				}

				MergeInstance( i, pInstanceMapFile, &gameDataFile );
				bFoundInstances = true;

				delete pInstanceMapFile;
			}

			m_Entities[i].m_nNumBrushes = 0;
			m_Entities[i].m_nNumKVPairs = 0;
		}
	}

	return true;
}


void CSimpleMapFile::LoadFromFile( IFileSystem *pFileSystem, const char *pVMFFilename, CSimpleMapFile **ppNewMapFile, ResolveInstanceFlags_t instanceFlags )
{
	CChunkFile chunkFile;
	// @TODO: modify the chunk file reader to also accept a CUtlBuffer so we can use a more generalized IO system.
	ChunkFileResult_t result = chunkFile.Open( pVMFFilename, ChunkFile_Read );
	
	*ppNewMapFile = NULL;

	if ( result != ChunkFile_Ok )
	{
		Log_Error( LOG_VBSP2, "Error opening %s: %s.\n", pVMFFilename, chunkFile.GetErrorText( result ));
		return;
	}

	*ppNewMapFile = new CSimpleMapFile( pFileSystem, pVMFFilename );
	( *ppNewMapFile )->m_InstanceFlags = instanceFlags;

	CChunkHandlerMap VMFChunkHandlers;
	VMFChunkHandlers.AddHandler( "world", CSimpleMapFile::EntityChunkHandler, *ppNewMapFile );
	VMFChunkHandlers.AddHandler( "entity", CSimpleMapFile::EntityChunkHandler, *ppNewMapFile );

	chunkFile.PushHandlers( &VMFChunkHandlers );

	// Read the sub-chunks. We ignore keys in the root of the file.
	while ( result == ChunkFile_Ok )
	{
		result = chunkFile.ReadChunk();
	}

	chunkFile.PopHandlers();

	chunkFile.Close();

	if ( result != ChunkFile_EOF )
	{
		Log_Error( LOG_VBSP2, "Error reading %s: %s.\n", pVMFFilename, chunkFile.GetErrorText( result ));
	}
	else
	{
		if ( (*ppNewMapFile)->GetEntityCount() == 0 )
		{
			Log_Error( LOG_VBSP2, "Did not successfully parse world entity.\n");
			return;
		}

		for ( int i = 0; i < (*ppNewMapFile)->GetWorldEntity()->m_nNumBrushes; ++ i )
		{
			if ( (*ppNewMapFile)->GetBrushes()[i].m_vMinBounds[0] > MAX_COORD_INTEGER )
			{
				continue; // No Valid points
			}

			AddPointToBounds( (*ppNewMapFile)->GetBrushes()[i].m_vMinBounds, (*ppNewMapFile)->m_vMinBounds, (*ppNewMapFile)->m_vMaxBounds );
			AddPointToBounds( (*ppNewMapFile)->GetBrushes()[i].m_vMaxBounds, (*ppNewMapFile)->m_vMinBounds, (*ppNewMapFile)->m_vMaxBounds );
		}

		Log_Msg( LOG_VBSP2, "VBSP2: Done processing map file.\n" );
		Log_Msg( LOG_VBSP2, "Entities: %d\nBrushes: %d\nBrush Sides: %d\nPlanes: %d\nDisplacements: %d\n", 
			(*ppNewMapFile)->GetEntityCount(), (*ppNewMapFile)->GetBrushCount(), 
			(*ppNewMapFile)->GetBrushSideCount(), (*ppNewMapFile)->GetPlaneHash()->m_Planes.Count(), (*ppNewMapFile)->GetDisplacementCount() );

		int nDetail = 0;
		for ( int i = 0; i < (*ppNewMapFile)->GetBrushCount(); ++ i )
		{
			if ( (*ppNewMapFile)->GetBrushes()[i].m_ContentsFlags & CONTENTS_DETAIL )
			{
				++ nDetail;
			}
		}

		Log_Msg( LOG_VBSP2, "Detail brushes: %d\nNon-detail brushes: %d\n", nDetail, (*ppNewMapFile)->GetBrushCount() - nDetail );
	}
}

//////////////////////////////////////////////////////////////////////////
// Private implementation
//////////////////////////////////////////////////////////////////////////

CSimpleMapFile::CSimpleMapFile( IFileSystem *pFileSystem, const char *pVMFFilename ) :
	m_pFileSystem( pFileSystem ),
	m_pFilename( pVMFFilename ),
	m_nInstanceCount( 0 ),
	m_InstanceFlags( NO_FLAGS ),
	m_nMapRevision( 0 ),
	m_nHighestID( 0 )
{	
	ClearBounds( m_vMinBounds, m_vMaxBounds );
}

MapEntity_t *CSimpleMapFile::AllocateNewEntity()
{
	m_Entities.AddToTail();
	memset( &m_Entities[m_Entities.Count() - 1], 0, sizeof( MapEntity_t ) );
	return &m_Entities[m_Entities.Count() - 1];
}

MapBrush_t *CSimpleMapFile::AllocateNewBrush()
{
	m_Brushes.AddToTail();
	memset( &m_Brushes[m_Brushes.Count() - 1], 0, sizeof( MapBrush_t ) );
	return &m_Brushes[m_Brushes.Count() - 1];
}

MapBrushSide_t *CSimpleMapFile::AllocateNewBrushSide()
{
	m_BrushSides.AddToTail();
	memset( &m_BrushSides[m_BrushSides.Count() - 1], 0, sizeof( MapBrushSide_t ) );
	m_BrushSides[m_BrushSides.Count() - 1].m_nDisplacementIndex = INVALID_DISPLACEMENT_INDEX;
	return &m_BrushSides[m_BrushSides.Count() - 1];
}

CMapDisplacement *CSimpleMapFile::AllocateNewDisplacement()
{
	m_Displacements.AddToTail();
	return &m_Displacements[m_Displacements.Count() - 1];
}

MapBrushTexture_t *CSimpleMapFile::AllocateNewBrushTexture()
{
	m_BrushTextures.AddToTail();
	MapBrushTexture_t *pBrushTexture = &m_BrushTextures[m_BrushTextures.Count() - 1];
	memset( pBrushTexture, 0, sizeof( MapBrushTexture_t ) );
	return pBrushTexture;
}

MapTextureData_t *CSimpleMapFile::AllocateNewTextureData()
{
	m_TextureData.AddToTail();
	MapTextureData_t *pTextureData = &m_TextureData[m_TextureData.Count() - 1];
	memset( pTextureData, 0, sizeof( MapTextureData_t ) );
	return pTextureData;
}

MapEntityKeyValuePair_t *CSimpleMapFile::AllocateNewKeyValuePair()
{
	m_KeyValuePairs.AddToTail( );
	MapEntityKeyValuePair_t *pKeyValuePair = &m_KeyValuePairs[m_KeyValuePairs.Count() - 1];
	memset( pKeyValuePair, 0, sizeof( MapEntityKeyValuePair_t ) );
	return pKeyValuePair;
}

//-----------------------------------------------------------------------------
// Reports a fatal error during map parsing along with context about
// what was being parsed when the error occurred.
//-----------------------------------------------------------------------------
void CSimpleMapFile::ReportParseError( const char *pErrorString )
{
	Log_Error( LOG_VBSP2, "%s\n(Entity %i, Brush %i, Side %i)\n", pErrorString, 
		m_Entities.Count() - 1, m_Brushes.Count() - 1, m_BrushSides.Count() - 1 );
}

//-----------------------------------------------------------------------------
// Builds polygonal polygons for each side of a brush and re-computes
// min & max brush bounds.
//-----------------------------------------------------------------------------
void CSimpleMapFile::MakeBrushPolygons( MapBrush_t *pBrush )
{
	ClearBounds( pBrush->m_vMinBounds, pBrush->m_vMaxBounds );
	for ( int i = 0; i < pBrush->m_nNumSides; ++ i )
	{
		MapBrushSide_t *pBrushSide = &m_BrushSides[pBrush->m_nFirstSideIndex + i];
		Plane_t *pPlane = &m_PlaneHash.m_Planes[pBrushSide->m_nPlaneIndex];
		pBrushSide->m_Polygon.m_Points.RemoveAll();
		Polygon_t *pNewPolygon = &pBrushSide->m_Polygon;
		CreatePolygonFromPlane( pPlane->m_vNormal, pPlane->m_flDistance, pNewPolygon );

		for ( int j = 0; j < pBrush->m_nNumSides; ++ j )
		{
			if ( i != j )
			{
				MapBrushSide_t *pChoppingBrushSide = &m_BrushSides[pBrush->m_nFirstSideIndex + j];
				Plane_t *pChoppingPlane = &m_PlaneHash.m_Planes[pChoppingBrushSide->m_nPlaneIndex ^ 1];

				ChopPolygonInPlace( pNewPolygon, pChoppingPlane->m_vNormal, pChoppingPlane->m_flDistance );
				Assert( pNewPolygon->m_Points.Count() > 0 );
			}
		}

		for ( int j = 0; j < pNewPolygon->m_Points.Count(); ++ j )
		{
			AddPointToBounds( pNewPolygon->m_Points[j], pBrush->m_vMinBounds, pBrush->m_vMaxBounds );
		}
	}

	for ( int i = 0; i < 3; ++ i)
	{
		if ( pBrush->m_vMinBounds[i] < MIN_COORD_INTEGER || pBrush->m_vMaxBounds[i] > MAX_COORD_INTEGER )
		{
			Log_Warning( LOG_VBSP2, "Brush %d: bounds out of range.\n", pBrush - m_Brushes.Base() );
		}
		if ( pBrush->m_vMinBounds[i] > MAX_COORD_INTEGER || pBrush->m_vMaxBounds[i] < MIN_COORD_INTEGER )
		{
			Log_Warning( LOG_VBSP2, "Brush %d: no visible sides on brush.\n", pBrush - m_Brushes.Base() );
		}
	}
}

void CSimpleMapFile::MoveEntityBrushesToWorld( int nEntityIndex )
{
	MapEntity_t *pEntity = GetEntities() + nEntityIndex;
	// Take the contiguous list of this entity's brushes and move it to the end of the world entity's brush list.
	// Doing so requires that all other entities have their brushes shifted down.
	int nNewBrushes = pEntity->m_nNumBrushes;
	int nWorldBrushes = GetWorldEntity()->m_nNumBrushes;
	
	CUtlVector< MapBrush_t > tempMapBrushes;
	tempMapBrushes.AddMultipleToTail( nNewBrushes, GetBrushes() + pEntity->m_nFirstBrushIndex );

	memmove( 
		GetBrushes() + nWorldBrushes + nNewBrushes, 
		GetBrushes() + nWorldBrushes, 
		( pEntity->m_nFirstBrushIndex - nWorldBrushes ) * sizeof( MapBrush_t ) );

	memcpy( GetBrushes() + nWorldBrushes, tempMapBrushes.Base(), nNewBrushes * sizeof( MapBrush_t ) );

	// Fix up all entities' brush indices (except the world entity)
	for ( int i = 1; i < GetEntityCount(); ++ i )
	{
		MapEntity_t *pRemapEntity = GetEntities() + i;
		// Only shift the brush indices for entities before the one whose brushes we moved.
		if ( pRemapEntity->m_nFirstBrushIndex < pEntity->m_nFirstBrushIndex )
		{
			pRemapEntity->m_nFirstBrushIndex += nNewBrushes;
		}
	}

	// Transfer brush count from the new entity back to the world identity
	GetWorldEntity()->m_nNumBrushes += nNewBrushes;
	pEntity->m_nNumBrushes = 0;
	pEntity->m_nNumKVPairs = 0;
}

//-----------------------------------------------------------------------------
// Given material information for a brush side, finds or creates corresponding
// tex info and tex data structures to describe the material as well as the
// mapping on to this brush side.
//-----------------------------------------------------------------------------
int CSimpleMapFile::GetTextureInfoForBrushTexture( MapBrushTexture_t *pBrushTexture, const Vector &vRelativeOrigin )
{
	// Important to zero-initialize because memcmp is used on this later
	MapTextureInfo_t texInfo = { 0 };

	Assert( pBrushTexture->m_flLightmapWorldUnitsPerLuxel != 0.0f );

	for ( int i = 0; i < 2; ++ i )
	{
		// Check for default values
		if ( pBrushTexture->m_flTextureWorldUnitsPerTexel[i] == 0.0f )
		{
			pBrushTexture->m_flTextureWorldUnitsPerTexel[i] = 1.0f;
		}

		Vector &axis = ( i == 0 ) ? pBrushTexture->m_vUAxis : pBrushTexture->m_vVAxis;

		for ( int j = 0; j < 3; ++ j )
		{
			texInfo.m_flTextureVectors[i][j] = axis[j] / pBrushTexture->m_flTextureWorldUnitsPerTexel[i];
			texInfo.m_flLightmapVectors[i][j] = axis[j] / pBrushTexture->m_flLightmapWorldUnitsPerLuxel;
		}

		float flShiftScale = pBrushTexture->m_flTextureWorldUnitsPerTexel[i] / pBrushTexture->m_flLightmapWorldUnitsPerLuxel;

		texInfo.m_flTextureVectors[i][3] = pBrushTexture->m_flShift[i] + DOT_PRODUCT( vRelativeOrigin, texInfo.m_flTextureVectors[i] );
		texInfo.m_flLightmapVectors[i][3] = flShiftScale * pBrushTexture->m_flShift[i] + DOT_PRODUCT( vRelativeOrigin, texInfo.m_flLightmapVectors[i] );
	}

	texInfo.m_SurfaceFlags = pBrushTexture->m_SurfaceFlags;
	texInfo.m_nTextureDataIndex = FindOrCreateTextureData( pBrushTexture->m_MaterialName );

	return FindOrCreateTextureInfo( texInfo );
}

//-----------------------------------------------------------------------------
// Finds an existing tex data descriptor or creates a new one if none exists.
//-----------------------------------------------------------------------------
int CSimpleMapFile::FindOrCreateTextureData( const char *pTextureName )
{
	for ( int i = 0; i < m_TextureData.Count(); ++ i )
	{
		if ( Q_stricmp( pTextureName, m_TextureData[i].m_MaterialName ) == 0 )
		{
			return i;
		}
	}

	MapTextureData_t *pTextureData = AllocateNewTextureData();
	Q_strcpy( pTextureData->m_MaterialName, pTextureName );
	
	bool found;
	MaterialSystemMaterial_t matID = FindMaterial( pTextureName, &found, true );
	if ( matID == MATERIAL_NOT_FOUND )
	{
		pTextureData->m_nWidth = pTextureData->m_nHeight = 0;
		pTextureData->m_vReflectivity = vec3_origin;
	}
	else
	{
		GetMaterialDimensions( matID, &pTextureData->m_nWidth, &pTextureData->m_nHeight );
		GetMaterialReflectivity( matID, &pTextureData->m_vReflectivity[0] );
	}

	return m_TextureData.Count() - 1;
}

//-----------------------------------------------------------------------------
// Finds an existing tex info descriptor or creates a new one if none exists.
//-----------------------------------------------------------------------------
int CSimpleMapFile::FindOrCreateTextureInfo( const MapTextureInfo_t &textureInfo )
{
	for ( int i = 0; i < m_TextureInfos.Count(); ++ i )
	{
		if ( m_TextureInfos[i].m_nTextureDataIndex != textureInfo.m_nTextureDataIndex )
			continue;

		if ( Q_memcmp( &m_TextureInfos[i], &textureInfo, sizeof( MapTextureInfo_t ) ) == 0 )
		{
			return i;
		}
	}

	m_TextureInfos.AddToTail( textureInfo );
	return m_TextureInfos.Count() - 1;
}

//-----------------------------------------------------------------------------
// Figures out the solid contents of a brush, primarily from its first side.
//-----------------------------------------------------------------------------
MapBrushContentsFlags_t CSimpleMapFile::ComputeBrushContents( MapBrush_t *pBrush )
{
	MapBrushSide_t *pSide = &m_BrushSides[pBrush->m_nFirstSideIndex];
	MapBrushContentsFlags_t unionContents = 0;
	MapBrushContentsFlags_t firstContents = pSide->m_ContentsFlags;

	for ( int i = 0; i < pBrush->m_nNumSides; ++ i, ++ pSide )
	{
		unionContents |= pSide->m_ContentsFlags;
	}

	MapBrushContentsFlags_t transparentContents = unionContents & ( CONTENTS_WINDOW | CONTENTS_GRATE | CONTENTS_WATER | CONTENTS_SLIME );
	if ( transparentContents )
	{
		firstContents |= transparentContents | CONTENTS_TRANSLUCENT;
		firstContents &= ~CONTENTS_SOLID;
	}

	if ( unionContents & CONTENTS_LADDER )
	{
		firstContents |= CONTENTS_LADDER; // now add CONTENTS_LADDER, so it won't slam it into each side
	}

	return firstContents;
}

//-----------------------------------------------------------------------------
// Merges the specific instance map file (referenced by a a func_instance
// entity at the specified index) into the current map object.  When done,
// the instance map file can be deleted as all relevant data will have
// been copied to this map.
// This is a potentially destructive operation with respect to the instanced
// map file.
//-----------------------------------------------------------------------------
void CSimpleMapFile::MergeInstance( int nEntityIndex, CSimpleMapFile *pInstanceMap, GameData *pGameData )
{
	Vector vInstanceOrigin = m_Entities[nEntityIndex].m_vOrigin;
	QAngle instanceAngles;
	matrix3x4_t instanceTransform;
	const char *pAnglesString = GetPairValue( FindPair( 
		"angles", 
		m_KeyValuePairs.Base() + m_Entities[nEntityIndex].m_nFirstKVPairIndex, 
		m_Entities[nEntityIndex].m_nNumKVPairs ) );
	sscanf( pAnglesString, "%f %f %f", &instanceAngles[0], &instanceAngles[1], &instanceAngles[2] );
	AngleMatrix( instanceAngles, vInstanceOrigin, instanceTransform );

	++ m_nInstanceCount;

	pGameData->BeginMapInstance();

	MergeBrushes( nEntityIndex, pInstanceMap, vInstanceOrigin, instanceAngles, instanceTransform );
	MergeBrushSides( nEntityIndex, pInstanceMap, vInstanceOrigin, instanceAngles, instanceTransform );
	MergeEntities( nEntityIndex, pInstanceMap, vInstanceOrigin, instanceAngles, instanceTransform, pGameData );
}


void CSimpleMapFile::PreLoadInstances( GameData *pGD )
{
	// none of these parameters are used in the 2nd pass
	char					NameFixup[ 128 ] = "";
	GameData::TNameFixup	FixupStyle = GameData::NAME_FIXUP_NONE;
	Vector					InstanceOrigin = vec3_origin;
	QAngle					InstanceAngle = vec3_angle;

	pGD->BeginInstancing( 2 );

	for( int i = 0; i < GetEntityCount(); i++ )
	{
		MapEntity_t	*pEntity = &GetEntities()[i];
		MapEntityKeyValuePair_t *pEntityPairs = GetKeyValuePairs() + pEntity->m_nFirstKVPairIndex;
		const char	*pClassName = GetPairValue( FindPair( "classname", pEntityPairs , pEntity->m_nNumKVPairs ) );
		GDclass		*pEntClass = pGD->BeginInstanceRemap( pClassName, NameFixup, InstanceOrigin, InstanceAngle );

		if ( pEntClass )
		{
			for( int i = 0; i < pEntClass->GetVariableCount(); i++ )
			{
				GDinputvariable *pEntityGDVariable = pEntClass->GetVariableAt( i );
				MapEntityKeyValuePair_t *pRemappedPair = FindPair( pEntityGDVariable->GetName(), pEntityPairs, pEntity->m_nNumKVPairs );
				const char *pVariableValue = GetPairValue( pRemappedPair );
				char remappedValue[MAX_KEYVALUE_LEN];
				if ( pGD->RemapKeyValue( pEntityGDVariable->GetName(), pVariableValue, remappedValue, FixupStyle ) )
				{
					if ( pRemappedPair == NULL )
					{
						pRemappedPair = AllocateNewKeyValuePair();
						pRemappedPair->m_pKey = m_KeyValueStringPool.Allocate( pEntityGDVariable->GetName() );
						pEntity->m_nNumKVPairs++;
					}
					pRemappedPair->m_pValue = m_KeyValueStringPool.Allocate( remappedValue );
				}
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Appends all brushes in the given instance map file to the brush list
// for the current map file, transforming their bounds as necessary.
// A separate step (MergeBrushSides) is required to fully merge the brushes.
//-----------------------------------------------------------------------------
void CSimpleMapFile::MergeBrushes( int nEntityIndex, const CSimpleMapFile *pInstanceMap, const Vector &vOrigin, const QAngle &orientation, const matrix3x4_t &transform )
{
	for ( int i = 0; i < pInstanceMap->GetBrushCount(); ++ i )
	{
		MapBrush_t *pBrush = AllocateNewBrush();
		*pBrush = pInstanceMap->GetBrushes()[i];
		pBrush->m_nFirstSideIndex += GetBrushSideCount();
		
		if ( i < pInstanceMap->GetWorldEntity()->m_nNumBrushes || ( pBrush->m_ContentsFlags & CONTENTS_LADDER ) != 0 )
		{
			// World and ladder brushes must be translated
			TransformAABB( transform, pInstanceMap->m_Brushes[i].m_vMinBounds, pInstanceMap->m_Brushes[i].m_vMaxBounds, pBrush->m_vMinBounds, pBrush->m_vMaxBounds );
		}
	}
}

//-----------------------------------------------------------------------------
// Appends all brush sides in the given instance map file to the brush side 
// list for the current map file, transforming planes, polygons, and texture 
// data as necessary. Displacement, brush texture, texture info and texture 
// data objects are copied over as well (and modified in some cases).
//-----------------------------------------------------------------------------
void CSimpleMapFile::MergeBrushSides( int nEntityIndex, CSimpleMapFile *pInstanceMap, const Vector &vOrigin, const QAngle &orientation, const matrix3x4_t &transform )
{
	const HashedPlane_t *pInstancePlanes = pInstanceMap->GetPlaneHash()->m_Planes.Base();

	for ( int i = 0; i < pInstanceMap->GetBrushSideCount(); ++ i )
	{
		MapBrushSide_t *pNewBrushSide = AllocateNewBrushSide();
		*pNewBrushSide = pInstanceMap->GetBrushSides()[i];

		// Brush sides need transformation if they're:
		// 1) Displacement surfaces
		// 2) Part of the world entity
		// 3) Ladder brushes
		//
		// Brush sides attached to the non-world entity do not need to be transformed
		// because they are already defined relative to the entity's origin

		bool bNeedsTransformation = pNewBrushSide->m_nDisplacementIndex != INVALID_DISPLACEMENT_INDEX;
		if ( !bNeedsTransformation )
		{
			for ( int j = 0; j < pInstanceMap->GetWorldEntity()->m_nNumBrushes; ++ j )
			{
				int nBrushIndex = pInstanceMap->GetWorldEntity()->m_nFirstBrushIndex + j;
				int nFirstBrushSide = pInstanceMap->GetBrushes()[nBrushIndex].m_nFirstSideIndex;
				int nEndBrushSide = nFirstBrushSide + pInstanceMap->GetBrushes()[nBrushIndex].m_nNumSides;
				if ( i >= nFirstBrushSide && i < nEndBrushSide )
				{
					// Part of the world entity
					bNeedsTransformation = true;
					break;
				}
			}
		}
		if ( !bNeedsTransformation )
		{
			for ( int j = pInstanceMap->GetWorldEntity()->m_nNumBrushes; j < pInstanceMap->GetBrushCount(); ++ j )
			{
				int nFirstBrushSide = pInstanceMap->GetBrushes()[j].m_nFirstSideIndex;
				int nEndBrushSide = nFirstBrushSide + pInstanceMap->GetBrushes()[j].m_nNumSides;
				if ( ( pInstanceMap->GetBrushes()[j].m_ContentsFlags & CONTENTS_LADDER ) != 0 && i >= nFirstBrushSide && i < nEndBrushSide )
				{
					// Part of a ladder brush
					bNeedsTransformation = true;
					break;
				}
			}
		}

		Vector vNormal = pInstancePlanes[pNewBrushSide->m_nPlaneIndex].m_vNormal;
		float flDistance = pInstancePlanes[pNewBrushSide->m_nPlaneIndex].m_flDistance;

		MapBrushTexture_t *pBrushTexture = AllocateNewBrushTexture();
		Assert( m_BrushTextures.Count() == m_BrushSides.Count() );
		*pBrushTexture = pInstanceMap->m_BrushTextures[i];

		if ( bNeedsTransformation )
		{
			for ( int j = 0; j < pNewBrushSide->m_Polygon.m_Points.Count(); ++ j )
			{
				Vector vPosition = pNewBrushSide->m_Polygon.m_Points[j];
				VectorTransform( vPosition, transform, pNewBrushSide->m_Polygon.m_Points[j] );
			}

			cplane_t inPlane, outPlane;
			inPlane.normal = vNormal;
			inPlane.dist = flDistance;
			MatrixTransformPlane( transform, inPlane, outPlane );
			pNewBrushSide->m_nPlaneIndex = m_PlaneHash.FindPlaneIndex( outPlane.normal, outPlane.dist );
			
			VectorRotate( pInstanceMap->m_BrushTextures[i].m_vUAxis, transform, pBrushTexture->m_vUAxis );
			VectorRotate( pInstanceMap->m_BrushTextures[i].m_vVAxis, transform, pBrushTexture->m_vVAxis );
			pBrushTexture->m_flShift[0] -= DotProduct( vOrigin, pBrushTexture->m_vUAxis ) / pBrushTexture->m_flTextureWorldUnitsPerTexel[0];
			pBrushTexture->m_flShift[1] -= DotProduct( vOrigin, pBrushTexture->m_vVAxis ) / pBrushTexture->m_flTextureWorldUnitsPerTexel[1];
			
			if ( pNewBrushSide->m_nDisplacementIndex != INVALID_DISPLACEMENT_INDEX )
			{
				CMapDisplacement *pNewDisplacement = AllocateNewDisplacement();
				// Move data from the old displacement to this one (this is a destructive operation).
				pNewDisplacement->MoveFrom( &pInstanceMap->GetDisplacements()[pNewBrushSide->m_nDisplacementIndex] );
				Vector vPosition = pNewDisplacement->m_vStartPosition;
				VectorTransform( vPosition, transform, pNewDisplacement->m_vStartPosition );
				
				// Point the new displacement and brush side at each other
				pNewDisplacement->m_nOriginalBrushSide = GetBrushSideCount() - 1;
				pNewBrushSide->m_nDisplacementIndex = GetDisplacementCount() - 1;
			}
		}
		else
		{
			pNewBrushSide->m_nPlaneIndex = m_PlaneHash.FindPlaneIndex( vNormal, flDistance );
		}

		pNewBrushSide->m_nTextureInfoIndex = GetTextureInfoForBrushTexture( pBrushTexture, vec3_origin );
	}
}

//-----------------------------------------------------------------------------
// Appends all entities in the given instance map file to the entity list
// for the current map file.  
// Brushes owned by the instance's world entity are moved to this map's
// world brush list.
// Key-value pairs are transformed according to a set of replacement rules.
//-----------------------------------------------------------------------------
void CSimpleMapFile::MergeEntities( int nEntityIndex, const CSimpleMapFile *pInstanceMap, const Vector &vOrigin, const QAngle &orientation, const matrix3x4_t &transform, GameData *pGameData )
{
	// Key-value pairs for the "func_instance" entity in the parent map
	MapEntityKeyValuePair_t *pFuncInstancePairs = GetKeyValuePairs() + GetEntities()[nEntityIndex].m_nFirstKVPairIndex;
	int nNumFuncInstancePairs = GetEntities()[nEntityIndex].m_nNumKVPairs;
	
	// Choose a name prefix/postfix for the instance entities (avoids name collisions)
	const char *pTargetName = GetPairValue( FindPair( "targetname", pFuncInstancePairs, nNumFuncInstancePairs ) );
	const char *pName = GetPairValue( FindPair( "name", pFuncInstancePairs, nNumFuncInstancePairs ) );
	const int nNameFixupLength = 128;
	char nameFixup[nNameFixupLength];
	if ( pTargetName[0] != '\0' )
	{
		Q_strncpy( nameFixup, pTargetName, nNameFixupLength );
	}
	else if ( pName[0] != '\0' )
	{
		Q_strncpy( nameFixup, pName, nNameFixupLength );
	}
	else
	{
		Q_snprintf( nameFixup, nNameFixupLength, "InstanceAuto%d", m_nInstanceCount );
	}

	// Find the highest hammerid value in the file and use it to offset the values found in the instance
	int nMaxHammerID = 0;
	for ( int i = 0; i < GetEntityCount(); ++ i )
	{
		const char *pHammerID = GetPairValue( FindPair( "hammerid", GetKeyValuePairs() + GetEntities()[i].m_nFirstKVPairIndex, GetEntities()[i].m_nNumKVPairs ) );
		if ( pHammerID[0] != '\0' )
		{
			int nValue = atoi( pHammerID );
			if ( nValue > nMaxHammerID )
			{
				nMaxHammerID = nValue;
			}
		}
	}

	GameData::TNameFixup fixupStyle = ( GameData::TNameFixup )atoi( GetPairValue( FindPair( "fixup_style", pFuncInstancePairs, nNumFuncInstancePairs ) ) );

	// After merging entities, the world (0th) entity of the instance will be mapped to this index.
	// Store this index off so we can merge brushes from the instance's world entity into the main map's world entity
	int nWorldEntityIndex = GetEntityCount();

	for ( int i = 0; i < pInstanceMap->GetEntityCount(); ++ i )
	{
		// Copy each entity from the instance sequentially
		MapEntity_t *pNewEntity = AllocateNewEntity();
		*pNewEntity = pInstanceMap->GetEntities()[i];
		pNewEntity->m_nFirstBrushIndex += ( GetBrushCount() - pInstanceMap->GetBrushCount() );
		pNewEntity->m_nFirstKVPairIndex = GetKeyValuePairCount();

		// Key-value pairs from the instance map for the entity we are copying
		const MapEntityKeyValuePair_t *pInstanceEntityPairs = pInstanceMap->GetKeyValuePairs() + pInstanceMap->GetEntities()[i].m_nFirstKVPairIndex;
		
		// Add the new key-value pairs (this invalidates key-value pointers in the current map, but not the instance map)
		for ( int j = 0; j < pNewEntity->m_nNumKVPairs; ++ j )
		{
			MapEntityKeyValuePair_t *pNewPair = AllocateNewKeyValuePair();
			pNewPair->m_pKey = m_KeyValueStringPool.Allocate( pInstanceEntityPairs[j].m_pKey );
			pNewPair->m_pValue = NULL;
			pNewPair->m_bIsConnection = pInstanceEntityPairs[j].m_bIsConnection;
		}

		const char *pClassName = GetPairValue( FindPair( "classname", pInstanceEntityPairs, pNewEntity->m_nNumKVPairs ) );

		if ( i == 0 )
		{
			Assert( Q_stricmp( pClassName, "worldspawn" ) == 0 );
		}
		else
		{
			// Transform the origin of the entity
			Vector vTempOrigin = pNewEntity->m_vOrigin;
			VectorTransform( vTempOrigin, transform, pNewEntity->m_vOrigin );
			
			// Refresh this pointer in case allocating new key-values has invalidated it
			pFuncInstancePairs = GetKeyValuePairs() + GetEntities()[nEntityIndex].m_nFirstKVPairIndex;

			// Fixup entity key-value pairs using the func_instance string-replacement mechanism
			for ( int j = 0; j < pNewEntity->m_nNumKVPairs; ++ j )
			{
				FixupInstanceKeyValuePair( 
					GetKeyValuePairs() + pNewEntity->m_nFirstKVPairIndex + j, 
					pInstanceEntityPairs[j].m_pValue, 
					pFuncInstancePairs, 
					nNumFuncInstancePairs );
			}

			// Fixup hammerid value by adding the previously computed maximal existing hammerid value
			MapEntityKeyValuePair_t *pHammerIDPair = FindPair( "hammerid", GetKeyValuePairs() + pNewEntity->m_nFirstKVPairIndex, pNewEntity->m_nNumKVPairs );
			const char *pHammerID = GetPairValue( pHammerIDPair );
			if ( pHammerID[0] != '\0' )
			{
				int nOldHammerID = atoi( pHammerID );
				int nNewHammerID = nOldHammerID + nMaxHammerID;
				char hammerIDBuffer[100];
				Q_snprintf( hammerIDBuffer, 100, "%d", nNewHammerID );
				pHammerIDPair->m_pValue = m_KeyValueStringPool.Allocate( hammerIDBuffer );
			}
			
			// Lack of const-correctness requires us to make local copies of these values
			vTempOrigin = vOrigin;
			QAngle tempOrientation = orientation;
			GDclass *pEntityGDClass = pGameData->BeginInstanceRemap( pClassName, nameFixup, vTempOrigin, tempOrientation );

			if ( pEntityGDClass != NULL )
			{
				for ( int j = 0; j < pEntityGDClass->GetVariableCount(); ++ j )
				{
					// Grab the key-value pairs for the newly copied entity (pointer may be invalidated during iterations of the loop).
					MapEntityKeyValuePair_t *pEntityPairs = GetKeyValuePairs() + pNewEntity->m_nFirstKVPairIndex;

					// See if this key-value pair needs remapping
					GDinputvariable *pEntityGDVariable = pEntityGDClass->GetVariableAt( j );
					MapEntityKeyValuePair_t *pRemappedPair = FindPair( pEntityGDVariable->GetName(), pEntityPairs, pNewEntity->m_nNumKVPairs );
					const char *pVariableValue = GetPairValue( pRemappedPair );
					char remappedValue[MAX_KEYVALUE_LEN];
					if ( pGameData->RemapKeyValue( pEntityGDVariable->GetName(), pVariableValue, remappedValue, fixupStyle ) )
					{
						if ( pRemappedPair == NULL )
						{
							pRemappedPair = AllocateNewKeyValuePair();
							pRemappedPair->m_pKey = m_KeyValueStringPool.Allocate( pEntityGDVariable->GetName() );
							++ pNewEntity->m_nNumKVPairs;
						}
						pRemappedPair->m_pValue = m_KeyValueStringPool.Allocate( remappedValue );
					}
				}
			}

			// Refresh the pointer (in case adding new pairs invalidated the pointer)
			MapEntityKeyValuePair_t *pEntityPairs = GetKeyValuePairs() + pNewEntity->m_nFirstKVPairIndex;

			for ( int j = 0; j < pNewEntity->m_nNumKVPairs; ++ j )
			{
				// Fix-up connection fields
				if ( pEntityPairs[j].m_bIsConnection )
				{
					bool	bUpdateRemap = false;
					char	originalValue[MAX_KEYVALUE_LEN], remappedValue[MAX_KEYVALUE_LEN];

					Q_strncpy( originalValue, pEntityPairs[j].m_pValue, MAX_KEYVALUE_LEN );
					char *pCommaPosition = strchr( originalValue, VMF_IOPARAM_STRING_DELIMITER );
					if ( pCommaPosition != NULL	)
					{
						*pCommaPosition = '\0';
					}
					if ( pGameData->RemapNameField( originalValue, remappedValue, fixupStyle ) )
					{
						if ( pCommaPosition != NULL )
						{
							int nSize = strlen( remappedValue );
							remappedValue[ nSize ] = VMF_IOPARAM_STRING_DELIMITER;
							strcpy( &remappedValue[ nSize + 1 ], pCommaPosition + 1 );
						}
						
						bUpdateRemap = true;
						strcpy( originalValue, remappedValue );
					}

					// we need to look for operations that have target names as parameters
					// ugly below:
					pCommaPosition = strchr( originalValue, VMF_IOPARAM_STRING_DELIMITER );
					if ( pCommaPosition )
					{
						pCommaPosition++;
						char *pos2 = strchr( pCommaPosition, VMF_IOPARAM_STRING_DELIMITER );
						if ( pos2 && strnicmp( pCommaPosition, "setparent", pos2 - pCommaPosition ) == 0 )
						{
							pos2++;
							char *pos3 = strchr( pos2, VMF_IOPARAM_STRING_DELIMITER );

							if ( pos3 )
							{
								char	szFixupValue[ MAX_KEYVALUE_LEN ];
								char	szTemp[ MAX_KEYVALUE_LEN ];

								strncpy( szFixupValue, pos2, pos3 - pos2 );
								szFixupValue[ pos3 - pos2 ] = 0;
								if ( pGameData->RemapNameField( szFixupValue, szTemp, fixupStyle ) )
								{
									strcpy( remappedValue, originalValue );
									strcpy( &remappedValue[ pos2 - originalValue ], szTemp );
									strcat( remappedValue, pos3 );

									bUpdateRemap = true;
									strcpy( originalValue, remappedValue );
								}
							}
						}
					}

					if ( bUpdateRemap == true )
					{
						pEntityPairs[j].m_pValue = m_KeyValueStringPool.Allocate( remappedValue );
					}
				}
			}
		}
	}

	// Move instance's world brushes to the parent map's world entity
	MoveEntityBrushesToWorld( nWorldEntityIndex );
}

//-----------------------------------------------------------------------------
// Looks for any property on the func_instance that begins with
// the sub-string "replace" (this is done so there can be multiple replacements
// specified in a block, e.g. replace1, replace2, replace999) and does a 
// simple string replacement to the new key value pair based on the value 
// of the "replace" key. The format of the value is 
// "valueToFind replacementValue".
//-----------------------------------------------------------------------------
void CSimpleMapFile::FixupInstanceKeyValuePair( MapEntityKeyValuePair_t *pNewKeyValuePair, const char *pOriginalValue, const MapEntityKeyValuePair_t *pInstancePairs, int nNumPairs )
{
	char newValue[MAX_KEYVALUE_LEN];
	Q_strncpy( newValue, pOriginalValue, MAX_KEYVALUE_LEN );

	for ( int i = 0; i < nNumPairs; ++ i )
	{
		// If the func_instance's key begins with "replace"...
		if ( Q_strnicmp( pInstancePairs[i].m_pKey, "replace", Q_strlen( "replace" ) ) == 0 )
		{
			char replaceValue[MAX_KEYVALUE_LEN];
			Q_strncpy( replaceValue, pInstancePairs[i].m_pValue, MAX_KEYVALUE_LEN );
			char *pSubstitutedValue = strchr( replaceValue, ' ' );
			if ( pSubstitutedValue == NULL )
			{
				// No second value in replace string
				continue;
			}

			*pSubstitutedValue = '\0';
			++ pSubstitutedValue;
			// Now, replaceValue is a NULL-terminated string with the value to search for
			// and pSubstitutedValue is a NULL-terminated string that points to the replacement value.

			char tempCopy[MAX_KEYVALUE_LEN];
			Q_strncpy( tempCopy, newValue, MAX_KEYVALUE_LEN );
			if ( !Q_StrSubst( tempCopy, replaceValue, pSubstitutedValue, newValue, MAX_KEYVALUE_LEN, false ) )
			{
				break;
			}
		}
	}

	pNewKeyValuePair->m_pValue = m_KeyValueStringPool.Allocate( newValue );
}

//-----------------------------------------------------------------------------
// Called by the CChunkFile parser for each entity in a VMF file.
//-----------------------------------------------------------------------------
ChunkFileResult_t CSimpleMapFile::EntityChunkHandler( CChunkFile *pFile, void *pData )
{
	CSimpleMapFile *pMapFile = (CSimpleMapFile *)pData;
	
	MapEntity_t *pNewEntity = pMapFile->AllocateNewEntity();
	pNewEntity->m_nFirstBrushIndex = pMapFile->m_Brushes.Count();
	pNewEntity->m_nNumBrushes = 0;
	pNewEntity->m_nFirstKVPairIndex = pMapFile->m_KeyValuePairs.Count();
	pNewEntity->m_nNumKVPairs = 0;

	EntityLoadingInfo_t entityLoadingInfo = { 0 };
	entityLoadingInfo.m_pMapFile = pMapFile;
	entityLoadingInfo.m_pEntity = pNewEntity;

	CChunkHandlerMap entityChunkHandlers;
	entityChunkHandlers.AddHandler( "solid", CSimpleMapFile::SolidChunkHandler, &entityLoadingInfo );
	entityChunkHandlers.AddHandler( "connections", CSimpleMapFile::ConnectionsChunkHandler, &entityLoadingInfo );

	pFile->PushHandlers(&entityChunkHandlers);
	ChunkFileResult_t result = pFile->ReadChunk( CSimpleMapFile::EntityKeyHandler, &entityLoadingInfo );
	pFile->PopHandlers();

	if ( result == ChunkFile_NotHandled )
	{
		// Entity type not supported?
		pMapFile->DeallocateLastEntity();
		return ChunkFile_Ok;
	}

	if ( result != ChunkFile_Ok )
	{
		pMapFile->ReportParseError( "Error parsing entity." );
		return result;
	}
	
	// If the entity has a placement not at the world origin, offset all brush sides appropriately
	// (this re-creates tex info structures and brush polygons).
	// This changes the brushes to be positioned relative to the entity's origin.
	if ( pNewEntity->m_vOrigin.x != 0 || pNewEntity->m_vOrigin.y != 0 || pNewEntity->m_vOrigin.z != 0 )
	{
		for ( int i = 0; i < pNewEntity->m_nNumBrushes; ++ i )
		{
			MapBrush_t *pBrush = &pMapFile->m_Brushes[pNewEntity->m_nFirstBrushIndex + i];
			for ( int j = 0; j < pBrush->m_nNumSides; ++ j )
			{
				MapBrushSide_t *pBrushSide = &pMapFile->m_BrushSides[pBrush->m_nFirstSideIndex + j];
				Plane_t *pPlane = &pMapFile->m_PlaneHash.m_Planes[pBrushSide->m_nPlaneIndex];
				Vector vNormal = pPlane->m_vNormal;
				float flNewDistance = pPlane->m_flDistance - DotProduct( vNormal, pNewEntity->m_vOrigin );
				
				pBrushSide->m_nPlaneIndex = pMapFile->m_PlaneHash.FindPlaneIndex( vNormal, flNewDistance );
				pBrushSide->m_nTextureInfoIndex = pMapFile->GetTextureInfoForBrushTexture( 
					&pMapFile->m_BrushTextures[pBrush->m_nFirstSideIndex + j],
					pNewEntity->m_vOrigin );
			}
			pMapFile->MakeBrushPolygons( pBrush );
		}
	}

	// If this is a detail entity...
	if ( ( entityLoadingInfo.m_BaseContentsFlags & CONTENTS_DETAIL ) != 0 )
	{
		// This shouldn't happen in the world entity itself
		Assert( pMapFile->GetEntityCount() > 1 );
		
		// Move all func_detail entity brushes to the world entity
		pMapFile->MoveEntityBrushesToWorld( pMapFile->GetEntityCount() - 1 );
	}

	return result;
}

//-----------------------------------------------------------------------------
// Called by the CChunkFile parser for each CSG brush in a VMF file.
//-----------------------------------------------------------------------------
ChunkFileResult_t CSimpleMapFile::SolidChunkHandler( CChunkFile *pFile, void *pData )
{
	EntityLoadingInfo_t *pEntityLoadingInfo = (EntityLoadingInfo_t *)pData;
	
	int nContainingEntityIndex = pEntityLoadingInfo->m_pMapFile->m_Entities.Count() - 1;

	MapBrush_t *pNewBrush = pEntityLoadingInfo->m_pMapFile->AllocateNewBrush();
	pNewBrush->m_nFirstSideIndex = pEntityLoadingInfo->m_pMapFile->m_BrushSides.Count();
	pNewBrush->m_nNumSides = 0;

	BrushSideLoadingInfo_t brushSideLoadingInfo = { 0 };
	brushSideLoadingInfo.m_pMapFile = pEntityLoadingInfo->m_pMapFile;
	brushSideLoadingInfo.m_pBrush = pNewBrush;
	brushSideLoadingInfo.m_BaseContentsFlags = pEntityLoadingInfo->m_BaseContentsFlags;
	
	CChunkHandlerMap solidChunkHandlers;
	solidChunkHandlers.AddHandler( "side", CSimpleMapFile::SideChunkHandler, &brushSideLoadingInfo );

	pFile->PushHandlers(&solidChunkHandlers);
	ChunkFileResult_t result = pFile->ReadChunk( CSimpleMapFile::SolidKeyHandler, pNewBrush	);
	pFile->PopHandlers();

	if ( result != ChunkFile_Ok )
	{
		pEntityLoadingInfo->m_pMapFile->ReportParseError( "Error parsing brush/solid." );
		return result;
	}

	pNewBrush->m_ContentsFlags = pEntityLoadingInfo->m_pMapFile->ComputeBrushContents( pNewBrush );

	pEntityLoadingInfo->m_pMapFile->MakeBrushPolygons( pNewBrush );
	
	// Set the tex info of brush sides in the world entity to the sentinel "Node" value if the brush is playerclip or monsterclip
	if ( nContainingEntityIndex == 0 )
	{
		if ( pNewBrush->m_ContentsFlags & ( CONTENTS_PLAYERCLIP | CONTENTS_MONSTERCLIP ) )
		{
			for ( int i = 0; i < pNewBrush->m_nNumSides; ++ i )
			{
				pEntityLoadingInfo->m_pMapFile->m_BrushSides[pNewBrush->m_nFirstSideIndex + i].m_nTextureInfoIndex = NODE_TEXTURE_INFO_INDEX;
			}
		}
	}

	if ( ( pNewBrush->m_ContentsFlags & CONTENTS_ORIGIN ) != 0 )
	{
		Log_Error( LOG_VBSP2, "Origin brushes not currently supported.\n" );
		return ChunkFile_NotHandled;
	}

	bool bHasDisplacements = false;
	for ( int i = pNewBrush->m_nFirstSideIndex; i < pNewBrush->m_nFirstSideIndex + pNewBrush->m_nNumSides; ++ i )
	{
		MapBrushSide_t *pSide = &pEntityLoadingInfo->m_pMapFile->GetBrushSides()[i];
		if ( pSide->m_nDisplacementIndex != INVALID_DISPLACEMENT_INDEX )
		{
			bHasDisplacements = true;

			CMapDisplacement *pDisplacement = &pEntityLoadingInfo->m_pMapFile->GetDisplacements()[pSide->m_nDisplacementIndex];
			if ( nContainingEntityIndex != 0 )
			{
				pEntityLoadingInfo->m_pMapFile->ReportParseError( "Displacements not supported on entities." );
			}
			if ( pSide->m_Polygon.m_Points.Count() != 4 )
			{
				pEntityLoadingInfo->m_pMapFile->ReportParseError( "Displacement faces must have 4 sides." );
			}

			pDisplacement->m_nOriginalBrushSide = i;
			pDisplacement->m_ContentsFlags = pNewBrush->m_ContentsFlags;
		}
	}

	if ( bHasDisplacements )
	{
		// This brush has displacements, don't add it to the world
		pEntityLoadingInfo->m_pMapFile->DeallocateLastBrush();
		return ChunkFile_Ok;
	}

	++ pEntityLoadingInfo->m_pEntity->m_nNumBrushes;

	return result;
}

//-----------------------------------------------------------------------------
// Called by the CChunkFile parser for each CSG brush side in a VMF file.
//-----------------------------------------------------------------------------
ChunkFileResult_t CSimpleMapFile::SideChunkHandler( CChunkFile *pFile, void *pData )
{
	BrushSideLoadingInfo_t *pBrushSideLoadingInfo = ( BrushSideLoadingInfo_t * )pData;
	MapBrushSide_t *pNewBrushSide = pBrushSideLoadingInfo->m_pMapFile->AllocateNewBrushSide();
	
	Assert( pBrushSideLoadingInfo->m_pBrushSide == NULL );
	// This is only safe because no new brush sides will be allocated during the scope of this function,
	// thereby eliminating any chance that the pointer will be invalidated if the map's brush side array grows.
	pBrushSideLoadingInfo->m_pBrushSide = pNewBrushSide;
	
	CChunkHandlerMap sideChunkHandlers;
	// We don't support this but we should report an error if it is encountered.
	sideChunkHandlers.AddHandler( "dispinfo", CSimpleMapFile::DispInfoChunkHandler, pBrushSideLoadingInfo );

	pFile->PushHandlers(&sideChunkHandlers);
	ChunkFileResult_t result = pFile->ReadChunk( CSimpleMapFile::SideKeyHandler, pBrushSideLoadingInfo );
	pFile->PopHandlers();

	if ( result != ChunkFile_Ok )
	{
		pBrushSideLoadingInfo->m_pMapFile->ReportParseError( "Error parsing brush side keys." );
		return result;
	}

	pNewBrushSide->m_ContentsFlags |= pBrushSideLoadingInfo->m_BaseContentsFlags;
	
	// Also, a flag can be used to force all structural brushes to detail
	if ( pBrushSideLoadingInfo->m_pMapFile->m_InstanceFlags & CONVERT_STRUCTURAL_TO_DETAIL )
	{
		pNewBrushSide->m_ContentsFlags |= CONTENTS_DETAIL;
	}

	// Player-clip & monster-clip are non-solid/no-draw brushes
	if ( pNewBrushSide->m_ContentsFlags & ( CONTENTS_PLAYERCLIP | CONTENTS_MONSTERCLIP ) )
	{
		pNewBrushSide->m_ContentsFlags |= CONTENTS_DETAIL;
	}

	// If the object does not have visible contents or player/monster clip properties, make it solid.
	if ( !( pNewBrushSide->m_ContentsFlags & ( ALL_VISIBLE_CONTENTS | CONTENTS_PLAYERCLIP | CONTENTS_MONSTERCLIP) ) )
	{
		pNewBrushSide->m_ContentsFlags |= CONTENTS_SOLID;
	}

	// Hints and skips have no contents
	if ( pNewBrushSide->m_SurfaceFlags & ( SURF_HINT | SURF_SKIP ) )
	{
		pNewBrushSide->m_ContentsFlags = CONTENTS_EMPTY;
	}

	pNewBrushSide->m_nPlaneIndex = pBrushSideLoadingInfo->m_pMapFile->m_PlaneHash.FindPlaneIndex( pBrushSideLoadingInfo->m_vPlanePoints );
	
	int i;
	for ( i = 0; i < pBrushSideLoadingInfo->m_pBrush->m_nNumSides; ++ i )
	{
		MapBrushSide_t *pExistingBrushSide = &pBrushSideLoadingInfo->m_pMapFile->m_BrushSides[pBrushSideLoadingInfo->m_pBrush->m_nFirstSideIndex + i];
		if ( pExistingBrushSide->m_nPlaneIndex == pNewBrushSide->m_nPlaneIndex ||
			 pExistingBrushSide->m_nPlaneIndex == (pNewBrushSide->m_nPlaneIndex ^ 1 ) )
		{
			Log_Warning( LOG_VBSP2, "Duplicate or mirrored plane.\n" );
		}
	}

	if ( i == pBrushSideLoadingInfo->m_pBrush->m_nNumSides )
	{
		MapBrushTexture_t *pBrushTexture = pBrushSideLoadingInfo->m_pMapFile->AllocateNewBrushTexture();
		*pBrushTexture = pBrushSideLoadingInfo->m_Texture;
		pNewBrushSide->m_nTextureInfoIndex = pBrushSideLoadingInfo->m_pMapFile->GetTextureInfoForBrushTexture( 
			pBrushTexture, 
			vec3_origin );			
		++ pBrushSideLoadingInfo->m_pBrush->m_nNumSides;
	}

	// Clear this out so we don't end up with a potentially stale brush side pointer
	pBrushSideLoadingInfo->m_pBrushSide = NULL;

	return result;
}

//-----------------------------------------------------------------------------
// Called by the CChunkFile parser for each displacement info.
//-----------------------------------------------------------------------------
ChunkFileResult_t CSimpleMapFile::DispInfoChunkHandler( CChunkFile *pFile, void *pData )
{
	BrushSideLoadingInfo_t *pBrushSideLoadingInfo = ( BrushSideLoadingInfo_t * ) pData;
	DisplacementLoadingInfo_t displacementLoadingInfo = { 0 };

	displacementLoadingInfo.m_pMapFile = pBrushSideLoadingInfo->m_pMapFile;
	displacementLoadingInfo.m_pDisplacement = pBrushSideLoadingInfo->m_pMapFile->AllocateNewDisplacement();
	displacementLoadingInfo.m_pDisplacement->m_nFlags = 0;

	CChunkHandlerMap dispInfoChunkHandlers;
	dispInfoChunkHandlers.AddHandler( "normals", CSimpleMapFile::DisplacementNormalsChunkHandler, &displacementLoadingInfo );
	dispInfoChunkHandlers.AddHandler( "distances", CSimpleMapFile::DisplacementDistancesChunkHandler, &displacementLoadingInfo );
	dispInfoChunkHandlers.AddHandler( "offsets", CSimpleMapFile::DisplacementOffsetsChunkHandler, &displacementLoadingInfo );
	dispInfoChunkHandlers.AddHandler( "alphas", CSimpleMapFile::DisplacementAlphasChunkHandler, &displacementLoadingInfo );
	dispInfoChunkHandlers.AddHandler( "triangle_tags", CSimpleMapFile::DisplacementTriangleTagsChunkHandler, &displacementLoadingInfo );
	dispInfoChunkHandlers.AddHandler( "multiblend", CSimpleMapFile::DisplacementMultiBlendChunkHandler, &displacementLoadingInfo );

	Assert( MAX_MULTIBLEND_CHANNELS == 4 );
	dispInfoChunkHandlers.AddHandler( "multiblend_color_0", CSimpleMapFile::DisplacementMultiBlendColor0, &displacementLoadingInfo );
	dispInfoChunkHandlers.AddHandler( "multiblend_color_1", CSimpleMapFile::DisplacementMultiBlendColor1, &displacementLoadingInfo );
	dispInfoChunkHandlers.AddHandler( "multiblend_color_2", CSimpleMapFile::DisplacementMultiBlendColor2, &displacementLoadingInfo );
	dispInfoChunkHandlers.AddHandler( "multiblend_color_3", CSimpleMapFile::DisplacementMultiBlendColor3, &displacementLoadingInfo );

	pFile->PushHandlers( &dispInfoChunkHandlers );
	ChunkFileResult_t result = pFile->ReadChunk( CSimpleMapFile::DisplacementKeyHandler, &displacementLoadingInfo );
	pFile->PopHandlers();

	if ( result != ChunkFile_Ok )
	{
		pBrushSideLoadingInfo->m_pMapFile->ReportParseError( "Error parsing displacement info." );
		return result;
	}

	pBrushSideLoadingInfo->m_pBrushSide->m_nDisplacementIndex = pBrushSideLoadingInfo->m_pMapFile->GetDisplacementCount() - 1;

	return ChunkFile_Ok;
}

//-----------------------------------------------------------------------------
// Called by the CChunkFile parser for each connection in an entity.
//-----------------------------------------------------------------------------
ChunkFileResult_t CSimpleMapFile::ConnectionsChunkHandler( CChunkFile *pFile, void *pData )
{
	CChunkHandlerMap connectionsChunkHandlers;
	
	pFile->PushHandlers( &connectionsChunkHandlers );
	ChunkFileResult_t result = pFile->ReadChunk( CSimpleMapFile::ConnectionsKeyHandler, pData );
	pFile->PopHandlers();

	return result;
}

//-----------------------------------------------------------------------------
// Called by the CChunkFile parser for each key-value property in an entity.
//-----------------------------------------------------------------------------
ChunkFileResult_t CSimpleMapFile::EntityKeyHandler( const char *pKey, const char *pValue, void *pData )
{
	EntityLoadingInfo_t *pEntityLoadingInfo = (EntityLoadingInfo_t *)pData;

	if ( Q_stricmp( pKey, "classname" ) == 0 )
	{
		if ( Q_stricmp( pValue, "func_detail" ) == 0 )
		{
			pEntityLoadingInfo->m_BaseContentsFlags = CONTENTS_DETAIL;
		}
		else if ( Q_stricmp( pValue, "func_instance_parms" ) == 0 )
		{
			// func_instance_parms are only used in hammer; throw away all associated data but do not warn
			return ChunkFile_NotHandled;
		}
		else if (
			Q_stricmp( pValue, "func_viscluster" ) == 0 ||
			Q_stricmp( pValue, "func_ladder" ) == 0 ||
			Q_stricmp( pValue, "func_simpleladder" ) == 0 ||
			Q_stricmp( pValue, "func_envcubemap" ) == 0 ||
			Q_stricmp( pValue, "test_sidelist" ) == 0 ||
			Q_stricmp( pValue, "info_overlay" ) == 0 ||
			Q_stricmp( pValue, "info_overlay_transition" ) == 0 ||
			Q_stricmp( pValue, "info_no_dynamic_shadow" ) == 0 ||
			Q_strnicmp( pValue, "func_areaportal", Q_strlen( "func_areaportal" ) ) == 0 )
		{
			Log_Warning( LOG_VBSP2, "Entity type not supported: %s.\n", pValue );
			return ChunkFile_NotHandled;
		}
	}
	else if ( Q_stricmp( pKey, "origin" ) == 0 )
	{
		int nRead = sscanf( pValue, "%f %f %f", 
			&pEntityLoadingInfo->m_pEntity->m_vOrigin.x, &pEntityLoadingInfo->m_pEntity->m_vOrigin.y, &pEntityLoadingInfo->m_pEntity->m_vOrigin.z );

		if (nRead != 3)
		{
			pEntityLoadingInfo->m_pMapFile->ReportParseError( "Entity origin malformed." );
			return ChunkFile_Fail;
		}
	}
	else if ( Q_stricmp( pKey, "id" ) == 0 )
	{
		pKey = "hammerid";
		int nID = atoi( pValue );
		if ( nID > pEntityLoadingInfo->m_pMapFile->m_nHighestID )
		{
			pEntityLoadingInfo->m_pMapFile->m_nHighestID = nID;
		}
	}
	else if ( Q_stricmp( pKey, "mapversion" ) == 0 )
	{
		pEntityLoadingInfo->m_pMapFile->m_nMapRevision = atoi( pValue );
	}

	MapEntityKeyValuePair_t *pPair = pEntityLoadingInfo->m_pMapFile->AllocateNewKeyValuePair();
	pPair->m_pKey = pEntityLoadingInfo->m_pMapFile->m_KeyValueStringPool.Allocate( pKey );
	pPair->m_pValue = pEntityLoadingInfo->m_pMapFile->m_KeyValueStringPool.Allocate( pValue );
	++ pEntityLoadingInfo->m_pEntity->m_nNumKVPairs;

	return ChunkFile_Ok;
}

//-----------------------------------------------------------------------------
// Called by the CChunkFile parser for each key-value property in a brush.
//-----------------------------------------------------------------------------
ChunkFileResult_t CSimpleMapFile::SolidKeyHandler( const char *pKey, const char *pValue, void *pData )
{
	return ChunkFile_Ok;
}

//-----------------------------------------------------------------------------
// Called by the CChunkFile parser for each key-value property in a brush side.
//-----------------------------------------------------------------------------
ChunkFileResult_t CSimpleMapFile::SideKeyHandler( const char *pKey, const char *pValue, void *pData )
{
	BrushSideLoadingInfo_t *pBrushSideLoadingInfo = ( BrushSideLoadingInfo_t * )pData;
	const int DEFAULT_WORLD_UNITS_PER_LUXEL = 16;

	if ( Q_stricmp( pKey, "plane" ) == 0 )
	{
		int nRead = sscanf( pValue, "(%f %f %f) (%f %f %f) (%f %f %f)",
			&pBrushSideLoadingInfo->m_vPlanePoints[0].x, &pBrushSideLoadingInfo->m_vPlanePoints[0].y, &pBrushSideLoadingInfo->m_vPlanePoints[0].z,
			&pBrushSideLoadingInfo->m_vPlanePoints[1].x, &pBrushSideLoadingInfo->m_vPlanePoints[1].y, &pBrushSideLoadingInfo->m_vPlanePoints[1].z,
			&pBrushSideLoadingInfo->m_vPlanePoints[2].x, &pBrushSideLoadingInfo->m_vPlanePoints[2].y, &pBrushSideLoadingInfo->m_vPlanePoints[2].z);

		if (nRead != 9)
		{
			pBrushSideLoadingInfo->m_pMapFile->ReportParseError( "Plane definition malformed." );
			return ChunkFile_Fail;
		}
	}
	else if ( Q_stricmp( pKey, "material" ) == 0 )
	{
		Q_strcpy( pBrushSideLoadingInfo->m_Texture.m_MaterialName, pValue );
		MaterialInfo_t *pMaterialInfo = pBrushSideLoadingInfo->m_pMapFile->FindMaterialInfo( pBrushSideLoadingInfo->m_Texture.m_MaterialName );
		pBrushSideLoadingInfo->m_pBrushSide->m_ContentsFlags = pMaterialInfo->m_ContentsFlags;
		pBrushSideLoadingInfo->m_pBrushSide->m_SurfaceFlags = pMaterialInfo->m_SurfaceFlags;
		pBrushSideLoadingInfo->m_Texture.m_SurfaceFlags = pMaterialInfo->m_SurfaceFlags;
		pBrushSideLoadingInfo->m_Texture.m_flLightmapWorldUnitsPerLuxel = DEFAULT_WORLD_UNITS_PER_LUXEL;
	}
	else if ( Q_stricmp( pKey, "uaxis" ) == 0 )
	{
		int nRead = sscanf( pValue, "[%f %f %f %f] %f", 
			&pBrushSideLoadingInfo->m_Texture.m_vUAxis.x, &pBrushSideLoadingInfo->m_Texture.m_vUAxis.y, &pBrushSideLoadingInfo->m_Texture.m_vUAxis.z,
			&pBrushSideLoadingInfo->m_Texture.m_flShift[0], &pBrushSideLoadingInfo->m_Texture.m_flTextureWorldUnitsPerTexel[0] );

		if ( nRead != 5 )
		{
			pBrushSideLoadingInfo->m_pMapFile->ReportParseError( "U axis definition malformed." );
			return ChunkFile_Fail;
		}
	}
	else if ( Q_stricmp( pKey, "vaxis" ) == 0 )
	{
		int nRead = sscanf( pValue, "[%f %f %f %f] %f", 
			&pBrushSideLoadingInfo->m_Texture.m_vVAxis.x, &pBrushSideLoadingInfo->m_Texture.m_vVAxis.y, &pBrushSideLoadingInfo->m_Texture.m_vVAxis.z,
			&pBrushSideLoadingInfo->m_Texture.m_flShift[1], &pBrushSideLoadingInfo->m_Texture.m_flTextureWorldUnitsPerTexel[1] );

		if ( nRead != 5 )
		{
			pBrushSideLoadingInfo->m_pMapFile->ReportParseError( "V axis definition malformed." );
			return ChunkFile_Fail;
		}
	}
	else if ( Q_stricmp( pKey, "contents" ) == 0 )
	{
		pBrushSideLoadingInfo->m_pBrushSide->m_ContentsFlags |= atoi( pValue );
	}
	else if ( Q_stricmp( pKey, "lightmapscale" ) == 0 )
	{
		int nWorldUnitsPerLuxel = atoi( pValue );
		if ( nWorldUnitsPerLuxel <= 0 )
		{
			Log_Warning( LOG_VBSP2, "Invalid 'lightmapscale' specified (%s); must be >= 1.", pValue );
			nWorldUnitsPerLuxel = DEFAULT_WORLD_UNITS_PER_LUXEL;
		}
		
		pBrushSideLoadingInfo->m_Texture.m_flLightmapWorldUnitsPerLuxel = ( float )nWorldUnitsPerLuxel;
	}
	else if ( Q_stricmp( pKey, "contents" ) == 0 )
	{
		pBrushSideLoadingInfo->m_pBrushSide->m_ContentsFlags |= atoi( pValue );
	}
	else if ( Q_stricmp( pKey, "flags" ) == 0 )
	{	
		pBrushSideLoadingInfo->m_Texture.m_SurfaceFlags |= atoi( pValue );
		pBrushSideLoadingInfo->m_pBrushSide->m_SurfaceFlags = pBrushSideLoadingInfo->m_Texture.m_SurfaceFlags;
	}
	else if ( Q_stricmp( pKey, "smoothing_groups" ) == 0 )
	{
		// Ignored for now
	}
	else if ( Q_stricmp( pKey, "id" ) == 0 )
	{
		// Ignored for now
	}

	return ChunkFile_Ok;
}

ChunkFileResult_t CSimpleMapFile::DisplacementKeyHandler( const char *pKey, const char *pValue, void *pData )
{
	DisplacementLoadingInfo_t *pDisplacementLoadingInfo = ( DisplacementLoadingInfo_t * )pData;

	if ( Q_stricmp( pKey, "power" ) == 0 )
	{
		int nPower = atoi( pValue );
		pDisplacementLoadingInfo->m_pDisplacement->m_nPower = nPower;
		if ( nPower < MIN_MAP_DISP_POWER || nPower > MAX_MAP_DISP_POWER )
		{
			pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Invalid displacement power." );
			return ChunkFile_Fail;
		}
		pDisplacementLoadingInfo->m_pDisplacement->m_Vertices.SetCount( NUM_DISP_POWER_VERTS( nPower ) );
		pDisplacementLoadingInfo->m_pDisplacement->m_TriangleTags.SetCount( NUM_DISP_POWER_TRIS( nPower ) );
	}
	else if( Q_stricmp( pKey, "flags" ) == 0 )
	{
		pDisplacementLoadingInfo->m_pDisplacement->m_nFlags = atoi( pValue );
	}
	else if ( Q_stricmp( pKey, "startposition" ) == 0 )
	{
		int nRead = sscanf( pValue, "[%f %f %f]", 
			&pDisplacementLoadingInfo->m_pDisplacement->m_vStartPosition.x, 
			&pDisplacementLoadingInfo->m_pDisplacement->m_vStartPosition.y,
			&pDisplacementLoadingInfo->m_pDisplacement->m_vStartPosition.z );

		if ( nRead != 3 )
		{
			pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Start position definition malformed." );
			return ChunkFile_Fail;
		}
	}

	return(ChunkFile_Ok);
}

ChunkFileResult_t CSimpleMapFile::DisplacementNormalsChunkHandler( CChunkFile *pFile, void *pData )
{
	return pFile->ReadChunk( DisplacementNormalsKeyHandler, pData );
}

ChunkFileResult_t CSimpleMapFile::DisplacementNormalsKeyHandler( const char *pKey, const char *pValue, void *pData )
{
	DisplacementLoadingInfo_t *pDisplacementLoadingInfo = ( DisplacementLoadingInfo_t * )pData;

	if ( !pDisplacementLoadingInfo->m_pDisplacement->AreVerticesAllocated() )
	{
		pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Vertices for displacement not allocated." );
		return ChunkFile_Fail;
	}

	if ( Q_strnicmp( pKey, "row", 3 ) == 0 )
	{
		char valueBuf[MAX_KEYVALUE_LEN];
		Q_strncpy( valueBuf, pValue, MAX_KEYVALUE_LEN );
		
		int nColumns = ( 1 << pDisplacementLoadingInfo->m_pDisplacement->m_nPower ) + 1;
		// the row index is immediately after the word "row"
		int nRow = atoi( pKey + 3 );

		if ( nRow >= nColumns )
		{
			pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Too many rows for displacement normals." );
			return ChunkFile_Fail;
		}

		char *pVal0 = strtok( valueBuf, " " );
		char *pVal1 = strtok( NULL, " " );
		char *pVal2 = strtok( NULL, " " );

		int nIndex = nRow * nColumns;
		while ( pVal0 != NULL && pVal1 != NULL && pVal2 != NULL )
		{
			if ( nIndex >= ( nRow + 1 ) * nColumns )
			{
				pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Too many elements in displacement normal row." );
				return ChunkFile_Fail;
			}

			pDisplacementLoadingInfo->m_pDisplacement->m_Vertices[nIndex].m_vNormal.x = ( float )atof( pVal0 );
			pDisplacementLoadingInfo->m_pDisplacement->m_Vertices[nIndex].m_vNormal.y = ( float )atof( pVal1 );
			pDisplacementLoadingInfo->m_pDisplacement->m_Vertices[nIndex].m_vNormal.z = ( float )atof( pVal2 );

			pVal0 = strtok( NULL, " " );
			pVal1 = strtok( NULL, " " );
			pVal2 = strtok( NULL, " " );
			++ nIndex;
		}
	}

	return ChunkFile_Ok;
}

ChunkFileResult_t CSimpleMapFile::DisplacementDistancesChunkHandler( CChunkFile *pFile, void *pData )
{
	return pFile->ReadChunk( DisplacementDistancesKeyHandler, pData );
}

ChunkFileResult_t CSimpleMapFile::DisplacementDistancesKeyHandler( const char *pKey, const char *pValue, void *pData )
{
	DisplacementLoadingInfo_t *pDisplacementLoadingInfo = ( DisplacementLoadingInfo_t * )pData;

	if ( !pDisplacementLoadingInfo->m_pDisplacement->AreVerticesAllocated() )
	{
		pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Vertices for displacement not allocated." );
		return ChunkFile_Fail;
	}

	if ( Q_strnicmp( pKey, "row", 3 ) == 0 )
	{
		char valueBuf[MAX_KEYVALUE_LEN];
		Q_strncpy( valueBuf, pValue, MAX_KEYVALUE_LEN );

		int nColumns = ( 1 << pDisplacementLoadingInfo->m_pDisplacement->m_nPower ) + 1;
		// the row index is immediately after the word "row"
		int nRow = atoi( pKey + 3 );

		if ( nRow >= nColumns )
		{
			pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Too many rows for displacement distances." );
			return ChunkFile_Fail;
		}

		char *pVal0 = strtok( valueBuf, " " );

		int nIndex = nRow * nColumns;
		while ( pVal0 != NULL )
		{
			if ( nIndex >= ( nRow + 1 ) * nColumns )
			{
				pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Too many elements in displacement distance row." );
				return ChunkFile_Fail;
			}

			pDisplacementLoadingInfo->m_pDisplacement->m_Vertices[nIndex].m_flDistance = ( float )atof( pVal0 );
			pVal0 = strtok( NULL, " " );
			++ nIndex;
		}
	}

	return ChunkFile_Ok;
}

ChunkFileResult_t CSimpleMapFile::DisplacementOffsetsChunkHandler( CChunkFile *pFile, void *pData )
{
	return pFile->ReadChunk( DisplacementOffsetsKeyHandler, pData );
}

ChunkFileResult_t CSimpleMapFile::DisplacementOffsetsKeyHandler( const char *pKey, const char *pValue, void *pData )
{
	DisplacementLoadingInfo_t *pDisplacementLoadingInfo = ( DisplacementLoadingInfo_t * )pData;

	if ( !pDisplacementLoadingInfo->m_pDisplacement->AreVerticesAllocated() )
	{
		pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Vertices for displacement not allocated." );
		return ChunkFile_Fail;
	}

	if ( Q_strnicmp( pKey, "row", 3 ) == 0 )
	{
		char valueBuf[MAX_KEYVALUE_LEN];
		Q_strncpy( valueBuf, pValue, MAX_KEYVALUE_LEN );

		int nColumns = ( 1 << pDisplacementLoadingInfo->m_pDisplacement->m_nPower ) + 1;
		// the row index is immediately after the word "row"
		int nRow = atoi( pKey + 3 );

		if ( nRow >= nColumns )
		{
			pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Too many rows for displacement offsets." );
			return ChunkFile_Fail;
		}

		char *pVal0 = strtok( valueBuf, " " );
		char *pVal1 = strtok( NULL, " " );
		char *pVal2 = strtok( NULL, " " );

		int nIndex = nRow * nColumns;
		while ( pVal0 != NULL && pVal1 != NULL && pVal2 != NULL )
		{
			if ( nIndex >= ( nRow + 1 ) * nColumns )
			{
				pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Too many elements in displacement offset row." );
				return ChunkFile_Fail;
			}

			pDisplacementLoadingInfo->m_pDisplacement->m_Vertices[nIndex].m_vOffset.x = ( float )atof( pVal0 );
			pDisplacementLoadingInfo->m_pDisplacement->m_Vertices[nIndex].m_vOffset.y = ( float )atof( pVal1 );
			pDisplacementLoadingInfo->m_pDisplacement->m_Vertices[nIndex].m_vOffset.z = ( float )atof( pVal2 );

			pVal0 = strtok( NULL, " " );
			pVal1 = strtok( NULL, " " );
			pVal2 = strtok( NULL, " " );
			++ nIndex;
		}
	}

	return ChunkFile_Ok;
}

ChunkFileResult_t CSimpleMapFile::DisplacementAlphasChunkHandler( CChunkFile *pFile, void *pData )
{
	return pFile->ReadChunk( DisplacementAlphasKeyHandler, pData );
}

ChunkFileResult_t CSimpleMapFile::DisplacementAlphasKeyHandler( const char *pKey, const char *pValue, void *pData )
{
	DisplacementLoadingInfo_t *pDisplacementLoadingInfo = ( DisplacementLoadingInfo_t * )pData;

	if ( !pDisplacementLoadingInfo->m_pDisplacement->AreVerticesAllocated() )
	{
		pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Vertices for displacement not allocated." );
		return ChunkFile_Fail;
	}

	if ( Q_strnicmp( pKey, "row", 3 ) == 0 )
	{
		char valueBuf[MAX_KEYVALUE_LEN];
		Q_strncpy( valueBuf, pValue, MAX_KEYVALUE_LEN );

		int nColumns = ( 1 << pDisplacementLoadingInfo->m_pDisplacement->m_nPower ) + 1;
		// the row index is immediately after the word "row"
		int nRow = atoi( pKey + 3 );

		if ( nRow >= nColumns )
		{
			pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Too many rows for displacement alpha." );
			return ChunkFile_Fail;
		}

		char *pVal0 = strtok( valueBuf, " " );

		int nIndex = nRow * nColumns;
		while ( pVal0 != NULL )
		{
			if ( nIndex >= ( nRow + 1 ) * nColumns )
			{
				pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Too many elements in displacement alpha row." );
				return ChunkFile_Fail;
			}

			pDisplacementLoadingInfo->m_pDisplacement->m_Vertices[nIndex].m_flAlpha = ( float )atof( pVal0 );
			pVal0 = strtok( NULL, " " );
			++ nIndex;
		}
	}

	return ChunkFile_Ok;
}

ChunkFileResult_t CSimpleMapFile::DisplacementTriangleTagsChunkHandler( CChunkFile *pFile, void *pData )
{
	return pFile->ReadChunk( DisplacementTriangleTagsKeyHandler, pData );
}

ChunkFileResult_t CSimpleMapFile::DisplacementTriangleTagsKeyHandler( const char *pKey, const char *pValue, void *pData )
{
	DisplacementLoadingInfo_t *pDisplacementLoadingInfo = ( DisplacementLoadingInfo_t * )pData;

	if ( !pDisplacementLoadingInfo->m_pDisplacement->AreVerticesAllocated() )
	{
		pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Vertices for displacement not allocated." );
		return ChunkFile_Fail;
	}

	if ( Q_strnicmp( pKey, "row", 3 ) == 0 )
	{
		char valueBuf[MAX_KEYVALUE_LEN];
		Q_strncpy( valueBuf, pValue, MAX_KEYVALUE_LEN );

		int nColumns = 1 << pDisplacementLoadingInfo->m_pDisplacement->m_nPower;
		// the row index is immediately after the word "row"
		int nRow = atoi( pKey + 3 );

		if ( nRow >= nColumns )
		{
			pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Too many rows for displacement triangle tags." );
			return ChunkFile_Fail;
		}

		char *pVal0 = strtok( valueBuf, " " );

		int nIndex = nRow * nColumns * 2;

		while ( pVal0 != NULL )
		{
			if ( nIndex >= ( nRow + 1 ) * nColumns * 2 )
			{
				pDisplacementLoadingInfo->m_pMapFile->ReportParseError( "Too many elements in displacement triangle tags row." );
				return ChunkFile_Fail;
			}

			unsigned short nTriangleTags = ( unsigned short )atoi( pVal0 );
			
			bool bWalkable = ( ( nTriangleTags & COREDISPTRI_TAG_WALKABLE ) != 0 );
			if ( ( ( nTriangleTags & COREDISPTRI_TAG_FORCE_WALKABLE_BIT ) != 0 ) )
			{
				bWalkable = ( ( nTriangleTags & COREDISPTRI_TAG_FORCE_WALKABLE_VAL ) != 0 );
			}

			bool bBuildable = ( ( nTriangleTags & COREDISPTRI_TAG_BUILDABLE ) != 0 );
			if ( ( ( nTriangleTags & COREDISPTRI_TAG_FORCE_BUILDABLE_BIT ) != 0 ) )
			{
				bBuildable = ( ( nTriangleTags & COREDISPTRI_TAG_FORCE_BUILDABLE_VAL ) != 0 );
			}

			nTriangleTags = 0;
			if ( bWalkable )
			{
				nTriangleTags |= DISPTRI_TAG_WALKABLE;
			}

			if ( bBuildable )
			{
				nTriangleTags |= DISPTRI_TAG_BUILDABLE;
			}		

			pDisplacementLoadingInfo->m_pDisplacement->m_TriangleTags[nIndex] = nTriangleTags;
			pVal0 = strtok( NULL, " " );
			++ nIndex;
		}
	}

	return ChunkFile_Ok;
}

ChunkFileResult_t CSimpleMapFile::DisplacementMultiBlendChunkHandler( CChunkFile *pFile, void *pData )
{
	DisplacementLoadingInfo_t *pDisplacementLoadingInfo = ( DisplacementLoadingInfo_t * )pData;
	pDisplacementLoadingInfo->m_pDisplacement->m_nFlags |= DISP_INFO_FLAG_HAS_MULTIBLEND;

	return pFile->ReadChunk( DisplacementMultiBlendKeyHandler, pData );
}

ChunkFileResult_t CSimpleMapFile::DisplacementMultiBlendKeyHandler( const char *pKey, const char *pValue, void *pData )
{
	DisplacementLoadingInfo_t *pDisplacementLoadingInfo = ( DisplacementLoadingInfo_t * )pData;

	if ( !strnicmp( pKey, "row", 3 ) )
	{
		char szBuf[MAX_KEYVALUE_LEN];
		strcpy( szBuf, pValue );

		int nCols = ( 1 << pDisplacementLoadingInfo->m_pDisplacement->m_nPower ) + 1;
		int nRow = atoi( &pKey[3] );

		char *pszNext = strtok( szBuf, " " );

		int nIndex = nRow * nCols;

		while ( pszNext != NULL )
		{
			Vector4D vMultiBlend;

			vMultiBlend.x = ( float )atof( pszNext );
			pszNext = strtok(NULL, " ");
			vMultiBlend.y = ( float )atof( pszNext );
			pszNext = strtok(NULL, " ");
			vMultiBlend.z = ( float )atof( pszNext );
			pszNext = strtok(NULL, " ");
			vMultiBlend.w = ( float )atof( pszNext );
			pszNext = strtok(NULL, " ");

			pDisplacementLoadingInfo->m_pDisplacement->m_Vertices[nIndex].m_vMultiBlend = vMultiBlend;

			++ nIndex;
		}
	}

	return ChunkFile_Ok;
}

ChunkFileResult_t CSimpleMapFile::DisplacementMultiBlendColor0( CChunkFile *pFile, void *pData )
{
	( ( DisplacementLoadingInfo_t * )pData )->m_nMultiBlendColorChannel = 0;
	
	return pFile->ReadChunk( DisplacementMultiBlendColorKeyHandler, pData );
}

ChunkFileResult_t CSimpleMapFile::DisplacementMultiBlendColor1( CChunkFile *pFile, void *pData )
{
	( ( DisplacementLoadingInfo_t * )pData )->m_nMultiBlendColorChannel = 1;

	return pFile->ReadChunk( DisplacementMultiBlendColorKeyHandler, pData );
}

ChunkFileResult_t CSimpleMapFile::DisplacementMultiBlendColor2( CChunkFile *pFile, void *pData )
{
	( ( DisplacementLoadingInfo_t * )pData )->m_nMultiBlendColorChannel = 2;

	return pFile->ReadChunk( DisplacementMultiBlendColorKeyHandler, pData );
}

ChunkFileResult_t CSimpleMapFile::DisplacementMultiBlendColor3( CChunkFile *pFile, void *pData )
{
	( ( DisplacementLoadingInfo_t * )pData )->m_nMultiBlendColorChannel = 3;

	return pFile->ReadChunk( DisplacementMultiBlendColorKeyHandler, pData );
}

ChunkFileResult_t CSimpleMapFile::DisplacementMultiBlendColorKeyHandler( const char *pKey, const char *pValue, void *pData )
{
	DisplacementLoadingInfo_t *pDisplacementLoadingInfo = ( DisplacementLoadingInfo_t * )pData;

	if ( !strnicmp( pKey, "row", 3 ) )
	{
		char szBuf[MAX_KEYVALUE_LEN];
		strcpy( szBuf, pValue );

		int nCols = ( 1 << pDisplacementLoadingInfo->m_pDisplacement->m_nPower ) + 1;
		int nRow = atoi( &pKey[3] );

		char *pszNext = strtok( szBuf, " " );

		int nIndex = nRow * nCols;

		while ( pszNext != NULL )
		{
			Vector	vMultiBlendColor;

			vMultiBlendColor.x = ( float )atof( pszNext );
			pszNext = strtok(NULL, " ");
			vMultiBlendColor.y = ( float )atof( pszNext );
			pszNext = strtok(NULL, " ");
			vMultiBlendColor.z = ( float )atof( pszNext );
			pszNext = strtok(NULL, " ");

			pDisplacementLoadingInfo->m_pDisplacement->m_Vertices[nIndex].m_vMultiBlendColors[pDisplacementLoadingInfo->m_nMultiBlendColorChannel] = vMultiBlendColor;

			++ nIndex;
		}
	}

	return ChunkFile_Ok;
}


//-----------------------------------------------------------------------------
// Called by the CChunkFile parser for each key-value property in a connection.
//-----------------------------------------------------------------------------
ChunkFileResult_t CSimpleMapFile::ConnectionsKeyHandler( const char *pKey, const char *pValue, void *pData )
{
	EntityLoadingInfo_t *pEntityLoadingInfo = (EntityLoadingInfo_t *)pData;

	MapEntityKeyValuePair_t *pPair = pEntityLoadingInfo->m_pMapFile->AllocateNewKeyValuePair();
	pPair->m_pKey = pEntityLoadingInfo->m_pMapFile->m_KeyValueStringPool.Allocate( pKey );
	pPair->m_pValue = pEntityLoadingInfo->m_pMapFile->m_KeyValueStringPool.Allocate( pValue );
	pPair->m_bIsConnection = true;
	++ pEntityLoadingInfo->m_pEntity->m_nNumKVPairs;

	return ChunkFile_Ok;
}

// Disabling the following warning because this gnarly legacy code
// causes it all over the place:
// warning C4706: assignment within conditional expression
#pragma warning( disable : 4706 )

//-----------------------------------------------------------------------------
// This long function was taken from the original VBSP utility (textures.cpp)
// It is responsible for querying the material system for the presence of
// known variables on a given named material. The presence/values of these 
// variables result in certain flags being set on any brush side with that
// given texture assigned to it (CONTENTS_* and SURF_* flags, specifically)
//-----------------------------------------------------------------------------
CSimpleMapFile::MaterialInfo_t *CSimpleMapFile::FindMaterialInfo( const char *pName )
{
	int		i;
	MaterialSystemMaterial_t matID;
	const char *propVal, *propVal2;
	int opacity;
	bool found;

	for (i=0 ; i<m_MaterialInfos.Count(); i++)
	{
		if ( Q_stricmp( pName, m_MaterialInfos[i].m_Name ) == 0 )
		{
			return &m_MaterialInfos[i];
		}
	}

	m_MaterialInfos.AddToTail();
	strcpy (m_MaterialInfos[i].m_Name, pName);

	m_MaterialInfos[i].m_SurfaceFlags = 0;
	m_MaterialInfos[i].m_ContentsFlags = 0;

	matID = FindMaterial( pName, &found, true );
	if( matID == MATERIAL_NOT_FOUND || !found )
	{
		Log_Warning( LOG_VBSP2, "Material not found!: %s\n", pName );
		return 0;
	}		

	// HANDLE ALL OF THE STUFF THAT ISN'T RENDERED WITH THE MATERIAL THAT IS ON IT.

	// handle sky
	if( ( propVal = GetMaterialVar( matID, "%compileSky" ) ) &&
		StringIsTrue( propVal ) )
	{
		m_MaterialInfos[i].m_SurfaceFlags |= SURF_SKY | SURF_NOLIGHT;
	}
	else if( ( propVal = GetMaterialVar( matID, "%compile2DSky" ) ) &&
		StringIsTrue( propVal ) )
	{
		m_MaterialInfos[i].m_SurfaceFlags |= SURF_SKY | SURF_SKY2D | SURF_NOLIGHT;
	}
	// handle hint brushes
	else if ( ( propVal = GetMaterialVar( matID, "%compileHint" ) ) &&
		StringIsTrue( propVal ) )
	{
		m_MaterialInfos[i].m_SurfaceFlags |= SURF_NODRAW | SURF_NOLIGHT | SURF_HINT;
	}
	// handle skip faces
	else if ( ( propVal = GetMaterialVar( matID, "%compileSkip" ) ) &&
		StringIsTrue( propVal ) )
	{
		m_MaterialInfos[i].m_SurfaceFlags |= SURF_NODRAW | SURF_NOLIGHT | SURF_SKIP;
	}
	// handle origin brushes
	else if ( ( propVal = GetMaterialVar( matID, "%compileOrigin" ) ) &&
		StringIsTrue( propVal ) )
	{
		m_MaterialInfos[i].m_ContentsFlags |= CONTENTS_ORIGIN | CONTENTS_DETAIL;
		m_MaterialInfos[i].m_SurfaceFlags |= SURF_NODRAW | SURF_NOLIGHT;
	}
	// handle clip brushes
	else if ( ( propVal = GetMaterialVar( matID, "%compileClip" ) ) &&
		StringIsTrue( propVal ) )
	{
		m_MaterialInfos[i].m_ContentsFlags |= CONTENTS_PLAYERCLIP | CONTENTS_MONSTERCLIP;
		m_MaterialInfos[i].m_SurfaceFlags |= SURF_NODRAW | SURF_NOLIGHT;
	}
	else if ( ( propVal = GetMaterialVar( matID, "%playerClip" ) ) &&
		StringIsTrue( propVal ) )
	{
		m_MaterialInfos[i].m_ContentsFlags |= CONTENTS_PLAYERCLIP;
		m_MaterialInfos[i].m_SurfaceFlags |= SURF_NODRAW | SURF_NOLIGHT;
	}
	// handle npc clip brushes
	else if ( ( propVal = GetMaterialVar( matID, "%compileNpcClip" ) ) &&
		StringIsTrue( propVal ) )
	{
		m_MaterialInfos[i].m_ContentsFlags |= CONTENTS_MONSTERCLIP;
		m_MaterialInfos[i].m_SurfaceFlags |= SURF_NODRAW | SURF_NOLIGHT;
	}
	// handle surface lights which are meant to 
	else if ( ( propVal = GetMaterialVar( matID, "%compileNoChop" ) ) &&
		StringIsTrue( propVal ) )
	{
		m_MaterialInfos[i].m_SurfaceFlags |= SURF_NOCHOP;
	}
	// handle triggers
	else if ( ( propVal = GetMaterialVar( matID, "%compileTrigger" ) ) &&
		StringIsTrue( propVal ) )
	{
		m_MaterialInfos[i].m_SurfaceFlags |= ( SURF_NOLIGHT | SURF_TRIGGER );
	}
	// handle nolight surfs (except water)
	else if ( (( propVal = GetMaterialVar( matID, "%compileNoLight" ) ) && StringIsTrue( propVal )) && 
		!(( propVal2 = GetMaterialVar( matID, "%compileWater" ) ) && StringIsTrue( propVal2 ) ) )
	{
		m_MaterialInfos[i].m_SurfaceFlags |= SURF_NOLIGHT;
	}
	else
	{
		// HANDLE ALL OF THE STUFF THAT IS RENDERED WITH THE MATERIAL THAT IS ON IT.

		// Handle ladders.
		if ( ( propVal = GetMaterialVar( matID, "%compileLadder" ) ) &&	StringIsTrue( propVal ) )
		{
			m_MaterialInfos[i].m_ContentsFlags |= CONTENTS_LADDER;
		}

		// Handle team-specific textures.
		if ( propVal = GetMaterialVar( matID, "%compileTeam" ) )
		{
			int val = atoi( propVal );
			if ( val == 1 )
			{
				m_MaterialInfos[i].m_ContentsFlags |= CONTENTS_TEAM1;
			}
			else if ( val == 2 )
			{
				m_MaterialInfos[i].m_ContentsFlags |= CONTENTS_TEAM2;
			}
		}

		// handle wet materials
		if ( ( propVal = GetMaterialVar( matID, "%noPortal" ) ) &&
			StringIsTrue( propVal ) )
		{
			m_MaterialInfos[i].m_SurfaceFlags |= SURF_NOPORTAL;
		}

		// Handle hot surfaces (ice won't stick to them). We're piggybacking on SURF_NOPORTAL for now.
		if ( ( propVal = GetMaterialVar( matID, "%hotSurface" ) ) && StringIsTrue( propVal ) )
		{
			m_MaterialInfos[i].m_SurfaceFlags |= SURF_NOPORTAL;
		}

		if ( ( propVal = GetMaterialVar( matID, "%compilePassBullets" ) ) && StringIsTrue( propVal ) )
		{
			// change contents to grate, so bullets pass through
			// NOTE: This has effects on visibility too!
			m_MaterialInfos[i].m_ContentsFlags &= ~CONTENTS_SOLID;
			m_MaterialInfos[i].m_ContentsFlags |= CONTENTS_GRATE;
		}

		if( GetMaterialShaderPropertyBool( matID, UTILMATLIB_NEEDS_BUMPED_LIGHTMAPS ) )
		{
			m_MaterialInfos[i].m_SurfaceFlags |= SURF_BUMPLIGHT;
		}

		if( GetMaterialShaderPropertyBool( matID, UTILMATLIB_NEEDS_LIGHTMAP ) )
		{
			m_MaterialInfos[i].m_SurfaceFlags &= ~SURF_NOLIGHT;
		}
		else
		{
			m_MaterialInfos[i].m_SurfaceFlags |= SURF_NOLIGHT;
		}
		// handle nodraw faces/brushes
		if ( ( propVal = GetMaterialVar( matID, "%compileNoDraw" ) ) && StringIsTrue( propVal ) )
		{								    
			//		m_MaterialInfos[i].m_ContentsFlags |= CONTENTS_DETAIL;
			m_MaterialInfos[i].m_SurfaceFlags |= SURF_NODRAW | SURF_NOLIGHT;
		}

		// Just a combination of nodraw + pass bullets, makes things easier
		if ( ( propVal = GetMaterialVar( matID, "%compileInvisible" ) ) && StringIsTrue( propVal ) )
		{								    
			// change contents to grate, so bullets pass through
			// NOTE: This has effects on visibility too!
			m_MaterialInfos[i].m_ContentsFlags &= ~CONTENTS_SOLID;
			m_MaterialInfos[i].m_ContentsFlags |= CONTENTS_GRATE;
			m_MaterialInfos[i].m_SurfaceFlags |= SURF_NODRAW | SURF_NOLIGHT;
		}

		bool checkWindow = true;
		// handle non solid
		if ( ( propVal = GetMaterialVar( matID, "%compileNonsolid" ) ) && StringIsTrue( propVal ) )
		{
			m_MaterialInfos[i].m_ContentsFlags = CONTENTS_OPAQUE;
			// Non-Solid can't be a window either!
			checkWindow = false;
		}
		// handle block LOS
		if ( ( propVal = GetMaterialVar( matID, "%compileBlockLOS" ) ) && StringIsTrue( propVal ) )
		{
			m_MaterialInfos[i].m_ContentsFlags = CONTENTS_BLOCKLOS;

			// BlockLOS can't be a window either!
			checkWindow = false;
		}

		if ( ( propVal = GetMaterialVar( matID, "%compileDetail" ) ) &&
			StringIsTrue( propVal ) )
		{
			m_MaterialInfos[i].m_ContentsFlags |= CONTENTS_DETAIL;
		}

		bool bKeepLighting = ( ( propVal = GetMaterialVar( matID, "%compileKeepLight" ) ) &&
			StringIsTrue( propVal ) );

		// handle materials that want to be treated as water.
		if ( ( propVal = GetMaterialVar( matID, "%compileWater" ) ) &&
			StringIsTrue( propVal ) )
		{
			m_MaterialInfos[i].m_ContentsFlags &= ~(CONTENTS_SOLID|CONTENTS_DETAIL);
			m_MaterialInfos[i].m_ContentsFlags |= CONTENTS_WATER;
			m_MaterialInfos[i].m_SurfaceFlags |= SURF_WARP | SURF_NOSHADOWS | SURF_NODECALS;
		}

		// handle materials that want to be treated as water.
		if ( ( propVal = GetMaterialVar( matID, "%compileNoShadows" ) ) &&
			StringIsTrue( propVal ) )
		{
			m_MaterialInfos[i].m_SurfaceFlags |= SURF_NOSHADOWS;
		}

		const char *pShaderName = GetMaterialShaderName(matID);
		if ( !bKeepLighting && !Q_strncasecmp( pShaderName, "water", 5 ) || !Q_strncasecmp( pShaderName, "UnlitGeneric", 12 ) )
		{
			m_MaterialInfos[i].m_SurfaceFlags |= SURF_NOLIGHT;
		}

		if ( ( propVal = GetMaterialVar( matID, "%compileSlime" ) ) &&
			StringIsTrue( propVal ) )
		{
			m_MaterialInfos[i].m_ContentsFlags &= ~(CONTENTS_SOLID|CONTENTS_DETAIL);
			m_MaterialInfos[i].m_ContentsFlags |= CONTENTS_SLIME;
			m_MaterialInfos[i].m_SurfaceFlags |= SURF_NODECALS;
		}

		opacity = GetMaterialShaderPropertyInt( matID, UTILMATLIB_OPACITY );

		if ( checkWindow && opacity != UTILMATLIB_OPAQUE )
		{
			// transparent *and solid* brushes that aren't grates or water must be windows
			if ( !(m_MaterialInfos[i].m_ContentsFlags & (CONTENTS_GRATE|CONTENTS_WATER)) )
			{
				m_MaterialInfos[i].m_ContentsFlags |= CONTENTS_WINDOW;
			}

			m_MaterialInfos[i].m_ContentsFlags &= ~CONTENTS_SOLID;

			// this affects engine primitive sorting, SURF_TRANS means sort as a translucent primitive
			if ( opacity == UTILMATLIB_TRANSLUCENT )
			{
				m_MaterialInfos[i].m_SurfaceFlags |= SURF_TRANS;
			}

		}
		if ( m_MaterialInfos[i].m_SurfaceFlags & SURF_NOLIGHT )
		{
			m_MaterialInfos[i].m_SurfaceFlags &= ~SURF_BUMPLIGHT;
		}
	}

	return &m_MaterialInfos[i];
}

//////////////////////////////////////////////////////////////////////////
// Helper function implementations
//////////////////////////////////////////////////////////////////////////

static qboolean StringIsTrue( const char *str )
{
	if( Q_strcasecmp( str, "true" ) == 0 )
	{
		return true;
	}
	if( Q_strcasecmp( str, "1" ) == 0 )
	{
		return true;
	}
	return false;
}
