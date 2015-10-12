//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Contains code for the TF2 promo item system
//
//=============================================================================
#include "cbase.h"

#include "econ_promos.h"
#include "filesystem.h"

#include "gcsdk/accountdetails.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

// --------------------- CEconPromo ------------------------

// ------------------------------------------------------
// Purpose: Constructor
// ------------------------------------------------------
CEconPromo::CEconPromo()
: m_unItemsCreated( 0 )
{

}


// ------------------------------------------------------
// Purpose: destructor
// ------------------------------------------------------
CEconPromo::~CEconPromo()
{

}


// ------------------------------------------------------
// Purpose: Initializes the promo type from the provided
//			KeyValues block
// ------------------------------------------------------
bool CEconPromo::BParseKeyValues( KeyValues *pkvConfig, CEconItemSchema &pschema )
{
	KeyValues *pkvItemUploadData = pkvConfig->FindKey( "item", NULL );
	if( !pkvItemUploadData )
	{
		EmitError( SPEW_PROMO, "Unable to find an 'item' block for promo %s", pkvConfig->GetName() );
		return false;
	}

	CUtlVector< CUtlString > vecErrors;
	m_pItem = new CEconItem;
	if( !m_pItem->BDeserializeFromKV( pkvItemUploadData, pschema, &vecErrors, false ) )
	{
		EmitError( SPEW_PROMO, "Failed to parse 'item' block in promo %s", pkvConfig->GetName() );
		return false;
	}

	m_unKeyID = pkvConfig->GetInt( "webapi_key_id", 0 );
	m_unPromoID = Q_atoi( pkvConfig->GetName() );
	m_unMaxItems = pkvConfig->GetInt( "max_item_count", 0 );
	m_sName = pkvConfig->GetString( "name", "Unnamed" );
	m_unPromoIDToReplace = pkvConfig->GetInt( "promo_to_replace", 0 );
	m_bReplacementRequired = pkvConfig->GetInt( "replacement_required", 0 ) != 0;
	m_bGrantPremium = pkvConfig->GetInt( "grant_premium", 0 ) != 0;

	if ( pkvConfig->GetBool( "allow_free_accounts_to_trade", false ) )
	{
		m_pItem->SetFlag( kEconItemFlag_CanBeTradedByFreeAccounts );
	}

	m_lock.SetName( m_sName );

	return true;
}


// ------------------------------------------------------
// Purpose: Gives the lock to the current job. If the lock
//			is held by another job, wait until it's free
// ------------------------------------------------------
bool CEconPromo::BYieldingGetLock()
{
	// if the current job already has the lock, just return
	if( m_lock.GetJobLocking() == &GJobCur() )
		return true;

	return GJobCur().BYieldingAcquireLock( &m_lock );
}


// ------------------------------------------------------
// Purpose: Adds one to the item created count.  The current
//			job must have the promo lock before calling this
//			method
// ------------------------------------------------------
void CEconPromo::IncrementItemsCreated()
{
	AssertRunningJob();
	Assert( m_lock.GetJobLocking() == &GJobCur() );
	m_unItemsCreated++;
}


// ------------------------------------------------------
// Purpose: constructor
// ------------------------------------------------------
CEconPromoManager::CEconPromoManager()
: m_pFactory( NULL ), m_mapPromos( DefLessFunc( uint32 ) )
{

}

// ------------------------------------------------------
// Purpose: destructor
// ------------------------------------------------------
CEconPromoManager::~CEconPromoManager()
{
	FOR_EACH_MAP_FAST( m_mapPromos, nPromo )
	{
		delete m_mapPromos[nPromo];
	}
	m_mapPromos.Purge();
}

// ------------------------------------------------------
// Purpose: Reads the promos from disk and loads the current
//			count handed out in each promo from the DB.
// ------------------------------------------------------
bool CEconPromoManager::BYieldingInit( CEconItemFactory *pFactory )
{
	m_pFactory = pFactory;

	KeyValuesAD pkvPromos( "promos" );
	if ( !pkvPromos->LoadFromFile( g_pFullFileSystem, "scripts/items/unencrypted/promos.txt", "GAME" ) )
	{
		EmitError( SPEW_GC, "Unable to read the promos from promos.txt\n" );
		return false;
	}

	FOR_EACH_TRUE_SUBKEY( pkvPromos, pkvPromo )
	{
		CEconPromo *pPromo = new CEconPromo();
		if( !pPromo->BParseKeyValues( pkvPromo, m_pFactory->GetSchema() ) )
		{
			EmitError( SPEW_GC, "Failed to parse promo %s\n", pkvPromo->GetName() );
			delete pPromo;
			return false;
		}

		uint32 unPromoID = Q_atoi( pkvPromo->GetName() );
		m_mapPromos.Insert( unPromoID, pPromo );
	}

	const char *pchQuery = "SELECT PromoID, COUNT(*) "
		"FROM PromoItems "
		"GROUP BY PromoID ";

	CSQLAccess sqlAccess;
	if( !sqlAccess.BYieldingExecute( "LoadPromoTotals", pchQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read promo counts\n" );
		return false;
	}

	FOR_EACH_SQL_RESULT( sqlAccess, 0, record )
	{
		uint16 usPromoID;
		uint32 unCount;

		record.BGetUint16Value( 0, &usPromoID );
		record.BGetUint32Value( 1, &unCount );

		CEconPromo *pPromo = FindPromo( usPromoID );
		if( !pPromo )
		{
			EmitWarning( SPEW_GC, LOG_ALWAYS, "DB had promo count for promo %d, which isn't in the file\n", usPromoID );
		}
		else
		{
			pPromo->SetItemsCreated( unCount );
		}
	}

	return true;
}

CEconPromo *CEconPromoManager::FindPromo( uint32 unPromoID )
{
	int nIndex = m_mapPromos.Find( unPromoID );
	if( m_mapPromos.IsValidIndex( nIndex ) )
		return m_mapPromos[nIndex];
	else
		return NULL;
}



// -----------------------------------------------------------------------------
// Purpose: Gets a summary the status of each promo
// -----------------------------------------------------------------------------
class CJobWG_GetPromoSummary : public CGCWGEconJob
{
public:
	CJobWG_GetPromoSummary( CGCEcon *pGC ) : CGCWGEconJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};


bool CJobWG_GetPromoSummary::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	KeyValues *pkvPromos = pkvResponse->FindKey( "promos", true );

	CUtlMap< uint32, CEconPromo * > & mapPromos = GEconManager()->GetPromoManager().GetPromos();
	FOR_EACH_MAP( mapPromos, nPromo )
	{
		CEconPromo *pPromo = mapPromos[nPromo];

		KeyValues *pkvPromo = pkvPromos->CreateNewKey();
		pkvPromo->SetInt( "id", pPromo->GetPromoID() );
		pkvPromo->SetInt( "key_id", pPromo->GetKeyID() );
		pkvPromo->SetInt( "items_created", pPromo->GetItemsCreated() );
		pkvPromo->SetInt( "max_items", pPromo->GetMaxItems() );
		pkvPromo->SetString( "name", pPromo->GetName() );

		CEconItemDefinition *pDef = pPromo->GetItem() ? GEconManager()->GetItemSchema()->GetItemDefinition( pPromo->GetItem()->GetDefinitionIndex() ) : NULL;
		if ( pDef )
		{
			pkvPromo->SetString( "icon_url", pDef->GetIconURLSmall() );
			pkvPromo->SetString( "item_name", GGCEcon()->LocalizeToken( pDef->GetDefinitionName(), k_Lang_English ) );
		}
	}

	return true;
}

DECLARE_GCWG_JOB( CGCEcon, CJobWG_GetPromoSummary, "GetPromoSummary", k_EGCWebApiPriv_Support )
END_DECLARE_GCWG_JOB( CJobWG_GetPromoSummary);

//
// All APIs for item access
//
BEGIN_GCWEB_INTERFACE_BLOCK( ITFPromos )

DECLARE_GCWEBAPI_METHOD( "GrantItem", 1, k_EHTTPMethodPOST, "CTFGrantPromoItem", k_EWebApiPriv_Key )
	REQUIRED_GCWEBAPI_PARAM( "SteamID", k_EWebApiParamTypeUInt64, "The Steam ID to fetch items for" );
	REQUIRED_GCWEBAPI_PARAM( "PromoID", k_EWebApiParamTypeUInt32, "The promo ID to grant an item for" );
END_GCWEBAPI_METHOD()

DECLARE_GCWEBAPI_METHOD( "GetItemID", 1, k_EHTTPMethodGET, "CTFGetPromoItemID", k_EWebApiPriv_Key )
	REQUIRED_GCWEBAPI_PARAM( "SteamID", k_EWebApiParamTypeUInt64, "The Steam ID to fetch items for" );
	REQUIRED_GCWEBAPI_PARAM( "PromoID", k_EWebApiParamTypeUInt32, "The promo ID to grant an item for" );
END_GCWEBAPI_METHOD()

END_GCWEB_INTERFACE_BLOCK( ITFPromos )


//-----------------------------------------------------------------------------
// Purpose: WebAPI GrantItem handler class
//-----------------------------------------------------------------------------
class CTFGrantPromoItem : public CWebAPIJob
{
public:
	CTFGrantPromoItem( CGCEcon *pGC ) : m_pGCEcon( pGC ), CWebAPIJob( pGC ) {}
	virtual ~CTFGrantPromoItem() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "ITFPromos", "GrantItem" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGrantItemV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGrantItemV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

protected:
	CGCEcon *m_pGCEcon;
};


REG_WEBAPI_JOB( CGCEcon, CTFGrantPromoItem, "CTFGrantPromoItem", k_EServerTypeGC ) 


//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GrantItem
//-----------------------------------------------------------------------------
bool CTFGrantPromoItem::BYieldingHandleGrantItemV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	CSteamID steamID( pHTTPRequest->GetPOSTParamUInt64( "SteamID", 0 ) );
	if( !steamID.IsValid() )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode404NotFound );
		return true;
	}

	uint32 unPromoID = pHTTPRequest->GetPOSTParamUInt32( "PromoID", 0 );
	CEconPromo *pPromo = GEconManager()->GetPromoManager().FindPromo( unPromoID );
	if( !pPromo )
	{
		EmitError( SPEW_PROMO, "Request attempted to use PromoID %d, which is invalid\n", unPromoID );
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode404NotFound );
		return true;
	}

	if( m_webAPIKey.GetID() != pPromo->GetKeyID() )
	{
		EmitError( SPEW_PROMO, "Request attempted to use PromoID %d by key %d. Expecting key %d\n", unPromoID, m_webAPIKey.GetID(), pPromo->GetKeyID() );
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode401Unauthorized );
		return true;
	}

	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	// get the promo lock so only one of these jobs can perform the 
	// following checks at a time
	if( !pPromo->BYieldingGetLock() )
	{
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultLockingFailed );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "Failed to acquire promo lock." );
		return true;
	}

	// if all the items have been given out, we're done
	if( pPromo->GetItemsCreated() >= pPromo->GetMaxItems() )
	{
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultLimitExceeded );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( CFmtStr( "%d of %d items have been granted already", pPromo->GetItemsCreated(), pPromo->GetMaxItems() ) );
		return true;
	}

	CEconSharedObjectCache *pSOCache = m_pGCEcon->YieldingFindOrLoadEconSOCache( steamID );
	if( !pSOCache )
	{
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "Unable to load account" );
		return true;
	}

	// do all our DB work in a transaction
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "Grant Promo Item" );

	// if the promo has a promo item to replace, find that item
	CEconItem *pReplacedItem = NULL;
	if( pPromo->GetPromoIDToReplace() )
	{
		CEconPromo *pPromoToReplace = GEconManager()->GetPromoManager().FindPromo( pPromo->GetPromoIDToReplace() );
		if( !pPromoToReplace )
		{
			pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
			pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "Replacement Promo misconfigured" );
			return true;
		}
		
		CSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconItem::k_nTypeID, true );
		for( uint32 i=0; i<pTypeCache->GetCount(); i++ )
		{
			CEconItem *pTestItem = (CEconItem *)pTypeCache->GetObject( i );
			if( pTestItem->GetDefinitionIndex() == pPromoToReplace->GetItem()->GetDefinitionIndex() )
			{
				pReplacedItem = pTestItem;
				break;
			}
		}

		if( !pReplacedItem )
		{
			if( pPromoToReplace->IsReplacementRequired() )
			{
				pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
				pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "Item to replace not found" );
				return true;
			}
		}
		else
		{
			pReplacedItem->BYieldingAddRemoveToTransaction( sqlAccess );
			YieldingAddAuditRecord( &sqlAccess, pReplacedItem, steamID.GetAccountID(), k_EItemActionUpgradeThirdPartyPromo, pPromo->GetPromoID() );
		}
	}

	// make the item
	CEconItem *pItem = new CEconItem();
	if( !pItem )
	{
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultInvalidParam );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "Unable to create item" );
		return true;
	}
	*pItem = *pPromo->GetItem();
	pItem->SetItemID( GEconManager()->GetItemFactory().GetNextID() );
	pItem->SetAccountID( steamID.GetAccountID() );

	// if we have an item we're replacing, remember that item's fields
	if( pReplacedItem )
	{
		if( pReplacedItem->GetCustomName() )
			pItem->SetCustomName( pReplacedItem->GetCustomName() );
		if( pReplacedItem->GetCustomDesc() )
			pItem->SetCustomDesc( pReplacedItem->GetCustomDesc() );
		FOR_EACH_VEC( pReplacedItem->CustomAttributes(), nAttr )
		{
			const CEconItem::attribute_t & attr = pReplacedItem->CustomAttributes()[ nAttr ];
			pItem->AddOrSetCustomIntAttribute( attr.m_unDefinitionIndex, attr.m_value.asUint32 );
		}
	}

	// forget the SO cache. We don't have a lock on it, so it may or may not survive the yields below
	pSOCache = NULL;

	// record that this item came from a promo
	pItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_PROMOTION ) );
	pItem->SetOrigin( kEconItemOrigin_ThirdPartyPromotion );

	// make this guy own it
	pItem->SetAccountID( steamID.GetAccountID() );

	if( !pItem->BYieldingAddInsertToTransaction( sqlAccess ) )
	{
		sqlAccess.RollbackTransaction();
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "Unable to add item" );
		delete pItem;
		return true;
	}

	YieldingAddAuditRecord( &sqlAccess, pItem, steamID.GetAccountID(), k_EItemActionAwardThirdPartyPromo, pPromo->GetPromoID() );

	// add the promo record
	CSchPromoItems schPromoItem;
	schPromoItem.m_usPromoID = pPromo->GetPromoID();
	schPromoItem.m_ulItemID = pItem->GetItemID();
	sqlAccess.BYieldingInsertRecord( &schPromoItem );

	// commit the item and audit record
	if( !sqlAccess.BCommitTransaction() )
	{
		EmitError( SPEW_GC, "Failed to add item for %s for promo %d\n", steamID.Render(), pPromo->GetPromoID() );
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "Unable to add item grant" );
		delete pItem;
		return false;
	}


	pRoot->CreateChildObject( "item_id" )->SetUInt64Value( pItem->GetItemID() );
	pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultOK );

	pPromo->IncrementItemsCreated();

	// after we're all done with the create work, grab the SOCache again so we
	// can add the item
	pSOCache = m_pGCEcon->YieldingFindOrLoadEconSOCache( steamID );
	if( pSOCache )
	{
		// if loading the cache fails for some reason we'll just load the new item
		// the next time the GC restarts (or the user is loaded from the DB.)
		ADDOBJECT( pSOCache, pItem );
		if( pReplacedItem )
		{
			pSOCache->BDestroyObject( *pReplacedItem, false );
		}

		// if we're supposed to set the account premium, do that too
		if( pSOCache->GetIsFreeAccount() && pPromo->ShouldGrantPremium() )
		{
			extern bool BYieldingAddAppropriateFreeSubscription( CGCBase *, const CSteamID& );
			BYieldingAddAppropriateFreeSubscription( m_pGCEcon, pSOCache->GetOwner() );
		}
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: WebAPI GetPlayerItems handler class
//-----------------------------------------------------------------------------
class CTFGetPromoItemID : public CWebAPIJob
{
public:
	CTFGetPromoItemID( CGCEcon *pGC ) : m_pGCEcon( pGC ), CWebAPIJob( pGC ) {}
	virtual ~CTFGetPromoItemID() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "ITFPromos", "GetItemID" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGetItemIDV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetItemIDV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

protected:
	CGCEcon *m_pGCEcon;
};


REG_WEBAPI_JOB( CGCEcon, CTFGetPromoItemID, "CTFGetPromoItemID", k_EServerTypeGC ) 


//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GrantItem
//-----------------------------------------------------------------------------
bool CTFGetPromoItemID::BYieldingHandleGetItemIDV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	CSteamID steamID( pHTTPRequest->GetGETParamUInt64( "SteamID", 0 ) );
	if( !steamID.IsValid() )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode404NotFound );
		return true;
	}

	uint32 unPromoID = pHTTPRequest->GetGETParamUInt32( "PromoID", 0 );
	CEconPromo *pPromo = GEconManager()->GetPromoManager().FindPromo( unPromoID );
	if( !pPromo )
	{
		EmitError( SPEW_PROMO, "Request attempted to use PromoID %d, which is invalid\n", unPromoID );
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode404NotFound );
		return true;
	}

	if( m_webAPIKey.GetID() != pPromo->GetKeyID() )
	{
		EmitError( SPEW_PROMO, "Request attempted to use PromoID %d by key %d. Expecting key %d\n", unPromoID, m_webAPIKey.GetID(), pPromo->GetKeyID() );
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode401Unauthorized );
		return true;
	}

	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	CSQLAccess sqlAccess;
	CSchItemAudit schAudit;
	schAudit.m_unOwnerID = steamID.ConvertToUint64();
	schAudit.m_eAction = k_EItemActionAwardThirdPartyPromo;
	schAudit.m_unData = pPromo->GetPromoID();

	static CColumnSet csRead = CSET_1_COL( CSchItemAudit, k_iField_ulItemID );
	static CColumnSet csWhere = CSET_3_COL( CSchItemAudit, k_iField_unOwnerID, k_iField_eAction, k_iField_unData );

	if( sqlAccess.BYieldingReadRecordWithWhereColumns( &schAudit, csRead, csWhere ) )
	{
		pRoot->CreateChildObject( "item_id" )->SetUInt64Value( schAudit.m_ulItemID );
	}
	else
	{
		pRoot->CreateChildObject( "item_id" )->SetUInt64Value( INVALID_ITEM_ID );

	}
	pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultOK );

	return true;
}


#if defined( PORTAL2_PUZZLEMAKER )

BEGIN_GCWEB_INTERFACE_BLOCK( IP2Maps )

DECLARE_GCWEBAPI_METHOD( "GetMapCount", 1, k_EHTTPMethodGET, "CPortal2GetCommunityMapCount", k_EWebApiPriv_PublisherKeyOwnsApp )
	REQUIRED_GCWEBAPI_PARAM( "SteamID", k_EWebApiParamTypeUInt32, "Requester's Steam ID (-1 if unknown)" );	
END_GCWEBAPI_METHOD()

DECLARE_GCWEBAPI_METHOD( "GetMapList", 1, k_EHTTPMethodGET, "CPortal2GetCommunityMaps", k_EWebApiPriv_PublisherKeyOwnsApp )
	REQUIRED_GCWEBAPI_PARAM( "SteamID", k_EWebApiParamTypeUInt32, "Requester's Steam ID (-1 if unknown)" );	
	REQUIRED_GCWEBAPI_PARAM( "QuerySource", k_EWebApiParamTypeString, "Source for the query" );
	REQUIRED_GCWEBAPI_PARAM( "IncludeTags", k_EWebApiParamTypeString, "Include tags, comma delimited" );
	REQUIRED_GCWEBAPI_PARAM( "ExcludeTags", k_EWebApiParamTypeString, "Exclude tags, comma delimited" );
	REQUIRED_GCWEBAPI_PARAM( "StartResult", k_EWebApiParamTypeUInt32, "Beginning result number to start with" );
	REQUIRED_GCWEBAPI_PARAM( "NumResults", k_EWebApiParamTypeUInt32, "Number of results to return" );
	REQUIRED_GCWEBAPI_PARAM( "LimitResults", k_EWebApiParamTypeBool, "Limit the returns to only the maps owned by the caller" );
END_GCWEBAPI_METHOD()

DECLARE_GCWEBAPI_METHOD( "SubscribeToMap", 1, k_EHTTPMethodPOST, "CPortal2SubscribeToMap", k_EWebApiPriv_PublisherKeyOwnsApp )
	REQUIRED_GCWEBAPI_PARAM( "SteamID", k_EWebApiParamTypeUInt32, "Requester's Steam ID (-1 if unknown)" );	
	REQUIRED_GCWEBAPI_PARAM( "MapID", k_EWebApiParamTypeUInt32, "Map ID to subscribe to" );
END_GCWEBAPI_METHOD()

DECLARE_GCWEBAPI_METHOD( "GetMapDetails", 1, k_EHTTPMethodGET, "CPortal2GetCommunityMapDetails", k_EWebApiPriv_PublisherKeyOwnsApp )
	REQUIRED_GCWEBAPI_PARAM( "SteamID", k_EWebApiParamTypeUInt32, "Requester's Steam ID (-1 if unknown)" );	
	REQUIRED_GCWEBAPI_PARAM( "MapID", k_EWebApiParamTypeUInt32, "ID of the map in question" );
END_GCWEBAPI_METHOD()

DECLARE_GCWEBAPI_METHOD( "GetAuthorDetails", 1, k_EHTTPMethodGET, "CPortal2GetCommunityAuthorDetails", k_EWebApiPriv_PublisherKeyOwnsApp )
	REQUIRED_GCWEBAPI_PARAM( "SteamID", k_EWebApiParamTypeUInt32, "Requester's Steam ID (-1 if unknown)" );	
	REQUIRED_GCWEBAPI_PARAM( "AuthorID", k_EWebApiParamTypeUInt32, "Author's Steam ID" );
END_GCWEBAPI_METHOD()

DECLARE_GCWEBAPI_METHOD( "FollowAuthor", 1, k_EHTTPMethodPOST, "CPortal2FollowAuthor", k_EWebApiPriv_PublisherKeyOwnsApp )
	REQUIRED_GCWEBAPI_PARAM( "SteamID", k_EWebApiParamTypeUInt32, "Requester's Steam ID (-1 if unknown)" );	
	REQUIRED_GCWEBAPI_PARAM( "AuthorID", k_EWebApiParamTypeUInt32, "Author ID to follow" );
END_GCWEBAPI_METHOD()

DECLARE_GCWEBAPI_METHOD( "StopFollowingAuthor", 1, k_EHTTPMethodPOST, "CPortal2StopFollowingAuthor", k_EWebApiPriv_PublisherKeyOwnsApp )
	REQUIRED_GCWEBAPI_PARAM( "SteamID", k_EWebApiParamTypeUInt32, "Requester's Steam ID (-1 if unknown)" );	
	REQUIRED_GCWEBAPI_PARAM( "AuthorID", k_EWebApiParamTypeUInt32, "Author ID to stop following" );
END_GCWEBAPI_METHOD()

DECLARE_GCWEBAPI_METHOD( "GetFollowedAuthors", 1, k_EHTTPMethodPOST, "CPortal2GetFollowedAuthors", k_EWebApiPriv_PublisherKeyOwnsApp )
	REQUIRED_GCWEBAPI_PARAM( "SteamID", k_EWebApiParamTypeUInt32, "Requester's Steam ID (-1 if unknown)" );	
	REQUIRED_GCWEBAPI_PARAM( "Start", k_EWebApiParamTypeUInt32, "Starting row to return" );	
	REQUIRED_GCWEBAPI_PARAM( "Count", k_EWebApiParamTypeUInt32, "Number of results to return (0 if no limit)" );	
END_GCWEBAPI_METHOD()

END_GCWEB_INTERFACE_BLOCK( IP2Maps )

//-----------------------------------------------------------------------------
// Purpose: WebAPI GetPlayerItems handler class
//-----------------------------------------------------------------------------
class CPortal2GetCommunityMapCount : public CWebAPIJob
{
public:
	CPortal2GetCommunityMapCount( CGCEcon *pGC ) : m_pGCP2( pGC ), CWebAPIJob( pGC ) {}
	virtual ~CPortal2GetCommunityMapCount() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IP2Maps", "GetMapCount" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGetMapCountV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetMapCountV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

protected:
	CGCEcon *m_pGCP2;
};

REG_WEBAPI_JOB( CGCEcon, CPortal2GetCommunityMapCount, "CPortal2GetCommunityMapCount", k_EServerTypeGC ) 

//-----------------------------------------------------------------------------
// Purpose: Use a Web API call to gain a list of friends for a Steam user (returned as a vector of CSteam IDs)
//-----------------------------------------------------------------------------
bool BYieldingGetFriendListForUser( CSteamID &requesterID, CUtlVector<CSteamID> &resultIDs )
{
	// Setup our friends list API query
	CSteamAPIRequest apiReq( k_EHTTPMethodGET, "ISteamUser", "GetFriendList", 1 );
	CSteamID betaID = requesterID;
	if ( GGCHost()->GetUniverse() == k_EUniverseDev )
	{
		betaID.SetEUniverse( k_EUniverseBeta );
		apiReq.SetHostname( "api-beta.steampowered.com" );
	}
	apiReq.SetGETParamUInt64( "steamid", betaID.ConvertToUint64() );
	apiReq.SetGETParamString( "key", GGCBase()->GetSteamAPIKey() );
	apiReq.SetGETParamString( "relationship", "friend" );
	apiReq.SetGETParamString( "format", "json" );

	/*
	// Debug output
	CFmtStr1024	outputStr;
	outputStr.AppendFormat( "API Request: http://%s%s?", apiReq.GetHostname(), apiReq.GetURL() );
	CUtlVector<CHTTPRequestParam> &params = apiReq.GetGETParamVector();
	int i = 0;
	FOR_EACH_VEC( params, id )
	{
		outputStr.AppendFormat( "%s=%s", params[id].GetName(), params[id].ToString() );
		if ( i++ < (params.Count()-1) )
		{
			outputStr.Append( "&" );
		}
	}

	outputStr.Append( "\n" );
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, outputStr );
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Steam ID: %d\n", betaID.GetAccountID() );
	// Debug output END
	//
	*/

	CHTTPResponse apiResponse;
	if ( !GGCGameBase()->BYieldingSendHTTPRequest( &apiReq, &apiResponse ) )
	{
		EmitError( SPEW_GC, "Web call to %s did not get a response.\n", apiReq.GetURL() );
		return false;
	}

	// Check for an error code from the server
	if ( apiResponse.GetStatusCode() != k_EHTTPStatusCode200OK )
	{
		EmitError( SPEW_GC, "Web call to %s got failure code %d.\n", apiReq.GetURL(), apiResponse.GetStatusCode() );
		
		// try to give more info
		if ( apiResponse.GetBodyBuffer() )
		{
			CWebAPIValuesAD pResponse;
			pResponse.Take( CWebAPIValues::ParseJSON( *apiResponse.GetBodyBuffer() ) );
			if ( pResponse )
			{
				CWebAPIValues *pRoot = pResponse->GetFirstChild();
				if ( pRoot )
				{
					CUtlString strErrorValue;
					pRoot->GetChildStringValue( strErrorValue, "error", "<not found>" );
					EmitError( SPEW_GC, "Web call result code and error for %s: %d.\n", requesterID.Render(), pRoot->GetChildInt32Value( "result", k_EResultFail ), strErrorValue.Get() );
				}
			}
		}
		
		return false;
	}

	CWebAPIValuesAD pResponse;
	pResponse.Take( CWebAPIValues::ParseJSON( *apiResponse.GetBodyBuffer() ) );
	if( !pResponse )
	{
		EmitError( SPEW_GC, "Web call to %s for %s had JSON data that could not be parsed!\n", apiReq.GetURL() );
		return false;
	}

	CWebAPIValues *pResponseRoot = pResponse->GetFirstChild();
	if( !pResponseRoot )
	{
		EmitError( SPEW_GC, "Web call to %s had no root.\n", apiReq.GetURL() );
		return false;
	}

	// Pull the Web API response out into an easier to manage UTLVector version
	CWebAPIValues *pFriends = pResponseRoot->FindChild( "friends" );
	uint64 unFriendID;
	FOR_EACH_WEBAPI_CHILD( pFriends, pFriend )
	{
		unFriendID = pFriend->GetChildUInt64Value( "steamid" );
		resultIDs.AddToTail( CSteamID( unFriendID ) );
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GrantItem
//-----------------------------------------------------------------------------
bool CPortal2GetCommunityMapCount::BYieldingHandleGetMapCountV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	CSQLAccess sqlAccess;
	CFmtStr1024 sQuery;

	uint64 steamID = pHTTPRequest->GetGETParamUInt64( "SteamID", 0 );
	CSteamID requestID( steamID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	
	// ---------------------------------------------
	//  ALL maps
	// ---------------------------------------------

	sQuery = "SELECT COUNT(*) FROM CommunityMapInstance";

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "GetMapCount_AllCommunity", sQuery ) )
	{
		EmitError( SPEW_GC, "BYieldingHandleGetMapCountV001: Unable to query community maps database\n" );
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "No records match this criteria" );
		return true;
	}

	// Make sure we got something back from our query
	if ( sqlAccess.GetResultSetRowCount( 0 ) == 0 )
	{
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "No records match this criteria" );
		return true;
	}

	CSQLRecord record = sqlAccess.GetResultRecord( 0, 0 );
	uint32 unCount;
	record.BGetUint32Value( 0, &unCount );

	// Return the count of all maps in the database
	pRoot->CreateChildObject( "all_count" )->SetInt32Value( unCount );

	// ---------------------------------------------
	//  TODO: Group's maps
	// ---------------------------------------------

	// steamapicontext->SteamFriends()->GetFriendCount( k_EFriendFlagClanMember );
	pRoot->CreateChildObject( "groups_count" )->SetStringValue( "--" );
	
	// ---------------------------------------------
	//  Friends' maps
	// ---------------------------------------------

	// Reset the count to zero, we still want to return a value even if we fail here
	unCount = 0;
	CUtlVector<CSteamID> friendIDs;
	if ( BYieldingGetFriendListForUser( requestID, friendIDs ) ) 
	{
		// Only query if we got a result back
		if ( friendIDs.Count() )
		{
			// Friends' maps
			sQuery = "SELECT COUNT(*)\n"\
					 "FROM CommunityMapInstance as CMI\n"\
					 "WHERE CMI.MapAuthorAccountID IN ( ";

			int i = 0;
			FOR_EACH_VEC( friendIDs, id )
			{
				sQuery.AppendFormat( "%d", friendIDs[id].GetAccountID() );
				if ( i++ < (friendIDs.Count()-1) )
				{
					sQuery.Append( ", " );
				}
			}

			// Finish off the IN() clause
			sQuery.Append( ")" );

			// Do our query 
			if ( !sqlAccess.BYieldingExecute( "GetMapCount_Friends", sQuery ) )
			{
				EmitError( SPEW_GC, "BYieldingHandleGetMapCountV001: Unable to query community maps database\n" );
				return false;
			}

			// Make sure we got something back from our query
			if ( sqlAccess.GetResultSetRowCount( 0 ) > 0 )
			{
				record = sqlAccess.GetResultRecord( 0, 0 );
				record.BGetUint32Value( 0, &unCount );
			}
		}
	}
	
	// Setup the root count
	pRoot->CreateChildObject( "friends_count" )->SetInt32Value( unCount );
	
	// ---------------------------------------------
	//  Following maps
	// ---------------------------------------------

	sQuery = "SELECT COUNT(*) "
			 "FROM CommunityMapFollowList "
			 "WHERE AuthorID = ?";

	sqlAccess.AddBindParam( steamID );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "GetMapCount_Following", sQuery ) )
	{
		EmitError( SPEW_GC, "BYieldingHandleGetMapCountV001: Unable to query community maps database\n" );
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "Unable to query map list." );
		return true;
	}

	// Make sure we got something back from our query
	unCount = 0;
	if ( sqlAccess.GetResultSetRowCount( 0 ) > 0 )
	{
		record = sqlAccess.GetResultRecord( 0, 0 );
		record.BGetUint32Value( 0, &unCount );
	}
	
	pRoot->CreateChildObject( "following_count" )->SetInt32Value( unCount );

	// ---------------------------------------------
	//  TODO: Recommended maps
	// ---------------------------------------------

	pRoot->CreateChildObject( "recommended_count" )->SetStringValue( "--" );

	// ---------------------------------------------
	//  TODO: New maps
	// ---------------------------------------------

	pRoot->CreateChildObject( "new_count" )->SetStringValue( "--" );

	// We're done, mark the request as successful
	pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultOK );

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: WebAPI GetPlayerItems handler class
//-----------------------------------------------------------------------------
class CPortal2GetCommunityMaps : public CWebAPIJob
{
public:
	CPortal2GetCommunityMaps( CGCEcon *pGC ) : m_pGCP2( pGC ), CWebAPIJob( pGC ) {}
	virtual ~CPortal2GetCommunityMaps() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IP2Maps", "GetMapList" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGetMapListV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetMapListV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

protected:
	CGCEcon *m_pGCP2;
};

REG_WEBAPI_JOB( CGCEcon, CPortal2GetCommunityMaps, "CPortal2GetCommunityMaps", k_EServerTypeGC ) 

//-----------------------------------------------------------------------------
// Purpose: Explode our passed in, delimited string back into a UtlVector of strings
//-----------------------------------------------------------------------------
bool ExplodeString( CUtlVector<CUtlString> &target, const char *lpszSource, const char *delimiters )
{
	if ( lpszSource == NULL )
		return false;

	// We need to explode this string apart based on its comma delimiting
	char *pszToken = strtok( (char *) lpszSource, delimiters );
	while ( pszToken != NULL )
	{
		target.AddToTail( pszToken );
		pszToken = strtok( NULL, delimiters );
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GrantItem
//-----------------------------------------------------------------------------
bool CPortal2GetCommunityMaps::BYieldingHandleGetMapListV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	// Deprecated -- jdw
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode404NotFound );
	return true;

	/*
	// Do a query
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	// Get our request params
	uint32 startResult = pHTTPRequest->GetGETParamUInt32( "StartResult", 0 );
	uint32 numResults = pHTTPRequest->GetGETParamUInt32( "NumResults", 0 );
	bool bLimitResults = pHTTPRequest->GetGETParamBool( "LimitResults", false );

	const char *lpszQuerySource = pHTTPRequest->GetGETParamString( "QuerySource", "" );
	const char *lpszIncludeTags = pHTTPRequest->GetGETParamString( "IncludeTags", "" );
	const char *lpszExcludeTags = pHTTPRequest->GetGETParamString( "ExcludeTags", "" );

	CUtlVector<CUtlString> vIncludeTags;
	ExplodeString( vIncludeTags, lpszIncludeTags, "," );

	CUtlVector<CUtlString> vExcludeTags;
	ExplodeString( vExcludeTags, lpszExcludeTags, "," );

	CSQLAccess sqlAccess;
	CFmtStr1024 sQuery;

	int nMinRow = ( startResult >= 0 ) ? startResult : 0;
	int nMaxRow = nMinRow + numResults;

	uint32 steamID = pHTTPRequest->GetGETParamUInt32( "SteamID", 0 );
	CSteamID requestID( steamID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );

	CUtlString queryStr = "";

	// ------------------------------------------
	//  Start the query off
	// ------------------------------------------

	if ( requestID.IsValid() ) 
	{
		// Bind to the ownership map to tell if we own it
		queryStr =	"SELECT RESULTS.MapID, MapName, MapAuthorAccountID, MapCreateDate, MapVoteUp, MapVoteDown, OCM.MapID, TotalRows\n";
	}
	else
	{
		// Dupe the MapID to simplify extracting the data below
		queryStr =	"SELECT RESULTS.MapID, MapName, MapAuthorAccountID, MapCreateDate, MapVoteUp, MapVoteDown, MapID, TotalRows\n";
	}

	// Main preamble
	queryStr +=	"FROM  (\n"\
				"SELECT ROW_NUMBER() OVER (ORDER BY MapID DESC) AS Row, COUNT(*) OVER () AS TotalRows, *\n"\
					"FROM (\n"\
						"SELECT * FROM CommunityMapInstance WHERE MapID IN (\n"\
						"SELECT MapID\n"\
						"FROM\n"\
							"(\n";
										
	// ------------------------------------------
	//  Add in the proper base query information
	// ------------------------------------------

	// NOTE: To pull from all maps in the database, we add no further filtering criteria here

	bool bIntersectionRequired = false;
	if ( V_stricmp( lpszQuerySource, "Groups" ) == 0 )
	{
		// TODO: Construct this query
	}
	else if ( V_stricmp( lpszQuerySource, "Friends" ) == 0 )
	{
		// Get a list of friends and add their maps as a necessary criteria
		CUtlVector<CSteamID> friendIDs;
		if ( BYieldingGetFriendListForUser( requestID, friendIDs ) ) 
		{
			// Only query if we got a result back
			if ( friendIDs.Count() )
			{
				// Friends' maps
				queryStr += "SELECT MapID FROM CommunityMapInstance as CMI\n"\
							"WHERE CMI.MapAuthorAccountID IN ( ";

				int i = 0;
				FOR_EACH_VEC( friendIDs, id )
				{
					CUtlString strFriendID;
					strFriendID.Format( "%d", friendIDs[id].GetAccountID() );
					if ( i++ < (friendIDs.Count()-1) )
					{
						strFriendID += ", ";
					}
					queryStr += strFriendID;
				}

				// Finish off the IN() clause
				queryStr += ")\n";

				bIntersectionRequired = true;
			}
		}
	}
	else if ( V_stricmp( lpszQuerySource, "Following" ) == 0 )
	{
		// Get a list of followers and add their maps as a necessary criteria
		CUtlString followerQuery;
		followerQuery.Format(	"SELECT MapID FROM CommunityMapInstance as CMI\n"\
								"JOIN CommunityMapFollowList as CMFL\n"\
								"ON CMI.MapAuthorAccountID = CMFL.AuthorID AND CMFL.FollowerID = %d\n", requestID.GetAccountID() );
		
		queryStr += followerQuery;
		bIntersectionRequired = true;
	}

	else if ( V_stricmp( lpszQuerySource, "Recommended" ) == 0 )
	{
		// TODO: Construct this query
	}
	else if ( V_stricmp( lpszQuerySource, "New" ) == 0 )
	{
		// TODO: Construct this query
	}
	
	if ( bIntersectionRequired )
	{
		// If we have other clauses, we'll need to INTERSECT the results
		if ( vIncludeTags.Count() > 0 )
		{
			queryStr += "INTERSECT\n";
		}
	}
	// ------------------------------------------
	//  Add in any includer tags we may have
	// ------------------------------------------

	if ( vIncludeTags.Count() > 0 ) 
	{
		for ( int i = 0; i < vIncludeTags.Count(); i++ )
		{
			CUtlString inclusionClause;
			inclusionClause.Format( "SELECT MapID FROM CommunityMapTagMap AS MT\n"\
									"JOIN CommunityMapTagDescription AS T ON T.ID = MT.TagID\n"\
									"WHERE (T.TagName = '%s')\n", vIncludeTags[i] );
				
			// If we're going to have another clause, we need an INTERSECT to connect them
			if ( (i+1) < vIncludeTags.Count() )
			{
				inclusionClause += "INTERSECT\n";
			}

			queryStr += inclusionClause;
		}
	}

	// Close the inner query
	queryStr += ") AS AND_RESULTS\n";

	// ------------------------------------------
	//  Add in any excluder tags we may have
	// ------------------------------------------
	
	if ( vExcludeTags.Count() > 0 )
	{
		queryStr += "EXCEPT\n"\
					"SELECT MT.MapID FROM App852.CommunityMapTagMap AS MT\n"\
					"JOIN CommunityMapTagDescription AS T ON T.ID = MT.TagID\n"\
					"WHERE T.TagName IN ( ";

		for ( int i = 0; i < vExcludeTags.Count(); i++ )
		{
			CUtlString exclusionClause;
			exclusionClause.Format( "'%s'", vExcludeTags[i] );

			// Add comma if we're going to have another addition
			if ( (i+1) < vExcludeTags.Count() )
			{
				exclusionClause += ", ";
			}

			queryStr += exclusionClause;
		}

		// Close the "IN" clause
		queryStr += ")\n";
	}

	// Add the trailer
	queryStr += ")\n) AS FILTERED_RESULTS\n"\
				") AS RESULTS\n";				
		
	// ------------------------------------------
	//  Add on a limiting clause if requested
	// ------------------------------------------
	
	if ( requestID.IsValid() )
	{
		CUtlString accountClause;
		accountClause.Format("LEFT JOIN OwnedCommunityMap AS OCM ON RESULTS.MapID = OCM.MapID AND OCM.AccountID = %d\n", steamID );
		queryStr += accountClause;
	}

	// ------------------------------------------
	//  Add the pagination clause
	// ------------------------------------------

	CUtlString betweenClause;
	betweenClause.Format( "WHERE Row BETWEEN %d AND %d\n", nMinRow, nMaxRow );

	// ------------------------------------------
	//  Add on a limiting clause if requested
	// ------------------------------------------
	
	if ( requestID.IsValid() && bLimitResults ) 
	{
		betweenClause += "AND OCM.AccountID = ?\n";
		sqlAccess.AddBindParam( steamID );
	}
		
	// Close the query
	queryStr += betweenClause;

	// ------------------------------------------
	//  Do the query 
	// ------------------------------------------

	if ( !sqlAccess.BYieldingExecute( "GetMapList", queryStr ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return false;
	}

	// Make sure we got something back from our query
	if ( sqlAccess.GetResultSetRowCount( 0 ) == 0 )
	{
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "No records match this criteria" );
		return true;
	}

	CWebAPIValues *pMaps = pRoot->CreateChildArray( "maps", "map" );

	uint32 nTotalResults = 0;

	// ------------------------------------------
	//  Now pull the relevant data out of the returned rows
	// ------------------------------------------

	FOR_EACH_SQL_RESULT( sqlAccess, 0, record )
	{
		uint32 unMapID, unOwnedMapID, unSteamID, unTimestamp,unVoteUp, unVoteDown;
		const char *pMapName;

		// Get the data back out of the record
		record.BGetUint32Value( 0, &unMapID );
		record.BGetStringValue( 1, &pMapName );
		record.BGetUint32Value( 2, &unSteamID );
		record.BGetUint32Value( 3, &unTimestamp );
		record.BGetUint32Value( 4, &unVoteUp );
		record.BGetUint32Value( 5, &unVoteDown );
		record.BGetUint32Value( 6, &unOwnedMapID );
		record.BGetUint32Value( 7, &nTotalResults );

		bool bMapOwned = ( unOwnedMapID != 0 && requestID.IsValid() );

		// Add a sub-array to hold all this map's information
		CWebAPIValues *pMapItem = pMaps->AddChildObjectToArray();
		pMapItem->CreateChildObject( "map_id" )->SetUInt32Value( unMapID );
		pMapItem->CreateChildObject( "map_name" )->SetStringValue( pMapName );
		pMapItem->CreateChildObject( "map_created" )->SetStringValue( CRTime::Render( RTime32( unTimestamp ) ) );
		pMapItem->CreateChildObject( "map_vote_up" )->SetUInt32Value( unVoteUp );
		pMapItem->CreateChildObject( "map_vote_down" )->SetUInt32Value( unVoteDown );
		
		// Get extra details about the map author
		CSteamID authorID( unSteamID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		CAccountDetails *pAuthorDetails = GGCGameBase()->YieldingGetAccountDetails( authorID );
		if( pAuthorDetails )
		{
			pMapItem->CreateChildObject( "map_author" )->SetStringValue( pAuthorDetails->GetAccountName() );
		}
		else
		{
			pMapItem->CreateChildObject( "map_author" )->SetStringValue( CFmtStr( "Unknown %s", authorID.Render() ) );
		}		

		// Now, cross-reference the map's ID with what this user owns
		pMapItem->CreateChildObject( "map_owned" )->SetBoolValue( bMapOwned );
	}

	// Total number of items we're returning to the querier
	pRoot->CreateChildObject( "totalReturned" )->SetInt32Value( sqlAccess.GetResultSetRowCount( 0 ) );

	// Total results, outside the paginated returns
	pRoot->CreateChildObject( "totalResults" )->SetInt32Value( nTotalResults );

	// We're done, mark the request as successful
	pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultOK );

	return true;
	*/
}

//-----------------------------------------------------------------------------
// Purpose: WebAPI GrantItem handler class
//-----------------------------------------------------------------------------
class CPortal2SubscribeToMap : public CWebAPIJob
{
public:
	CPortal2SubscribeToMap( CGCEcon *pGC ) : m_pGCP2( pGC ), CWebAPIJob( pGC ) {}
	virtual ~CPortal2SubscribeToMap() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IP2Maps", "SubscribeToMap" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleSubscribeToMapV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleSubscribeToMapV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

protected:
	CGCEcon *m_pGCP2;
};

REG_WEBAPI_JOB( CGCEcon, CPortal2SubscribeToMap, "CPortal2SubscribeToMap", k_EServerTypeGC ) 

//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GrantItem
//-----------------------------------------------------------------------------
bool CPortal2SubscribeToMap::BYieldingHandleSubscribeToMapV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	CSteamID steamID( pHTTPRequest->GetPOSTParamUInt32( "SteamID", 0 ), GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	if( !steamID.IsValid() )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode404NotFound );
		return true;
	}

	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	uint64 unTargetMapID = pHTTPRequest->GetPOSTParamUInt64( "MapID", 0 );

	// Setup our friends list API query
	CSteamAPIRequest apiReq( k_EHTTPMethodPOST, "ISteamRemoteStorage", "SubscribePublishedFile", 1 );
	CSteamID betaID = steamID;
	if ( GGCHost()->GetUniverse() == k_EUniverseDev )
	{
		betaID.SetEUniverse( k_EUniverseBeta );
		apiReq.SetHostname( "api-beta.steampowered.com" );
	}

	// Setup our parameters to send up
	apiReq.SetPOSTParamUInt64( "steamid", betaID.ConvertToUint64() );
	apiReq.SetPOSTParamString( "key", GGCBase()->GetSteamAPIKey() );
	apiReq.SetPOSTParamInt32( "appid", GGCBase()->GetAppID() );
	apiReq.SetPOSTParamUInt64( "publishedfileid", unTargetMapID );

	CHTTPResponse apiResponse;
	if ( !GGCGameBase()->BYieldingSendHTTPRequest( &apiReq, &apiResponse ) )
	{
		EmitError( SPEW_GC, "Web call to %s did not get a response.\n", apiReq.GetURL() );
		return false;
	}

	// Check for an error code from the server
	if ( apiResponse.GetStatusCode() != k_EHTTPStatusCode200OK )
	{
		EmitError( SPEW_GC, "Web call to %s got failure code %d.\n", apiReq.GetURL(), apiResponse.GetStatusCode() );
		
		// try to give more info
		if ( apiResponse.GetBodyBuffer() )
		{
			CWebAPIValuesAD pResponse;
			pResponse.Take( CWebAPIValues::ParseJSON( *apiResponse.GetBodyBuffer() ) );
			if ( pResponse )
			{
				CWebAPIValues *pRoot = pResponse->GetFirstChild();
				if ( pRoot )
				{
					CUtlString strErrorValue;
					pRoot->GetChildStringValue( strErrorValue, "error", "<not found>" );
					EmitError( SPEW_GC, "Web call result code and error for %s: %d.\n", steamID.Render(), pRoot->GetChildInt32Value( "result", k_EResultFail ), strErrorValue.Get() );
				}
			}
		}
		
		return false;
	}

	// We're done, mark the request as successful
	pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultOK );

	// Send a message down to the client that something has been updated
	GCSDK::CGCMsg<MsgGCCommunityMapSubscribeResponse_t> msg_response( k_EMsgGCCommunityMapSubscribeResponse );
	msg_response.Body().m_unMapID = unTargetMapID;
	GGCEcon()->BSendGCMsgToClient( steamID, msg_response );

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: WebAPI GetPlayerItems handler class
//-----------------------------------------------------------------------------
class CPortal2GetCommunityMapDetails : public CWebAPIJob
{
public:
	CPortal2GetCommunityMapDetails( CGCEcon *pGC ) : m_pGCP2( pGC ), CWebAPIJob( pGC ) {}
	virtual ~CPortal2GetCommunityMapDetails() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IP2Maps", "GetMapDetails" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGetMapDetailsV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetMapDetailsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

protected:
	CGCEcon *m_pGCP2;
};

REG_WEBAPI_JOB( CGCEcon, CPortal2GetCommunityMapDetails, "CPortal2GetCommunityMapDetails", k_EServerTypeGC ) 

//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GrantItem
//-----------------------------------------------------------------------------
bool CPortal2GetCommunityMapDetails::BYieldingHandleGetMapDetailsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	// Deprecated -- jdw
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode404NotFound );
	return true;

	/*
	CSQLAccess sqlAccess;
	CFmtStr1024 sQuery;

	uint32 unMapID = pHTTPRequest->GetGETParamUInt32( "MapID", 0 );
	uint32 steamID = pHTTPRequest->GetGETParamUInt32( "SteamID", 0 );
	CSteamID requestID( steamID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );

	if ( requestID.IsValid() )
	{
		sQuery =	"SELECT OCM.MapID, MapName, MapAuthorAccountID, MapCreateDate, MapVoteUp, MapVoteDown, MapDesc\n"
					"FROM CommunityMapInstance AS CMI\n"
					"LEFT JOIN OwnedCommunityMap AS OCM\n"
					"ON OCM.MapID = CMI.MapID AND OCM.AccountID = ?\n"
					"WHERE CMI.MapID = ?";
 
		sqlAccess.AddBindParam( steamID );
	}
	else
	{
		// Just get any map from the list
		sQuery =	"SELECT MapID, MapName, MapAuthorAccountID, MapCreateDate, MapVoteUp, MapVoteDown, MapDesc\n"
					"FROM CommunityMapInstance AS CMI\n"
					"WHERE CMI.MapID = ?";
	}

	// We always query for the map ID
	sqlAccess.AddBindParam( unMapID );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "GetMapDetails", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return false;
	}

	// Make sure we got something back from our query
	if ( sqlAccess.GetResultSetRowCount( 0 ) == 0 )
	{
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "No records match this criteria" );
		return true;
	}

	CSQLRecord record = sqlAccess.GetResultRecord( 0, 0 );

	uint32 unOwnedMapID, unSteamID, unTimestamp,unVoteUp, unVoteDown;
	const char *pMapName, *pMapDesc;

	// Get the data back out of the record
	record.BGetUint32Value( 0, &unOwnedMapID );
	record.BGetStringValue( 1, &pMapName );
	record.BGetUint32Value( 2, &unSteamID );
	record.BGetUint32Value( 3, &unTimestamp );
	record.BGetUint32Value( 4, &unVoteUp );
	record.BGetUint32Value( 5, &unVoteDown );
	record.BGetStringValue( 6, &pMapDesc );

	// Misc data
	pRoot->CreateChildObject( "map_name" )->SetStringValue( pMapName );
	pRoot->CreateChildObject( "map_desc" )->SetStringValue( pMapDesc );
	pRoot->CreateChildObject( "map_created" )->SetStringValue( CRTime::Render( RTime32( unTimestamp ) ) );

	// Vote data
	pRoot->CreateChildObject( "map_vote_up" )->SetUInt32Value( unVoteUp );
	pRoot->CreateChildObject( "map_vote_down" )->SetUInt32Value( unVoteDown );
	
	// Mark whether we own this map or not
	bool bMapOwned = ( unOwnedMapID != 0 && requestID.IsValid() );
	pRoot->CreateChildObject( "map_owned" )->SetBoolValue( bMapOwned );

	// Get extra details about the map author
	CSteamID authorID( unSteamID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	CAccountDetails *pAuthorDetails = GGCGameBase()->YieldingGetAccountDetails( authorID );
	if( pAuthorDetails )
	{
		pRoot->CreateChildObject( "map_author" )->SetStringValue( pAuthorDetails->GetAccountName() );
	}
	else
	{
		pRoot->CreateChildObject( "map_author" )->SetStringValue( CFmtStr( "Unknown %s", authorID.Render() ) );
	
	}		

	// Steam ID
	pRoot->CreateChildObject( "map_author_id" )->SetUInt32Value( authorID.GetAccountID() );

	//
	// Query as well for the tags applied to the chamber
	//

	sQuery ="SELECT TD.TagName\n"
			"FROM CommunityMapTagMap AS TM\n"
			"JOIN CommunityMapTagDescription AS TD\n"
			"ON TM.TagID = TD.ID\n"
			"WHERE TM.MapID = ?";

	// We always query for the map ID
	sqlAccess.AddBindParam( unMapID );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "GetMapDetails_Tags", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return false;
	}

	// Make sure we got something back from our query
	if ( sqlAccess.GetResultSetRowCount( 0 ) == 0 )
	{
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "No records match this criteria" );
		return true;
	}

	// Create a sub-array to hold our tags
	CWebAPIValues *pTags = pRoot->CreateChildArray( "tags", "tag" );

	// Add all the applicable tags into our return set
	FOR_EACH_SQL_RESULT( sqlAccess, 0, record )
	{
		CWebAPIValues *pTagItem = pTags->AddChildObjectToArray();
		const char *pTagName;
		record.BGetStringValue( 0, &pTagName );
		pTagItem->CreateChildObject( "name" )->SetStringValue( pTagName );
	}
	
	// We're done, mark the request as successful
	pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultOK );
	return true;
	*/
}

//-----------------------------------------------------------------------------
// Purpose: WebAPI GetPlayerItems handler class
//-----------------------------------------------------------------------------
class CPortal2GetCommunityAuthorDetails : public CWebAPIJob
{
public:
	CPortal2GetCommunityAuthorDetails( CGCEcon *pGC ) : m_pGCP2( pGC ), CWebAPIJob( pGC ) {}
	virtual ~CPortal2GetCommunityAuthorDetails() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IP2Maps", "GetAuthorDetails" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGetAuthorDetailsV001 )
		END_WEBAPI_JOB_VERSION_ADAPTERS()

		bool BYieldingHandleGetAuthorDetailsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

protected:
	CGCEcon *m_pGCP2;
};

REG_WEBAPI_JOB( CGCEcon, CPortal2GetCommunityAuthorDetails, "CPortal2GetCommunityAuthorDetails", k_EServerTypeGC ) 

	//-----------------------------------------------------------------------------
	// Purpose: Handler for v001 of GrantItem
	//-----------------------------------------------------------------------------
bool CPortal2GetCommunityAuthorDetails::BYieldingHandleGetAuthorDetailsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	// Do a query
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	uint32 unAuthorID = pHTTPRequest->GetGETParamUInt32( "AuthorID", 0 );
	CSteamID authorID( unAuthorID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	uint32 unSteamID = pHTTPRequest->GetGETParamUInt32( "SteamID", 0 );
	CSteamID requesterID( unSteamID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );

	// Give the name back
	CAccountDetails *pAuthorDetails = GGCGameBase()->YieldingGetAccountDetails( authorID );
	if( pAuthorDetails )
	{
		pRoot->CreateChildObject( "author_name" )->SetStringValue( pAuthorDetails->GetPersonaName() );
	}
	else
	{
		pRoot->CreateChildObject( "author_name" )->SetStringValue( CFmtStr( "Unknown %s", authorID.Render() ) );
	}		

	CSQLAccess sqlAccess;

	// Query for all our followers
	const char *sQuery =	"SELECT TotalFollowers, FollowerID "
							"FROM ( "
								"SELECT COUNT(*) OVER () AS TotalFollowers, FollowerID "
								"FROM CommunityMapFollowList "
								"WHERE AuthorID = ? "
								"GROUP BY FollowerID "
							") AS RESULTS";

	sqlAccess.AddBindParam( unAuthorID );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "GetAuthorDetails_Followers", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return false;
	}

	uint32 unFollowerID = 0;
	uint32 unNumFollowers = 0;

	// Create a sub-array to hold our tags
	CWebAPIValues *pFollowers = pRoot->CreateChildArray( "followers", "follower" );

	// Pull out all of our followers
	FOR_EACH_SQL_RESULT( sqlAccess, 0, record )
	{
		CWebAPIValues *pFollowerItem = pFollowers->AddChildObjectToArray();
		record.BGetUint32Value( 0, &unNumFollowers );
		record.BGetUint32Value( 1, &unFollowerID );
		pFollowerItem->SetUInt32Value( unFollowerID );
	}

	// Return our total followers
	pRoot->CreateChildObject( "author_num_followers" )->SetInt32Value( unNumFollowers );

	// We're done, mark the request as successful
	pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultOK );
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: WebAPI GrantItem handler class
//-----------------------------------------------------------------------------
class CPortal2FollowAuthor: public CWebAPIJob
{
public:
	CPortal2FollowAuthor( CGCEcon *pGC ) : m_pGCP2( pGC ), CWebAPIJob( pGC ) {}
	virtual ~CPortal2FollowAuthor() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IP2Maps", "FollowAuthor" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleFollowAuthorV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleFollowAuthorV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

protected:
	CGCEcon *m_pGCP2;
};

REG_WEBAPI_JOB( CGCEcon, CPortal2FollowAuthor, "CPortal2FollowAuthor", k_EServerTypeGC ) 

	//-----------------------------------------------------------------------------
	// Purpose: Handler for v001 of GrantItem
	//-----------------------------------------------------------------------------
bool CPortal2FollowAuthor::BYieldingHandleFollowAuthorV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	CSteamID steamID( pHTTPRequest->GetPOSTParamUInt32( "SteamID", 0 ), GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	if( !steamID.IsValid() )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode404NotFound );
		return true;
	}

	CSteamID authorID( pHTTPRequest->GetPOSTParamUInt32( "AuthorID", 0 ), GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	if( !authorID.IsValid() )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode404NotFound );
		return true;
	}

	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	CSQLAccess sqlAccess;
	CFmtStr1024 sQuery;
	sQuery.sprintf( "SELECT *\n"
					"FROM CommunityMapFollowList\n"
					"WHERE FollowerID = %d AND AuthorID = %d", steamID.GetAccountID(), authorID.GetAccountID() );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "FollowAuthor", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return false;
	}

	// Make sure we got something back from our query
	if ( sqlAccess.GetResultSetRowCount( 0 ) != 0 )
	{
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "Already following this author." );
		return true;
	}

	// Add the new row to the database
	// Add the ownership of this map to the caller
	CSchCommunityMapFollowList schFollowList;
	schFollowList.m_unAuthorID = authorID.GetAccountID();
	schFollowList.m_unFollowerID = steamID.GetAccountID();

	// Add the record
	if ( !sqlAccess.BYieldingInsertRecord( &schFollowList ) )
	{
		EmitError( SPEW_GC, "Failed to follow author!\n" );
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "Unable to follow author!" );
		return false;
	}

	// We're done, mark the request as successful
	pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultOK );
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: WebAPI GrantItem handler class
//-----------------------------------------------------------------------------
class CPortal2StopFollowingAuthor: public CWebAPIJob
{
public:
	CPortal2StopFollowingAuthor( CGCEcon *pGC ) : m_pGCP2( pGC ), CWebAPIJob( pGC ) {}
	virtual ~CPortal2StopFollowingAuthor() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IP2Maps", "StopFollowingAuthor" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleStopFollowingAuthorV001 )
		END_WEBAPI_JOB_VERSION_ADAPTERS()

		bool BYieldingHandleStopFollowingAuthorV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

protected:
	CGCEcon *m_pGCP2;
};

REG_WEBAPI_JOB( CGCEcon, CPortal2StopFollowingAuthor, "CPortal2StopFollowingAuthor", k_EServerTypeGC ) 

//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GrantItem
//-----------------------------------------------------------------------------
bool CPortal2StopFollowingAuthor::BYieldingHandleStopFollowingAuthorV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	CSteamID steamID( pHTTPRequest->GetPOSTParamUInt32( "SteamID", 0 ), GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	if( !steamID.IsValid() )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode404NotFound );
		return true;
	}

	CSteamID authorID( pHTTPRequest->GetPOSTParamUInt32( "AuthorID", 0 ), GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	if( !authorID.IsValid() )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode404NotFound );
		return true;
	}

	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	CSchCommunityMapFollowList schFollowList;
	schFollowList.m_unAuthorID = authorID.GetAccountID();
	schFollowList.m_unFollowerID = steamID.GetAccountID();

	// Delete the row for this user / author combination
	CSQLAccess sqlAccess;
	if ( !sqlAccess.BYieldingDeleteRecord( schFollowList, CSET_2_COL( CSchCommunityMapFollowList, k_iField_unAuthorID, k_iField_unFollowerID ) ) )
	{
		EmitError( SPEW_GC, "Failed to stop following author!\n" );
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "Unable to follow author" );
		return false;
	}

	// We're done, mark the request as successful
	pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultOK );
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Collects Steam IDs for followed authors
//-----------------------------------------------------------------------------
class CPortal2GetFollowedAuthors: public CWebAPIJob
{
public:
	CPortal2GetFollowedAuthors( CGCEcon *pGC ) : m_pGCP2( pGC ), CWebAPIJob( pGC ) {}
	virtual ~CPortal2GetFollowedAuthors() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IP2Maps", "GetFollowedAuthors" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGetFollowedAuthorsV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetFollowedAuthorsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

protected:
	CGCEcon *m_pGCP2;
};

REG_WEBAPI_JOB( CGCEcon, CPortal2GetFollowedAuthors, "CPortal2GetFollowedAuthors", k_EServerTypeGC ) 

//-----------------------------------------------------------------------------
// Purpose: Return a list of authors the requester is following
//-----------------------------------------------------------------------------
bool CPortal2GetFollowedAuthors::BYieldingHandleGetFollowedAuthorsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	CSteamID steamID( pHTTPRequest->GetPOSTParamUInt32( "SteamID", 0 ), GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	if( !steamID.IsValid() )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode404NotFound );
		return true;
	}

	// Get our offset information for this call
	uint32 nStart = pHTTPRequest->GetPOSTParamUInt32( "Start", 0 );
	uint32 nCount = pHTTPRequest->GetPOSTParamUInt32( "Count", 150 );

	pAPIResponse->SetStatusCode( k_EHTTPStatusCode404NotFound );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	// Query for all the authors being followed by this user
	CUtlVector< CSchCommunityMapFollowList > vecFollowList;
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( steamID.GetAccountID() );
	sqlAccess.AddBindParam( nStart );
	sqlAccess.AddBindParam( nStart+nCount );
	
	const char *lpszQuery = "SELECT AuthorID "
							"FROM  ( "
							"SELECT AuthorID, ROW_NUMBER() OVER (ORDER BY AuthorID ASC) AS Row "
								"FROM CommunityMapFollowList WHERE FollowerID = ? "
							") AS RESULTS "
							"WHERE Row BETWEEN ? AND ?";

	sqlAccess.BYieldingReadRecordsWithQuery( &vecFollowList, lpszQuery, CSET_1_COL( CSchCommunityMapFollowList, k_iField_unAuthorID ) );

	pRoot->CreateChildObject( "resultcount" )->SetInt32Value( vecFollowList.Count() );

	if ( vecFollowList.Count() > 0 )
	{
		CFmtStr1024 sResultSet;
		FOR_EACH_VEC( vecFollowList, i )
		{
			CSteamID steamID( vecFollowList[i].m_unAuthorID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
			sResultSet.AppendFormat( "%llu", steamID.ConvertToUint64() );
			if ( i < vecFollowList.Count()-1 )
			{
				sResultSet.Append( "," );
			}
		}

		// Return the followed authors, separated by a 
		pRoot->CreateChildObject( "followedauthors" )->SetStringValue( sResultSet );
	}
	
	// We're done, mark the request as successful
	pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultOK );
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );

	return true;
}

#endif // PORTAL2_PUZZLEMAKER