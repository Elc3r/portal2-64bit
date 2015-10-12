//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Jobs related to the in-game store
//=============================================================================//

#include "cbase.h"
#include "gcsdk/accountdetails.h"
#include "gcsdk/enumutils.h"
#include "econ_experiment.h"
#include "econ/econ_sharedobjectcache.h"
#include "econ_jobs_store.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

GCConVar cv_purchasing_disabled( "cv_purchasing_disabled", "0" );
GCConVar cv_experiments_disabled( "cv_experiments_disabled", "1" );
GCConVar cv_settlement_max_results( "settlement_max_results", "4000" );
GCConVar cv_microtxn_interface( "cv_microtxn_interface", "ISteamMicroTxn" );
GCConVar cv_free_subscription( "cv_free_subscription", "500067" );
GCConVar cv_free_subscription_lowviolence( "cv_free_subscription_lowviolence", "500068" );
GCConVar cv_min_days_before_tradable( "cv_min_days_before_tradable", "3" );

static const uint32 kItemDefID_MannCoKey = 5021;

ENUMSTRINGS_START( EPurchaseReportStatus )
{ k_EPurchaseReportStatusUnknown, "UNKNOWN" },
{ k_EPurchaseReportStatusPending, "PENDING" },
{ k_EPurchaseReportStatusSucceeded, "SUCCEEDED" },
{ k_EPurchaseReportStatusFailed, "FAILED" },
{ k_EPurchaseReportStatusRefunded, "REFUNDED" },
{ k_EPurchaseReportStatusChargeback, "CHARGEDBACK" },
{ k_EPurchaseReportStatusInDispute, "INDISPUTE" }
ENUMSTRINGS_REVERSE( EPurchaseReportStatus, k_EPurchaseReportStatusUnknown )


//-----------------------------------------------------------------------------
// Purpose: C'tor that creates our game specific job handler.
//-----------------------------------------------------------------------------
CGCEconStoreJob::CGCEconStoreJob( CGCGameBase *pGCGameBase )
: CGCGameBaseJob( pGCGameBase )
{
	m_JobHandler = GGCEcon()->GetStoreJobHandler( ); // Override this method to provide a game specific handler.
}


//-----------------------------------------------------------------------------
// Purpose: D'tor that cleans up our job handler.
//-----------------------------------------------------------------------------
CGCEconStoreJob::~CGCEconStoreJob()
{
}


//-----------------------------------------------------------------------------
// Purpose: Wraps common code from parsing the response out of a Steam
//	microtransaction request
//-----------------------------------------------------------------------------
EPurchaseResult CGCEconStoreJobHandler::SendMicrotransactionRequest( CSteamAPIRequest &request, KeyValues *pKVResponse )
{
	if( !GGCBase()->BYieldingSendHTTPRequest( &request, pKVResponse ) )
	{
		return k_EPurchaseResultFail;
	}

	if ( 0 != stricmp( "OK", pKVResponse->GetString( "result" ) ) )
	{
		EmitError( SPEW_MICROTXN, "Web call to %s failed with error %d: %s\n", 
			request.GetURL(),
			pKVResponse->GetInt( "error/errorcode", k_EPurchaseResultFail ), 
			pKVResponse->GetString( "error/errordesc" ) );
		return (EPurchaseResult)pKVResponse->GetInt( "error/errorcode", k_EPurchaseResultFail );
	}

	return k_EPurchaseResultOK;
}


//-----------------------------------------------------------------------------
// Purpose: Creates all the items for a micro transaction
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::IsItemInTransaction( CEconItem *pItem, CUtlVector< CEconItem * > & vecItems ) const
{
	uint32 iDefIndex = pItem->GetDefinitionIndex();
	FOR_EACH_VEC( vecItems, i )
	{
		if ( iDefIndex == vecItems[i]->GetDefinitionIndex() )
			return true;
	}
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: Attaches a bundle's attributes to its contents.
//-----------------------------------------------------------------------------
void CGCEconStoreJobHandler::AttachBundleAttributes( CEconItem *pNewItem, CEconItemDefinition* pBundleDef )
{
	if ( !pNewItem || !pBundleDef )
		return;

	const CUtlVector<static_attrib_t> &vecStaticAttribs = pBundleDef->GetStaticAttributes();
	for ( int i=0; i<vecStaticAttribs.Count(); ++i )
	{
		const CEconItemAttributeDefinition *pAttrDef = GEconManager()->GetItemSchema()->GetAttributeDefinition( vecStaticAttribs[i].iDefIndex );	
		if ( pAttrDef )
		{
			float flAttrValue = vecStaticAttribs[i].flValue;

			static CSchemaAttributeDefHandle pAttr_ElevateQuality( "elevate quality" );
			if ( pAttr_ElevateQuality->GetDefinitionIndex() == pAttrDef->GetDefinitionIndex() )
			{	
				pNewItem->SetQuality( (int) flAttrValue );
			}
			else
			{
				if ( pAttrDef->IsStoredAsInteger() )
				{
					pNewItem->AddCustomIntAttribute( pAttrDef->GetDefinitionIndex(), flAttrValue );
				}
				else
				{
					pNewItem->AddCustomAttribute( pAttrDef->GetDefinitionIndex(), flAttrValue );
				}
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Handle any special instructions for the item, just as bundles or what not
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::HandleSpecialItem( CSharedObjectTransaction &transaction, CGCSharedObjectCache *pSOCache, CUtlVector< CEconItem * > &vecItems, 
											   CEconItem *pItem, CEconItemDefinition* pSpecialItemDef, uint32 unData, 
											   eEconItemOrigin eOrigin )
{
	CSteamID steamID = pSOCache->GetOwner();
	CEconGameAccount *pGameAccount = GetEconGameAccount( pSOCache );

	// If we are a bundle, unpack into individual items.
	bundleinfo_t *pBundleInfo = pSpecialItemDef->GetBundleInfo();
	bool bIsBundle = pBundleInfo != NULL;
	if ( bIsBundle )
	{
		// Loop through all item definitions in the bundle and create items for them.
		FOR_EACH_VEC( pBundleInfo->vecItemDefIDs, j )
		{
			item_definition_index_t usDefIndex = pBundleInfo->vecItemDefIDs[j];
			CEconItemDefinition *pItemDef = GEconManager()->GetItemSchema()->GetItemDefinition( usDefIndex );
			if ( pItemDef == NULL )
			{
				EmitError( SPEW_MICROTXN, "Unable to find item definition %d when unbundling %d for %s.\n", usDefIndex, pItemDef->GetDefinitionIndex(), steamID.Render() );
				return false;
			}

			EHandleSpecialItemResult eResult = HandleSpecialItem( transaction, pSOCache, vecItems, pItem, pItemDef, unData, true );
			if ( eResult == kHandleSpecialResult_Error )
				return false;

			if ( eResult == kHandleSpecialResult_Handled )
				continue;

			Assert( eResult == kHandleSpecialResult_NotSpecial );
			
			CEconItem *pBundledItem = CreatePurchasedItem( steamID, pGameAccount, usDefIndex, eOrigin );
			if ( !pBundledItem )
			{
				return false;
			}

			AttachBundleAttributes( pBundledItem, pSpecialItemDef );

			// add unpacked item to item vector
			vecItems.AddToTail( pBundledItem );
			// add item to DB
			pBundledItem->BYieldingAddInsertToTransaction( transaction.GetSQLAccess() );
			// add audit record for the add of the bundled item
			YieldingAddAuditRecord( &transaction.GetSQLAccess(), pBundledItem, steamID.GetAccountID(), k_EItemActionCreateItemFromBundle, unData );
		}

		// mark it as "deleted" by setting account id to 0
		pItem->SetAccountID( 0 );

		// add an audit record that says the item was "unpacked"
		YieldingAddAuditRecord( &transaction.GetSQLAccess(), pItem, steamID.GetAccountID(), k_EItemActionUnpackItemBundle, unData );
	}

	// Give game specific code a chance to interact with this job.
	EHandleSpecialItemResult eResult = HandleSpecialItem( transaction, pSOCache, vecItems, pItem, pSpecialItemDef, unData, false );
	if ( eResult == kHandleSpecialResult_Error )
		return false;

	Assert( eResult == kHandleSpecialResult_Handled || eResult == kHandleSpecialResult_NotSpecial );
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: If the player bought their preview item, we need to do some extra work to clean up their preview state.
//-----------------------------------------------------------------------------
void CGCEconStoreJobHandler::HandlePreviewItemPurchase( CEconItem *pNewItem, CEconSharedObjectCache *pSOCache, CSharedObjectTransaction &transaction, CSteamID& steamID )
{
	CEconGameAccount *pGameAccount = pSOCache->GetGameAccount();
	CEconGameAccountClient *pGameAccountClient = pSOCache->GetGameAccountClient();

	// Turn off game account preview item tracking.
	transaction.AddManagedObject( pSOCache, pGameAccount );
	pGameAccount->Obj().m_unPreviewItemDef = 0;
	transaction.BModifiedObject( pGameAccount, CSchGameAccount::k_iField_unPreviewItemDef );

	// Set client account state to match.
	pGameAccountClient->Obj().set_preview_item_def( 0 );
	pSOCache->DirtyObjectField( pGameAccountClient, CSOEconGameAccountClient::kPreviewItemDefFieldNumber );

	// Search the player's inventory for any preview item and nuke it.
	CSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconItem::k_nTypeID, true );
	for( uint32 i=0; i<pTypeCache->GetCount(); i++ )
	{
		CEconItem *pItem = (CEconItem *)pTypeCache->GetObject( i );

		if ( pItem->GetOrigin() != kEconItemOrigin_PreviewItem )
			continue;

		// Send the player a thanks message!
		GCSDK::CGCMsg<MsgGCItemPreviewItemBoughtNotification_t> msg( k_EMsgGCItemPreviewItemBoughtNotification );
		msg.Body().m_unItemDefIndex = pItem->GetDefinitionIndex();
		GGCEcon()->BSendGCMsgToClient( steamID, msg );

		// Record this event in the database.
		CSchItemPreviews dbEvent;
		dbEvent.m_RTime32Stamp = CRTime::RTime32TimeCur();
		dbEvent.m_unAccountID = steamID.ConvertToUint64();
		dbEvent.m_unItemID = pItem->GetItemID();
		dbEvent.m_unNewItemID = pNewItem->GetItemID();
		dbEvent.m_unItemDefIndex = pItem->GetDefinitionIndex();
		dbEvent.m_unEventID = k_EEconItemPreview_ItemPurchased;
		transaction.GetSQLAccess().BYieldingInsertRecord( &dbEvent );

		pNewItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_PREVIEW_ITEM_PURCHASED ) );

		transaction.BRemoveObject( pSOCache, pItem );

		YieldingAddAuditRecord( &transaction.GetSQLAccess(), pItem, steamID.GetAccountID(), k_EItemActionPreviewItem_EndPreviewPeriodItemBought, 0 );

		break;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Creates all the items for a micro transaction
//-----------------------------------------------------------------------------

// Adding a subscription doesn't affect the user experience in that their account will already be flagged
// appropriately in the GC before this code gets entered, but it's important for the Steam side.
bool BYieldingAddAppropriateFreeSubscription( CGCBase *pGC, const CSteamID& steamID )
{
	CAccountDetails *pAccountDetails = pGC->YieldingGetAccountDetails( steamID );
	if( !pAccountDetails )
		return false;

	// Do we already have a subscription to this package? For example, if we're trying to get a subscription
	// to TF2 we might already have purchased the Orange Box, etc.
	if ( !pAccountDetails->BIsFreeTrialAccountOrDemo() )
		return true;

	uint32 unSubID = pAccountDetails->BIsLowViolence() ? cv_free_subscription_lowviolence.GetInt() : cv_free_subscription.GetInt();
	return pGC->BYieldingAddFreeLicense( steamID, unSubID );
}

uint32 CGCEconStoreJobHandler::GetNumSpendForFreeItems( const CEconStorePriceSheet *pPriceSheet, ECurrency eCurrency, uint32 unTotalPrice ) const
{
	if ( !BIsCurrencyValid( eCurrency ) )	
	{
		EmitError( SPEW_MICROTXN, "CGCEconStoreJobHandler::GetNumSpendForFreeItems() being called with invalid currency %d\n", (uint32)eCurrency );
		return 0;
	}

	const store_promotion_spend_for_free_item_t *pPromotion = pPriceSheet->GetStorePromotion_SpendForFreeItem();
	if ( pPromotion && pPromotion->m_pLootList )
	{
		item_price_t unPriceThreshold = (item_price_t)pPromotion->m_rgusPriceThreshold[ eCurrency ];
		return unTotalPrice / unPriceThreshold;
	}

	return 0;
}

EPurchaseResult CGCEconStoreJobHandler::YieldingCompleteTransaction( CSchTFTransaction & schTransaction, CUtlVector< CEconItem * > & vecItems )
{
	EPurchaseResult result = k_EPurchaseResultOK;

	// Steam ID of the purchaser
	CSteamID steamID( schTransaction.m_unAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );

	// get the SO Cache for the owner so we can stuff items in it
	CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache*)GGCGameBase()->YieldingGetLockedSOCache( steamID );
	if( !pSOCache )
	{
		EmitError( SPEW_MICROTXN, "Unable to get locked SO Cache in YieldingCompleteTransaction for Txn %llu\n", schTransaction.m_ulTxnID );
		return k_EPurchaseResultFail;
	}

	// get the game account from the cache. This shouldn't ever be NULL
	CEconGameAccount *pGameAccount = pSOCache->GetGameAccount();
	if( !pGameAccount )
	{
		EmitError( SPEW_MICROTXN, "Purchaser %s for Txn %llu has no game account\n", steamID.Render(), schTransaction.m_ulTxnID );
		return k_EPurchaseResultFail;
	}	

	CEconGameAccountClient *pGameAccountClient = pSOCache->GetGameAccountClient();

	// Get the transaction line items
	CSQLAccess sqlAccess;
	CUtlVector<CSchTxnLineItem> vecLineItems;
	sqlAccess.AddBindParam( schTransaction.m_ulTxnID );
	if ( !sqlAccess.BYieldingReadRecordsWithWhereClause( &vecLineItems, "TxnID = ?", CSET_FULL( CSchTxnLineItem ) ) ||
		0 == vecLineItems.Count() )
	{
		EmitError( SPEW_MICROTXN, "Unable to read line items for Txn %llu\n", schTransaction.m_ulTxnID );
		return k_EPurchaseResultFail;
	}

	CSharedObjectTransaction transaction( sqlAccess, "CGCEconJobFinalizePurchase" );

	eEconItemOrigin eOrigin = schTransaction.m_eCurrency == k_ECurrencyInvalid ? kEconItemOrigin_CDKey : kEconItemOrigin_Purchased;

	// We have positive confirmation from Steam. From here on in if there is failure do not update the transaction record.
	// It needs to remain pending so that we will try to create the transaction again later.
	// However, if there is a failure from here on we should indicate it in the return message

	// Create the items and make sure there are no errors doing so.
	item_price_t unTotalPrice = 0;
	const CEconStorePriceSheet *pPrices = GEconManager()->GetPriceSheet();
	FOR_EACH_VEC( vecLineItems, i )
	{
		CSchTxnLineItem &lineItem = vecLineItems[i];
		unTotalPrice += lineItem.m_unCost;

		CEconItemDefinition *pItemDef = GEconManager()->GetItemSchema()->GetItemDefinition( lineItem.m_usDefIndex );

		// create the item and record the item id in the line item record
		CEconItem *pItem = CreatePurchasedItem( steamID, pGameAccount, lineItem.m_usDefIndex, eOrigin );
		if ( !pItem )
		{
			vecItems.PurgeAndDeleteElements();
			transaction.Rollback();
			EmitError( SPEW_MICROTXN, "Failed to create item %d in completing Txn %llu\n", lineItem.m_ucLine, schTransaction.m_ulTxnID );
			return k_EPurchaseResultFail;
		}

		// update line item record
		lineItem.m_ulItemID = pItem->GetItemID();			
		sqlAccess.BYieldingUpdateRecord( lineItem, 
										 CSET_3_COL( CSchTxnLineItem, k_iField_ulTxnID, k_iField_ulSteamTxnID, k_iField_ucLine ), 
										 CSET_1_COL( CSchTxnLineItem, k_iField_ulItemID ) );


		// set quantity if applicable
		const econ_store_entry_t *pEntry = pPrices->GetEntry( lineItem.m_usDefIndex );
		if ( pEntry )
		{
			pItem->SetQuantity( pEntry->GetQuantity() );
		}

		// add the item to the list
		vecItems.AddToTail( pItem );

		// Handle special items, like bundles and map tokens.
		if ( HandleSpecialItem( transaction, pSOCache, vecItems, pItem, pItemDef, i, eOrigin ) == false )
		{
			transaction.Rollback();
			vecItems.PurgeAndDeleteElements();
			return k_EPurchaseResultFail;
		}

		// If the item was a preview item, remove the preview discount for this player.
		// We don't want to remove the preview lockout though. The player can't preview again until the lockout time is up.
		if ( pGameAccountClient  )
		{
			if ( pGameAccountClient->Obj().preview_item_def() == lineItem.m_usDefIndex )
			{
				HandlePreviewItemPurchase( pItem, pSOCache, transaction, steamID );
			}
		}

		// Update the item's popularity.
		GGCEcon()->UpdateItemPopularity( pItem->GetDefinitionIndex(), 1 );

		// add item to DB, after any modifications in HandleSpecialItem() (i.e. setting account id = 0)
		// note, we are able to do this afterwards, even though there may be audit records for the item
		// already being added in HandleSpecialItem(), because there is no foreign-key constraint
		pItem->BYieldingAddInsertToTransaction( transaction.GetSQLAccess() );

		// add audit record for the add of the item
		YieldingAddAuditRecord( &transaction.GetSQLAccess(), pItem, steamID.GetAccountID(), schTransaction.m_eCurrency == k_ECurrencyInvalid ? k_EItemActionCDKeyGrant : k_EItemActionPurchase, i );
	}

	// Resort the list since many items were updated.
	GGCEcon()->ResortItemPopularities();

	// some parts of completing the transaction only apply if the user paid actual money
	if( schTransaction.m_eCurrency != k_ECurrencyInvalid )
	{
		uint32 unNumFreeItems = GetNumSpendForFreeItems( pPrices, (ECurrency)schTransaction.m_eCurrency, unTotalPrice );
		const store_promotion_spend_for_free_item_t *pPromotion = pPrices->GetStorePromotion_SpendForFreeItem();

		if ( unNumFreeItems && pPromotion && pPromotion->m_pLootList )
		{
			// give out items based on the promotion
			for ( uint32 i = 0; i < unNumFreeItems; ++i )
			{
				// try to add a promotional item that isn't already in the transaction
				int counter = 0;
				CEconItem *pPromotionalItem = NULL;
				do
				{
					delete pPromotionalItem;
					if ( ++counter <= 10 )
					{
						pPromotionalItem = pPromotion->m_pLootList->GenerateSingleRollSingleItem( pGameAccount );
					}
					else
					{
						pPromotionalItem = GEconManager()->GetItemFactory().CreateSpecificItem( pGameAccount, kItemDefID_MannCoKey );
						break;
					}
				}
				while ( pPromotionalItem && IsItemInTransaction( pPromotionalItem, vecItems ) );
				// finally, add the item
				if ( pPromotionalItem )
				{
					SetupPromotionalItem( sqlAccess, pGameAccount, pPromotionalItem );
					// add to item vector
					vecItems.AddToTail( pPromotionalItem );
				}
			}
		}

		// give out the first time purchase gift if necessary
		bool bGiveFirstPurchaseGift = ( pGameAccount->Obj().m_unFlags & kGameAccountFlags_MadeFirstPurchase ) == 0;
		if ( bGiveFirstPurchaseGift )
		{
			CEconItemDefinition* pItemDef = pPrices->GetStorePromotion_FirstTimePurchaseItem();
			if ( pItemDef != NULL )
			{
				CEconItem* pPromotionalItem = GEconManager()->GetItemFactory().CreateSpecificItem( pGameAccount, pItemDef->GetDefinitionIndex() );
				if ( pPromotionalItem == NULL )
				{
					bGiveFirstPurchaseGift = false;
					EmitError( SPEW_MICROTXN, "CGCEconJobFinalizePurchase could not give out first purchase gift for %s\n", steamID.Render() );
				}
				else
				{
					SetupPromotionalItem( sqlAccess, pGameAccount, pPromotionalItem );
					vecItems.AddToTail( pPromotionalItem );
					// add game account change to transaction
					transaction.AddManagedObject( pSOCache, pGameAccount );
					pGameAccount->Obj().m_unFlags |= kGameAccountFlags_MadeFirstPurchase;
					transaction.BModifiedObject( pGameAccount, CSchGameAccount::k_iField_unFlags );
				}
			}
		}

		// if this was a free account, they now need to choose their most helpful friend
		if ( pSOCache->GetIsFreeAccount() )
		{
			transaction.AddManagedObject( pSOCache, pGameAccount );
			pGameAccount->Obj().m_unFlags |= kGameAccountFlags_NeedToChooseMostHelpfulFriend;
			transaction.BModifiedObject( pGameAccount, CSchGameAccount::k_iField_unFlags );
		}

	}
	

	// Update the transaction record to success
	sqlAccess.AddBindParam( schTransaction.m_ulTxnID );
	sqlAccess.AddBindParam( steamID.GetAccountID() );
	sqlAccess.AddBindParam( schTransaction.m_eStatus );
	sqlAccess.BYieldingExecute( NULL, 
		"UPDATE TFTransaction SET Status = 4" /*k_EPurchaseStateComplete*/ " WHERE TxnID = ? AND AccountID = ? AND Status = ?" /*k_EPurchaseStatePending, probably, but whatever is in the transaction object*/ );

	if ( !transaction.BYieldingCommit() )
	{
		vecItems.PurgeAndDeleteElements();
		EmitError( SPEW_MICROTXN, "Failed to commit SQL transaction for completing Txn %llu\n", schTransaction.m_ulTxnID );
		return k_EPurchaseResultFail;
	}

	// if this was a free account and the user spent actual money...
	if ( pSOCache->GetIsFreeAccount() && schTransaction.m_eCurrency != k_ECurrencyInvalid )
	{
		// first, upgrade our user-visible object so that they'll think their account got upgraded successfully
		CEconGameAccountClient *pGameAccountClient = pSOCache->GetGameAccountClient();
		Assert( pGameAccountClient != NULL );

		pGameAccountClient->Obj().set_trial_account( false );
		pSOCache->DirtyObjectField( pGameAccountClient, CSOEconGameAccountClient::kTrialAccountFieldNumber );
		pGameAccountClient->Obj().set_eligible_for_online_play( true );
		pSOCache->DirtyObjectField( pGameAccountClient, CSOEconGameAccountClient::kEligibleForOnlinePlayFieldNumber );
		pGameAccountClient->Obj().set_need_to_choose_most_helpful_friend( true );
		pSOCache->DirtyObjectField( pGameAccountClient, CSOEconGameAccountClient::kNeedToChooseMostHelpfulFriendFieldNumber );

		// provide an opportunity to notify the game client of their state change
		EndingTrialAccount( pSOCache );

		// give them the game on the Steam side
		if ( !BYieldingAddAppropriateFreeSubscription( GGCGameBase(), steamID ) )
		{
			// we spit out an error here but don't otherwise work towards correcting the Steam failure -- we'll make
			// another attempt when reloading this user's SOCache if things are out of sync then
			EmitError( SPEW_MICROTXN, "Unable to grant free license for account %s\n", steamID.Render() );
			GGCGameBase()->PostAlert( k_EAlertTypeInfo, true, CFmtStr( "Unable to grant free license for account %s", steamID.Render() ) );
		}
	}

	// Add all the created items to the cache to give them to the user
	FOR_EACH_VEC( vecItems, i )
	{
		if ( vecItems[i]->GetAccountID() != 0 )
		{
			ADDOBJECT( pSOCache, vecItems[i] );
		}
	}	
	pSOCache->SendAllNetworkUpdates();

	result = YieldingOnCompleteTransaction( schTransaction, vecItems );

	// release our locked steam ID so we can move on to the next one
	GGCGameBase()->UnlockSteamID( steamID );

	return result;
}


//-----------------------------------------------------------------------------
// Purpose: Creates a single purchased item
//-----------------------------------------------------------------------------
CEconItem *CGCEconStoreJobHandler::CreatePurchasedItem( const CSteamID &SteamID, CEconGameAccount *pGameAccount, item_definition_index_t usDefIndex, eEconItemOrigin eOrigin )
{
	CEconItem *pItem = GEconManager()->GetItemFactory().CreateSpecificItem( pGameAccount, usDefIndex );
	if ( !pItem )
	{
		return NULL;
	}

	// mark as purchased
	pItem->SetOrigin( eOrigin );

	// mark as unacknowledged, purchased
	pItem->SetInventoryToken( GetUnacknowledgedPositionFor(UNACK_ITEM_PURCHASED) );

	// tradable items are only tradable after a certain amount of time
	static CSchemaAttributeDefHandle pAttrib_TradableAfter( "tradable after date" );
	if ( pAttrib_TradableAfter && pItem->IsTradable() && ( eOrigin == kEconItemOrigin_Purchased || eOrigin == kEconItemOrigin_StorePromotion ) )
	{
		GCSDK::CAccountDetails *pAccountDetails = GGCGameBase()->YieldingGetAccountDetails( SteamID );
		const bool bTrustedAccount = pAccountDetails && pAccountDetails->BIsTrustedAccount();
		if ( !bTrustedAccount )
		{
			const int nTimeUntilTradable = cv_min_days_before_tradable.GetInt();
			RTime32 rtTimestamp = CRTime::RTime32DateAdd( CRTime::RTime32TimeCur(), nTimeUntilTradable, k_ETimeUnitDay );
			pItem->AddOrSetCustomIntAttribute( pAttrib_TradableAfter->GetDefinitionIndex(), rtTimestamp );
		}
	}

	return pItem;
}


//-----------------------------------------------------------------------------
// Purpose: Sets appropriate flags on a promotional item, adds the item to the DB transaction, and adds an audit record
//-----------------------------------------------------------------------------
void CGCEconStoreJobHandler::SetupPromotionalItem( CSQLAccess &sqlAccess, CEconGameAccount *pGameAccount, CEconItem *pPromotionalItem )
{
	pPromotionalItem->SetOrigin( kEconItemOrigin_StorePromotion );
	pPromotionalItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_PROMOTION ) );
	pPromotionalItem->BYieldingAddInsertToTransaction( sqlAccess );
	YieldingAddAuditRecord( &sqlAccess, pPromotionalItem, pGameAccount->Obj().m_unAccountID, k_EItemActionAwardStorePromotionItem, 0 );
}


//-----------------------------------------------------------------------------
// Purpose: Handles the request for the latest store price sheet
//-----------------------------------------------------------------------------
CEconGameAccount *CGCEconStoreJobHandler::GetEconGameAccount( CGCSharedObjectCache *pSOCache )
{
	if( !pSOCache )
		return NULL;

	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconGameAccount::k_nTypeID );
	if( !pTypeCache )
		return NULL;

	if( !pTypeCache->GetCount() )
		return NULL;

	return (CEconGameAccount *)pTypeCache->GetObject( 0 );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::ShouldApplyDiscountToItem( const econ_store_entry_t *pStoreEntry, CEconSharedObjectCache *pEconSOCache )
{
	CEconGameAccountClient *pGameAccountClient = pEconSOCache->GetGameAccountClient();
	if ( pGameAccountClient  )
	{
		if ( pGameAccountClient->Obj().preview_item_def() == pStoreEntry->m_usDefIndex )
		{
			return true;
		}
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
item_price_t CGCEconStoreJobHandler::ApplyDiscountsToItem( item_price_t unBasePrice, const econ_store_entry_t *pStoreEntry, CEconSharedObjectCache *pEconSOCache )
{
	item_price_t unDiscountedPrice = unBasePrice;

	const CEconStorePriceSheet *pPrices = GEconManager()->GetPriceSheet();

	// Apply the Preview Period discount if this item is being previewed.
	CEconGameAccountClient *pGameAccountClient = pEconSOCache->GetGameAccountClient();
	if ( pGameAccountClient  )
	{
		if ( pGameAccountClient->Obj().preview_item_def() == pStoreEntry->m_usDefIndex )
		{
			unDiscountedPrice *= pPrices->GetPreviewPeriodDiscount();
		}
	}

	return unDiscountedPrice;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
uint32 CGCEconStoreJobHandler::GetNumAdditionalConcreteItemsForPurchase( CEconSharedObjectCache *pSOCache, const CUtlVector< ItemInfo_t > &vecItems,
																	     ECurrency eCurrency, uint32 unTotalPrice )
{
	uint32 nResult = 0;

	// Account for upgrade item
	if ( pSOCache->GetIsFreeAccount() && EndingTrialAccount_GetUpgradeItem() )
	{
		++nResult;
	}

	// Account for any free promotional items here - for example, TF gives out a free item for every $20 spent.
	nResult += GetNumSpendForFreeItems( GEconManager()->GetPriceSheet(), eCurrency, unTotalPrice );

	return nResult;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
uint32 CGCEconStoreJobHandler::GetLineItemsTotalPrice( const CUtlVector<CSchTxnLineItem> &vecLineItems ) const
{
	uint32 unTotalPrice = 0;
	FOR_EACH_VEC( vecLineItems, i )
	{
		unTotalPrice += vecLineItems[i].m_unCost;
	}
	return unTotalPrice;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CGCEconStoreJobHandler::YieldingInitItemTransaction( bool bIsWeb, const CUtlVector< ItemInfo_t > &vecItems, const CSteamID &SteamID,
														  ECurrency eCurrency, ELanguage eLanguage, CEconSharedObjectCache *pEconSOCache,
														  const CEconItemDefinition *pUpgradeItem, const char *pIPAddress, const char *pReferrerURL,
														  InitItemTransactionResult_t &Result )
{
	Result.m_fmtError.Clear();
	Result.m_ePurchaseResult = k_EPurchaseResultFail;
	Result.m_pUserMsgToken = "#StoreCheckout_InternalError";

	const int iBaseLineItemCount = vecItems.Count();

	if ( cv_purchasing_disabled.GetInt() != 0 )
		return;

	// allowed to purchase anything?
	if ( pEconSOCache->BAllowedToShop() == false )
	{
		Result.m_pUserMsgToken = "#StoreCheckout_SteamAccountNoPurchase";
		return;
	}

	if ( iBaseLineItemCount <= 0 )
	{
		EmitError( SPEW_MICROTXN, "CGCStoreJobInitPurchase: Received 0 line items\n" );
		Result.m_ePurchaseResult = k_EPurchaseResultInvalidParam;
		Result.m_pUserMsgToken = "#StoreCheckout_InvalidParam";
		return;
	}

	// Prepare the transaction SQL record
	CSchTFTransaction schTxn;
	schTxn.m_ulTxnID = GEconManager()->GetNextOrderID();
	schTxn.m_ulSteamTxnID = 0;
	schTxn.m_unAccountID = SteamID.GetAccountID();
	schTxn.m_RTime32Init = CRTime::RTime32TimeCur();
	schTxn.m_RTime32LastMod = 0;	// This is updated by reports from Steam
	schTxn.m_eCurrency = eCurrency;
	schTxn.m_eStatus = k_EPurchaseStateInit;

	// if the language is None, use English instead. Steam can't handle None
	if( eLanguage <= k_Lang_None || eLanguage >= k_Lang_MAX )
	{
		eLanguage = k_Lang_English;
	}

	// Prepare the WebAPI request
	CSteamAPIRequest apiRequest( k_EHTTPMethodPOST, cv_microtxn_interface.GetString(), "InitTxn", 1 );
	apiRequest.SetPOSTParamUInt64( "orderid", schTxn.m_ulTxnID );
	apiRequest.SetPOSTParamUInt64( "steamid", SteamID.ConvertToUint64() );
	apiRequest.SetPOSTParamUInt32( "appid", GGCGameBase()->GetAppID() );
	apiRequest.SetPOSTParamString( "language", GetLanguageICUName( eLanguage ) );
	apiRequest.SetPOSTParamString( "currency", PchNameFromECurrency( eCurrency ) );

	// Setup an IP address if the request is coming from the web
	if ( bIsWeb )
	{
		Assert( pIPAddress != NULL && pIPAddress[0] != '\0' );
		apiRequest.SetPOSTParamString( "usersession", "web" );
		apiRequest.SetPOSTParamString( "ipaddress", pIPAddress );
	}

	// Prepare the line items
	const CEconStorePriceSheet *pPrices = GEconManager()->GetPriceSheet();
	CUtlVector<CSchTxnLineItem> vecLineItems;

	int iLineItem = 0;
	int iExpectedLineItemCount = iBaseLineItemCount;
	
	if ( pEconSOCache->GetIsFreeAccount() )
	{
		const CEconItemDefinition *pItemDef = pUpgradeItem;
		if ( pItemDef )
		{
			apiRequest.SetPOSTParamUInt32( CFmtStr( "itemid[%d]", iLineItem ), pItemDef->GetDefinitionIndex() );
			apiRequest.SetPOSTParamUInt32( CFmtStr( "amount[%d]", iLineItem ), 0 );
			apiRequest.SetPOSTParamUInt32( CFmtStr( "qty[%d]", iLineItem ), 1 );
			apiRequest.SetPOSTParamString( CFmtStr( "description[%d]", iLineItem ), GGCGameBase()->LocalizeToken( pItemDef->GetItemBaseName(), eLanguage ) );
			apiRequest.SetPOSTParamString( CFmtStr( "category[%d]", iLineItem ), "FreeTrialUpgrade" );

			++iLineItem;

			// We added an extra line item for this bonus item.
			++iExpectedLineItemCount;
		}
	}

	Assert( iBaseLineItemCount == vecItems.Count() );

	for ( int i = 0; i < iBaseLineItemCount; i++ )
	{
		const ItemInfo_t &curItemInfo = vecItems[i];

		// NOTE: We no longer check for overflow here - you must check for overflow before you call this!
		item_definition_index_t unDefIndex = curItemInfo.m_unDefIndex;
		item_price_t unPrice =  curItemInfo.m_unPrice;
		item_transaction_quantity_t unQuantity = curItemInfo.m_unQuantity;

		// Verify that the item has a definition
		const CEconItemDefinition *pItemDef = GetItemSchema()->GetItemDefinition( unDefIndex );
		if ( !pItemDef )
		{
			EmitError( SPEW_MICROTXN, "CGCStoreJobInitPurchase: User %s trying to buy invalid item %hu\n", SteamID.Render(), unDefIndex );
			Result.m_ePurchaseResult = k_EPurchaseResultInvalidItem;
			Result.m_pUserMsgToken = "#StoreCheckout_InvalidItem";
			return;
		}

		// Verify the price in our current price sheet
		const econ_store_entry_t *pEntry = pPrices->GetEntry( unDefIndex );
		item_price_t unBasePrice = pEntry ? pEntry->GetCurrentPrice( eCurrency ) : 0;

		// On the web, we don't send up pricing information - get that data from the price sheet
		if ( bIsWeb )
		{
			unPrice = unBasePrice * unQuantity;
		}

		if ( !pEntry ||								// couldn't find the store entry at all...
			 unPrice == 0 ||						// ...or we found the entry but it had no set price...
			 unQuantity * unBasePrice != unPrice )	// ...or we've just changed prices since the store was pushed
		{
			// Mismatch. No error message here, this is an expected condition
			Result.m_ePurchaseResult = k_EPurchaseResultOldPriceSheet;
			Result.m_pUserMsgToken = bIsWeb ? "#StoreCheckout_ItemNotForSale" : "#StoreCheckout_OldPriceSheet";
			return;
		}

		// Apply any discounts to this item.
		item_price_t unPerItemPrice = unBasePrice;
		if ( ShouldApplyDiscountToItem( pEntry, pEconSOCache ) )
		{
			if ( unQuantity > 1 )
			{
				// Only discount the first item in a stack.
				item_price_t unDiscountedPrice = ApplyDiscountsToItem( unBasePrice, pEntry, pEconSOCache );
				if ( unDiscountedPrice == 0 || unDiscountedPrice > unBasePrice )
				{
					Result.m_fmtError.sprintf( "CGCStoreJobInitPurchase: discount failure for item %s: '%i' -> '%i'!",
						pItemDef->GetDefinitionName(),
						unBasePrice,
						unDiscountedPrice
					);
					Result.m_pUserMsgToken = "#StoreCheckout_DiscountFail";
					return;
				}

				// Add the non-discounted portion of the line item.
				int iIndex = vecLineItems.AddToTail();
				vecLineItems[iIndex].m_ulTxnID = schTxn.m_ulTxnID;
				vecLineItems[iIndex].m_ulSteamTxnID = schTxn.m_ulSteamTxnID;
				vecLineItems[iIndex].m_ucLine = iIndex;
				vecLineItems[iIndex].m_ulItemID = INVALID_ITEM_ID;
				vecLineItems[iIndex].m_usDefIndex = unDefIndex;
				vecLineItems[iIndex].m_unCost = unDiscountedPrice;

				// Verify we didn't drop data when storing the price in the transaction table.
				if ( vecLineItems[iIndex].m_unCost != unDiscountedPrice )
				{
					Result.m_fmtError.sprintf( "CGCStoreJobInitPurchase: transaction discount cost store failure for item %s: '%i' -> '%i'!",
						pItemDef->GetDefinitionName(),
						vecLineItems[iIndex].m_unCost,
						unDiscountedPrice
					);
					return;
				}

				apiRequest.SetPOSTParamUInt32( CFmtStr( "itemid[%d]", iLineItem ), unDefIndex );
				apiRequest.SetPOSTParamUInt32( CFmtStr( "amount[%d]", iLineItem ), unDiscountedPrice );
				apiRequest.SetPOSTParamUInt32( CFmtStr( "qty[%d]", iLineItem ), 1 );
				apiRequest.SetPOSTParamString( CFmtStr( "description[%d]", iLineItem ), GGCGameBase()->LocalizeToken( pItemDef->GetItemBaseName(), eLanguage ) );
				apiRequest.SetPOSTParamString( CFmtStr( "category[%d]", iLineItem ), pEntry->m_pchCategoryTags );

				iLineItem++;

				// Update the item count Steam should expect because we split this stack.
				++iExpectedLineItemCount;
				
				// Adjust the quantity for the rest of the stack.
				unQuantity--;
			}
			else
			{
				// Set the discount price.
				unPerItemPrice = ApplyDiscountsToItem( unBasePrice, pEntry, pEconSOCache );
			}
		}
		else
		{
			// No discounts to apply. Price is straight up.
		}

		Assert( unQuantity > 0 );
		Assert( unPerItemPrice > 0 );
		if ( unPerItemPrice == 0 || unQuantity == 0 )
		{
			EmitError( SPEW_MICROTXN, "CGCStoreJobInitPurchase: User %s is attempting to buy items but the calculated price is zero!\n", SteamID.Render() );
			return;
		}
			 
		// Now fill in the line item in the db and api request
		for ( int j = 0; j < unQuantity; j++ )
		{
			int iIndex = vecLineItems.AddToTail();
			vecLineItems[iIndex].m_ulTxnID = schTxn.m_ulTxnID;
			vecLineItems[iIndex].m_ulSteamTxnID = schTxn.m_ulSteamTxnID;
			vecLineItems[iIndex].m_ucLine = iIndex;
			vecLineItems[iIndex].m_ulItemID = INVALID_ITEM_ID;
			vecLineItems[iIndex].m_usDefIndex = unDefIndex;
			vecLineItems[iIndex].m_unCost = unPerItemPrice;

			// Verify we didn't drop data when storing the price in the transaction table.
			if ( vecLineItems[iIndex].m_unCost != unPerItemPrice )
			{
				Result.m_fmtError.sprintf( "CGCStoreJobInitPurchase: transaction cost store failure for item %s: '%i' -> '%i'!",
					pItemDef->GetDefinitionName(),
					vecLineItems[iIndex].m_unCost,
					unPerItemPrice
				);
				return;
			}
		}

		apiRequest.SetPOSTParamUInt32( CFmtStr( "itemid[%d]", iLineItem ), unDefIndex );
		apiRequest.SetPOSTParamUInt32( CFmtStr( "amount[%d]", iLineItem ), unPerItemPrice * unQuantity );
		apiRequest.SetPOSTParamUInt32( CFmtStr( "qty[%d]", iLineItem ), unQuantity );
		apiRequest.SetPOSTParamString( CFmtStr( "description[%d]", iLineItem ), GGCGameBase()->LocalizeToken( pItemDef->GetItemBaseName(), eLanguage ) );
		apiRequest.SetPOSTParamString( CFmtStr( "category[%d]", iLineItem ), pEntry->m_pchCategoryTags );

		iLineItem++;
	}

	// Now that all line items have been computed, we can calculate a total price, which can be used to figure out if any
	// free items will be generated, which we use to check if enough backpack space is available.
	// Ensure enough backpack space exists
	CGCSharedObjectTypeCache *pTypeCache = pEconSOCache->GetTypeCache( CEconItem::k_nTypeID );
	if ( pTypeCache )
	{
		uint32 nNumConcreteItemsInPurchase = 0;

		FOR_EACH_VEC( vecItems, i )
		{
			item_definition_index_t usDefIndex = vecItems[i].m_unDefIndex;

			const CEconItemDefinition *pItemDef = GEconManager()->GetItemSchema()->GetItemDefinition( usDefIndex );
			if ( !pItemDef )
			{
				EmitError( SPEW_MICROTXN, "CGCStoreJobInitPurchase: User %s trying to buy invalid item %hu\n", SteamID.Render(), usDefIndex );
				return;
			}

			nNumConcreteItemsInPurchase += vecItems[i].m_unQuantity * pItemDef->GetNumConcreteItems();
		}

		// Allow game-specific accounting of the number of concrete items in a purchase.  For example, this transaction may include
		// TF map stamps, which would add 0 concrete items, but may add a world traveler's/map lover's hat if this is the first time
		// they're purchasing a map stamp.
		uint32 unTotalPrice = GetLineItemsTotalPrice( vecLineItems );
		nNumConcreteItemsInPurchase += GetNumAdditionalConcreteItemsForPurchase( pEconSOCache, vecItems, eCurrency, unTotalPrice );

		const uint32 unCurrentBackpackCount = pTypeCache->GetCount();
		const uint32 unMaxItems = pEconSOCache->GetNumBackpackSlotsAsPremiumAccount();
		if( ( unCurrentBackpackCount + nNumConcreteItemsInPurchase ) > unMaxItems )
		{
			Result.m_pUserMsgToken = "#StoreCheckout_NotEnoughRoom";
			Result.m_ePurchaseResult = k_EPurchaseResultNotEnoughBackpackSpace;
			return;
		}
	}

	// We have a transaction ID -- let the client know.
	Result.m_ulTxnID = schTxn.m_ulTxnID;

	// How many items do we have total? This can be different than the number of line items the client submitted
	// if we're tacking on bonus items, applying discounts and splitting stacks, etc.
	Assert( iLineItem == iExpectedLineItemCount );

	apiRequest.SetPOSTParamUInt32( "itemcount", iExpectedLineItemCount );
	
	// If the transaction is coming from the web and we've got a valid referrer URL, write it here.
	uint32 unUrlID = 0;		// Default to client
	if ( bIsWeb )
	{
		if ( pReferrerURL && pReferrerURL[0] )
		{
			const char *pchQuery =
				"DECLARE @NewURL VARCHAR(1024); "
				"SET @NewURL = ?; "
				"IF EXISTS( SELECT 1 FROM WebTxnReferrer WHERE URL = @NewURL ) "
				"BEGIN "
				"	SELECT ID FROM WebTxnReferrer WHERE URL = @NewURL "
				"END "
				"ELSE "
				"BEGIN "
				"	INSERT INTO WebTxnReferrer(URL) VALUES( @NewURL ) "
				"	SELECT CAST(@@IDENTITY AS INT) "
				"END";

			CSQLAccess sqlAccess;
			sqlAccess.AddBindParam( pReferrerURL );

			if ( !sqlAccess.BYieldingExecuteScalarUint32( "CGCStoreJobInitPurchase_WebReferrer", pchQuery, &unUrlID ) )
			{
				EmitError( SPEW_MICROTXN, "CGCStoreJobInitPurchase_WebReferrer: Failed to find or insert web referrer URL record\n" );
			}
		}
		else
		{
			unUrlID = ~(uint32)(0);	// Write a special value so we can differentiate between client purchases and Web purchases with no referring URL
		}
	}

	// Ready to send to Steam.
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "CGCStoreJobInitPurchase" );

	// Stuff the web referrer ID into the transaction record
	schTxn.m_ulWebReferrer = unUrlID;

	sqlAccess.BYieldingInsertRecord( &schTxn );
	FOR_EACH_VEC( vecLineItems, i )
	{
		sqlAccess.BYieldingInsertRecord( &vecLineItems[i] );
	}

	if ( !sqlAccess.BCommitTransaction() )
	{
		EmitError( SPEW_MICROTXN, "CGCStoreJobInitPurchase: Failed to commit transaction to SQL\n" );
		return;
	}

	// Send the API request to Steam
	KeyValuesAD pKVAPIResponse( "response" );
	Result.m_ePurchaseResult = SendMicrotransactionRequest( apiRequest, pKVAPIResponse );

	// Update the transaction state in SQL
	if ( k_EPurchaseResultOK == Result.m_ePurchaseResult )
	{
		schTxn.m_eStatus = k_EPurchaseStateWaitingForAuthorization;
		schTxn.m_ulSteamTxnID = pKVAPIResponse->GetUint64( "params/transid", 0 );

		if ( bIsWeb )
		{
			const char *pURL = pKVAPIResponse->GetString( "params/steamurl", NULL );
			if ( !pURL )
			{
				Result.m_fmtError = "Could not get URL from Steam.";
				return;
			}

			// We have our URL!
			Result.m_fmtURL = pURL;
		}
	}
	else
	{
		schTxn.m_eStatus = k_EPurchaseStateFailed;
	}

	if ( !sqlAccess.BYieldingUpdateRecord( 
		schTxn, 
		CSET_1_COL( CSchTFTransaction, k_iField_ulTxnID ), 
		CSET_2_COL( CSchTFTransaction, k_iField_ulSteamTxnID, k_iField_eStatus ) ) )
	{
		return;
	}

	Result.m_ePurchaseResult = k_EPurchaseResultOK;
}

void CGCEconStoreJobHandler::BYieldingFinalizeItemTransaction( bool bIsWeb, const CSteamID &SteamID, uint64 ulTxnID, FinalizeItemTransactionResult_t &Result )
{
	Result.m_ePurchaseResult = k_EPurchaseResultFail;
	Result.m_pUserMsgToken = "#StoreCheckout_ContactSupport";

	// 0 is the TxnID for any purchase that was made in Steam that was not made in our area
	// This could affect many records, and there is no way the user should be trying to finalize ID 0
	if ( 0 == ulTxnID )
	{
		Result.m_ePurchaseResult = k_EPurchaseResultInvalidParam;
		Result.m_pUserMsgToken = "#StoreCheckout_InvalidParam";
		return;
	}

	// Get the transaction just for the currency
	CSQLAccess sqlAccess;
	CSchTFTransaction schTransaction;
	schTransaction.m_ulTxnID = ulTxnID;
	if ( !sqlAccess.BYieldingReadRecordWithWhereColumns( &schTransaction, CSET_FULL( CSchTFTransaction ), CSET_1_COL( CSchTFTransaction, k_iField_ulTxnID ) ) )
	{
		Result.m_fmtError.sprintf( "CGCStoreJobFinalizePurchase Could not read TxnID %llu\n", ulTxnID );
		return;
	}

	// Set the transaction to Pending status
	uint32 cRowsUpdated;
	sqlAccess.AddBindParam( schTransaction.m_ulTxnID );
	sqlAccess.AddBindParam( SteamID.GetAccountID() );

	if ( !sqlAccess.BYieldingExecute( NULL, 
		"UPDATE TFTransaction SET Status = 3" /*k_EPurchaseStatePending*/ " WHERE TxnID = ? AND AccountID = ? AND Status = 2" /*k_EPurchaseStateWaitingForAuthorization*/,
		&cRowsUpdated ) )
	{
		return;
	}

	// Deal with the result
	if ( cRowsUpdated == 0 )
	{
		Result.m_fmtError.sprintf( "CGCStoreJobFinalizePurchase Could not update TxnID %llu to pending (status was %s)\n", ulTxnID, PchNameFromEPurchaseState( (EPurchaseState) schTransaction.m_eStatus ) );
		Result.m_ePurchaseResult = k_EPurchaseResultTxnNotFound;
		Result.m_pUserMsgToken = "#StoreCheckout_TransactionNotFound";
		return;
	}
	else if ( cRowsUpdated > 1 )
	{
		Result.m_fmtError.sprintf( "CGCStoreJobFinalizePurchase updated %d rows to k_EPurchaseStatePending. TxnID %llu\n", cRowsUpdated, ulTxnID );
		return;
	}

	// the transaction is pending now, even though the old copy we read from the DB still says Authorized
	schTransaction.m_eStatus = k_EPurchaseStatePending;

	// Send the finalize request to Steam
	CSteamAPIRequest apiRequest( k_EHTTPMethodPOST, cv_microtxn_interface.GetString(), "FinalizeTxn", 1 );
	apiRequest.SetPOSTParamUInt64( "orderid", schTransaction.m_ulTxnID );
	apiRequest.SetPOSTParamUInt32( "appid", GGCGameBase()->GetAppID() );

	KeyValuesAD pKVAPIResponse( "response" );
	Result.m_ePurchaseResult = SendMicrotransactionRequest( apiRequest, pKVAPIResponse );

	if ( Result.m_ePurchaseResult != k_EPurchaseResultOK )
	{
		// If we timed out then we didn't get a response from Steam, so we're not sure if we committed or not.
		// Leave it in pending and we'll ask. Otherwise, we know it's a failure, so mark the transaction as such
		if ( Result.m_ePurchaseResult != k_EPurchaseResultTimedOut )
		{
			// The commit failed
			sqlAccess.AddBindParam( schTransaction.m_ulTxnID );
			sqlAccess.AddBindParam( SteamID.GetAccountID() );
			sqlAccess.BYieldingExecute( NULL, 
				"UPDATE TFTransaction SET Status = 5" /*k_EPurchaseStateFailed*/ " WHERE TxnID = ? AND AccountID = ? AND Status = 3" /*k_EPurchaseStatePending*/ );
		}

		return;
	}

	CUtlVector< CEconItem * > vecItems;
	if( !YieldingCompleteTransaction( schTransaction, vecItems ) )
	{
		return;
	}

	// Add all the created items to the response message so the UI
	// on the client can grab them from the cache. CreateTransactionItems
	// already added the items to the cache on success
	int nNumActualItems = 0;
	FOR_EACH_VEC( vecItems, i )
	{
		FinalizeItemTransactionResult_t::ItemInfo_t curItemInfo;
		curItemInfo.m_ulItemID = vecItems[i]->GetItemID();
		curItemInfo.m_unOwnerID = vecItems[i]->GetAccountID();
		Result.m_vecItems.AddToTail( curItemInfo );

		if ( vecItems[i]->GetAccountID() == SteamID.GetAccountID() )
			++nNumActualItems;
	}

	// Success
	if ( bIsWeb )
	{
		Result.m_pUserMsgToken = ( nNumActualItems == 0 ) ? "#Web_StoreCheckout_PurchaseCompleteNoItems" : "#Web_StoreCheckout_PurchaseComplete";
	}
	else
	{
		Result.m_pUserMsgToken = "#StoreCheckout_TransactionCompleted";
	}
}


//-----------------------------------------------------------------------------
// Purpose: Handles the request for the latest store price sheet
//-----------------------------------------------------------------------------
class CGCEconJobGetUserData : public CGCEconStoreJob
{
public:
	CGCEconJobGetUserData( CGCEcon *pGCEcon ) : CGCEconStoreJob( pGCEcon ) {}
	virtual bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgStoreGetUserData> msg( pNetPacket );
		CProtoBufMsg<CMsgStoreGetUserDataResponse> msgResponse( k_EMsgGCStoreGetUserDataResponse, msg );

		// Check to see if the user needs a new price sheet
		msgResponse.Body().set_price_sheet_version( GEconManager()->GetPriceSheet()->GetVersionStamp() );

		if ( msg.Body().price_sheet_version() != GEconManager()->GetPriceSheet()->GetVersionStamp() )
		{
			const CUtlBuffer *pBufPriceSheet = GEconManager()->GetSerializedPriceSheet();
			msgResponse.Body().set_price_sheet( pBufPriceSheet->Base(), pBufPriceSheet->TellPut() );
		}

		// Now get the user details from Steam
		msgResponse.Body().set_result( k_EPurchaseResultFail );

		// store disabled, don't attempt to retrieve the pricesheet or any of that
		if ( cv_purchasing_disabled.GetInt() != 0 )
		{
			GGCGameBase()->BReplyToMessage( msgResponse, msg );
			return true;
		}

		CSteamAPIRequest apiReq( k_EHTTPMethodGET, cv_microtxn_interface.GetString(), "GetUserInfo", 1 );
		apiReq.SetGETParamUInt64( "steamid", msg.GetClientSteamID().ConvertToUint64() );

		KeyValuesAD pKVAPIResponse( "response" );
		msgResponse.Body().set_result( JobHandler()->SendMicrotransactionRequest( apiReq, pKVAPIResponse ) );

		if ( k_EPurchaseResultOK == msgResponse.Body().result() )
		{
			msgResponse.Body().set_currency( ECurrencyFromName( pKVAPIResponse->GetString( "params/currency" ) ) );
			msgResponse.Body().set_country( pKVAPIResponse->GetString( "params/country" ) );
		}
		else
		{
			EmitError( SPEW_MICROTXN, "\tsteamid: %s\n", msg.GetClientSteamID().Render() );
		}

		CEconUserSession *pSession = GGCGameBase()->YieldingGetLockedEconUserSession( msg.GetClientSteamID() );
		if ( NULL == pSession )
		{
			EmitInfo( SPEW_MICROTXN, 4, LOG_ALWAYS, "CGCStoreJobGetUserData could not get a session for %s\n", msg.GetClientSteamID().Render() );
			GGCGameBase()->BReplyToMessage( msgResponse, msg );
			return true;
		}

		// Opportunistically check to see if we need to expire the player's preview state when they query for a price list.
		pSession->YieldingExpirePreview();

		// allowed to see the store?
		if ( pSession->GetEconSOCache()->BAllowedToShop() == false )
		{
			msgResponse.Body().set_result( k_EPurchaseResultFail );
			GGCGameBase()->BReplyToMessage( msgResponse, msg );
			return true;
		}

		// add experiment data
		msgResponse.Body().set_featured_item_idx( GEconManager()->GetPriceSheet()->GetFeaturedItemIndex() );
		enum
		{
			kExperimentID_HatDescriptions	   = 0,
			kExperimentID_FeaturedItemPrice	   = 1,
			kExperimentID_ItemSort			   = 2,
			kExperimentID_FeaturedItemPrice2   = 3,
		};
		if ( cv_experiments_disabled.GetInt() == 0 )
		{		
			CUtlVector< CExperimentDefinition > &experimentDefs = GEconManager()->GetItemSchema()->GetExperiments();
			CGCSharedObjectTypeCache *pItemTypeCache = pSession->GetSOCache()->GetTypeCache( CEconExperiment::k_nTypeID, true );
			for ( uint32 i = 0; i < pItemTypeCache->GetCount(); ++i )
			{
				CEconExperiment *pExperiment = (CEconExperiment*)pItemTypeCache->GetObject( i );
				if ( pExperiment == NULL )
				{
					continue;
				}
				if ( pExperiment->Obj().m_unExperimentID >= (uint32)experimentDefs.Count() )
				{
					continue;
				}
				CExperimentDefinition &experimentDef = experimentDefs[ pExperiment->Obj().m_unExperimentID ];
				if ( experimentDef.IsEnabled() == false )
				{
					continue;
				}
				if ( pExperiment->Obj().m_unGroupNumber >= experimentDef.GetGroups().Count() )
				{
					continue;
				}
				//experiment_group_t &group = experimentDef.GetGroups()[ pExperiment->Obj().m_unGroupNumber ];
				switch ( experimentDef.GetID() )
				{
					case kExperimentID_HatDescriptions:
					{
						// group 0 is the control
						msgResponse.Body().set_show_hat_descriptions( pExperiment->Obj().m_unGroupNumber == 0 );
					}
					break;
					case kExperimentID_FeaturedItemPrice:
					case kExperimentID_FeaturedItemPrice2:
					{
						// assumes prices are sorted from highest to lowest
						if ( pExperiment->Obj().m_unGroupNumber > 0 )
						{
							msgResponse.Body().set_featured_item_idx( pExperiment->Obj().m_unGroupNumber - 1 );
						}
					}
					break;
					case kExperimentID_ItemSort:
					{
						msgResponse.Body().set_default_item_sort( pExperiment->Obj().m_unGroupNumber );
					}
					break;
				}

				// store experiment data
				msgResponse.Body().set_experiment_data( ( (uint64)pExperiment->Obj().m_unExperimentID << 32 ) | ( (uint64)pExperiment->Obj().m_unGroupNumber ) );
				break;
			}
		}

		const CGCEcon::tPopularItemsList& popular_items = GGCEcon()->GetPopularItems();
		FOR_EACH_VEC( popular_items, i )
		{
			msgResponse.Body().add_popular_items( popular_items[i].itemDef );
			if ( i >= 8 )
				break;
		}

		GGCGameBase()->BReplyToMessage( msgResponse, msg );
		return true;
	}
};

GC_REG_JOB( CGCEcon, CGCEconJobGetUserData, "CGCEconJobGetUserData", k_EMsgGCStoreGetUserData, k_EServerTypeGC )


//-----------------------------------------------------------------------------
// Purpose: User would like to purchase something
//-----------------------------------------------------------------------------
class CGCStoreJobInitPurchase : public CGCEconStoreJob
{
public:
	CGCStoreJobInitPurchase( CGCEcon *pGCEcon ) : CGCEconStoreJob( pGCEcon ) {}

private:
	void PostAlertAndFail( IProtoBufMsg& msg, CProtoBufMsg<CMsgGCStorePurchaseInitResponse>& msgResponse, const char *pszMessage )
	{
		// Spam the console.
		EmitError( SPEW_MICROTXN, pszMessage );

		// Alert via email.
		GGCGameBase()->PostAlert( k_EAlertTypeReport, true, pszMessage, NULL, true );

		// Tell the client something went wrong.
		msgResponse.Body().set_result( k_EPurchaseResultInvalidParam );
		GGCGameBase()->BReplyToMessage( msgResponse, msg );
	}

public:
	virtual bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgGCStorePurchaseInit> msg( pNetPacket );
		CProtoBufMsg<CMsgGCStorePurchaseInitResponse> msgResponse( k_EMsgGCStorePurchaseInitResponse, msg );
		
		msgResponse.Body().set_result( k_EPurchaseResultFail );
		msgResponse.Body().set_txn_id( 0 );

		const CSteamID SteamID( msg.Hdr().client_steam_id() );
		CEconUserSession *pSession = GGCGameBase()->YieldingGetLockedEconUserSession( SteamID );
		if ( NULL == pSession )
		{
			EmitError( SPEW_MICROTXN, "CGCStoreJobInitPurchase could not get a session for %s\n", SteamID.Render() );
			GGCGameBase()->BReplyToMessage( msgResponse, msg );
			return true;
		}

		const int iBaseLineItemCount = msg.Body().line_items_size();
		CUtlVector< CGCEconStoreJobHandler::ItemInfo_t > vecItems;
		for ( int i = 0; i < iBaseLineItemCount; ++i )
		{
			CGCEconStoreJobHandler::ItemInfo_t curItemInfo;

			curItemInfo.m_unDefIndex = msg.Body().line_items(i).item_def_id();
			curItemInfo.m_unPrice = msg.Body().line_items(i).cost_in_local_currency();
			curItemInfo.m_unQuantity = msg.Body().line_items(i).quantity();

			// Check for overflow
			if ( curItemInfo.m_unDefIndex != msg.Body().line_items(i).item_def_id() )
			{
				PostAlertAndFail( msg,
								  msgResponse,
								  CFmtStr( "CGCStoreJobInitPurchase: item definition mismatch during purchase init for %s: '%i' / '%i'!",
										   SteamID.Render(),
										   curItemInfo.m_unDefIndex,
										   curItemInfo.m_unDefIndex ).Access() );
				return true;
			}

			if ( curItemInfo.m_unPrice != msg.Body().line_items(i).cost_in_local_currency() )
			{
				PostAlertAndFail( msg,
								  msgResponse,
								  CFmtStr( "CGCStoreJobInitPurchase: item price mismatch during purchase init for %s: '%i' / '%i'!",
										   SteamID.Render(),
										   curItemInfo.m_unPrice,
										   msg.Body().line_items(i).cost_in_local_currency() ).Access() );
				return true;
			}

			if ( curItemInfo.m_unQuantity != msg.Body().line_items(i).quantity() )
			{
				PostAlertAndFail( msg,
								  msgResponse,
								  CFmtStr( "CGCStoreJobInitPurchase: quantity mismatch during purchase init for %s: '%i' / '%i'!",
										   SteamID.Render(),
										   curItemInfo.m_unQuantity,
										   msg.Body().line_items(i).quantity() ).Access() );
				return true;
			}

			vecItems.AddToTail( curItemInfo );
		}

		CGCEconStoreJobHandler::InitItemTransactionResult_t Result;
		JobHandler()->YieldingInitItemTransaction(
			false,
			vecItems,
			SteamID,
			(ECurrency)msg.Body().currency(),
			(ELanguage)msg.Body().language(),
			pSession->GetEconSOCache(),
			JobHandler()->EndingTrialAccount_GetUpgradeItem(),
			NULL,
			NULL,
			Result
		);

		// Set response before we potentially fail
		msgResponse.Body().set_result( Result.m_ePurchaseResult );

		// Did YieldingInitItemTransaction set an error message?
		if ( Result.m_fmtError.Length() )
		{
			Assert( Result.m_ePurchaseResult != k_EPurchaseResultOK );	// We should have a failure code set if there's an error string.
			EmitError( SPEW_MICROTXN, Result.m_fmtError.Access() );
		}
		else if ( Result.m_ePurchaseResult == k_EPurchaseResultOK )
		{
			msgResponse.Body().set_txn_id( Result.m_ulTxnID );
		}

		GGCGameBase()->BReplyToMessage( msgResponse, msg );

		return true;
	}
};

GC_REG_JOB( CGCEcon, CGCStoreJobInitPurchase, "CGCStoreJobInitPurchase", k_EMsgGCStorePurchaseInit, k_EServerTypeGC )


//-----------------------------------------------------------------------------
// Purpose: Cancels a transaction in progress
//-----------------------------------------------------------------------------
class CGCStoreJobCancelPurchase : public CGCEconStoreJob
{
public:
	CGCStoreJobCancelPurchase( CGCEcon *pGCEcon ) : CGCEconStoreJob( pGCEcon ) {}
	virtual bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CGCMsg<MsgGCStorePurchaseCancel_t> msg( pNetPacket );
		CGCMsg<MsgGCStorePurchaseCancelResponse_t> msgResponse( k_EMsgGCStorePurchaseCancelResponse, msg );

		msgResponse.Body().m_eResult = k_EPurchaseResultFail;

		CEconUserSession *pSession = GGCGameBase()->YieldingGetLockedEconUserSession( CSteamID( msg.Hdr().m_ulSteamID ) );
		if ( NULL == pSession )
		{
			EmitError( SPEW_MICROTXN, "CGCStoreJobCancelPurchase could not get a session for %s\n", CSteamID( msg.Hdr().m_ulSteamID ).Render() );
			GGCGameBase()->BReplyToMessage( msgResponse, msg );
			return false;
		}

		// 0 is the TxnID for any purchase that was made in Steam that was not made in our area
		// This could affect many records, and there is no way the user should be trying to cancel ID 0
		if ( 0 == msg.Body().m_ulTxnID )
		{
			msgResponse.Body().m_eResult = k_EPurchaseResultInvalidParam;
			GGCGameBase()->BReplyToMessage( msgResponse, msg );
			return true;
		}

		// Do the actual update
		CSQLAccess sqlAccess;
		uint32 cRowsUpdated;
		sqlAccess.AddBindParam( msg.Body().m_ulTxnID );
		sqlAccess.AddBindParam( CSteamID( msg.Hdr().m_ulSteamID ).GetAccountID() );

		if ( !sqlAccess.BYieldingExecute( NULL, 
				"UPDATE TFTransaction SET Status = 6" /*k_EPurchaseStateCanceled*/ " WHERE TxnID = ? AND AccountID = ? AND Status = 2" /*k_EPurchaseStateWaitingForAuthorization*/,
				&cRowsUpdated ) )
		{
			GGCGameBase()->BReplyToMessage( msgResponse, msg );
			return false;
		}

		// If there was an open transaction, it was canceled, otherwise, it wasn't. We don't need
		// to tell Steam that we're not completing the transaction
		if ( cRowsUpdated == 0 )
		{
			msgResponse.Body().m_eResult = k_EPurchaseResultTxnNotFound;
		}
		else if ( cRowsUpdated == 1 )
		{
			msgResponse.Body().m_eResult = k_EPurchaseResultOK;
		}
		else
		{
			EmitError( SPEW_MICROTXN, "CGCStoreJobCancelPurchase updated %d rows. TxnID %llu\n", cRowsUpdated, msg.Body().m_ulTxnID );
		}

		GGCGameBase()->BReplyToMessage( msgResponse, msg );
		return true;
	}
};

GC_REG_JOB( CGCEcon, CGCStoreJobCancelPurchase, "CGCStoreJobCancelPurchase", k_EMsgGCStorePurchaseCancel, k_EServerTypeGC )


//-----------------------------------------------------------------------------
// Purpose: Finalizes a transaction
//-----------------------------------------------------------------------------
class CGCStoreJobFinalizePurchase : public CGCEconStoreJob
{
public:
	CGCStoreJobFinalizePurchase( CGCEcon *pGCEcon ) : CGCEconStoreJob( pGCEcon ) {}
	virtual bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CGCMsg<MsgGCStorePurchaseFinalize_t> msg( pNetPacket );
		CGCMsg<MsgGCStorePurchaseFinalizeResponse_t> msgResponse( k_EMsgGCStorePurchaseFinalizeResponse, msg );

		CSteamID SteamID( msg.Hdr().m_ulSteamID );

		CGCEconStoreJobHandler::FinalizeItemTransactionResult_t Result;
		JobHandler()->BYieldingFinalizeItemTransaction(
			false,
			SteamID,
			msg.Body().m_ulTxnID,
			Result
		);

		msgResponse.Body().m_eResult = Result.m_ePurchaseResult;
		msgResponse.Body().m_cItemIDs = Result.m_vecItems.Count();
		
		if ( Result.m_fmtError.Length() )
		{
			EmitError( SPEW_MICROTXN, Result.m_fmtError.Access() );
		}

		if ( Result.m_ePurchaseResult == k_EPurchaseResultOK )
		{
			FOR_EACH_VEC( Result.m_vecItems, i )
			{
				msgResponse.AddUint64Data( Result.m_vecItems[i].m_ulItemID );
			}
		}

		GGCGameBase()->BReplyToMessage( msgResponse, msg );

		return true;
	}

};

GC_REG_JOB( CGCEcon, CGCStoreJobFinalizePurchase, "CGCStoreJobFinalizePurchase", k_EMsgGCStorePurchaseFinalize, k_EServerTypeGC )


//-----------------------------------------------------------------------------
// Purpose: Processes the settlement report from Steam
//-----------------------------------------------------------------------------
class CGCEconJobProcessSettlement : public CGCEconStoreJob
{
public:
	CGCEconJobProcessSettlement( CGCGameBase *pGCGameBase ) : CGCEconStoreJob( pGCGameBase ), m_unLatestTimestamp( 0 ) {}
	virtual bool BYieldingRunJob( void *pvStartParam );

private:

	bool BYieldingSettleOrder( KeyValues *pkvOrder );


	RTime32 m_unLatestTimestamp;
};


bool BYieldingFlagTransaction( CSchTFTransaction & schTransaction, EPurchaseState eDesiredState );
bool BYieldingFlagTransaction( uint64 ulTxnID, EPurchaseState eDesiredState, uint32 unFlagger );

//-----------------------------------------------------------------------------
// Purpose: starts a settlement job is there isn't one running already
//-----------------------------------------------------------------------------
static JobID_t g_jobIDSettlement = k_GIDNil;

void StartStoreSettlementJob()
{
	// only do this if purchasing is turned on
	if( cv_purchasing_disabled.GetInt() != 0 )
		return;

	// do nothing if we're still running the last one
	if( GGCGameBase()->GetJobMgr().BJobExists( g_jobIDSettlement ) )
		return;

	CGCEconJobProcessSettlement *pJob = new CGCEconJobProcessSettlement( GGCGameBase() );
	pJob->StartJob( NULL );
	g_jobIDSettlement = pJob->GetJobID();
}


//-----------------------------------------------------------------------------
// Purpose: A con command to run the settlement report now
//-----------------------------------------------------------------------------
GC_CON_COMMAND( run_settlement, "Runs the settlement report right now" )
{
	StartStoreSettlementJob();
}


//-----------------------------------------------------------------------------
// Purpose: Fetches the report from Steam and calls SettleOrder on each order
//-----------------------------------------------------------------------------
bool CGCEconJobProcessSettlement::BYieldingRunJob( void *pvStartParam )
{
	// read the last settlement time
	CSQLAccess sqlAccess;
	RTime32 unPreviousSettlement;
	if( !sqlAccess.BYieldingExecuteSingleResult<uint32, uint32>( "Read Settlement Time", "SELECT LastSettlement FROM Status", k_EGCSQLType_int32, &unPreviousSettlement, NULL ) )
	{
		EmitError( SPEW_MICROTXN, "Unable to run settlement report because last settlement time couldn't be read\n" );
		return false;
	}

	// fetch the report from Steam
	CSteamAPIRequest apiReq( k_EHTTPMethodGET, cv_microtxn_interface.GetString(), "GetReport", 2 );
	apiReq.SetGETParamUInt32( "appid", GGCGameBase()->GetAppID() );
	apiReq.SetGETParamString( "time", CRTime::RTime32ToRFC3339UTCString( unPreviousSettlement ) );
	apiReq.SetGETParamString( "type", "settlement" );
	apiReq.SetGETParamInt32( "maxresults", cv_settlement_max_results.GetInt() );

	KeyValuesAD pKVAPIResponse( "response" );
	EPurchaseResult eResult = JobHandler()->SendMicrotransactionRequest( apiReq, pKVAPIResponse );
	if( eResult != k_EPurchaseResultOK )
	{
		EmitError( SPEW_MICROTXN, "Failed to get Settlement report from Steam: %s\n", PchNameFromEPurchaseResult( eResult ) );
		return false;
	}
	
	KeyValues *pkvOrders = pKVAPIResponse->FindKey( "params/orders" );
	if( !pkvOrders )
	{
		EmitError( SPEW_MICROTXN, "Failed to parse Settlement report from Steam\n" );
		return false;
	}

	EmitInfo( SPEW_MICROTXN, 2, 2, "Running settlement report from %s:\n", CRTime::RTime32ToRFC3339UTCString( unPreviousSettlement ) );

	// loop through the results processing each transaction
	bool bSettledAll = true;
	m_unLatestTimestamp = unPreviousSettlement;
	uint32 unCount = 0, unSuccessful = 0;
	FOR_EACH_TRUE_SUBKEY( pkvOrders, pkvOrder )
	{
		bool bSettled = BYieldingSettleOrder( pkvOrder );
		unCount++;
		if( bSettled )
			unSuccessful++;
		bSettledAll = bSettledAll && bSettled;
	}

	EmitInfo( SPEW_MICROTXN, 2, 2, "Settlement complete. %d of %d settled\n", unSuccessful, unCount );

	// if we settled everything and we have a newer timestamp, set that in 
	// the DB for next time
	if( bSettledAll )
	{
		if( m_unLatestTimestamp > unPreviousSettlement )
		{
			EmitInfo( SPEW_MICROTXN, 2, 2, "\tUpdating last settlement time to %s\n", CRTime::RTime32ToRFC3339UTCString( m_unLatestTimestamp ) );

			sqlAccess.AddBindParam( m_unLatestTimestamp );
			uint32 unRowsAffected = 0;
			if( !sqlAccess.BYieldingExecute( "Write Settlement Time", "UPDATE Status SET LastSettlement=?", &unRowsAffected ) )
			{
				EmitError( SPEW_MICROTXN, "Unable to update settlement time in database\n" );
				return true;
			}

			if( unRowsAffected != 1 )
			{
				EmitError( SPEW_MICROTXN, "Wrote %d rows instead of 1 when writing settlement time\n", unRowsAffected );
				return true;
			}
		}
		else
		{
			EmitError( SPEW_MICROTXN, "\tNot updating last settlement time despite settling everything. Previous: %s  Latest:%s\n", CRTime::RTime32ToRFC3339UTCString( unPreviousSettlement ), CRTime::RTime32ToRFC3339UTCString( m_unLatestTimestamp ) );
		}
	}
	else
	{
		static bool s_bAlertedFailedSettleTxn = false;
		if( !s_bAlertedFailedSettleTxn )
		{
			GGCBase()->PostAlert( k_EAlertTypeReport, false, CFmtStr( "%d transactions failed to process in settlement report", unCount - unSuccessful ) );
			s_bAlertedFailedSettleTxn = true;
		}
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: If the transaction exists, read it. Otherwise, insert it
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::BYieldingInsertOrReadTransaction( CSchTFTransaction & schTransaction, KeyValues *pkvOrder, EPurchaseState eStatusToInsert )
{
	CSQLAccess sqlAccess;

	static const char *pchQueryPrefix = "DECLARE @SteamTxnID BIGINT "
		"SET @SteamTxnID = ? "
		"IF EXISTS( SELECT TOP 1 * FROM TFTransaction WITH (updlock, tablock, holdlock) WHERE SteamTxnID = @SteamTxnID ) BEGIN "
		"SELECT TxnID, AccountID, TimeInit, TimeLastMod, Currency, Status FROM TFTransaction WHERE SteamTxnID = @SteamTxnID END  ELSE BEGIN ";

	// populate the transaction from the order with the values we're going to insert
	schTransaction.m_ulTxnID = pkvOrder->GetUint64( "orderid", 0 );
	if( schTransaction.m_ulTxnID == 0 )
		schTransaction.m_ulTxnID = GEconManager()->GetNextOrderID();
	schTransaction.m_ulSteamTxnID = pkvOrder->GetUint64( "transid", 0 );
	schTransaction.m_unAccountID = CSteamID( pkvOrder->GetUint64( "steamid", 0 ) ).GetAccountID();
	schTransaction.m_RTime32Init = schTransaction.m_RTime32LastMod = CRTime::RTime32FromRFC3339UTCString( pkvOrder->GetString( "time", "0" ) );
	schTransaction.m_eStatus = eStatusToInsert;
	schTransaction.m_eCurrency = ECurrencyFromName( pkvOrder->GetString( "currency", "usd" ) );

	// if we don't have a valid Steam TxnID, don't insert anything
	if( schTransaction.m_ulSteamTxnID == 0 )
	{
		EmitError( SPEW_MICROTXN, "Failed to parse SteamTxnID\n", schTransaction.m_ulSteamTxnID );
		return false;
	}

	CUtlString sQuery = pchQueryPrefix;
	sqlAccess.AddBindParam( schTransaction.m_ulSteamTxnID );

	static CFmtStr1024 sInsertTxnQuery;
	if( !sInsertTxnQuery.Length() )
		BuildInsertStatementText( &sInsertTxnQuery, schTransaction.GetPRecordInfo() );

	// we'll replace this with the one we read if we read one

	sqlAccess.BBeginTransaction( "ProcessTransaction" );

	sqlAccess.AddBindParam( schTransaction.m_ulTxnID );
	sqlAccess.AddBindParam( schTransaction.m_ulSteamTxnID );
	sqlAccess.AddBindParam( schTransaction.m_unAccountID );
	sqlAccess.AddBindParam( schTransaction.m_RTime32Init );
	sqlAccess.AddBindParam( schTransaction.m_RTime32LastMod );
	sqlAccess.AddBindParam( schTransaction.m_eCurrency );
	sqlAccess.AddBindParam( schTransaction.m_eStatus );
	sqlAccess.AddBindParam( schTransaction.m_ulWebReferrer );

	sQuery+= sInsertTxnQuery ;

	KeyValues *pkvItems = pkvOrder->FindKey( "items" );
	if( !pkvItems )
	{
		EmitError( SPEW_MICROTXN, "Unable to find items in steam TXN %llu\n", schTransaction.m_ulSteamTxnID );
	}

	unsigned char ucLine = 0;
	FOR_EACH_TRUE_SUBKEY( pkvItems, pkvItem )
	{
		// The GC only supports one item per line, so quantity should be 1
		Assert( pkvItem->GetInt( "qty", 0 ) == 1 );

		static CFmtStr1024 sInsertLineItemQuery;
		if( !sInsertLineItemQuery.Length() )
		{
			CSchTxnLineItem schLineItem;
			BuildInsertStatementText( &sInsertLineItemQuery, schLineItem.GetPRecordInfo() );
		}

		sQuery+= "; ";

		sqlAccess.AddBindParam( schTransaction.m_ulTxnID );
		sqlAccess.AddBindParam( schTransaction.m_ulSteamTxnID );
		sqlAccess.AddBindParam( ucLine++ );
		sqlAccess.AddBindParam( 0 ); // item ID
		sqlAccess.AddBindParam( pkvItem->GetInt( "itemid", 0 ) );
		sqlAccess.AddBindParam( pkvItem->GetInt( "amount", 0 ) );
		sQuery += sInsertLineItemQuery;
	}

	sQuery += " END";

	sqlAccess.BYieldingExecute( FILE_AND_LINE, sQuery );
	if( !sqlAccess.BCommitTransaction() )
	{
		EmitError( SPEW_MICROTXN, "Failed to insert new transaction for steamTxdID %llu\n", schTransaction.m_ulSteamTxnID );
		return false;
	}

	if( sqlAccess.GetResultSetCount() > 0 && sqlAccess.GetResultSetRowCount( 0 ) == 1 )
	{
		// we read the transaction because it was already there
		CSQLRecord rec = sqlAccess.GetResultRecord( 0, 0 );
		rec.BGetUint64Value( 0, &schTransaction.m_ulTxnID );
		rec.BGetUint32Value( 1, &schTransaction.m_unAccountID );
		rec.BGetUint32Value( 2, &schTransaction.m_RTime32Init );
		rec.BGetUint32Value( 3, &schTransaction.m_RTime32LastMod );
		rec.BGetUint8Value( 4, &schTransaction.m_eCurrency );
		rec.BGetUint8Value( 5, &schTransaction.m_eStatus );
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Processes a single order in via a queried transaction
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::BYieldingProcessTransaction( uint64 ulTxnID )
{
	// fetch the report from Steam
	CSteamAPIRequest apiReq( k_EHTTPMethodGET, cv_microtxn_interface.GetString(), "QueryTxn", 1 );
	apiReq.SetGETParamUInt32( "appid", GGCGameBase()->GetAppID() );
	apiReq.SetGETParamUInt64( "transid", ulTxnID );

	KeyValuesAD pKVAPIResponse( "response" );
	EPurchaseResult eResult = SendMicrotransactionRequest( apiReq, pKVAPIResponse );
	if( eResult != k_EPurchaseResultOK )
	{
		EmitError( SPEW_MICROTXN, "Failed to get query report from Steam: %s\n", PchNameFromEPurchaseResult( eResult ) );
		return false;
	}

	KeyValues *pkvOrder = pKVAPIResponse->FindKey( "params" );
	if( !pkvOrder )
	{
		EmitError( SPEW_MICROTXN, "Failed to parse query report from Steam\n" );
		return false;
	}

	EmitInfo( SPEW_MICROTXN, 3, 2, "Adding transaction %llu\n", pkvOrder->GetUint64( "transid", 0 ) );
	CSchTFTransaction schTransaction;

	// we don't know our referrer, so assume it's from the client
	schTransaction.m_ulWebReferrer = 0;

	if( !BYieldingInsertOrReadTransaction( schTransaction, pkvOrder, k_EPurchaseStatePending ) )
	{
		return false;
	}


	CGCEconStoreJobHandler::OrderToProcess_t order;
	order.m_ulTxnID = schTransaction.m_ulTxnID;
	order.m_ulSteamTxnID = schTransaction.m_ulSteamTxnID;
	order.m_steamID = CSteamID( pkvOrder->GetUint64( "steamid", 0 ) );
	order.m_unTime = CRTime::RTime32FromRFC3339UTCString( pkvOrder->GetString( "time", "0" ) );
	const char *pchStatusName = pkvOrder->GetString( "status", "unknown" );
	order.m_eStatus = EPurchaseReportStatusFromName( pchStatusName );
	order.m_eCurrency = (ECurrency) schTransaction.m_eCurrency;

	return BYieldingFinishProcessing( order, schTransaction );
}


//-----------------------------------------------------------------------------
// Purpose: Processes a single order in the settlement report
//-----------------------------------------------------------------------------
bool CGCEconJobProcessSettlement::BYieldingSettleOrder( KeyValues *pkvOrder )
{
	CGCEconStoreJobHandler::OrderToProcess_t order;
	order.m_ulTxnID = pkvOrder->GetUint64( "orderid", 0 );
	order.m_ulSteamTxnID = pkvOrder->GetUint64( "transid", 0 );
	order.m_steamID = CSteamID( pkvOrder->GetUint64( "steamid", 0 ) );
	order.m_unTime = CRTime::RTime32FromRFC3339UTCString( pkvOrder->GetString( "time", "0" ) );
	const char *pchStatusName = pkvOrder->GetString( "status", "unknown" );
	order.m_eStatus = EPurchaseReportStatusFromName( pchStatusName );
	order.m_eCurrency = ECurrencyFromName( pkvOrder->GetString( "currency", "usd" ) );

	EmitInfo( SPEW_MICROTXN, 3, 2, "Settling transaction %llu (steam txn %llu) at %s: status %s\n", order.m_ulTxnID, order.m_ulSteamTxnID, CRTime::RTime32ToRFC3339UTCString( order.m_unTime), PchNameFromEPurchaseReportStatus( order.m_eStatus ) );

	if( !order.m_ulSteamTxnID || !order.m_steamID.IsValid() || !order.m_unTime || order.m_eStatus == k_EPurchaseReportStatusUnknown || (order.m_ulTxnID != 0 && order.m_eCurrency == k_ECurrencyInvalid ) )
	{
		if( !order.m_ulTxnID )
			EmitError( SPEW_MICROTXN, "Unable to read all required fields for Steam TXN %llu. order id = %llu\n", order.m_ulSteamTxnID, order.m_ulTxnID );
		if ( !order.m_ulSteamTxnID )
			EmitError( SPEW_MICROTXN, "Unable to read all required fields for Steam TXN %llu.\n", order.m_ulSteamTxnID );
		if ( !order.m_steamID.IsValid() )
			EmitError( SPEW_MICROTXN, "Unable to read all required fields for Steam TXN %llu. steam id invalid = %s (%llu)\n", order.m_ulSteamTxnID, order.m_steamID.Render(), order.m_steamID.ConvertToUint64() );
		if ( !order.m_unTime )
			EmitError( SPEW_MICROTXN, "Unable to read all required fields for Steam TXN %llu. time = %u\n", order.m_ulSteamTxnID, order.m_unTime );
		if ( order.m_eStatus == k_EPurchaseReportStatusUnknown )
			EmitError( SPEW_MICROTXN, "Unable to read all required fields for Steam TXN %llu. status = %s (%u)\n", order.m_ulSteamTxnID, pchStatusName, order.m_eStatus );
		if ( order.m_eCurrency == k_ECurrencyInvalid )
			EmitError( SPEW_MICROTXN, "Unable to read all required fields for Steam TXN %llu. currency = %s\n", order.m_ulSteamTxnID, order.m_eCurrency );
		return false;
	}

	// remember the latest time so we can skip these transactions next time
	if( order.m_unTime > m_unLatestTimestamp )
		m_unLatestTimestamp = order.m_unTime;

	// column sets for reading transactions
	static const CColumnSet csetRead = CSET_6_COL( CSchTFTransaction, k_iField_ulTxnID, k_iField_ulSteamTxnID, k_iField_unAccountID, k_iField_RTime32LastMod , k_iField_eCurrency, k_iField_eStatus );
	static const CColumnSet csetWhereTxnID = CSET_1_COL( CSchTFTransaction, k_iField_ulTxnID );
	static const CColumnSet csetWhereSteamTxnID = CSET_1_COL( CSchTFTransaction, k_iField_ulSteamTxnID );
	const CColumnSet csetWhere = order.m_ulTxnID == 0 ? csetWhereSteamTxnID : csetWhereTxnID;

	// read our transaction info for this transaction
	CSchTFTransaction schTransaction;
	schTransaction.m_ulTxnID = order.m_ulTxnID;
	schTransaction.m_ulSteamTxnID = order.m_ulSteamTxnID;
	CSQLAccess sqlAccess;
	if( sqlAccess.BYieldingReadRecordWithWhereColumns( &schTransaction, csetRead, csetWhere ) )
	{
		if( order.m_ulTxnID == 0 )
		{
			order.m_ulTxnID = schTransaction.m_ulTxnID;
		}
	}
	else
	{
		// we don't know our referrer, so assume it's from the client
		schTransaction.m_ulWebReferrer = 0;

		if( order.m_eStatus == k_EPurchaseReportStatusFailed )
		{
			EmitError( SPEW_MICROTXN, "Inserting failed Txn to allow settlement to continue: TxnID: %llu, SteamTxnID: %llu, AccountID: %s, time: %s, currency: %s\n", 
				order.m_ulTxnID, order.m_ulSteamTxnID, order.m_steamID.Render(), CRTime::RTime32ToRFC3339UTCString( order.m_unTime ), PchNameFromECurrency( order.m_eCurrency )  );

			if( !JobHandler()->BYieldingInsertOrReadTransaction( schTransaction, pkvOrder, k_EPurchaseStateFailed ) )
			{
				EmitError( SPEW_MICROTXN, "Failed at even inserting the failed Txn: TxnID: %llu, SteamTxnID: %llu, AccountID: %s, time: %s, currency: %s\n", 
					order.m_ulTxnID, order.m_ulSteamTxnID, order.m_steamID.Render(), CRTime::RTime32ToRFC3339UTCString( order.m_unTime ), PchNameFromECurrency( order.m_eCurrency )  );
				return false;
			}
		}
		else if( order.m_ulTxnID == 0 )
		{
			EmitInfo( SPEW_MICROTXN, 3, LOG_ALWAYS, "Inserting orderid=0 Txn to allow settlement to continue: TxnID: %llu, SteamTxnID: %llu, AccountID: %s, time: %s, currency: %s\n", 
				order.m_ulTxnID, order.m_ulSteamTxnID, order.m_steamID.Render(), CRTime::RTime32ToRFC3339UTCString( order.m_unTime ), PchNameFromECurrency( order.m_eCurrency )  );
			if( !JobHandler()->BYieldingInsertOrReadTransaction( schTransaction, pkvOrder, k_EPurchaseStatePending ) )
			{
				EmitError( SPEW_MICROTXN, "Failed at inserting the orderid=0 Txn: TxnID: %llu, SteamTxnID: %llu, AccountID: %s, time: %s, currency: %s\n", 
					order.m_ulTxnID, order.m_ulSteamTxnID, order.m_steamID.Render(), CRTime::RTime32ToRFC3339UTCString( order.m_unTime ), PchNameFromECurrency( order.m_eCurrency )  );
				return false;
			}
		}
		else
		{
			EmitError( SPEW_MICROTXN, "SQL query to read transaction %llu failed\n", order.m_ulTxnID );
			return false;
		}
	}

	return JobHandler()->BYieldingFinishProcessing( order, schTransaction );
}


//-----------------------------------------------------------------------------
// Purpose: Processes an order based on its state
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::BYieldingFinishProcessing( const OrderToProcess_t & order, CSchTFTransaction & schTransaction )
{
	// process the transaction based on its state
	switch( order.m_eStatus )
	{
	case k_EPurchaseReportStatusPending: return true; // just ignore these
	case k_EPurchaseReportStatusInDispute: return BYieldingProcessDisputedOrder( order, schTransaction);
	case k_EPurchaseReportStatusSucceeded: return BYieldingProcessSucceededOrder( order, schTransaction );
	case k_EPurchaseReportStatusFailed: return BYieldingProcessFailedOrder( order, schTransaction );
	case k_EPurchaseReportStatusRefunded: return BYieldingProcessRefundedOrder( order, schTransaction );
	case k_EPurchaseReportStatusChargeback: return BYieldingProcessChargebackOrder( order, schTransaction );
	}

	return false;
}


//-----------------------------------------------------------------------------
// Purpose: Processes an order that steam recorded as succeeded
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::BYieldingProcessSucceededOrder( const OrderToProcess_t & order, CSchTFTransaction & schTransaction )
{
	switch( schTransaction.m_eStatus )
	{
		case k_EPurchaseStateInit:
		case k_EPurchaseStateWaitingForAuthorization:
		case k_EPurchaseStatePending:
			// transactions in any of these states need their items created
			return BYieldingCompleteTransaction( schTransaction );

		case k_EPurchaseStateComplete:
			// if the transaction is already completed, there's nothing to do
			return true;

		case k_EPurchaseStateFailed:
		case k_EPurchaseStateCanceled:
		case k_EPurchaseStateRefunded:
		case k_EPurchaseStateChargeback:
		case k_EPurchaseStateChargebackReversed:
			// this shouldn't happen. Flag this transaction to be reviewed by a support person
			return BYieldingFlagTransaction( schTransaction, k_EPurchaseStateComplete );
	}

	return false;
}


//-----------------------------------------------------------------------------
// Purpose: Processes an order that Steam recorded as failed
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::BYieldingProcessFailedOrder( const OrderToProcess_t & order, CSchTFTransaction & schTransaction )
{
	switch( schTransaction.m_eStatus )
	{
		case k_EPurchaseStateInit:
		case k_EPurchaseStateWaitingForAuthorization:
		case k_EPurchaseStatePending:
			// transactions in any of these states can switch to Failed automatically
			return BYieldingFailTransaction( schTransaction );

		case k_EPurchaseStateCanceled:
		case k_EPurchaseStateFailed:
			// if the transaction is already failed, there's nothing to do
			// The GC has an extra state for canceled that means the same thing
			// as failed, so that's ok too.
			return true;

		case k_EPurchaseStateComplete:
		case k_EPurchaseStateRefunded:
		case k_EPurchaseStateChargeback:
		case k_EPurchaseStateChargebackReversed:
			// this shouldn't happen. Flag this transaction to be reviewed by a support person
			return BYieldingFlagTransaction( schTransaction, k_EPurchaseStateFailed );
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Processes an order that Steam recorded as Refunded
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::BYieldingProcessRefundedOrder( const OrderToProcess_t & order, CSchTFTransaction & schTransaction )
{
	// if the transaction isn't already marked as refunded
	if( schTransaction.m_eStatus != k_EPurchaseStateRefunded )
	{
		if( BYieldingAttemptRemovePurchase( schTransaction, k_EPurchaseStateRefunded ) )
		{
			EmitInfo( SPEW_MICROTXN, 3, 2, "Successfully refunded Txn %llu\n", schTransaction.m_ulTxnID );
			return true;
		}
		else
		{
			// flag all refunded transactions we can't roll back for support to review
			return BYieldingFlagTransaction( schTransaction, k_EPurchaseStateRefunded );
		}
	}
	else
	{
		return true;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Processes an order that Steam recorded as a Chargeback
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::BYieldingProcessChargebackOrder( const OrderToProcess_t & order, CSchTFTransaction & schTransaction )
{
	// if the transaction isn't already marked as chargeback
	if( schTransaction.m_eStatus != k_EPurchaseStateChargeback )
	{
		if( BYieldingAttemptRemovePurchase( schTransaction, k_EPurchaseStateChargeback ) )
		{
			EmitInfo( SPEW_MICROTXN, 3, 2, "Successfully charged back Txn %llu\n", schTransaction.m_ulTxnID );
			return true;
		}
		else
		{
			// flag all chargedback transactions we can't roll back for support to review
			return BYieldingFlagTransaction( schTransaction, k_EPurchaseStateChargeback );
		}
	}
	else
	{
		return true;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Creates items for an order that the GC thinks is pending, but Steam
//			thinks is Complete.
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::BYieldingCompleteTransaction( CSchTFTransaction & schTransaction )
{
	CUtlVector< CEconItem * > vecItems;
	EPurchaseResult eResult = YieldingCompleteTransaction( schTransaction, vecItems );
	return eResult == k_EPurchaseResultOK;
}


//-----------------------------------------------------------------------------
// Purpose: Processed orders that Steam considers disputed..
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::BYieldingProcessDisputedOrder( const OrderToProcess_t & order, CSchTFTransaction & schTransaction )
{
	// for now just consider these settled
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Marks a GC transaction as failed to match that Steam thinks the
//			transaction is failed. This does not remove any items.
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::BYieldingFailTransaction( CSchTFTransaction & schTransaction )
{
	// Update the transaction record to success
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( schTransaction.m_ulTxnID );
	sqlAccess.AddBindParam( schTransaction.m_unAccountID );
	sqlAccess.AddBindParam( schTransaction.m_eStatus );
	if( !sqlAccess.BYieldingExecute( NULL, 
		"UPDATE TFTransaction SET Status = 5" /*k_EPurchaseStateFailed*/ " WHERE TxnID = ? AND AccountID = ? AND Status = ?" ) )
	{
		EmitError( SPEW_MICROTXN, "Failed to commit SQL transaction for failing Txn %llu\n", schTransaction.m_ulTxnID );
		return false;
	}
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Marks a GC transaction as failed to match that Steam thinks the
//			transaction is failed. This does not remove any items.
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::BYieldingFindAllTransactionItems( CUtlVector<uint64> & vecItemIDs, CSchTFTransaction & schTransaction )
{
	CSQLAccess sqlAccess;

	// read the line items for this transaction
	sqlAccess.AddBindParam( schTransaction.m_ulTxnID );
	CUtlVector<CSchTxnLineItem> vecLineItems;
	if( !sqlAccess.BYieldingReadRecordsWithWhereClause( &vecLineItems, "TxnID = ?", CSET_FULL( CSchTxnLineItem ) ) )
	{
		EmitError( SPEW_MICROTXN, "Filed to read line items for Txn %llu\n", schTransaction.m_ulTxnID );
		return false;
	}

	// walk through that list of items looking for bundles
	FOR_EACH_VEC( vecLineItems, nLineItem )
	{
		CSchTxnLineItem & schLineItem = vecLineItems[nLineItem];

		const CEconItemDefinition *pDefn = GEconManager()->GetItemSchema()->GetItemDefinition( schLineItem.m_usDefIndex );
		if( !pDefn )
		{
			EmitError( SPEW_MICROTXN, "Unable to find defindex %d in Txn %llu\n", schLineItem.m_usDefIndex, schTransaction.m_ulTxnID );
			return false;
		}

		if( !pDefn->GetBundleInfo() )
		{
			// if there's no bundle on this item definition, this is just one of the items we're looking for
			vecItemIDs.AddToTail( schLineItem.m_ulItemID );
		}
		else
		{
			// read the audit history for the list of item IDs
			const char *pchUnpackQuery = "OwnerID = ? AND action = 36 AND Data = ? " // unpack bundle action
				"AND TimeStamp = (SELECT TimeStamp FROM ItemAudit WHERE Action = 14 AND ItemID = ? )"; // purchase action
			sqlAccess.AddBindParam( schTransaction.m_unAccountID );
			sqlAccess.AddBindParam( schLineItem.m_ucLine );
			sqlAccess.AddBindParam( schLineItem.m_ulItemID );

			CUtlVector<CSchItemAudit> vecBundleAudit;
			if( !sqlAccess.BYieldingReadRecordsWithWhereClause( &vecBundleAudit, pchUnpackQuery, CSET_1_COL( CSchItemAudit, k_iField_ulItemID ) ) )
			{
				EmitError( SPEW_MICROTXN, "Unable to read audit records for bundle in line %d in Txn %llu\n", schLineItem.m_ucLine, schTransaction.m_ulTxnID );
				return false;
			}

			// add all these item IDs to the list
			FOR_EACH_VEC( vecBundleAudit, nBundleItem )
			{
				vecItemIDs.AddToTail( vecBundleAudit[nBundleItem].m_ulItemID );
			}
		}
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Attempts to remove the purchased items from the backpack of the 
//			purchaser.  Fails if any items are missing.
//-----------------------------------------------------------------------------
bool CGCEconStoreJobHandler::BYieldingAttemptRemovePurchase( CSchTFTransaction & schTransaction, EPurchaseState ePurchaseState )
{
	// read all the item IDs for this Txn
	CUtlVector<uint64> vecItemIDs;
	if( !BYieldingFindAllTransactionItems( vecItemIDs, schTransaction ) )
		return false;

	// load this guy's cache
	CSteamID steamID( schTransaction.m_unAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	CGCSharedObjectCache *pSOCache = GGCGameBase()->YieldingGetLockedSOCache( steamID );
	if( !pSOCache )
	{
		EmitError( SPEW_MICROTXN, "Unable to find SO cache for %s to remove purchase %llu\n", steamID.Render(), schTransaction.m_ulTxnID );
		return false;
	}

	// find all the items
	CUtlVector< CEconItem * > vecItems;
	FOR_EACH_VEC( vecItemIDs, nItem )
	{
		CEconItem queryItem;
		queryItem.SetItemID( vecItemIDs[nItem] );
		CEconItem *pItem = (CEconItem *)pSOCache->FindSharedObject( queryItem );
		if( !pItem )
		{
			EmitInfo( SPEW_MICROTXN, 3, 3, "Unable to find item %llu in %s's backpack when removing txn %llu\n", queryItem.GetItemID(), steamID.Render(), schTransaction.m_ulTxnID );
		}
		else
		{
			vecItems.AddToTail( pItem );
		}
	}

	// if we don't have all the items, give up
	if( vecItems.Count() != vecItemIDs.Count() )
	{
		EmitInfo( SPEW_MICROTXN, 2, 3, "%s's backpack is missing %d items when removing txn %llu\n", steamID.Render(), vecItemIDs.Count() - vecItems.Count(), schTransaction.m_ulTxnID );
		GGCGameBase()->UnlockSteamID( steamID );
		return false;
	}

	// prep a transaction with all the item changes
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "RemovePurchase" );


	FOR_EACH_VEC( vecItems, nItem )
	{
		CEconItem *pItem = vecItems[nItem];
		if( !pItem->BYieldingAddRemoveToTransaction( sqlAccess ) )
		{
			sqlAccess.RollbackTransaction();
			EmitError( SPEW_MICROTXN, "Failed trying to add remove for item %llu for txn %llu\n", pItem->GetItemID(), schTransaction.m_ulTxnID );
			GGCGameBase()->UnlockSteamID( steamID );
			return false;
		}

		YieldingAddAuditRecord( &sqlAccess, pItem, schTransaction.m_unAccountID, k_EItemActionUnpurchase, 0 );
	}

	// set the transaction's refunded state in the DB too
	EPurchaseState eOldStatus = (EPurchaseState)schTransaction.m_eStatus;
	schTransaction.m_eStatus = ePurchaseState;
	sqlAccess.BYieldingUpdateRecord( schTransaction, CSET_1_COL( CSchTFTransaction, k_iField_ulTxnID ), CSET_1_COL(CSchTFTransaction, k_iField_eStatus ) );

	// commit the transaction
	if( !sqlAccess.BCommitTransaction() )
	{
		EmitError( SPEW_MICROTXN, "Failed committing transaction for remove purchase of txn %llu\n", schTransaction.m_ulTxnID );
		schTransaction.m_eStatus = eOldStatus;
		return false;
	}

	// remove all the items from the user's inventory
	FOR_EACH_VEC( vecItems, nItem )
	{
		CEconItem *pItem = vecItems[nItem];
		pSOCache->BDestroyObject( *pItem, false );
	}

	// we're done with the SO cache. Let somebody else touch it now too
	GGCGameBase()->UnlockSteamID( steamID );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Flags a transaction for support to take a look at.
//-----------------------------------------------------------------------------
bool BYieldingFlagTransaction( CSchTFTransaction & schTransaction, EPurchaseState eDesiredState )
{
	return BYieldingFlagTransaction( schTransaction.m_ulTxnID, eDesiredState, 0 );
}

bool BYieldingFlagTransaction( uint64 ulTxnID, EPurchaseState eDesiredState, uint32 unFlagger )
{
	CSQLAccess sqlAccess;
	const char *pchQuery = "IF EXISTS( SELECT TxnID FROM FlaggedTransactions WHERE TxnID = ? ) "
		" UPDATE FlaggedTransactions SET Timestamp = ?, FlagStatus = ?, Flagger = ? WHERE TxnID = ? "
		"ELSE "
		" INSERT INTO FlaggedTransactions (TxnID, Timestamp, FlagStatus, Flagger ) VALUES ( ?, ?, ?, ? )";

	sqlAccess.AddBindParam( ulTxnID );
	sqlAccess.AddBindParam( CRTime::RTime32TimeCur() );
	sqlAccess.AddBindParam( eDesiredState );
	sqlAccess.AddBindParam( unFlagger );
	sqlAccess.AddBindParam( ulTxnID );
	sqlAccess.AddBindParam( ulTxnID );
	sqlAccess.AddBindParam( CRTime::RTime32TimeCur() );
	sqlAccess.AddBindParam( eDesiredState );
	sqlAccess.AddBindParam( unFlagger );
	if( !sqlAccess.BYieldingExecute( "Flag transaction", pchQuery ) )
	{
		EmitError( SPEW_MICROTXN, "Failed to commit SQL transaction for flagging Txn %llu\n", ulTxnID );
		return false;
	}
	return true;
}
