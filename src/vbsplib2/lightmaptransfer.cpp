//============ Copyright (c) Valve Corporation, All rights reserved. ============
//
// Classes to aid in transferring lightmap data (luxels) between BSPs.
//
//===============================================================================

#include "lightmaptransfer.h"
#include "serializesimplebspfile.h"

static const float LUXEL_WORLD_SPACE_EPSILON = 1e-3;
static const float LUXEL_NORMAL_MINIMUM_DOT_PRODUCT = 0.9f;

static void ComputeFacePlane( const CMemoryBSPFile *pBSPFile, int nFace, Vector *p0, Vector *pNormal );
static void CalculateLuxelToWorldTransform( const texinfo_t *pTexInfo, const Vector &vFaceNormal, float flFaceDistance, Vector *pLuxelOrigin, Vector *pS, Vector *pT );

//////////////////////////////////////////////////////////////////////////
// Public Implementation
//////////////////////////////////////////////////////////////////////////

CLuxelHash::CLuxelHash( int nHashBucketCount )
{
	m_UniformGrid.SetCount( MAX( nHashBucketCount, 1 ) );
	memset( m_UniformGrid.Base(), -1, m_UniformGrid.Count() * sizeof( int ) );
}

void CLuxelHash::AddSourceBSPFile( const CMemoryBSPFile *pSourceBSPFile, const Vector &vOffset )
{
	for ( int nFace = 0; nFace < pSourceBSPFile->m_FaceList.Count(); ++ nFace )
	{
		const dface_t *pFace = &pSourceBSPFile->m_FaceList[nFace];
		const texinfo_t *pTexInfo = &pSourceBSPFile->m_TexInfoList[pFace->texinfo];

		// Skip faces without lightmaps
		if ( pFace->lightofs == -1 )
		{
			continue;
		}

		// @TODO: compute # of styles by reading from source file
		int nStyleCount = 1;
		bool bHasBumpLighting = ( pTexInfo->flags & SURF_BUMPLIGHT ) != 0;
		int nLuxelSize = bHasBumpLighting ? 4 * sizeof( ColorRGBExp32 ) : sizeof( ColorRGBExp32 );

		int nSMax = pFace->m_LightmapTextureSizeInLuxels[0] + 1;
		int nTMax = pFace->m_LightmapTextureSizeInLuxels[1] + 1;

		Assert( pFace->lightofs >= 0 && ( pFace->lightofs + nSMax * nTMax * nLuxelSize * nStyleCount ) <= pSourceBSPFile->m_LightingData.Count() );

		Vector v0, vFaceNormal, vS, vT;
		ComputeFacePlane( pSourceBSPFile, nFace, &v0, &vFaceNormal );

		// Get the world space position of the s,t coordinate (0,0), on the same plane as the face
		Vector vWorldSpaceTextureOrigin;
		CalculateLuxelToWorldTransform( pTexInfo, vFaceNormal, vFaceNormal.Dot( v0 ), &vWorldSpaceTextureOrigin, &vS, &vT );

		for ( int nStyle = 0; nStyle < nStyleCount; ++ nStyle )
		{
			int nStyleOffset = nSMax * nTMax * nLuxelSize * nStyle;
			nStyleOffset; // silence compiler warnings in Release

			for ( int t = 0; t < nTMax; ++ t )
			{
				for ( int s = 0; s < nSMax; ++ s )
				{
					int nAbsoluteOffset = pFace->lightofs + nStyleOffset + ( t * nSMax + s ) * nLuxelSize;

					Vector vWorldSpaceLuxelPosition = vWorldSpaceTextureOrigin + ( float )( s + pFace->m_LightmapTextureMinsInLuxels[0] ) * vS + ( float )( t + pFace->m_LightmapTextureMinsInLuxels[1] ) * vT;
					AddLuxel( vOffset + vWorldSpaceLuxelPosition, vFaceNormal, ( const ColorRGBExp32 * )&pSourceBSPFile->m_LightingData[nAbsoluteOffset], nLuxelSize / sizeof( ColorRGBExp32 ) );
				}
			}
		}
	}

	int nLightStartLDR = m_WorldLightsLDR.Count();
	int nLightStartHDR = m_WorldLightsHDR.Count();
	m_WorldLightsLDR.AddMultipleToTail( pSourceBSPFile->m_WorldLightsLDR.Count(), pSourceBSPFile->m_WorldLightsLDR.Base() );
	m_WorldLightsHDR.AddMultipleToTail( pSourceBSPFile->m_WorldLightsHDR.Count(), pSourceBSPFile->m_WorldLightsHDR.Base() );

	for ( int nWorldLight = 0; nWorldLight < pSourceBSPFile->m_WorldLightsLDR.Count(); ++ nWorldLight )
	{
		int nLightIndexLDR = nWorldLight + nLightStartLDR;
		m_WorldLightsLDR[nLightIndexLDR].origin += vOffset;
	}

	for ( int nWorldLight = 0; nWorldLight < pSourceBSPFile->m_WorldLightsHDR.Count(); ++ nWorldLight )
	{
		int nLightIndexHDR = nWorldLight + nLightStartHDR;
		m_WorldLightsHDR[nLightIndexHDR].origin += vOffset;
	}
}

void CLuxelHash::CopyLighting( CMemoryBSPFile *pTargetBSPFile ) const
{
	pTargetBSPFile->m_LightingData.RemoveAll();
	for ( int nFace = 0; nFace < pTargetBSPFile->m_FaceList.Count(); ++ nFace )
	{
		CopyFaceLighting( pTargetBSPFile, nFace );
	}

	CopyWorldLights( pTargetBSPFile );
}

//////////////////////////////////////////////////////////////////////////
// Private Implementation
//////////////////////////////////////////////////////////////////////////

void CLuxelHash::AddLuxel( const Vector &vPosition, const Vector &vNormal, const ColorRGBExp32 *pLuxelData, int nDataLength )
{
	IntVector3D vIntegerPosition( vPosition, LUXEL_WORLD_SPACE_EPSILON );
	int nGridEntry = GetGridEntry( vIntegerPosition );

	int nOldEntry = m_UniformGrid[nGridEntry];
	int nHashEntry = m_HashEntries.AddToTail();
	m_UniformGrid[nGridEntry] = nHashEntry;

	m_HashEntries[nHashEntry].m_vPosition = vPosition;
	m_HashEntries[nHashEntry].m_vNormal = vNormal;
	m_HashEntries[nHashEntry].m_nDataStart = m_LuxelData.Count();
	m_HashEntries[nHashEntry].m_nDataLength = nDataLength;

	m_LuxelData.AddMultipleToTail( nDataLength, pLuxelData );
	m_HashEntries[nHashEntry].m_nNextEntryIndex = nOldEntry;
}

bool CLuxelHash::FindLuxel( const Vector &vPosition, const Vector &vNormal, const ColorRGBExp32 **ppLuxelData, int *pDataLength ) const
{
	IntVector3D vIntegerPosition( vPosition, LUXEL_WORLD_SPACE_EPSILON );
	int nGridEntry = GetGridEntry( vIntegerPosition );

	// For each entry, find the closest match
	int nHashEntry = m_UniformGrid[nGridEntry];
	while ( nHashEntry != -1 )
	{
		const LuxelHashEntry_t *pLuxelEntry = &m_HashEntries[nHashEntry];
		if ( VectorsAreEqual( pLuxelEntry->m_vPosition, vPosition, LUXEL_WORLD_SPACE_EPSILON ) && pLuxelEntry->m_vNormal.Dot( vNormal ) > LUXEL_NORMAL_MINIMUM_DOT_PRODUCT )
		{
			*ppLuxelData = &m_LuxelData[pLuxelEntry->m_nDataStart];
			*pDataLength = pLuxelEntry->m_nDataLength;
			return true;
		}
		nHashEntry = m_HashEntries[nHashEntry].m_nNextEntryIndex;
	}
	return false;
}

int CLuxelHash::GetGridEntry( const IntVector3D &vIntegerPosition ) const
{
	// 389 and 193 are prime numbers chosen so that want any reasonable hash bucket count (i.e. one that is not a multiple of 193 or 389)
	// will result in neighboring positions being hashed to different bucket indices.
	unsigned int nGridEntry = vIntegerPosition.z * 389 + vIntegerPosition.y * 193 + vIntegerPosition.x;
	return nGridEntry % m_UniformGrid.Count();
}

void CLuxelHash::CopyFaceLighting( CMemoryBSPFile *pTargetBSPFile, int nFace ) const
{
	dface_t *pFace = &pTargetBSPFile->m_FaceList[nFace];
	const texinfo_t *pTexInfo = &pTargetBSPFile->m_TexInfoList[pFace->texinfo];

	if ( pTexInfo->flags & SURF_NOLIGHT )
	{
		pFace->lightofs = -1;
		pFace->styles[0] = pFace->styles[1] = pFace->styles[2] = pFace->styles[3] = 255;
		return;
	}

	// @TODO: compute # of styles by reading from source file
	int nStyleCount = 1;

	pFace->lightofs = pTargetBSPFile->m_LightingData.Count() + nStyleCount * sizeof( ColorRGBExp32 );
	pFace->styles[0] = 0;
	pFace->styles[1] = pFace->styles[2] = pFace->styles[3] = 255;

	pTargetBSPFile->m_LightingData.AddMultipleToTail( sizeof( ColorRGBExp32 ) * nStyleCount );

	int nSMax = pFace->m_LightmapTextureSizeInLuxels[0] + 1;
	int nTMax = pFace->m_LightmapTextureSizeInLuxels[1] + 1;

	Vector v0, vFaceNormal, vS, vT;
	ComputeFacePlane( pTargetBSPFile, nFace, &v0, &vFaceNormal );

	// Get the world space position of the s,t coordinate (0,0), on the same plane as the face
	Vector vWorldSpaceTextureOrigin;
	CalculateLuxelToWorldTransform( pTexInfo, vFaceNormal, vFaceNormal.Dot( v0 ), &vWorldSpaceTextureOrigin, &vS, &vT );

	bool bHasBumpLighting = ( pTexInfo->flags & SURF_BUMPLIGHT ) != 0;
	int nLuxelSize = bHasBumpLighting ? 4 * sizeof( ColorRGBExp32 ) : sizeof( ColorRGBExp32 );

	for ( int nStyle = 0; nStyle < nStyleCount; ++ nStyle )
	{
		int nStyleOffset = pFace->lightofs + nLuxelSize * nSMax * nTMax * nStyle;
		nStyleOffset; // silence compiler warnings in Release

		Vector vAverageColor = vec3_origin;

		for ( int t = 0; t < nTMax; ++ t )
		{
			for ( int s = 0; s < nSMax; ++ s )
			{
				Assert( pTargetBSPFile->m_LightingData.Count() == nStyleOffset + ( t * nSMax + s ) * nLuxelSize );

				Vector vWorldSpaceLuxel = vWorldSpaceTextureOrigin + ( float )( s + pFace->m_LightmapTextureMinsInLuxels[0] ) * vS + ( float )( t + pFace->m_LightmapTextureMinsInLuxels[1] ) * vT;

				const ColorRGBExp32 *pLuxelData;
				int nDataLength;

				ColorRGBExp32 tempLuxelData[4];

				if ( !FindLuxel( vWorldSpaceLuxel, vFaceNormal, &pLuxelData, &nDataLength ) )
				{
					memset( tempLuxelData, 0, sizeof( tempLuxelData ) );

					pTargetBSPFile->m_LightingData.AddMultipleToTail( nLuxelSize, ( byte * )tempLuxelData );
				}
				else
				{
					// @TODO: handle different # of styles, etc

					if ( nDataLength * sizeof( ColorRGBExp32 ) == ( size_t )nLuxelSize )
					{
						// Perfect match, no up/down sampling required
						pTargetBSPFile->m_LightingData.AddMultipleToTail( nLuxelSize, ( byte * )pLuxelData );
					}
					else if ( nDataLength * sizeof( ColorRGBExp32 ) > ( size_t )nLuxelSize )
					{
						// More data from source BSP file than we have room for
						// @TODO: set the SURF_BUMPLIGHT flag?
						Assert( nDataLength == 4 && nLuxelSize == sizeof( ColorRGBExp32 ) );
						pTargetBSPFile->m_LightingData.AddMultipleToTail( nLuxelSize, ( byte * )pLuxelData );
					}
					else if ( nDataLength * sizeof( ColorRGBExp32 ) < ( size_t )nLuxelSize )
					{
						// Less data (non-bumpmapped) in source BSP file; replicate channels to "upsample"
						Assert( nDataLength == 1 && nLuxelSize == 4 * sizeof( ColorRGBExp32 ) );
						pTargetBSPFile->m_LightingData.AddMultipleToTail( sizeof( ColorRGBExp32 ), ( byte * )pLuxelData );
						pTargetBSPFile->m_LightingData.AddMultipleToTail( sizeof( ColorRGBExp32 ), ( byte * )pLuxelData );
						pTargetBSPFile->m_LightingData.AddMultipleToTail( sizeof( ColorRGBExp32 ), ( byte * )pLuxelData );
						pTargetBSPFile->m_LightingData.AddMultipleToTail( sizeof( ColorRGBExp32 ), ( byte * )pLuxelData );
					}

					Vector vColor;
					ColorRGBExp32ToVector( pLuxelData[0], vColor );
					vAverageColor += vColor;
				}
			}
		}

		// Fill in the average color
		vAverageColor /= ( float )( nSMax * nTMax );
		int nAverageColorOffset = pFace->lightofs - ( nStyle + 1 ) * sizeof( ColorRGBExp32 );
		ColorRGBExp32 averageColor;
		VectorToColorRGBExp32( vAverageColor, averageColor );
		*( ColorRGBExp32 * )( pTargetBSPFile->m_LightingData.Base() + nAverageColorOffset ) = averageColor;
	}
}

void CLuxelHash::CopyWorldLights( CMemoryBSPFile *pTargetBSPFile ) const
{
	pTargetBSPFile->m_WorldLightsLDR.RemoveAll();
	pTargetBSPFile->m_WorldLightsHDR.RemoveAll();

	pTargetBSPFile->m_WorldLightsLDR.AddMultipleToTail( m_WorldLightsLDR.Count(), m_WorldLightsLDR.Base() );
	pTargetBSPFile->m_WorldLightsHDR.AddMultipleToTail( m_WorldLightsHDR.Count(), m_WorldLightsHDR.Base() );

	for ( int nWorldLight = 0; nWorldLight < pTargetBSPFile->m_WorldLightsLDR.Count(); ++ nWorldLight )
	{
		int nLeafIndex = pTargetBSPFile->GetLeafIndexFromPoint( pTargetBSPFile->m_ModelList[0].headnode, pTargetBSPFile->m_WorldLightsLDR[nWorldLight].origin );
		pTargetBSPFile->m_WorldLightsLDR[nWorldLight].cluster = pTargetBSPFile->m_LeafList[nLeafIndex].cluster;
	}

	for ( int nWorldLight = 0; nWorldLight < pTargetBSPFile->m_WorldLightsHDR.Count(); ++ nWorldLight )
	{
		int nLeafIndex = pTargetBSPFile->GetLeafIndexFromPoint( pTargetBSPFile->m_ModelList[0].headnode, pTargetBSPFile->m_WorldLightsHDR[nWorldLight].origin );
		pTargetBSPFile->m_WorldLightsHDR[nWorldLight].cluster = pTargetBSPFile->m_LeafList[nLeafIndex].cluster;
	}
}

static void ComputeFacePlane( const CMemoryBSPFile *pBSPFile, int nFace, Vector *p0, Vector *pNormal )
{
	Vector v0;
	if ( !pBSPFile->TryGetFaceVertex( nFace, 0, &v0 ) )
	{
		Log_Error( LOG_VBSP2, "Unable to get position of vertex 0 on source face %d.\n", nFace );
		*p0 = vec3_invalid;
		*pNormal = vec3_invalid;
	}
	else
	{
		*p0 = v0;
		int nPlaneIndex = pBSPFile->m_FaceList[nFace].planenum;
		if ( nPlaneIndex < 0 || nPlaneIndex >= pBSPFile->m_Planes.Count() )
		{
			Log_Error( LOG_VBSP2, "Unable to get normal of face %d.\n", nFace );
			*pNormal = vec3_invalid;
		}
		else
		{
			*pNormal = pBSPFile->m_Planes[nPlaneIndex].normal;
		}
	}
}

static void CalculateLuxelToWorldTransform( const texinfo_t *pTexInfo, const Vector &vFaceNormal, float flFaceDistance, Vector *pLuxelOrigin, Vector *pS, Vector *pT )
{
	Vector vLuxelSpaceCross;

	vLuxelSpaceCross[0] = 
		pTexInfo->lightmapVecsLuxelsPerWorldUnits[1][1] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[0][2] - 
		pTexInfo->lightmapVecsLuxelsPerWorldUnits[1][2] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[0][1];
	vLuxelSpaceCross[1] = 
		pTexInfo->lightmapVecsLuxelsPerWorldUnits[1][2] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[0][0] - 
		pTexInfo->lightmapVecsLuxelsPerWorldUnits[1][0] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[0][2];
	vLuxelSpaceCross[2] = 
		pTexInfo->lightmapVecsLuxelsPerWorldUnits[1][0] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[0][1] - 
		pTexInfo->lightmapVecsLuxelsPerWorldUnits[1][1] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[0][0];

	float flDeterminant = -DotProduct( vFaceNormal, vLuxelSpaceCross );

	if ( fabs( flDeterminant ) < 1e-6 )
	{
		Log_Warning( LOG_VBSP2, "Warning - UV vectors are parallel to face normal, bad lighting will be produced.\n" );
		( *pLuxelOrigin ) = vec3_origin;
	}
	else
	{
		// invert the matrix
		( *pS )[0]	= (vFaceNormal[2] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[1][1] - vFaceNormal[1] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[1][2]) / flDeterminant;
		( *pT )[0]	= (vFaceNormal[1] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[0][2] - vFaceNormal[2] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[0][1]) / flDeterminant;
		( *pLuxelOrigin )[0]			= -(flFaceDistance * vLuxelSpaceCross[0]) / flDeterminant;
		( *pS )[1]  = (vFaceNormal[0] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[1][2] - vFaceNormal[2] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[1][0]) / flDeterminant; 
		( *pT )[1]  = (vFaceNormal[2] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[0][0] - vFaceNormal[0] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[0][2]) / flDeterminant; 
		( *pLuxelOrigin )[1]			= -(flFaceDistance * vLuxelSpaceCross[1]) / flDeterminant;
		( *pS )[2]  = (vFaceNormal[1] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[1][0] - vFaceNormal[0] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[1][1]) / flDeterminant; 
		( *pT )[2]  = (vFaceNormal[0] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[0][1] - vFaceNormal[1] * pTexInfo->lightmapVecsLuxelsPerWorldUnits[0][0]) / flDeterminant; 
		( *pLuxelOrigin )[2]			= -(flFaceDistance * vLuxelSpaceCross[2]) / flDeterminant;

		// adjust for luxel offset
		VectorMA( ( *pLuxelOrigin ), -pTexInfo->lightmapVecsLuxelsPerWorldUnits[0][3], ( *pS ), ( *pLuxelOrigin ) );
		VectorMA( ( *pLuxelOrigin ), -pTexInfo->lightmapVecsLuxelsPerWorldUnits[1][3], ( *pT ), ( *pLuxelOrigin ) );

		Assert( fabsf( DOT_PRODUCT( *pLuxelOrigin, pTexInfo->lightmapVecsLuxelsPerWorldUnits[0] ) + pTexInfo->lightmapVecsLuxelsPerWorldUnits[0][3] ) < LUXEL_WORLD_SPACE_EPSILON );
		Assert( fabsf( DOT_PRODUCT( *pLuxelOrigin, pTexInfo->lightmapVecsLuxelsPerWorldUnits[1] ) + pTexInfo->lightmapVecsLuxelsPerWorldUnits[1][3] ) < LUXEL_WORLD_SPACE_EPSILON );
	}
}
