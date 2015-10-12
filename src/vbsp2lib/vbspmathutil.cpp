//============ Copyright (c) Valve Corporation, All rights reserved. ============
//
// Utility functions for BSP and map file math operations.
//
//===============================================================================

#include "mathlib/mathlib.h"
#include "worldsize.h"
#include "vbspmathutil.h"

PlaneSide_t GetPlaneSide( const Vector &vMin, const Vector &vMax, Plane_t *pPlane )
{
	PlaneSide_t side = (PlaneSide_t) 0;
	Vector vCorners[2];
	float flDistance[2];

	// If this is an axis-aligned plane...
	if ( pPlane->m_Type < 3 )
	{
		// This code assumes that the plane is always facing the positive direction,
		// since this is only used by the code which performs BSP splits
		// (see CSimpleBSPFile::FindBestSplitPlane)
		Assert( pPlane->m_vNormal[pPlane->m_Type] > 0 );
		if ( vMax[pPlane->m_Type] > pPlane->m_flDistance + c_flPlaneSideEpsilon )
		{
			side = (PlaneSide_t) ( side | PLANE_SIDE_FRONT );
		}
		if ( vMin[pPlane->m_Type] < pPlane->m_flDistance - c_flPlaneSideEpsilon )
		{
			side = (PlaneSide_t) ( side | PLANE_SIDE_BACK );
		}

		return side;
	}

	for ( int i = 0; i < 3; ++ i )
	{
		if ( pPlane->m_vNormal[i] < 0.0f )
		{
			vCorners[0][i] = vMin[i];
			vCorners[1][i] = vMax[i];
		}
		else
		{
			vCorners[0][i] = vMax[i];
			vCorners[1][i] = vMin[i];
		}
	}

	flDistance[0] = DotProduct( pPlane->m_vNormal, vCorners[0] ) - pPlane->m_flDistance;
	flDistance[1] = DotProduct( pPlane->m_vNormal, vCorners[1] ) - pPlane->m_flDistance;

	if ( flDistance[0] >= c_flPlaneSideEpsilon )
	{
		side = (PlaneSide_t) ( side | PLANE_SIDE_FRONT );
	}

	if ( flDistance[1] < c_flPlaneSideEpsilon )
	{
		side = (PlaneSide_t) ( side | PLANE_SIDE_BACK );
	}

	return side;
}

bool SnapVector( Vector& vNormal )
{
	int	i;

	for ( i = 0; i < 3; ++ i )
	{
		if ( fabs(vNormal[i] - 1) < c_flNormalEpsilon )
		{
			VectorClear (vNormal);
			vNormal[i] = 1;
			return true;
		}

		if ( fabs(vNormal[i] - -1) < c_flNormalEpsilon )
		{
			VectorClear (vNormal);
			vNormal[i] = -1;
			return true;
		}
	}

	return false;
}

void SnapPlane( Vector &vNormal, vec_t &flDistance, const Vector &v0, const Vector &v1, const Vector &v2 )
{
	if ( SnapVector( vNormal ) )
	{
		//
		// Calculate a new plane constant using the snapped vNormal. Use the
		// centroid of the three plane points to minimize error. This is like
		// rotating the plane around the centroid.
		//
		Vector v3 = ( v0 + v1 + v2 ) / 3.0f;
		flDistance = vNormal.Dot( v3 );
	}

	if ( fabs( flDistance - RoundInt( flDistance ) ) < c_flNormalEpsilon )
	{
		flDistance = RoundInt( flDistance );
	}
}

bool PlaneEqual( Plane_t *pPlane, const Vector &vNormal, float flDistance )
{
	if ( fabsf( pPlane->m_vNormal[0] - vNormal[0] ) < c_flNormalEpsilon &&
		 fabsf( pPlane->m_vNormal[1] - vNormal[1] ) < c_flNormalEpsilon &&
		 fabsf( pPlane->m_vNormal[2] - vNormal[2] ) < c_flNormalEpsilon &&
		 fabsf( pPlane->m_flDistance - flDistance ) < c_flDistanceEpsilon )
	{
		return true;
	}
	else
	{
		return false;
	}
}

int	GetPlaneTypeFromNormal( const Vector & vNormal )
{
	float flX, flY, flZ;

	// NOTE: should these have an epsilon around 1.0?		
	if ( vNormal[0] == 1.0f || vNormal[0] == -1.0f )
	{
		return PLANE_X;
	}
	else if ( vNormal[1] == 1.0f || vNormal[1] == -1.0f )
	{
		return PLANE_Y;
	}
	else if ( vNormal[2] == 1.0f || vNormal[2] == -1.0f )
	{
		return PLANE_Z;
	}

	flX = fabsf( vNormal[0] );
	flY = fabsf( vNormal[1] );
	flZ = fabsf( vNormal[2] );

	if (flX >= flY && flX >= flZ)
	{
		return PLANE_ANYX;
	}
	else if (flY >= flX && flY >= flZ)
	{
		return PLANE_ANYY;
	}
	else
	{
		return PLANE_ANYZ;
	}
}

Vector TriangleNormal( const Vector &v0, const Vector &v1, const Vector &v2 )
{
	Vector e0 = v1 - v0;
	Vector e1 = v2 - v0;
	Vector normal = CrossProduct( e1, e0 );
	VectorNormalize( normal );

	return normal;
}

bool IsPolygonTiny( Polygon_t *pPolygon )
{
	int nNonTinyEdges = 0;
	const float c_flTinyThreshold = 0.2f;
	for ( int i = 0; i < pPolygon->m_Points.Count(); ++ i )
	{
		Vector vDiff;
		int j = ( i + 1 ) % pPolygon->m_Points.Count();
		VectorSubtract( pPolygon->m_Points[j], pPolygon->m_Points[i], vDiff );
		if ( VectorLength( vDiff ) > c_flTinyThreshold )
		{
			if ( ++ nNonTinyEdges >= 3 )
				return false;
		}
	}

	return true;
}

bool IsPolygonHuge( Polygon_t *pPolygon )
{
	for ( int i = 0; i < pPolygon->m_Points.Count(); ++ i )
	{
		for ( int j = 0; j < 3; ++ j )
		{
			if ( pPolygon->m_Points[i][j] < MIN_COORD_INTEGER || pPolygon->m_Points[i][j] > MAX_COORD_INTEGER )
			{
				return true;
			}
		}
	}

	return false;
}

float ComputePolygonArea( const Polygon_t &polygon )
{
	float flArea = 0.0f;

	// Sum up triangle areas
	for ( int i = 2; i < polygon.m_Points.Count(); ++ i )
	{
		Vector v1, v2, vCross;
		VectorSubtract( polygon.m_Points[i - 1], polygon.m_Points[0], v1 );
		VectorSubtract( polygon.m_Points[i], polygon.m_Points[0], v2 );
		CrossProduct( v1, v2, vCross );
		flArea += VectorLength( vCross );
	}

	return flArea * 0.5f;
}

// Several of the following functions have been taken from polylib.cpp and adapted
// from 'winding_t' to 'Polygon_t'.  The primary reason for copying/rewriting them
// is that the memory allocation policy of polylib is incompatible with the new BSP library.
//
// These functions may not have been fully fixed up to meet coding conventions.

// This function was copied from BaseWindingForPlane in polylib.cpp.
void CreatePolygonFromPlane( const Vector &vNormal, float flDistance, Polygon_t *pPolygon )
{
	int		i, x;
	vec_t	max, v;
	Vector	org, vright, vup;

	// find the major axis

	max = -1;
	x = -1;
	for (i=0 ; i<3; i++)
	{
		v = fabs(vNormal[i]);
		if (v > max)
		{
			x = i;
			max = v;
		}
	}
	if (x==-1)
		Error ("BasePolygonForPlane: no axis found");

	VectorCopy (vec3_origin, vup);	
	switch (x)
	{
	case 0:
	case 1:
		vup[2] = 1;
		break;		
	case 2:
		vup[0] = 1;
		break;		
	}

	v = DotProduct (vup, vNormal);
	VectorMA (vup, -v, vNormal, vup);
	VectorNormalize (vup);

	VectorScale (vNormal, flDistance, org);

	CrossProduct (vup, vNormal, vright);

	VectorScale (vup, (MAX_COORD_INTEGER*4), vup);
	VectorScale (vright, (MAX_COORD_INTEGER*4), vright);

	// project a really big	axis aligned box onto the plane
	Assert( pPolygon->m_Points.Count() == 0 );
	pPolygon->m_Points.AddMultipleToTail( 4 );

	VectorSubtract (org, vright, pPolygon->m_Points[0]);
	VectorAdd (pPolygon->m_Points[0], vup, pPolygon->m_Points[0]);

	VectorAdd (org, vright, pPolygon->m_Points[1]);
	VectorAdd (pPolygon->m_Points[1], vup, pPolygon->m_Points[1]);

	VectorAdd (org, vright, pPolygon->m_Points[2]);
	VectorSubtract (pPolygon->m_Points[2], vup, pPolygon->m_Points[2]);

	VectorSubtract (org, vright, pPolygon->m_Points[3]);
	VectorSubtract (pPolygon->m_Points[3], vup, pPolygon->m_Points[3]);
}

// This function was copied from ClipWindingEpsilon in polylib.cpp.
void ChopPolygon( const Polygon_t &polygon, const Vector &vNormal, float flDistance, Polygon_t *pOn, Polygon_t *pFront, Polygon_t *pBack )
{
	float flPlaneDistances[MAX_POINTS_ON_POLYGON + 4];
	int	nSides[MAX_POINTS_ON_POLYGON + 4];
	int	nSideCounts[3];
	float flDot;
	int	i, j;

	if ( pOn )
	{
		pOn->m_Points.RemoveAll();
	}

	pFront->m_Points.RemoveAll();
	pBack->m_Points.RemoveAll();

	if ( polygon.m_Points.Count() >= MAX_POINTS_ON_POLYGON )
	{
		Log_Error( LOG_VBSP2, "Too many points in polygon.\n" );
		return;
	}

	// Tally # of points in front, in back, and directly on the cutting plane
	nSideCounts[0] = nSideCounts[1] = nSideCounts[2] = 0;
	for ( i = 0; i < polygon.m_Points.Count(); ++ i )
	{
		flDot = DotProduct( polygon.m_Points[i], vNormal );
		flDot -= flDistance;
		flPlaneDistances[i] = flDot;
		if ( flDot > c_flPlaneClipEpsilon )
		{
			nSides[i] = SIDE_FRONT;
		}
		else if ( flDot < -c_flPlaneClipEpsilon )
		{
			nSides[i] = SIDE_BACK;
		}
		else
		{
			nSides[i] = SIDE_ON;
		}
		nSideCounts[nSides[i]]++;
	}
	nSides[i] = nSides[0];
	flPlaneDistances[i] = flPlaneDistances[0];

	if ( pOn && nSideCounts[0] == 0 && nSideCounts[1] == 0 )
	{
		pOn->m_Points = polygon.m_Points;
		return;
	}

	if ( nSideCounts[0] == 0 )
	{
		// Completely clipped
		pBack->m_Points = polygon.m_Points;
		return;
	}

	if ( nSideCounts[1] == 0 )
	{
		// Completely unclipped
		pFront->m_Points = polygon.m_Points;
		return;
	}

	for ( i = 0; i < polygon.m_Points.Count(); ++ i )
	{
		const Vector& p1 = polygon.m_Points[i];

		if ( nSides[i] == SIDE_ON )
		{
			pBack->m_Points.AddToTail( p1 );
			pFront->m_Points.AddToTail( p1 );
			continue;
		}
		else if ( nSides[i] == SIDE_FRONT )
		{
			pFront->m_Points.AddToTail( p1 );
			// May need to generate another point
		}
		else if ( nSides[i] == SIDE_BACK )
		{
			pBack->m_Points.AddToTail( p1 );
			// May need to generate another point
		}

		if ( nSides[i + 1] == SIDE_ON || nSides[i + 1] == nSides[i] )
			continue;

		// Generate a split point
		const Vector& p2 = polygon.m_Points[( i + 1 ) % polygon.m_Points.Count() ];
		Vector vMid;

		flDot = flPlaneDistances[i] / ( flPlaneDistances[i] - flPlaneDistances[i + 1] );
		for ( j = 0; j < 3; ++ j )
		{	
			// Avoid round off error when possible
			if ( vNormal[j] == 1 )
				vMid[j] = flDistance;
			else if ( vNormal[j] == -1 )
				vMid[j] = -flDistance;
			else
				vMid[j] = p1[j] + flDot * ( p2[j] - p1[j] );
		}

		pBack->m_Points.AddToTail( vMid );
		pFront->m_Points.AddToTail( vMid );
	}

	if ( pBack->m_Points.Count() > polygon.m_Points.Count() + 4 || pFront->m_Points.Count() > polygon.m_Points.Count() + 4 )
		Error ("ChopPolygon: Num points exceeded estimate");
	if ( pBack->m_Points.Count() > MAX_POINTS_ON_POLYGON || pFront->m_Points.Count() > MAX_POINTS_ON_POLYGON )
		Error ("ChopPolygon: Exceeded MAX_POINTS_ON_POLYGON");
}

// This function was copied from ChopWindingInPlace in polylib.cpp.
void ChopPolygonInPlace( Polygon_t *pPolygon, const Vector &vNormal, float flDistance )
{
	float flPlaneDistances[MAX_POINTS_ON_POLYGON + 4];
	int	nSides[MAX_POINTS_ON_POLYGON + 4];
	int	nSideCounts[3];
	float flDot;
	int	i, j;
	
	if ( pPolygon->m_Points.Count() >= MAX_POINTS_ON_POLYGON )
	{
		Log_Error( LOG_VBSP2, "Too many points in polygon.\n" );
		return;
	}

	// Tally # of points in front, in back, and directly on the cutting plane
	nSideCounts[0] = nSideCounts[1] = nSideCounts[2] = 0;
	for ( i = 0; i < pPolygon->m_Points.Count(); ++ i )
	{
		flDot = DotProduct( pPolygon->m_Points[i], vNormal );
		flDot -= flDistance;
		flPlaneDistances[i] = flDot;
		if ( flDot > c_flPlaneClipEpsilon )
		{
			nSides[i] = SIDE_FRONT;
		}
		else if ( flDot < -c_flPlaneClipEpsilon )
		{
			nSides[i] = SIDE_BACK;
		}
		else
		{
			nSides[i] = SIDE_ON;
		}
		nSideCounts[nSides[i]]++;
	}
	nSides[i] = nSides[0];
	flPlaneDistances[i] = flPlaneDistances[0];

	if ( nSideCounts[0] == 0 )
	{
		// Completely clipped
		pPolygon->m_Points.RemoveAll();
		return;
	}

	if ( nSideCounts[1] == 0 )
	{
		// No change
		return;
	}

	Vector vNewPolygonPoints[MAX_POINTS_ON_POLYGON + 4];
	int nNewPolygonPoints = 0;

	for ( i = 0; i < pPolygon->m_Points.Count(); ++ i )
	{
		Vector& p1 = pPolygon->m_Points[i];

		if ( nSides[i] == SIDE_ON )
		{
			VectorCopy( p1, vNewPolygonPoints[nNewPolygonPoints] );
			++ nNewPolygonPoints;
			continue;
		}
		else if ( nSides[i] == SIDE_FRONT )
		{
			VectorCopy( p1, vNewPolygonPoints[nNewPolygonPoints] );
			++ nNewPolygonPoints;
			// May need to generate another point
		}

		if ( nSides[i + 1] == SIDE_ON || nSides[i + 1] == nSides[i] )
			continue;

		// Generate a split point
		Vector& p2 = pPolygon->m_Points[( i + 1 ) % pPolygon->m_Points.Count() ];
		Vector vMid;

		flDot = flPlaneDistances[i] / ( flPlaneDistances[i] - flPlaneDistances[i + 1] );
		for ( j = 0; j < 3; ++ j )
		{	
			// Avoid round off error when possible
			if ( vNormal[j] == 1 )
				vMid[j] = flDistance;
			else if ( vNormal[j] == -1 )
				vMid[j] = -flDistance;
			else
				vMid[j] = p1[j] + flDot * ( p2[j] - p1[j] );
		}

		VectorCopy( vMid, vNewPolygonPoints[nNewPolygonPoints] );
		++ nNewPolygonPoints;
	}

	if ( nNewPolygonPoints > pPolygon->m_Points.Count() + 4 )
		Error ("ChopPolygonInPlace: Num points exceeded estimate");
	if ( nNewPolygonPoints > MAX_POINTS_ON_POLYGON )
		Error ("ChopPolygonInPlace: Exceeded MAX_POINTS_ON_POLYGON");

	pPolygon->m_Points.SetCountNonDestructively( nNewPolygonPoints );
	memcpy( &pPolygon->m_Points[0], vNewPolygonPoints, nNewPolygonPoints * sizeof( Vector ) );
}

CPlaneHash::CPlaneHash()
{
	// Initialize to invalid value
	memset( m_HashTable, -1, sizeof( m_HashTable ) );
}

int CPlaneHash::FindPlaneIndex( const Vector &vNormal, float flDistance )
{
	// Discretize coordinates to multiples of 8
	int nHash = (int)fabsf( flDistance ) / 8;
	nHash &= ( PLANE_HASH_TABLE_SIZE - 1 );

	if ( fabsf( flDistance - floorf( flDistance + 0.5f ) ) < c_flDistanceEpsilon )
	{
		flDistance = floorf( flDistance + 0.5f );
	}

	Vector vFixedNormal = vNormal;
	for ( int i = 0; i < 3; ++ i )
	{
		if ( fabsf( vFixedNormal[i] ) < c_flNormalEpsilon )
		{
			vFixedNormal[i] = 0.0f;
		}
	}

	// Search neighboring buckets
	for ( int i = -1; i <= 1; ++ i )
	{
		int h = ( nHash + i ) & ( PLANE_HASH_TABLE_SIZE - 1 );
		for ( int nPlaneIndex = m_HashTable[h]; 
			nPlaneIndex != -1; 
			nPlaneIndex = m_Planes[nPlaneIndex].m_nNextPlaneIndex )
		{
			if ( PlaneEqual( &m_Planes[nPlaneIndex], vFixedNormal, flDistance ) )
			{
				return nPlaneIndex;
			}
		}
	}

	HashedPlane_t *pPlane1 = AllocateNewPlane();
	HashedPlane_t *pPlane2 = AllocateNewPlane();

	pPlane1->m_vNormal = vFixedNormal;
	pPlane2->m_vNormal = -vFixedNormal;
	pPlane1->m_flDistance = flDistance;
	pPlane2->m_flDistance = -flDistance;
	pPlane1->m_Type = pPlane2->m_Type = GetPlaneTypeFromNormal( vFixedNormal );

	int nReturnIndex = m_Planes.Count() - 2;

	// Both planes will be added to the same entry linked list because their absolute distance value is equal
	pPlane1->m_nNextPlaneIndex = nReturnIndex + 1;
	pPlane2->m_nNextPlaneIndex = m_HashTable[nHash];
	m_HashTable[nHash] = nReturnIndex;

	// If the plane is axis-aligned...
	if ( pPlane1->m_Type < 3 )
	{
		if ( pPlane1->m_vNormal.x < 0.0f || pPlane1->m_vNormal.y < 0.0f || pPlane1->m_vNormal.z < 0.0f )
		{
			// The positive plane should go first, so swap the plane values
			Vector vTemp = pPlane1->m_vNormal;
			pPlane1->m_vNormal = pPlane2->m_vNormal;
			pPlane2->m_vNormal = vTemp;
			float flTemp = pPlane1->m_flDistance;
			pPlane1->m_flDistance = pPlane2->m_flDistance;
			pPlane2->m_flDistance = flTemp;
			
			// Return the index to pPlane2, which is one higher than pPlane1
			++ nReturnIndex;
		}
	}

	return nReturnIndex;
}

int CPlaneHash::FindPlaneIndex( Vector vPoints[3] )
{
	Vector	t1, t2, vNormal;
	vec_t	flDistance;

	VectorSubtract( vPoints[0], vPoints[1], t1 );
	VectorSubtract( vPoints[2], vPoints[1], t2 );
	CrossProduct( t1, t2, vNormal );
	VectorNormalize( vNormal );

	if ( VectorLength( vNormal ) < 0.5f )
	{
		Log_Error( LOG_VBSP2, "Invalid normal vector for plane.\n" );
		return -1;
	}

	flDistance = DotProduct( vPoints[0], vNormal );

	SnapPlane( vNormal, flDistance, vPoints[0], vPoints[1], vPoints[2] );

	return FindPlaneIndex( vNormal, flDistance );
}

HashedPlane_t *CPlaneHash::AllocateNewPlane()
{
	m_Planes.AddMultipleToTail( 1 );
	HashedPlane_t *pPlane = &m_Planes[m_Planes.Count() - 1];
	memset( pPlane, 0, sizeof( HashedPlane_t ) );
	pPlane->m_nNextPlaneIndex = -1;
	return &m_Planes[m_Planes.Count() - 1];
}

CVertexHash::CVertexHash()
{
	Q_memset( m_nVertexHash, -1, sizeof( m_nVertexHash ) );
}

void CVertexHash::Purge()
{
	m_Vertices.Purge();
	m_VertexHashChain.Purge();
	Q_memset( m_nVertexHash, -1, sizeof( m_nVertexHash ) );
}

int CVertexHash::FindVertexIndex( const Vector &vertex, bool bAlwaysAdd )
{
	Vector roundedVertex;
	int nBucket[3];

	// Snap vector to the nearest integer coordinates if possible.
	for ( int i = 0; i < 3; ++ i )
	{
		int nRoundedCoordinate = ( int )( vertex[i] + 0.5f );
		float flRoundedCoordinate = nRoundedCoordinate;
		if ( fabsf( vertex[i] - flRoundedCoordinate ) < c_flDistanceEpsilon )
		{
			roundedVertex[i] = flRoundedCoordinate;
		}
		else
		{
			roundedVertex[i] = vertex[i];
		}
		// Compute which X & Y hash bucket this vector is in.
		nBucket[i] = ( MAX_COORD_INTEGER + nRoundedCoordinate ) >> m_nHashBitShift;
		if ( nBucket[i] < 0 || nBucket[i] >= m_nHashLength )
		{
			Log_Error( LOG_VBSP2, "CVertexHash::FindVertexIndex: point outside valid range.\n" );
		}
	}

	// Compute hash bucket index from X & Y indices.
	int nBucketIndex = nBucket[1] * m_nHashLength + nBucket[0];

	if ( !bAlwaysAdd )
	{
		// Search the hash for a match
		for ( int nVertex = m_nVertexHash[nBucketIndex]; nVertex != -1; nVertex = m_VertexHashChain[nVertex] )
		{
			// Try to find a match in the hash.
			Assert( nVertex < m_Vertices.Count() );
			if ( fabsf( m_Vertices[nVertex].x - roundedVertex.x ) < c_flWeldVertexEpsilon &&
				fabsf( m_Vertices[nVertex].y - roundedVertex.y ) < c_flWeldVertexEpsilon &&
				fabsf( m_Vertices[nVertex].z - roundedVertex.z ) < c_flWeldVertexEpsilon )
			{
				return nVertex;
			}
		}
	}
	
	// No match found, create a new vertex and add it to the hash.
	int nNewVertexIndex = m_VertexHashChain.Count();

	m_Vertices.AddToTail( roundedVertex );
	m_VertexHashChain.AddToTail( m_nVertexHash[nBucketIndex] );
	m_nVertexHash[nBucketIndex] = nNewVertexIndex;

	return nNewVertexIndex;
}
