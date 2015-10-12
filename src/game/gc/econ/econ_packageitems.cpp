//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Contains code for the TF2 promo item system
//
//=============================================================================
#include "cbase.h"

#include "econ_packageitems.h"
#include "filesystem.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

// --------------------- CEconPackageItem ------------------------

// ------------------------------------------------------
// Purpose: Constructor
// ------------------------------------------------------
CEconPackageItem::CEconPackageItem()
: m_unCategoryCount( 0 )
{

}


// ------------------------------------------------------
// Purpose: destructor
// ------------------------------------------------------
CEconPackageItem::~CEconPackageItem()
{
	m_vecTemplateItems.PurgeAndDeleteElements();
}


// ------------------------------------------------------
// Purpose: Initializes the promo type from the provided
//			KeyValues block
// ------------------------------------------------------
bool CEconPackageItem::BParseKeyValues( KeyValues *pkvConfig, CEconItemSchema &pschema, CUtlVector< CUtlString > & vecErrors )
{
	bool bAllSuccess = true;
	m_unID = Q_atoi( pkvConfig->GetName() );
	m_sName = pkvConfig->GetString( "name", "Unnamed" );

	KeyValues *pkvPackages = pkvConfig->FindKey( "packages" );
	if( !pkvPackages )
	{
		vecErrors.AddToTail(CUtlString( CFmtStr( "Unable to find packages node in item package %s(%d)\n", m_sName.Get(), m_unID ) ) );
		return false;
	}

	CUtlMap< uint32, bool > mapFoundCategories( DefLessFunc( uint32) );

	FOR_EACH_SUBKEY( pkvPackages, pkvValue )
	{
		PackageDateRange_t package;
		package.m_unPackageID = Q_atoi( pkvValue->GetName() );

		if( pkvValue->GetDataType() == KeyValues::TYPE_NONE )
		{
			// if this package isn't enabled, skip it
			if( !pkvValue->GetInt( "enabled", 1 ) )
				continue;

			package.m_unCategory = pkvValue->GetInt( "category", 0 );
			if ( package.m_unCategory != 0 )
			{
				mapFoundCategories.InsertOrReplace( package.m_unCategory, true );
			}

			// this is a more complex package with a start date and end date
			const char *pchActive = pkvValue->GetString( "active", "01/01/1970 00:00:00" );
			const char *pchStart = pkvValue->GetString( "start", "01/01/1970 00:00:00" );
			const char *pchEnd = pkvValue->GetString( "end", "01/19/2038 00:00:00" );
			package.m_rtimeActive = CRTime::RTime32FromFmtString( "MM/DD/YYYY hh:mm:ss" , pchActive );
			package.m_rtimeStart = CRTime::RTime32FromFmtString( "MM/DD/YYYY hh:mm:ss" , pchStart );
			package.m_rtimeEnd = CRTime::RTime32FromFmtString( "MM/DD/YYYY hh:mm:ss" , pchEnd );

			if( package.m_rtimeEnd < package.m_rtimeStart )
			{
				vecErrors.AddToTail(CUtlString( CFmtStr( "Start date %s is after end date %s for package %s(%d)\n", pchStart, pchEnd, m_sName.Get(), m_unID ) ) );
				bAllSuccess = false;
			}
		}
		else
		{
			// 0 values are disabled
			if( !pkvValue->GetBool() )
				continue;

			// good for all time
			package.m_rtimeActive = 0;
			package.m_rtimeStart = 0;
			package.m_rtimeEnd = INT_MAX;

			package.m_unCategory = 0;
		}

		m_vecPackages.AddToTail( package );
	}
	m_unCategoryCount = mapFoundCategories.Count();

	KeyValues *pkvItems = pkvConfig->FindKey( "items" );
	if( !pkvItems )
	{
		vecErrors.AddToTail(CUtlString( CFmtStr( "Unable to find items node in item package %s(%d)\n", m_sName.Get(), m_unID ) ) );
		return false;
	}

	FOR_EACH_TRUE_SUBKEY( pkvItems, pkvItem )
	{
		CEconItem *pTemplateItem = new CEconItem;
		if( !pTemplateItem->BDeserializeFromKV( pkvItem, pschema, &vecErrors, false ) )
		{
			bAllSuccess = false;
		}

		int nTemplateID = Q_atoi( pkvItem->GetName() );
		pTemplateItem->SetItemID( (m_unID << 16) | nTemplateID );

		m_vecTemplateItems.AddToTail( pTemplateItem );
	}

	return bAllSuccess;
}

// ------------------------------------------------------
// Purpose: Finds the package in the list of packages
// ------------------------------------------------------
const PackageLicense_t *FindPackage( const CUtlVector< PackageLicense_t > & vecLicenses, uint32 unPackageID )
{
	FOR_EACH_VEC( vecLicenses, nLicense )
	{
		if( vecLicenses[nLicense].m_unPackageID == unPackageID )
			return &vecLicenses[nLicense];
	}

	return NULL;
}

// -----------------------------------------------------------------------------------------
// Purpose: Figures out if the user qualifies for this package and either calls GrantItems
//			or RevokeItems as appropriate.
// -----------------------------------------------------------------------------------------
void CEconPackageItem::GrantOrRevokeItems( CEconItemFactory *pFactory, CEconUserSession *pSession, const CUtlVector< PackageLicense_t > & vecLicenses, CSQLAccess & sqlAccess, CUtlVector< CEconItem *> & vecItemsToAdd, CUtlVector< CEconItem *> & vecItemsToRemove )
{
	CUtlMap< uint32, PackageDateRange_t * > mapFoundCategories( DefLessFunc( uint32) );

	bool bQualifies = false;
	FOR_EACH_VEC( m_vecPackages, nPackage )
	{
		PackageDateRange_t & packageDateRange = m_vecPackages[nPackage];
		const PackageLicense_t *pPackage = FindPackage( vecLicenses, packageDateRange.m_unPackageID );
		if( pPackage && pPackage->m_rtimeCreated >= packageDateRange.m_rtimeStart && pPackage->m_rtimeCreated <= packageDateRange.m_rtimeEnd && packageDateRange.m_rtimeActive <= CRTime::RTime32TimeCur() )
		{
			// category 0 trumps everything. If we match one of those, early out and consider the user
			// to own everything they need. (This is the behavior when categories aren't used at all 
			// in a package item block)
			if ( packageDateRange.m_unCategory == 0 )
			{
				bQualifies = true;
				break;
			}
			else
			{
				mapFoundCategories.InsertOrReplace( packageDateRange.m_unCategory, &packageDateRange );
			}
		}
	}

	// if we don't qualify automatically for the whole thing, but we did match at least one category,
	// see if we matched all the categories
	bQualifies = bQualifies || ( mapFoundCategories.Count() > 0 && m_unCategoryCount == mapFoundCategories.Count() );

	if( bQualifies )
		GrantItems( pFactory, pSession, sqlAccess, vecItemsToAdd );
	else
		RevokeItems( pSession, sqlAccess, vecItemsToRemove );
}


// -----------------------------------------------------------------------------------------
// Purpose: Finds all the grants that don't have a matching revoke in the item audit list
// -----------------------------------------------------------------------------------------
void CEconPackageItem::FindUnmatchedGrants( CEconUserSession *pSession, CUtlVector< const CEconUserSession::SessionItemAudit_t * > & vecAudit )
{
	CUtlMap< uint64, const CEconUserSession::SessionItemAudit_t* > mapItems( DefLessFunc( uint64 ) );

	uint32 unDataID = m_unID << 16;

	FOR_EACH_VEC( pSession->GetItemAudits(), nAudit )
	{
		const CEconUserSession::SessionItemAudit_t & audit = pSession->GetItemAudits()[nAudit];

		// see if this is even for our package
		if( audit.m_eAction != k_EItemActionPackageItem_Revoked && audit.m_eAction != k_EItemActionPackageItem )
			continue;
		if( ( audit.m_unData & 0xFFFF0000 ) != unDataID )
			continue;

		// see if we've already got one for this item
		int nIndex = mapItems.Find( audit.m_ulItemID );
		if( mapItems.IsValidIndex( nIndex ) )
		{
			Assert( mapItems[nIndex]->m_eAction == k_EItemActionPackageItem_Revoked && audit.m_eAction == k_EItemActionPackageItem 
				|| mapItems[nIndex]->m_eAction == k_EItemActionPackageItem && audit.m_eAction == k_EItemActionPackageItem_Revoked );
			mapItems.RemoveAt( nIndex );
		}
		else
		{
			mapItems.Insert( audit.m_ulItemID, &audit );
		}
	}

	// anything left in the map should be an unmatched grant
	FOR_EACH_MAP_FAST( mapItems, nItem )
	{
		const CEconUserSession::SessionItemAudit_t * pAudit = mapItems[nItem];
		Assert( pAudit->m_eAction == k_EItemActionPackageItem );
		vecAudit.AddToTail( pAudit );
	}
}

// -----------------------------------------------------------------------------------------
// Purpose: Adds package item grants to the SQL transaction	and the list of items to add.
// -----------------------------------------------------------------------------------------
void CEconPackageItem::GrantItems( CEconItemFactory *pFactory, CEconUserSession *pSession, CSQLAccess & sqlAccess, CUtlVector< CEconItem *> & vecItemsToAdd )
{
	CUtlVector< const CEconUserSession::SessionItemAudit_t * > vecAudit;
	FindUnmatchedGrants( pSession, vecAudit );

	// create every item that hasn't already dropped for this user
	FOR_EACH_VEC( m_vecTemplateItems, nItem )
	{
		CEconItem *pTemplate = m_vecTemplateItems[nItem];

		uint32 unData = (uint32)pTemplate->GetItemID();

		// see if we have a create for this item already
		// We can't use the list in the session because we need to discount any item
		// that has been created and then revoked.
		bool bFound = false;
		FOR_EACH_VEC( vecAudit, nAudit )
		{
			if( vecAudit[nAudit]->m_unData == unData )
			{
				bFound = true;
				break;
			}
		}

		// if they've already got one, they don't need another
		if( bFound )
			continue;

		// create a new item and add it to the transaction and list of objects
		CEconItem *pNewItem = new CEconItem();
		*pNewItem = *pTemplate;
		uint64 ulNewItemID = pFactory->GetNextID();
		pNewItem->SetOriginalID( ulNewItemID );
		pNewItem->SetItemID( ulNewItemID );
		pNewItem->SetAccountID( pSession->GetSteamID().GetAccountID() );
		pNewItem->SetOrigin( kEconItemOrigin_PackageItem );
		pNewItem->SetInventoryToken( GetUnacknowledgedPositionFor(UNACK_ITEM_PROMOTION) );

		pNewItem->BYieldingAddInsertToTransaction( sqlAccess );
		YieldingAddAuditRecord( &sqlAccess, pNewItem, pSession->GetSteamID().GetAccountID(), k_EItemActionPackageItem, unData );
		vecItemsToAdd.AddToTail( pNewItem );
	}

}


// -----------------------------------------------------------------------------------------
// Purpose: Adds package item grants to the SQL transaction	and the list of items to add.
// -----------------------------------------------------------------------------------------
EResult CEconPackageItem::GrantItemsForCDKey( CEconItemFactory *pFactory, const CSteamID & steamID, uint64 ulPaymentID, GCSDK::CSQLAccess & sqlAccess, CUtlVector< CEconItem * > & vecItemsToAdd )
{
	// create every item that hasn't already dropped for this user
	FOR_EACH_VEC( m_vecTemplateItems, nItem )
	{
		CEconItem *pTemplate = m_vecTemplateItems[nItem];

		uint32 unData = (uint32)pTemplate->GetItemID();

		// create a new item and add it to the transaction and list of objects
		CEconItem *pNewItem = new CEconItem();
		*pNewItem = *pTemplate;
		pNewItem->SetItemID( pFactory->GetNextID() );
		pNewItem->SetAccountID( steamID.GetAccountID() );
		pNewItem->SetOrigin( kEconItemOrigin_PackageItem );
		pNewItem->SetInventoryToken( GetUnacknowledgedPositionFor(UNACK_ITEM_PROMOTION) );

		pNewItem->BYieldingAddInsertToTransaction( sqlAccess );
		YieldingAddAuditRecord( &sqlAccess, pNewItem, steamID.GetAccountID(), k_EItemActionCDKeyGrant, unData );
		vecItemsToAdd.AddToTail( pNewItem );

		CSchCDKeyGrant schGrant;
		schGrant.m_ulPaymentID = ulPaymentID;
		schGrant.m_ulItemID = pNewItem->GetItemID();
		sqlAccess.BYieldingInsertRecord( &schGrant );
	}

	return k_EResultOK;
}


// -----------------------------------------------------------------------------------------
// Purpose: Adds package item grants to the SQL transaction	and the list of items to add.
// -----------------------------------------------------------------------------------------
void CEconPackageItem::RevokeItems( CEconUserSession *pSession, CSQLAccess & sqlAccess, CUtlVector< CEconItem *> & vecItemsToRemove )
{
	CUtlVector< const CEconUserSession::SessionItemAudit_t * > vecAudit;
	FindUnmatchedGrants( pSession, vecAudit );

	// Remove every item that was granted for this package
	FOR_EACH_VEC( vecAudit, nItem )
	{
		const CEconUserSession::SessionItemAudit_t *pAudit = vecAudit[nItem];
		CEconItem lookupItem;
		lookupItem.SetItemID( pAudit->m_ulItemID );

		CEconItem *pItem = (CEconItem *)pSession->GetSOCache()->FindSharedObject( lookupItem );
		if( pItem )
		{
			pItem->BYieldingAddRemoveToTransaction( sqlAccess );
			YieldingAddAuditRecord( &sqlAccess, pItem, pSession->GetSteamID().GetAccountID(), k_EItemActionPackageItem_Revoked, pAudit->m_unData );
			vecItemsToRemove.AddToTail( pItem );
		}
	}
}

// ------------------------------------------------------
// Purpose: constructor
// ------------------------------------------------------
CEconPackageItemManager::CEconPackageItemManager()
: m_pFactory( NULL )
{

}

// ------------------------------------------------------
// Purpose: destructor
// ------------------------------------------------------
CEconPackageItemManager::~CEconPackageItemManager()
{
	m_vecPackages.PurgeAndDeleteElements();
}


// ------------------------------------------------------
// Purpose: Clean up some stuff that should be cleaned up
//			before static destructor time. (Specifically 
//			the template items.)
// ------------------------------------------------------
void CEconPackageItemManager::OnUninit( )
{
	m_vecPackages.PurgeAndDeleteElements();
}


// ------------------------------------------------------
// Purpose: Reads the promos from disk and loads the current
//			count handed out in each promo from the DB.
// ------------------------------------------------------
bool CEconPackageItemManager::BYieldingInit( CEconItemFactory *pFactory )
{
	m_pFactory = pFactory;
	const char *pchConfigFile;
	switch( GGCHost()->GetUniverse() )
	{
		case k_EUniversePublic:
			pchConfigFile = "scripts/items/unencrypted/packageitems_public.txt";
			break;
		case k_EUniverseBeta:
			pchConfigFile = "scripts/items/unencrypted/packageitems_beta.txt";
			break;
		default:
		case k_EUniverseInternal:
		case k_EUniverseDev:
			pchConfigFile = "scripts/items/unencrypted/packageitems_dev.txt";
			break;
	}

	KeyValuesAD pkvPackageItems( "packageitems" );
	bool bSuccess = true;
	CUtlVector< CUtlString > vecErrors;
	if ( !pkvPackageItems->LoadFromFile( g_pFullFileSystem, pchConfigFile, "GAME" ) )
	{
		vecErrors.AddToTail( "Unable to read the package items from packageitems.txt\n" );
		bSuccess = false;
	}
	else
	{
		FOR_EACH_TRUE_SUBKEY( pkvPackageItems, pkvPackageItem )
		{
			CEconPackageItem *pPackage = new CEconPackageItem();
			if( !pPackage->BParseKeyValues( pkvPackageItem, m_pFactory->GetSchema(), vecErrors ) )
			{
				vecErrors.AddToTail( CUtlString( CFmtStr( "Failed to parse promo %s\n", pkvPackageItem->GetName() ) ) );
				bSuccess = false;
			}

			// make sure there isn't a package with this ID already
			FOR_EACH_VEC( m_vecPackages, nPackage )
			{
				if( m_vecPackages[ nPackage ]->GetID() == pPackage->GetID() )
				{
					vecErrors.AddToTail( CUtlString( CFmtStr( "Attempting to add package %s at ID %d when package %s is already there\n", pPackage->GetName(), pPackage->GetID(), m_vecPackages[ nPackage ]->GetName() ) ) );
					bSuccess = false;
				}
			}
			m_vecPackages.AddToTail( pPackage );
		}
	}

	if( !bSuccess )
	{
		GGCBase()->PostAlert( k_EAlertTypeInfo, false, "PackageItemManager init failed", &vecErrors, true );
	}

	return bSuccess;
}


// ------------------------------------------------------
// Purpose: Reads the promos from disk and loads the current
//			count handed out in each promo from the DB.
// ------------------------------------------------------
void CEconPackageItemManager::YieldingGrantItems( CEconUserSession *pSession )
{
	CSQLAccess sqlAccess;

	// read this user's licenses from the AM
	CUtlVector<PackageLicense_t> vecLicenses;
	if( !GGCBase()->BYieldingGetAccountLicenses( pSession->GetSteamID(), vecLicenses ) )
	{
		EmitError( SPEW_PKGITEM, "Unable to read account licenses for %s. Skipping item grants\n", pSession->GetSteamID().Render() );
		return;
	}

	// if we didn't successfully load audit records for the user we'll have to award these items
	// next time they log in, because we have no clue what they've already earned
	if( !pSession->BReadAuditRecords() )
		return;

	sqlAccess.BBeginTransaction( "GrantPackageItems" );
	CUtlVector< CEconItem * > vecItemsToAdd, vecItemsToRemove;

	FOR_EACH_VEC( m_vecPackages, nPackage )
	{
		m_vecPackages[nPackage]->GrantOrRevokeItems( m_pFactory, pSession, vecLicenses, sqlAccess, vecItemsToAdd, vecItemsToRemove );
	}

	if( !vecItemsToAdd.Count() && !vecItemsToRemove.Count() )
	{
		sqlAccess.RollbackTransaction();
		EmitInfo( SPEW_PKGITEM, 4, 4, "Nothing to grant for %s\n", pSession->GetSteamID().Render() );
		return;
	}

	if( !sqlAccess.BCommitTransaction() )
	{
		EmitError( SPEW_PKGITEM, "Failed to commit %d grants and %d revokes for %s.\n", vecItemsToAdd.Count(), vecItemsToRemove.Count(), pSession->GetSteamID().Render() );
		vecItemsToAdd.PurgeAndDeleteElements();
		vecItemsToRemove.RemoveAll();
	}

	// remove all the removes
	FOR_EACH_VEC( vecItemsToRemove, nItem )
	{
		CEconItem *pItem = vecItemsToRemove[nItem];
		pSession->GetSOCache()->RemoveObject( *pItem );
		delete pItem;
	}
	vecItemsToRemove.RemoveAll();

	// add all the add
	FOR_EACH_VEC( vecItemsToAdd, nItem )
	{
		CEconItem *pItem = vecItemsToAdd[nItem];
		pSession->GetSOCache()->AddObject( pItem );
	}
	vecItemsToAdd.RemoveAll();
}


// -------------------------------------------------------------------------
// Purpose: Grant a package to a user based on the use of a CD key.
// -------------------------------------------------------------------------
EResult CEconPackageItemManager::YldGrantPackageForCDKey( CEconSharedObjectCache *pSOCache, uint64 ulPaymentID, const char *pchDescription, CUtlVector< uint64 > & vecAssetIDs )
{
	// does this package exist?
	CEconPackageItem *pPackage = FindPackageByName( pchDescription );
	if( !pPackage )
		return k_EResultNoMatch;


	CSQLAccess sqlAccess;
	CUtlVector< CEconItem * > vecItemsToAdd;
	sqlAccess.BBeginTransaction( "GrantPackageItems" );

	EResult eResult = pPackage->GrantItemsForCDKey( m_pFactory, pSOCache->GetOwner(), ulPaymentID, sqlAccess, vecItemsToAdd );
	bool bItemsAddedToCache = false;
	if( eResult == k_EResultOK )
	{
		if( sqlAccess.BCommitTransaction() )
		{
			FOR_EACH_VEC( vecItemsToAdd, nItem )
			{
				CEconItem *pItem = vecItemsToAdd[nItem];
				pSOCache->AddObject( pItem );
				vecAssetIDs.AddToTail( pItem->GetItemID() );
			}
			bItemsAddedToCache = true;
		}
	}
	else
	{
		sqlAccess.RollbackTransaction();
	}

	if( !bItemsAddedToCache )
	{
		vecItemsToAdd.PurgeAndDeleteElements();
	}

	return eResult;
}


// -------------------------------------------------------------------------
// Purpose: revokes a package from a user based on the use of a CD key.
// -------------------------------------------------------------------------
EResult CEconPackageItemManager::YldRevokePackageForCDKey( CEconSharedObjectCache *pSOCache, uint64 ulPaymentID, const char *pchDescription )
{
	// does this package exist?
	CEconPackageItem *pPackage = FindPackageByName( pchDescription );
	if( !pPackage )
		return k_EResultNoMatch;

	// read the grant table entries for this payment
	const char *pchQuery = "SELECT ia.ItemID, ia.Data FROM CDKeyGrant cg "
		"	INNER JOIN ItemAudit ia "
		"	ON cg.ItemID = ia.ItemID AND ia.Action = ? "
		"WHERE cg.PaymentID = ?";

	CSQLAccess sqlAccess;
	CUtlVector< CSchItemAudit > vecAudit;
	sqlAccess.AddBindParam( k_EItemActionCDKeyGrant );
	sqlAccess.AddBindParam( ulPaymentID );
	static CColumnSet csRead = CSET_2_COL( CSchItemAudit, k_iField_ulItemID, k_iField_unData );
	if( !sqlAccess.BYieldingReadRecordsWithQuery( &vecAudit, pchQuery, csRead ) )
	{
		return k_EResultInvalidState;
	}

	CSharedObjectTransaction soTxn( sqlAccess, "Revoke CDKey Grant" );

	FOR_EACH_VEC( vecAudit, nAudit )
	{
		const CSchItemAudit & schAudit = vecAudit[ nAudit ];
		uint32 unPackageID = schAudit.m_unData >> 16;

		if( unPackageID != pPackage->GetID() )
			continue;

		CEconItem *pItem = pSOCache->FindItem( schAudit.m_ulItemID );
		if( pItem )
		{
			soTxn.BRemoveObject( pSOCache, pItem );
			YieldingAddAuditRecord( &sqlAccess, pItem, pSOCache->GetOwner().GetAccountID(), k_EItemActionCDKeyRevoke, schAudit.m_unData );
		}
	}

	if( soTxn.BYieldingCommit( true ) )
		return k_EResultOK;
	else
		return k_EResultFail;
}


// ------------------------------------------------------
// Purpose: Returns the name of a package from its ID.
// ------------------------------------------------------
const char *CEconPackageItemManager::GetPackageName( uint32 unID ) const
{
	FOR_EACH_VEC( m_vecPackages, nPackage )
	{
		const CEconPackageItem *pPackage = m_vecPackages[ nPackage ];
		if( pPackage->GetID() == unID )
			return pPackage->GetName();
	}
	return NULL;
}


// ------------------------------------------------------
// Purpose: Searches for a package by name and returns it
// ------------------------------------------------------
CEconPackageItem *CEconPackageItemManager::FindPackageByName( const char *pchPackageName )
{
	FOR_EACH_VEC( m_vecPackages, nPackage )
	{
		CEconPackageItem *pPackage = m_vecPackages[ nPackage ];
		if( !Q_stricmp( pPackage->GetName(), pchPackageName ) )
			return pPackage;
	}

	return NULL;
}
