//============ Copyright (c) Valve Corporation, All rights reserved. ============
//
// Utility functions for saving BSP files
//
//===============================================================================

#include "serializesimplebspfile.h"
#include "physicsbuild.h"
#include "simplebspfile.h"

//////////////////////////////////////////////////////////////////////////
// Public Implementation
//////////////////////////////////////////////////////////////////////////

void SaveToFile( CUtlBuffer *pOutputBuffer, const CSimpleBSPFile *pBSPFile )
{
	CMemoryBSPFile serializer;
	serializer.ProcessAndSerialize( pOutputBuffer, pBSPFile );
}

CMemoryBSPFile::CMemoryBSPFile() :
	m_pSerialBuffer( NULL ),
	m_pMapFile( NULL )
{	
	Q_memset( &m_FileHeader, 0, sizeof( m_FileHeader ) );
}

void CMemoryBSPFile::ProcessAndSerialize( CUtlBuffer *pOutputBuffer, const CSimpleBSPFile *pSimpleBSPFile )
{
	bool bAggressivelyFreeMemory = true;

	// File header should be all 0s at this point; the class cannot be reused to operate on multiple files.
	Assert( m_FileHeader.ident == 0 );

	m_pSerialBuffer = pOutputBuffer;
	m_pSerialBuffer->SeekPut( CUtlBuffer::SEEK_HEAD, 0 );

	m_pSimpleBSPFile = pSimpleBSPFile;
	m_pMapFile = pSimpleBSPFile->GetOriginalMap();
	m_PlaneHash = *pSimpleBSPFile->GetPlaneHash(); // Copy the plane hash over because it may get modified (to add bevel edges) during serialization

	m_FileHeader.ident = IDBSPHEADER;
	m_FileHeader.m_nVersion = BSPVERSION;
	m_FileHeader.mapRevision = m_pMapFile->GetMapRevision();

	// Overwritten later when lump offsets are known
	m_pSerialBuffer->Put( &m_FileHeader, sizeof( m_FileHeader ) );

	// Be careful when re-ordering these calls; some of them have pre-requisites in other calls.
	BuildTexInfo();
	WriteTexInfo( bAggressivelyFreeMemory );
	
	BuildTexData();
	WriteTexData( bAggressivelyFreeMemory );

	BuildModelData();
	WriteModelData( bAggressivelyFreeMemory );

	BuildBSPTreeData();
	WriteBSPTreeData( bAggressivelyFreeMemory );

	BuildBrushes();
	WriteBrushes( bAggressivelyFreeMemory );

	BuildPlanes(); // Planes must be written after brushes because brush beveling can add planes
	WritePlanes( bAggressivelyFreeMemory );

	WriteModels( bAggressivelyFreeMemory );	
	
	WriteDummyAreasAndAreaPortals();

	BuildGameLumpData();
	WriteGameLumpData( bAggressivelyFreeMemory );

	BuildEntityData();
	WriteEntityData( bAggressivelyFreeMemory );

	BuildVisibilityData();
	WriteVisibilityData( bAggressivelyFreeMemory );

	BuildDisplacements();
	WriteDisplacements( bAggressivelyFreeMemory );
	
	BuildPhysicsCollisionData();
	WritePhysicsCollisionData( bAggressivelyFreeMemory );

	WriteLightingData( bAggressivelyFreeMemory );

	// We should now have offsets & lengths for every file lump, so re-write the header
	m_pSerialBuffer->SeekPut( CUtlBuffer::SEEK_HEAD, 0 );
	m_pSerialBuffer->Put( &m_FileHeader, sizeof( m_FileHeader ) );
}

void CMemoryBSPFile::Serialize( CUtlBuffer *pOutputBuffer )
{
	m_pSerialBuffer = pOutputBuffer;
	m_pSerialBuffer->SeekPut( CUtlBuffer::SEEK_HEAD, 0 );

	Assert( m_FileHeader.ident == IDBSPHEADER );
	Assert( m_FileHeader.m_nVersion == BSPVERSION );
	memset( m_FileHeader.lumps, 0, sizeof( m_FileHeader.lumps ) );

	// Overwritten later when lump offsets are known
	m_pSerialBuffer->Put( &m_FileHeader, sizeof( m_FileHeader ) );

	WriteTexInfo( false );
	WriteTexData( false );
	WriteModelData( false );
	WriteBSPTreeData( false );
	WriteBrushes( false );
	WritePlanes( false );
	WriteModels( false );	
	WriteDummyAreasAndAreaPortals();
	WriteGameLumpData( false );
	WriteEntityData( false );
	WriteVisibilityData( false );
	WriteDisplacements( false );
	WritePhysicsCollisionData( false );
	WriteLightingData( false );

	// We should now have offsets & lengths for every file lump, so re-write the header
	m_pSerialBuffer->SeekPut( CUtlBuffer::SEEK_HEAD, 0 );
	m_pSerialBuffer->Put( &m_FileHeader, sizeof( m_FileHeader ) );
}

void CMemoryBSPFile::Deserialize( CUtlBuffer *pInputBuffer )
{
	// File header should be all 0s at this point; the class cannot be reused to operate on multiple files.
	Assert( m_FileHeader.ident == 0 );

	m_pSerialBuffer = pInputBuffer;
	m_pSerialBuffer->SeekGet( CUtlBuffer::SEEK_HEAD, 0 );

	m_pSerialBuffer->Get( &m_FileHeader, sizeof( m_FileHeader ) );
	
	ReadLump( LUMP_TEXINFO, &m_TexInfoList );
	ReadLump( LUMP_TEXDATA, &m_TexDataList );
	ReadLump( LUMP_TEXDATA_STRING_DATA, &m_TexStringData );
	ReadLump( LUMP_TEXDATA_STRING_TABLE, &m_TexStringIndices );

	ReadLump( LUMP_VERTEXES, &m_VertexHash.GetVertices() );
	ReadLump( LUMP_EDGES, &m_EdgeList );
	ReadLump( LUMP_SURFEDGES, &m_SurfEdgeList );
	ReadLump( LUMP_FACES, &m_FaceList );
	ReadLump( LUMP_VERTNORMALS, &m_VertexNormalList );
	ReadLump( LUMP_VERTNORMALINDICES, &m_VertexNormalIndexList );

	ReadLump( LUMP_LEAFS, &m_LeafList );
	ReadLump( LUMP_LEAFBRUSHES, &m_LeafBrushList );
	ReadLump( LUMP_LEAFFACES, &m_LeafFaceList );
	ReadLump( LUMP_NODES, &m_NodeList );

	ReadLump( LUMP_BRUSHES, &m_BrushList );
	ReadLump( LUMP_BRUSHSIDES, &m_BrushSideList );

	ReadLump( LUMP_PLANES, &m_Planes );

	ReadLump( LUMP_MODELS, &m_ModelList );

	ReadLump( LUMP_GAME_LUMP, &m_GameLumpData );

	ReadLump( LUMP_ENTITIES, &m_EntityData );

	ReadLump( LUMP_VISIBILITY, &m_VisibilityData );

	ReadLump( LUMP_DISPINFO, &m_DisplacementList );
	ReadLump( LUMP_DISP_VERTS, &m_DisplacementVertexList );
	ReadLump( LUMP_DISP_TRIS, &m_DisplacementTriangleList );
	ReadLump( LUMP_DISP_MULTIBLEND, &m_DisplacementMultiBlendList );

	ReadLump( LUMP_PHYSDISP, &m_PhysicsDisplacementData );
	ReadLump( LUMP_PHYSCOLLIDE, &m_PhysicsCollideData );

	ReadLump( LUMP_LIGHTING, &m_LightingData );
	ReadLump( LUMP_WORLDLIGHTS, &m_WorldLightsLDR );
	ReadLump( LUMP_WORLDLIGHTS_HDR, &m_WorldLightsHDR );
}

bool CMemoryBSPFile::TryGetFaceVertex( int nFace, int nVertexIndex, Vector *pPosition ) const
{
	if ( nFace < 0 || nFace >= m_FaceList.Count() )
	{
		return false;
	}

	const dface_t *pFace = &m_FaceList[nFace];
	if ( nVertexIndex < 0 || nVertexIndex >= pFace->numedges )
	{
		return false;
	}

	int nSurfEdge = pFace->firstedge + nVertexIndex;
	if ( nSurfEdge < 0 || nSurfEdge >= m_SurfEdgeList.Count() )
	{
		return false;
	}

	int nEdge = m_SurfEdgeList[nSurfEdge];
	int nSide = 0;
	if ( nEdge < 0 )
	{
		nSide = 1;
		nEdge = -nEdge;
	}

	if ( nEdge < 0 || nEdge >= m_EdgeList.Count() )
	{
		return false;
	}
	int nVertex = m_EdgeList[nEdge].v[nSide];

	if ( nVertex < 0 || nVertex >= m_VertexHash.GetVertices().Count() )
	{
		return false;
	}

	*pPosition = m_VertexHash.GetVertices()[nVertex];

	return true;
}

int CMemoryBSPFile::GetLeafIndexFromPoint( int nNodeIndex, const Vector &vPosition ) const
{
	if ( nNodeIndex < 0 )
	{
		int nLeafIndex = -1 - nNodeIndex;
		Assert( nLeafIndex < m_LeafList.Count() );
		return nLeafIndex;
	}
	else
	{
		const dnode_t *pNode = &m_NodeList[nNodeIndex];
		const dplane_t *pPlane = &m_Planes[pNode->planenum];

		float flDistance = DotProduct( vPosition, pPlane->normal )- pPlane->dist;
		if ( flDistance > c_flPlaneSideEpsilon )
		{
			return GetLeafIndexFromPoint( pNode->children[0], vPosition );
		}
		else if ( flDistance < -c_flPlaneSideEpsilon )
		{
			return GetLeafIndexFromPoint( pNode->children[1], vPosition );
		}
		else
		{
			int nLeafIndex = GetLeafIndexFromPoint( pNode->children[0], vPosition );
			const dleaf_t *pTestLeaf = &m_LeafList[nLeafIndex];
			if ( pTestLeaf->cluster != -1 )
			{
				return nLeafIndex;
			}
			else
			{
				return GetLeafIndexFromPoint( pNode->children[1], vPosition );
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////////
// Private Implementation
//////////////////////////////////////////////////////////////////////////

void CMemoryBSPFile::BeginWriteLump( int nLump, int nByteLength, int nVersion )
{
	m_FileHeader.lumps[nLump].fileofs = m_pSerialBuffer->TellPut();
	m_FileHeader.lumps[nLump].filelen = nByteLength;
	m_FileHeader.lumps[nLump].version = nVersion;
}

void CMemoryBSPFile::EndWriteLump()
{
	int nOffset = m_pSerialBuffer->TellPut();

	int nRoundedOffset = ( ( nOffset + 3 ) / 4 ) * 4;
	if ( nRoundedOffset > nOffset )
	{
		char padding[3] = { 0 };
		m_pSerialBuffer->Put( padding, nRoundedOffset - nOffset );
	}
}

void CMemoryBSPFile::WriteLump( int nLump, const void *pData, int nByteLength, int nVersion )
{
	BeginWriteLump( nLump, nByteLength, nVersion );
	m_pSerialBuffer->Put( pData, nByteLength );
	EndWriteLump();
}

template< typename T>
void CMemoryBSPFile::WriteLump( int nLump, const CUtlVector< T > &data, int nVersion )
{
	BeginWriteLump( nLump, data.Count() * sizeof( T ), nVersion );
	m_pSerialBuffer->Put( data.Base(), data.Count() * sizeof( T ) );
	EndWriteLump();
}

int CMemoryBSPFile::BeginReadLump( int nLump )
{
	Assert( IsHeaderValid() );

	if ( m_FileHeader.lumps[nLump].fileofs > 0 )
	{
		m_pSerialBuffer->SeekGet( CUtlBuffer::SEEK_HEAD, m_FileHeader.lumps[nLump].fileofs );
	}

	return m_FileHeader.lumps[nLump].filelen;
}

void CMemoryBSPFile::EndReadLump()
{
	Assert( IsHeaderValid() );
}

template< typename T >
void CMemoryBSPFile::ReadLump( int nLump, CUtlVector< T > *pVector )
{
	int nLumpSize = BeginReadLump( nLump );
	pVector->SetCount( nLumpSize / sizeof( T ) );
	if ( nLumpSize > 0 )
	{
		m_pSerialBuffer->Get( pVector->Base(), sizeof( T ) * pVector->Count() );
	}
	EndReadLump();
}

void CMemoryBSPFile::BuildTexInfo()
{
	int nTextureInfoCount = m_pMapFile->GetTextureInfoCount();
	const MapTextureInfo_t *pTextureInfos = m_pMapFile->GetTextureInfos();

	m_TexInfoList.SetCount( nTextureInfoCount );
	for ( int i = 0; i < nTextureInfoCount; ++ i )
	{
		texinfo_t &fileTexInfo = m_TexInfoList[i];
		Q_memcpy( fileTexInfo.textureVecsTexelsPerWorldUnits, pTextureInfos[i].m_flTextureVectors, sizeof( fileTexInfo.textureVecsTexelsPerWorldUnits ) );
		Q_memcpy( fileTexInfo.lightmapVecsLuxelsPerWorldUnits, pTextureInfos[i].m_flLightmapVectors, sizeof( fileTexInfo.lightmapVecsLuxelsPerWorldUnits ) );
		fileTexInfo.flags = pTextureInfos[i].m_SurfaceFlags;
		fileTexInfo.texdata = pTextureInfos[i].m_nTextureDataIndex;
	}
}

void CMemoryBSPFile::WriteTexInfo( bool bPurgeWhenComplete )
{
	WriteLump( LUMP_TEXINFO, m_TexInfoList );
	if ( bPurgeWhenComplete )
	{
		m_TexInfoList.Purge();
	}
}

int CMemoryBSPFile::FindOrAddString( const char *pString )
{
	for ( int i = 0; i < m_TexStringIndices.Count(); ++ i )
	{
		if ( Q_stricmp( &m_TexStringData[m_TexStringIndices[i]], pString ) == 0 )
		{
			// Return the string table index
			return i;
		}
	}

	int nStrLen = Q_strlen( pString ) + 1;
	// Add the offset to the new string in the string data blob
	m_TexStringIndices.AddToTail( m_TexStringData.Count() );
	// Add the string data itself
	m_TexStringData.AddMultipleToTail( nStrLen, pString );

	// Return offset to newly added string table entry
	return m_TexStringIndices.Count() - 1;	
}

void CMemoryBSPFile::BuildTexData()
{
	int nTextureDataCount = m_pMapFile->GetTextureDataCount();
	const MapTextureData_t *pTextureData = m_pMapFile->GetTextureData();

	m_TexDataList.SetCount( nTextureDataCount );
	for ( int i = 0; i < nTextureDataCount; ++ i )
	{
		dtexdata_t &fileTexData = m_TexDataList[i];
		fileTexData.reflectivity = pTextureData[i].m_vReflectivity;
		fileTexData.nameStringTableID = FindOrAddString( pTextureData[i].m_MaterialName );
		fileTexData.width = fileTexData.view_width = pTextureData[i].m_nWidth;
		fileTexData.height = fileTexData.view_height = pTextureData[i].m_nHeight;
	}
}

void CMemoryBSPFile::WriteTexData( bool bPurgeWhenComplete )
{
	WriteLump( LUMP_TEXDATA, m_TexDataList );
	WriteLump( LUMP_TEXDATA_STRING_DATA, m_TexStringData );
	WriteLump( LUMP_TEXDATA_STRING_TABLE, m_TexStringIndices );

	if ( bPurgeWhenComplete )
	{
		m_TexDataList.Purge();
		m_TexStringData.Purge();
		m_TexStringIndices.Purge();
	}
}

void CMemoryBSPFile::BuildModelData()
{
	// This list aggregates information about each model (face & brush indices) which are computed
	// as side-effects of writing model and BSP tree data
	m_ModelList.SetCount( m_pSimpleBSPFile->GetModelCount() );

	for ( int nModel = 0; nModel < m_pSimpleBSPFile->GetModelCount(); ++ nModel )
	{
		dmodel_t *pFileModel = &m_ModelList[nModel];
		memset( pFileModel, 0, sizeof( dmodel_t ) );

		const CBSPModel *pBSPModel = m_pSimpleBSPFile->GetModels()[nModel];
		pFileModel->firstface = m_FaceList.Count();
		pFileModel->origin.Init( 0.0f, 0.0f, 0.0f );
		pFileModel->mins = pBSPModel->m_vMinBounds;
		pFileModel->maxs = pBSPModel->m_vMaxBounds;
		
		WritePortalFaces( pBSPModel->m_pTree->m_pRoot );

		for ( int nFace = 0; nFace < pBSPModel->m_DetailFaces.Count(); ++ nFace )
		{
			const CBSPFace *pBSPFace = pBSPModel->m_DetailFaces[nFace];
			EmitFace( pBSPFace, false );
		}

		if ( nModel == 0 )
		{
			// Writing the world model
			for ( int nFace = 0; nFace < m_pSimpleBSPFile->GetDisplacementFaceCount(); ++ nFace )
			{
				EmitFace( &m_pSimpleBSPFile->GetDisplacementFaces()[nFace], false );
			}
		}

		pFileModel->numfaces = m_FaceList.Count() - pFileModel->firstface;
	}

	if ( m_VertexHash.GetVertices().Count() > MAX_MAP_VERTS )
	{
		Log_Warning( LOG_VBSP2, "Vertex count (%d) exceeded MAX_MAP_VERTS (%d).\n", m_VertexHash.GetVertices().Count(), MAX_MAP_VERTS );
	}
	if ( m_EdgeList.Count() > MAX_MAP_EDGES )
	{
		Log_Warning( LOG_VBSP2, "Edge count (%d) exceeded MAX_MAP_EDGES (%d).\n", m_EdgeList.Count(), MAX_MAP_EDGES );
	}
	if ( m_SurfEdgeList.Count() > MAX_MAP_SURFEDGES )
	{
		Log_Warning( LOG_VBSP2, "SurfEdge count (%d) exceeded MAX_MAP_SURFEDGES (%d).\n", m_SurfEdgeList.Count(), MAX_MAP_SURFEDGES );
	}
	if ( m_FaceList.Count() > MAX_MAP_FACES )
	{
		Log_Warning( LOG_VBSP2, "Face count (%d) exceeded MAX_MAP_FACES (%d).\n", m_FaceList.Count(), MAX_MAP_FACES );
	}
	if ( m_VertexNormalList.Count() > MAX_MAP_VERTNORMALS )
	{
		Log_Warning( LOG_VBSP2, "Vertex normal count (%d) exceeded MAX_MAP_VERTNORMALS (%d).\n", m_VertexNormalList.Count(), MAX_MAP_VERTNORMALS );
	}
	if ( m_VertexNormalIndexList.Count() > MAX_MAP_VERTNORMALINDICES )
	{
		Log_Warning( LOG_VBSP2, "Vertex normal index count (%d) exceeded MAX_MAP_VERTNORMALS (%d).\n", m_VertexNormalIndexList.Count(), MAX_MAP_VERTNORMALINDICES );
	}
}

void CMemoryBSPFile::WriteModelData( bool bPurgeWhenComplete )
{
	WriteLump( LUMP_VERTEXES, m_VertexHash.GetVertices() );
	WriteLump( LUMP_EDGES, m_EdgeList );
	WriteLump( LUMP_SURFEDGES, m_SurfEdgeList );
	WriteLump( LUMP_FACES, m_FaceList, LUMP_FACES_VERSION );
	WriteLump( LUMP_VERTNORMALS, m_VertexNormalList );
	WriteLump( LUMP_VERTNORMALINDICES, m_VertexNormalIndexList );

	if ( bPurgeWhenComplete )
	{
		m_VertexHash.Purge();
		m_EdgeList.Purge();
		m_SurfEdgeList.Purge();
		//m_FaceList.Purge(); // Can't purge this; this is needed to build physics surface properties
		m_VertexNormalList.Purge();
		m_VertexNormalIndexList.Purge();
	}
}

void CMemoryBSPFile::WritePortalFaces( const CBSPNode *pNode )
{
	int i;

	if ( !pNode->IsLeaf() )
	{
		for ( i = 0; i < pNode->m_Faces.Count(); ++ i )
		{
			// Emit the portal face
			EmitFace( pNode->m_Faces[i], true );
		}

		WritePortalFaces( pNode->m_pChildren[0] );
		WritePortalFaces( pNode->m_pChildren[1] );
	}
}

void CMemoryBSPFile::EmitFace( const CBSPFace *pBSPFace, bool bOnNode )
{
	Assert( pBSPFace->m_Polygon.m_Points.Count() >= 3 );

	// This face was not meant to be emitted.
	// This can happen if a face is late-rejected (for example, if a detail
	// face is found to reside entirely within a node with CONTENTS_SOLID).
	if ( pBSPFace->m_nSerializedFaceIndex == -1 )
	{
		return;
	}

	dface_t fileFace;
	memset( &fileFace, 0, sizeof( fileFace ) );
	
	fileFace.planenum = pBSPFace->m_nPlaneIndex;
	fileFace.side = fileFace.planenum & 1;
	fileFace.onNode = bOnNode;
	fileFace.firstedge = m_EdgeList.Count();
	fileFace.numedges = pBSPFace->m_Polygon.m_Points.Count();
	fileFace.texinfo = pBSPFace->m_nTextureInfoIndex;
	Assert( fileFace.texinfo >= 0 && fileFace.texinfo < m_pMapFile->GetTextureInfoCount() );

	fileFace.area = ComputePolygonArea( pBSPFace->m_Polygon );
	fileFace.dispinfo = pBSPFace->m_nDisplacementIndex;
	
	// styles, lightofs, origFace, and smoothingGroups are all zero initialized
	// but some values must be initialized separately
	fileFace.surfaceFogVolumeID = -1;
	
	fileFace.SetDynamicShadowsEnabled( true );
	fileFace.SetNumPrims( 0 );

	const MapTextureInfo_t *pMapTextureInfo = m_pMapFile->GetTextureInfos() + pBSPFace->m_nTextureInfoIndex;

	float flLightmapMin[2], flLightmapMax[2];
	flLightmapMin[0] = flLightmapMin[1] = FLT_MAX;
	flLightmapMax[0] = flLightmapMax[1] = -FLT_MAX;

	int nPreviousVertexIndex = m_VertexHash.FindVertexIndex( pBSPFace->m_Polygon.m_Points[fileFace.numedges - 1] );
	for ( int nVertex = 0; nVertex < pBSPFace->m_Polygon.m_Points.Count(); ++ nVertex )
	{
		const Vector &vPoint = pBSPFace->m_Polygon.m_Points[nVertex];
		int nCurrentVertexIndex = m_VertexHash.FindVertexIndex( vPoint );

		dedge_t newEdge;
		newEdge.v[0] = nPreviousVertexIndex;
		newEdge.v[1] = nCurrentVertexIndex;
		m_EdgeList.AddToTail( newEdge );
		nPreviousVertexIndex = nCurrentVertexIndex;

		// Basic identity mapping
		// @TODO: optimize by sharing edges where possible
		m_SurfEdgeList.AddToTail( m_SurfEdgeList.Count() ); 

		// Emit vertex normal indices
		m_VertexNormalIndexList.AddToTail( m_VertexNormalList.Count() );

		// Compute lightmap texture coordinate mins/maxs
		for ( int nAxis = 0; nAxis < 2; ++ nAxis )
		{
			float flTextureCoordinate = 
				vPoint[0] * pMapTextureInfo->m_flLightmapVectors[nAxis][0] + 
				vPoint[1] * pMapTextureInfo->m_flLightmapVectors[nAxis][1] + 
				vPoint[2] * pMapTextureInfo->m_flLightmapVectors[nAxis][2] + 
				pMapTextureInfo->m_flLightmapVectors[nAxis][3];
			
			if ( flTextureCoordinate < flLightmapMin[nAxis] )
			{
				flLightmapMin[nAxis] = flTextureCoordinate;
			}
			if ( flTextureCoordinate > flLightmapMax[nAxis] )
			{
				flLightmapMax[nAxis] = flTextureCoordinate;
			}
		}
	}

	for ( int nAxis = 0; nAxis < 2; ++ nAxis )
	{
		flLightmapMin[nAxis] = floorf( flLightmapMin[nAxis] );
		flLightmapMax[nAxis] = ceilf( flLightmapMax[nAxis] );
		fileFace.m_LightmapTextureMinsInLuxels[nAxis] = ( int )flLightmapMin[nAxis];
		fileFace.m_LightmapTextureSizeInLuxels[nAxis] = ( int )( flLightmapMax[nAxis] - flLightmapMin[nAxis] );
	}

	// Emit vertex normal
	Assert( pBSPFace->m_nPlaneIndex < m_PlaneHash.m_Planes.Count() );
	m_VertexNormalList.AddToTail( m_PlaneHash.m_Planes[pBSPFace->m_nPlaneIndex].m_vNormal );

	Assert( pBSPFace->m_nSerializedFaceIndex == m_FaceList.Count() );
	m_FaceList.AddToTail( fileFace );
}

void CMemoryBSPFile::BuildBSPTreeData()
{
	dleaf_t sentinelLeaf = { 0 }; // Leaf 0 is an "error" leaf (a dummy sentinel value)
	sentinelLeaf.contents = CONTENTS_SOLID;
	m_LeafList.AddToTail( sentinelLeaf );

	for ( int i = 0; i < m_pSimpleBSPFile->GetModelCount(); ++ i )
	{
		const CBSPModel *pModel = m_pSimpleBSPFile->GetModels()[i];
		Assert( pModel->m_pTree != NULL && pModel->m_pTree->m_pRoot != NULL );
		m_ModelList[i].headnode = EmitNode( pModel->m_pTree->m_pRoot );
	}
}

void CMemoryBSPFile::WriteBSPTreeData( bool bPurgeWhenComplete )
{
	WriteLump( LUMP_LEAFS, m_LeafList, LUMP_LEAFS_VERSION );
	WriteLump( LUMP_LEAFBRUSHES, m_LeafBrushList );
	WriteLump( LUMP_LEAFFACES, m_LeafFaceList );
	WriteLump( LUMP_NODES, m_NodeList );

	if ( bPurgeWhenComplete )
	{
		// Can't purge these; they are needed to build physics data
		//m_LeafList.Purge();
		//m_LeafBrushList.Purge();
		//m_NodeList.Purge();

		m_LeafFaceList.Purge();
	}
}

#define UNTYPED_VECTOR_COPY( DEST, SRC ) do { (DEST)[0] = (SRC)[0]; (DEST)[1] = (SRC)[1]; (DEST)[2] = (SRC)[2]; } while(0)

int32 CMemoryBSPFile::EmitLeaf( const CBSPNode *pNode )
{
	m_LeafList.AddToTail();
	int nIndex = m_LeafList.Count() - 1;
	dleaf_t *pNewLeaf = &m_LeafList[nIndex];
	memset( pNewLeaf, 0, sizeof( dleaf_t ) );

	pNewLeaf->contents = pNode->m_ContentsFlags;
	pNewLeaf->cluster = pNode->m_nClusterIndex;
	if ( pNewLeaf->cluster != INVALID_CLUSTER_INDEX )
	{
		// All leaves in a valid cluster go into area 1
		pNewLeaf->area = 1;
	}
	else
	{
		// All leaves with an invalid cluster index go into area 0
		pNewLeaf->area = 0;
	}
	pNewLeaf->flags = LEAF_FLAGS_RADIAL; // Using radial visibility
	UNTYPED_VECTOR_COPY( pNewLeaf->mins, pNode->m_vMinBounds );
	UNTYPED_VECTOR_COPY( pNewLeaf->maxs, pNode->m_vMaxBounds );
	pNewLeaf->firstleafface = m_LeafFaceList.Count();
	pNewLeaf->numleaffaces = 0;
	pNewLeaf->firstleafbrush = m_LeafBrushList.Count();
	pNewLeaf->numleafbrushes = pNode->m_ClippedBrushes.Count();
	pNewLeaf->leafWaterDataID = -1;

	// Emit leaf brushes.
	for ( int i = 0; i < pNode->m_ClippedBrushes.Count(); ++ i )
	{
		const MapBrush_t *pFirstMapBrush = m_pMapFile->GetBrushes();
		Assert( pNode->m_ClippedBrushes[i]->m_pOriginalBrush >= pFirstMapBrush && pNode->m_ClippedBrushes[i]->m_pOriginalBrush < pFirstMapBrush + m_pMapFile->GetBrushCount() );
		int nOriginalIndex = pNode->m_ClippedBrushes[i]->m_pOriginalBrush - pFirstMapBrush;
		Assert( nOriginalIndex <= ( int )( ( uint16 )-1 ) );
		m_LeafBrushList.AddToTail( ( uint16 )nOriginalIndex );
	}

	// Emit leaf portal faces (the same indices that appear in the node face lists may appear here as well).
	// The faces are actually attached to non-leaf nodes which contain the splitting planes along which the portal faces reside.
	for ( int i = 0; i < pNode->m_Portals.Count(); ++ i )
	{
		// Only emit the portal faces if they're valid and if this is the node which owns the portal faces 
		// (Given 2 nodes on either side of a portal, only one node "owns" the face.)
		for ( int nPortalFace = 0; nPortalFace < pNode->m_Portals[i]->m_PortalFaces.Count(); ++ nPortalFace )
		{
			int nSerializedFaceIndex = pNode->m_Portals[i]->m_PortalFaces[nPortalFace]->m_nSerializedFaceIndex;
			if ( nSerializedFaceIndex != -1 && pNode == pNode->m_Portals[i]->m_pNodes[pNode->m_Portals[i]->GetNodeIndexForFace()] )
			{
				m_LeafFaceList.AddToTail( nSerializedFaceIndex );
				++ pNewLeaf->numleaffaces;
			}
		}
	}

	// Emit leaf detail faces.
	for ( int i = 0; i < pNode->m_Faces.Count(); ++ i )
	{	
		if ( pNode->m_Faces[i]->m_nSerializedFaceIndex != -1 )
		{
			m_LeafFaceList.AddToTail( pNode->m_Faces[i]->m_nSerializedFaceIndex );
			++ pNewLeaf->numleaffaces;
		}
	}

	// This just makes the output consistent with VBSP1, but isn't strictly required
	if ( pNewLeaf->numleaffaces == 0 )
	{
		pNewLeaf->firstleafface = 0;
	}

	return -( nIndex + 1 );
}

int32 CMemoryBSPFile::EmitNode( const CBSPNode *pNode )
{	
	if ( pNode->IsLeaf() )
	{
		// Leaf node
		return EmitLeaf( pNode );
	}
	else
	{
		m_NodeList.AddToTail();
		int nIndex = m_NodeList.Count() - 1;
		dnode_t *pNewNode = &m_NodeList[nIndex];
		memset( pNewNode, 0, sizeof( dnode_t ) );

		pNewNode->planenum = pNode->m_nSplitPlaneIndex;
		UNTYPED_VECTOR_COPY( pNewNode->mins, pNode->m_vMinBounds );
		UNTYPED_VECTOR_COPY( pNewNode->maxs, pNode->m_vMaxBounds );
		if ( pNode->m_Faces.Count() > 0 )
		{
			pNewNode->firstface = pNode->m_Faces[0]->m_nSerializedFaceIndex;
		}
		else
		{
			pNewNode->firstface = 0;
		}
		
		// Portals only exist between leaf nodes, but their faces live only in non-leaf nodes.
		Assert( pNode->m_Portals.Count() == 0 );

		pNewNode->numfaces = pNode->m_Faces.Count();		
		pNewNode->area = 0;

 		for ( int i = 0; i < pNewNode->numfaces; ++ i )
 		{
 			Assert( pNode->m_Faces[i]->m_nSerializedFaceIndex == pNewNode->firstface + i );
 		}
		
		int child0 = EmitNode( pNode->m_pChildren[0] );
		int child1 = EmitNode( pNode->m_pChildren[1] );

		// Need to re-get the pointer because the array may have grown and invalidated the pointer :(
		pNewNode = &m_NodeList[nIndex];
		pNewNode->children[0] = child0;
		pNewNode->children[1] = child1;

		return nIndex;
	}
}

#undef UNTYPED_VECTOR_COPY

void CMemoryBSPFile::BuildBrushes()
{
	int nBrushCount = m_pMapFile->GetBrushCount();
	m_BrushList.SetCount( nBrushCount );
	for ( int i = 0; i < nBrushCount; ++ i )
	{
		const MapBrush_t *pMapBrush = &m_pMapFile->GetBrushes()[i];
		dbrush_t &brush = m_BrushList[i];

		brush.firstside = m_BrushSideList.Count();
		brush.numsides = pMapBrush->m_nNumSides;
		brush.contents = pMapBrush->m_ContentsFlags;
		
		Assert( pMapBrush->m_nNumSides > 0 );
		for ( int j = 0; j < pMapBrush->m_nNumSides; ++ j )
		{
			const MapBrushSide_t *pMapBrushSide = &m_pMapFile->GetBrushSides()[pMapBrush->m_nFirstSideIndex + j];
			dbrushside_t brushSide;
			brushSide.planenum = pMapBrushSide->m_nPlaneIndex;
			brushSide.texinfo = pMapBrushSide->m_nTextureInfoIndex;
			brushSide.dispinfo = 0;
			brushSide.bevel = 0;
			m_BrushSideList.AddToTail( brushSide );
		}

		// Add axial planes not contained within this brush ("bevel" sides) which are required
		// to make separating axis collision detection work robustly
		for ( int nAxis = 0; nAxis < 3; ++ nAxis )
		{
			for ( int nSide = -1; nSide <= 1; nSide += 2)
			{
				Vector vNormal = vec3_origin;
				float flDistance;
				vNormal[nAxis] = ( float )nSide;
				if ( nSide == -1 )
				{
					flDistance = -pMapBrush->m_vMinBounds[nAxis];
				}
				else
				{
					flDistance = pMapBrush->m_vMaxBounds[nAxis];
				}
				int nPlaneIndex = m_PlaneHash.FindPlaneIndex( vNormal, flDistance );
				int j;
				for ( j = 0; j < pMapBrush->m_nNumSides; ++ j )
				{
					const MapBrushSide_t *pMapBrushSide = &m_pMapFile->GetBrushSides()[pMapBrush->m_nFirstSideIndex + j];
					if ( pMapBrushSide->m_nPlaneIndex == nPlaneIndex )
					{
						break;
					}
				}
				if ( j == pMapBrush->m_nNumSides )
				{
					// This axial plane does not exist in the brush, so add a dummy side for it
					dbrushside_t brushSide;
					brushSide.planenum = nPlaneIndex;
					brushSide.texinfo = m_BrushSideList[m_BrushSideList.Count() - 1].texinfo;
					brushSide.dispinfo = 0;
					brushSide.bevel = 1;
					m_BrushSideList.AddToTail( brushSide );
					++ brush.numsides;
				}
			}
		}
	}
}

void CMemoryBSPFile::WriteBrushes( bool bPurgeWhenComplete )
{
	WriteLump( LUMP_BRUSHES, m_BrushList );
	WriteLump( LUMP_BRUSHSIDES, m_BrushSideList );

	if ( bPurgeWhenComplete )
	{
		m_BrushList.Purge();
		m_BrushSideList.Purge();
	}
}

void CMemoryBSPFile::BuildPlanes()
{
	int nPlaneCount = m_PlaneHash.m_Planes.Count();
	m_Planes.SetCount( nPlaneCount );
	
	for ( int i = 0; i < nPlaneCount; ++ i )
	{
		dplane_t &plane = m_Planes[i];
		plane.normal = m_PlaneHash.m_Planes[i].m_vNormal;
		plane.dist = m_PlaneHash.m_Planes[i].m_flDistance;
		plane.type = m_PlaneHash.m_Planes[i].m_Type;
	}
}

void CMemoryBSPFile::WritePlanes( bool bPurgeWhenComplete )
{
	WriteLump( LUMP_PLANES, m_Planes );

	if ( bPurgeWhenComplete )
	{
		m_Planes.Purge();
	}
}

void CMemoryBSPFile::WriteModels( bool bPurgeWhenComplete )
{
	WriteLump( LUMP_MODELS, m_ModelList );

	// Can't free models yet; needed for physics build
// 	if ( bPurgeWhenComplete )
// 	{
// 		m_ModelList.Purge();
// 	}
}

void CMemoryBSPFile::WriteDummyAreasAndAreaPortals()
{
	// Zero initialize both sets of data
	dareaportal_t dummyAreaPortal = { 0 };
	darea_t dummyAreas[2] = { 0 };

	// This is how vbsp1 does it, so that's how we're gonna do it
	dummyAreas[1].firstareaportal = 1;

	WriteLump( LUMP_AREAS, &dummyAreas, sizeof( dummyAreas ) );
	WriteLump( LUMP_AREAPORTALS, &dummyAreaPortal, sizeof( dummyAreaPortal ) );
}

void CMemoryBSPFile::BuildGameLumpData()
{
	CUtlVector< StaticPropDictLump_t > staticPropDictionaryLump;
	CUtlVector< StaticPropLeafLump_t > staticPropLeafLump;
	CUtlVector< StaticPropLump_t > staticPropLump;

	for ( int nEntity = 0; nEntity < m_pMapFile->GetEntityCount(); ++ nEntity )
	{
		const MapEntity_t *pMapEntity = m_pMapFile->GetEntities() + nEntity;
		const MapEntityKeyValuePair_t *pPair = FindPair( "classname", m_pMapFile->GetKeyValuePairs() + pMapEntity->m_nFirstKVPairIndex, pMapEntity->m_nNumKVPairs );
		if ( pPair && Q_stricmp( pPair->m_pValue, "prop_static" ) == 0 )
		{
			EmitStaticProp( pMapEntity, &staticPropLump, &staticPropLeafLump, &staticPropDictionaryLump );
			m_EntityExclusionFlags.Set( nEntity, true );
		}
	}

	int32 nDictionarySize = staticPropDictionaryLump.Count() * sizeof( StaticPropDictLump_t );
	int32 nLeafSize = staticPropLeafLump.Count() * sizeof ( StaticPropLeafLump_t );
	int32 nPropSize = staticPropLump.Count() * sizeof( StaticPropLump_t );
	int nStaticPropGameLumpSize = nDictionarySize + nLeafSize + nPropSize + 3 * sizeof( int32 );
	int nDummyDetailPropGameLumpSize = 3 * sizeof( int32 );
	int32 nNumGameLumps = 2; // Static prop lump + dummy detail prop lump

	// An int32 containing the number of game lumps, followed by a header structure
	// for each game lump (dgamelump_t), followed by the data for each game lump
	int nLumpSize = sizeof( int32 ) + nNumGameLumps * sizeof( dgamelump_t ) + nStaticPropGameLumpSize + nDummyDetailPropGameLumpSize;

	m_GameLumpData.EnsureCapacity( nLumpSize );

	m_GameLumpData.AddMultipleToTail( sizeof( int32 ), ( byte * )&nNumGameLumps ); // # of game lumps to follow

	// Write header for static prop lump
	dgamelump_t staticPropLumpHeader = { 0 };
	staticPropLumpHeader.id = GAMELUMP_STATIC_PROPS;
	staticPropLumpHeader.flags = 0;
	staticPropLumpHeader.version = GAMELUMP_STATIC_PROPS_VERSION;
	staticPropLumpHeader.fileofs = m_pSerialBuffer->TellPut() + m_GameLumpData.Count() + 2 * sizeof( dgamelump_t );
	staticPropLumpHeader.filelen = nStaticPropGameLumpSize;
	m_GameLumpData.AddMultipleToTail( sizeof( staticPropLumpHeader ), ( byte * )&staticPropLumpHeader );

	// Also write header for dummy detail prop lump
	dgamelump_t detailPropLumpHeader = { 0 };
	detailPropLumpHeader.id = GAMELUMP_DETAIL_PROPS;
	detailPropLumpHeader.flags = 0;
	detailPropLumpHeader.version = GAMELUMP_DETAIL_PROPS_VERSION;
	detailPropLumpHeader.fileofs = staticPropLumpHeader.fileofs + nStaticPropGameLumpSize;
	detailPropLumpHeader.filelen = nDummyDetailPropGameLumpSize;
	m_GameLumpData.AddMultipleToTail( sizeof( detailPropLumpHeader ), ( byte * )&detailPropLumpHeader );

	// Write static prop lump data
	Assert( m_pSerialBuffer->TellPut() + m_GameLumpData.Count() == staticPropLumpHeader.fileofs );
	int nCount = staticPropDictionaryLump.Count();
	m_GameLumpData.AddMultipleToTail( sizeof( int32 ), ( byte * )&nCount );
	m_GameLumpData.AddMultipleToTail( nDictionarySize, ( byte * )staticPropDictionaryLump.Base() );
	nCount = staticPropLeafLump.Count();
	m_GameLumpData.AddMultipleToTail( sizeof( int32 ), ( byte * )&nCount );
	m_GameLumpData.AddMultipleToTail( nLeafSize, ( byte * )staticPropLeafLump.Base() );
	nCount = staticPropLump.Count();
	m_GameLumpData.AddMultipleToTail( sizeof( int32 ), ( byte * )&nCount );
	m_GameLumpData.AddMultipleToTail( nPropSize, ( byte * )staticPropLump.Base() );

	// Write dummy detail prop lump data (3 empty sizes)
	Assert( m_pSerialBuffer->TellPut() + m_GameLumpData.Count() == detailPropLumpHeader.fileofs );
	nCount = 0;
	m_GameLumpData.AddMultipleToTail( sizeof( int32 ), ( byte * )&nCount );
	m_GameLumpData.AddMultipleToTail( sizeof( int32 ), ( byte * )&nCount );
	m_GameLumpData.AddMultipleToTail( sizeof( int32 ), ( byte * )&nCount );
}

void CMemoryBSPFile::EmitStaticProp( const MapEntity_t *pEntity, CUtlVector< StaticPropLump_t > *pStaticPropLump, CUtlVector< StaticPropLeafLump_t > *pStaticPropLeafLump, CUtlVector< StaticPropDictLump_t > *pStaticPropDictionaryLump )
{
	const MapEntityKeyValuePair_t *pPairs = m_pMapFile->GetKeyValuePairs() + pEntity->m_nFirstKVPairIndex;
	const MapEntityKeyValuePair_t *pPair;

	pStaticPropLump->AddToTail();
	StaticPropLump_t *pLump = &pStaticPropLump->Element( pStaticPropLump->Count() - 1 );

	pLump->m_Origin = pEntity->m_vOrigin;

	pLump->m_Angles.x = pLump->m_Angles.y = pLump->m_Angles.z = 0.0f;
	sscanf( GetPairValue( FindPair( "angles", pPairs, pEntity->m_nNumKVPairs ) ), "%f %f %f", &pLump->m_Angles.x, &pLump->m_Angles.y, &pLump->m_Angles.z );

	const char *pModelName = GetPairValue( FindPair( "model", pPairs, pEntity->m_nNumKVPairs ) );	
	pLump->m_PropType = AddStaticPropDictionaryEntry( pModelName, pStaticPropDictionaryLump );

	pLump->m_FirstLeaf = pStaticPropLeafLump->Count();
	pLump->m_LeafCount = AddStaticPropLeaves( pLump->m_Origin, 0, pStaticPropLeafLump );

	// @TODO: properly support some of these fields which are currently being initialized to safe values
	pLump->m_Solid = atoi( GetPairValue( FindPair( "solid", pPairs, pEntity->m_nNumKVPairs ) ) );
	pLump->m_Skin = atoi( GetPairValue( FindPair( "skin", pPairs, pEntity->m_nNumKVPairs ) ) );
	pLump->m_Flags = 0;
	if ( atoi( GetPairValue( FindPair( "disablesahdows", pPairs, pEntity->m_nNumKVPairs ) ) ) == 1 )
	{
		pLump->m_Flags |= STATIC_PROP_NO_SHADOW;
	}
	if ( atoi( GetPairValue( FindPair( "ignorenormals", pPairs, pEntity->m_nNumKVPairs ) ) ) == 1 )
	{
		pLump->m_Flags |= STATIC_PROP_IGNORE_NORMALS;
	}
	if ( atoi( GetPairValue( FindPair( "disableselfshadowing", pPairs, pEntity->m_nNumKVPairs ) ) ) == 1 )
	{
		pLump->m_Flags |= STATIC_PROP_NO_SELF_SHADOWING;
	}
	if ( atoi( GetPairValue( FindPair( "disablevertexlighting", pPairs, pEntity->m_nNumKVPairs ) ) ) == 1 )
	{
		pLump->m_Flags |= STATIC_PROP_NO_PER_VERTEX_LIGHTING;
	}

	pLump->m_FadeMaxDist = atof( GetPairValue( FindPair( "fademaxdist", pPairs, pEntity->m_nNumKVPairs ) ) );
	pLump->m_FadeMinDist = 0;
	pLump->m_LightingOrigin = vec3_origin;
	pLump->m_flForcedFadeScale = 1.0f;

	pLump->m_nMinCPULevel = 0;
	pLump->m_nMaxCPULevel = 0;
	pLump->m_nMinGPULevel = 0;
	pLump->m_nMaxGPULevel = 0;
	pLump->m_bDisableX360 = false;	

	pPair = FindPair( "rendercolor", pPairs, pEntity->m_nNumKVPairs );
	const char *colorString = pPair != NULL ? pPair->m_pValue : NULL;
	pPair = FindPair( "renderamt", pPairs, pEntity->m_nNumKVPairs );
	const char *alphaString = pPair != NULL ? pPair->m_pValue : NULL;
	pLump->m_DiffuseModulation.r = pLump->m_DiffuseModulation.g = pLump->m_DiffuseModulation.b = pLump->m_DiffuseModulation.a = 255;

	if ( colorString != NULL )
	{
		color32 tmp;
		V_StringToColor32( &tmp, colorString );
		pLump->m_DiffuseModulation.r = tmp.r;
		pLump->m_DiffuseModulation.g = tmp.g;
		pLump->m_DiffuseModulation.b = tmp.b;
	}

	if ( alphaString != NULL )
	{
		pLump->m_DiffuseModulation.a = atoi( alphaString );
	}
}

int CMemoryBSPFile::AddStaticPropDictionaryEntry( const char *pModelName, CUtlVector< StaticPropDictLump_t > *pStaticPropDictionaryLump )
{
	StaticPropDictLump_t dictionaryEntry = { 0 };
	Q_strncpy( dictionaryEntry.m_Name, pModelName, STATIC_PROP_NAME_LENGTH );

	for ( int i = 0; i < pStaticPropDictionaryLump->Count(); ++ i )
	{
		if ( Q_memcmp( &pStaticPropDictionaryLump->Element( i ), &dictionaryEntry, sizeof( dictionaryEntry ) ) == 0 )
		{
			return i;
		}
	}

	return pStaticPropDictionaryLump->AddToTail( dictionaryEntry );
}

int CMemoryBSPFile::AddStaticPropLeaves( const Vector &vOrigin, int nNodeIndex, CUtlVector< StaticPropLeafLump_t > *pStaticPropLeafLump )
{
	int nCurrentNodeIndex = nNodeIndex;
	int nLeafCount = 0;
	// @TODO: this is a hack so we don't have to open up the studio model files to get actual extents.
	const float flTestRadius = 250.0f;

	while ( nCurrentNodeIndex >= 0 )
	{
		const Plane_t *pPlane = &m_PlaneHash.m_Planes[m_NodeList[nCurrentNodeIndex].planenum];
		float flTestValue = DotProduct( pPlane->m_vNormal, vOrigin ) - pPlane->m_flDistance;
		if ( flTestValue < -flTestRadius )
		{
			nCurrentNodeIndex = m_NodeList[nCurrentNodeIndex].children[1];
		}
		else if ( flTestValue > flTestRadius )
		{
			nCurrentNodeIndex = m_NodeList[nCurrentNodeIndex].children[0];
		}
		else
		{
			// Assume it's in both
			nLeafCount += AddStaticPropLeaves( vOrigin, m_NodeList[nCurrentNodeIndex].children[0], pStaticPropLeafLump );
			nLeafCount += AddStaticPropLeaves( vOrigin, m_NodeList[nCurrentNodeIndex].children[1], pStaticPropLeafLump );
			return nLeafCount;
		}
	}

	Assert( - ( nCurrentNodeIndex + 1 ) < m_LeafList.Count() );
	StaticPropLeafLump_t leafLumpEntry;
	leafLumpEntry.m_Leaf = -( nCurrentNodeIndex + 1 );
	pStaticPropLeafLump->AddToTail( leafLumpEntry );
	return 1;
}

void CMemoryBSPFile::WriteGameLumpData( bool bPurgeWhenComplete )
{
	WriteLump( LUMP_GAME_LUMP, m_GameLumpData );
	if ( bPurgeWhenComplete )
	{
		m_GameLumpData.Purge();
	}
}

void CMemoryBSPFile::BuildEntityData()
{
	CUtlBuffer textBuffer( 0, 0, CUtlBuffer::TEXT_BUFFER );
	// @TODO: allocating 256K in a blob seems potentially bad on X360
	textBuffer.EnsureCapacity( 256 * 1024 );

	const int MAX_ELEMENT_LENGTH = MAX_KEYVALUE_LEN;
	const int MAX_LINE_LENGTH = 2 * MAX_ELEMENT_LENGTH + 10;
	char key[MAX_ELEMENT_LENGTH], value[MAX_ELEMENT_LENGTH], line[MAX_LINE_LENGTH];
	const MapEntityKeyValuePair_t *pKeyValuePairs = m_pMapFile->GetKeyValuePairs();

	// Entities with BSP brush data need to write out the index of their model
	// (the world model is 0, and subsequent models are 1:1 with entities containing brush data)
	int nModelIndex = 1;

	for ( int nEntity = 0; nEntity < m_pMapFile->GetEntityCount(); ++ nEntity )
	{
		const MapEntity_t *pEntity = &m_pMapFile->GetEntities()[nEntity];
		if ( pEntity->m_nNumKVPairs > 0 && !m_EntityExclusionFlags.IsBitSet( nEntity ) )
		{
			textBuffer.PutString( "{\n" );

			// Write out mins/maxs for the world entity
			if ( nEntity == 0 )
			{
				Q_strncpy( key, "world_maxs", MAX_ELEMENT_LENGTH );
				Q_snprintf( value, MAX_ELEMENT_LENGTH, "%d %d %d", ( int )m_ModelList[0].maxs.x, ( int )m_ModelList[0].maxs.y, ( int )m_ModelList[0].maxs.z );
				// "key" "value"
				Q_snprintf( line, MAX_LINE_LENGTH, "\"%s\" \"%s\"\n", key, value );
				textBuffer.PutString( line );
				Q_strncpy( key, "world_mins", MAX_ELEMENT_LENGTH );
				Q_snprintf( value, MAX_ELEMENT_LENGTH, "%d %d %d", ( int )m_ModelList[0].mins.x, ( int )m_ModelList[0].mins.y, ( int )m_ModelList[0].mins.z );
				// "key" "value"
				Q_snprintf( line, MAX_LINE_LENGTH, "\"%s\" \"%s\"\n", key, value );
				textBuffer.PutString( line );
			}

			// If this entity references BSP brushes, add a key for "model" of the form
			// "*N" where N is the corresponding BSP model index.
			if ( nEntity >= 1 && pEntity->m_nNumBrushes > 0 )
			{
				Q_strncpy( key, "model", MAX_ELEMENT_LENGTH );
				Q_snprintf( value, MAX_ELEMENT_LENGTH, "*%i", nModelIndex );
				++ nModelIndex;
				// "key" "value"
				Q_snprintf( line, MAX_LINE_LENGTH, "\"%s\" \"%s\"\n", key, value );
				textBuffer.PutString( line );
			}

			int nStartPair = pEntity->m_nFirstKVPairIndex;
			int nEndPair = pEntity->m_nFirstKVPairIndex + pEntity->m_nNumKVPairs - 1;

			// Write non-connection key-value pairs out in reverse order, followed
			// by connection key-value pairs in forward order
			// (this matches VBSP's convention).
			for ( int nPair = nEndPair; nPair >= nStartPair; -- nPair )
			{
				if ( !pKeyValuePairs[nPair].m_bIsConnection )
				{
					Q_strncpy( key, pKeyValuePairs[nPair].m_pKey, MAX_ELEMENT_LENGTH );
					StripTrailingJunkCharacters( key );
					Q_strncpy( value, pKeyValuePairs[nPair].m_pValue, MAX_ELEMENT_LENGTH );
					StripTrailingJunkCharacters( value );
					// "key" "value"
					Q_snprintf( line, MAX_LINE_LENGTH, "\"%s\" \"%s\"\n", key, value );
					textBuffer.PutString( line );
				}
			}
			for ( int nPair = nStartPair; nPair <= nEndPair; ++ nPair )
			{
				if ( pKeyValuePairs[nPair].m_bIsConnection )
				{
					Q_strncpy( key, pKeyValuePairs[nPair].m_pKey, MAX_ELEMENT_LENGTH );
					StripTrailingJunkCharacters( key );
					Q_strncpy( value, pKeyValuePairs[nPair].m_pValue, MAX_ELEMENT_LENGTH );
					StripTrailingJunkCharacters( value );
					// "key" "value"
					Q_snprintf( line, MAX_LINE_LENGTH, "\"%s\" \"%s\"\n", key, value );
					textBuffer.PutString( line );
				}
			}
			textBuffer.PutString( "}\n" );
		}
	}

	// @TODO: get rid of extra copy?
	m_EntityData.SetCount( textBuffer.TellPut() + 1 );
	memcpy( m_EntityData.Base(), textBuffer.Base(), textBuffer.TellPut() );
	// NULL string terminator
	m_EntityData[textBuffer.TellPut()] = 0;
}

void CMemoryBSPFile::StripTrailingJunkCharacters( char *pString )
{
	char *s = pString + strlen( pString );
	while ( s >= pString && *s <= 32 )
	{
		*s = 0;
		s--;
	}
}

void CMemoryBSPFile::WriteEntityData( bool bPurgeWhenComplete )
{
	WriteLump( LUMP_ENTITIES, m_EntityData );
	if ( bPurgeWhenComplete )
	{
		m_EntityData.Purge();
	}
}

void CMemoryBSPFile::BuildVisibilityData()
{
	// # of clusters, followed by PVS and PAS offset for each cluster
	int nNumClusters = m_pSimpleBSPFile->GetClusterCount();
	int nRowLength = ( nNumClusters + 7 ) / 8;
	const byte *pVisibilityData = m_pSimpleBSPFile->GetVisibilityData();
	
	CUtlBuffer visDataLumpHeader( 0, 0, 0 );
	visDataLumpHeader.PutInt( nNumClusters );

	// Header Size:
	// sizeof( int32 ) + 2 * nNumClusters * sizeof( int32 );

	// First integer is the # of clusters
	m_VisibilityData.AddMultipleToTail( sizeof( int32 ), ( byte * )&nNumClusters);
	// Next comes 2 integers per cluster: offset to start of PVS data and offset to start of PAS data (identical for now)
	m_VisibilityData.AddMultipleToTail( 2 * nNumClusters * sizeof( int32 ) );
	int nHeaderOffset = sizeof( int32 );

	for ( int i = 0; i < nNumClusters; ++ i )
	{
		// Fill in the two integers in the header
		*( ( int * )&m_VisibilityData[nHeaderOffset] ) = m_VisibilityData.Count();
		nHeaderOffset += sizeof( int32 );
		*( ( int * )&m_VisibilityData[nHeaderOffset] ) = m_VisibilityData.Count();
		nHeaderOffset += sizeof( int32 );

		// Compress a row at a time, adding the compressed vis data to the end of the array
		for ( int j = 0; j < nRowLength; ++ j )
		{
			int nSrcByteIndex = i * nRowLength + j;
			m_VisibilityData.AddToTail( pVisibilityData[nSrcByteIndex] );
			if ( pVisibilityData[nSrcByteIndex] == 0 )
			{
				int nRepetitions = 1;
				// Run-length encoding (RLE):
				// Keep iterating through this row and chomp up to 255 zero'ed entries
				++ j;
				for ( ; j < nRowLength; ++ j )
				{
					nSrcByteIndex = i * nRowLength + j;
					if ( pVisibilityData[nSrcByteIndex] != 0 || nRepetitions == 255 )
						break;
					++ nRepetitions;
				}
				m_VisibilityData.AddToTail( nRepetitions );
				-- j; // back up by 1
			}
		}
	}
}

void CMemoryBSPFile::WriteVisibilityData( bool bPurgeWhenComplete )
{
	WriteLump( LUMP_VISIBILITY, m_VisibilityData );
	if ( bPurgeWhenComplete )
	{
		m_VisibilityData.Purge();
	}
}

void CMemoryBSPFile::BuildDisplacements()
{
	int nTotalVertices = 0, nTotalTriangles = 0, nTotalMultiBlends = 0;
	for ( int i = 0; i < m_pMapFile->GetDisplacementCount(); ++ i )
	{
		const CMapDisplacement *pMapDisplacement = &m_pMapFile->GetDisplacements()[i];
		nTotalVertices += pMapDisplacement->m_Vertices.Count();
		Assert( pMapDisplacement->m_Vertices.Count() == NUM_DISP_POWER_VERTS( pMapDisplacement->m_nPower ) );
		nTotalTriangles += pMapDisplacement->m_TriangleTags.Count();
		Assert( pMapDisplacement->m_TriangleTags.Count() == NUM_DISP_POWER_TRIS( pMapDisplacement->m_nPower ) );
		if ( ( pMapDisplacement->m_nFlags & DISP_INFO_FLAG_HAS_MULTIBLEND ) != 0 )
		{
			nTotalMultiBlends += pMapDisplacement->m_Vertices.Count();
		}
	}

	m_DisplacementList.SetCount( m_pMapFile->GetDisplacementCount() );
	m_DisplacementHelperList.SetCount( m_pMapFile->GetDisplacementCount() );
	m_DisplacementVertexList.SetCount( nTotalVertices );
	m_DisplacementTriangleList.SetCount( nTotalTriangles );
	m_DisplacementMultiBlendList.SetCount( nTotalMultiBlends );

	int nCurrentVertexIndex = 0, nCurrentTriangleIndex = 0, nCurrentMultiBlendIndex = 0;

	Assert( m_pSimpleBSPFile->GetDisplacementFaceCount() == m_pMapFile->GetDisplacementCount() );

	for ( int i = 0; i < m_pMapFile->GetDisplacementCount(); ++ i )
	{
		ddispinfo_t *pFileDisplacement = &m_DisplacementList[i];
		const CMapDisplacement *pMapDisplacement = &m_pMapFile->GetDisplacements()[i];
		const CBSPFace *pBSPFace = &m_pSimpleBSPFile->GetDisplacementFaces()[i];
		
		CDispVert *pFileVertex = &m_DisplacementVertexList[nCurrentVertexIndex];
		CDispTri *pFileTriangle = &m_DisplacementTriangleList[nCurrentTriangleIndex];

		pFileDisplacement->startPosition = pMapDisplacement->m_vStartPosition;
		pFileDisplacement->m_iDispVertStart = nCurrentVertexIndex;
		pFileDisplacement->m_iDispTriStart = nCurrentTriangleIndex;
		nCurrentVertexIndex += pMapDisplacement->m_Vertices.Count();
		nCurrentTriangleIndex += pMapDisplacement->m_TriangleTags.Count();

		pFileDisplacement->power = pMapDisplacement->m_nPower;
		// High bit set indicates that the field contains 'flags', not 'minimum tessellation'
		pFileDisplacement->minTess = pMapDisplacement->m_nFlags | DISP_INFO_FLAG_MAGIC;
		pFileDisplacement->smoothingAngle = 0.0f;
		pFileDisplacement->contents = pMapDisplacement->m_ContentsFlags;
		pFileDisplacement->m_iMapFace = pBSPFace->m_nSerializedFaceIndex;

		// Unused
		pFileDisplacement->m_iLightmapAlphaStart = 0;
		pFileDisplacement->m_iLightmapSamplePositionStart = 0;

		// @TODO: this is silly, we need to have a structure-of-arrays to use the CCoreDispInfo helper functions
		// instead of an array of structures.
		Vector vDisplacements[MAX_DISPVERTS];
		float flDisplacementDistances[MAX_DISPVERTS];
		float flDisplacementAlphas[MAX_DISPVERTS];
		CDispMultiBlend vDisplacementMultiBlends[MAX_DISPVERTS];

		for ( int j = 0; j < pMapDisplacement->m_Vertices.Count(); ++ j )
		{
			Vector v;
			VectorScale( pMapDisplacement->m_Vertices[j].m_vNormal, pMapDisplacement->m_Vertices[j].m_flDistance, v );
			VectorAdd( v, pMapDisplacement->m_Vertices[j].m_vOffset, v );
			float flDistance = VectorLength( v );
			VectorNormalize( v );
			pFileVertex[j].m_vVector = v;
			pFileVertex[j].m_flDist = flDistance;
			pFileVertex[j].m_flAlpha = pMapDisplacement->m_Vertices[j].m_flAlpha;
			
			vDisplacements[j] = v;
			flDisplacementDistances[j] = flDistance;
			flDisplacementAlphas[j] = pMapDisplacement->m_Vertices[j].m_flAlpha;

			if ( ( pMapDisplacement->m_nFlags & DISP_INFO_FLAG_HAS_MULTIBLEND ) != 0 )
			{
				vDisplacementMultiBlends[j].m_vMultiBlend = pMapDisplacement->m_Vertices[j].m_vMultiBlend;
				m_DisplacementMultiBlendList[nCurrentMultiBlendIndex].m_vMultiBlend = pMapDisplacement->m_Vertices[j].m_vMultiBlend;

				for( int k = 0; k < MAX_MULTIBLEND_CHANNELS; ++ k )
				{
					vDisplacementMultiBlends[j].m_vMultiBlendColors[k] = pMapDisplacement->m_Vertices[j].m_vMultiBlendColors[k];
					m_DisplacementMultiBlendList[nCurrentMultiBlendIndex].m_vMultiBlendColors[k] = pMapDisplacement->m_Vertices[j].m_vMultiBlendColors[k];
				}
				++ nCurrentMultiBlendIndex;
			}
		}

		for ( int j = 0; j < pMapDisplacement->m_TriangleTags.Count(); ++ j )
		{
			pFileTriangle[j].m_uiTags = pMapDisplacement->m_TriangleTags[j];
		}

		m_DisplacementHelperList[i] = new CCoreDispInfo;
		CCoreDispInfo *pCoreDispInfo = m_DisplacementHelperList[i];
		pCoreDispInfo->SetListIndex( i );
		pCoreDispInfo->SetDispUtilsHelperInfo( m_DisplacementHelperList.Base(), m_DisplacementHelperList.Count() );

		CCoreDispSurface *pSurface = pCoreDispInfo->GetSurface();

		MapBrushContentsFlags_t contents = pMapDisplacement->m_ContentsFlags;
		if ( ( contents & ( ALL_VISIBLE_CONTENTS | CONTENTS_PLAYERCLIP | CONTENTS_MONSTERCLIP ) ) == 0 )
		{
			contents |= CONTENTS_SOLID;
		}
		pSurface->SetContents( contents );
		
		pSurface->SetPointCount( 4 );
		Vector2D vTexCoords[4] = {Vector2D(0,0),Vector2D(0,1),Vector2D(1,0),Vector2D(1,1)};
		for ( int j = 0; j < 4; ++ j )
		{
			pSurface->SetPoint( j, pBSPFace->m_Polygon.m_Points[j] );
			pSurface->SetTexCoord( j, vTexCoords[j] );
		}

		pSurface->SetPointStart( pMapDisplacement->m_vStartPosition );
		pSurface->FindSurfPointStartIndex();
		pSurface->AdjustSurfPointData();
		pSurface->SetLuxelU( 0 );
		pSurface->SetLuxelV( 0 );

		pCoreDispInfo->InitDispInfo( 
			pFileDisplacement->power, 
			pFileDisplacement->minTess, 
			pFileDisplacement->smoothingAngle,
			flDisplacementAlphas,
			vDisplacements,
			flDisplacementDistances,
			pMapDisplacement->m_nFlags,
			vDisplacementMultiBlends );

		pCoreDispInfo->Create();
	}

	// Set up neighbor data
	FindNeighboringDispSurfs( m_DisplacementHelperList.Base(), m_DisplacementHelperList.Count() );
	for ( int i = 0; i < m_DisplacementHelperList.Count(); ++ i )
	{
		for ( int j = 0; j < 4; ++ j )
		{
			m_DisplacementList[i].m_EdgeNeighbors[j] = *m_DisplacementHelperList[i]->GetEdgeNeighbor( j );
			m_DisplacementList[i].m_CornerNeighbors[j] = *m_DisplacementHelperList[i]->GetCornerNeighbors( j );
		}
	}

	// Set up allowed vertex lists
	SetupAllowedVerts( m_DisplacementHelperList.Base(), m_DisplacementHelperList.Count() );
	for ( int i = 0; i < m_DisplacementHelperList.Count(); ++ i )
	{
		Assert( m_DisplacementHelperList[i]->GetAllowedVerts().GetNumDWords() == sizeof( m_DisplacementList[i].m_AllowedVerts ) / sizeof( uint32 ) );
		for ( int j = 0; j < m_DisplacementHelperList[i]->GetAllowedVerts().GetNumDWords(); ++ j )
		{
			m_DisplacementList[i].m_AllowedVerts[j] = m_DisplacementHelperList[i]->GetAllowedVerts().GetDWord( j );
		}
	}
}

void CMemoryBSPFile::WriteDisplacements( bool bPurgeWhenComplete )
{
	// Displacements reference this sample
	byte dummyLightmapSamplePositionData[4] = { 0, 0, 0, 0 };
	WriteLump( LUMP_DISP_LIGHTMAP_SAMPLE_POSITIONS, dummyLightmapSamplePositionData, sizeof( dummyLightmapSamplePositionData ) );

	WriteLump( LUMP_DISPINFO, m_DisplacementList );
	WriteLump( LUMP_DISP_VERTS, m_DisplacementVertexList );
	WriteLump( LUMP_DISP_TRIS, m_DisplacementTriangleList );
	WriteLump( LUMP_DISP_MULTIBLEND, m_DisplacementMultiBlendList );

	if ( bPurgeWhenComplete )
	{
		m_DisplacementList.Purge();
		m_DisplacementVertexList.Purge();
		m_DisplacementTriangleList.Purge();
		m_DisplacementMultiBlendList.Purge();
	}
}

//-----------------------------------------------------------------------------
// Builds and emits all physics collision data for world brushes, 
// entities, and displacements.
//-----------------------------------------------------------------------------
void CMemoryBSPFile::BuildPhysicsCollisionData()
{
	// @TODO: The first time this function is called, it appears to make ~81 allocations (~27 KB total) 
	// that are not freed until process termination.  Subsequent calls do not allocate anything.
	CreateInterfaceFn physicsFactory = GetPhysicsFactory();
	IPhysicsCollision *pPhysicsCollision = NULL;
	IPhysicsSurfaceProps *pPhysicsProperties = NULL;

	if ( physicsFactory != NULL )
	{
		pPhysicsCollision = ( IPhysicsCollision * )physicsFactory( VPHYSICS_COLLISION_INTERFACE_VERSION, NULL );
		pPhysicsProperties = ( IPhysicsSurfaceProps * )physicsFactory( VPHYSICS_SURFACEPROPS_INTERFACE_VERSION, NULL );
	}

	if ( pPhysicsCollision == NULL || pPhysicsProperties == NULL )
	{
		Log_Error( LOG_VBSP2, "Cannot instantiate necessary physics interfaces to build collision data.\n" );
		return;
	}

	// This array maps texture data indices (which correspond to unique materials) to
	// surface property indices, which are owned by the physics surface properties system
	// (accessed via the IPhysicsSurfaceProps interface).
	// 8k on the stack
	int surfacePropertyList[MAX_MAP_TEXDATA];
	memset( surfacePropertyList, -1, sizeof( surfacePropertyList ) );
	LoadSurfaceProperties( g_pFullFileSystem, pPhysicsProperties, m_pMapFile, surfacePropertyList );

	// 20k on the stack
	CUtlVector< CPhysCollisionEntry * > collisionList[MAX_MAP_MODELS];
	// 4k on the stack
	CTextBuffer *pTextBuffer[MAX_MAP_MODELS];
	int nNumPhysModels = 0, nTotalSize = 0;
	// This array maps surface property indices to a sequential list of properties actually used.
	// This compacted list is serialized with the physics data later in the function.
	CUtlVector< int > worldPropertyRemapList;
	
	for ( int nModel = 0; nModel < m_ModelList.Count(); ++ nModel )
	{
		if ( nModel == 0 )
		{
			// World model
			CPhysCollisionEntry *pEntry;
			
			pEntry = CreateWorldPhysicsModels( pPhysicsCollision, &worldPropertyRemapList, surfacePropertyList, &m_ModelList[nModel], MASK_SOLID & (~CONTENTS_GRATE) );
			if ( pEntry ) 
				collisionList[nModel].AddToTail( pEntry );
			pEntry = CreateWorldPhysicsModels( pPhysicsCollision, &worldPropertyRemapList, surfacePropertyList, &m_ModelList[nModel], CONTENTS_GRATE );
			if ( pEntry ) 
				collisionList[nModel].AddToTail( pEntry );
			pEntry = CreateWorldPhysicsModels( pPhysicsCollision, &worldPropertyRemapList, surfacePropertyList, &m_ModelList[nModel], CONTENTS_PLAYERCLIP );
			if ( pEntry ) 
				collisionList[nModel].AddToTail( pEntry );
			pEntry = CreateWorldPhysicsModels( pPhysicsCollision, &worldPropertyRemapList, surfacePropertyList, &m_ModelList[nModel], CONTENTS_MONSTERCLIP );
			if ( pEntry ) 
				collisionList[nModel].AddToTail( pEntry );

			BuildDisplacementVirtualMesh( pPhysicsCollision );
		}
		else
		{
			CPhysCollisionEntry *pEntry = CreatePhysicsModel( pPhysicsCollision, pPhysicsProperties, surfacePropertyList, &m_ModelList[nModel] );
			if ( pEntry ) 
				collisionList[nModel].AddToTail( pEntry );
		}

		pTextBuffer[nModel] = NULL;
		if ( collisionList[nModel].Count() == 0 )
		{
			continue;
		}

		pTextBuffer[nModel] = new CTextBuffer();
		for ( int i = 0; i < collisionList[nModel].Count(); ++ i )
		{
			collisionList[nModel][i]->WriteToTextBuffer( pTextBuffer[nModel], i );
			nTotalSize += collisionList[nModel][i]->GetCollisionBinarySize( pPhysicsCollision ) + sizeof( int32 );
		}

		if ( nModel == 0 )
		{
			// This section only appears in the world's collision text
			pTextBuffer[nModel]->WriteText( "virtualterrain {}\n" );
			if ( worldPropertyRemapList.Count() > 0 )
			{
				pTextBuffer[nModel]->WriteText( "materialtable {\n" );
				for ( int i = 0; i < worldPropertyRemapList.Count(); ++ i )
				{
					int nPropertyIndex = worldPropertyRemapList[i];
					if ( nPropertyIndex < 0 )
					{
						pTextBuffer[nModel]->WriteIntKey( "default", i + 1 );
					}
					else
					{
						pTextBuffer[nModel]->WriteIntKey( pPhysicsProperties->GetPropName( nPropertyIndex ), i + 1 );
					}
				}
				pTextBuffer[nModel]->WriteText( "}\n" );
			}
		}

		pTextBuffer[nModel]->Terminate();
		nTotalSize += pTextBuffer[nModel]->GetSize();
		++ nNumPhysModels;
	}

	//  Add one for end-of-list marker
	++ nNumPhysModels;

	CUtlVector< byte > collisionBinaryScratch;

	int nPhysCollideSize = nTotalSize + ( nNumPhysModels * sizeof( dphysmodel_t ) );
	
	m_PhysicsCollideData.EnsureCapacity( nPhysCollideSize );
	
	for ( int nModel = 0; nModel < m_ModelList.Count(); ++ nModel )
	{
		if ( pTextBuffer[nModel] != NULL )
		{
			dphysmodel_t physModel;
			physModel.modelIndex = nModel;
			physModel.solidCount = collisionList[nModel].Count();
			physModel.dataSize = sizeof( int32 ) * physModel.solidCount;
			for ( int iSolid = 0; iSolid < physModel.solidCount; ++ iSolid )
			{
				physModel.dataSize += collisionList[nModel][iSolid]->GetCollisionBinarySize( pPhysicsCollision );
			}
			physModel.keydataSize = pTextBuffer[nModel]->GetSize();

			m_PhysicsCollideData.AddMultipleToTail( sizeof( dphysmodel_t ), ( byte * )&physModel );
			
			for ( int iSolid = 0; iSolid < physModel.solidCount; ++ iSolid )
			{
				int nCollideSize = collisionList[nModel][iSolid]->GetCollisionBinarySize( pPhysicsCollision );

				m_PhysicsCollideData.AddMultipleToTail( sizeof( int32 ), ( byte * )&nCollideSize );
				
				collisionBinaryScratch.EnsureCount( nCollideSize );				
				collisionList[nModel][iSolid]->WriteCollisionBinary( pPhysicsCollision, collisionBinaryScratch.Base() );
				m_PhysicsCollideData.AddMultipleToTail( nCollideSize, collisionBinaryScratch.Base() );
 				collisionList[nModel][iSolid]->Cleanup( pPhysicsCollision );
				delete collisionList[nModel][iSolid];
			}

			m_PhysicsCollideData.AddMultipleToTail( pTextBuffer[nModel]->GetSize(), ( byte * )pTextBuffer[nModel]->GetData() );
		}

		delete pTextBuffer[nModel];
	}

	dphysmodel_t endOfList;
	endOfList.modelIndex = -1;
	endOfList.dataSize = -1;
	endOfList.keydataSize = 0;
	endOfList.solidCount = 0;

	m_PhysicsCollideData.AddMultipleToTail( sizeof( dphysmodel_t ), ( byte * )&endOfList );
	Assert( nPhysCollideSize == m_PhysicsCollideData.Count() );
}

//-----------------------------------------------------------------------------
// Builds physics collision data for world brushes.
//-----------------------------------------------------------------------------
CPhysCollisionEntry * CMemoryBSPFile::CreateWorldPhysicsModels( 
	IPhysicsCollision *pPhysicsCollision,
	CUtlVector< int > *pWorldPropertyRemapList, 
	const int *pSurfacePropertyList, 
	const dmodel_t *pModel,
	MapBrushContentsFlags_t contentsMask )
{

	CPhysConvexBuilder physConvexBuilder( 0.0f, contentsMask, m_pMapFile, pPhysicsCollision );
	physConvexBuilder.BuildConvexes( pModel->headnode, m_NodeList, m_LeafList, m_LeafBrushList );
	int nCount = physConvexBuilder.GetPhysConvexCount();

	if ( nCount > 0 )
	{
		CPhysCollide *pCollide = pPhysicsCollision->ConvertConvexToCollide( physConvexBuilder.GetPhysConvexes(), nCount );
		ICollisionQuery *pQuery = pPhysicsCollision->CreateQueryModel( pCollide );		
		int nConvexCount = pQuery->ConvexCount();
		for ( int i = 0; i < nConvexCount; ++ i )
		{
			int nTriCount = pQuery->TriangleCount( i );
			int nBrushIndex = pQuery->GetGameData( i );
			Vector vPoints[3];
			for ( int j = 0; j < nTriCount; ++ j )
			{
				pQuery->GetTriangleVerts( i, j, vPoints );
				Vector vNormal = TriangleNormal( vPoints[0], vPoints[1], vPoints[2] );
				const MapBrushSide_t *pClosestBrushSide = FindClosestBrushSide( nBrushIndex, vNormal );

				if ( pClosestBrushSide->m_nTextureInfoIndex != NODE_TEXTURE_INFO_INDEX )
				{
					int nTexDataIndex = m_pMapFile->GetTextureInfos()[pClosestBrushSide->m_nTextureInfoIndex].m_nTextureDataIndex;
					Assert( nTexDataIndex < MAX_MAP_TEXDATA );
					pQuery->SetTriangleMaterialIndex( i, j, RemapWorldMaterial( pWorldPropertyRemapList, pSurfacePropertyList[nTexDataIndex] ) );
				}
			}
		}
		pPhysicsCollision->DestroyQueryModel( pQuery );

		CPhysCollisionEntryStaticSolid *pSolid = new CPhysCollisionEntryStaticSolid( pCollide, contentsMask );
		return pSolid;
	}

	return NULL;
}

//-----------------------------------------------------------------------------
// Builds all physics collision data for entities.
//-----------------------------------------------------------------------------
CPhysCollisionEntry * CMemoryBSPFile::CreatePhysicsModel( 
	IPhysicsCollision *pPhysicsCollision,
	IPhysicsSurfaceProps *pPhysicsProperties,
	const int *pSurfacePropertyList,
	const dmodel_t *pModel )
{
	const float flPhysCollideShrinkAmount = 0.5f;
	CPhysConvexBuilder physConvexBuilder( flPhysCollideShrinkAmount, MASK_SOLID | CONTENTS_PLAYERCLIP | CONTENTS_MONSTERCLIP | MASK_WATER, m_pMapFile, pPhysicsCollision );
	physConvexBuilder.BuildConvexes( pModel->headnode, m_NodeList, m_LeafList, m_LeafBrushList );
	int nCount = physConvexBuilder.GetPhysConvexCount();

	convertconvexparams_t params;
	params.Defaults();
	params.buildOuterConvexHull = nCount > 1 ? true : false;
	params.buildDragAxisAreas = true;
	Vector vSize = pModel->maxs - pModel->mins;

	float flMinSurfaceArea = -1.0f;
	for ( int i = 0; i < 3; ++ i )
	{
		int nOther = ( i + 1 ) % 3;
		int nCross = ( i + 2 ) % 3;
		float flSurfaceArea = vSize[nOther] * vSize[nCross];
		if ( flMinSurfaceArea < 0 || flSurfaceArea < flMinSurfaceArea )
		{
			flMinSurfaceArea = flSurfaceArea;
		}
	}

	// Comment ripped from ivp.cpp:
	// this can be really slow with super-large models and a low error tolerance
	// Basically you get a ray cast through each square of epsilon surface area on each OBB side
	// So compute it for 1% error (on the smallest side, less on larger sides)
	params.dragAreaEpsilon = clamp( flMinSurfaceArea * 1e-2f, 1.0f, 1024.0f );
	CPhysCollide *pCollide = pPhysicsCollision->ConvertConvexToCollideParams( physConvexBuilder.GetPhysConvexes(), nCount, params );

	if ( pCollide == NULL )
	{
		return NULL;
	}

	// Find set of properties on surface of this model
	const int nMaxProperties = 256;
	struct 
	{
		int nProperty;
		float flArea;
	} propertyList[nMaxProperties];

	// Default/sentinel value
	propertyList[0].nProperty = 0;
	propertyList[0].flArea = 1.0f;
	int nNumProperties = 1;

	if ( pModel->numfaces == 0 )
	{
		// NODRAW brushes have no faces
		int nFirstBrush = physConvexBuilder.FindFirstReferencedBrush();
		int nFirstBrushSide = m_pMapFile->GetBrushes()[nFirstBrush].m_nFirstSideIndex;
		int nFirstTexInfo = m_pMapFile->GetBrushSides()[nFirstBrushSide].m_nTextureInfoIndex;
		Assert( nFirstTexInfo >= 0 && nFirstTexInfo < m_pMapFile->GetTextureInfoCount() );
		int nFirstTexData = m_pMapFile->GetTextureInfos()[nFirstTexInfo].m_nTextureDataIndex;
		Assert( nFirstTexData >= 0 && nFirstTexData < MAX_MAP_TEXDATA );
		propertyList[nNumProperties].nProperty = pSurfacePropertyList[nFirstTexData];
		propertyList[nNumProperties].flArea = 2;
		++ nNumProperties;
	}

	for ( int i = 0; i < pModel->numfaces; ++ i )
	{
		dface_t *pFace = m_FaceList.Base() + i + pModel->firstface;
		int nTexDataIndex = m_pMapFile->GetTextureInfos()[pFace->texinfo].m_nTextureDataIndex;
		int nProperty = pSurfacePropertyList[nTexDataIndex];
		int j;
		for ( j = 0; j < nNumProperties; ++ j )
		{
			if ( propertyList[j].nProperty == nProperty )
			{
				propertyList[j].flArea += pFace->area;
				break;
			}
		}
		if ( j == nNumProperties && nNumProperties < nMaxProperties )
		{
			propertyList[nNumProperties].nProperty = nProperty;
			propertyList[nNumProperties].flArea = pFace->area;
			++ nNumProperties;
		}
	}

	// Choose the property with the greatest associated area
	int nLargestAreaIndex = 0;
	float flLargestArea = 0.0f;
	float flTotalArea = 0.0f;
	for ( int i = 0; i < nNumProperties; ++ i )
	{
		if ( propertyList[i].flArea > flLargestArea )
		{
			flLargestArea = propertyList[i].flArea;
			nLargestAreaIndex = i;
		}
		flTotalArea += propertyList[i].flArea;
	}

	float flMass;
	const char *pMaterialName = pPhysicsProperties->GetPropName( propertyList[nLargestAreaIndex].nProperty );
	float flDensity, flThickness;
	pPhysicsProperties->GetPhysicsProperties( propertyList[nLargestAreaIndex].nProperty, &flDensity, &flThickness, NULL, NULL );

	if ( flThickness != 0.0f )
	{
		// Shell material (hollow, encloses space); mass is proportional to surface area.
		flMass = flTotalArea * flThickness * flDensity * CUBIC_METERS_PER_CUBIC_INCH;
	}
	else
	{
		// Solid material, mass is proportional to volume.
		flMass = physConvexBuilder.GetTotalVolume() * flDensity * CUBIC_METERS_PER_CUBIC_INCH;
	}

	if ( flMass > VPHYSICS_MAX_MASS )
	{
		flMass = VPHYSICS_MAX_MASS;
	}

	return new CPhysCollisionEntrySolid( pCollide, pMaterialName, flMass, pPhysicsCollision->CollideVolume( pCollide ) );
}

//-----------------------------------------------------------------------------
// Builds and emits physics collision data for displacements.
//-----------------------------------------------------------------------------
void CMemoryBSPFile::BuildDisplacementVirtualMesh( IPhysicsCollision *pPhysicsCollision )
{
	// Step 1: build all of the virtual mesh objects
	CUtlVector< CPhysCollide * > virtualMeshes;
	virtualMeshes.SetCount( m_DisplacementHelperList.Count() );
	for ( int i = 0; i < m_DisplacementHelperList.Count(); ++ i )
	{
		CCoreDispInfo *pDispInfo = m_DisplacementHelperList[i];
		const CMapDisplacement *pMapDisplacement = m_pMapFile->GetDisplacements() + i;

		if ( ( pMapDisplacement->m_ContentsFlags & CONTENTS_SOLID ) != 0 )
		{
			// Use engine tessellation code to build a triangle list
			CUtlVector< unsigned short > indices;
			CSimpleBSPTessellateHelper helper;
			helper.m_pIndices = &indices;
			helper.m_pActiveVerts = pDispInfo->GetAllowedVerts().Base();
			helper.m_pPowerInfo = pDispInfo->GetPowerInfo();

			TesselateDisplacement( &helper );

			CSimpleBSPDisplacementMeshEvent meshHandler( indices.Base(), indices.Count(), pDispInfo );
			virtualmeshparams_t params;
			params.buildOuterHull = true;
			params.pMeshEventHandler = &meshHandler;
			params.userData = &meshHandler;
			virtualMeshes[i] = pPhysicsCollision->CreateVirtualMesh( params );
		}
		else
		{
			virtualMeshes[i] = NULL;
		}
	}

	// Step 2: serialize the virtual mesh objects and write out the lump to the BSP file
	CUtlVector< char > collideSerializeBuffer;
	dphysdisp_t header;
	header.numDisplacements = m_DisplacementHelperList.Count();
	m_PhysicsDisplacementData.AddMultipleToTail( sizeof( header ), ( byte * )&header );
	int nTotalSize = 0;

	for ( int i = 0; i < header.numDisplacements; ++ i )
	{
		int nCollideSize = -1;
		if ( virtualMeshes[i] != NULL )
		{
			nCollideSize = pPhysicsCollision->CollideSize( virtualMeshes[i] );
			collideSerializeBuffer.EnsureCount( nCollideSize );
			nTotalSize += nCollideSize;
		}
		m_PhysicsDisplacementData.AddMultipleToTail( sizeof( short ), ( byte * )&nCollideSize );
	}

	for ( int i = 0; i < header.numDisplacements; ++ i )
	{
		if ( virtualMeshes[i] != NULL )
		{
			int nBytesWritten = pPhysicsCollision->CollideWrite( collideSerializeBuffer.Base(), virtualMeshes[i] );
			m_PhysicsDisplacementData.AddMultipleToTail( nBytesWritten, ( byte * )collideSerializeBuffer.Base() );
		}
	}

	int nPhysicsDisplacementSize = sizeof( header ) + sizeof( uint16 ) * header.numDisplacements + nTotalSize;
	Assert( m_PhysicsDisplacementData.Count() == nPhysicsDisplacementSize );
	nPhysicsDisplacementSize;
}

const MapBrushSide_t *CMemoryBSPFile::FindClosestBrushSide( int nBrushIndex, const Vector &vNormal )
{
	const MapBrush_t *pBrush = &m_pMapFile->GetBrushes()[nBrushIndex];
	const MapBrushSide_t *pBestSide = NULL;
	float flBest = -1.0f;

	for ( int i = 0; i < pBrush->m_nNumSides; ++ i )
	{
		const MapBrushSide_t *pSide = &m_pMapFile->GetBrushSides()[pBrush->m_nFirstSideIndex + i];
		const Plane_t *pPlane = &m_PlaneHash.m_Planes[pSide->m_nPlaneIndex];
		float flDot = DotProduct( pPlane->m_vNormal, vNormal );
		if ( flDot > flBest )
		{
			flBest = flDot;
			pBestSide = pSide;
		}
	}

	return pBestSide;
}

//-----------------------------------------------------------------------------
// Builds/accesses a table mapping surface property indices (owned
// by the physics surface properties system, IPhysicsSurfaceProps)
// to a sequential list of those surface properties actually used in this
// BSP file.
//-----------------------------------------------------------------------------
int CMemoryBSPFile::RemapWorldMaterial( CUtlVector< int > *pWorldPropertyRemapList, int nSurfacePropertyIndex )
{
	for ( int i = 0; i < pWorldPropertyRemapList->Count(); ++ i )
	{
		if ( (*pWorldPropertyRemapList)[i] == nSurfacePropertyIndex )
		{
			return i + 1;
		}
	}

	// remapped material indices are stored with 7 bits
	Assert( pWorldPropertyRemapList->Count() < 126 );
	return pWorldPropertyRemapList->AddToTail( nSurfacePropertyIndex ) + 1;
}

void CMemoryBSPFile::WritePhysicsCollisionData( bool bPurgeWhenComplete )
{
	WriteLump( LUMP_PHYSDISP, m_PhysicsDisplacementData );
	WriteLump( LUMP_PHYSCOLLIDE, m_PhysicsCollideData );

	if ( bPurgeWhenComplete )
	{
		m_PhysicsDisplacementData.Purge();
		m_PhysicsCollideData.Purge();

		// Data that couldn't be purged earlier
		m_FaceList.Purge();
		m_ModelList.Purge();
		m_LeafList.Purge();
		m_LeafBrushList.Purge();
		m_NodeList.Purge();
	}
}

void CMemoryBSPFile::WriteLightingData( bool bPurgeWhenComplete )
{
	WriteLump( LUMP_LIGHTING, m_LightingData, LUMP_LIGHTING_VERSION );
	WriteLump( LUMP_WORLDLIGHTS, m_WorldLightsLDR, LUMP_WORLDLIGHTS_VERSION );
	WriteLump( LUMP_WORLDLIGHTS_HDR, m_WorldLightsHDR, LUMP_WORLDLIGHTS_VERSION );

	if ( bPurgeWhenComplete )
	{
		m_LightingData.Purge();
		m_WorldLightsLDR.Purge();
		m_WorldLightsHDR.Purge();
	}
}