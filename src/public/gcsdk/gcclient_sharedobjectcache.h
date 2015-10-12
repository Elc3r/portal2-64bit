//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Additional shared object cache functionality for the GC
//
//=============================================================================

#ifndef GCCLIENT_SHAREDOBJECTCACHE_H
#define GCCLIENT_SHAREDOBJECTCACHE_H
#ifdef _WIN32
#pragma once
#endif

#include "sharedobjectcache.h"

class CMsgSOCacheSubscribed;
class CMsgSOCacheSubscribed_SubscribedType;

namespace GCSDK
{

//----------------------------------------------------------------------------
// Purpose: Allow game components to register themselves to hear about inventory
//			changes when they are received from the server
//----------------------------------------------------------------------------
class ISharedObjectListener
{
public:
	virtual void SOCreated( const CSteamID & steamIDOwner, const CSharedObject *pObject ) = 0;
	virtual void SOUpdated( const CSteamID & steamIDOwner, const CSharedObject *pObject ) = 0;
	virtual void SODestroyed( const CSteamID & steamIDOwner, const CSharedObject *pObject ) = 0;
	virtual void SOCacheSubscribed( const CSteamID & steamIDOwner ) = 0;
	virtual void SOCacheUnsubscribed( const CSteamID & steamIDOwner ) = 0;
};


//----------------------------------------------------------------------------
// Purpose: The part of a shared object cache that handles all objects of a 
//			single type.
//----------------------------------------------------------------------------
class CGCClientSharedObjectContext
{
public:
	CGCClientSharedObjectContext( const CSteamID & steamIDOwner );

	bool BAddListener( ISharedObjectListener *pListener );
	bool BRemoveListener( ISharedObjectListener *pListener );

	void SOCreated( const CSharedObject *pObject ) const;
	void SOUpdated( const CSharedObject *pObject ) const;
	void SODestroyed( const CSharedObject *pObject ) const;
	void SOCacheSubscribed( const CSteamID & steamIDOwner ) const;
	void SOCacheUnsubscribed( const CSteamID & steamIDOwner ) const;

	const CSteamID & GetOwner() const { return m_steamIDOwner; }
	const CUtlVector< ISharedObjectListener * > & GetListeners() const { return m_vecListeners; }
private:
	CSteamID m_steamIDOwner;
	CUtlVector<ISharedObjectListener *> m_vecListeners;
};


//----------------------------------------------------------------------------
// Purpose: The part of a shared object cache that handles all objects of a 
//			single type.
//----------------------------------------------------------------------------
class CGCClientSharedObjectTypeCache : public CSharedObjectTypeCache
{
public:
	CGCClientSharedObjectTypeCache( int nTypeID, const CGCClientSharedObjectContext & context );
	virtual ~CGCClientSharedObjectTypeCache();

	bool BParseCacheSubscribedMsg( const CMsgSOCacheSubscribed_SubscribedType & msg );

	bool BCreateFromMsg( const void *pvData, uint32 unSize, CSharedObject **ppUpdatedObject = NULL );
	bool BDestroyFromMsg( const void *pvData, uint32 unSize );
	bool BUpdateFromMsg( const void *pvData, uint32 unSize );

private:
	const CGCClientSharedObjectContext & m_context;
};


//----------------------------------------------------------------------------
// Purpose: A cache of a bunch of shared objects of different types. This class
//			is shared between clients, gameservers, and the GC and is 
//			responsible for sending messages from the GC to cause object 
//			creation/destruction/updating on the clients/gameservers.
//----------------------------------------------------------------------------
class CGCClientSharedObjectCache : public CSharedObjectCache
{
public:
	CGCClientSharedObjectCache( const CSteamID & steamIDOwner = CSteamID() );
	virtual ~CGCClientSharedObjectCache();

	bool BIsInitialized() const { return m_bInitialized; }

	virtual const CSteamID & GetOwner() const { return m_context.GetOwner(); }

	CGCClientSharedObjectTypeCache *GetTypeCache( int nClassID, bool bCreateIfMissing = false ) { return (CGCClientSharedObjectTypeCache *)GetBaseTypeCache( nClassID, bCreateIfMissing ); }
	virtual CSharedObjectTypeCache *CreateTypeCache( int nClassID ) const { return new CGCClientSharedObjectTypeCache( nClassID, m_context ); }

	bool BParseCacheSubscribedMsg( const CMsgSOCacheSubscribed & msg );
	void NotifyUnsubscribe();

	bool BCreateFromMsg( int nTypeID, const void *pvData, uint32 unSize );
	bool BDestroyFromMsg( int nTypeID, const void *pvData, uint32 unSize );
	bool BUpdateFromMsg( int nTypeID, const void *pvData, uint32 unSize );

	void AddListener( ISharedObjectListener *pListener );
	void RemoveListener( ISharedObjectListener *pListener );

#ifdef DBGFLAG_VALIDATE
	virtual void Validate( CValidator &validator, const char *pchName );
#endif

protected:
private:
	CGCClientSharedObjectContext m_context;
	bool m_bInitialized;
};



} // namespace GCSDK


#endif //GCCLIENT_SHAREDOBJECTCACHE_H
