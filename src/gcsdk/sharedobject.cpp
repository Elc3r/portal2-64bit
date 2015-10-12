//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Base class for objects that are kept in synch between client and server
//
//=============================================================================
#include "stdafx.h"
#include "gcsdk_gcmessages.pb.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace GCSDK
{


//----------------------------------------------------------------------------
// Purpose: Map of all the factory functions for all CSharedObject classes
//----------------------------------------------------------------------------
	CUtlMap<int, CSharedObject::SharedObjectInfo_t> CSharedObject::sm_mapFactories(DefLessFunc(int));


//----------------------------------------------------------------------------
// Purpose: Registers a new CSharedObject class
//----------------------------------------------------------------------------
void CSharedObject::RegisterFactory( int nTypeID, SOCreationFunc_t fnFactory, uint32 unFlags, const char *pchClassName )
{
	SharedObjectInfo_t info;
	info.m_pFactoryFunction = fnFactory;
	info.m_unFlags = unFlags;
	info.m_pchClassName = pchClassName;
	info.m_sBuildCacheSubNodeName.Format( "BuildCacheSubscribed(%s)", pchClassName );
	info.m_sCreateNodeName.Format( "Create(%s)", pchClassName );
	info.m_sUpdateNodeName.Format( "Update(%s)", pchClassName );
	sm_mapFactories.InsertOrReplace( nTypeID, info );
}


//----------------------------------------------------------------------------
// Purpose: Creates a new CSharedObject instance of the specified type ID
//----------------------------------------------------------------------------
CSharedObject *CSharedObject::Create( int nTypeID )
{
	int nIndex = sm_mapFactories.Find( nTypeID );
	AssertMsg1( sm_mapFactories.IsValidIndex( nIndex ), "Probably failed to set object type (%d) on the server/client.\n", nTypeID );
	if( sm_mapFactories.IsValidIndex( nIndex ) ) 
	{
		return sm_mapFactories[nIndex].m_pFactoryFunction();
	}
	else
	{
		return NULL;
	}
}


//----------------------------------------------------------------------------
// Purpose: Various accessors for static class data
//----------------------------------------------------------------------------
uint32 CSharedObject::GetTypeFlags( int nTypeID )
{
	int nIndex = sm_mapFactories.Find( nTypeID );
	if( !sm_mapFactories.IsValidIndex( nIndex ) ) 
		return 0;
	else
		return sm_mapFactories[nIndex].m_unFlags;
}

const char *CSharedObject::PchClassName( int nTypeID )
{
	int nIndex = sm_mapFactories.Find( nTypeID );
	if( !sm_mapFactories.IsValidIndex( nIndex ) ) 
		return 0;
	else
		return sm_mapFactories[nIndex].m_pchClassName;

}

const char *CSharedObject::PchClassBuildCacheNodeName( int nTypeID )
{
	int nIndex = sm_mapFactories.Find( nTypeID );
	if( !sm_mapFactories.IsValidIndex( nIndex ) ) 
		return 0;
	else
		return sm_mapFactories[nIndex].m_sBuildCacheSubNodeName.Get();
}

const char *CSharedObject::PchClassCreateNodeName( int nTypeID )
{
	int nIndex = sm_mapFactories.Find( nTypeID );
	if( !sm_mapFactories.IsValidIndex( nIndex ) ) 
		return 0;
	else
		return sm_mapFactories[nIndex].m_sCreateNodeName.Get();
}

const char *CSharedObject::PchClassUpdateNodeName( int nTypeID )
{
	int nIndex = sm_mapFactories.Find( nTypeID );
	if( !sm_mapFactories.IsValidIndex( nIndex ) ) 
		return 0;
	else
		return sm_mapFactories[nIndex].m_sUpdateNodeName.Get();
}


//----------------------------------------------------------------------------
// Purpose: Message types for use with shared objects
//----------------------------------------------------------------------------
GCSDK::MsgInfo_t g_SOMsgInfo[] =
{
	DECLARE_GC_MSG( k_ESOMsg_Create ),
	DECLARE_GC_MSG( k_ESOMsg_Update ),
	DECLARE_GC_MSG( k_ESOMsg_Destroy ),
	DECLARE_GC_MSG( k_ESOMsg_CacheSubscribed ),
	DECLARE_GC_MSG( k_ESOMsg_CacheUnsubscribed ),
	DECLARE_GC_MSG( k_ESOMsg_UpdateMultiple ),
};

CMessageListRegistration g_SOMessageReg( g_SOMsgInfo, Q_ARRAYSIZE( g_SOMsgInfo ) );


//----------------------------------------------------------------------------
// Purpose: Figures out if the primary keys on these two objects are the same
//			using the subclass-defined less function
//----------------------------------------------------------------------------
bool CSharedObject::BIsKeyEqual( const CSharedObject & soRHS ) const
{
	return !BIsKeyLess( soRHS ) && !soRHS.BIsKeyLess( *this );
}



#ifdef GC

//----------------------------------------------------------------------------
// Purpose: Sends a create message for this shared object to the specified 
//			steam ID.
//----------------------------------------------------------------------------
bool CSharedObject::BSendCreateToSteamID( const CSteamID & steamID, const CSteamID & steamIDOwner, uint64 ulVersion ) const
{
	CProtoBufMsg< CMsgSOSingleObject > msg( k_ESOMsg_Create );
	msg.Body().set_owner( steamIDOwner.ConvertToUint64() );
	msg.Body().set_type_id( GetTypeID() );
	msg.Body().set_version( ulVersion );
	CUtlBuffer bufCreate;
	if( !BAddCreateToMessage( bufCreate ) )
	{
		EmitWarning( SPEW_SHAREDOBJ, SPEW_ALWAYS, "Failed to add create fields to message in create" );
		return false;
	}
	msg.Body().set_object_data( bufCreate.Base(), bufCreate.TellPut() );

	return GGCBase()->BSendGCMsgToClient( steamID, msg );
}


//----------------------------------------------------------------------------
// Purpose: Sends a destroy message for this object to the specified steam ID
//----------------------------------------------------------------------------
bool CSharedObject::BSendDestroyToSteamID( const CSteamID & steamID, const CSteamID & steamIDOwner, uint64 ulVersion ) const
{
	CProtoBufMsg< CMsgSOSingleObject > msg( k_ESOMsg_Destroy );
	msg.Body().set_owner( steamIDOwner.ConvertToUint64() );
	msg.Body().set_type_id( GetTypeID() );
	msg.Body().set_version( ulVersion );
	CUtlBuffer bufDestroy;
	if( !BAddDestroyToMessage( bufDestroy ) )
	{
		EmitWarning( SPEW_SHAREDOBJ, SPEW_ALWAYS, "Failed to add key to message in create" );
		return false;
	}
	msg.Body().set_object_data( bufDestroy.Base(), bufDestroy.TellPut() );

	return GGCBase()->BSendGCMsgToClient( steamID, msg );
}


//----------------------------------------------------------------------------
// Purpose: Wraps BYieldingAddInsertToTransaction with a transaction and a 
//			commit.
//----------------------------------------------------------------------------
bool CSharedObject::BYieldingAddToDatabase()
{
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( CFmtStr( "CSharedObject::BYieldingAddToDatabase Type %d", GetTypeID() ) );
	if( !BYieldingAddInsertToTransaction( sqlAccess ) )
	{
		sqlAccess.RollbackTransaction();
		return false;
	}

	return sqlAccess.BCommitTransaction();
}


//----------------------------------------------------------------------------
// Purpose: Wraps BYieldingAddWriteToTransaction with a transaction and a 
//			commit.
//----------------------------------------------------------------------------
bool CSharedObject::BYieldingWriteToDatabase( const CUtlVector< int > &fields )
{
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( CFmtStr( "CSharedObject::BYieldingWriteToDatabase Type %d", GetTypeID() ) );
	if( !BYieldingAddWriteToTransaction( sqlAccess, fields ) )
	{
		sqlAccess.RollbackTransaction();
		return false;
	}

	if( sqlAccess.BCommitTransaction() )
	{
		return true;
	}
	else
	{
		return false;
	}
}


//----------------------------------------------------------------------------
// Purpose: Wraps BYieldingAddRemoveToTransaction with a transaction and a 
//			commit.
//----------------------------------------------------------------------------
bool CSharedObject::BYieldingRemoveFromDatabase()
{
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( CFmtStr( "CSharedObject::BYieldingRemoveFromDatabase Type %d", GetTypeID() ) );
	if( !BYieldingAddRemoveToTransaction( sqlAccess ) )
	{
		sqlAccess.RollbackTransaction();
		return false;
	}

	return sqlAccess.BCommitTransaction();
}
#endif // GC


//----------------------------------------------------------------------------
// Purpose: Claims all the memory for the shared object
//----------------------------------------------------------------------------
#ifdef DBGFLAG_VALIDATE
void CSharedObject::Validate( CValidator &validator, const char *pchName )
{
	VALIDATE_SCOPE();
}


//----------------------------------------------------------------------------
// Purpose: Claims all the static memory for the shared object (i.e. the
//			factory function map.
//----------------------------------------------------------------------------
void CSharedObject::ValidateStatics( CValidator & validator )
{
	CValidateAutoPushPop validatorAutoPushPop( validator, NULL, "CSharedObject::ValidateStatics", "CSharedObject::ValidateStatics" );	
	ValidateObj( sm_mapFactories );
}

#endif


} // namespace GCSDK



