//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: A cache of a bunch of CSharedObjects
//
//=============================================================================

#include "stdafx.h"
#include <time.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace GCSDK
{


//----------------------------------------------------------------------------
// Purpose: Constructor
//----------------------------------------------------------------------------
CSharedObjectTypeCache::CSharedObjectTypeCache( int nTypeID )
: m_nTypeID( nTypeID )
{

}


//----------------------------------------------------------------------------
// Purpose: Destructor
//----------------------------------------------------------------------------
CSharedObjectTypeCache::~CSharedObjectTypeCache()
{
	for ( int i = 0; i < m_vecObjects.Count(); i++ )
	{
		// NULL the entry so that this SO isn't found during
		// cleanup assertion checking.
		CSharedObject *pObj = m_vecObjects[ i ];
		m_vecObjects[ i ] = NULL;

#ifdef GC
		if ( pObj->BShouldDeleteByCache() )
#endif
			delete pObj;
	}
	m_vecObjects.Purge();
}


//----------------------------------------------------------------------------
// Purpose: Adds a shared object of the appropriate type to this type cache.
//----------------------------------------------------------------------------
bool CSharedObjectTypeCache::AddObject( CSharedObject *pObject )
{
	Assert( m_nTypeID == pObject->GetTypeID() );
	if( !m_vecObjects.HasElement( pObject ) )
	{
		m_vecObjects.AddToTail( pObject );
		return true;
	}
	return false;
}


//----------------------------------------------------------------------------
// Purpose: Destroys the object matching the one passed in. This could be the
//			same one or simply one with matching index fields.
//----------------------------------------------------------------------------
CSharedObject *CSharedObjectTypeCache::RemoveObject( const CSharedObject & soIndex )
{
	int nIndex = FindSharedObjectIndex( soIndex );
	if( m_vecObjects.IsValidIndex( nIndex ) )
	{
		CSharedObject *pObj = m_vecObjects[nIndex];
		m_vecObjects.Remove( nIndex );
		return pObj;
	}
	else
	{
		return NULL;
	}
}

//----------------------------------------------------------------------------
// Purpose: Empties the object lists and deletes all elements
//----------------------------------------------------------------------------
void CSharedObjectTypeCache::DestroyAllObjects()
{
	for ( int i = 0; i < m_vecObjects.Count(); i++ )
	{
#ifdef GC
		if ( m_vecObjects[i]->BShouldDeleteByCache() )
#endif
			delete m_vecObjects[i];
	}
	m_vecObjects.Purge();
}


//----------------------------------------------------------------------------
// Purpose: Empties the object lists but doesn't delete any of the objects
//----------------------------------------------------------------------------
void CSharedObjectTypeCache::RemoveAllObjectsWithoutDeleting()
{
	m_vecObjects.RemoveAll();
}


//----------------------------------------------------------------------------
// Purpose: Makes sure there's room in the object vector for the suggested
//			number of items
//----------------------------------------------------------------------------
void CSharedObjectTypeCache::EnsureCapacity( uint32 nItems )
{
	m_vecObjects.EnsureCapacity( nItems );
}


//----------------------------------------------------------------------------
// Purpose: Searches the object list for an object that matches the provided
//			object on its index fields.
//----------------------------------------------------------------------------
CSharedObject *CSharedObjectTypeCache::FindSharedObject( const CSharedObject & soIndex )
{
	int nIndex = FindSharedObjectIndex( soIndex );
	if( m_vecObjects.IsValidIndex( nIndex ) )
		return m_vecObjects[nIndex];
	else
		return NULL;
}


//----------------------------------------------------------------------------
// Purpose: Searches the object list for an object that matches the provided
//			object on its index fields.
//----------------------------------------------------------------------------
int CSharedObjectTypeCache::FindSharedObjectIndex( const CSharedObject & soIndex ) const
{
	FOR_EACH_VEC( m_vecObjects, nObj )
	{
		if( m_vecObjects[nObj]->BIsKeyEqual( soIndex ) )
			return nObj;
	}

	return -1;
}


//----------------------------------------------------------------------------
// Purpose: Dumps all the objects in the type cache
//----------------------------------------------------------------------------
void CSharedObjectTypeCache::Dump() const
{
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tTypeCache for %d (%d objects):\n", GetTypeID(), m_vecObjects.Count() );
	FOR_EACH_VEC( m_vecObjects, nObj )
	{
		m_vecObjects[nObj]->Dump();
	}
}


//----------------------------------------------------------------------------
// Purpose: Claims all the memory for the cache and its objects
//----------------------------------------------------------------------------
#ifdef DBGFLAG_VALIDATE
void CSharedObjectTypeCache::Validate( CValidator &validator, const char *pchName )
{
	VALIDATE_SCOPE();
	ValidateObj( m_vecObjects );

	FOR_EACH_VEC( m_vecObjects, nIndex )
	{
		m_vecObjects[nIndex]->Validate( validator, "m_vecObjects[n]" );
	}
}
#endif


//----------------------------------------------------------------------------
// Purpose: Constructor
//----------------------------------------------------------------------------
CSharedObjectCache::CSharedObjectCache( ) 
: m_mapObjects( DefLessFunc(int) )
, m_ulVersion( 0 )
{

}


//----------------------------------------------------------------------------
// Purpose: Destructor
//----------------------------------------------------------------------------
CSharedObjectCache::~CSharedObjectCache()
{
	FOR_EACH_MAP( m_mapObjects, nTypeIndex )
	{
		delete m_mapObjects[nTypeIndex];
	}
	m_mapObjects.Purge();
}


//----------------------------------------------------------------------------
// Purpose: Returns the type cache for the specified type ID, optionally 
//			creating it if requested.
//----------------------------------------------------------------------------
CSharedObjectTypeCache *CSharedObjectCache::GetBaseTypeCache( int nClassID, bool bCreateIfMissing )
{
	int nIndex = m_mapObjects.Find( nClassID );
	CSharedObjectTypeCache *pTypeCache = NULL;
	if( m_mapObjects.IsValidIndex( nIndex ) )
	{
		pTypeCache = m_mapObjects[nIndex];
	}
	else
	{
		if( bCreateIfMissing )
		{
			
			pTypeCache = CreateTypeCache( nClassID );
			m_mapObjects.Insert( nClassID, pTypeCache );
		}
	}

	return pTypeCache;
}


//----------------------------------------------------------------------------
// Purpose: Adds a shared object to the cache.
//----------------------------------------------------------------------------
void CSharedObjectCache::AddObject( CSharedObject *pSharedObject )
{
	CSharedObjectTypeCache *pTypeCache = GetBaseTypeCache( pSharedObject->GetTypeID(), true );
	pTypeCache->AddObject( pSharedObject );
	MarkDirty();
}


//----------------------------------------------------------------------------
// Purpose: Removes the object matching the one passed in from this cache, 
//          without destroying the actual object.
//----------------------------------------------------------------------------
CSharedObject *CSharedObjectCache::RemoveObject( const CSharedObject & soIndex )
{
	CSharedObjectTypeCache *pTypeCache = GetBaseTypeCache( soIndex.GetTypeID() );
	if( !pTypeCache )
		return NULL;

	MarkDirty();

	return pTypeCache->RemoveObject( soIndex );
}


//----------------------------------------------------------------------------
// Purpose: Empties the object lists but doesn't delete any of the objects
//----------------------------------------------------------------------------
void CSharedObjectCache::RemoveAllObjectsWithoutDeleting()
{
	FOR_EACH_MAP_FAST( m_mapObjects, nType )
	{
		m_mapObjects[nType]->RemoveAllObjectsWithoutDeleting();
	}
	MarkDirty();
}


//----------------------------------------------------------------------------
// Purpose: Searches the object list for an object that matches the provided
//			object on its index fields.
//----------------------------------------------------------------------------
CSharedObject *CSharedObjectCache::FindSharedObject( const CSharedObject & soIndex )
{
	CSharedObjectTypeCache *pTypeCache = GetBaseTypeCache( soIndex.GetTypeID() );
	if( pTypeCache )
		return pTypeCache->FindSharedObject( soIndex );
	else
		return NULL;
}

//----------------------------------------------------------------------------
// Purpose: Dumps all the objects in the type cache
//----------------------------------------------------------------------------
void CSharedObjectCache::Dump() const
{
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "SharedObjectCache for %s (%d types):\n", GetOwner().Render(), m_mapObjects.Count() );
	FOR_EACH_MAP( m_mapObjects, nTypeIndex )
	{
		m_mapObjects[nTypeIndex]->Dump();
	}
}


//----------------------------------------------------------------------------
// Purpose: Claims all the memory for the cache
//----------------------------------------------------------------------------
#ifdef DBGFLAG_VALIDATE
void CSharedObjectCache::Validate( CValidator &validator, const char *pchName )
{
	VALIDATE_SCOPE();

	ValidateObj( m_mapObjects );
	FOR_EACH_MAP( m_mapObjects, nTypeIndex )
	{
		m_mapObjects[nTypeIndex]->Validate( validator, "m_mapObjects[n]" );
	}
}
#endif


}  // namespace GCSDK
