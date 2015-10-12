//============ Copyright (c) Valve Corporation, All rights reserved. ============
//
// Utility functions for building physics data for BSP files.
//
//===============================================================================

#ifndef PHYSICSBUILD_H
#define PHYSICSBUILD_H

#if defined( COMPILER_MSVC )
#pragma once
#endif

#include "disp_tesselate.h"
#include "vphysics/virtualmesh.h"
#include "physdll.h"
#include "bitvec.h"
#include "utlvector.h"
#include "bspfile.h"

#include "simplemapfile.h"

class CSimpleMapFile;
class CCoreDispInfo;

//-----------------------------------------------------------------------------
// This functions loads the surface properties database into the 
// physics DLL.  
// Copied & partially cleaned up from textures.cpp.
//-----------------------------------------------------------------------------
void LoadSurfaceProperties( IBaseFileSystem *pFileSystem, IPhysicsSurfaceProps *pPhysicsProperties, const CSimpleMapFile *pMapFile, int *pSurfacePropertyList );

//-----------------------------------------------------------------------------
// Class to build CPhysConvex objects out of brushes.
// Copied & cleaned up from ivp.cpp, based on CPlaneList.
//-----------------------------------------------------------------------------
class CPhysConvexBuilder
{
public:
	CPhysConvexBuilder( 
		float flShrink, 
		MapBrushContentsFlags_t contentsMask, 
		const CSimpleMapFile *pMapFile, 
		IPhysicsCollision *pPhysicsCollision );

	int GetPhysConvexCount() const { return m_Convexes.Count(); }
	CPhysConvex **GetPhysConvexes() { return m_Convexes.Base(); }

	void BuildConvexes( 
		int nNodeIndex,
		const CUtlVector< dnode_t > &nodeList, 
		const CUtlVector< dleaf_t > &leafList, 
		const CUtlVector< uint16 > &leafBrushList );

	int FindFirstReferencedBrush() const;
	float GetTotalVolume() const { return m_flTotalVolume; }

private:
	void VisitLeaves( 
		int nNodeIndex,
		const CUtlVector< dnode_t > &nodeList, 
		const CUtlVector< dleaf_t > &leafList, 
		const CUtlVector< uint16 > &leafBrushList );
	void AddBrushes();
	CPhysConvex *BuildConvexForBrush( int brushnumber );

	CUtlVector< CPhysConvex * > m_Convexes;
	MapBrushContentsFlags_t m_ContentsMask;
	float m_flShrink;
	float m_flTotalVolume;
	CBitVec< MAX_MAP_BRUSHES > m_IsBrushReferenced;	
	const CSimpleMapFile *pMapFile;
	IPhysicsCollision *m_pPhysicsCollision;
};

//-----------------------------------------------------------------------------
// Writes key/value pairs to a memory buffer.
// Copied & cleaned up from ivp.cpp.
//-----------------------------------------------------------------------------
class CTextBuffer
{
public:
	CTextBuffer() { }
	~CTextBuffer() { }

	int GetSize() { return m_Buffer.Count(); }
	char *GetData() { return m_Buffer.Base(); }

	void WriteText( const char *pText );
	void WriteIntKey( const char *pKeyName, int nOutputData );
	void WriteStringKey( const char *pKeyName, const char *pOutputData );
	void WriteFloatKey( const char *pKeyName, float flOutputData );

	void CopyStringQuotes( const char *pString );
	void Terminate();

private:
	void CopyData( const char *pData, int nLength );

	CUtlVector< char > m_Buffer;
};

//-----------------------------------------------------------------------------
// Base class to represent a physics collision object.
// Copied & cleaned up from ivp.cpp.
//-----------------------------------------------------------------------------
class CPhysCollisionEntry
{
public:
	CPhysCollisionEntry( CPhysCollide *pCollide );
	virtual ~CPhysCollisionEntry() { Assert( m_pCollide == NULL ); }

	void Cleanup( IPhysicsCollision *pPhysicsCollision );
	virtual void WriteToTextBuffer( CTextBuffer *pTextBuffer, int collideIndex ) = 0;

	unsigned int GetCollisionBinarySize( IPhysicsCollision *pPhysicsCollision );
	unsigned int WriteCollisionBinary( IPhysicsCollision *pPhysicsCollision, byte *pDest );

protected:
	CPhysCollide *m_pCollide;
};

//-----------------------------------------------------------------------------
// Class used to build world physics collide objects.
// Copied & cleaned up from ivp.cpp.
//-----------------------------------------------------------------------------
class CPhysCollisionEntryStaticSolid : public CPhysCollisionEntry
{
public:
	CPhysCollisionEntryStaticSolid( CPhysCollide *pCollide, MapBrushContentsFlags_t contentsMask );
	virtual ~CPhysCollisionEntryStaticSolid() { }

	virtual void WriteToTextBuffer( CTextBuffer *pTextBuffer, int nCollideIndex );

private:
	MapBrushContentsFlags_t m_ContentsMask;
};

//-----------------------------------------------------------------------------
// Class used to build entity physics collide objects.
// Copied & cleaned up from ivp.cpp.
//-----------------------------------------------------------------------------
class CPhysCollisionEntrySolid : public CPhysCollisionEntry
{
public:
	CPhysCollisionEntrySolid( CPhysCollide *pCollide, const char *pMaterialName, float flMass, float flVolume );
	virtual ~CPhysCollisionEntrySolid() { }

	virtual void WriteToTextBuffer( CTextBuffer *pTextBuffer, int collideIndex );

private:
	const char *m_pMaterialName;
	float m_flMass;
	float m_flVolume;
};

//-----------------------------------------------------------------------------
// Class used to tesselate displacements into triangles.
// Copied & renamed up from disp_ivp.h.
//-----------------------------------------------------------------------------
class CSimpleBSPTessellateHelper : public CBaseTesselateHelper
{
public:
	void EndTriangle()
	{
		m_pIndices->AddToTail( m_TempIndices[0] );
		m_pIndices->AddToTail( m_TempIndices[1] );
		m_pIndices->AddToTail( m_TempIndices[2] );
	}

	DispNodeInfo_t& GetNodeInfo( int iNodeBit )
	{
		// We don't care about these. Give it back something to play with.
		static DispNodeInfo_t dummy;
		return dummy;
	}

	// I assume the extra layer of indirection is because the tessellation code might pass this class around by-value?
	CUtlVector< unsigned short > *m_pIndices;
};

//-----------------------------------------------------------------------------
// Class used to build physics collide virtual mesh objects from displacements.
// Copied & renamed up from disp_ivp.cpp.
//-----------------------------------------------------------------------------
class CSimpleBSPDisplacementMeshEvent : public IVirtualMeshEvent
{
public:
	CSimpleBSPDisplacementMeshEvent( unsigned short *pIndices, int nIndexCount, CCoreDispInfo *pDispInfo );

	virtual void GetVirtualMesh( void *pUserData, virtualmeshlist_t *pList );
	virtual void GetWorldspaceBounds( void *pUserData, Vector *pMins, Vector *pMaxs );
	virtual void GetTrianglesInSphere( void *pUserData, const Vector &vCenter, float flRadius, virtualmeshtrianglelist_t *pList );

	CUtlVector< Vector > m_Vertices;
	unsigned short *m_pIndices;
	int m_nIndexCount;
};

#endif // PHYSICSBUILD_H