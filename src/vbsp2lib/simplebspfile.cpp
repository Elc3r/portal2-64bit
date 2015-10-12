//============ Copyright (c) Valve Corporation, All rights reserved. ============
//
// Implementation of class to represent and serialize BSP files
//
//===============================================================================

#include "worldsize.h"
#include "cmdlib.h"
#include "bspflags.h"
#include "bspfile.h"
#include "bitvec.h"

#include "vbspmathutil.h"
#include "simplemapfile.h"

#include "simplebspfile.h"


//////////////////////////////////////////////////////////////////////////
// Forward Declarations
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------------
// Adds the given portal to the portal lists in the two specified nodes
// and also adds both nodes to the portal structure. 
// By convention, a portal's plane normal points from node 1 to node 0.
//-----------------------------------------------------------------------------
static void AttachPortalToNodes( CBSPPortal *pPortal, CBSPNode *pNode0, CBSPNode *pNode1 );

//-----------------------------------------------------------------------------
// Removes a portal from its two nodes' lists and clears out its node pointers.
//-----------------------------------------------------------------------------
static void DetachPortalFromNodes( CBSPPortal *pPortal );

//-----------------------------------------------------------------------------
// This function is used to reverse the order of brush lists to match
// VBSP1.  This is helpful for comparing differences between output from 
// the two programs, but is not at all needed for correctness.
//-----------------------------------------------------------------------------
static void ReverseBrushList( CUtlVector< CBSPBrush * > *pBrushList );

//-----------------------------------------------------------------------------
// Returns the first ("strongest") bit set in the contents flags.
// The lowest few bits of the contents flags determine the contents of a
// given brush, with lower bits being considered "stronger" than higher bits.
// See bspflags.h for the list of flags.
//-----------------------------------------------------------------------------
static MapBrushContentsFlags_t VisibleContents( MapBrushContentsFlags_t contents );

//-----------------------------------------------------------------------------
// Subdivide this face to ensure that lightmap luxel allocation is within
// the maximum size allowed per face.
//-----------------------------------------------------------------------------
static void SubdivideFaceForLightmaps( const CSimpleMapFile *pMapFile, CUtlVector< CBSPFace * > *pFaceList, int nOriginalFaceIndex );

static const int BSP_BLOCK_SIZE = 1024;
static const int BSP_BLOCK_SPACE = COORD_EXTENT / BSP_BLOCK_SIZE;
static const int BSP_BLOCK_OFFSET = BSP_BLOCK_SPACE / 2 + 1;
static const int BSP_BLOCK_MIN = -BSP_BLOCK_SPACE / 2;
static const int BSP_BLOCK_MAX = BSP_BLOCK_SPACE / 2 - 1;

//////////////////////////////////////////////////////////////////////////
// Public Implementation
//////////////////////////////////////////////////////////////////////////

CBSPNode::CBSPNode() : 
	m_pParent( NULL ),
	m_nSplitPlaneIndex( LEAF_PLANE_INDEX ),
	m_ContentsFlags( 0 ),
	m_bEntityCanReach( false ),
	m_nClusterIndex( INVALID_CLUSTER_INDEX )
{
	m_pChildren[0] = m_pChildren[1] = NULL;
	ClearBounds( m_vMinBounds, m_vMaxBounds );
}

CBSPNode::~CBSPNode()
{
	delete m_pChildren[0];
	delete m_pChildren[1];

	for ( int i = 0; i < m_ClippedBrushes.Count(); ++ i )
	{
		delete m_ClippedBrushes[i];
	}
}

CBSPNode *CBSPPortal::GetOtherNode( const CBSPNode *pNode ) const
{
	Assert( m_pNodes[0] == pNode || m_pNodes[1] == pNode ); 
	return ( m_pNodes[0] == pNode ) ? m_pNodes[1] : m_pNodes[0];
}

CBSPTree::CBSPTree() :
	m_pRoot( NULL )
{
	ClearBounds( m_vMinBounds, m_vMaxBounds );
}

CBSPTree::~CBSPTree()
{
	delete m_pRoot;
}

CBSPPortal::CBSPPortal() :
	m_pOnNode( NULL )
{
	m_pNodes[0] = m_pNodes[1] = NULL;
}

CBSPPortal::CBSPPortal( const CBSPPortal &other, Polygon_t *pPortalShape ) :
	m_pOnNode( other.m_pOnNode ),
	m_Plane( other.m_Plane )
{
	m_pNodes[0] = other.m_pNodes[0];
	m_pNodes[1] = other.m_pNodes[1];
	m_Polygon.m_Points.Swap( pPortalShape->m_Points );

	// This constructor is only used before faces get created (otherwise it doesn't
	// make sense to take a polygon in the initializer list)
	Assert( other.m_PortalFaces.Count() == 0 );
}

CBSPPortal::~CBSPPortal()
{
	for ( int i = 0; i < m_PortalFaces.Count(); ++ i )
	{
		delete m_PortalFaces[i];
	}
}

int CBSPPortal::GetNodeIndexForFace() const
{
	Assert( m_PortalFaces.Count() > 0 );
	MapBrushContentsFlags_t deltaContents = VisibleContents( m_pNodes[0]->m_ContentsFlags ^ m_pNodes[1]->m_ContentsFlags );
	Assert( deltaContents != 0 );

	bool bDrawNode0 = ( m_pNodes[0]->m_ContentsFlags & deltaContents ) == 0;
	bool bDrawNode1 = ( m_pNodes[1]->m_ContentsFlags & deltaContents ) == 0;
	bDrawNode1;

	// Exactly one of these booleans must be true
	Assert( ( bDrawNode0 ^ bDrawNode1 ) == true );

	return bDrawNode0 ? 0 : 1;
}

CBSPBrushSide::CBSPBrushSide() :
	m_nPlaneIndex( LEAF_PLANE_INDEX ),
	m_nTextureInfoIndex( 0 ),
	m_SurfaceFlags( 0 )
{
}

CBSPBrushSide::CBSPBrushSide( const MapBrushSide_t *pMapBrushSide ) :
	// All original map plane indices are still valid during BSP creation
	m_nPlaneIndex( pMapBrushSide->m_nPlaneIndex ),
	m_nTextureInfoIndex( pMapBrushSide->m_nTextureInfoIndex ),
	m_SurfaceFlags( pMapBrushSide->m_SurfaceFlags ),
	m_Polygon( pMapBrushSide->m_Polygon )
{	
}

CBSPBrush::CBSPBrush() :
	m_ContentsFlags( 0 ),
	m_pOriginalBrush( NULL ),
	m_nTempSplitSide( PLANE_SIDE_INVALID ),
	m_nSplitSide( PLANE_SIDE_INVALID )
{
	ClearBounds( m_vMinBounds, m_vMaxBounds );
}

CBSPBrush::CBSPBrush( const MapBrush_t *pMapBrush, const MapBrushSide_t *pMapBrushSides ) :
	m_vMinBounds( pMapBrush->m_vMinBounds ),
	m_vMaxBounds( pMapBrush->m_vMaxBounds ),
	m_ContentsFlags( pMapBrush->m_ContentsFlags ),
	m_pOriginalBrush( pMapBrush ),
	m_nTempSplitSide( PLANE_SIDE_INVALID ),
	m_nSplitSide( PLANE_SIDE_INVALID )
{
	for ( int i = 0; i < pMapBrush->m_nNumSides; ++ i )
	{
		const MapBrushSide_t *pMapBrushSide = &pMapBrushSides[pMapBrush->m_nFirstSideIndex + i];
		Assert( pMapBrushSide->m_Polygon.m_Points.Count() > 0 );
		m_Sides.AddToTail( CBSPBrushSide( pMapBrushSide ) );
	}
}

CBSPFace::CBSPFace() :
	m_nTextureInfoIndex( NODE_TEXTURE_INFO_INDEX ),
	m_nPlaneIndex( LEAF_PLANE_INDEX ),
	m_nDisplacementIndex( INVALID_DISPLACEMENT_INDEX ),
	m_nSerializedFaceIndex( -1 )
{
}

CBSPFace::CBSPFace( const CBSPBrush *pBrush, const CBSPBrushSide *pSide ) :
	m_nTextureInfoIndex( pSide->m_nTextureInfoIndex ),
	m_nPlaneIndex( pSide->m_nPlaneIndex ),
	m_nDisplacementIndex( INVALID_DISPLACEMENT_INDEX ),
	m_Polygon( pSide->m_Polygon ),
	m_nSerializedFaceIndex( -1 )
{	
}

CBSPFace::CBSPFace( const CBSPFace &other, Polygon_t *pPolygon ) :
	m_nTextureInfoIndex( other.m_nTextureInfoIndex ),
	m_nPlaneIndex( other.m_nPlaneIndex ),
	m_nDisplacementIndex( INVALID_DISPLACEMENT_INDEX ),
	m_nSerializedFaceIndex( -1 )
{
	m_Polygon.m_Points.Swap( pPolygon->m_Points );
}

CBSPModel::CBSPModel() :
	m_pTree( NULL )
{
	ClearBounds( m_vMinBounds, m_vMaxBounds );
}

CBSPModel::~CBSPModel()
{
	delete m_pTree;
	for ( int i = 0; i < m_DetailFaces.Count(); ++ i )
	{
		delete m_DetailFaces[i];
	}
	for ( int i = 0; i < m_Portals.Count(); ++ i )
	{
		delete m_Portals[i];
	}
}

CSimpleBSPFile::CSimpleBSPFile() :
	m_pMapFile( NULL ),
	m_nNextFaceIndex( 0 ),
	m_flVisibilityRadius( DEFAULT_VISIBILITY_RADIUS )
{
}

CSimpleBSPFile::~CSimpleBSPFile()
{
	for ( int i = 0; i < m_Models.Count(); ++ i )
	{
		delete m_Models[i];
	}
}

void CSimpleBSPFile::CreateFromMapFile( const CSimpleMapFile *pMapFile )
{
	m_pMapFile = pMapFile;	
	m_PlaneHash = *pMapFile->GetPlaneHash();

	for ( int i = 0; i < pMapFile->GetEntityCount(); ++ i )
	{
		const MapEntity_t *pEntity = &pMapFile->GetEntities()[i];
		
		if ( pEntity->m_nNumBrushes > 0 )
		{
			if ( i == 0 )
			{
				ProcessWorldEntity( pEntity );
			}
			else
			{
				ProcessEntity( pEntity );
			}

			// Compute mins/maxs for the model
			CBSPModel *pModel = m_Models[m_Models.Count() - 1];
			for ( int nBrush = 0; nBrush < pEntity->m_nNumBrushes; ++ nBrush )
			{
				const MapBrush_t *pBrush = m_pMapFile->GetBrushes() + ( pEntity->m_nFirstBrushIndex + nBrush );
				AddPointToBounds( pBrush->m_vMinBounds, pModel->m_vMinBounds, pModel->m_vMaxBounds );
				AddPointToBounds( pBrush->m_vMaxBounds, pModel->m_vMinBounds, pModel->m_vMaxBounds );
			}
		}
	}
}

//////////////////////////////////////////////////////////////////////////
// Private Implementation
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------------
// Processes the world entity (index 0) from the map file.
//-----------------------------------------------------------------------------
void CSimpleBSPFile::ProcessWorldEntity( const MapEntity_t *pEntity )
{
	CBSPModel *pModel = new CBSPModel();
	m_Models.AddToTail( pModel );
	Assert( m_Models.Count() == 1 );

	// Step 1: Build a BSP tree, starting with a coarse grid over the whole world.
	// Each finest-level grid node will contain a sub-tree built adaptively to match
	// the BSP brushes contained in that sector.
	pModel->m_pTree = new CBSPTree();
	
	int nBlockMin[2], nBlockMax[2];
	nBlockMin[0] = nBlockMin[1] = BSP_BLOCK_MIN;
	nBlockMax[0] = nBlockMax[1] = BSP_BLOCK_MAX;

	// Figure out X & Y bounds, snapped to block size
	for ( int i = 0; i < 2; ++ i )
	{
		if ( nBlockMax[i] * BSP_BLOCK_SIZE > m_pMapFile->GetMaxBounds()[i] )
		{
			nBlockMax[i] = floor( m_pMapFile->GetMaxBounds()[i] / BSP_BLOCK_SIZE );
		}
		if ( ( nBlockMin[i] + 1 ) * BSP_BLOCK_SIZE < m_pMapFile->GetMinBounds()[i] )
		{
			nBlockMin[i] = floor( m_pMapFile->GetMinBounds()[i] / BSP_BLOCK_SIZE );
		}
		if ( nBlockMin[i] < BSP_BLOCK_MIN ) nBlockMin[i] = BSP_BLOCK_MIN;
		if ( nBlockMax[i] > BSP_BLOCK_MAX ) nBlockMax[i] = BSP_BLOCK_MAX;
	}

	// Build sub-trees based on the solid-structural brushes contained within each grid node.
	CBSPNode *pBlockNodes[BSP_BLOCK_SPACE * BSP_BLOCK_SPACE] = { 0 };
	Assert( BSP_BLOCK_SPACE * BSP_BLOCK_SPACE > ( nBlockMax[0] - nBlockMin[0] + 1 ) * ( nBlockMax[1] - nBlockMin[1] + 1 ) );
	
	for ( int nY = nBlockMin[1]; nY <= nBlockMax[1]; ++ nY )
	{
		for ( int nX = nBlockMin[0]; nX <= nBlockMax[0]; ++ nX )
		{
			int nIndex = ( nY - nBlockMin[1] ) * ( nBlockMax[0] - nBlockMin[0] + 1 ) + ( nX - nBlockMin[0] );
			pBlockNodes[nIndex] = CreateGridNode( nX, nY );
		}
	}

	// Recursively split the world into a uniform grid and fill in the finest grid nodes with the sub-trees we just built.
	pModel->m_pTree->m_pRoot = GenerateBSPGrid( nBlockMin[0] - 1, nBlockMin[1] - 1, nBlockMax[0] + 1, nBlockMax[1] + 1, nBlockMin, nBlockMax, pBlockNodes );
	
	pModel->m_pTree->m_vMinBounds.x = nBlockMin[0] * BSP_BLOCK_SIZE;
	pModel->m_pTree->m_vMinBounds.y = nBlockMin[1] * BSP_BLOCK_SIZE;
	pModel->m_pTree->m_vMinBounds.z = m_pMapFile->GetMinBounds().z - 8;

	pModel->m_pTree->m_vMaxBounds.x = ( nBlockMax[0] + 1 ) * BSP_BLOCK_SIZE;
	pModel->m_pTree->m_vMaxBounds.y = ( nBlockMax[1] + 1 ) * BSP_BLOCK_SIZE;
	pModel->m_pTree->m_vMaxBounds.z = m_pMapFile->GetMaxBounds().z + 8;

	// Build portals from the root of the tree to the "outside-node" and then recursively build
	// portals between every neighboring node.
	BuildTreePortals( pModel->m_pTree, &pModel->m_Portals );

	// Figure out which areas of the BSP tree are accessible and solid-fill areas which are not
	// to reduce the complexity of the world.
	FloodEntities( pModel->m_pTree );

	// Turn all visible portals between solid and non-solid nodes into renderable faces.
	MakeFacesFromPortals( pModel );

	// Remove any nodes from the tree that are redundant (e.g. same properties on either side of a split-plane).
	// This function also fixes up any portals which pointed to this node.
	PruneNodes( pModel->m_pTree->m_pRoot, &pModel->m_Portals );

	// Depth-first scan the tree and number each portal face sequentially (used for BSP serialization).
	NumberPortalFaces( pModel->m_pTree->m_pRoot );

	// Recursively filter all detail brushes & faces down to the leaves.
	PopulateTreeWithDetail( 
		pModel->m_pTree, 
		m_pMapFile->GetWorldEntity()->m_nFirstBrushIndex, 
		m_pMapFile->GetWorldEntity()->m_nNumBrushes, 
		&pModel->m_DetailFaces );

	// For each non-solid leaf in the world BSP tree, figure out what other regions it can see
	// using a simple radial test.
	BuildRadialVisibilityData( m_Models[0]->m_pTree->m_pRoot );

	// For each displacement surface (supported on world entity only), create a new face.
	// Number them sequentially so they are output to file in the proper order relative to portal & detail faces.
	CreateDisplacementFaces();
}

//-----------------------------------------------------------------------------
// Processes a non-world entity (index > 0).
//-----------------------------------------------------------------------------
void CSimpleBSPFile::ProcessEntity( const MapEntity_t *pEntity )
{
	Vector vMin( MIN_COORD_INTEGER, MIN_COORD_INTEGER, MIN_COORD_INTEGER );
	Vector vMax( MAX_COORD_INTEGER, MAX_COORD_INTEGER, MAX_COORD_INTEGER );

	CUtlVector< CBSPBrush * > brushList;
	CreateBSPBrushList(
		m_pMapFile->GetBrushes() + pEntity->m_nFirstBrushIndex, 
		pEntity->m_nNumBrushes,
		true,
		true,
		vMin,
		vMax,
		&brushList );

	CBSPModel *pNewModel = new CBSPModel();
	m_Models.AddToTail( pNewModel );
	pNewModel->m_pTree = BuildBSPTree( &brushList, vMin, vMax );

	// See ProcessWorldEntity for comments on what these functions do
	BuildTreePortals( pNewModel->m_pTree, &pNewModel->m_Portals );
	MakeFacesFromPortals( pNewModel );
	PruneNodes( pNewModel->m_pTree->m_pRoot, &pNewModel->m_Portals );
	NumberPortalFaces( pNewModel->m_pTree->m_pRoot );
	PopulateTreeWithDetail( pNewModel->m_pTree, pEntity->m_nFirstBrushIndex, pEntity->m_nNumBrushes, &pNewModel->m_DetailFaces );
}

CBSPNode *CSimpleBSPFile::GenerateBSPGrid( int nMinX, int nMinY, int nMaxX, int nMaxY, int nAbsoluteMins[2], int nAbsoluteMaxs[2], CBSPNode **ppNodeList )
{
	// Creates a new leaf node by default
	CBSPNode *pNewNode;

	if ( nMinX == nMaxX && nMinY == nMaxY )
	{
		if ( nMinX < nAbsoluteMins[0] || nMaxX > nAbsoluteMaxs[0] || nMinY < nAbsoluteMins[1] || nMaxY > nAbsoluteMaxs[1] )
		{
			// boundary of the world, use an empty leaf
			pNewNode = new CBSPNode();
		}
		else
		{
			int nNodeIndex = ( nMinY - nAbsoluteMins[1] ) * ( nAbsoluteMaxs[0] - nAbsoluteMins[0] + 1 ) + ( nMinX - nAbsoluteMins[0] );
			pNewNode = ppNodeList[nNodeIndex];
			Assert( pNewNode != NULL );
		}
	}
	else
	{
		pNewNode = new CBSPNode();
	
		if ( nMaxX - nMinX > nMaxY - nMinY )
		{
			// Split along X axis
			int nMidX = nMinX + ( nMaxX - nMinX ) / 2 + 1;
			Vector vNormal( 1.0f, 0.0f, 0.0f );
			float flDistance = nMidX * BSP_BLOCK_SIZE;
			pNewNode->m_nSplitPlaneIndex = m_PlaneHash.FindPlaneIndex( vNormal, flDistance );
			pNewNode->m_pChildren[0] = GenerateBSPGrid( nMidX, nMinY, nMaxX, nMaxY, nAbsoluteMins, nAbsoluteMaxs, ppNodeList );
			pNewNode->m_pChildren[1] = GenerateBSPGrid( nMinX, nMinY, nMidX - 1, nMaxY, nAbsoluteMins, nAbsoluteMaxs, ppNodeList );
		}
		else
		{
			int nMidY = nMinY + ( nMaxY - nMinY ) / 2 + 1;
			Vector vNormal( 0.0f, 1.0f, 0.0f );
			float flDistance = nMidY * BSP_BLOCK_SIZE;
			pNewNode->m_nSplitPlaneIndex  = m_PlaneHash.FindPlaneIndex( vNormal, flDistance );
			pNewNode->m_pChildren[0] = GenerateBSPGrid( nMinX, nMidY, nMaxX, nMaxY, nAbsoluteMins, nAbsoluteMaxs, ppNodeList );
			pNewNode->m_pChildren[1] = GenerateBSPGrid( nMinX, nMinY, nMaxX, nMidY - 1, nAbsoluteMins, nAbsoluteMaxs, ppNodeList );
		}

		pNewNode->m_pChildren[0]->m_pParent = pNewNode;
		pNewNode->m_pChildren[1]->m_pParent = pNewNode;
	}

	int i = 0;
	++ i;

	return pNewNode;
}

CBSPNode *CSimpleBSPFile::CreateGridNode( int nX, int nY )
{
	Vector vMin( nX * BSP_BLOCK_SIZE, nY * BSP_BLOCK_SIZE, MIN_COORD_INTEGER );
	Vector vMax( ( nX + 1 ) * BSP_BLOCK_SIZE, ( nY + 1 ) * BSP_BLOCK_SIZE, MAX_COORD_INTEGER );
	int nFirstBrush = m_pMapFile->GetWorldEntity()->m_nFirstBrushIndex;
	int nBrushCount = m_pMapFile->GetWorldEntity()->m_nNumBrushes;
	
	CUtlVector< CBSPBrush * > clippedBrushes;

	CreateBSPBrushList( m_pMapFile->GetBrushes() + nFirstBrush, nBrushCount, false, true, vMin, vMax, &clippedBrushes );

	CBSPNode *pNewNode;
	if ( clippedBrushes.Count() == 0 )
	{
		pNewNode = new CBSPNode();
		pNewNode->m_ContentsFlags = CONTENTS_SOLID;
	}
	else
	{
		CBSPTree *pTree = BuildBSPTree( &clippedBrushes, vMin, vMax );
		pNewNode = pTree->m_pRoot;
		// Detach the node from the tree and clean it up
		pTree->m_pRoot = NULL;
		delete pTree;
	}

	return pNewNode;
}

void CSimpleBSPFile::CreateBSPBrushList( 
	const MapBrush_t *pMapBrushes, 
	int nBrushCount, 
	bool bIncludeDetail, 
	bool bIncludeStructural,
	const Vector &vClipMin, 
	const Vector &vClipMax, 
	CUtlVector< CBSPBrush * > *pBSPBrushList )
{
	// X & Y axis planes that encompass this grid node
	int nMinPlanes[2], nMaxPlanes[2];

	for ( int i = 0; i < 2; ++ i )
	{
		Vector vNormal( 0.0f, 0.0f, 0.0f );
		vNormal[i] = 1.0f;
		float flDistance = vClipMax[i];
		nMaxPlanes[i] = m_PlaneHash.FindPlaneIndex( vNormal, flDistance );
		flDistance = vClipMin[i];
		nMinPlanes[i] = m_PlaneHash.FindPlaneIndex( vNormal, flDistance );
	}

	for ( int i = 0; i < nBrushCount; ++ i )
	{
		bool bIsDetail = ( pMapBrushes[i].m_ContentsFlags & CONTENTS_DETAIL ) != 0;
		if ( ( bIncludeDetail && bIsDetail ) || ( bIncludeStructural && !bIsDetail ) )
		{
			CBSPBrush *pBSPBrush = CreateClippedBrush( &pMapBrushes[i], vClipMin, vClipMax, nMinPlanes, nMaxPlanes );
			
			if ( pBSPBrush != NULL )
			{
				pBSPBrushList->AddToTail( pBSPBrush );
			}	
		}
	}

	// Uncomment this to reverse the brush list and make this code behave more consistently with vbsp1
	// (useful for debugging).
	// ReverseBrushList( pBSPBrushList );
}

CBSPBrush *CSimpleBSPFile::CreateClippedBrush( 
	const MapBrush_t *pMapBrush, 
	const Vector &vClipMin, 
	const Vector &vClipMax, 
	int nClipMinPlanes[2], 
	int nClipMaxPlanes[2] )
{
	// Early reject brushes outside of the area
	for ( int i = 0; i < 3; ++ i )
	{
		if ( pMapBrush->m_vMinBounds[i] >= vClipMax[i] || pMapBrush->m_vMaxBounds[i] <= vClipMin[i] )
		{
			return NULL;
		}
	}

	CBSPBrush *pBSPBrush = new CBSPBrush( pMapBrush, m_pMapFile->GetBrushSides() );
	
	// Just clip against X & Y coordinates
	for ( int i = 0; i < 2; ++ i )
	{
		CBSPBrush *pFrontBrush, *pBackBrush;
		if ( pBSPBrush->m_vMaxBounds[i] > vClipMax[i] )
		{
			SplitBrush( pBSPBrush, nClipMaxPlanes[i], &pFrontBrush, &pBackBrush );
			delete pBSPBrush;
			if ( pFrontBrush != NULL )
			{
				delete pFrontBrush;
			}
			pBSPBrush = pBackBrush;
			if ( !pBSPBrush )
			{
				return NULL;
			}
		}

		if ( pBSPBrush->m_vMinBounds[i] < vClipMin[i] )
		{
			SplitBrush( pBSPBrush, nClipMinPlanes[i], &pFrontBrush, &pBackBrush );
			delete pBSPBrush;
			if ( pBackBrush != NULL )
			{
				delete pBackBrush;
			}
			pBSPBrush = pFrontBrush;
			if ( !pBSPBrush )
			{
				return NULL;
			}
		}
	}

	// Mark brush faces which are co-linear with the min/max planes as "clipped" by overwriting
	// their tex info index.  This prevents them from being chosen as valid split sides.
	for ( int i = 0; i < pBSPBrush->m_Sides.Count(); ++ i )
	{
		int nPositivePlaneIndex = pBSPBrush->m_Sides[i].m_nPlaneIndex & ~1;
		if ( nPositivePlaneIndex == nClipMinPlanes[0] || nPositivePlaneIndex == nClipMinPlanes[1] ||
			 nPositivePlaneIndex == nClipMaxPlanes[0] || nPositivePlaneIndex == nClipMaxPlanes[1] )
		{
			pBSPBrush->m_Sides[i].m_nTextureInfoIndex = NODE_TEXTURE_INFO_INDEX;
		}
	}

	return pBSPBrush;
}

void CSimpleBSPFile::SplitBrush( CBSPBrush *pBrush, int nPlaneIndex, CBSPBrush **ppFrontBrush, CBSPBrush **ppBackBrush )
{
	Plane_t *pPlane = &m_PlaneHash.m_Planes[nPlaneIndex];

	float flFront = 0.0f, flBack = 0.0f;
	*ppFrontBrush = *ppBackBrush = NULL;

	for ( int i = 0; i < pBrush->m_Sides.Count(); ++ i )
	{
		Polygon_t *pPolygon = &pBrush->m_Sides[i].m_Polygon;
		Assert( pPolygon != NULL );
		for ( int j = 0; j < pPolygon->m_Points.Count(); ++ j )
		{
			float d = DotProduct( pPolygon->m_Points[j], pPlane->m_vNormal ) - pPlane->m_flDistance;
			if ( d > 0 && d > flFront )
			{
				flFront = d;
			}
			else if ( d < 0 && d < flBack )
			{
				flBack = d;
			}
		}
	}

	if ( flFront < c_flPlaneSideEpsilon )
	{
		// Only on the back side
		*ppBackBrush = new CBSPBrush( *pBrush );
		return;
	}
	else if ( flBack > -c_flPlaneSideEpsilon )
	{
		// Only on the front side
		*ppFrontBrush = new CBSPBrush( *pBrush );
		return;
	}

	Vector vOffset = -0.5f * ( pBrush->m_vMinBounds + pBrush->m_vMaxBounds );

	Polygon_t splitPlanePolygon;
	CreatePolygonFromPlane( pPlane->m_vNormal, pPlane->m_flDistance + DotProduct( pPlane->m_vNormal, vOffset ), &splitPlanePolygon );
	for ( int i = 0; i < pBrush->m_Sides.Count(); ++ i )
	{
		// Grab the complementary plane
		Plane_t *pChoppingPlane = &m_PlaneHash.m_Planes[pBrush->m_Sides[i].m_nPlaneIndex ^ 1];
		ChopPolygonInPlace( &splitPlanePolygon, pChoppingPlane->m_vNormal, pChoppingPlane->m_flDistance + DotProduct( pChoppingPlane->m_vNormal, vOffset ) ) ;
		if ( splitPlanePolygon.m_Points.Count() == 0 )
		{
			break;
		}
	}

	if ( splitPlanePolygon.m_Points.Count() == 0 || IsPolygonTiny( &splitPlanePolygon ) )
	{
		// Brush was barely split by the plane
		if ( GetPrimaryPlaneSide( pBrush, pPlane ) == PLANE_SIDE_FRONT )
		{
			*ppFrontBrush = new CBSPBrush( *pBrush );
		}
		else
		{
			*ppBackBrush = new CBSPBrush( *pBrush );
		}
		// In case it's non-NULL and "tiny", delete it now
		return;
	}

	for ( int i = 0; i < splitPlanePolygon.m_Points.Count(); ++ i )
	{
		splitPlanePolygon.m_Points[i] -= vOffset;
	}

	CBSPBrush *pNewBrushes[2];
	
	for ( int i = 0; i < 2; ++ i )
	{
		pNewBrushes[i] = new CBSPBrush();
		pNewBrushes[i]->m_ContentsFlags = pBrush->m_ContentsFlags;
		pNewBrushes[i]->m_pOriginalBrush = pBrush->m_pOriginalBrush;
	}

	for ( int i = 0; i < pBrush->m_Sides.Count(); ++ i )
	{
		Polygon_t choppedPolygons[2];
		ChopPolygon( pBrush->m_Sides[i].m_Polygon, pPlane->m_vNormal, pPlane->m_flDistance, NULL, &choppedPolygons[0], &choppedPolygons[1] );

		for ( int j = 0; j < 2; ++ j )
		{
			if ( choppedPolygons[j].m_Points.Count() > 0 )
			{
				pNewBrushes[j]->m_Sides.AddToTail();
				CBSPBrushSide *pNewSide = &pNewBrushes[j]->m_Sides[pNewBrushes[j]->m_Sides.Count() - 1];
				
				pNewSide->m_nPlaneIndex = pBrush->m_Sides[i].m_nPlaneIndex;
				pNewSide->m_nTextureInfoIndex = pBrush->m_Sides[i].m_nTextureInfoIndex;
				pNewSide->m_SurfaceFlags = 0;
				pNewSide->m_Polygon.m_Points.Swap( choppedPolygons[j].m_Points );
				
				// Compute bounds while we're at it
				for ( int k = 0; k < pNewSide->m_Polygon.m_Points.Count(); ++ k )
				{
					AddPointToBounds( pNewSide->m_Polygon.m_Points[k], pNewBrushes[j]->m_vMinBounds, pNewBrushes[j]->m_vMaxBounds );
				}
			}
		}
	}

	// Validate brushes
	for ( int i = 0; i < 2; ++ i )
	{
		for ( int j = 0; j < 3; ++ j )
		{
			if ( pNewBrushes[i]->m_vMinBounds[j] < MIN_COORD_INTEGER || pNewBrushes[i]->m_vMaxBounds[j] > MAX_COORD_INTEGER )
			{
				delete pNewBrushes[i];
				pNewBrushes[i] = NULL;
				break;
			}
		}
		
		// Check for at least 3 sides (not 4 as you might expect) because we still have not yet added the split plane as a side.
		if ( pNewBrushes[i] != NULL && pNewBrushes[i]->m_Sides.Count() < 3 )
		{
			delete pNewBrushes[i];
			pNewBrushes[i] = NULL;
		}
	}

	if ( pNewBrushes[0] == NULL || pNewBrushes[1] == NULL )
	{
		// One of the brushes was clipped; to avoid error, just re-use the original brush
		if ( pNewBrushes[0] != NULL )
		{
			delete pNewBrushes[0];
			*ppFrontBrush = new CBSPBrush( *pBrush );
		}
		else if ( pNewBrushes[1] != NULL )
		{
			delete pNewBrushes[1];
			*ppBackBrush = new CBSPBrush( *pBrush );
		}
		return;
	}

	// Add the splitting plane to both sides
	for ( int i = 0; i < 2; ++ i )
	{
		pNewBrushes[i]->m_Sides.AddToTail();
		CBSPBrushSide *pNewSide = &pNewBrushes[i]->m_Sides[pNewBrushes[i]->m_Sides.Count() - 1];

		// Use the given plane index for the back polytope and the opposite plane for the front polytope.
		pNewSide->m_nPlaneIndex = ( nPlaneIndex ^ i ) ^ 1;
		pNewSide->m_nTextureInfoIndex = NODE_TEXTURE_INFO_INDEX;
		pNewSide->m_SurfaceFlags = 0;
		// For efficiency, copy the polygon once and swap its contents the second time
		if ( i == 0 )
		{
			pNewSide->m_Polygon = splitPlanePolygon;
		}
		else
		{
			pNewSide->m_Polygon.m_Points.Swap( splitPlanePolygon.m_Points );
		}
	}

	*ppFrontBrush = pNewBrushes[0];
	*ppBackBrush = pNewBrushes[1];
}

//-----------------------------------------------------------------------------
// Finds the half-space of the plane in which the brush primarily exists.
//-----------------------------------------------------------------------------
PlaneSide_t CSimpleBSPFile::GetPrimaryPlaneSide( CBSPBrush *pBrush, Plane_t *pPlane )
{
	float flMax = 0.0f;
	PlaneSide_t planeSide = PLANE_SIDE_FRONT;

	for ( int i = 0; i < pBrush->m_Sides.Count(); ++ i )
	{
		Polygon_t *pPolygon = &pBrush->m_Sides[i].m_Polygon;

		for ( int j = 0; j < pPolygon->m_Points.Count(); ++ j )
		{
			float d = DotProduct( pPolygon->m_Points[j], pPlane->m_vNormal ) - pPlane->m_flDistance;
			if (d > flMax)
			{
				flMax = d;
				planeSide = PLANE_SIDE_FRONT;
			}
			else if (-d > flMax)
			{
				flMax = -d;
				planeSide = PLANE_SIDE_BACK;
			}
		}
	}

	return planeSide;
}

//-----------------------------------------------------------------------------
// Builds a BSP tree by splitting a space repeatedly by faces of a set
// of brushes.
//
// This is a destructive operation with respect to pBrushList; assume that 
// ownership of brushes is relinquished to this function and that the
// size of the array is 0 upon returning.
//-----------------------------------------------------------------------------
CBSPTree *CSimpleBSPFile::BuildBSPTree( CUtlVector< CBSPBrush * > *pBrushList, const Vector &vMin, const Vector &vMax )
{
	CBSPTree *pTree = new CBSPTree();
	pTree->m_pRoot = new CBSPNode();

	// @TODO: to generate the same plane list as VBSP1
	for ( int i = 0; i < 3; ++ i )
	{
		Vector vNormal = vec3_origin;
		vNormal[i] = 1.0f;
		float flDistance = vMax[i];
		m_PlaneHash.FindPlaneIndex( vNormal, flDistance );

		vNormal[i] = -1.0f;
		flDistance = -vMin[i];
		m_PlaneHash.FindPlaneIndex( vNormal, flDistance );
	}

	for ( int i = 0; i < pBrushList->Count(); ++ i )
	{
		Assert( AreBoundsValid( (*pBrushList)[i]->m_vMinBounds, (*pBrushList)[i]->m_vMaxBounds ) );
		AddPointToBounds( (*pBrushList)[i]->m_vMinBounds, pTree->m_vMinBounds, pTree->m_vMaxBounds );
		AddPointToBounds( (*pBrushList)[i]->m_vMaxBounds, pTree->m_vMinBounds, pTree->m_vMaxBounds );
	}

	BuildBSPChildren( pTree->m_pRoot, pBrushList );

	// There should be nothing in this lists (its contents have either been freed or swapped with an empty node's list)
	Assert( pBrushList->Count() == 0 );
	return pTree;
}

void CSimpleBSPFile::BuildBSPChildren( CBSPNode *pNode, CUtlVector< CBSPBrush * > *pBrushList )
{	
	int nSplitPlaneIndex = FindBestSplitPlane( pBrushList );

	if ( nSplitPlaneIndex == LEAF_PLANE_INDEX )
	{
		// pNode should already be a leaf node by default, no need to initialize it specifically

		// The node's brush list is empty, so swap it with the contents of the passed-in array
		pNode->m_ClippedBrushes.Swap( *pBrushList );

		MapBrushContentsFlags_t unionFlags = 0;
		bool allContentsSolid = false;

		for ( int i = 0; i < pNode->m_ClippedBrushes.Count(); ++ i )
		{
			CBSPBrush *pBrush = pNode->m_ClippedBrushes[i];
			if ( pBrush->m_ContentsFlags & CONTENTS_SOLID )
			{
				int j;
				for ( j = 0; j < pBrush->m_Sides.Count(); ++ j )
				{
					if ( pBrush->m_Sides[j].m_nTextureInfoIndex != NODE_TEXTURE_INFO_INDEX )
					{
						break;
					}
				}
				if ( j == pBrush->m_Sides.Count() )
				{
					// All sides are on nodes and the original brush was solid, so this node must be completely solid
					allContentsSolid = true;
				}
			}

			unionFlags |= pBrush->m_ContentsFlags;
		}
		
		if ( allContentsSolid )
		{
			pNode->m_ContentsFlags = CONTENTS_SOLID;
		}
		else
		{
			pNode->m_ContentsFlags = unionFlags;
		}
	}
	else
	{
		pNode->m_nSplitPlaneIndex = nSplitPlaneIndex;

		// These lists will be cleaned up at the end of the function, so they'll either be emptied out
		// or taken over by the BSP nodes
		CUtlVector< CBSPBrush * > childLists[2];
		SplitBrushList( pBrushList, pNode, &childLists[0], &childLists[1] );
		for ( int i = 0; i < pBrushList->Count(); ++ i )
		{
			delete (*pBrushList)[i];
			(*pBrushList)[i] = NULL;			
		}
		pBrushList->RemoveAll();

		for ( int i = 0; i < 2; ++ i )
		{
			pNode->m_pChildren[i] = new CBSPNode();
			pNode->m_pChildren[i]->m_pParent = pNode;
		}

		for ( int i = 0; i < 2; ++ i )
		{
			BuildBSPChildren( pNode->m_pChildren[i], &childLists[i] );
		}

		// There should be nothing in these lists (either they've been freed or swapped with an empty node's list)
		Assert( childLists[0].Count() == 0 && childLists[1].Count() == 0 );
	}
}

//-----------------------------------------------------------------------------
// Computes the plane index of the best splitting plane, given a set of
// brushes whose sides (and their associated planes) are to be considered
// as potential candidates.  
// The returned split plane index is always even.  (Planes are always paired
// with the even numbered planes considered to be "positive" planes.)
// This function also has the side-effect of populating each CBSPBrush's 
// "m_nSplitSide" field with plane side info relative to the best split plane.
//-----------------------------------------------------------------------------
int CSimpleBSPFile::FindBestSplitPlane( CUtlVector< CBSPBrush * > *pBrushList )
{
	int nBestPlane = LEAF_PLANE_INDEX;
	int nBestValue = -99999;

	const int c_nMaxTestFlags = 2048;
	CBitVec<c_nMaxTestFlags> testedFlags;
	testedFlags.ClearAll();

	int nFlagIndex = 0;
	for ( int nBrush = 0; nBrush < pBrushList->Count(); ++ nBrush )
	{
		CBSPBrush *pBrush = (*pBrushList)[nBrush];
		for ( int nSide = 0; nSide < pBrush->m_Sides.Count(); ++ nSide )
		{
			CBSPBrushSide *pBrushSide = &pBrush->m_Sides[nSide];

			if ( pBrushSide->m_nTextureInfoIndex == NODE_TEXTURE_INFO_INDEX )
			{
				// Already used as a node splitter
				++ nFlagIndex;
				continue;
			}
			else if ( testedFlags.IsBitSet( nFlagIndex ) )
			{
				// Already have metrics for this plane
				++ nFlagIndex;
				continue;
			}

			// Always use the "positive" plane as the split plane (even numbered)
			int nSplitPlaneIndex = pBrushSide->m_nPlaneIndex & ~1;
			int nFront = 0, nBack = 0, nBoth = 0, nFacing = 0, nSplits = 0;
			int nValue = 0;
			int nTestFlag = 0;

			for ( int nTestBrush = 0; nTestBrush < pBrushList->Count(); ++ nTestBrush )
			{
				CBSPBrush *pTestBrush = (*pBrushList)[nTestBrush];
				int nBrushSplits = 0;
				PlaneSide_t planeSide = TestBrushAgainstPlaneIndex( 
					pTestBrush, 
					nSplitPlaneIndex, 
					&nBrushSplits );

				nSplits += nBrushSplits;
				pTestBrush->m_nTempSplitSide = planeSide;

				if ( planeSide & PLANE_SIDE_FACING )
				{
					++ nFacing;
					for ( int j = 0; j < pTestBrush->m_Sides.Count(); ++ j )
					{
						if ( ( pTestBrush->m_Sides[j].m_nPlaneIndex & ~1 ) == nSplitPlaneIndex )
						{
							testedFlags.Set( nTestFlag );
						}
						++ nTestFlag;
					}
				}

				if ( planeSide & PLANE_SIDE_FRONT )
				{
					++ nFront;
				}
				if ( planeSide & PLANE_SIDE_BACK )
				{
					++ nBack;
				}
				if ( planeSide & PLANE_SIDE_BOTH )
				{
					++ nBoth;
				}
			}

			nValue += 5 * nFacing - 5 * nSplits - abs( nFront - nBack );
			// Prefer axial planes
			if ( m_PlaneHash.m_Planes[nSplitPlaneIndex].m_Type < 3 )
			{
				nValue += 5;
			}

			// Transparent surfaces should split last
			if ( ( pBrushSide->m_SurfaceFlags & SURF_TRANS ) != 0 )
			{
				nValue -= 500;
			}

			Assert( 
				!( pBrushSide->m_SurfaceFlags & SURF_HINT ) && 
				!( pBrush->m_ContentsFlags & (CONTENTS_WATER | CONTENTS_SLIME) ) );

			if ( nValue > nBestValue )
			{
				nBestValue = nValue;
				nBestPlane = nSplitPlaneIndex;
				for ( int nTestBrush = 0; nTestBrush < pBrushList->Count(); ++ nTestBrush )
				{
					CBSPBrush *pTestBrush = (*pBrushList)[nTestBrush];
					pTestBrush->m_nSplitSide = pTestBrush->m_nTempSplitSide;
				}
			}
			// Use the next 'test flag' slot
			++ nFlagIndex;
		}
	}

	return nBestPlane;
}

void CSimpleBSPFile::MakeBrushPolygons( CBSPBrush *pBrush )
{
	ClearBounds( pBrush->m_vMinBounds, pBrush->m_vMaxBounds );
	for ( int i = 0; i < pBrush->m_Sides.Count(); ++ i )
	{
		CBSPBrushSide *pBrushSide = &pBrush->m_Sides[i];
		Plane_t *pPlane = &m_PlaneHash.m_Planes[pBrushSide->m_nPlaneIndex];
		CreatePolygonFromPlane( pPlane->m_vNormal, pPlane->m_flDistance, &pBrushSide->m_Polygon );

		for ( int j = 0; j < pBrush->m_Sides.Count(); ++ j )
		{
			if ( i != j )
			{
				CBSPBrushSide *pChoppingBrushSide = &pBrush->m_Sides[j];
				Plane_t *pChoppingPlane = &m_PlaneHash.m_Planes[pChoppingBrushSide->m_nPlaneIndex ^ 1];

				ChopPolygonInPlace( &pBrushSide->m_Polygon, pChoppingPlane->m_vNormal, pChoppingPlane->m_flDistance );
				Assert( pBrushSide->m_Polygon.m_Points.Count() > 0 );
			}
		}

		for ( int j = 0; j < pBrushSide->m_Polygon.m_Points.Count(); ++ j )
		{
			AddPointToBounds( pBrushSide->m_Polygon.m_Points[j], pBrush->m_vMinBounds, pBrush->m_vMaxBounds );
		}
	}
}

void CSimpleBSPFile::SplitBrushList( 
	CUtlVector< CBSPBrush * > *pBrushList, 
	CBSPNode *pNode, 
	CUtlVector< CBSPBrush * > *pFrontChildList, 
	CUtlVector< CBSPBrush * > *pBackChildList )
{
	for ( int i = 0; i < pBrushList->Count(); ++ i )
	{
		CBSPBrush *pBrush = (*pBrushList)[i];
		PlaneSide_t whichSide = pBrush->m_nSplitSide;

		if ( whichSide == PLANE_SIDE_BOTH )
		{
			CBSPBrush *pFront, *pBack;
			SplitBrush( pBrush, pNode->m_nSplitPlaneIndex, &pFront, &pBack );
			if ( pFront != NULL )
			{
				pFrontChildList->AddToTail( pFront );
			}

			if ( pBack != NULL )
			{
				pBackChildList->AddToTail( pBack );
			}
		}
		else
		{
			CBSPBrush *pNewBrush = new CBSPBrush( *pBrush );
			if ( whichSide & PLANE_SIDE_FACING )
			{
				// The brush is right on the splitting plane, so mark the coincident face of the brush as a node
				// so it won't be used to split again.
				for ( int j = 0; j < pNewBrush->m_Sides.Count(); ++ j )
				{
					if ( (pNewBrush->m_Sides[j].m_nPlaneIndex & ~1) == pNode->m_nSplitPlaneIndex )
					{
						pNewBrush->m_Sides[j].m_nTextureInfoIndex = NODE_TEXTURE_INFO_INDEX;
					}
				}
			}

			if ( whichSide & PLANE_SIDE_FRONT )
			{
				pFrontChildList->AddToTail( pNewBrush );
			}
			else
			{
				Assert( whichSide & PLANE_SIDE_BACK );
				pBackChildList->AddToTail( pNewBrush );
			}
		}
	}

	// Uncomment this to reverse the brush lists and make this code behave more consistently with vbsp1
	// (useful for debugging).
	// ReverseBrushList( pFrontChildList );
	// ReverseBrushList( pBackChildList );
}

PlaneSide_t CSimpleBSPFile::TestBrushAgainstPlaneIndex( 
	CBSPBrush *pBrush, 
	int nPlaneIndex, 
	int *nNumSplits )
{
	*nNumSplits = 0;
	
	for ( int i = 0; i < pBrush->m_Sides.Count(); ++ i )
	{
		if ( nPlaneIndex == pBrush->m_Sides[i].m_nPlaneIndex )
		{
			return (PlaneSide_t) ( PLANE_SIDE_BACK | PLANE_SIDE_FACING );
		}
		else if ( nPlaneIndex == ( pBrush->m_Sides[i].m_nPlaneIndex ^ 1 ) )
		{
			return (PlaneSide_t) ( PLANE_SIDE_FRONT | PLANE_SIDE_FACING );
		}
	}

	Plane_t *pPlane = &m_PlaneHash.m_Planes[nPlaneIndex];
	PlaneSide_t side = GetPlaneSide( pBrush->m_vMinBounds, pBrush->m_vMaxBounds, pPlane);

	if ( side == PLANE_SIDE_BOTH )
	{
		for ( int i = 0; i < pBrush->m_Sides.Count(); ++ i )		
		{
			if ( pBrush->m_Sides[i].m_nTextureInfoIndex != NODE_TEXTURE_INFO_INDEX )
			{
				int nFrontPoints = 0, nBackPoints = 0;
				Polygon_t *pPolygon = &pBrush->m_Sides[i].m_Polygon;

				for ( int j = 0; j < pPolygon->m_Points.Count(); ++ j )
				{
					float d = DotProduct( pPolygon->m_Points[j], pPlane->m_vNormal ) - pPlane->m_flDistance;

					if ( d > c_flPlaneSideEpsilon )
					{
						++ nFrontPoints;
					}
					else if ( d < -c_flPlaneSideEpsilon )
					{
						++ nBackPoints;
					}
				}

				if ( nFrontPoints > 0 && nBackPoints > 0 )
				{
					if ( !( pBrush->m_Sides[i].m_SurfaceFlags & SURF_SKIP ) )
					{
						++ (*nNumSplits);
					}
				}
			}
		}
	}

	return side;
}

void CSimpleBSPFile::BuildTreePortals( CBSPTree *pTree, CUtlVector< CBSPPortal * > *pPortalList )
{
	Vector vBounds[2];
	const float c_flBufferSpace = 8;

	// First, build portals from the root node of the tree to the sentinel "outside" node
	for ( int i = 0; i < 3; ++ i )
	{
		vBounds[0][i] = pTree->m_vMinBounds[i] - c_flBufferSpace;
		vBounds[1][i] = pTree->m_vMaxBounds[i] + c_flBufferSpace;
	}

	CBSPPortal *pPortals[6];
	Plane_t planes[6];
	memset( planes, 0, sizeof( planes ) );

	for ( int i = 0; i < 3; ++ i )
	{
		for ( int j = 0; j < 2; ++ j )
		{
			int n = j * 3 + i;

			pPortals[n] = new CBSPPortal();
			float flSign = ( j == 0 ) ? 1.0f : -1.0f;
			planes[n].m_vNormal[i] = flSign;
			planes[n].m_flDistance = flSign * vBounds[j][i];
			pPortals[n]->m_Plane = planes[n];
			CreatePolygonFromPlane( planes[n].m_vNormal, planes[n].m_flDistance, &pPortals[n]->m_Polygon );
			AttachPortalToNodes( pPortals[n], pTree->m_pRoot, &pTree->m_OutsideNode );
		}
	}

	for ( int i = 0; i < 6; ++ i )
	{
		for ( int j = 0; j < 6; ++ j )
		{
			if ( i != j )
			{
				ChopPolygonInPlace( &pPortals[i]->m_Polygon, planes[j].m_vNormal, planes[j].m_flDistance );
			}
		}
	}

	pPortalList->AddMultipleToTail( 6, pPortals );

	// Now recurse and make portals for each node
	BuildNodePortals( pTree->m_pRoot, pPortalList );
}

void CSimpleBSPFile::BuildNodePortals( CBSPNode *pNode, CUtlVector< CBSPPortal * > *pPortalList )
{
	// Compute node bounds
	for ( int i = 0; i < pNode->m_Portals.Count(); ++ i )
	{
		for ( int j = 0; j < pNode->m_Portals[i]->m_Polygon.m_Points.Count(); ++ j )
		{
			AddPointToBounds( pNode->m_Portals[i]->m_Polygon.m_Points[j], pNode->m_vMinBounds, pNode->m_vMaxBounds );
		}
	}

	if ( !pNode->IsLeaf() )
	{	
		// Create a portal which lies along this node's split-plane
		CBSPPortal *pNewPortal = new CBSPPortal();
		Plane_t *pPlane = &m_PlaneHash.m_Planes[pNode->m_nSplitPlaneIndex];

		pNewPortal->m_Plane = *pPlane;
		pNewPortal->m_pOnNode = pNode;
		
		// Chop the newly created portal's polygon against all of the split planes of parent nodes
		CreatePolygonFromPlane( pPlane->m_vNormal, pPlane->m_flDistance, &pNewPortal->m_Polygon );
		CBSPNode *pNodeIter = pNode;
		for ( CBSPNode *pNodeParentIter = pNodeIter->m_pParent; pNodeParentIter != NULL; )
		{
			pPlane = &m_PlaneHash.m_Planes[pNodeParentIter->m_nSplitPlaneIndex];
			if ( pNodeParentIter->m_pChildren[0] == pNodeIter )
			{
				ChopPolygonInPlace( &pNewPortal->m_Polygon, pPlane->m_vNormal, pPlane->m_flDistance );
			}
			else
			{
				Vector vNormal = -pPlane->m_vNormal;
				float flDistance = -pPlane->m_flDistance;
				ChopPolygonInPlace( &pNewPortal->m_Polygon, vNormal, flDistance );
			}

			pNodeIter = pNodeParentIter;
			pNodeParentIter = pNodeParentIter->m_pParent;
		}

		// Take the resulting polygon and clip it against all other portal planes on this node
		for ( int i = 0; i < pNode->m_Portals.Count(); ++ i )
		{
			CBSPPortal *pPortal = pNode->m_Portals[i];
			Vector vNormal;
			float flDistance;
			if ( pPortal->m_pNodes[0] == pNode )
			{
				vNormal = pPortal->m_Plane.m_vNormal;
				flDistance = pPortal->m_Plane.m_flDistance;
			}
			else 
			{
				Assert( pPortal->m_pNodes[1] == pNode );
				vNormal = -pPortal->m_Plane.m_vNormal;
				flDistance = -pPortal->m_Plane.m_flDistance;
			}

			ChopPolygonInPlace( &pNewPortal->m_Polygon, vNormal, flDistance );
		}

		if ( pNewPortal->m_Polygon.m_Points.Count() == 0 || IsPolygonTiny( &pNewPortal->m_Polygon ) )
		{
			delete pNewPortal;
		}
		else
		{
			AttachPortalToNodes( pNewPortal, pNode->m_pChildren[0], pNode->m_pChildren[1] );
			pPortalList->AddToTail( pNewPortal );
		}

		// Now move/split all portals on this node to child nodes, where possible
		pPlane = &m_PlaneHash.m_Planes[pNode->m_nSplitPlaneIndex];
		while ( pNode->m_Portals.Count() > 0 )
		{
			int side;
			// Grab the first portal
			CBSPPortal *pPortal = pNode->m_Portals[0];
			if ( pPortal->m_pNodes[0] == pNode )
			{
				side = 0;
			}
			else
			{
				Assert( pPortal->m_pNodes[1] == pNode );
				side = 1;
			}
			// Grab the node on the other side of the portal
			CBSPNode *pOtherNode = pPortal->m_pNodes[!side];
			Assert( pOtherNode != pNode );
			DetachPortalFromNodes( pPortal );

			Polygon_t frontPolygon, backPolygon;
			ChopPolygon( pPortal->m_Polygon, pPlane->m_vNormal, pPlane->m_flDistance, NULL, &frontPolygon, &backPolygon );

			if ( IsPolygonTiny( &frontPolygon ) )
			{
				frontPolygon.m_Points.RemoveAll();
			}

			if ( IsPolygonTiny( &backPolygon ) )
			{
				backPolygon.m_Points.RemoveAll();
			}

			if ( frontPolygon.m_Points.Count() == 0 && backPolygon.m_Points.Count() == 0 )
			{
				// ignore this
			}
			if ( frontPolygon.m_Points.Count() == 0 )
			{
				if ( side == 0 )
				{
					AttachPortalToNodes( pPortal, pNode->m_pChildren[1], pOtherNode );
				}
				else
				{
					AttachPortalToNodes( pPortal, pOtherNode, pNode->m_pChildren[1] );
				}
			}
			else if ( backPolygon.m_Points.Count() == 0 )
			{
				if ( side == 0 )
				{
					AttachPortalToNodes( pPortal, pNode->m_pChildren[0], pOtherNode );
				}
				else
				{
					AttachPortalToNodes( pPortal, pOtherNode, pNode->m_pChildren[0] );
				}
			}
			else
			{
				// Split the portal and assign one polygon to each one
				CBSPPortal *pFrontsidePortal = pPortal;
				pFrontsidePortal->m_Polygon.m_Points.Swap( frontPolygon.m_Points );
				CBSPPortal *pBacksidePortal = new CBSPPortal( *pPortal, &backPolygon );

				pPortalList->AddToTail( pBacksidePortal );

				if ( side == 0 )
				{
					AttachPortalToNodes( pFrontsidePortal, pNode->m_pChildren[0], pOtherNode );
					AttachPortalToNodes( pBacksidePortal, pNode->m_pChildren[1], pOtherNode );
				}
				else
				{
					AttachPortalToNodes( pFrontsidePortal, pOtherNode, pNode->m_pChildren[0] );
					AttachPortalToNodes( pBacksidePortal, pOtherNode, pNode->m_pChildren[1] );
				}
			}
		}

		// Recurse to children
		BuildNodePortals( pNode->m_pChildren[0], pPortalList );
		BuildNodePortals( pNode->m_pChildren[1], pPortalList );
	}
}

//-----------------------------------------------------------------------------
// Finds where an entity belongs and then flood-fills through portals to 
// neighboring nodes until all reachable nodes are marked.
//-----------------------------------------------------------------------------
void CSimpleBSPFile::FloodEntities( CBSPTree *pTree )
{
	// Figure out where every entity (except the world entity) can reach and flood fill from those
	// positions to compute the union of all reachable locations
	for ( int i = 1; i < m_pMapFile->GetEntityCount(); ++ i )
	{
		const MapEntityKeyValuePair_t *pPair = FindPair( 
			"origin", 
			m_pMapFile->GetKeyValuePairs() + m_pMapFile->GetEntities()[i].m_nFirstKVPairIndex, 
			m_pMapFile->GetEntities()[i].m_nNumKVPairs );
		
		if ( pPair != NULL )
		{
			Vector vOrigin;
			sscanf( GetPairValue( pPair ), "%f %f %f", &vOrigin.x, &vOrigin.y, &vOrigin.z );
			vOrigin.z += 1; // make sure objects on the floor are ok
			FloodEntity( pTree->m_pRoot, vOrigin );
		}
	}

	if ( pTree->m_OutsideNode.m_bEntityCanReach )
	{
		Log_Warning( LOG_VBSP2, "Entity can reach outside node; map is leaky.\n" );
	}

	MakeUnreachableNodesSolid( pTree->m_pRoot );
}

void CSimpleBSPFile::FloodEntity( CBSPNode *pNode, const Vector &vPosition )
{
	CBSPNode *pNodeIter = pNode;
	while ( !pNodeIter->IsLeaf() )
	{
		const Plane_t *pPlane = &m_PlaneHash.m_Planes[pNodeIter->m_nSplitPlaneIndex];
		if ( DotProduct( pPlane->m_vNormal, vPosition ) < pPlane->m_flDistance )
		{
			pNodeIter = pNodeIter->m_pChildren[1];
		}
		else
		{
			pNodeIter = pNodeIter->m_pChildren[0];
		}
	}
	
	if ( ( pNodeIter->m_ContentsFlags & CONTENTS_SOLID ) == 0 )
	{
		FloodFillThroughPortals( pNodeIter );
	}
}

void CSimpleBSPFile::FloodFillThroughPortals( CBSPNode *pNode )
{
	Assert( pNode->IsLeaf() );
	pNode->m_bEntityCanReach = true;
	
	for ( int i = 0; i < pNode->m_Portals.Count(); ++ i )
	{
		CBSPPortal *pPortal = pNode->m_Portals[i];
		CBSPNode *pOtherNode = pPortal->GetOtherNode( pNode );
		Assert( pOtherNode->IsLeaf() );
		if ( !pOtherNode->m_bEntityCanReach && ( pOtherNode->m_ContentsFlags & CONTENTS_SOLID ) == 0 )
		{	
			FloodFillThroughPortals( pOtherNode );
		}
	}
}

void CSimpleBSPFile::MakeUnreachableNodesSolid( CBSPNode *pNode )
{
	if ( !pNode->IsLeaf() )
	{
		MakeUnreachableNodesSolid( pNode->m_pChildren[0] );
		MakeUnreachableNodesSolid( pNode->m_pChildren[1] );
	}
	else
	{
		if ( !pNode->m_bEntityCanReach )
		{
			pNode->m_ContentsFlags |= CONTENTS_SOLID;
		}
	}
}

void CSimpleBSPFile::MakeFacesFromPortals( CBSPModel *pModel )
{
	for ( int nPortal = 0; nPortal < pModel->m_Portals.Count(); ++ nPortal )
	{
		CBSPPortal *pPortal = pModel->m_Portals[nPortal];

		// @TODO: do we need to support water or slime?
		Assert( ( pPortal->m_pNodes[0]->m_ContentsFlags & CONTENTS_WATER ) == 0 && ( pPortal->m_pNodes[0]->m_ContentsFlags & CONTENTS_SLIME ) == 0 );
		Assert( ( pPortal->m_pNodes[1]->m_ContentsFlags & CONTENTS_WATER ) == 0 && ( pPortal->m_pNodes[1]->m_ContentsFlags & CONTENTS_SLIME ) == 0 );

		if ( pPortal->m_pOnNode == NULL )
		{
			// Must be a portal on the edge of the world; don't generate any faces
			continue;
		}

		MapBrushContentsFlags_t deltaContents = VisibleContents( pPortal->m_pNodes[0]->m_ContentsFlags ^ pPortal->m_pNodes[1]->m_ContentsFlags );

		// Contents are identical on both sides
		if ( deltaContents == 0 )
		{
			continue;
		}

		const MapBrushSide_t *pMatchingBrushSide = NULL;
		for ( int nPortalSide = 0; nPortalSide < 2; ++ nPortalSide )
		{
			CBSPNode *pNode = pPortal->m_pNodes[nPortalSide];
			for ( int nBrush = 0; nBrush < pNode->m_ClippedBrushes.Count(); ++ nBrush )
			{
				const MapBrush_t *pMapBrush = pNode->m_ClippedBrushes[nBrush]->m_pOriginalBrush;
				for ( int nSide = 0; nSide < pMapBrush->m_nNumSides; ++ nSide )
				{
					const MapBrushSide_t *pMapBrushSide = &m_pMapFile->GetBrushSides()[pMapBrush->m_nFirstSideIndex + nSide];
					if ( pMapBrushSide->m_nTextureInfoIndex == NODE_TEXTURE_INFO_INDEX )
					{
						continue;
					}

					if ( ( pMapBrushSide->m_nPlaneIndex & ~1 ) == pPortal->m_pOnNode->m_nSplitPlaneIndex )
					{
						// Found a matching brush side
						pMatchingBrushSide = pMapBrushSide;
					}
				}
			}
		}
		
		if ( pMatchingBrushSide == NULL || 
			 pMatchingBrushSide->m_nTextureInfoIndex == NODE_TEXTURE_INFO_INDEX || 
			 ( m_pMapFile->GetTextureInfos()[pMatchingBrushSide->m_nTextureInfoIndex].m_SurfaceFlags & SURF_NODRAW ) != 0 )
		{
			continue;
		}
		
		CBSPFace *pNewFace = new CBSPFace();
		pNewFace->m_nTextureInfoIndex = pMatchingBrushSide->m_nTextureInfoIndex;
		pNewFace->m_nPlaneIndex = pPortal->m_pOnNode->m_nSplitPlaneIndex;
		
		pPortal->m_PortalFaces.AddToTail( pNewFace );

		if ( pPortal->GetNodeIndexForFace() == 1 )
		{
			pNewFace->m_Polygon = pPortal->m_Polygon;

			// take the odd-numbered plane
			pNewFace->m_nPlaneIndex |= 1;

			// Reverse the polygon
			int nNumPoints = pNewFace->m_Polygon.m_Points.Count();
			for ( int i = 0; i < nNumPoints / 2; ++ i )
			{
				Vector temp;
				temp = pNewFace->m_Polygon.m_Points[i];
				pNewFace->m_Polygon.m_Points[i] = pNewFace->m_Polygon.m_Points[nNumPoints - i - 1];
				pNewFace->m_Polygon.m_Points[nNumPoints - i - 1] = temp;
			}
		}
		else
		{
			pNewFace->m_Polygon = pPortal->m_Polygon;
		}

		SubdivideFaceForLightmaps( m_pMapFile, &pPortal->m_PortalFaces, 0 );

		Assert( pPortal->m_pOnNode != NULL );
		pPortal->m_pOnNode->m_Faces.AddMultipleToTail( pPortal->m_PortalFaces.Count(), pPortal->m_PortalFaces.Base() );
	}
}

void CSimpleBSPFile::PruneNodes( CBSPNode *pNode, CUtlVector< CBSPPortal * > *pPortalList )
{
	if ( !pNode->IsLeaf() )
	{
		PruneNodes( pNode->m_pChildren[0], pPortalList );
		PruneNodes( pNode->m_pChildren[1], pPortalList );

		if ( ( pNode->m_pChildren[0]->m_ContentsFlags & CONTENTS_SOLID ) != 0 && 
			 ( pNode->m_pChildren[1]->m_ContentsFlags & CONTENTS_SOLID ) != 0 )
		{
			Assert( pNode->m_Faces.Count() == 0 && pNode->m_pChildren[0]->m_Faces.Count() == 0 && pNode->m_pChildren[1]->m_Faces.Count() == 0 );
			Assert( pNode->m_ClippedBrushes.Count() == 0 );

			pNode->m_nSplitPlaneIndex = LEAF_PLANE_INDEX;
			pNode->m_ContentsFlags = CONTENTS_SOLID;

			// Merge brush lists
			pNode->m_ClippedBrushes.Swap( pNode->m_pChildren[1]->m_ClippedBrushes );
			pNode->m_ClippedBrushes.AddMultipleToTail( pNode->m_pChildren[0]->m_ClippedBrushes.Count(), pNode->m_pChildren[0]->m_ClippedBrushes.Base() );
			pNode->m_pChildren[0]->m_ClippedBrushes.RemoveAll();

			// If any portals reference the children of pNode, make them reference pNode instead.
			for ( int i = 0; i < pPortalList->Count(); ++ i )
			{
				CBSPPortal *pPortal = (*pPortalList)[i];
				if ( pPortal->m_pOnNode == pNode->m_pChildren[0] || pPortal->m_pOnNode == pNode->m_pChildren[1] )
				{
					Assert( pPortal->m_PortalFaces.Count() == 0 );
					// This portal is now invalid.
					pPortal->m_pOnNode = NULL;
				}

				if ( pPortal->m_pNodes[0] == pNode->m_pChildren[0] || pPortal->m_pNodes[0] == pNode->m_pChildren[1] )
				{
					pPortal->m_pNodes[0] = pNode;
				}
				if ( pPortal->m_pNodes[1] == pNode->m_pChildren[0] || pPortal->m_pNodes[1] == pNode->m_pChildren[1] )
				{
					pPortal->m_pNodes[1] = pNode;
				}
			}

			delete pNode->m_pChildren[0];
			delete pNode->m_pChildren[1];
			pNode->m_pChildren[0] = NULL;
			pNode->m_pChildren[1] = NULL;
		}
	}
}

void CSimpleBSPFile::NumberPortalFaces( CBSPNode *pNode )
{
	for ( int i = 0; i < pNode->m_Faces.Count(); ++ i )
	{
		Assert( pNode->m_Faces[i]->m_nSerializedFaceIndex == -1 && !pNode->IsLeaf() );
		pNode->m_Faces[i]->m_nSerializedFaceIndex = m_nNextFaceIndex ++;
	}

	if ( !pNode->IsLeaf() )
	{
		NumberPortalFaces( pNode->m_pChildren[0] );
		NumberPortalFaces( pNode->m_pChildren[1] );
	}
}

void CSimpleBSPFile::BuildRadialVisibilityData( CBSPNode *pRootNode )
{
	AssignClusterIndicesToLeaves( pRootNode );
	
	int nRowLength = ( m_Clusters.Count() + 7 ) / 8;

	// Allocate an NxN matrix with one bit per entry
	m_VisibilityData.SetCount( m_Clusters.Count() * nRowLength );
	memset( m_VisibilityData.Base(), 0, m_VisibilityData.Count() );
	
	for ( int i = 0; i < m_Clusters.Count(); ++ i )
	{
		Vector vCenter1, vHalfExtent1;
		VectorAdd( m_Clusters[i].m_pLeafNode->m_vMinBounds, m_Clusters[i].m_pLeafNode->m_vMaxBounds, vCenter1 );
		VectorScale( vCenter1, 0.5f, vCenter1 );
		VectorSubtract( m_Clusters[i].m_pLeafNode->m_vMaxBounds, vCenter1, vHalfExtent1 );

		for ( int j = 0; j < m_Clusters.Count(); ++ j )
		{
			int nByteIndex = nRowLength * i + j / 8;
			int nBitIndex = j % 8;
			
			Vector vCenter2, vHalfExtent2;
			VectorAdd( m_Clusters[j].m_pLeafNode->m_vMinBounds, m_Clusters[j].m_pLeafNode->m_vMaxBounds, vCenter2 );
			VectorScale( vCenter2, 0.5f, vCenter2 );
			VectorSubtract( m_Clusters[j].m_pLeafNode->m_vMaxBounds, vCenter2, vHalfExtent2 );
			
			Vector vTestMin, vTestMax, vTestPoint;
			VectorSubtract( vCenter1, vCenter2, vTestPoint );
			VectorAdd( vHalfExtent1, vHalfExtent2, vTestMax );
			VectorSubtract( vec3_origin, vTestMax, vTestMin );
			
			float flDistanceSquared = CalcSqrDistanceToAABB( vTestMin, vTestMax, vTestPoint );
			
			if ( flDistanceSquared < m_flVisibilityRadius * m_flVisibilityRadius )
			{
				m_VisibilityData[nByteIndex] |= ( 1 << nBitIndex );
			}
		}
	}
}

void CSimpleBSPFile::AssignClusterIndicesToLeaves( CBSPNode *pNode )
{
	if ( pNode->IsLeaf() )
	{
		if ( ( pNode->m_ContentsFlags & CONTENTS_SOLID ) == 0 )
		{
			pNode->m_nClusterIndex = m_Clusters.AddToTail();
			m_Clusters[pNode->m_nClusterIndex].m_pLeafNode = pNode;
		}
	}
	else
	{
		AssignClusterIndicesToLeaves( pNode->m_pChildren[0] );
		AssignClusterIndicesToLeaves( pNode->m_pChildren[1] );
	}
}

void CSimpleBSPFile::CreateDisplacementFaces()
{
	m_DisplacementFaces.SetCount( m_pMapFile->GetDisplacementCount() );

	for ( int i = 0; i < m_DisplacementFaces.Count(); ++ i )
	{
		const CMapDisplacement *pMapDisplacement = &m_pMapFile->GetDisplacements()[i];
		const MapBrushSide_t *pMapBrushSide = &m_pMapFile->GetBrushSides()[pMapDisplacement->m_nOriginalBrushSide];
		m_DisplacementFaces[i].m_nTextureInfoIndex = pMapBrushSide->m_nTextureInfoIndex;
		m_DisplacementFaces[i].m_nPlaneIndex = pMapBrushSide->m_nPlaneIndex;
		m_DisplacementFaces[i].m_Polygon = pMapBrushSide->m_Polygon;
		m_DisplacementFaces[i].m_nDisplacementIndex = i;
		m_DisplacementFaces[i].m_nSerializedFaceIndex = m_nNextFaceIndex ++;
	}
}

void CSimpleBSPFile::PopulateTreeWithDetail( const CBSPTree *pTree, int nFirstBrush, int nNumBrushes, CUtlVector< CBSPFace * > *pDetailFaceList )
{
	CUtlVector< CBSPBrush * > detailBrushes;

	CreateBSPBrushList( 
		m_pMapFile->GetBrushes() + nFirstBrush, 
		nNumBrushes, 
		true, 
		false,
		m_pMapFile->GetMinBounds(), 
		m_pMapFile->GetMaxBounds(), 
		&detailBrushes );

	for ( int i = 0; i < detailBrushes.Count(); ++ i )
	{
		// Only look for visible brushes
		if ( ( detailBrushes[i]->m_ContentsFlags & ALL_VISIBLE_CONTENTS ) != 0 )
		{
			for ( int j = 0; j < detailBrushes[i]->m_Sides.Count(); ++ j )
			{
				CBSPBrushSide *pSide = &detailBrushes[i]->m_Sides[j];
				
				// Don't emit NODRAW faces
				if ( pSide->m_nTextureInfoIndex != NODE_TEXTURE_INFO_INDEX && 
					 ( m_pMapFile->GetTextureInfos()[pSide->m_nTextureInfoIndex].m_SurfaceFlags & SURF_NODRAW ) == 0 )
				{
					CBSPFace *pNewFace = new CBSPFace( detailBrushes[i], pSide );
					int nNewFaceIndex = pDetailFaceList->AddToTail( pNewFace );

					SubdivideFaceForLightmaps( m_pMapFile, pDetailFaceList, nNewFaceIndex );
				}
			}
		}
	}

	for ( int i = 0; i < pDetailFaceList->Count(); ++ i )
	{
		// @TODO: why bother to send a copy of the face down, when all we really need to do is test the extent of the
		// original face against each leaf node's brush volume?
		CBSPFace clonedFace( *(*pDetailFaceList)[i] );
		FilterFaceIntoTree( pTree->m_pRoot, &clonedFace, (*pDetailFaceList)[i] );
	}

	for ( int i = 0; i < detailBrushes.Count(); ++ i )
	{
		// This function moves newly allocated brushes from detailBrushes into the tree's nodes, which will then own the brushes
		FilterBrushIntoTree( pTree->m_pRoot, detailBrushes[i] );
	}
}

void CSimpleBSPFile::FilterFaceIntoTree( CBSPNode *pNode, CBSPFace *pClippedFace, CBSPFace *pOriginalFace )
{
	if ( pNode->IsLeaf() )
	{
		if ( ( pNode->m_ContentsFlags & CONTENTS_SOLID ) == 0 )
		{
			pNode->m_Faces.AddToTail( pOriginalFace );
			// Since we know this face is actually referenced by a valid leaf, assign this node a unique/sequential
			// face index if it doesn't already have one.  Since a face can be included in multiple leaves, it is 
			// possible that this face has already been assigned a face index.
			if ( pOriginalFace->m_nSerializedFaceIndex == -1 )
			{
				pOriginalFace->m_nSerializedFaceIndex = m_nNextFaceIndex ++;
			}
		}
	}
	else
	{
		Plane_t *pPlane = &m_PlaneHash.m_Planes[pNode->m_nSplitPlaneIndex];
		Polygon_t onPolygon, frontPolygon, backPolygon;
		ChopPolygon( pClippedFace->m_Polygon, pPlane->m_vNormal, pPlane->m_flDistance, &onPolygon, &frontPolygon, &backPolygon );

		if ( onPolygon.m_Points.Count() > 0 )
		{
			Plane_t *pFacePlane = &m_PlaneHash.m_Planes[pClippedFace->m_nPlaneIndex];
			if ( DotProduct( pFacePlane->m_vNormal, pPlane->m_vNormal ) > 0 )
			{
				frontPolygon.m_Points.Swap( onPolygon.m_Points );
			}
			else
			{
				backPolygon.m_Points.Swap( onPolygon.m_Points );
			}
		}

		if ( frontPolygon.m_Points.Count() > 0 )
		{
			CBSPFace newFace( *pClippedFace, &frontPolygon );
			FilterFaceIntoTree( pNode->m_pChildren[0], &newFace, pOriginalFace );
		}
		if ( backPolygon.m_Points.Count() > 0 )
		{
			CBSPFace newFace( *pClippedFace, &backPolygon );
			FilterFaceIntoTree( pNode->m_pChildren[1], &newFace, pOriginalFace );
		}
	}
}

void CSimpleBSPFile::FilterBrushIntoTree( CBSPNode *pNode, CBSPBrush *pBrush )
{
	if ( pNode->IsLeaf() )
	{
		if ( pNode->m_ContentsFlags & CONTENTS_SOLID )
		{
			delete pBrush;
		}
		else
		{
			pNode->m_ClippedBrushes.AddToTail( pBrush );
		}
	}
	else
	{
		CBSPBrush *pFront, *pBack;
		SplitBrush( pBrush, pNode->m_nSplitPlaneIndex, &pFront, &pBack );
		delete pBrush;
		
		if ( pFront )
		{
			FilterBrushIntoTree( pNode->m_pChildren[0], pFront );
		}
		if ( pBack )
		{
			FilterBrushIntoTree( pNode->m_pChildren[1], pBack );
		}
	}
}

//////////////////////////////////////////////////////////////////////////
// Helper function implementations
//////////////////////////////////////////////////////////////////////////

static void AttachPortalToNodes( CBSPPortal *pPortal, CBSPNode *pNode0, CBSPNode *pNode1 )
{
	Assert( pPortal->m_pNodes[0] == NULL && pPortal->m_pNodes[1] == NULL );
	pPortal->m_pNodes[0] = pNode0;
	pPortal->m_pNodes[1] = pNode1;
	pNode0->m_Portals.AddToTail( pPortal );
	pNode1->m_Portals.AddToTail( pPortal );
}

static void DetachPortalFromNodes( CBSPPortal *pPortal )
{
	Assert( pPortal->m_pNodes[0] != NULL && pPortal->m_pNodes[1] != NULL );

	bool bFound1 = pPortal->m_pNodes[0]->m_Portals.FindAndRemove( pPortal );
	bool bFound2 = pPortal->m_pNodes[1]->m_Portals.FindAndRemove( pPortal );
	Assert( bFound1 && bFound2 );
	bFound1; bFound2;
	pPortal->m_pNodes[0] = pPortal->m_pNodes[1] = NULL;
}

static void ReverseBrushList( CUtlVector< CBSPBrush * > *pBrushList )
{
	int nCount = pBrushList->Count();
	for ( int i = 0; i < nCount / 2; ++ i )
	{
		CBSPBrush *pTemp = (*pBrushList)[i];
		(*pBrushList)[i] = (*pBrushList)[nCount - 1 - i];
		(*pBrushList)[nCount - 1 - i] = pTemp;
	}
}

static MapBrushContentsFlags_t VisibleContents( MapBrushContentsFlags_t contents )
{
	int i;
	for ( i = 1; i <= LAST_VISIBLE_CONTENTS; i <<= 1)
	{
		if ( contents & i )
		{
			return ( MapBrushContentsFlags_t )i;
		}
	}

	return CONTENTS_EMPTY;
}

static void SubdivideFaceForLightmaps( const CSimpleMapFile *pMapFile, CUtlVector< CBSPFace * > *pFaceList, int nOriginalFaceIndex )
{
	CBSPFace *pOriginalFace = pFaceList->Element( nOriginalFaceIndex );
	
	const MapTextureInfo_t *pTextureInfo = pMapFile->GetTextureInfos() + pOriginalFace->m_nTextureInfoIndex;
	if ( pTextureInfo->m_SurfaceFlags & SURF_NOLIGHT )
	{
		// Don't split if the surface does not use lightmaps
		return;
	}

	bool bRemoveOriginalFace = false;

	for ( int nAxis = 0; nAxis < 2; ++ nAxis )
	{
		// Check lightmap dimensions against max extent in each direction (U and V)
		float flLightmapMin, flLightmapMax;
		flLightmapMin = FLT_MAX;
		flLightmapMax = -FLT_MAX;

		Vector vSplitPlaneNormal;
		VECTOR_COPY( pTextureInfo->m_flLightmapVectors[nAxis], vSplitPlaneNormal );

		for ( int nPoint = 0; nPoint < pOriginalFace->m_Polygon.m_Points.Count(); ++ nPoint )
		{
			const Vector &vPoint = pOriginalFace->m_Polygon.m_Points[nPoint];
			float flCoordinate = vSplitPlaneNormal.Dot( vPoint );
			if ( flCoordinate < flLightmapMin )
			{
				flLightmapMin = flCoordinate;
			}
			if ( flCoordinate > flLightmapMax )
			{
				flLightmapMax = flCoordinate;
			}
		}

		flLightmapMin = floorf( flLightmapMin );
		flLightmapMax = ceilf( flLightmapMax );

		if ( ( int )( flLightmapMax - flLightmapMin ) > MAX_BRUSH_LIGHTMAP_DIM_WITHOUT_BORDER )
		{
			float flLuxelsPerWorldUnit = vSplitPlaneNormal.NormalizeInPlace();
			float flDist = ( flLightmapMin + MAX_BRUSH_LIGHTMAP_DIM_WITHOUT_BORDER - 1.0f ) / flLuxelsPerWorldUnit;
			Polygon_t frontPolygon, backPolygon;
			ChopPolygon( pOriginalFace->m_Polygon, vSplitPlaneNormal, flDist, NULL, &frontPolygon, &backPolygon );
			if ( frontPolygon.m_Points.Count() == 0 || backPolygon.m_Points.Count() == 0 )
			{
				Log_Error( LOG_VBSP2, "SubdivideFaceForLightmaps: face too big for lightmapping but split operation failed." );
			}

			CBSPFace *pNewFace1 = new CBSPFace( *pOriginalFace, &frontPolygon );
			CBSPFace *pNewFace2 = new CBSPFace( *pOriginalFace, &backPolygon );
			int nFace1Index = pFaceList->AddToTail( pNewFace1 );
			int nFace2Index = pFaceList->AddToTail( pNewFace2 );
			SubdivideFaceForLightmaps( pMapFile, pFaceList, nFace1Index );
			SubdivideFaceForLightmaps( pMapFile, pFaceList, nFace2Index );

			// Refresh pointer in case of array re-alloc
			pOriginalFace = pFaceList->Element( nOriginalFaceIndex );
			bRemoveOriginalFace = true;
		}
	}

	if ( bRemoveOriginalFace )
	{
		pFaceList->FastRemove( nOriginalFaceIndex );
	}
}