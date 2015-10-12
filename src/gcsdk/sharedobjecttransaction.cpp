//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================
#include "stdafx.h"

#include "sharedobjecttransaction.h"

#include "sqlaccess/sqlaccess.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace GCSDK
{	

	CSharedObjectTransaction::CSharedObjectTransaction( CSQLAccess &sqlAccess, const char *pName )
		: m_sqlAccess( sqlAccess )
	{
		if ( m_sqlAccess.BInTransaction() == false )
		{
			m_sqlAccess.BBeginTransaction( pName );
		}		
	}

	CSharedObjectTransaction::~CSharedObjectTransaction()
	{
		Rollback();
	}

	bool CSharedObjectTransaction::AddManagedObject( CGCSharedObjectCache *pSOCache, CSharedObject *pObject )
	{
		Assert( pSOCache );
		Assert( pObject );

		const bool bSOCachedLocked = GGCBase()->IsSteamIDLockedByJob( pSOCache->GetOwner(), &GJobCur() );
		Assert( bSOCachedLocked );

		if ( !bSOCachedLocked )
			return false;

		FOR_EACH_VEC( m_vecObjects_Added, i )
		{
			undoinfo_t &info = m_vecObjects_Added[i];
			if ( info.pObject == pObject )
			{
				return true;
			}
		}
		FOR_EACH_VEC( m_vecObjects_Modified, i )
		{
			undoinfo_t &info = m_vecObjects_Modified[i];
			if ( info.pObject == pObject )
			{
				return true;
			}
		}
		undoinfo_t info = { pObject, pSOCache, NULL, false };
		info.pOriginalCopy = CSharedObject::Create( pObject->GetTypeID() );
		info.pOriginalCopy->Copy( *pObject );
		m_vecObjects_Modified.AddToTail( info );

		return true;
	}

	bool CSharedObjectTransaction::BAddNewObject( CGCSharedObjectCache *pSOCache, CSharedObject *pObject, bool bAddToDatabase )
	{
		Assert( pSOCache );
		Assert( pObject );

		const bool bSOCachedLocked = GGCBase()->IsSteamIDLockedByJob( pSOCache->GetOwner(), &GJobCur() );
		Assert( bSOCachedLocked );

		if ( !bSOCachedLocked )
			return false;

		undoinfo_t info = { pObject, pSOCache, NULL, bAddToDatabase };
		m_vecObjects_Added.AddToTail( info );
		return true;
	}

	bool CSharedObjectTransaction::BRemoveObject( CGCSharedObjectCache *pSOCache, CSharedObject *pObject )
	{
		Assert( pSOCache );
		Assert( pObject );

		const bool bSOCachedLocked = GGCBase()->IsSteamIDLockedByJob( pSOCache->GetOwner(), &GJobCur() );
		Assert( bSOCachedLocked );

		if ( !bSOCachedLocked )
			return false;

		// @note Tom Bui: the act of removing an item may change the object, so to roll that back,
		// we need the original version
		undoinfo_t info = { pObject, pSOCache, NULL, false };
		info.pOriginalCopy = CSharedObject::Create( pObject->GetTypeID() );
		info.pOriginalCopy->Copy( *pObject );
		m_vecObjects_Removed.AddToTail( info );
		return pObject->BYieldingAddRemoveToTransaction( m_sqlAccess );
	}

	bool CSharedObjectTransaction::BModifiedObject( CSharedObject *pObject, uint32 unFieldIdx )
	{
		FOR_EACH_VEC( m_vecObjects_Modified, i )
		{
			undoinfo_t &info = m_vecObjects_Modified[i];
			if ( info.pObject == pObject )
			{
				info.pSOCache->DirtyObjectField( pObject, unFieldIdx );
				return true;
			}
		}

		Assert( !"Attempt to modify an unmanaged object in CSharedObjectTransaction!" );
		return false;
	}

	CSharedObject *CSharedObjectTransaction::FindSharedObject( CGCSharedObjectCache *pSOCache, const CSharedObject &soIndex )
	{
		// present in the CGCSharedObjectCache?
		CSharedObject *pObject = pSOCache->FindSharedObject( soIndex );
		if ( pObject )
			return pObject;

		// search in new objects
		FOR_EACH_VEC( m_vecObjects_Added, i )
		{
			undoinfo_t &info = m_vecObjects_Added[i];
			if ( info.pSOCache == pSOCache && info.pObject->BIsKeyEqual( soIndex ) )
				return info.pObject;
		}

		return NULL;
	}

	void CSharedObjectTransaction::Rollback()
	{
		if ( m_sqlAccess.BInTransaction() )
		{
			m_sqlAccess.RollbackTransaction();
		}
		Undo();
	}

	bool CSharedObjectTransaction::BYieldingCommit( bool bAllowEmpty )
	{
		bool bSuccess = true;

		// add insert statements to sql access
		FOR_EACH_VEC( m_vecObjects_Added, i )
		{
			undoinfo_t &info = m_vecObjects_Added[i];
			if( info.bAddToDatabase )
				bSuccess &= info.pObject->BYieldingAddInsertToTransaction( m_sqlAccess );
		}		

		// add update statements to sql access
		FOR_EACH_VEC( m_vecObjects_Modified, i )
		{
			undoinfo_t &info = m_vecObjects_Modified[i];
			bSuccess &= info.pSOCache->BYieldingAddWriteToTransaction( info.pObject, m_sqlAccess );
		}

		// try to commit db transaction
		if ( bSuccess == false || m_sqlAccess.BCommitTransaction( bAllowEmpty ) == false )
		{
			Undo();
			return false;
		}

		// remove objects from SO cache
		FOR_EACH_VEC( m_vecObjects_Removed, i )
		{
			undoinfo_t &info = m_vecObjects_Removed[i];
			DbgVerify( info.pSOCache->BDestroyObject( *info.pObject, false ) );
			delete info.pOriginalCopy;
		}
		m_vecObjects_Removed.RemoveAll();

		// add new objects to SO cache
		FOR_EACH_VEC( m_vecObjects_Added, i )
		{
			undoinfo_t &info = m_vecObjects_Added[i];
			info.pSOCache->AddObject( info.pObject );
		}
		m_vecObjects_Added.RemoveAll();

		// send network updates for objects that were modified
		// this is OK to call more than once on a CGCSharedObjectCache, because internally
		// it keeps a list of things that were marked dirty
		FOR_EACH_VEC( m_vecObjects_Modified, i )
		{
			undoinfo_t &info = m_vecObjects_Modified[i];
			info.pSOCache->SendAllNetworkUpdates();
		}
		m_vecObjects_Modified.RemoveAll();
	
		return true;
	}

	void CSharedObjectTransaction::Undo()
	{
		FOR_EACH_VEC( m_vecObjects_Added, i )
		{
			undoinfo_t &info = m_vecObjects_Added[i];
			delete info.pObject;
		}
		m_vecObjects_Added.RemoveAll();

		FOR_EACH_VEC( m_vecObjects_Removed, i )
		{
			undoinfo_t &info = m_vecObjects_Removed[i];
			info.pObject->Copy( *info.pOriginalCopy );
			delete info.pOriginalCopy;
		}
		m_vecObjects_Removed.RemoveAll();

		FOR_EACH_VEC( m_vecObjects_Modified, i )
		{
			undoinfo_t &info = m_vecObjects_Modified[i];
			info.pObject->Copy( *info.pOriginalCopy );
			delete info.pOriginalCopy;
		}
		m_vecObjects_Modified.RemoveAll();
	}

};
