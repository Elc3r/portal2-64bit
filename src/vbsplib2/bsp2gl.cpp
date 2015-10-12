//============ Copyright (c) Valve Corporation, All rights reserved. ============
//
// Utility functions for visualizing BSP files
//
//===============================================================================

#include "bspfile.h"

#include "vbspmathutil.h"
#include "gamebspfile.h"
#include "cmdlib.h"

//////////////////////////////////////////////////////////////////////////
// Function Prototypes
//////////////////////////////////////////////////////////////////////////

template< typename T >
inline T* GetLumpData( byte *pBSPData, int nBSPDataSize, int nLumpIndex, int *pNumEntries );

static void DumpLumps( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle );
static void DumpFaces( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle );
static void DumpTex( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle );
static void DumpEntities( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle );
static void DumpBrushes( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle );
static void DumpBSP( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle );
static void DumpPlanes( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle );
static void DecompressVisibility( const byte *pSrcData, byte *pDestData, int nNumClusters );
static int GetBit( const byte *pData, int nBitIndex );
static void DumpVisibility( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle );
static void DumpStaticProps( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle );

static Vector GetNextColor();
static void WriteGLAutoColorPolygon( FileHandle_t fileHandle, Polygon_t *pPolygon );
static void WriteGLVertex( FileHandle_t fileHandle, Vector vPoint, Vector vColor );
static void WriteGLFace( FileHandle_t fileHandle, byte *pBSPData, int nBSPDataSize, int nFaceIndex, Vector vColor );
static void WriteGLLeaf( FileHandle_t fileHandle, byte *pBSPData, int nBSPDataSize, int nLeafIndex );
static void WriteGLNode( FileHandle_t fileHandle, byte *pBSPData, int nBSPDataSize, int nNodeIndex );
static void WriteGLModel( FileHandle_t fileHandle, byte *pBSPData, int nBSPDataSize, dmodel_t *pModel );

//////////////////////////////////////////////////////////////////////////
// Public Implementation
//////////////////////////////////////////////////////////////////////////

void DumpBSPInfo( const char *pPrefixName, byte *pBSPData, int nBSPDataSize )
{
	char path[MAX_PATH];

	FileHandle_t facesFile, texFile, entitiesFile, brushesFile, bspFile, planesFile, visibilityFile, staticPropFile, lumpFile;

	Q_snprintf( path, MAX_PATH, "%s_lumps.csv", pPrefixName );
	lumpFile = SafeOpenWrite( path );
	Q_snprintf( path, MAX_PATH, "%s_faces.csv", pPrefixName );
	facesFile = SafeOpenWrite( path );
	Q_snprintf( path, MAX_PATH, "%s_tex.csv", pPrefixName );
	texFile = SafeOpenWrite( path );
	Q_snprintf( path, MAX_PATH, "%s_ent.txt", pPrefixName );
	entitiesFile = SafeOpenWrite( path );
	Q_snprintf( path, MAX_PATH, "%s_brush.csv", pPrefixName );
	brushesFile = SafeOpenWrite( path );
	Q_snprintf( path, MAX_PATH, "%s_bsp.csv", pPrefixName );
	bspFile = SafeOpenWrite( path );
	Q_snprintf( path, MAX_PATH, "%s_planes.csv", pPrefixName );
	planesFile = SafeOpenWrite( path );
	Q_snprintf( path, MAX_PATH, "%s_vis.csv", pPrefixName );
	visibilityFile = SafeOpenWrite( path );
	Q_snprintf( path, MAX_PATH, "%s_sprop.csv", pPrefixName );
	staticPropFile = SafeOpenWrite( path );

	DumpLumps( pBSPData, nBSPDataSize, lumpFile );
	DumpFaces( pBSPData, nBSPDataSize, facesFile );
	DumpTex( pBSPData, nBSPDataSize, texFile );
	DumpEntities( pBSPData, nBSPDataSize, entitiesFile );	
	DumpBrushes( pBSPData, nBSPDataSize, brushesFile );
	DumpBSP( pBSPData, nBSPDataSize, bspFile );
	DumpPlanes( pBSPData, nBSPDataSize, planesFile );
	DumpVisibility( pBSPData, nBSPDataSize, visibilityFile );
	DumpStaticProps( pBSPData, nBSPDataSize, staticPropFile );

	g_pFileSystem->Close( staticPropFile );
	g_pFileSystem->Close( visibilityFile );
	g_pFileSystem->Close( planesFile );
	g_pFileSystem->Close( bspFile );
	g_pFileSystem->Close( brushesFile );
	g_pFileSystem->Close( entitiesFile );
	g_pFileSystem->Close( texFile );
	g_pFileSystem->Close( facesFile );
	g_pFileSystem->Close( lumpFile );
}

void WriteGLBSPFile( FileHandle_t fileHandle, byte *pBSPData, int nBSPDataSize )
{
	int nNumModels;
	dmodel_t *pModelData = GetLumpData< dmodel_t >( pBSPData, nBSPDataSize, LUMP_MODELS, &nNumModels );

	for ( int iModel = 0; iModel < nNumModels; ++ iModel )
	{
		WriteGLModel( fileHandle, pBSPData, nBSPDataSize, &pModelData[iModel] );
	}
}

void DumpLump( FileHandle_t fileHandle, byte *pBSPData, int nBSPDataSize, int nLumpIndex )
{
	if ( nLumpIndex < 0 || nLumpIndex >= HEADER_LUMPS )
	{
		Log_Error( LOG_VBSP2, "Invalid lump index; must be in the range [0, %d).\n", HEADER_LUMPS );
		return;
	}

	int nLumpSize;
	byte *pLumpData = GetLumpData< byte >( pBSPData, nBSPDataSize, nLumpIndex, &nLumpSize );

	SafeWrite( fileHandle, pLumpData, nLumpSize );
}

//////////////////////////////////////////////////////////////////////////
// Private Implementation
//////////////////////////////////////////////////////////////////////////

template< typename T >
inline T* GetLumpData( byte *pBSPData, int nBSPDataSize, int nLumpIndex, int *pNumEntries )
{
	Assert( nBSPDataSize > sizeof( BSPHeader_t ) );
	BSPHeader_t *pHeader = (BSPHeader_t *) pBSPData;
	T *pData = (T *)( pBSPData + pHeader->lumps[nLumpIndex].fileofs );
	*pNumEntries = pHeader->lumps[nLumpIndex].filelen / sizeof( T );
	Assert( *pNumEntries * (int)sizeof( T ) == pHeader->lumps[nLumpIndex].filelen );

	if ( *pNumEntries > 0 )
	{
		Assert( (byte *)( pData + *pNumEntries ) <= ( pBSPData + nBSPDataSize ) && ( (byte *)pData >= pBSPData ) );
	}

	return pData;
}

static void DumpLumps( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle )
{
	Assert( nBSPDataSize > sizeof( BSPHeader_t ) );

	CmdLib_FPrintf( fileHandle, "index, size, offset\n" );
	for ( int i = 0; i < HEADER_LUMPS; ++ i )
	{
		CmdLib_FPrintf( fileHandle, "%d, %d, %d\n", i, ( ( BSPHeader_t * )pBSPData )->lumps[i].filelen,( ( BSPHeader_t * )pBSPData )->lumps[i].fileofs );
	}
}

static void DumpFaces( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle )
{
	int nNumFaces;
	dface_t *pFaceData = GetLumpData< dface_t >( pBSPData, nBSPDataSize, LUMP_FACES, &nNumFaces );

	CmdLib_FPrintf( fileHandle, "index, planeIndex, bSide, bOnNode, firstEdge, numEdges, texInfo, dispinfo, unused_fogVolumeID, styles, lightofs, area, origFace, lightmap_min0, lightmap_min1, lightmap_size0, lightmap_size1, numPrims, dynShadowsOn?, firstPrim, smoothgrp\n");
	for ( int i = 0; i < nNumFaces; ++ i )
	{
		CmdLib_FPrintf( fileHandle, "%d, ", i );
		CmdLib_FPrintf( fileHandle, "%d, %d, %d, %d, %d, %d, ", pFaceData[i].planenum, pFaceData[i].side, pFaceData[i].onNode, pFaceData[i].firstedge, pFaceData[i].numedges, pFaceData[i].texinfo );
		CmdLib_FPrintf( fileHandle, "%d, %d, %X, %d, %f, %d, ", pFaceData[i].dispinfo, pFaceData[i].surfaceFogVolumeID, *(int32*)pFaceData[i].styles, pFaceData[i].lightofs, pFaceData[i].area, pFaceData[i].origFace );
		CmdLib_FPrintf( fileHandle, "%d, %d, %d, %d, ", pFaceData[i].m_LightmapTextureMinsInLuxels[0], pFaceData[i].m_LightmapTextureMinsInLuxels[1], pFaceData[i].m_LightmapTextureSizeInLuxels[0], pFaceData[i].m_LightmapTextureSizeInLuxels[1] );
		CmdLib_FPrintf( fileHandle, "%d, %d, %d, %d\n", pFaceData[i].GetNumPrims(), pFaceData[i].AreDynamicShadowsEnabled(), pFaceData[i].firstPrimID, pFaceData[i].smoothingGroups );
	}
}

static void DumpTex( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle )
{
	int nStringDataSize, nNumStrings, nNumTexInfos, nNumTexDatas;
	char *pTexStringData = GetLumpData< char >( pBSPData, nBSPDataSize, LUMP_TEXDATA_STRING_DATA, &nStringDataSize );
	int32 *pTexStringOffsets = GetLumpData< int32 >( pBSPData, nBSPDataSize, LUMP_TEXDATA_STRING_TABLE, &nNumStrings );
	dtexdata_t *pTexData = GetLumpData< dtexdata_t >( pBSPData, nBSPDataSize, LUMP_TEXDATA, &nNumTexDatas );
	texinfo_t *pTexInfo = GetLumpData< texinfo_t >( pBSPData, nBSPDataSize, LUMP_TEXINFO, &nNumTexInfos );

	CmdLib_FPrintf( fileHandle, "index, reflectR, reflectG, reflectB, texName, width, height\n" );
	for ( int i = 0; i < nNumTexDatas; ++ i )
	{
		CmdLib_FPrintf( fileHandle, "%d, ", i );
		CmdLib_FPrintf( fileHandle, "%f, %f, %f, ", pTexData[i].reflectivity.x, pTexData[i].reflectivity.y, pTexData[i].reflectivity.z);
		Assert( pTexData[i].nameStringTableID < nNumStrings && pTexStringOffsets[pTexData[i].nameStringTableID] < nStringDataSize );
		CmdLib_FPrintf( fileHandle, "%s, %d, %d\n", pTexStringData + pTexStringOffsets[pTexData[i].nameStringTableID], pTexData[i].width, pTexData[i].height );
	}

	CmdLib_FPrintf( fileHandle, "\n\nindex, tex_uX, tex_uY, tex_uZ, tex_uShift, tex_vX, tex_vY, tex_vZ, tex_vShift, lightmap_uX, lightmap_uY, lightmap_uZ, lightmap_uShift, lightmap_vX, lightmap_vY, lightmap_vZ, lightmap_vShift, flags, texData\n" );
	for ( int i = 0; i < nNumTexInfos; ++ i )
	{
		CmdLib_FPrintf( fileHandle, "%d, ", i );
		for ( int j = 0; j < 2; ++ j )
		{
			CmdLib_FPrintf( fileHandle, "%f, %f, %f, %f, ", pTexInfo[i].textureVecsTexelsPerWorldUnits[j][0], pTexInfo[i].textureVecsTexelsPerWorldUnits[j][1], pTexInfo[i].textureVecsTexelsPerWorldUnits[j][2], pTexInfo[i].textureVecsTexelsPerWorldUnits[j][3] );	
		}
		for ( int j = 0; j < 2; ++ j )
		{
			CmdLib_FPrintf( fileHandle, "%f, %f, %f, %f, ", pTexInfo[i].lightmapVecsLuxelsPerWorldUnits[j][0], pTexInfo[i].lightmapVecsLuxelsPerWorldUnits[j][1], pTexInfo[i].lightmapVecsLuxelsPerWorldUnits[j][2], pTexInfo[i].lightmapVecsLuxelsPerWorldUnits[j][3] );
		}
		CmdLib_FPrintf( fileHandle, "%X, %d\n", pTexInfo[i].flags, pTexInfo[i].texdata );
	}	
}

static void DumpEntities( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle )
{
	int nEntityDataSize;
	char *pEntityData = GetLumpData< char >( pBSPData, nBSPDataSize, LUMP_ENTITIES, &nEntityDataSize );

	SafeWrite( fileHandle, pEntityData, nEntityDataSize );
}

static void DumpBrushes( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle )
{
	int nNumBrushes, nNumBrushSides;
	dbrush_t *pBrushes = GetLumpData< dbrush_t >( pBSPData, nBSPDataSize, LUMP_BRUSHES, &nNumBrushes );
	dbrushside_t *pBrushSides = GetLumpData< dbrushside_t >( pBSPData, nBSPDataSize, LUMP_BRUSHSIDES, &nNumBrushSides );
	CmdLib_FPrintf( fileHandle, "index, firstSide, numSides, contents\n" );
	for ( int i = 0; i < nNumBrushes; ++ i )
	{
		CmdLib_FPrintf( fileHandle, "%d, ", i );
		CmdLib_FPrintf( fileHandle, "%d, %d, %x\n", pBrushes[i].firstside, pBrushes[i].numsides, pBrushes[i].contents );
	}

	CmdLib_FPrintf( fileHandle, "\n\nindex, planeIndex, texInfo, dispInfo, bevel\n" );
	for ( int i = 0; i < nNumBrushSides; ++ i )
	{
		CmdLib_FPrintf( fileHandle, "%d, ", i );
		CmdLib_FPrintf( fileHandle, "%d, %d, %d, %d\n", pBrushSides[i].planenum, pBrushSides[i].texinfo, pBrushSides[i].dispinfo, pBrushSides[i].bevel );
	}
}

static void DumpBSP( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle )
{
	int nNumModels, nNumNodes, nNumLeaves, nNumLeafBrushes, nNumLeafFaces;
	dmodel_t *pModels = GetLumpData< dmodel_t >( pBSPData, nBSPDataSize, LUMP_MODELS, &nNumModels );
	dnode_t *pNodes = GetLumpData< dnode_t >( pBSPData, nBSPDataSize, LUMP_NODES, &nNumNodes );
	dleaf_t *pLeaves = GetLumpData< dleaf_t >( pBSPData, nBSPDataSize, LUMP_LEAFS, &nNumLeaves );
	uint16 *pLeafBrushes = GetLumpData< uint16 >( pBSPData, nBSPDataSize, LUMP_LEAFBRUSHES, &nNumLeafBrushes );
	uint16 *pLeafFaces = GetLumpData< uint16 >( pBSPData, nBSPDataSize, LUMP_LEAFFACES, &nNumLeafFaces );

	CmdLib_FPrintf( fileHandle, "index, minX, minY, minZ, maxX, maxY, maxZ, originX, originY, originZ, Root Node, 1st Face, Num Faces\n" );
	for ( int i = 0; i < nNumModels; ++ i )
	{
		CmdLib_FPrintf( fileHandle, "%d, ", i );
		CmdLib_FPrintf( fileHandle, "%f, %f, %f, %f, %f, %f, ", pModels[i].mins.x, pModels[i].mins.y, pModels[i].mins.z, pModels[i].maxs.x, pModels[i].maxs.y, pModels[i].maxs.z );
		CmdLib_FPrintf( fileHandle, "%f, %f, %f, %d, %d, %d\n", pModels[i].origin.x, pModels[i].origin.y, pModels[i].origin.z, pModels[i].headnode, pModels[i].firstface, pModels[i].numfaces );
	}

	CmdLib_FPrintf( fileHandle, "\n\nindex, planeIndex, child0, child1, minX, minY, minZ, maxX, maxY, maxZ, firstFace, numFaces, area\n" );
	for ( int i = 0; i < nNumNodes; ++ i )
	{
		CmdLib_FPrintf( fileHandle, "%d, ", i );
		CmdLib_FPrintf( fileHandle, "%d, %d, %d, ", pNodes[i].planenum, pNodes[i].children[0], pNodes[i].children[1] );
		CmdLib_FPrintf( fileHandle, "%d, %d, %d, ", pNodes[i].mins[0], pNodes[i].mins[1], pNodes[i].mins[2] );
		CmdLib_FPrintf( fileHandle, "%d, %d, %d, ", pNodes[i].maxs[0], pNodes[i].maxs[1], pNodes[i].maxs[2] );
		CmdLib_FPrintf( fileHandle, "%d, %d, %d\n", pNodes[i].firstface, pNodes[i].numfaces, pNodes[i].area );
	}

	CmdLib_FPrintf( fileHandle, "\n\nindex, contents, cluster, area, flags, minX, minY, minZ, maxX, maxY, maxZ, firstLeafFace, numLeafFaces, firstLeafBrush, numLeafBrushes, leafWater\n" );
	for ( int i = 0; i < nNumLeaves; ++ i )
	{
		CmdLib_FPrintf( fileHandle, "%d, ", i );
		CmdLib_FPrintf( fileHandle, "%d, %d, %d, %d, ", pLeaves[i].contents, pLeaves[i].cluster, pLeaves[i].area, pLeaves[i].flags );
		CmdLib_FPrintf( fileHandle, "%d, %d, %d, ", pLeaves[i].mins[0], pLeaves[i].mins[1], pLeaves[i].mins[2] );
		CmdLib_FPrintf( fileHandle, "%d, %d, %d, ", pLeaves[i].maxs[0], pLeaves[i].maxs[1], pLeaves[i].maxs[2] );
		CmdLib_FPrintf( fileHandle, "%d, %d, %d, %d, %d,\n", pLeaves[i].firstleafface, pLeaves[i].numleaffaces, pLeaves[i].firstleafbrush, pLeaves[i].numleafbrushes, pLeaves[i].leafWaterDataID );
	}

	CmdLib_FPrintf( fileHandle, "\n\nLeaf Faces\n" );
	CmdLib_FPrintf( fileHandle, "index, faceIndex\n" );
	for ( int i = 0; i < nNumLeafFaces; ++ i )
	{
		CmdLib_FPrintf( fileHandle, "%d, ", i );
		CmdLib_FPrintf( fileHandle, "%d\n", pLeafFaces[i] );
	}

	CmdLib_FPrintf( fileHandle, "\n\nLeaf Brushes\n" );
	CmdLib_FPrintf( fileHandle, "index, brushIndex\n" );
	for ( int i = 0; i < nNumLeafBrushes; ++ i )
	{
		CmdLib_FPrintf( fileHandle, "%d, ", i );
		CmdLib_FPrintf( fileHandle, "%d\n", pLeafBrushes[i] );
	}	
}

static void DumpPlanes( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle )
{
	int nNumPlanes;
	dplane_t *pPlanes = GetLumpData< dplane_t >( pBSPData, nBSPDataSize, LUMP_PLANES, &nNumPlanes );

	CmdLib_FPrintf( fileHandle, "index, nX, nY, nZ, dist, type\n" );
	for ( int i = 0; i < nNumPlanes; ++ i )
	{
		CmdLib_FPrintf( fileHandle, "%d, ", i );
		CmdLib_FPrintf( fileHandle, "%f, %f, %f, %f, %d\n", pPlanes[i].normal.x, pPlanes[i].normal.y, pPlanes[i].normal.z, pPlanes[i].dist, pPlanes[i].type );
	}
}

static void DecompressVisibility( const byte *pSrcData, byte *pDestData, int nNumClusters )
{
	int iSrc = 0, iDest = 0;
	int nNumBytes = ( nNumClusters + 7 ) / 8;
	while ( iDest < nNumBytes )
	{
		if ( pSrcData[iSrc] != 0 )
		{
			pDestData[iDest] = pSrcData[iSrc];
			++ iSrc;
			++ iDest;
		}
		else
		{
			// The next byte tell us how many zeroes to write
			++ iSrc;
			for ( int i = 0; i < pSrcData[iSrc]; ++ i )
			{
				Assert( iDest < nNumBytes );
				pDestData[iDest] = 0;
				++ iDest;
			}
			++ iSrc;
		}
	}
}

static int GetBit( const byte *pData, int nBitIndex )
{
	return !!(pData[nBitIndex / 8] & ( 1 << ( nBitIndex % 8 ) ));
}

static void DumpVisibility( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle )
{
	CUtlVector< byte > decompressedRow;
	int nDataSize;
	byte *pData = GetLumpData< byte >( pBSPData, nBSPDataSize, LUMP_VISIBILITY, &nDataSize );
	dvis_t *pVisData = ( dvis_t * )pData;
	
	if ( nDataSize == 0 )
	{
		CmdLib_FPrintf( fileHandle, "No cluster data.\n" );
		return;
	}

	CmdLib_FPrintf( fileHandle, "# clusters, %d\n", pVisData->numclusters );
	int nNumBytesPerRow = ( pVisData->numclusters + 7 ) / 8;
	decompressedRow.SetCount( nNumBytesPerRow );
	
	CmdLib_FPrintf( fileHandle, "Cluster PVS:\n" );
	for ( int i = 0; i < pVisData->numclusters; ++ i )
	{
		DecompressVisibility( pData + pVisData->bitofs[i][0], decompressedRow.Base(), pVisData->numclusters );
		for ( int j = 0; j < pVisData->numclusters; ++ j )
		{
			CmdLib_FPrintf( fileHandle, "%d, ", GetBit( decompressedRow.Base(), j ) );
		}
		CmdLib_FPrintf( fileHandle, "\n" );
	}

	CmdLib_FPrintf( fileHandle, "Cluster PAS:\n" );
	for ( int i = 0; i < pVisData->numclusters; ++ i )
	{
		DecompressVisibility( pData + pVisData->bitofs[i][1], decompressedRow.Base(), pVisData->numclusters );
		for ( int j = 0; j < pVisData->numclusters; ++ j )
		{
			CmdLib_FPrintf( fileHandle, "%d, ", GetBit( decompressedRow.Base(), j ) );
		}
		CmdLib_FPrintf( fileHandle, "\n" );
	}
}

static void DumpStaticProps( byte *pBSPData, int nBSPDataSize, FileHandle_t fileHandle )
{
	int nDataSize;
	byte *pData = GetLumpData< byte >( pBSPData, nBSPDataSize, LUMP_GAME_LUMP, &nDataSize );
	
	if ( nDataSize < sizeof( uint32 ) + sizeof( dgamelump_t ) )
	{
		CmdLib_FPrintf( fileHandle, "No static prop data.\n" );
	}
	
	uint32 nNumGameLumps = *( uint32 * )pData;
	pData += sizeof( uint32 );
	if ( nDataSize < ( sizeof( uint32 ) + nNumGameLumps * sizeof( dgamelump_t ) ) )
	{
		CmdLib_FPrintf( fileHandle, "Corrupt game lump data.\n" );
	}

	dgamelump_t *pLumpHeaders = ( dgamelump_t * )pData;
	int nLump;
	for ( nLump = 0; nLump < nNumGameLumps; ++ nLump )
	{
		if ( pLumpHeaders[nLump].id == GAMELUMP_STATIC_PROPS )
		{
			break;
		}
	}
	if ( nLump == nNumGameLumps )
	{
		CmdLib_FPrintf( fileHandle, "Static prop data not found.\n" );
	}

	// This does not fully validate the file offsets
	byte *pStaticPropData = pBSPData + pLumpHeaders[nLump].fileofs;
	uint32 nNumDictionaryEntries = *( uint32 * )pStaticPropData;
	pStaticPropData += sizeof( uint32 );
	CmdLib_FPrintf( fileHandle, "Dictionary Entry\n" );
	for ( int i = 0; i < nNumDictionaryEntries; ++ i )
	{
		StaticPropDictLump_t *pDictionaryEntry = ( StaticPropDictLump_t * )pStaticPropData;
		CmdLib_FPrintf( fileHandle, "%s\n", pDictionaryEntry->m_Name );
		pStaticPropData += sizeof( StaticPropDictLump_t );
	}
	CmdLib_FPrintf( fileHandle, "\n\n" );

	uint32 nNumLeafEntries = *( uint32 *)pStaticPropData;
	pStaticPropData += sizeof( uint32 );
	CmdLib_FPrintf( fileHandle, "Leaf Entry\n" );
	for ( int i = 0; i < nNumLeafEntries; ++ i )
	{
		StaticPropLeafLump_t *pLeafEntry = ( StaticPropLeafLump_t * )pStaticPropData;
		CmdLib_FPrintf( fileHandle, "%d\n", pLeafEntry->m_Leaf );
		pStaticPropData += sizeof( StaticPropLeafLump_t );
	}
	CmdLib_FPrintf( fileHandle, "\n\n" );

	uint32 nNumProps = *( uint32 *)pStaticPropData;
	pStaticPropData += sizeof( uint32 );
	CmdLib_FPrintf( fileHandle, "OriginX, OriginY, OriginZ, AnglesX, AnglesY, AnglesZ, Prop Type, First Leaf, Leaf Count\n" );
	for ( int i = 0; i < nNumProps; ++ i )
	{
		StaticPropLump_t *pPropEntry = ( StaticPropLump_t * )pStaticPropData;
		CmdLib_FPrintf( fileHandle, "%f, %f, %f, %f, %f, %f, ", pPropEntry->m_Origin.x, pPropEntry->m_Origin.y, pPropEntry->m_Origin.z, pPropEntry->m_Angles.x, pPropEntry->m_Angles.y, pPropEntry->m_Angles.z );
		CmdLib_FPrintf( fileHandle, "%d, %d, %d\n", pPropEntry->m_PropType, pPropEntry->m_FirstLeaf, pPropEntry->m_LeafCount );
		pStaticPropData += sizeof( StaticPropLump_t );
	}
}

static Vector GetNextColor()
{
	// Color hack
	static int nColor = 128;
	nColor += 23;
	float flIntensity = ( nColor & 255 ) / 255.0f;
	return Vector( flIntensity, flIntensity, flIntensity );
}

static void WriteGLAutoColorPolygon( FileHandle_t fileHandle, Polygon_t *pPolygon )
{
	static int nColor = 128;
	nColor += 23;
	float flIntensity = ( nColor & 255 ) / 255.0f;
	CmdLib_FPrintf( fileHandle, "%i\n", pPolygon->m_Points.Count() );
	for ( int j = 0; j < pPolygon->m_Points.Count(); ++ j )
	{
		CmdLib_FPrintf( fileHandle, "%6.3f %6.3f %6.3f %6.3f %6.3f %6.3f\n",
			pPolygon->m_Points[j].x,
			pPolygon->m_Points[j].y,
			pPolygon->m_Points[j].z,
			flIntensity,
			flIntensity,
			flIntensity);
	}
}

static void WriteGLVertex( FileHandle_t fileHandle, Vector vPoint, Vector vColor )
{
	CmdLib_FPrintf( fileHandle, "%6.3f %6.3f %6.3f %6.3f %6.3f %6.3f\n",
		vPoint.x,
		vPoint.y,
		vPoint.z,
		vColor.x,
		vColor.y,
		vColor.z );
}

static void WriteGLFace( FileHandle_t fileHandle, byte *pBSPData, int nBSPDataSize, int nFaceIndex, Vector vColor )
{
	int nNumFaces;
	dface_t *pFaceData = GetLumpData< dface_t >( pBSPData, nBSPDataSize, LUMP_FACES, &nNumFaces );
	int nNumSurfEdges;
	int32 *pSurfEdgeData = GetLumpData< int32 >( pBSPData, nBSPDataSize, LUMP_SURFEDGES, &nNumSurfEdges );
	int nNumEdges;
	dedge_t *pEdgeData = GetLumpData< dedge_t >( pBSPData, nBSPDataSize, LUMP_EDGES, &nNumEdges );
	int nNumVertices;
	Vector *pVertexData = GetLumpData< Vector >( pBSPData, nBSPDataSize, LUMP_VERTEXES, &nNumVertices );

	Assert( nFaceIndex >= 0 && nFaceIndex < nNumFaces );
	CmdLib_FPrintf( fileHandle, "%i\n", pFaceData[nFaceIndex].numedges );

	for ( int i = 0; i < pFaceData[nFaceIndex].numedges; ++ i )
	{
		int iSurfEdge = pFaceData[nFaceIndex].firstedge + i;
		Assert( iSurfEdge >= 0 && iSurfEdge < nNumSurfEdges );
		
		int iEdge = pSurfEdgeData[iSurfEdge];
		int iSide = 0;
		// Edges in the reverse order have their indices negated
		if ( iEdge < 0 ) 
		{
			iEdge = -iEdge;
			iSide = 1;
		}
		Assert( iEdge >= 0 && iEdge < nNumEdges );
		dedge_t fileEdge = pEdgeData[iEdge];
		
		int iVertex = fileEdge.v[iSide];
		Assert( iVertex < nNumVertices );

		WriteGLVertex( fileHandle, pVertexData[iVertex], vColor );
	}
}

static void WriteGLLeaf( FileHandle_t fileHandle, byte *pBSPData, int nBSPDataSize, int nLeafIndex )
{
	int nNumLeaves;
	dleaf_t *pLeafData = GetLumpData< dleaf_t >( pBSPData, nBSPDataSize, LUMP_LEAFS, &nNumLeaves );
	int nNumLeafFaces;
	uint16 *pLeafFaceData = GetLumpData< uint16 >( pBSPData, nBSPDataSize, LUMP_LEAFFACES, &nNumLeafFaces );

	Assert( nLeafIndex < nNumLeaves );
	int nFirstFace = pLeafData[nLeafIndex].firstleafface;
	for ( int i = 0; i < pLeafData[nLeafIndex].numleaffaces; ++ i )
	{
		Assert( ( i + nFirstFace ) < nNumLeafFaces );
		uint16 faceIndex = pLeafFaceData[i + nFirstFace];
		WriteGLFace( fileHandle, pBSPData, nBSPDataSize, faceIndex, GetNextColor() );
	}
}

static void WriteGLNode( FileHandle_t fileHandle, byte *pBSPData, int nBSPDataSize, int nNodeIndex )
{
	int nNumNodes;
	dnode_t *pNodeData = GetLumpData< dnode_t >( pBSPData, nBSPDataSize, LUMP_NODES, &nNumNodes );
	if ( nNodeIndex < 0 )
	{
		int nLeafIndex = -( nNodeIndex + 1 );
		WriteGLLeaf( fileHandle, pBSPData, nBSPDataSize, nLeafIndex );
	}
	else
	{
		Assert( nNodeIndex < nNumNodes );
		WriteGLNode( fileHandle, pBSPData, nBSPDataSize, pNodeData[nNodeIndex].children[0] );
		WriteGLNode( fileHandle, pBSPData, nBSPDataSize, pNodeData[nNodeIndex].children[1] );
	}
}

static void WriteGLModel( FileHandle_t fileHandle, byte *pBSPData, int nBSPDataSize, dmodel_t *pModel )
{	
	WriteGLNode( fileHandle, pBSPData, nBSPDataSize, pModel->headnode );
}
