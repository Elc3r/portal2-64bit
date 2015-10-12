//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Extra GC-specific code on top of CGCSharedObjectCache
//
//=============================================================================

#include "stdafx.h"
#include <time.h>
#include "gcsdk_gcmessages.pb.h"

#ifdef new
#define newoverride new
#undef new
#endif

namespace GCSDK
{

//----------------------------------------------------------------------------
// Purpose: Container for the cached message, so we can track how many of these 
// things there are
//----------------------------------------------------------------------------
class CCachedSubscriptionMessage
{
	DECLARE_CLASS_MEMPOOL( CCachedSubscriptionMessage );
public:

	CCachedSubscriptionMessage()
		: message( k_ESOMsg_CacheSubscribed )
	{

	}

	~CCachedSubscriptionMessage()
	{

	}

	CProtoBufMsg<CMsgSOCacheSubscribed> message;

};
IMPLEMENT_CLASS_MEMPOOL( CCachedSubscriptionMessage, 10 * 1000, CUtlMemoryPool::GROW_SLOW );

};

#ifdef newoverride
#define new newoverride
#endif

#include "memdbgon.h" // needs to be the last include in the file

namespace GCSDK
{

//----------------------------------------------------------------------------
// Purpose: Default filter object  for subscriber messages whi
//----------------------------------------------------------------------------
class CDefaultSubscriberMessageFilter : public CISubscriberMessageFilter
{
public:
	CDefaultSubscriberMessageFilter()
	{

	}

	virtual bool BShouldSendAnyObjectsInCache( CGCSharedObjectTypeCache *pTypeCache, uint32 unFlags ) const
	{
		return ( CSharedObject::GetTypeFlags( pTypeCache->GetTypeID() ) & unFlags ) != 0;
	}

	virtual bool BShouldSendObject( CSharedObject *pSharedObject, uint32 unFlags ) const
	{
		return ( CSharedObject::GetTypeFlags( pSharedObject->GetTypeID() ) & unFlags ) != 0;
	}
};

//----------------------------------------------------------------------------
// Purpose: A map to keep count of cached objects
//----------------------------------------------------------------------------
CUtlMap<int, int> CGCSharedObjectTypeCache::sm_mapCachedObjectCounts( DefLessFunc( int ) ); 


//----------------------------------------------------------------------------
// Purpose: constructor
//----------------------------------------------------------------------------
CSharedObjectContext::CSharedObjectContext( const CSteamID & steamIDOwner )
	: m_steamIDOwner( steamIDOwner )
{

}


//----------------------------------------------------------------------------
// Purpose: Adds a new subscriber to the cache. All objects in the cache will
//			be sent as create messages to the new subscriber
//			Returns false if it simply incremented the refcount of the subscribers of this cache
//----------------------------------------------------------------------------
bool CSharedObjectContext::BAddSubscriber( const CSteamID & steamID )
{
	MEM_ALLOC_CREDIT_CLASS();
	int iIdx = m_vecSubscribers.Find( steamID );
	if ( iIdx != m_vecSubscribers.InvalidIndex() )
	{
		m_vecSubRefCount[iIdx]++;
		return false;
	}

	m_vecSubscribers.AddToTail( steamID );
	m_vecSubRefCount.AddToTail( 1 );
	return true;
}


//----------------------------------------------------------------------------
// Purpose: Removes a subscriber from the cache. All objects in the cache
//			will have destroy messages sent for them to the new subscriber.
//----------------------------------------------------------------------------
bool CSharedObjectContext::BRemoveSubscriber( const CSteamID & steamID )
{
	int iIdx = m_vecSubscribers.Find( steamID );
	if ( iIdx != m_vecSubscribers.InvalidIndex() )
	{
		m_vecSubRefCount[iIdx]--;

		if ( m_vecSubRefCount[iIdx] == 0 )
		{
			m_vecSubRefCount.Remove( iIdx );
			m_vecSubscribers.Remove( iIdx );
			return true;
		}
	}

	return false;
}


//----------------------------------------------------------------------------
// Purpose: Removes all subscribers from the context
//----------------------------------------------------------------------------
void CSharedObjectContext::RemoveAllSubscribers()
{
	m_vecSubscribers.RemoveAll();
	m_vecSubRefCount.RemoveAll();
}


//----------------------------------------------------------------------------
// Purpose: Returns how many objects of a given type are cached globally
//----------------------------------------------------------------------------
int CGCSharedObjectTypeCache::GetCachedObjectCount( int nTypeID )
{
	return UpdateCachedObjectCount( nTypeID, 0 );
}


//----------------------------------------------------------------------------
// Purpose: Updates the global count of cached objects for a type and returns
//	the updated count
//----------------------------------------------------------------------------
int CGCSharedObjectTypeCache::UpdateCachedObjectCount( int nTypeID, int nDelta )
{
	int nIndex = sm_mapCachedObjectCounts.Find( nTypeID );
	if ( sm_mapCachedObjectCounts.IsValidIndex( nIndex ) )
	{
		sm_mapCachedObjectCounts[nIndex] += nDelta;
		return sm_mapCachedObjectCounts[nIndex];
	}
	else
	{
		sm_mapCachedObjectCounts.Insert( nTypeID, nDelta );
		return nDelta;
	}
}


//----------------------------------------------------------------------------
// Purpose: Constructor
//----------------------------------------------------------------------------
CGCSharedObjectTypeCache::CGCSharedObjectTypeCache( int nTypeID, const CSharedObjectContext & context )
	: m_context( context ), CSharedObjectTypeCache( nTypeID )
{

}


//----------------------------------------------------------------------------
// Purpose: Destructor
//----------------------------------------------------------------------------
CGCSharedObjectTypeCache::~CGCSharedObjectTypeCache()
{
	UpdateCachedObjectCount( GetTypeID(), -1 * GetCount() );
}

//----------------------------------------------------------------------------
// Purpose: Adds a shared object of the appropriate type to this type cache.
//----------------------------------------------------------------------------
void CGCSharedObjectTypeCache::EnsureCapacity( uint32 nItems )
{
	MEM_ALLOC_CREDIT_CLASS();
	Base::EnsureCapacity( nItems );
}


//----------------------------------------------------------------------------
// Purpose: Adds a shared object of the appropriate type to this type cache.
//----------------------------------------------------------------------------
bool CGCSharedObjectTypeCache::AddObject( CSharedObject *pObject )
{
	MEM_ALLOC_CREDIT_CLASS();
	Assert( GetTypeID() == pObject->GetTypeID() );
	if( CSharedObjectTypeCache::AddObject( pObject ) )
	{
		UpdateCachedObjectCount( GetTypeID(), 1 );
		return true;
	}

	return false;
}


//----------------------------------------------------------------------------
// Purpose: Destroys the object matching the one passed in. This could be the
//			same one or simply one with matching index fields.
//----------------------------------------------------------------------------
CSharedObject *CGCSharedObjectTypeCache::RemoveObject( const CSharedObject & soIndex )
{
	CSharedObject *pObj = CSharedObjectTypeCache::RemoveObject( soIndex );
	if( pObj )
	{
		UpdateCachedObjectCount( GetTypeID(), -1 );
	}

	return pObj;
}


//----------------------------------------------------------------------------
// Purpose: Populates a message with the data to create every object of this
//			type in the cache.
//----------------------------------------------------------------------------
void CGCSharedObjectTypeCache::BuildCacheSubscribedMsg( CMsgSOCacheSubscribed_SubscribedType *pMsgType, uint32 unFlags, const CISubscriberMessageFilter &filter )
{
	//MEM_ALLOC_CREDIT_( CFmtStr( "StartPlaying - Type BuildMsg - %s", CSharedObject::PchClassName( GetTypeID() ) ) );
	VPROF_BUDGET( CSharedObject::PchClassBuildCacheNodeName( GetTypeID() ), VPROF_BUDGETGROUP_STEAM );
	CUtlBuffer bufObject;
	for( uint32 i=0; i<GetCount(); i++ )
	{
		CSharedObject *pObj = GetObject( i );

		if ( !filter.BShouldSendObject( pObj, unFlags ) )
			continue;

		// clear out the previous object
		bufObject.Clear();

		if( !pObj->BAddCreateToMessage( bufObject ) )
		{
			EmitWarning( SPEW_SHAREDOBJ, SPEW_ALWAYS, "Failed to add create fields to message in create" );
		}
		else
		{
			pMsgType->add_object_data( bufObject.Base(), bufObject.TellPut() );
		}
	}
}


//----------------------------------------------------------------------------
// Purpose: Constructor
//----------------------------------------------------------------------------
CGCSharedObjectCache::CGCSharedObjectCache( const CSteamID & steamIDOwner ) 
	: m_context( steamIDOwner ),
	m_bInWriteback( false ),
	m_unWritebackTime( 0 ),
	m_unLRUHandle( CUtlLinkedList< CSteamID, uint32 >::InvalidIndex() ),
	m_unCachedSubscriptionMsgFlags( 0 ),
	m_pCachedSubscriptionMsg( NULL )
#if WITH_SOCACHE_LRU_DEBUGGING
,	m_unDebugTag( 0 )
#endif // WITH_SOCACHE_LRU_DEBUGGING
{

}


//----------------------------------------------------------------------------
// Purpose: Destructor
//----------------------------------------------------------------------------
CGCSharedObjectCache::~CGCSharedObjectCache()
{
	delete m_pCachedSubscriptionMsg;
}


const CISubscriberMessageFilter &CGCSharedObjectCache::GetSubscriberMessageFilter()
{
	static CDefaultSubscriberMessageFilter sFilter;
	return sFilter;	
}

//----------------------------------------------------------------------------
// Purpose: Adds a shared object to the cache.
//----------------------------------------------------------------------------
void CGCSharedObjectCache::AddObject( CSharedObject *pSharedObject )
{
	CSharedObjectCache::AddObject( pSharedObject );
	uint32 unTypeFlags = CSharedObject::GetTypeFlags( pSharedObject->GetTypeID() );

	if( BShouldSendToAnyClients( unTypeFlags ) )
	{
		const CISubscriberMessageFilter &filter = GetSubscriberMessageFilter();
		FOR_EACH_VEC( m_context.GetSubscribers(), nSub )
		{
			const CSteamID & steamID = m_context.GetSubscribers()[nSub];
			uint32 unFlags = CalcSendFlags( steamID );
			if( filter.BShouldSendObject( pSharedObject, unFlags ) )
			{
				VPROF_BUDGET( CSharedObject::PchClassCreateNodeName( pSharedObject->GetTypeID() ), VPROF_BUDGETGROUP_STEAM );
				pSharedObject->BSendCreateToSteamID( steamID, m_context.GetOwner(), GetVersion() );
			}
		}
	}
}


//----------------------------------------------------------------------------
// Purpose: Removes the object matching the one passed in from this cache, 
//          without destroying the actual object.
//----------------------------------------------------------------------------
CSharedObject *CGCSharedObjectCache::RemoveObject( const CSharedObject & soIndex )
{
	CSharedObject *pObject = CSharedObjectCache::RemoveObject( soIndex );

	if ( pObject )
	{
		uint32 unTypeFlags = CSharedObject::GetTypeFlags( pObject->GetTypeID() );
		if( BShouldSendToAnyClients( unTypeFlags ) )
		{
			const CISubscriberMessageFilter &filter = GetSubscriberMessageFilter();
			FOR_EACH_VEC( m_context.GetSubscribers(), nSub )
			{
				const CSteamID & steamID = m_context.GetSubscribers()[nSub];
				uint32 unFlags = CalcSendFlags( steamID );
				if( filter.BShouldSendObject( pObject, unFlags ) )
				{
					VPROF_BUDGET( CSharedObject::PchClassCreateNodeName( pObject->GetTypeID() ), VPROF_BUDGETGROUP_STEAM );
					pObject->BSendDestroyToSteamID( steamID, m_context.GetOwner(), GetVersion() );
				}
			}
		}

		m_networkDirtyList.FindAndRemove( pObject );
		m_databaseDirtyList.FindAndRemove( pObject );
	}

	return pObject;
}


//----------------------------------------------------------------------------
// Purpose: Destroys the object matching the one passed in. This could be the
//			same one or simply one with matching index fields.
//----------------------------------------------------------------------------
bool CGCSharedObjectCache::BDestroyObject( const CSharedObject & soIndex, bool bRemoveFromDatabase )
{
	CSharedObject *pObject = RemoveObject( soIndex );

	if ( !pObject )
		return false;

	if ( bRemoveFromDatabase )
	{
		pObject->BYieldingRemoveFromDatabase();
	}

	delete pObject;
	return true;
}

//----------------------------------------------------------------------------
// Purpose: Adds a new subscriber to the cache. All objects in the cache will
//			be sent as create messages to the new subscriber
//----------------------------------------------------------------------------
void CGCSharedObjectCache::SetTradingPartner( const CSteamID &steamID )
{
	if ( m_steamIDTradingPartner.IsValid() )
	{
		RemoveSubscriber( m_steamIDTradingPartner );
	}
	m_steamIDTradingPartner = steamID;
	if ( steamID.IsValid() )
	{
		AddSubscriber( steamID );
	}	
}

//----------------------------------------------------------------------------
// Purpose: Adds a new subscriber to the cache. All objects in the cache will
//			be sent as create messages to the new subscriber
//----------------------------------------------------------------------------
void CGCSharedObjectCache::AddSubscriber( const CSteamID & steamID )
{
	MEM_ALLOC_CREDIT_("StartPlaying - AddSubscriber" );
	VPROF_BUDGET( "CGCSharedObjectCache::AddSubscriber()", VPROF_BUDGETGROUP_STEAM );

	Assert( steamID.IsValid() );
	if( m_context.BAddSubscriber( steamID ) )
	{
		// ask the client if it really needs the contents of this cache, because we could potentially send a lot of stuff
		CProtoBufMsg<CMsgSOCacheSubscriptionCheck> msg( k_ESOMsg_CacheSubscriptionCheck );
		msg.Body().set_owner( GetOwner().ConvertToUint64() );
		msg.Body().set_version( GetVersion() );
		GGCBase()->BSendGCMsgToClient( steamID, msg );
	}
}

//----------------------------------------------------------------------------
// Purpose: 
//----------------------------------------------------------------------------
void CGCSharedObjectCache::SendSubscriberMessage( const CSteamID & steamID )
{
	Assert( steamID.IsValid() );
	if ( !m_context.BIsSubscribed( steamID ) )
		return;

	uint32 unFlags = CalcSendFlags( steamID );

	if ( unFlags == k_SOFlag_SendToNobody )
		return;

	// cache off the *last* one
	if ( unFlags != m_unCachedSubscriptionMsgFlags )
	{
		ClearCachedSubscriptionMessage();
		m_pCachedSubscriptionMsg = BuildSubscriberMessage( unFlags );
		m_unCachedSubscriptionMsgFlags = unFlags;
	}
	GGCBase()->BSendGCMsgToClient( steamID, m_pCachedSubscriptionMsg->message );
}

//----------------------------------------------------------------------------
// Purpose: 
//----------------------------------------------------------------------------
void CGCSharedObjectCache::ClearCachedSubscriptionMessage()
{
	delete m_pCachedSubscriptionMsg;
	m_pCachedSubscriptionMsg = NULL;
	m_unCachedSubscriptionMsgFlags = 0;
}

//----------------------------------------------------------------------------
// Purpose: Builds a subscriber message that can be sent to multiple clients
//----------------------------------------------------------------------------
CCachedSubscriptionMessage * CGCSharedObjectCache::BuildSubscriberMessage( uint32 unFlags )
{
	MEM_ALLOC_CREDIT_( "BuildSubscriberMessage" );
	CCachedSubscriptionMessage *pCachedMsg = new CCachedSubscriptionMessage;

	CProtoBufMsg<CMsgSOCacheSubscribed> &msg = pCachedMsg->message;
	msg.Body().set_owner( GetOwner().ConvertToUint64() );
	msg.Body().set_version( GetVersion() );

	const CISubscriberMessageFilter &filter = GetSubscriberMessageFilter();

	for( int nTypeIndex = 0; nTypeIndex < GetTypeCacheCount(); nTypeIndex++ )
	{
		CGCSharedObjectTypeCache *pTypeCache = (CGCSharedObjectTypeCache *)GetTypeCacheByIndex( nTypeIndex );
		if(  !pTypeCache || !pTypeCache->GetCount() )
			continue;

		if ( !filter.BShouldSendAnyObjectsInCache( pTypeCache, unFlags ) )
			continue;

		CMsgSOCacheSubscribed_SubscribedType *pMsgType = msg.Body().add_objects();
		pMsgType->set_type_id( pTypeCache->GetTypeID() );
		pTypeCache->BuildCacheSubscribedMsg( pMsgType, unFlags, filter );
	}

	return pCachedMsg;
}


//----------------------------------------------------------------------------
// Purpose: Sends a message to the client to unsubscribe from this cache
//----------------------------------------------------------------------------
void CGCSharedObjectCache::SendUnsubscribeMessage( const CSteamID & steamID )
{
	CProtoBufMsg< CMsgSOCacheUnsubscribed > msg( k_ESOMsg_CacheUnsubscribed );
	msg.Body().set_owner( GetOwner().ConvertToUint64() );
	GGCBase()->BSendGCMsgToClient( steamID, msg );
}


//----------------------------------------------------------------------------
// Purpose: Removes a subscriber from the cache. All objects in the cache
//			will have destroy messages sent for them to the new subscriber.
//----------------------------------------------------------------------------
void CGCSharedObjectCache::RemoveSubscriber( const CSteamID & steamID )
{
	MEM_ALLOC_CREDIT_("CGCSharedObjectCache::RemoveSubscriber" );
	Assert( steamID.IsValid() );
	if( m_context.BRemoveSubscriber( steamID ) )
	{
		SendUnsubscribeMessage( steamID );
	}
}


//----------------------------------------------------------------------------
// Purpose: Removes all subscribers from the cache.
//----------------------------------------------------------------------------
void CGCSharedObjectCache::RemoveAllSubscribers()
{
	const CUtlVector<CSteamID> &vecSubscribers = m_context.GetSubscribers();
	FOR_EACH_VEC( vecSubscribers, i )
	{
		SendUnsubscribeMessage( vecSubscribers[i] );
	}

	m_context.RemoveAllSubscribers();
}

#ifdef DEBUG
//----------------------------------------------------------------------------
// Purpose: Check to see if a given shared object is in this SO cache.
//----------------------------------------------------------------------------
bool CGCSharedObjectCache::IsObjectCached( CSharedObject *pObj, int nTypeID )
{
	// pObj->GetTypeID() isn't called because the method is virtual,
	// and this code gets called from a destructor.
	CSharedObjectTypeCache *pTypeCache = GetBaseTypeCache( nTypeID );
	if ( pTypeCache == NULL )
	{
		return false;
	}
	for ( uint i = 0; i < pTypeCache->GetCount(); i++ )
	{
		if ( pTypeCache->GetObject( i ) == pObj )
		{
			return true;
		}
	}
	return false;
}

//----------------------------------------------------------------------------
// Purpose: Check to see if a given shared object this SO cache's dirty lists.
//----------------------------------------------------------------------------
bool CGCSharedObjectCache::IsObjectDirty( CSharedObject *pObj )
{
	int i = m_databaseDirtyList.FindIndexByObj( pObj );
	if ( i != m_databaseDirtyList.InvalidIndex() )
	{
		return true;
	}
	i = m_networkDirtyList.FindIndexByObj( pObj );
	if ( i != m_networkDirtyList.InvalidIndex() )
	{
		return true;
	}
	return false;
}
#endif

//----------------------------------------------------------------------------
// Purpose: Remembers that this field and this object are dirty
//----------------------------------------------------------------------------
void CGCSharedObjectCache::DirtyNetworkObjectField( CSharedObject *pObj, int nFieldIndex )
{
#ifdef DEBUG
	// Make sure the object is in the shared object cache.
	Assert( IsObjectCached( pObj, pObj->GetTypeID() ) );
#endif

	MarkDirty();
	// add it to our dirty list if it wasn't already dirty
	m_networkDirtyList.DirtyObjectField( pObj, nFieldIndex );
}

//----------------------------------------------------------------------------
// Purpose: Remembers that this field and this object are dirty
//----------------------------------------------------------------------------
void CGCSharedObjectCache::DirtyDatabaseObjectField( CSharedObject *pObj, int nFieldIndex )
{
#ifdef DEBUG
	// Make sure the object is in the shared object cache.
	Assert( IsObjectCached( pObj, pObj->GetTypeID() ) );
#endif

	// add it to our dirty list if it wasn't already dirty
	m_databaseDirtyList.DirtyObjectField( pObj, nFieldIndex );
}


//----------------------------------------------------------------------------
// Purpose: Remembers that this field and this object are dirty
//----------------------------------------------------------------------------
void CGCSharedObjectCache::DirtyObjectField( CSharedObject *pObj, int nFieldIndex )
{
	if ( pObj->BIsNetworked() )
	{
		DirtyNetworkObjectField( pObj, nFieldIndex );
	}
	if ( pObj->BIsDatabaseBacked() )
	{
		DirtyDatabaseObjectField( pObj, nFieldIndex );
	}
}

//----------------------------------------------------------------------------
// Purpose: Sends all network updates for this object and forgets it was dirty.
//			If the object was not dirty, do nothing.
//----------------------------------------------------------------------------
void CGCSharedObjectCache::SendNetworkUpdates( CSharedObject *pObj )
{
	CUtlVector< int > dirtyFields;
	if( m_networkDirtyList.GetDirtyFieldSetByObj( pObj, dirtyFields ) )
	{
		SendNetworkUpdateInternal(pObj, dirtyFields);
		m_networkDirtyList.FindAndRemove( pObj );
	}
}

//----------------------------------------------------------------------------
// Purpose: Sends network updates for all network-dirty objects
//----------------------------------------------------------------------------
void CGCSharedObjectCache::SendAllNetworkUpdates()
{
	VPROF_BUDGET( "CGCSharedObjectCache::SendAllNetworkUpdates", VPROF_BUDGETGROUP_STEAM );

	// build all object messages first

	CUtlVector< CMsgSOMultipleObjects_SingleObject > vecObjectMsgs;
	CUtlVector< CSharedObject* > vecObjects;
	{
		VPROF_BUDGET( "CGCSharedObjectCache::SendAllNetworkUpdates - build messages", VPROF_BUDGETGROUP_STEAM );
		vecObjectMsgs.EnsureCapacity( m_networkDirtyList.NumDirtyObjects() );
		vecObjects.EnsureCapacity( m_networkDirtyList.NumDirtyObjects() );
		for( int i = 0; i < m_networkDirtyList.NumDirtyObjects(); ++i )
		{
			CUtlVector< int > dirtyFields;
			CSharedObject *pObj;
			if ( !m_networkDirtyList.GetDirtyFieldSetByIndex( i, &pObj, dirtyFields ) )
				continue;
			uint32 unFlags = CSharedObject::GetTypeFlags( pObj->GetTypeID() );
			if( !BShouldSendToAnyClients( unFlags ) )
				continue;

			// build single object msg
			vecObjects.AddToTail( pObj );
			int idx = vecObjectMsgs.AddToTail();		
			CMsgSOMultipleObjects_SingleObject &msg = vecObjectMsgs[idx];
			msg.set_type_id( pObj->GetTypeID() );
			CUtlBuffer bufUpdate;
			pObj->BAddUpdateToMessage( bufUpdate, dirtyFields );
			msg.set_object_data( bufUpdate.Base(), bufUpdate.TellPut() );
		}
		m_networkDirtyList.RemoveAll();
	}

	// now build uber msg for each subscriber
	{
		VPROF_BUDGET( "CGCSharedObjectCache::SendAllNetworkUpdates - send all messages", VPROF_BUDGETGROUP_STEAM );

		const CISubscriberMessageFilter &filter = GetSubscriberMessageFilter();
		FOR_EACH_VEC( m_context.GetSubscribers(), nSub )
		{
			CProtoBufMsg< CMsgSOMultipleObjects > msg( k_ESOMsg_UpdateMultiple );
			msg.Body().set_owner( GetOwner().ConvertToUint64() );
			msg.Body().set_version( GetVersion() );
			bool bHasObjectUpdates = false;
			uint32 unFlags = CalcSendFlags( m_context.GetSubscribers()[nSub] );
			FOR_EACH_VEC( vecObjectMsgs, idx )
			{
				CSharedObject *pObj = vecObjects[idx];
				if( filter.BShouldSendObject( pObj, unFlags ) )
				{
					bHasObjectUpdates = true;
					const CMsgSOMultipleObjects_SingleObject &objectMsg = vecObjectMsgs[idx];
					CMsgSOMultipleObjects_SingleObject *pObjMsg = msg.Body().add_objects();
					*pObjMsg = objectMsg;
				}
			}
			if ( bHasObjectUpdates )
			{
				VPROF_BUDGET( "CGCSharedObjectCache::SendAllNetworkUpdates - Sending Msg", VPROF_BUDGETGROUP_STEAM );
				GGCBase()->BSendGCMsgToClient( m_context.GetSubscribers()[nSub], msg );
			}
		}
	}
}


//----------------------------------------------------------------------------
// Purpose: Adds the write to the transaction
//----------------------------------------------------------------------------
bool CGCSharedObjectCache::BYieldingAddWriteToTransaction( CSharedObject *pObj, CSQLAccess & sqlAccess )
{
	CUtlVector< int > dirtyFields;
	m_databaseDirtyList.GetDirtyFieldSetByObj( pObj, dirtyFields );
	if ( !pObj->BYieldingAddWriteToTransaction( sqlAccess, dirtyFields ) )
		return false;

	m_databaseDirtyList.FindAndRemove( pObj );
	return true;
}


//----------------------------------------------------------------------------
// Purpose: Sends network updates for all network-dirty objects
//----------------------------------------------------------------------------
void CGCSharedObjectCache::SendNetworkUpdateInternal( CSharedObject * pObj, const CUtlVector< int > &dirtyFields )
{
	uint32 unFlags = CSharedObject::GetTypeFlags( pObj->GetTypeID() );
	if( !BShouldSendToAnyClients( unFlags ) )
		return;

	VPROF_BUDGET( CSharedObject::PchClassUpdateNodeName( pObj->GetTypeID() ), VPROF_BUDGETGROUP_STEAM );

	CProtoBufMsg< CMsgSOSingleObject > msg( k_ESOMsg_Update );
	msg.Body().set_owner( GetOwner().ConvertToUint64() );
	msg.Body().set_type_id( pObj->GetTypeID() );
	msg.Body().set_version( GetVersion() );
	CUtlBuffer bufUpdate;
	pObj->BAddUpdateToMessage( bufUpdate, dirtyFields );
	msg.Body().set_object_data( bufUpdate.Base(), bufUpdate.TellPut() );

	const CISubscriberMessageFilter &filter = GetSubscriberMessageFilter();
	FOR_EACH_VEC( m_context.GetSubscribers(), nSub )
	{
		uint32 unFlags = CalcSendFlags( m_context.GetSubscribers()[nSub] );
		if( filter.BShouldSendObject( pObj, unFlags ) )
		{
			GGCBase()->BSendGCMsgToClient( m_context.GetSubscribers()[nSub], msg );
		}
	}
}


//----------------------------------------------------------------------------
// Purpose: Saves the object to the database if it is dirty.
//----------------------------------------------------------------------------
void CGCSharedObjectCache::YieldingWriteToDatabase( CSharedObject *pObj )
{
	CUtlVector< int > dirtyFields;
	if( m_databaseDirtyList.GetDirtyFieldSetByObj( pObj, dirtyFields ) )
	{
		if ( pObj->BYieldingWriteToDatabase( dirtyFields ) )
		{
			m_databaseDirtyList.FindAndRemove( pObj );
		}
	}
}


//----------------------------------------------------------------------------
// Purpose: Adds all dirty objects to a transaction to save to the database
// Returns: The number of objects added to the transaction
//----------------------------------------------------------------------------
uint32 CGCSharedObjectCache::AddAllWritesToTransaction( CSQLAccess & sqlAccess )
{
	int count = 0;
	for( int i = 0; i < m_databaseDirtyList.NumDirtyObjects(); ++i )
	{
		CUtlVector< int > dirtyFields;
		CSharedObject *pObj;
		if ( m_databaseDirtyList.GetDirtyFieldSetByIndex( i, &pObj, dirtyFields ) )
		{
			if ( pObj->BYieldingAddWriteToTransaction( sqlAccess, dirtyFields ) )
			{
				count++;
			}
		}
	}

	return count;
}


//----------------------------------------------------------------------------
// Purpose: Cleans all dirty objects after a write to the database
//----------------------------------------------------------------------------
void CGCSharedObjectCache::CleanAllWrites( )
{
	m_databaseDirtyList.RemoveAll();
}


//----------------------------------------------------------------------------
// Purpose: Sets the writeback flag and remembers the time it was first set
//			if appropriate.
//----------------------------------------------------------------------------
void CGCSharedObjectCache::SetInWriteback( bool bInWriteback )
{
	if( !m_bInWriteback && bInWriteback )
	{
		m_unWritebackTime = time( NULL );
	}
	m_bInWriteback = bInWriteback;
}

//----------------------------------------------------------------------------
// Purpose: 
//----------------------------------------------------------------------------
void CGCSharedObjectCache::MarkDirty()
{
	CSharedObjectCache::MarkDirty();
	ClearCachedSubscriptionMessage();
	m_ulVersion = GGCHost()->GenerateGID();
	GGCBase()->AddCacheToVersionChangedList( this );
}

//----------------------------------------------------------------------------
// Purpose: Determine the send flags for the given steam id
//----------------------------------------------------------------------------
uint32 CGCSharedObjectCache::CalcSendFlags( const CSteamID & steamID ) const
{
	if( steamID.BIndividualAccount() )
	{
		if( m_context.GetOwner() == steamID )
			return k_ESOFlag_SendToOwningUser;
		else
			return k_ESOFlag_SendToOtherUsers;
	}
	else if( steamID.BGameServerAccount() )
	{
		return k_SOFlag_SendToGameservers;
	}

	return k_SOFlag_SendToNobody;
}

//----------------------------------------------------------------------------
// Purpose: Given the flags, are we supposed to send anything to them
//----------------------------------------------------------------------------
bool CGCSharedObjectCache::BShouldSendToAnyClients( uint32 unFlags ) const
{
	return 0 != (unFlags & (k_ESOFlag_SendToOwningUser | k_SOFlag_SendToGameservers | k_ESOFlag_SendToOtherUsers) );
}


//----------------------------------------------------------------------------
// Purpose: Dumps all the objects in the type cache
//----------------------------------------------------------------------------
void CGCSharedObjectCache::Dump() const
{
	CSharedObjectCache::Dump();
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\t Subscribers (%d). Version (%llu):\n", m_context.GetSubscribers().Count(), m_ulVersion );
	FOR_EACH_VEC( m_context.GetSubscribers(), nSub )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\t\t%s\n", m_context.GetSubscribers()[nSub].Render() );
	}
}

//----------------------------------------------------------------------------
// Purpose: 
//----------------------------------------------------------------------------
void CGCSharedObjectCache::DumpDirtyObjects() const
{
	if ( m_networkDirtyList.NumDirtyObjects() > 0 )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\t Num network dirty (%d):\n", m_networkDirtyList.NumDirtyObjects() );
		for( int i = 0; i < m_networkDirtyList.NumDirtyObjects(); ++i )
		{
			CSharedObject *pObj = NULL;
			CUtlVector<int> fieldSet;
			m_networkDirtyList.GetDirtyFieldSetByIndex( i, &pObj, fieldSet );
			EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\t\t Object type id: %d\n", pObj->GetTypeID() );
		}
	}
	if ( m_databaseDirtyList.NumDirtyObjects() > 0 )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\t Num database dirty (%d):\n", m_databaseDirtyList.NumDirtyObjects() );
		for( int i = 0; i < m_databaseDirtyList.NumDirtyObjects(); ++i )
		{
			CSharedObject *pObj = NULL;
			CUtlVector<int> fieldSet;
			m_databaseDirtyList.GetDirtyFieldSetByIndex( i, &pObj, fieldSet );
			EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\t\t Object type id: %d\n", pObj->GetTypeID() );
		}
	}
}


//----------------------------------------------------------------------------
// Purpose: Claims all the memory for the cache
//----------------------------------------------------------------------------
#ifdef DBGFLAG_VALIDATE
void CGCSharedObjectCache::Validate( CValidator &validator, const char *pchName )
{
	VALIDATE_SCOPE();

	CGCSharedObjectCache::Validate( validator, pchName );
	ValidateObj( m_networkDirtyList );
	ValidateObj( m_databaseDirtyList );
}
#endif

}  // namespace GCSDK
