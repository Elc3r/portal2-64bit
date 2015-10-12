//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Extra functionality on top of CGCClientSharedObjectCache for GCClients
//
//=============================================================================

#include "stdafx.h"
#include <time.h>
#include "gcsdk/gcclient_sharedobjectcache.h"
#include "gcsdk_gcmessages.pb.h"

namespace GCSDK
{

//----------------------------------------------------------------------------
// Purpose: constructor
//----------------------------------------------------------------------------
CGCClientSharedObjectContext::CGCClientSharedObjectContext( const CSteamID & steamIDOwner )
	: m_steamIDOwner( steamIDOwner )
{

}


//----------------------------------------------------------------------------
// Purpose: Adds a new Listener to the cache. All objects in the cache will
//			be sent as create messages to the new Listener
//----------------------------------------------------------------------------
bool CGCClientSharedObjectContext::BAddListener( ISharedObjectListener *pListener )
{
	if( m_vecListeners.HasElement( pListener ) )
		return false;

	m_vecListeners.AddToTail( pListener );
	return true;
}


//----------------------------------------------------------------------------
// Purpose: Removes a Listener from the cache. All objects in the cache
//			will have destroy messages sent for them to the new Listener.
//----------------------------------------------------------------------------
bool CGCClientSharedObjectContext::BRemoveListener( ISharedObjectListener *pListener )
{
	return m_vecListeners.FindAndRemove( pListener );
}


//----------------------------------------------------------------------------
// Purpose: Send created/updated/destroyed calls on to all the listeners in the
//			context
//----------------------------------------------------------------------------
void CGCClientSharedObjectContext::SOCreated( const CSharedObject *pObject ) const
{
	FOR_EACH_VEC( m_vecListeners, nListener )
	{
		m_vecListeners[nListener]->SOCreated( m_steamIDOwner, pObject );
	}
}

void CGCClientSharedObjectContext::SOUpdated( const CSharedObject *pObject ) const
{
	FOR_EACH_VEC( m_vecListeners, nListener )
	{
		m_vecListeners[nListener]->SOUpdated( m_steamIDOwner, pObject );
	}
}

void CGCClientSharedObjectContext::SODestroyed( const CSharedObject *pObject ) const
{
	FOR_EACH_VEC( m_vecListeners, nListener )
	{
		m_vecListeners[nListener]->SODestroyed( m_steamIDOwner, pObject );
	}
}

void CGCClientSharedObjectContext::SOCacheSubscribed( const CSteamID & steamIDOwner ) const
{
	FOR_EACH_VEC( m_vecListeners, nListener )
	{
		m_vecListeners[nListener]->SOCacheSubscribed( steamIDOwner );
	}
}

void CGCClientSharedObjectContext::SOCacheUnsubscribed( const CSteamID & steamIDOwner ) const
{
	FOR_EACH_VEC( m_vecListeners, nListener )
	{
		m_vecListeners[nListener]->SOCacheUnsubscribed( steamIDOwner );
	}
}


//----------------------------------------------------------------------------
// Purpose: Constructor
//----------------------------------------------------------------------------
CGCClientSharedObjectTypeCache::CGCClientSharedObjectTypeCache( int nTypeID, const CGCClientSharedObjectContext & context )
	: m_context( context ), CSharedObjectTypeCache( nTypeID )
{

}


//----------------------------------------------------------------------------
// Purpose: Destructor
//----------------------------------------------------------------------------
CGCClientSharedObjectTypeCache::~CGCClientSharedObjectTypeCache()
{
}


//----------------------------------------------------------------------------
// Purpose: Parses a cache subscribed message.
//----------------------------------------------------------------------------
bool CGCClientSharedObjectTypeCache::BParseCacheSubscribedMsg( const CMsgSOCacheSubscribed_SubscribedType & msg )
{
	CSharedObjectVec vecUntouchedObjects;
	for ( uint32 i = 0; i < GetCount(); i++ )
	{
		vecUntouchedObjects.AddToTail( GetObject( i ) );
	}

	for( uint16 usObject = 0; usObject < msg.object_data_size(); usObject++ )
	{
		CSharedObject *pUpdatedObject = NULL;
		if( !BCreateFromMsg( msg.object_data( usObject ).data(), msg.object_data( usObject ).size(), &pUpdatedObject ) )
			return false;

		// if an object was updated, remove it from the untouched list
		if ( pUpdatedObject )
		{
			int index = vecUntouchedObjects.Find( pUpdatedObject );
			if ( index != vecUntouchedObjects.InvalidIndex() )
			{
				vecUntouchedObjects[index] = NULL;
			}
		}
	}

	// all objects that weren't in the SubscribedMsg should be destroyed
	for ( int i = 0; i < vecUntouchedObjects.Count(); i++ )
	{
		if ( vecUntouchedObjects[i] == NULL )
			continue;

		CSharedObject *pObject = RemoveObject( *vecUntouchedObjects[i] );
		if( pObject )
		{
			delete pObject;
		}
	}

	return true;
}


//----------------------------------------------------------------------------
// Purpose: Processes a received create message for an object of this type on
//			the client/gameserver
//----------------------------------------------------------------------------
bool CGCClientSharedObjectTypeCache::BCreateFromMsg( const void *pvData, uint32 unSize, CSharedObject **ppUpdatedObject )
{
	CUtlBuffer bufCreate( pvData, unSize, CUtlBuffer::READ_ONLY );
	CSharedObject *pNewObj = CSharedObject::Create( GetTypeID() );
	Assert( pNewObj );
	if( !pNewObj )
	{
		EmitError( SPEW_SHAREDOBJ, "Unable to create object of type %d\n", GetTypeID() );
		return false;
	}

	if( pNewObj->BParseCreateFromMessage( bufCreate ) )
	{
		CSharedObject *pObj = FindSharedObject( *pNewObj );
		if( pObj )
		{
			pObj->Copy( *pNewObj );
			delete pNewObj;
			if ( ppUpdatedObject )
			{
				*ppUpdatedObject = pObj;
			}
		}
		else
		{
			AddObject( pNewObj );
			m_context.SOCreated( pNewObj );
		}
		return true;
	}
	else
	{
		delete pNewObj;
		return false;
	}
}


//----------------------------------------------------------------------------
// Purpose: Processes a received destroy message for an object of this type on
//			the client/gameserver
//----------------------------------------------------------------------------
bool CGCClientSharedObjectTypeCache::BDestroyFromMsg( const void *pvData, uint32 unSize )
{
	CUtlBuffer bufDestroy( pvData, unSize, CUtlBuffer::READ_ONLY );
	CSharedObject *pIndexObj = CSharedObject::Create( GetTypeID() );
	if( !pIndexObj->BParseCreateFromMessage( bufDestroy ) )
	{
		delete pIndexObj;
		return false;
	}

	CSharedObject *pObject = RemoveObject( *pIndexObj );
	if( pObject )
	{
		m_context.SODestroyed( pObject );
		delete pObject;
	}

	delete pIndexObj;
	return true;
}


//----------------------------------------------------------------------------
// Purpose: Processes a received destroy message for an object of this type on
//			the client/gameserver
//----------------------------------------------------------------------------
bool CGCClientSharedObjectTypeCache::BUpdateFromMsg( const void *pvData, uint32 unSize )
{
	CUtlBuffer bufUpdate( pvData, unSize, CUtlBuffer::READ_ONLY );
	CSharedObject *pIndexObj = CSharedObject::Create( GetTypeID() );
	AssertMsg1( pIndexObj, "Unable to create index object of type %d", GetTypeID() );
	if( !pIndexObj )
		return false;
	if( !pIndexObj->BParseCreateFromMessage( bufUpdate ) )
	{
		delete pIndexObj;
		return false;
	}

	CSharedObject *pObj = FindSharedObject( *pIndexObj );
	bool bRet = false;
	if( pObj )
	{
		bufUpdate.SeekGet( CUtlBuffer::SEEK_HEAD, 0 );

		bRet = pObj->BUpdateFromNetwork( *pIndexObj, bufUpdate );
		m_context.SOUpdated( pObj );
	}

	delete pIndexObj;
	return bRet;
}


//----------------------------------------------------------------------------
// Purpose: Constructor
//----------------------------------------------------------------------------
CGCClientSharedObjectCache::CGCClientSharedObjectCache( const CSteamID & steamIDOwner ) 
	: m_context( steamIDOwner ),
	m_bInitialized( false )
{

}


//----------------------------------------------------------------------------
// Purpose: Destructor
//----------------------------------------------------------------------------
CGCClientSharedObjectCache::~CGCClientSharedObjectCache()
{
}


//----------------------------------------------------------------------------
// Purpose: Process an incoming create message on a client/gameserver.
//----------------------------------------------------------------------------
bool CGCClientSharedObjectCache::BParseCacheSubscribedMsg( const CMsgSOCacheSubscribed & msg )
{
	CUtlVector<int> vecUntouchedTypes;
	for ( int i = FirstTypeCacheIndex(); i != InvalidTypeCacheIndex(); i = NextTypeCacheIndex( i ) )
	{
		CSharedObjectTypeCache *pTypeCache = GetTypeCacheByIndex( i );
		if ( pTypeCache )
		{
			vecUntouchedTypes.AddToTail( pTypeCache->GetTypeID() );
		}
	}

	for( uint16 usObject = 0; usObject < msg.objects_size(); usObject++ )
	{
		const CMsgSOCacheSubscribed_SubscribedType & msgType = msg.objects( usObject );

		CGCClientSharedObjectTypeCache *pTypeCache = GetTypeCache( msgType.type_id(), true );
		if ( pTypeCache )
		{
			int index = vecUntouchedTypes.Find( pTypeCache->GetTypeID() );
			if ( index != vecUntouchedTypes.InvalidIndex() )
			{
				vecUntouchedTypes[index] = -1;
			}
		}
		Assert( pTypeCache );
		if( !pTypeCache || !pTypeCache->BParseCacheSubscribedMsg( msgType ) )
			return false;
	}

	// any type caches that weren't in the SubscribedMsg should be cleared
	for ( int i = FirstTypeCacheIndex(); i != InvalidTypeCacheIndex(); i = NextTypeCacheIndex( i ) )
	{
		CSharedObjectTypeCache *pTypeCache = GetTypeCacheByIndex( i );
		if ( vecUntouchedTypes.Find( pTypeCache->GetTypeID() ) != vecUntouchedTypes.InvalidIndex() )
		{
			pTypeCache->DestroyAllObjects();
		}
	}

	// remember that the cache has been initialized by the server.
	m_bInitialized = true;
	m_context.SOCacheSubscribed( GetOwner() );

	SetVersion( msg.version() );

	return true;
}


//----------------------------------------------------------------------------
// Purpose: Process an incoming create message on a client/gameserver.
//----------------------------------------------------------------------------
void CGCClientSharedObjectCache::NotifyUnsubscribe()
{
	m_context.SOCacheUnsubscribed( GetOwner() );
}


//----------------------------------------------------------------------------
// Purpose: Process an incoming create message on a client/gameserver.
//----------------------------------------------------------------------------
bool CGCClientSharedObjectCache::BCreateFromMsg( int nTypeID, const void *pvData, uint32 unSize )
{
	CGCClientSharedObjectTypeCache *pTypeCache = GetTypeCache( nTypeID, true );
	return pTypeCache->BCreateFromMsg( pvData, unSize );
}


//----------------------------------------------------------------------------
// Purpose: Processes an incoming destroy message on a client/gameserver.
//----------------------------------------------------------------------------
bool CGCClientSharedObjectCache::BDestroyFromMsg( int nTypeID, const void *pvData, uint32 unSize )
{
	CGCClientSharedObjectTypeCache *pTypeCache = GetTypeCache( nTypeID );
	if( pTypeCache )
	{
		return pTypeCache->BDestroyFromMsg( pvData, unSize );
	}
	else
	{
		return false;
	}	
}

//----------------------------------------------------------------------------
// Purpose: Processes an incoming update message on a client/gameserver.
//----------------------------------------------------------------------------
bool CGCClientSharedObjectCache::BUpdateFromMsg( int nTypeID, const void *pvData, uint32 unSize )
{
	CGCClientSharedObjectTypeCache *pTypeCache = GetTypeCache( nTypeID );
	if( pTypeCache )
	{
		return pTypeCache->BUpdateFromMsg( pvData, unSize );
	}
	else
	{
		return false;
	}	
}

// DEBUG!!!
#ifdef _WIN32
#include <typeinfo.h>
#endif
//----------------------------------------------------------------------------
// Purpose: Adds a listener object to be notified of object changes in this 
//			cache. The shared object cache does not own this object and will
//			not free it.
//----------------------------------------------------------------------------
void CGCClientSharedObjectCache::AddListener( ISharedObjectListener *pListener )
{
	Assert( pListener );
	m_context.BAddListener( pListener );

// DEBUG!!!
#if defined( _WIN32 ) && defined( _DEBUG )
	Msg( "(%d):Added listener %s\n", GetOwner().GetAccountID(), typeid( *pListener ).name()  );
#endif

	// If we're already initialized, we immediately tell the listener that it's subscribed
	if( BIsInitialized() )
	{
		pListener->SOCacheSubscribed( GetOwner() );
	}
}


//----------------------------------------------------------------------------
// Purpose: Removes a listener object from the list to be notified of changes
//			to this object cache.
//----------------------------------------------------------------------------
void CGCClientSharedObjectCache::RemoveListener( ISharedObjectListener *pListener )
{
	Assert( pListener );
	m_context.BRemoveListener( pListener );

// DEBUG!!!
#if defined( _WIN32 ) && defined( _DEBUG )
	Msg( "(%d):Remove listener %s\n", GetOwner().GetAccountID(), typeid( *pListener ).name()  );
#endif

	if( BIsInitialized() )
	{
		pListener->SOCacheUnsubscribed( GetOwner() );
	}
}

}  // namespace GCSDK
