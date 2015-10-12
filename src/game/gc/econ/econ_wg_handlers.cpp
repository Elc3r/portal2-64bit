//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: WG handlers for the TF GC
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "econ_gc.h"
#include "gcsdk/string_misc.h"
#include "rtime.h"
#include "tier1/netadr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

bool BYieldingFlagTransaction( uint64 ulTxnID, EPurchaseState eDesiredState, uint32 unFlagger );

const char* PchNameFromDefIndex( uint32 unDefIndex )
{
	const CEconItemDefinition *pItemDef = GEconManager()->GetItemSchema()->GetItemDefinition( unDefIndex );
	if ( NULL != pItemDef )
	{
		return GGCGameBase()->LocalizeToken( pItemDef->GetItemBaseName(), k_Lang_English );
	}

	char *pszTempBuffer = GetPchTempTextBuffer();
	Q_snprintf( pszTempBuffer, k_nKiloByte, "Unknown (%d)", unDefIndex );
	return pszTempBuffer;
}

const char* PchNameFromQuality( uint32 unQuality )
{
	const CEconItemQualityDefinition *pQualityDef = GEconManager()->GetItemSchema()->GetQualityDefinition( unQuality );
	if ( NULL != pQualityDef )
	{
		return pQualityDef->GetName();
	}

	char *pszTempBuffer = GetPchTempTextBuffer();
	Q_snprintf( pszTempBuffer, k_nKiloByte, "Unknown (%d)", unQuality );
	return pszTempBuffer;
}


CFmtStr1024 GetAccountHistoryURL( const CSteamID & ownerID, const uint64 *punItemIDs, uint32 cItemIDs )
{
	CFmtStr1024 sURL( "/%d/history/%llu", GGCBase()->GetAppID(), ownerID.ConvertToUint64() );
	for( uint32 i = 0; i<cItemIDs; i++ )
	{
		sURL.Append( i == 0 ? "#" : "," );
		sURL.AppendFormat( "%llu", punItemIDs[i] );
	}
	sURL.AppendFormat("|%d-%llu", GGCBase()->GetAppID(), ownerID.ConvertToUint64() );

	return sURL;
}


CFmtStr1024 GetTransactionHistoryURL( const CSteamID & ownerID, uint64 ulSelectedTxn = 0 )
{
	CFmtStr1024 sURL( "/%d/transactions/%llu", GGCBase()->GetAppID(), ownerID.ConvertToUint64() );
	if( ulSelectedTxn != 0 )
	{
		sURL.AppendFormat( "?txnID=%llu", ulSelectedTxn );
	}
	sURL.AppendFormat("|%d-%llu", GGCBase()->GetAppID(), ownerID.ConvertToUint64() );

	return sURL;
}


const char* PchIconURLFromDefIndex( uint32 unDefIndex )
{
	const CEconItemDefinition *pItemDef = GEconManager()->GetItemSchema()->GetItemDefinition( unDefIndex );
	if ( NULL != pItemDef )
	{
		return pItemDef->GetIconURLSmall();
	}

	char *pszTempBuffer = GetPchTempTextBuffer();
	Q_snprintf( pszTempBuffer, GetCchTempTextBuffer(), "%s/icons/unknown.png", GGCBase()->GetCDNURL() );
	return pszTempBuffer;
}


void AddDataDesc( KeyValues *pkvTransaction, uint32 unData, EItemAction eAction )
{
	// some actions provide some extra data
	switch( eAction )
	{
	case k_EItemActionPackageItem_Revoked:
	case k_EItemActionPackageItem:
		{
			const char *pchPackageName = GEconManager()->GetPackageItemManager().GetPackageName( unData >> 16 );
			pkvTransaction->SetString( "data_desc", pchPackageName ? pchPackageName : "unknown" );
		}
		break;

	case k_EItemActionAwardAchievement:
	case k_EItemActionCrossGameAchievement:
		{
			const AchievementAward_t *pAward = GEconManager()->GetItemSchema()->GetAchievementRewardByData( unData );
			if( !pAward )
			{
				pkvTransaction->SetString( "data_desc", CFmtStr( "Unknown Achievement (%d)", unData ) );
			}
			else
			{
				if( pAward->m_unSourceAppId == GGCBase()->GetAppID() )
				{
					pkvTransaction->SetString( "data_desc", pAward->m_sNativeName );
				}
				else
				{
					pkvTransaction->SetString( "data_desc", CFmtStr( "%s (App %d)", pAward->m_sNativeName.Get(), pAward->m_unSourceAppId ) );
				}
			}
		}
		break;

		case k_EItemActionCraftDestroy:
		case k_EItemActionCraftCreate:
		{
			CEconCraftingRecipeDefinition *pRecipe = GEconManager()->GetItemSchema()->GetRecipeDefinition( unData );
			if( !pRecipe )
			{
				pkvTransaction->SetString( "data_desc", "Unknown Recipe" );
			}
			else
			{
				char rchRecipeName[1024];
				Q_StrSubst( GGCGameBase()->LocalizeToken( pRecipe->GetName(), k_Lang_English ),
					"%s1", GGCGameBase()->LocalizeToken( pRecipe->GetName_A(), k_Lang_English ),
					rchRecipeName, Q_ARRAYSIZE( rchRecipeName ) );
				pkvTransaction->SetString( "data_desc", rchRecipeName );
			}
		}
		break;

		case k_EItemActionAwardThirdPartyPromo:
		case k_EItemActionUpgradeThirdPartyPromo:
		{
			CEconPromo *pPromo = GEconManager()->GetPromoManager().FindPromo( unData );
			if( !pPromo )
			{
				pkvTransaction->SetString( "data_desc", "Unknown" );
			}
			else
			{
				pkvTransaction->SetString( "data_desc", pPromo->GetName() );
			}
		}
		break;
	}
}


bool BYieldingChangeOwnerForItems( CUtlVector<CSchItem> &vecItems, CSteamID &steamIDOwner, uint32 unDestAccountID, EItemAction eAction, uint32 unAuditData )
{
	// figure out what fields we're updating and querying on
	static const CColumnSet csUpdate = CSET_2_COL( CSchItem, k_iField_unAccountID, k_iField_unInventory );
	static const CColumnSet csWhere( GSchemaFull().GetSchema( CSchItem::k_iTable ).GetRecordInfo(), CSchItem::k_iField_ulID );

	// start a transaction for all this work
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "BYieldingChangeOwnerForItems" );

	// get the session if there is one so we can add these audit records to the cache
	CEconUserSession *pSession = GGCGameBase()->YieldingGetLockedEconUserSession( steamIDOwner );

	// Most of the audit information is the same for every item
	CSchItemAudit schItemAudit;
	schItemAudit.m_RTime32Stamp = CRTime::RTime32TimeCur();
	schItemAudit.m_eAction = eAction;
	schItemAudit.m_unOwnerID = steamIDOwner.GetAccountID();
	schItemAudit.m_unServerIP = 0;
	schItemAudit.m_usServerPort = 0;
	schItemAudit.m_unData = unAuditData;

	FOR_EACH_VEC( vecItems, i )
	{
		// Change the owner
		vecItems[i].m_unAccountID = unDestAccountID;

		// Make sure to update the game-managed inventory token when restoring items because
		// there's a good chance a player has replaced that slot with something else. This is
		// the same value as when items are created, which the game must already know how to deal
		// with.
		vecItems[i].m_unInventory = GetUnacknowledgedPositionFor(UNACK_ITEM_SUPPORT);
		sqlAccess.BYieldingUpdateRecord( vecItems[i], csWhere, csUpdate );

		// Add an audit record documenting the change
		schItemAudit.m_ulItemID = vecItems[i].m_ulID;
		sqlAccess.BYieldingInsertRecord( &schItemAudit );

		if( pSession )
		{
			pSession->RecordAuditRecord( schItemAudit );
		}
	}

	return sqlAccess.BCommitTransaction( );
}


const char* GetPagedItemListFromCache( CGCSharedObjectCache *pSOCache, KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	uint32 nPage = (uint32)pkvRequest->GetInt( "Page" );
	uint32 nPageSize = (uint32)pkvRequest->GetInt( "PageSize", 50 );

	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconItem::k_nTypeID );
	uint32 nItems = pTypeCache ? pTypeCache->GetCount() : 0;

	// Get the overall count so that we can determine how many pages there are
	pkvResponse->SetInt( "available", nItems );

	// Sanitize the page inputs. It's possible that a large delete action could place you off the end of the
	// last page
	if ( nPageSize < 1 )
	{
		nPageSize = 50;
	}

	if ( nPage < 0 || nPage * nPageSize >= nItems )
	{
		nPage = 0;
	}

	// Send back the page we're actually loading based on the sanitizing
	pkvResponse->SetInt( "page", nPage );

	// figure out the page ranges
	uint32 unPageStart = nPageSize * nPage;
	uint32 unPageEnd = unPageStart + nPageSize;
	if( unPageEnd > nItems )
		unPageEnd = nItems;

	// read all the audit records for the items we're showing
	CUtlVector<CSchItemAudit> vecAudit;
	if( unPageStart < unPageEnd )
	{
		CColumnSet csAudit = CSET_6_COL( CSchItemAudit, k_iField_ulItemID, k_iField_RTime32Stamp, k_iField_eAction, k_iField_unServerIP, k_iField_usServerPort, k_iField_unData );
		CSQLAccess sqlAccess;
		CFmtStrMax sAuditWhere( "ItemID IN (" );
		for( uint32 unItem = unPageStart; unItem < unPageEnd; unItem++ )
		{
			const CEconItem *pItem = (const CEconItem *)pTypeCache->GetObject( unItem );

			if( unItem > unPageStart )
			{
				sAuditWhere += ", ";
			}

			// we can't use bound params here because there's a limit of 64. Just put the actual IDs in
			// the query directly
			sAuditWhere.AppendFormat( "%llu", pItem->GetItemID() );
		}
		sAuditWhere += ") ORDER BY TimeStamp DESC";

		if( !sqlAccess.BYieldingReadRecordsWithWhereClause( &vecAudit, sAuditWhere, csAudit ) )
		{
			EmitWarning( SPEW_GC, SPEW_ALWAYS, "Unable to read audit records for %s for support tool. Timestamps will be missing\n", pSOCache->GetOwner().Render() );
		}
	}


	// Now get the items for the current page
	KeyValues *pKVItems = pkvResponse->FindKey( "items", true );
	for( uint32 unItem = unPageStart; unItem < unPageEnd; unItem++ )
	{
		KeyValues *pKVItem = pKVItems->CreateNewKey();
		const CEconItem *pItem = (const CEconItem *)pTypeCache->GetObject( unItem );

		pKVItem->SetUint64( "id", pItem->GetItemID() );
		pKVItem->SetString( "defindex", PchNameFromDefIndex( pItem->GetDefinitionIndex() ) );
		pKVItem->SetInt( "level", pItem->GetItemLevel() );
		pKVItem->SetString( "quality", PchNameFromQuality( pItem->GetQuality() ) );
		pKVItem->SetInt( "inventory", pItem->GetInventoryToken() );
		pKVItem->SetInt( "quantity", pItem->GetQuantity() );
		pKVItem->SetString( "icon_url", PchIconURLFromDefIndex( pItem->GetDefinitionIndex() ) );

		pKVItem->SetInt( "origin", pItem->GetOrigin() );

		pKVItem->SetInt( "flag_cannot_trade", (pItem->GetFlags() & kEconItemFlag_CannotTrade) != 0 );
		pKVItem->SetInt( "flag_cannot_craft", (pItem->GetFlags() & kEconItemFlag_CannotBeUsedInCrafting) != 0 );

		// find the audit record for this item, if there is one
		CSchItemAudit *pAudit = NULL;
		FOR_EACH_VEC( vecAudit, nAudit )
		{
			if( vecAudit[nAudit].m_ulItemID == pItem->GetItemID() )
			{
				pAudit = &vecAudit[nAudit];
				break;
			}
		}

		// if we have an audit record show that data
		if ( !pAudit )
		{
			pKVItem->SetString( "timestamp", "unknown" );
			pKVItem->SetInt( "timestamp_raw", 0 );
			pKVItem->SetString( "action", "unknown" );
			pKVItem->SetInt( "action_type", -1 );
			pKVItem->SetString( "server", "unknown" );
			pKVItem->SetString( "data", "unknown" );
		}
		else
		{
			pKVItem->SetString( "timestamp", CRTime::Render( pAudit->m_RTime32Stamp ) );
			pKVItem->SetInt( "timestamp_raw", pAudit->m_RTime32Stamp );
			pKVItem->SetString( "action", PchNameFromEItemAction( (EItemAction)pAudit->m_eAction ) );
			pKVItem->SetInt( "action_type", pAudit->m_eAction );
			
			// ServerIP
			if ( 0 == pAudit->m_unServerIP )
			{
				pKVItem->SetString( "server", "None" );
			}
			else
			{
				netadr_t netadr;
				netadr.SetIPAndPort( pAudit->m_unServerIP, pAudit->m_usServerPort );
				pKVItem->SetString( "server", netadr.ToString() );
			}

			pKVItem->SetInt( "data", pAudit->m_unData );

			AddDataDesc( pKVItem, pAudit->m_unData, (EItemAction) pAudit->m_eAction );
		}
	}

	return NULL;
}


// -----------------------------------------------------------------------------
// Purpose: Returns a page of items from the cache for the specified user
// -----------------------------------------------------------------------------
class CJobWG_FindItems : public CGCGameBaseWGJob
{
public:
	CJobWG_FindItems( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_FindItems::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSteamID steamIDPlayer( pkvRequest->GetInt( "accountID" ), GGCHost()->GetUniverse(), k_EAccountTypeIndividual );

	CGCSharedObjectCache *pSOCache = m_pGCGameBase->YieldingFindOrLoadSOCache( steamIDPlayer );
	if( !pSOCache )
	{
		CGCWGJobMgr::SetErrorMessage( pkvResponse, "Unable to load items", k_EResultFail );
		return false;
	}

	const char *pchRet = GetPagedItemListFromCache( pSOCache, pkvRequest, pkvResponse );
	if( pchRet )
	{
		SetErrorMessage( pkvResponse, CFmtStr("FindItems failed: %s", pchRet), k_EResultFail );
	}

	pkvResponse->SetInt( "auditcount", m_pGCGameBase->GetChangeCount( steamIDPlayer ) );

	return NULL;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_FindItems, "FindItems", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "Page", "Which page to view" )
	REQUIRED_GCWG_PARAM( "PageSize", "How big to make the pages" )
	REQUIRED_GCWG_PARAM( "accountID", "The account ID of the user to find items for" )
END_DECLARE_GCWG_JOB( CJobWG_FindItems );



void GetItemIDsFromKV( KeyValues *pKV, const char *pszValue, CUtlVector<uint64> *pvecDest )
{
	pvecDest->RemoveAll();

	FOR_EACH_VALUE( pKV, pKVNode )
	{
		if ( NULL == pszValue || 
			0 == Q_strcmp( pszValue, pKVNode->GetString() ) )
		{
			uint64 ulID = (uint64)Q_atoi64( pKVNode->GetName() );
			if ( 0 != ulID && INVALID_ITEM_ID != ulID )
			{
				pvecDest->AddToTail( ulID );
			}
		}
	}
}


void AppendItemIDList( CFmtStr1024 *psErrorMsg, CUtlVector<uint64> &vecItemIDs )
{
	FOR_EACH_VEC( vecItemIDs, i )
	{
		if ( i + 1 < vecItemIDs.Count() )
		{
			psErrorMsg->AppendFormat( "%lld, ", vecItemIDs[i] );
		}
		else
		{
			psErrorMsg->AppendFormat( "%lld", vecItemIDs[i] );
		}
	}
}


bool BYieldingGetSchItemsForIDsAndAccount( CUtlVector<CSchItem> *pVecItems, CUtlVector<uint64> &vecItemIDs, uint32 unAccountID, CUtlVector<uint64> *pVecMissingIDs = NULL )
{
	Assert( pVecItems );
	if ( NULL == pVecItems )
		return false;

	if ( 0 == vecItemIDs.Count() )
		return true;

	CSQLAccess sqlAccess;

	CFmtStr1024 sWhereClause( "AccountID = ? AND ID IN (");
	FOR_EACH_VEC( vecItemIDs, nItem )
	{
		if( nItem > 0 )
			sWhereClause += ",";
		sWhereClause.AppendFormat( "%lld", vecItemIDs[nItem] );
	}
	sWhereClause += ") ORDER BY ID ASC";

	sqlAccess.AddBindParam( unAccountID );
	if ( !sqlAccess.BYieldingReadRecordsWithWhereClause( pVecItems, sWhereClause, CColumnSet::Full<CSchItem>() ) )
		return false;

	// Figure out which ids we didn't get records for
	if ( NULL != pVecMissingIDs && vecItemIDs.Count() != pVecItems->Count() )
	{
		FOR_EACH_VEC( vecItemIDs, i )
		{
			uint64 unItemID = vecItemIDs[i];
			int nFoundItem = pVecItems->InvalidIndex();
			FOR_EACH_VEC( *pVecItems, nItem )
			{
				if( pVecItems->Element( nItem ).m_ulID == unItemID )
				{
					nFoundItem = nItem;
					break;
				}
			}
			if( !pVecItems->IsValidIndex( nFoundItem ) )
			{
				pVecMissingIDs->AddToTail( vecItemIDs[i] );
			}
		}
	}

	return true;
}

bool BYieldingFindMostRecentItemAuditForIDs( CUtlVector<CSchItemAudit> *pVecRecords, CUtlVector<uint64> &vecIDs )
{
	Assert( pVecRecords );
	if ( NULL == pVecRecords )
		return false;

	pVecRecords->RemoveAll();

	if ( 0 == vecIDs.Count() )
		return true;

	// Get all item audit records for these items, sorted by item and by event newest to oldest
	CSQLAccess sqlAccess;
	CFmtStr1024 sWhereClause( "ItemID IN (");
	FOR_EACH_VEC( vecIDs, nItem )
	{
		if( nItem > 0 )
			sWhereClause += ",";
		sWhereClause.AppendFormat( "%lld", vecIDs[nItem] );
	}
	sWhereClause += ") ORDER BY ItemID ASC, TimeStamp DESC";

	pVecRecords->EnsureCapacity( vecIDs.Count() );
	CUtlVector<CSchItemAudit> vecItemAudits;
	if ( !sqlAccess.BYieldingReadRecordsWithWhereClause( &vecItemAudits, sWhereClause, CColumnSet::Full<CSchItemAudit>() ) )
		return false;

	uint64 ulLastID = INVALID_ITEM_ID;
	FOR_EACH_VEC( vecItemAudits, i )
	{
		if ( vecItemAudits[i].m_ulItemID == ulLastID )
			continue;

		ulLastID = vecItemAudits[i].m_ulItemID;
		pVecRecords->AddToTail( vecItemAudits[i] );
	}

	return true;
}



// -----------------------------------------------------------------------------
// Purpose: deletes a list of items from the user
// -----------------------------------------------------------------------------
bool BYieldingRemoveItemsFromPlayer( CGCSharedObjectCache *pSOCache, CUtlVector< CEconItem * > & vecItems, EItemAction eAction, uint32 unData )
{
	// "delete" the items by changing all their owners 
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "BYieldingRemoveItemsFromPlayer()" );
	FOR_EACH_VEC( vecItems, nItem )
	{
		CEconItem *pItem = vecItems[ nItem ];
		pItem->BYieldingAddRemoveToTransaction( sqlAccess );

		YieldingAddAuditRecord( &sqlAccess, pItem, pSOCache->GetOwner().GetAccountID(), eAction, unData );

		pSOCache->BDestroyObject( *pItem, false );
	}

	if( !sqlAccess.BCommitTransaction() )
	{
		return false;
	}

	return true;
}


// -----------------------------------------------------------------------------
// Purpose: Deletes an item from the user
// -----------------------------------------------------------------------------
class CJobWG_DeleteItem : public CGCGameBaseWGJob
{
public:
	CJobWG_DeleteItem( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_DeleteItem::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSteamID steamID( pkvRequest->GetUint64( "steamID") );
	CSteamID actorID( pkvRequest->GetUint64( "token/steamid" ) );

	if ( !steamID.BIndividualAccount() )
	{
		CGCWGJobMgr::SetErrorMessage( pkvResponse, "Invalid Steam ID", k_EResultInvalidSteamID );
		return true;
	}

	if ( steamID.GetEUniverse() != GGCHost()->GetUniverse() )
	{
		CGCWGJobMgr::SetErrorMessage( pkvResponse, "Wrong universe for Steam ID", k_EResultInvalidParam );
		return true;
	}

	uint64 ulItemID = pkvRequest->GetUint64( "itemID" );
	if ( 0 == ulItemID )
	{
		CGCWGJobMgr::SetErrorMessage( pkvResponse, "No items selected to delete", k_EResultInvalidParam );
		return false;
	}

	CGCSharedObjectCache *pSOCache = m_pGCGameBase->YieldingFindOrLoadSOCache( steamID );
	if( !pSOCache )
	{
		CGCWGJobMgr::SetErrorMessage( pkvResponse, "Unable to fetch item cache", k_EResultInvalidParam );
		return false;
	}

	// Make sure that these items are really all owned by this account
	CEconItem objIndex;
	objIndex.SetItemID( ulItemID );
	CEconItem *pItem = (CEconItem *)pSOCache->FindSharedObject( objIndex );
	if( !pItem )
	{
		CGCWGJobMgr::SetErrorMessage( pkvResponse, "Unable to find item to delete", k_EResultInvalidParam );
		return false;
	}

	// "delete" the items by changing all their owners 
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "CJobWG_DeleteItem" );
	pItem->BYieldingAddRemoveToTransaction( sqlAccess );
	YieldingAddAuditRecord( &sqlAccess, pItem, steamID.GetAccountID(), k_EItemActionSupportDelete, actorID.GetAccountID() );
	pSOCache->BDestroyObject( *pItem, false );

	if( !sqlAccess.BCommitTransaction() )
	{
		CGCWGJobMgr::SetErrorMessage( pkvResponse, "Could not commit transaction", k_EResultPersistFailed );
		return false;
	}

	CFmtStr1024 sDataURL = GetAccountHistoryURL( steamID, &ulItemID, 1 );
	CFmtStr1024 sData( "Delete item: %llu|%s", ulItemID, sDataURL.Access() );
	GGCBase()->BYieldingRecordSupportAction( actorID, steamID, sData, pkvRequest->GetString( "note", "Items removed by support" ) );
	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_DeleteItem, "DeleteItem", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "steamID", "The steam ID of the user to delete items for" )
	REQUIRED_GCWG_PARAM( "itemID", "The ID of the item to delete" )
	REQUIRED_GCWG_PARAM( "note", "Note to record on the user's account for the delete event" )
END_DECLARE_GCWG_JOB( CJobWG_DeleteItem );


// -----------------------------------------------------------------------------
// Purpose: Adds and item to a user
// -----------------------------------------------------------------------------
class CJobWG_AddItem : public CGCGameBaseWGJob
{
public:
	CJobWG_AddItem( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
	{
		CSteamID playerID( pkvRequest->GetUint64( "steamID") );
		CSteamID csrID( pkvRequest->GetUint64( "token/steamid" ) );
		uint16 itemTypeID = pkvRequest->GetInt("typeID");
		uint8 ubFlags = 0;
		if( pkvRequest->GetInt( "cannotTrade", 0 ) )
			ubFlags |= kEconItemFlag_CannotTrade;
		if( pkvRequest->GetInt( "cannotCraft", 0 ) )
			ubFlags |= kEconItemFlag_CannotBeUsedInCrafting;

		uint32 auditCountAtRequest = (uint32)pkvRequest->GetInt("auditCountAtRequest", -1);

		if ( !playerID.BIndividualAccount() )
		{
			SetErrorMessage( pkvResponse, "Invalid Steam ID", k_EResultInvalidSteamID );
			return false;
		}

		if ( playerID.GetEUniverse() != GGCHost()->GetUniverse() )
		{
			SetErrorMessage( pkvResponse, "Wrong universe for Steam ID", k_EResultInvalidSteamID );
			return false;
		}

		// Compare the change count the player currently has with the one
		// reported when the page was loaded. This prevents reloads from 
		// adding additional items.
		if( auditCountAtRequest != -1 && m_pGCGameBase->GetChangeCount( playerID ) != auditCountAtRequest )
		{
			SetErrorMessage( pkvResponse, "Skipping AddItem that appears to come from a page reload", k_EResultInvalidParam );
			return false;
		}

		CGCSharedObjectCache *pSOCache = m_pGCGameBase->YieldingFindOrLoadSOCache( playerID );
		if( !pSOCache )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "Could not load inventory for %s", playerID.Render() ), k_EResultInvalidParam );
			return false;
		}

		// make the item
		CEconItem *pItem = GEconManager()->GetItemFactory().CreateSpecificItem( pSOCache, itemTypeID );
		if( !pItem )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "Could not create item of type %d", itemTypeID ), k_EResultInvalidParam );
			return false;
		}

		// record that this item came from the support tool
		pItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_SUPPORT ) );
		pItem->SetOrigin( kEconItemOrigin_SupportGranted );

		// set the requested flags
		pItem->SetFlags( ubFlags );

		// add it to the DB
		if( !YieldingAddItemToDatabase( pItem, playerID, k_EItemActionManualCreate, csrID.GetAccountID() ) )
		{
			delete pItem;
			SetErrorMessage( pkvResponse, CFmtStr( "Could not add item of type %d to the database", itemTypeID ), k_EResultInvalidParam );
			return false;
		}

		ADDOBJECT( pSOCache, pItem );

		CEconUserSession *pSession = m_pGCGameBase->YieldingGetLockedEconUserSession( playerID );
		if( pSession )
		{
			// update the expiration time
			pSession->YieldingExpireItems();
		}

		uint64 ulItemID = pItem->GetItemID();
		CFmtStr1024 sDataURL = GetAccountHistoryURL( playerID, &ulItemID, 1 );
		CFmtStr sData( "Add: %s|%s", PchNameFromDefIndex( itemTypeID ), sDataURL.Access() );
		GGCBase()->BYieldingRecordSupportAction( csrID, playerID, sData, pkvRequest->GetString( "note", "Items added by support" ) );
		return true;
	}
};

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_AddItem, "additem", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "steamID", "The steam ID of the user to delete items for" )
	REQUIRED_GCWG_PARAM( "typeID", "The definition index of the item to create" )
	OPTIONAL_GCWG_PARAM( "auditCountAtRequest", "A token that prevents page reloads from creating dups" )
END_DECLARE_GCWG_JOB( CJobWG_AddItem );


// -----------------------------------------------------------------------------
// Purpose: Deletes a list of items from the user
// -----------------------------------------------------------------------------
class CJobWG_DownloadItemList : public CGCGameBaseWGJob
{
public:
	CJobWG_DownloadItemList( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
	{
		CSteamID playerID( pkvRequest->GetUint64( "steamID") );
		KeyValues *pKVIDs = pkvRequest->FindKey( "itemIDs" );
		if ( NULL == pKVIDs )
		{
			SetErrorMessage( pkvResponse, "No items found to download", k_EResultInvalidParam );
			return false;
		}

		CGCSharedObjectCache *pSOCache = m_pGCGameBase->YieldingFindOrLoadSOCache( playerID );
		if( !pSOCache )
		{
			SetErrorMessage( pkvResponse, "Unable to load inventory", k_EResultInvalidParam );
			return false;
		}

		KeyValues *pkvItems = pkvResponse->FindKey( "items", true );
		CEconItem objIndex;
		FOR_EACH_VALUE( pKVIDs, pKVID )
		{
			objIndex.SetItemID( pKVID->GetUint64() );
			CEconItem *pItem = (CEconItem *)pSOCache->FindSharedObject( objIndex );
			if( !pItem )
			{
				SetErrorMessage( pkvResponse, CFmtStr( "Unable to find object %lld to download", objIndex.GetItemID() ), k_EResultInvalidParam );
				return false;
			}

			pItem->SerializeToKV( pkvItems->CreateNewKey(), *GEconManager()->GetItemSchema() );
		}

		return true;
	}
};

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_DownloadItemList, "DownloadItemList", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "steamID", "The steam ID of the user to down items for" )
	REQUIRED_GCWG_PARAM( "itemIDs", "The list of item IDs to download" )
END_DECLARE_GCWG_JOB( CJobWG_DownloadItemList );


// -----------------------------------------------------------------------------
// Purpose: Deletes a list of items from the user
// -----------------------------------------------------------------------------
class CJobWG_UploadItemList : public CGCGameBaseWGJob
{
public:
	CJobWG_UploadItemList( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
	{
		CSteamID steamID( pkvRequest->GetUint64( "steamID" ) );
		CSteamID csrID( pkvRequest->GetUint64( "token/steamid" ) );
		bool bFilterDups = pkvRequest->GetBool( "bFilterDups" );
		bool bDebug = pkvRequest->GetBool( "bDebug" );

		KeyValues *pKVItems = pkvRequest->FindKey( "items" );

		CGCSharedObjectCache *pSOCache = m_pGCGameBase->YieldingFindOrLoadSOCache( steamID );
		if( !pSOCache )
		{
			SetErrorMessage( pkvResponse, "Unable to load inventory", k_EResultFail );
			return false;
		}
		CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconItem::k_nTypeID, true );

		const CEconItemSchema *pSchema = GEconManager()->GetItemSchema();

		if ( NULL == pKVItems->GetFirstTrueSubKey() )
		{
			SetErrorMessage( pkvResponse, "No items found to load", k_EResultInvalidParam );
			return false;
		}

		// Parse the items and validate that they are acceptable
		CSQLAccess sqlAccess;
		CUtlVector< CEconItem *> vecItems;
		CUtlVector<uint64> vecItemIDs;
		sqlAccess.BBeginTransaction( "CJobWG_UploadItemList()" );
		FOR_EACH_TRUE_SUBKEY( pKVItems, pKVItem )
		{
			CEconItem *pItem = new CEconItem();
			CUtlVector<CUtlString> vecErrors;

			if ( !pItem->BDeserializeFromKV( pKVItem, *pSchema, &vecErrors, !bDebug ) )
			{
				KeyValues *pKVErrorList = pkvResponse->FindKey( "validateerrors", true )->FindKey( pKVItem->GetName(), true );
				FOR_EACH_VEC( vecErrors, i )
				{
					KeyValues *pKVError = pKVErrorList->CreateNewKey();
					pKVError->SetString( NULL, vecErrors[i].Get() );
				}

				// get rid of the item we made
				delete pItem;
			}
			else
			{
				bool bDuplicate = false;
				if( bFilterDups )
				{
					for( uint32 i = 0; i < pTypeCache->GetCount(); i++ )
					{
						CEconItem *pTestItem = (CEconItem *)pTypeCache->GetObject( i );
						if( pTestItem->GetDefinitionIndex() == pItem->GetDefinitionIndex() )
						{
							bDuplicate = true;
						}
					}
				}

				if( bDuplicate )
				{
					// get rid of the item we made
					delete pItem;
				}
				else
				{
					pItem->SetItemID( GEconManager()->GetItemFactory().GetNextID() );
					pItem->SetAccountID( steamID.GetAccountID() );
					pItem->SetOrigin( kEconItemOrigin_SupportGranted );

					if ( !bDebug )
					{
						pItem->SetInventoryToken( GetUnacknowledgedPositionFor(UNACK_ITEM_DROPPED) );
					}

					pItem->BYieldingAddInsertToTransaction( sqlAccess );
					YieldingAddAuditRecord( &sqlAccess, pItem, steamID.GetAccountID(), k_EItemActionManualCreate, csrID.GetAccountID() );

					vecItems.AddToTail( pItem );
					vecItemIDs.AddToTail( pItem->GetItemID() );
				}
			}
		}

		// If there were errors, return now. The return looks like
		// success because returning error would mask this output
		// in the support action
		if ( NULL != pkvResponse->FindKey( "validateerrors", false ) )
		{
			sqlAccess.RollbackTransaction();
			vecItems.PurgeAndDeleteElements();
			return true;
		}

		// if there was nothing left to add after dup filtering, report an error
		if( vecItems.Count() == 0 )
		{
			SetErrorMessage( pkvResponse, "There were no non-duplicated items to add", k_EResultDuplicateRequest );
			return false;
		}

		// commit the items
		if( !sqlAccess.BCommitTransaction( false ) )
		{
			SetErrorMessage( pkvResponse, "Failed to write new items to the database", k_EResultInvalidParam );
			vecItems.PurgeAndDeleteElements();
			return false;
		}

		// add all the items to the cache
		FOR_EACH_VEC( vecItems, nItem )
		{
			ADDOBJECT( pSOCache, vecItems[nItem] );
		}

		// add the items to the cache
		CFmtStr1024 sDataURL = GetAccountHistoryURL( steamID, vecItemIDs.Base(), vecItemIDs.Count() );
		CFmtStr1024 sData( "Upload %d items|%s", vecItems.Count(), sDataURL.Access() ) ;

		GGCBase()->BYieldingRecordSupportAction( csrID, steamID, sData, pkvRequest->GetString( "note", "Items uploaded by support" ) );

		return true;
	}
};

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_UploadItemList, "UploadItemList", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "steamID", "The steam ID of the user to down items for" )
	REQUIRED_GCWG_PARAM( "items", "A big string full of the item KV for the item list" )
	OPTIONAL_GCWG_PARAM( "bFilterDups", "If this is true items that duplicate existing items won't be added" )
	OPTIONAL_GCWG_PARAM( "bDebug", "Debug mode turns off strict validation of the KV contents" )
END_DECLARE_GCWG_JOB( CJobWG_UploadItemList );


// -----------------------------------------------------------------------------
// Purpose: Deletes a list of items from the user
// -----------------------------------------------------------------------------
class CJobWG_FindAppItemTypes : public CGCGameBaseWGJob
{
public:
	CJobWG_FindAppItemTypes( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
	{
		const CEconItemSchema *pSchema = GEconManager()->GetItemSchema();
		if( !pSchema )
		{
			SetErrorMessage( pkvResponse, "Unable to get schema", k_EResultFail );
			return false;
		}

		KeyValues *pTypes = pkvResponse->FindKey( "types", true );

		FOR_EACH_MAP_FAST( pSchema->GetItemDefinitionMap(), iItem )
		{
			const CEconItemDefinition *pItemDef = pSchema->GetItemDefinitionMap()[iItem];

			if( pItemDef->IsHidden() || pItemDef->IsBaseItem() )
				continue;

			// don't include bundles either
			if( pItemDef->GetBundleInfo() )
				continue;

			KeyValues *pNewResult = pTypes->CreateNewKey();
			pNewResult->SetInt( "id", pItemDef->GetDefinitionIndex() );
			pNewResult->SetString( "name", m_pGCGameBase->LocalizeToken( pItemDef->GetItemBaseName(), k_Lang_English ) );
			pNewResult->SetString( "icon", pItemDef->GetIconURLSmall() );
			// Kyle says: leaving this disabled for now because Joe says he's going to nuke the whole file. Yay!
#ifdef GC_WEBAPI_TF_FIX
			pNewResult->SetString( "item_slot", g_szLoadoutStrings[ pItemDef->GetDefaultLoadoutSlot() ] );
			pNewResult->SetString( "craft_class", pItemDef->GetRawDefinition()->GetString( "craft_class", "" ) );
			const char *pchClassName = NULL;
			if( pItemDef->CanBeUsedByAllClasses() )
			{
				pchClassName = "all";
			}
			else
			{
				for ( int iClass = 1; iClass < (LOADOUT_COUNT-1); iClass++ )
				{
					if( pItemDef->CanBeUsedByClass( iClass ) )
					{
						if( pchClassName )
						{
							pchClassName = "Multiple";
						}
						else
						{
							pchClassName = g_ClassUsabilityStrings[ iClass ];
						}
					}
				}
			}
			pNewResult->SetString( "used_by", pchClassName? pchClassName : "" );
#endif // GC_WEBAPI_TF_FIX
		}

		return true;
	}

};

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_FindAppItemTypes, "FindAppItemTypes", k_EGCWebApiPriv_Support )
END_DECLARE_GCWG_JOB( CJobWG_FindAppItemTypes );

// -----------------------------------------------------------------------------
// Purpose: Returns a page of items from the cache for the specified user
// -----------------------------------------------------------------------------
class CJobWG_GetItemDetails : public CGCGameBaseWGJob
{
public:
	CJobWG_GetItemDetails( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_GetItemDetails::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSQLAccess sqlAccess;

	uint64 ulItemID = pkvRequest->GetUint64( "itemID" );

	// read the item itselfs
	CColumnSet csetItem = CSET_11_COL( CSchItem, k_iField_unAccountID, k_iField_unDefIndex, k_iField_unLevel, k_iField_nQuality, k_iField_unInventory, k_iField_unQuantity, k_iField_VarCharCustomName, k_iField_unFlags, k_iField_unOrigin, k_iField_unStyle, k_iField_VarCharCustomDesc );
	CSchItem schItem;
	schItem.m_ulID = ulItemID;
	if( !sqlAccess.BYieldingReadRecordWithWhereColumns( &schItem, csetItem, CSET_1_COL( CSchItem, k_iField_ulID ) ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetItemDetails couldn't find item %llu", schItem.m_ulID ), k_EResultFail );
		return true;
	}

	// put the item in the response
	KeyValues *pkvItem = pkvResponse->FindKey( "item", true );
	pkvItem->SetUint64( "id", ulItemID );
	pkvItem->SetString( "name", PchNameFromDefIndex( schItem.m_unDefIndex ) );
	pkvItem->SetString( "icon_url", PchIconURLFromDefIndex( schItem.m_unDefIndex ) );
	pkvItem->SetInt( "owner", schItem.m_unAccountID );
	pkvItem->SetInt( "level", schItem.m_unLevel );
	pkvItem->SetString( "quality", PchNameFromQuality( schItem.m_nQuality ) );
	pkvItem->SetInt( "quantity", schItem.m_unQuantity );
	pkvItem->SetInt( "inventory", schItem.m_unInventory );
	pkvItem->SetInt( "origin", schItem.m_unOrigin );
	pkvItem->SetInt( "flag_cannot_trade", (schItem.m_unFlags & kEconItemFlag_CannotTrade) != 0 );
	pkvItem->SetInt( "flag_cannot_craft", (schItem.m_unFlags & kEconItemFlag_CannotBeUsedInCrafting) != 0 );

	CEconItemDefinition* pItemDef = GEconManager()->GetItemSchema()->GetItemDefinition( schItem.m_unDefIndex );
	if ( pItemDef )
	{
		perteamvisuals_t* pVisData = pItemDef->GetPerTeamVisual(0);
		if ( pVisData && pVisData->m_Styles.Count() )
		{
			const char* pszUnlocalizedStyleName = pVisData->m_Styles[schItem.m_unStyle]->GetName();
			pkvItem->SetString( "style", m_pGCGameBase->LocalizeToken( pszUnlocalizedStyleName, k_Lang_English ) );
		}
		else
		{
			pkvItem->SetString( "style", "" );
		}
	}
	else
	{
		pkvItem->SetString( "style", "" );
	}

	uint32 cchCustomName = 0;
	const char *pchCustomName = schItem.GetStringField( CSchItem::k_iField_VarCharCustomName, &cchCustomName );
	pkvItem->SetString( "custom_name", pchCustomName );

	uint32 cchCustomDesc = 0;
	const char *pchCustomDesc = schItem.GetStringField( CSchItem::k_iField_VarCharCustomDesc, &cchCustomDesc );
	pkvItem->SetString( "custom_desc", pchCustomDesc );

	// read the attributes
	sqlAccess.AddBindParam( ulItemID );
	CUtlVector<CSchItemAttribute> vecAttrs;
	sqlAccess.BYieldingReadRecordsWithWhereClause( &vecAttrs, "ItemID = ?", CSET_2_COL(CSchItemAttribute, k_iField_unAttrDefIndex, k_iField_unValue ) );

	// put the attrs in the response
	KeyValues *pkvAttrs = pkvItem->FindKey( "attrs", true );

	FOR_EACH_VEC( vecAttrs, nAttr )
	{
		KeyValues *pkvAttr = pkvAttrs->CreateNewKey();

		CEconItemAttributeDefinition *pAttrDefn = GEconManager()->GetItemSchema()->GetAttributeDefinition( vecAttrs[nAttr].m_unAttrDefIndex );
		if( pAttrDefn )
			pkvAttr->SetString( "name", pAttrDefn->GetDefinitionName() );
		else
			pkvAttr->SetString( "name", "unknown" );

		pkvAttr->SetInt( "value", vecAttrs[nAttr].m_unValue );
	}

	// read the audit records
	sqlAccess.AddBindParam( ulItemID );
	CUtlVector<CSchItemAudit> vecAudit;
	CColumnSet csetItemAudit = CSET_6_COL( CSchItemAudit, 
		k_iField_RTime32Stamp,
		k_iField_eAction,
		k_iField_unOwnerID,
		k_iField_unServerIP,
		k_iField_usServerPort,
		k_iField_unData);
	sqlAccess.BYieldingReadRecordsWithWhereClause( &vecAudit, "ItemID = ? ORDER BY Timestamp", csetItemAudit );

	// put the audit records into the result
	KeyValues *pkvAuditRecords = pkvItem->FindKey( "audit", true );

	FOR_EACH_VEC( vecAudit, nAudit )
	{
		KeyValues *pkvRecord = pkvAuditRecords->CreateNewKey();
	
		const CSchItemAudit & schAudit = vecAudit[nAudit];

		pkvRecord->SetInt( "timestamp", schAudit.m_RTime32Stamp );
		pkvRecord->SetInt( "action", schAudit.m_eAction );
		pkvRecord->SetInt( "owner", schAudit.m_unOwnerID);
		pkvRecord->SetInt( "server_ip", schAudit.m_unServerIP);
		pkvRecord->SetInt( "server_port", schAudit.m_usServerPort);
		pkvRecord->SetInt( "data", schAudit.m_unData );

		AddDataDesc( pkvRecord, schAudit.m_unData, (EItemAction) schAudit.m_eAction );
	}

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_GetItemDetails, "GetItemDetails", k_EGCWebApiPriv_Support )
REQUIRED_GCWG_PARAM( "itemID", "The item to fetch details for" )
END_DECLARE_GCWG_JOB( CJobWG_GetItemDetails );

// -----------------------------------------------------------------------------
// Purpose: Returns a page of items from the cache for the specified user
// -----------------------------------------------------------------------------
class CJobWG_GetAccountHistory : public CGCGameBaseWGJob
{
public:
	CJobWG_GetAccountHistory( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ), m_mapCountForItem( DefLessFunc( uint64) ) {}
	virtual ~CJobWG_GetAccountHistory() 
	{
		FOR_EACH_MAP_FAST( m_mapCountForItem, nItem )
		{
			delete m_mapCountForItem[nItem];
		}
		m_mapCountForItem.Purge();
	}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );
	bool BIsActionConnected( EItemAction eLastAction, uint32 unLastData, EItemAction eCurrentAction, uint32 unData );
private:
	CUtlMap<uint64, CUtlVector< EItemAction > *> m_mapCountForItem;
};

bool CJobWG_GetAccountHistory::BIsActionConnected( EItemAction eLastAction, uint32 unLastData, EItemAction eCurrentAction, uint32 unData )
{
	bool bActionsConnected = false;
	bool bCompareData = true;
	switch( eLastAction )
	{
		case k_EItemActionCraftDestroy:
		case k_EItemActionCraftCreate:
			bActionsConnected = eCurrentAction == k_EItemActionCraftDestroy || eCurrentAction == k_EItemActionCraftCreate;
			break;

		case k_EItemActionSupportDelete:
			bActionsConnected = eCurrentAction == k_EItemActionSupportDelete;
			break;

		case k_EItemActionUnpurchase:
			bActionsConnected = eCurrentAction == k_EItemActionUnpurchase;
			break;

		case k_EItemActionConvertItem:
			bActionsConnected = eCurrentAction == k_EItemActionConvertItem;
			break;

		case k_EItemActionLimitExceeded:
			bActionsConnected = eCurrentAction == k_EItemActionLimitExceeded;
			break;

		case k_EItemActionSupportCreatedByUndo:
		case k_EItemActionSupportDeletedByUndo:
		case k_EItemActionSupportQuantityChangedByUndo:
			bActionsConnected = eCurrentAction == k_EItemActionSupportCreatedByUndo || eCurrentAction == k_EItemActionSupportDeletedByUndo || eCurrentAction == k_EItemActionSupportQuantityChangedByUndo;
			bCompareData = eCurrentAction != k_EItemActionSupportQuantityChangedByUndo && eLastAction != k_EItemActionSupportQuantityChangedByUndo;
			break;

		case k_EItemActionNameChanged_Add:
		case k_EItemActionNameChanged_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionNameChanged_Add || eCurrentAction == k_EItemActionNameChanged_Remove;
			break;

		case k_EItemActionUnlockCrate_Add:
		case k_EItemActionUnlockCrate_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionUnlockCrate_Add || eCurrentAction == k_EItemActionUnlockCrate_Remove;
			break;

		case k_EItemActionPaintItem_Add:
		case k_EItemActionPaintItem_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionPaintItem_Add || eCurrentAction == k_EItemActionPaintItem_Remove;
			break;

		case k_EItemActionAddItemToSocket_Add:
		case k_EItemActionAddItemToSocket_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionAddItemToSocket_Add || eCurrentAction == k_EItemActionAddItemToSocket_Remove;
			break;

		case k_EItemActionAddSocketToItem_Add:
		case k_EItemActionAddSocketToItem_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionAddSocketToItem_Add || eCurrentAction == k_EItemActionAddSocketToItem_Remove;
			break;

		case k_EItemActionRemoveSocketItem_Add:
		case k_EItemActionRemoveSocketItem_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionRemoveSocketItem_Add || eCurrentAction == k_EItemActionRemoveSocketItem_Remove;
			break;

		case k_EItemActionCustomizeItemTexture_Add:
		case k_EItemActionCustomizeItemTexture_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionCustomizeItemTexture_Add || eCurrentAction == k_EItemActionCustomizeItemTexture_Remove;
			break;

		case k_EItemActionItemTraded_Add:
		case k_EItemActionItemTraded_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionItemTraded_Add || eCurrentAction == k_EItemActionItemTraded_Remove;
			break;

		case k_EItemActionSupportRename_Add:
		case k_EItemActionSupportRename_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionSupportRename_Add || eCurrentAction == k_EItemActionSupportRename_Remove;
			break;

		case k_EItemActionSupportDescribe_Add:
		case k_EItemActionSupportDescribe_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionSupportDescribe_Add || eCurrentAction == k_EItemActionSupportDescribe_Remove;
			break;

		case k_EItemActionPeriodicScoreReward_Add:
		case k_EItemActionPeriodicScoreReward_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionPeriodicScoreReward_Add || eCurrentAction == k_EItemActionPeriodicScoreReward_Remove;
			break;

		case k_EItemActionUseItem:
			bActionsConnected = eCurrentAction == k_EItemActionUseItem || eCurrentAction == k_EItemActionAwardGift_Giver || eCurrentAction == k_EItemActionEarnedItem || eCurrentAction == k_EItemActionQuantityChanged;;
			bCompareData = false;
			break;

		case k_EItemActionAwardGift_Giver:
			bActionsConnected = eCurrentAction == k_EItemActionUseItem || eCurrentAction == k_EItemActionAwardGift_Giver;
			bCompareData = false;
			break;

		case k_EItemActionEarnedItem:
			bActionsConnected = eCurrentAction == k_EItemActionEarnedItem || eCurrentAction == k_EItemActionUseItem || eCurrentAction == k_EItemActionQuantityChanged;
			break;

		case k_EItemActionPurchase:
		case k_EItemActionUnpackItemBundle:
		case k_EItemActionCreateItemFromBundle:
		case k_EItemActionAwardStorePromotionItem:
			bActionsConnected = eCurrentAction == k_EItemActionPurchase || eCurrentAction == k_EItemActionUnpackItemBundle || eCurrentAction == k_EItemActionCreateItemFromBundle || eCurrentAction == k_EItemActionAwardStorePromotionItem;
			bCompareData = false;
			break;

		case k_EItemActionRemoveItemName_Remove:
		case k_EItemActionRemoveItemName_Add:
			bActionsConnected = eCurrentAction == k_EItemActionRemoveItemName_Remove || eCurrentAction == k_EItemActionRemoveItemName_Add;
			break;

		case k_EItemActionRemoveItemPaint_Remove:
		case k_EItemActionRemoveItemPaint_Add:
			bActionsConnected = eCurrentAction == k_EItemActionRemoveItemPaint_Remove || eCurrentAction == k_EItemActionRemoveItemPaint_Add;
			break;

		case k_EItemActionGiftWrap_Add:
		case k_EItemActionGiftWrap_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionGiftWrap_Remove || eCurrentAction == k_EItemActionGiftWrap_Add;
			break;

		case k_EItemActionGiftDelivery_Add:
		case k_EItemActionGiftDelivery_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionGiftDelivery_Remove || eCurrentAction == k_EItemActionGiftDelivery_Add;
			break;

		case k_EItemActionGiftUnwrap_Add:
		case k_EItemActionGiftUnwrap_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionGiftUnwrap_Remove || eCurrentAction == k_EItemActionGiftUnwrap_Add;
			break;

		case k_EItemActionPackageItem:
			bActionsConnected = eCurrentAction == k_EItemActionPackageItem && ( unLastData & 0xFFFF0000 ) == ( unData & 0xFFFF0000 );
			bCompareData = false;
			break;

		case k_EItemActionPackageItem_Revoked:
			bActionsConnected = eCurrentAction == k_EItemActionPackageItem_Revoked && ( unLastData & 0xFFFF0000 ) == ( unData & 0xFFFF0000 );
			bCompareData = false;
			break;

		case k_EItemActionCafeOrSchoolItem_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionCafeOrSchoolItem_Remove;
			break;

		case k_EItemActionVACBanned_Remove:
			bActionsConnected = eCurrentAction == k_EItemActionVACBanned_Remove;
			break;

		case k_EItemActionAwardThirdPartyPromo:
		case k_EItemActionUpgradeThirdPartyPromo:
			bActionsConnected = eCurrentAction == k_EItemActionAwardThirdPartyPromo ||  eCurrentAction == k_EItemActionUpgradeThirdPartyPromo;
			break;

		case k_EItemActionCollectItem_CollectedItem:
		case k_EItemActionCollectItem_UpdateCollection:
		case k_EItemActionCollectItem_RemoveCollection:
		case k_EItemActionCollectItem_RedeemReward:
			bActionsConnected = eCurrentAction == k_EItemActionCollectItem_CollectedItem || 
				eCurrentAction == k_EItemActionCollectItem_UpdateCollection || 
				eCurrentAction == k_EItemActionCollectItem_RemoveCollection ||
				eCurrentAction == k_EItemActionCollectItem_RedeemReward;
			break;
	}

	if( bCompareData )
	{
		return bActionsConnected && unLastData == unData;
	}
	else
	{
		return bActionsConnected;
	}
}

bool CJobWG_GetAccountHistory::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSQLAccess sqlAccess;

	uint32 unMaxRecords = pkvRequest->GetInt( "limit", 3000 );

	CFmtStr1024 sQuery( "SELECT TOP %d ItemID, timestamp, action, serverip, serverport, data, Item.defindex "
		"FROM ItemAudit, Item "
		"WHERE ItemAudit.ItemID = Item.ID AND ItemAudit.OwnerID = ? "
		"ORDER BY TimeStamp DESC", unMaxRecords);

	uint32 unAccountID = pkvRequest->GetUint64( "accountID" );

	// read the audit records
	sqlAccess.AddBindParam( unAccountID );
	if( !sqlAccess.BYieldingExecute( "GetAccountHistory", sQuery ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetAccountHistory couldn't read audit history for %d", unAccountID), k_EResultFail );
		return true;
	}

	// put the audit recores in the results
	KeyValues *pkvTransactions = pkvResponse->FindKey( "transactions", true );
	KeyValues *pkvTransaction = NULL;
	KeyValues *pkvAuditRecords = NULL;
	RTime32 unLastTime = 0;
	EItemAction eLastAction = k_EItemActionInvalid;
	uint32 unLastData = 0;
	
	FOR_EACH_SQL_RESULT( sqlAccess, 0, sqlRecord )
	{
		uint64 itemID;
		if( !sqlRecord.BGetUint64Value( 0, &itemID ) )
		{
			SetErrorMessage( pkvResponse, "Unable to read item ID from SQL", k_EResultFail );
			return true;
		}

		uint32 timestamp;
		if( !sqlRecord.BGetUint32Value( 1, &timestamp ) )
		{
			SetErrorMessage( pkvResponse, "Unable to read timestamp from SQL", k_EResultFail );
			return true;
		}

		uint8 action;
		if( !sqlRecord.BGetUint8Value( 2, &action ) )
		{
			SetErrorMessage( pkvResponse, "Unable to read action from SQL", k_EResultFail );
			return true;
		}

		uint32 serverip;
		if( !sqlRecord.BGetUint32Value( 3, &serverip ) )
		{
			SetErrorMessage( pkvResponse, "Unable to read server IP from SQL", k_EResultFail );
			return true;
		}

		uint16 serverPort;
		if( !sqlRecord.BGetUint16Value( 4, &serverPort) )
		{
			SetErrorMessage( pkvResponse, "Unable to read server port from SQL", k_EResultFail );
			return true;
		}

		uint32 data;
		if( !sqlRecord.BGetUint32Value( 5, &data ) )
		{
			SetErrorMessage( pkvResponse, "Unable to read data from SQL", k_EResultFail );
			return true;
		}

		uint16 defIndex;
		if( !sqlRecord.BGetUint16Value( 6, &defIndex ) )
		{
			SetErrorMessage( pkvResponse, "Unable to read defIndex from SQL", k_EResultFail );
			return true;
		}

		CUtlVector< EItemAction > *pActions;
		int nItemIdIndex = m_mapCountForItem.Find( itemID );
		if( m_mapCountForItem.IsValidIndex( nItemIdIndex ) )
		{
			pActions = m_mapCountForItem[nItemIdIndex];
		}
		else
		{
			pActions = new CUtlVector<EItemAction>();
			nItemIdIndex = m_mapCountForItem.Insert( itemID, pActions );
		}
		pActions->AddToTail( (EItemAction)action );

		if( !pkvTransaction || unLastTime != timestamp || !BIsActionConnected( eLastAction, unLastData, (EItemAction)action, data ) )
		{
			pkvTransaction = pkvTransactions->CreateNewKey();
			pkvAuditRecords = pkvTransaction->FindKey( "records", true );
			pkvTransaction->SetInt( "data", data);
			pkvTransaction->SetInt( "timestamp", timestamp );
			pkvTransaction->SetInt( "server_port", serverPort );
			pkvTransaction->SetInt( "server_ip", serverip);
			pkvTransaction->SetInt( "action", action );
			eLastAction = (EItemAction)action;
			unLastTime = timestamp;
			unLastData = data;

			AddDataDesc( pkvTransaction, data, (EItemAction)action );
		}

		KeyValues *pkvRecord = pkvAuditRecords->CreateNewKey();
		pkvRecord->SetInt( "action", action );
		pkvRecord->SetUint64( "id", itemID );
		pkvRecord->SetString( "name", PchNameFromDefIndex( defIndex ) );
		pkvRecord->SetString( "icon_url", PchIconURLFromDefIndex( defIndex ) );
		pkvRecord->SetInt( "data", data ); // include each audit row data just in case

		// some kinds of transactions have a preference about which type shows up in the txn
		bool bReplaceTxnAction = false;
		switch( eLastAction )
		{
			case k_EItemActionAwardGift_Giver:
				bReplaceTxnAction = action == k_EItemActionUseItem;
				break;

			case k_EItemActionUnpackItemBundle:
			case k_EItemActionCreateItemFromBundle:
			case k_EItemActionAwardStorePromotionItem:
				bReplaceTxnAction = action == k_EItemActionPurchase;
				break;
		}

		if( bReplaceTxnAction )
		{
			eLastAction = (EItemAction)action;
			unLastData = data;
			pkvTransaction->SetInt( "data", data);
			pkvTransaction->SetInt( "action", action );
		}

		bool bCanUndo = false;
		switch( pActions->Count() )
		{
			// usually you can only undo the last action for an item
			case 1:
				bCanUndo = true;
				break;

			// the special case is when you have exactly a purchase and unpack for a
			// bundle item. These both happen at the same time, so if you can't undo 
			// in this case you can't undo bundle purchases at all
			case 2: 
				// can't really depend on the order here because the time is the same on both of them
				bCanUndo = 
					pActions->Element(0) == k_EItemActionUnpackItemBundle && pActions->Element(1) == k_EItemActionPurchase
					|| pActions->Element(1) == k_EItemActionUnpackItemBundle && pActions->Element(0) == k_EItemActionPurchase;
				break;
		}

		if( !bCanUndo )
		{
			pkvTransaction->SetInt( "can_undo", 0 );
		}

	}

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_GetAccountHistory, "GetAccountHistory", k_EGCWebApiPriv_Support )
REQUIRED_GCWG_PARAM( "accountID", "The account ID of the user to view history for" )
END_DECLARE_GCWG_JOB( CJobWG_GetAccountHistory );


// -----------------------------------------------------------------------------
// Purpose: Implements some common base functionity for undo and rollback 
//			operations
// -----------------------------------------------------------------------------
class CJobWG_UndoBase : public CGCGameBaseWGJob
{
public:
	CJobWG_UndoBase( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	bool BCanUndo( EItemAction eAction );
	bool BIsDestructive( EItemAction eAction );
	bool BIsCreative( EItemAction eAction );
	bool BIsQuantityChange( EItemAction eAction );
	bool BYieldingSetQuantityForItem( uint64 ulItemID, CSteamID &steamIDOwner, EItemAction eAction, uint32 unNewQuantity );
	bool BYieldingSetQuantityForItem( CSQLAccess & sqlAccess, uint64 ulItemID, CSteamID &steamIDOwner, EItemAction eAction, uint32 unOldQuantity, uint32 unNewQuantity );

private:
};

// -----------------------------------------------------------------------------
// Purpose: Returns true if this kind of action can be undone
// -----------------------------------------------------------------------------
bool CJobWG_UndoBase::BCanUndo( EItemAction eAction )
{
	return BIsCreative( eAction ) || BIsDestructive( eAction ) || BIsQuantityChange( eAction );
}


// -----------------------------------------------------------------------------
// Purpose: Returns true if this kind of action destroys an item
// -----------------------------------------------------------------------------
bool CJobWG_UndoBase::BIsDestructive( EItemAction eAction )
{
	switch( eAction )
	{
	case k_EItemActionDelete:
	case k_EItemActionBanned:
	case k_EItemActionCraftDestroy:
	case k_EItemActionLimitExceeded:
	case k_EItemActionSupportDelete:
	case k_EItemActionSupportDeletedByUndo:
	case k_EItemActionNameChanged_Remove:
	case k_EItemActionUnlockCrate_Remove:
	case k_EItemActionPaintItem_Remove:
	case k_EItemActionAddItemToSocket_Remove:
	case k_EItemActionAddSocketToItem_Remove:
	case k_EItemActionRemoveSocketItem_Remove:
	case k_EItemActionCustomizeItemTexture_Remove:
	case k_EItemActionItemTraded_Remove:
	case k_EItemActionUseItem:
	case k_EItemActionSupportRename_Remove:
	case k_EItemActionUnpackItemBundle:
	case k_EItemActionUnpurchase:
	case k_EItemActionRemoveItemName_Remove:
	case k_EItemActionRemoveItemPaint_Remove:
	case k_EItemActionGiftWrap_Remove:
	case k_EItemActionGiftDelivery_Remove:
	case k_EItemActionGiftUnwrap_Remove:
	case k_EItemActionPackageItem_Revoked:
	case k_EItemActionCafeOrSchoolItem_Remove:
	case k_EItemActionVACBanned_Remove:
	case k_EItemActionUpgradeThirdPartyPromo:
	case k_EItemActionExpired:
	case k_EItemActionCollectItem_RemoveCollection:
	case k_EItemActionCollectItem_CollectedItem:
		return true;

	default:
		return false;
	}
}


// -----------------------------------------------------------------------------
// Purpose: Returns true if this kind of action creates an item
// -----------------------------------------------------------------------------
bool CJobWG_UndoBase::BIsCreative( EItemAction eAction )
{
	switch( eAction )
	{
	case k_EItemActionSupportCreatedByUndo:
	case k_EItemActionRestored:
	case k_EItemActionGSCreate:
	case k_EItemActionAwardAchievement:
	case k_EItemActionAwardTime:
	case k_EItemActionManualCreate:
	case k_EItemActionCraftCreate:
	case k_EItemActionAutoGrantItem:
	case k_EItemActionCrossGameAchievement:
	case k_EItemActionAwardGift_Receiver:
	case k_EItemActionPurchase:	
	case k_EItemActionNameChanged_Add:
	case k_EItemActionUnlockCrate_Add:
	case k_EItemActionPaintItem_Add:
	case k_EItemActionAddItemToSocket_Add:
	case k_EItemActionAddSocketToItem_Add:	
	case k_EItemActionRemoveSocketItem_Add:	
	case k_EItemActionCustomizeItemTexture_Add:
	case k_EItemActionItemTraded_Add:
	case k_EItemActionSupportRename_Add:
	case k_EItemActionCreateItemFromBundle:
	case k_EItemActionAwardStorePromotionItem:
	case k_EItemActionEarnedItem:
	case k_EItemActionRefundedItem:
	case k_EItemActionAwardThirdPartyPromo:
	case k_EItemActionRemoveItemName_Add:
	case k_EItemActionRemoveItemPaint_Add:
	case k_EItemActionHalloweenDrop:
	case k_EItemActionSteamWorkshopContributor:
	case k_EItemActionGiftWrap_Add:
	case k_EItemActionGiftDelivery_Add:
	case k_EItemActionGiftUnwrap_Add:
	case k_EItemActionPackageItem:
	case k_EItemActionHandleMapToken:
	case k_EItemActionCollectItem_UpdateCollection:
	case k_EItemActionCollectItem_RedeemReward:
		return true;

	default:
		return false;
	}
}


// -----------------------------------------------------------------------------
// Purpose: Returns true if this kind of action changes the quanity on an item
// -----------------------------------------------------------------------------
bool CJobWG_UndoBase::BIsQuantityChange( EItemAction eAction )
{
	switch( eAction )
	{
	case k_EItemActionSupportQuantityChangedByUndo:
	case k_EItemActionQuantityChanged:
		return true;

	default:
		return false;
	}
}


// -----------------------------------------------------------------------------
// Purpose: Sets the quantity for an item and records an audit record for the change
// -----------------------------------------------------------------------------
bool CJobWG_UndoBase::BYieldingSetQuantityForItem( uint64 ulItemID, CSteamID &steamIDOwner, EItemAction eAction, uint32 unNewQuantity )
{
	// figure out what fields we're updating and querying on
	static const CColumnSet csUpdate = CSET_1_COL( CSchItem, k_iField_unQuantity );
	static const CColumnSet csWhere = CSET_1_COL( CSchItem, k_iField_ulID );

	// start a transaction for all this work
	CSQLAccess sqlAccess;

	// read the old quantity
	CSchItem schItem;
	schItem.m_ulID = ulItemID;
	if( !sqlAccess.BYieldingReadRecordWithWhereColumns( &schItem, csUpdate, csWhere ) )
	{
		EmitError( SPEW_GC, "Unable to read old item %llu to undo qty change\n", ulItemID );
		return false;
	}
	uint32 unOldQuantity = schItem.m_unQuantity;

	// write the audit record in a transaction with the actual item change
	sqlAccess.BBeginTransaction( "BYieldingSetQuantityForItem" );
	if( !BYieldingSetQuantityForItem( sqlAccess, ulItemID, steamIDOwner, eAction, unOldQuantity, unNewQuantity ) )
		return false;

	return sqlAccess.BCommitTransaction( );
}

bool CJobWG_UndoBase::BYieldingSetQuantityForItem( CSQLAccess & sqlAccess, uint64 ulItemID, CSteamID &steamIDOwner, EItemAction eAction, uint32 unOldQuantity, uint32 unNewQuantity )
{
	// figure out what fields we're updating and querying on
	static const CColumnSet csUpdate = CSET_1_COL( CSchItem, k_iField_unQuantity );
	static const CColumnSet csWhere = CSET_1_COL( CSchItem, k_iField_ulID );

	CSchItemAudit schItemAudit;
	schItemAudit.m_RTime32Stamp = CRTime::RTime32TimeCur();
	schItemAudit.m_ulItemID = ulItemID;
	schItemAudit.m_eAction = eAction;
	schItemAudit.m_unOwnerID = steamIDOwner.GetAccountID();
	schItemAudit.m_unServerIP = 0;
	schItemAudit.m_usServerPort = 0;
	schItemAudit.m_unData = unOldQuantity;

	DbgVerify( sqlAccess.BYieldingInsertRecord( &schItemAudit ) );

	CEconUserSession *pSession = m_pGCGameBase->FindEconUserSession( steamIDOwner );
	if( pSession )
	{
		pSession->RecordAuditRecord( schItemAudit );
	}

	CSchItem schItem;
	schItem.m_ulID = ulItemID;
	schItem.m_unQuantity = unNewQuantity;

	DbgVerify( sqlAccess.BYieldingUpdateRecord( schItem, csWhere, csUpdate ) );

	return true;
}


// -----------------------------------------------------------------------------
// Purpose: Undo a single item audit action
// -----------------------------------------------------------------------------
class CJobWG_UndoItemAction : public CJobWG_UndoBase
{
public:
	CJobWG_UndoItemAction( CGCGameBase *pGC ) : CJobWG_UndoBase( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );
	bool BYieldingDoUndo( uint64 ulItemID, RTime32 unTimestamp, EItemAction eAction, const CSteamID & actorID, KeyValues *pkvResponse, CUtlVector<CGCSharedObjectCache *> *pvecCaches );

private:
};

// -----------------------------------------------------------------------------
// Purpose: Do the actual undo work
// -----------------------------------------------------------------------------
bool CJobWG_UndoItemAction::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	const char *pchItemIDs = pkvRequest->GetString( "itemID", 0 );
	RTime32 unTimestamp = pkvRequest->GetInt( "timestamp", 0 );
	const char *pchActions = pkvRequest->GetString( "actionType", 0 );
	CSteamID actorID( pkvRequest->GetUint64( "token/steamid" ) );

	CUtlVector<char *> vecItemIDStrings;
	Q_SplitString( pchItemIDs, ",", vecItemIDStrings );
	CUtlVector<char *> vecActions;
	Q_SplitString( pchActions, ",", vecActions);

	if( vecItemIDStrings.Count() != vecActions.Count() )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Item ID count (%d) did not match action count (%d)", vecItemIDStrings.Count(), vecActions.Count() ), k_EResultFail );
		vecItemIDStrings.PurgeAndDeleteElements();
		vecActions.PurgeAndDeleteElements();
		return true;
	}

	CUtlVector<CGCSharedObjectCache *> vecCaches;
	CUtlVector<uint64> vecItemIDs;
	bool bSuccess = true;
	for( int i=0; i<vecItemIDStrings.Count(); i++ )
	{
		uint64 ulItemID;
		if( vecItemIDStrings[i][0] == '-' )
		{
			ulItemID = (uint64)Q_atoi64( vecItemIDStrings[i] );
		}
		else
		{
			ulItemID = Q_atoui64( vecItemIDStrings[i] );
		}
		vecItemIDs.AddToTail( ulItemID );
		EItemAction eAction = (EItemAction)Q_atoi( vecActions[i] );

		bSuccess = BYieldingDoUndo( ulItemID, unTimestamp, eAction, actorID, pkvResponse, &vecCaches );
	}

	vecItemIDStrings.PurgeAndDeleteElements();
	vecActions.PurgeAndDeleteElements();

	// reload all those caches
	for( int i=0; i<vecCaches.Count(); i++ )
	{
		m_pGCGameBase->YieldingReloadCache( vecCaches[i] );
		CFmtStr1024 sDataURL = GetAccountHistoryURL( vecCaches[i]->GetOwner(), vecItemIDs.Base(), vecItemIDs.Count() );
		CFmtStr1024 sData( "Undo (%s), %s, (%s)|%s", pchItemIDs, CRTime::Render( unTimestamp ), pchActions, sDataURL.Access() );
		GGCBase()->BYieldingRecordSupportAction( actorID, vecCaches[i]->GetOwner(), sData, pkvRequest->GetString( "note", "Undo Operation" ) );
	}


	return bSuccess;
}

bool CJobWG_UndoItemAction::BYieldingDoUndo( uint64 ulItemID, RTime32 unTimestamp, EItemAction eAction, const CSteamID & actorID, KeyValues *pkvResponse, CUtlVector<CGCSharedObjectCache *> *pvecCaches )
{
	// see if we even support undo for this kind of action
	if(!BCanUndo( eAction ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "UndoItemAction can't undo actions of type %s", PchNameFromEItemAction( eAction ) ), k_EResultFail );
		return true;
	}

	static const char *pchQuery = "SELECT timestamp, action, ownerID, data "
	"FROM ItemAudit "
	"WHERE ItemAudit.ItemID = ? "
	"ORDER BY timestamp ";

	// read all the records for this item ID. There are probably only a few
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( ulItemID );
	CUtlVector< CSchItemAudit > vecAudit;
	if( !sqlAccess.BYieldingReadRecordsWithQuery( &vecAudit, pchQuery, CSET_4_COL( CSchItemAudit, k_iField_RTime32Stamp, k_iField_eAction, k_iField_unOwnerID, k_iField_unData ) ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "UndoItemAction couldn't read audit history for %llu", ulItemID ), k_EResultFail );
		return true;
	}

	// see which event this is within the list
	int nUndoEvent = -1;
	FOR_EACH_VEC( vecAudit, nEvent )
	{
		if( vecAudit[nEvent].m_eAction == eAction && vecAudit[nEvent].m_RTime32Stamp == unTimestamp )
		{
			nUndoEvent = nEvent;
		}
	}

	// we can't rollback events we can't find
	if( nUndoEvent == -1 )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "UndoItemAction can't find action to undo %llu, %u, %s", ulItemID, unTimestamp, PchNameFromEItemAction( eAction ) ), k_EResultFail );
		return true;
	}

	// we can't rollback events unless they are the last one for the item
	if( nUndoEvent < vecAudit.Count()-1 )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "UndoItemAction can't undo %llu, %u, %s because it is not the last event", ulItemID, unTimestamp, PchNameFromEItemAction( eAction ) ), k_EResultFail );
		return true;
	}

	// we'll probably be able to do this rollback. Go ahead and get the SO cache
	CSteamID ownerID( vecAudit[nUndoEvent].m_unOwnerID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	CGCSharedObjectCache *pCache = m_pGCGameBase->YieldingGetLockedSOCache( ownerID );
	if( !pCache )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "UndoItemAction can't find cache for %s", ownerID.Render() ), k_EResultFail );
		return true;
	}

	// undo the event
	if( BIsQuantityChange( eAction ) )
	{
		uint32 unOldQuantity = vecAudit[nUndoEvent].m_unData;
		if( !BYieldingSetQuantityForItem( ulItemID, ownerID, k_EItemActionSupportQuantityChangedByUndo, unOldQuantity ) )
		{
			CGCWGJobMgr::SetErrorMessage( pkvResponse, "Operation failed due to SQL error", k_EResultFail );
			return false;
		}
	}
	else if( BIsCreative( eAction ) )
	{
		// Now restore the items
		CUtlVector<CSchItem> vecItems;
		CSchItem schItem;
		schItem.m_ulID = ulItemID;
		vecItems.AddToTail( schItem );
		if ( !BYieldingChangeOwnerForItems( vecItems, ownerID, 0, k_EItemActionSupportDeletedByUndo, actorID.GetAccountID() ) )
		{
			CGCWGJobMgr::SetErrorMessage( pkvResponse, "Operation failed due to SQL error", k_EResultFail );
			return false;
		}
	}
	else
	{
		Assert( BIsDestructive( eAction ) );

		// Now restore the items
		CUtlVector<CSchItem> vecItems;
		CSchItem schItem;
		schItem.m_ulID = ulItemID;
		vecItems.AddToTail( schItem );
		if ( !BYieldingChangeOwnerForItems( vecItems, ownerID, ownerID.GetAccountID(), k_EItemActionSupportCreatedByUndo, actorID.GetAccountID() ) )
		{
			CGCWGJobMgr::SetErrorMessage( pkvResponse, "Operation failed due to SQL error", k_EResultFail );
			return false;
		}
	}

	if( !pvecCaches->HasElement( pCache) )
		pvecCaches->AddToTail( pCache );

	return true;
}
DECLARE_GCWG_JOB( CGCGameBase, CJobWG_UndoItemAction, "UndoItemAction", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "itemID", "The itemID on the audit record" )
	REQUIRED_GCWG_PARAM( "timestamp", "The timestamp on the audit record" )
	REQUIRED_GCWG_PARAM( "actionType", "The action on the audit record" )
END_DECLARE_GCWG_JOB( CJobWG_UndoItemAction );


// -----------------------------------------------------------------------------
// Purpose: Undo a single item audit action
// -----------------------------------------------------------------------------
class CJobWG_Rollback : public CJobWG_UndoBase
{
public:
	CJobWG_Rollback( CGCGameBase *pGC ) : CJobWG_UndoBase( pGC ), m_mapItemWork( DefLessFunc(uint64) ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );
	void ProcessEvent(const CSchItemAudit & schAudit );

private:
	enum RollbackAction
	{
		Create,
		Destroy,
		Nothing
	};

	struct ItemWork_t
	{
		uint64 m_ulItemID;
		RollbackAction m_eAction;
		uint32 m_unNewQuantity; // this is zero if quantity shouldn't be set
	};

	ItemWork_t & FindOrCreateItemWork( uint64 ulItemID );
	CUtlMap<uint64, ItemWork_t> m_mapItemWork;
};


// -----------------------------------------------------------------------------
// Purpose: Find or create an item work struct for this itemID and return it.
// -----------------------------------------------------------------------------
CJobWG_Rollback::ItemWork_t & CJobWG_Rollback::FindOrCreateItemWork( uint64 ulItemID )
{
	int nIndex = m_mapItemWork.Find( ulItemID );
	if( !m_mapItemWork.IsValidIndex( nIndex ) )
	{
		// add a new do-nothing item work struct
		ItemWork_t itemWork;
		itemWork.m_ulItemID = ulItemID;
		itemWork.m_eAction = Nothing;
		itemWork.m_unNewQuantity = 0;

		nIndex = m_mapItemWork.Insert( ulItemID, itemWork );
	}
	return m_mapItemWork[ nIndex ];
}


// -----------------------------------------------------------------------------
// Purpose: Add the next audit event in the rollback sequence to the work list.
//			Each audit record to be rolled back is passed to this function from
//			newest to oldest. What work to do is accumulated per item ID.
// -----------------------------------------------------------------------------
void CJobWG_Rollback::ProcessEvent(const CSchItemAudit & schAudit )
{
	ItemWork_t & itemWork = FindOrCreateItemWork( schAudit.m_ulItemID );
	if( BIsCreative( (EItemAction)schAudit.m_eAction ) )
	{
		switch ( itemWork.m_eAction )
		{
			case Create:
				// we were destroying later in the record, which means
				// ignoring that destroy and this create will result in 
				// no change to the item
				itemWork.m_eAction = Nothing;
				break;
			case Destroy:
				// this should never happen, but destroy anyway
				AssertMsg1( false, "Extra create in audit record for %llu", itemWork.m_ulItemID );
				break;
			case Nothing:
				// We've got nothing to do with this item yet, so roll back 
				// the create by destroying it
				itemWork.m_eAction = Destroy;
				break;
		}
	}
	else if( BIsDestructive( (EItemAction)schAudit.m_eAction ) )
	{
		switch ( itemWork.m_eAction )
		{
		case Create:
			// this should never happen, but create anyway
			AssertMsg1( false, "Extra create in audit record for %llu", itemWork.m_ulItemID );
			break;
		case Destroy:
			// we were creating later in the record, which means
			// ignoring that create and this destroy will result in 
			// no change to the item
			itemWork.m_eAction = Nothing;
			break;
		case Nothing:
			// We've got nothing to do with this item yet, so roll back 
			// the create by destroying it
			itemWork.m_eAction = Create;
			break;
		}
	}
	else if( BIsQuantityChange( (EItemAction)schAudit.m_eAction ) )
	{
		// We always want the oldest quantity change event because it
		// has the quantity at the rollback time
		itemWork.m_unNewQuantity = schAudit.m_unData;
	}
}


// -----------------------------------------------------------------------------
// Purpose: Do the actual undo work
// -----------------------------------------------------------------------------
bool CJobWG_Rollback::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSteamID ownerID( pkvRequest->GetUint64( "steamID" ) );
	RTime32 unTimestamp = pkvRequest->GetInt( "timestamp", 0 );
	CSteamID actorID( pkvRequest->GetUint64( "token/steamid" ) );

	if( unTimestamp == 0 )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Rollback for %s had an invalid time", ownerID.Render() ), k_EResultFail );
		return true;
	}

	// read all the current quantity values for relevant items
	static const char *pchQtyQuery = "SELECT DISTINCT ID, Quantity "
		"FROM Item INNER JOIN ItemAudit ON ID=ItemID "
		"WHERE Action IN (5, 53) AND OwnerID = ? AND Timestamp >= ?"; // QtyUpdated and QtyUpdated_Undo;

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( ownerID.GetAccountID() );
	sqlAccess.AddBindParam( unTimestamp );
	CUtlVector< CSchItem > vecItemQty;
	if( !sqlAccess.BYieldingReadRecordsWithQuery( &vecItemQty, pchQtyQuery, CSET_2_COL( CSchItem, k_iField_ulID, k_iField_unQuantity ) ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Rollback couldn't read item quantities history for %s", ownerID.Render() ), k_EResultFail );
		return true;
	}

	static const char *pchQuery = "SELECT ItemID, timestamp, action, data "
	"FROM ItemAudit "
	"WHERE OwnerID = ? AND ItemAudit.timestamp >= ? "
	"ORDER BY timestamp DESC";

	// read all the records for this item ID. There are probably only a few
	sqlAccess.AddBindParam( ownerID.GetAccountID() );
	sqlAccess.AddBindParam( unTimestamp );
	CUtlVector< CSchItemAudit > vecAudit;
	if( !sqlAccess.BYieldingReadRecordsWithQuery( &vecAudit, pchQuery, CSET_4_COL( CSchItemAudit, k_iField_ulItemID, k_iField_RTime32Stamp, k_iField_eAction, k_iField_unData ) ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Rollback couldn't read audit history for %s", ownerID.Render() ), k_EResultFail );
		return true;
	}

	// process all the events to build our list of work
	FOR_EACH_VEC( vecAudit, nEvent )
	{
		ProcessEvent( vecAudit[nEvent]);
	}

	// column sets for the fixup queries
	static const CColumnSet csUpdateOwner = CSET_1_COL( CSchItem, k_iField_unAccountID );
	static const CColumnSet csUpdateOwnerPosition = CSET_2_COL( CSchItem, k_iField_unAccountID, k_iField_unInventory );
	static const CColumnSet csWhere = CSET_1_COL( CSchItem, k_iField_ulID );

	// audit record for creates
	RTime32 unNow = CRTime::RTime32TimeCur();
	CSchItemAudit schAuditCreate;
	schAuditCreate.m_RTime32Stamp = unNow;
	schAuditCreate.m_eAction = k_EItemActionSupportCreatedByUndo;
	schAuditCreate.m_unOwnerID = ownerID.GetAccountID();
	schAuditCreate.m_unServerIP = 0;
	schAuditCreate.m_usServerPort = 0;
	schAuditCreate.m_unData = actorID.GetAccountID();

	// audit record for destroys
	CSchItemAudit schAuditDelete;
	schAuditDelete.m_RTime32Stamp = unNow;
	schAuditDelete.m_eAction = k_EItemActionSupportDeletedByUndo;
	schAuditDelete.m_unOwnerID = ownerID.GetAccountID();
	schAuditDelete.m_unServerIP = 0;
	schAuditDelete.m_usServerPort = 0;
	schAuditDelete.m_unData = actorID.GetAccountID();

	// item object for creates
	CSchItem schItemCreate;
	schItemCreate.m_unInventory = GetUnacknowledgedPositionFor(UNACK_ITEM_SUPPORT);
	schItemCreate.m_unAccountID = ownerID.GetAccountID();

	// item object for deletes
	CSchItem schItemDelete;
	schItemDelete.m_unAccountID = 0;

	// get the cache lock before doing the SQL work
	CGCSharedObjectCache *pCache = m_pGCGameBase->YieldingGetLockedSOCache( ownerID );
	if( !pCache )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Rollback couldn't lock cache for %s", ownerID.Render() ), k_EResultFail );
		return true;
	}
	CEconUserSession *pSession = m_pGCGameBase->FindEconUserSession( ownerID );

	// put all that work in one giant transaction
	sqlAccess.BBeginTransaction( "ItemRollback" );
	CUtlVector<uint64> vecItemIDs;
	FOR_EACH_MAP_FAST( m_mapItemWork, nItem )
	{
		ItemWork_t & itemWork = m_mapItemWork[nItem];
		switch( itemWork.m_eAction )
		{
			case Create:
			{
				schItemCreate.m_ulID = schAuditCreate.m_ulItemID = itemWork.m_ulItemID;
				DbgVerify( sqlAccess.BYieldingUpdateRecord( schItemCreate, csWhere, csUpdateOwnerPosition ) );
				DbgVerify( sqlAccess.BYieldingInsertRecord( &schAuditCreate ) );
				vecItemIDs.AddToTail( itemWork.m_ulItemID );

				if( pSession )
				{
					pSession->RecordAuditRecord( schAuditCreate );
				}
			}
			break;
			case Destroy:
			{
				schItemDelete.m_ulID = schAuditDelete.m_ulItemID = itemWork.m_ulItemID;
				DbgVerify( sqlAccess.BYieldingUpdateRecord( schItemDelete, csWhere, csUpdateOwnerPosition ) );
				DbgVerify( sqlAccess.BYieldingInsertRecord( &schAuditDelete ) );
				vecItemIDs.AddToTail( itemWork.m_ulItemID );

				if( pSession )
				{
					pSession->RecordAuditRecord( schAuditDelete );
				}
			}
			break;
		}

		// if we have a new quantity set that too, just in case
		if( itemWork.m_unNewQuantity != 0 )
		{
			uint32 unOldQuantity = 0;
			FOR_EACH_VEC( vecItemQty, nItem )
			{
				const CSchItem & item = vecItemQty[nItem];
				if( item.m_ulID == itemWork.m_ulItemID )
				{
					unOldQuantity = item.m_unQuantity;
					break;
				}
			}

			// only update the quantity if we have an old value to record
			if( unOldQuantity )
			{
				DbgVerify( BYieldingSetQuantityForItem( sqlAccess, itemWork.m_ulItemID, ownerID, k_EItemActionSupportQuantityChangedByUndo, unOldQuantity, itemWork.m_unNewQuantity ) );
			}
		}
	}

	// commit all those changes
	if( !sqlAccess.BCommitTransaction( true ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Rollback SQL commit failed for %s", ownerID.Render() ), k_EResultFail );
		return true;
	}

	// reload the cache
	m_pGCGameBase->YieldingReloadCache( pCache );

	CFmtStr1024 sDataURL = GetAccountHistoryURL( ownerID, vecItemIDs.Base(), vecItemIDs.Count() );
	CFmtStr1024 sData( "Rollback items to %s|%s", CRTime::Render( unTimestamp ), sDataURL.Access() );
	GGCBase()->BYieldingRecordSupportAction( actorID, ownerID, sData, pkvRequest->GetString( "note", "Rollback Operation" ) );

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_Rollback, "Rollback", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "steamID", "The steam ID of the account to roll back" )
	REQUIRED_GCWG_PARAM( "timestamp", "The timestamp on the audit record" )
	OPTIONAL_GCWG_PARAM( "note", "The note to record with this support action" )
END_DECLARE_GCWG_JOB( CJobWG_Rollback );

	
// -----------------------------------------------------------------------------
// Purpose: Gets the name of a recipe from its ID
// -----------------------------------------------------------------------------
class CJobWG_GetRecipeName : public CGCGameBaseWGJob
{
public:
	CJobWG_GetRecipeName( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_GetRecipeName::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	int nRecipeID = pkvRequest->GetInt( "recipeID", -1 );
	CEconCraftingRecipeDefinition *pRecipe = GEconManager()->GetItemSchema()->GetRecipeDefinition( nRecipeID );

	if( !pRecipe )
	{
		pkvResponse->SetString( "name", "Unknown Recipe" );
	}
	else
	{
		char rchRecipeName[1024];
		Q_StrSubst( m_pGCGameBase->LocalizeToken( pRecipe->GetName(), k_Lang_English ),
			"%s1", m_pGCGameBase->LocalizeToken( pRecipe->GetName_A(), k_Lang_English ),
			rchRecipeName, Q_ARRAYSIZE( rchRecipeName ) );
		pkvResponse->SetString( "name", rchRecipeName );
	}
	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_GetRecipeName, "GetRecipeName", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "recipeID", "The recipe to fetch a name" )
END_DECLARE_GCWG_JOB( CJobWG_GetRecipeName );


// -----------------------------------------------------------------------------
// Purpose: Gets the name of a recipe from its ID
// -----------------------------------------------------------------------------
class CJobWG_SetItemName : public CGCGameBaseWGJob
{
public:
	CJobWG_SetItemName( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_SetItemName::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSteamID ownerID( pkvRequest->GetUint64( "steamID" ) );
	uint64 ulItemID = pkvRequest->GetUint64( "itemID", 0 );
	CSteamID actorID( pkvRequest->GetUint64( "token/steamid" ) );
	const char *pchNewName = pkvRequest->GetString( "newName", NULL );

	CGCSharedObjectCache *pSOCache = m_pGCGameBase->YieldingGetLockedSOCache( ownerID );
	if( !pSOCache )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Unable to get SO cache for %s", ownerID.Render() ), k_EResultFail );
		return true;
	}

	CEconItem idxItem;
	idxItem.SetItemID( ulItemID );

	CEconItem *pOldItem = (CEconItem *)pSOCache->FindSharedObject( idxItem );
	if( !pOldItem )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Unable to find item %llu in %s's inventory", ulItemID, ownerID.Render() ), k_EResultFail );
		return true;
	}


	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "SupportNameItem" );

	// create a new item and copy from the old item
	CEconItem *pNewItem = new CEconItem();
	*pNewItem = *pOldItem;

	// It needs a new ID
	pNewItem->SetItemID( GEconManager()->GetItemFactory().GetNextID() );

	// set the name
	pNewItem->SetCustomName( pchNewName );

	// "delete" Naming Tool, the original item, and add the new item to the transaction
	YieldingAddAuditRecord( &sqlAccess, pNewItem, ownerID.GetAccountID(), k_EItemActionSupportRename_Add, actorID.GetAccountID() );
	YieldingAddAuditRecord( &sqlAccess, pOldItem, ownerID.GetAccountID(), k_EItemActionSupportRename_Remove, actorID.GetAccountID() );
	bool bSuccess = pNewItem->BYieldingAddInsertToTransaction( sqlAccess ) &&
		pOldItem->BYieldingAddRemoveToTransaction( sqlAccess );
	if ( !bSuccess )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Unable build SQL to rename %llu for %s", ulItemID, ownerID.Render() ), k_EResultFail );
		delete pNewItem;
		return true;
	}

	// commit to database
	if ( !sqlAccess.BCommitTransaction() )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Unable commit SQL to rename %llu for %s", ulItemID, ownerID.Render() ), k_EResultFail );
		delete pNewItem;
		return true;
	}

	pSOCache->BDestroyObject( idxItem, false );
	ADDOBJECT( pSOCache, pNewItem );

	pkvResponse->SetUint64( "new_item_id", pNewItem->GetItemID() );

	CFmtStr1024 sDataURL = GetAccountHistoryURL( ownerID, &ulItemID, 1 );
	CFmtStr1024 sData( "Rename %llu to %s|%s", pNewItem->GetItemID(), pchNewName, sDataURL.Access() );
	GGCBase()->BYieldingRecordSupportAction( actorID, ownerID, sData, pkvRequest->GetString( "note", "Rename Operation" ) );

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_SetItemName, "SetItemName", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "steamID", "The ID of the user that owns the item" )
	REQUIRED_GCWG_PARAM( "itemID", "The ID of the item to rename" )
	REQUIRED_GCWG_PARAM( "newName", "The new name to put on the item" )
	OPTIONAL_GCWG_PARAM( "note", "The note to record in the support activity log" )
END_DECLARE_GCWG_JOB( CJobWG_SetItemName );


// -----------------------------------------------------------------------------
// Purpose: Sets the custom description of an item.
// -----------------------------------------------------------------------------
class CJobWG_SetItemDesc : public CGCGameBaseWGJob
{
public:
	CJobWG_SetItemDesc( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_SetItemDesc::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSteamID ownerID( pkvRequest->GetUint64( "steamID" ) );
	uint64 ulItemID = pkvRequest->GetUint64( "itemID", 0 );
	CSteamID actorID( pkvRequest->GetUint64( "token/steamid" ) );
	const char *pchNewDesc = pkvRequest->GetString( "newDesc", NULL );

	CGCSharedObjectCache *pSOCache = m_pGCGameBase->YieldingGetLockedSOCache( ownerID );
	if( !pSOCache )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Unable to get SO cache for %s", ownerID.Render() ), k_EResultFail );
		return true;
	}

	CEconItem idxItem;
	idxItem.SetItemID( ulItemID );

	CEconItem *pOldItem = (CEconItem *)pSOCache->FindSharedObject( idxItem );
	if( !pOldItem )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Unable to find item %llu in %s's inventory", ulItemID, ownerID.Render() ), k_EResultFail );
		return true;
	}


	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "SupportDescItem" );

	// create a new item and copy from the old item
	CEconItem *pNewItem = new CEconItem();
	*pNewItem = *pOldItem;

	// It needs a new ID
	pNewItem->SetItemID( GEconManager()->GetItemFactory().GetNextID() );

	// set the name
	pNewItem->SetCustomDesc( pchNewDesc );

	// "delete" Naming Tool, the original item, and add the new item to the transaction
	YieldingAddAuditRecord( &sqlAccess, pNewItem, ownerID.GetAccountID(), k_EItemActionSupportDescribe_Add, actorID.GetAccountID() );
	YieldingAddAuditRecord( &sqlAccess, pOldItem, ownerID.GetAccountID(), k_EItemActionSupportDescribe_Remove, actorID.GetAccountID() );
	bool bSuccess = pNewItem->BYieldingAddInsertToTransaction( sqlAccess ) &&
		pOldItem->BYieldingAddRemoveToTransaction( sqlAccess );
	if ( !bSuccess )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Unable build SQL to redesc %llu for %s", ulItemID, ownerID.Render() ), k_EResultFail );
		delete pNewItem;
		return true;
	}

	// commit to database
	if ( !sqlAccess.BCommitTransaction() )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Unable commit SQL to redesc %llu for %s", ulItemID, ownerID.Render() ), k_EResultFail );
		delete pNewItem;
		return true;
	}

	pSOCache->BDestroyObject( idxItem, false );
	ADDOBJECT( pSOCache, pNewItem );

	pkvResponse->SetUint64( "new_item_id", pNewItem->GetItemID() );

	CFmtStr1024 sDataURL = GetAccountHistoryURL( ownerID, &ulItemID, 1 );
	CFmtStr1024 sData( "Describe %llu as %s|%s", pNewItem->GetItemID(), pchNewDesc, sDataURL.Access() );
	GGCBase()->BYieldingRecordSupportAction( actorID, ownerID, sData, pkvRequest->GetString( "note", "Describe Operation" ) );

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_SetItemDesc, "SetItemDesc", k_EGCWebApiPriv_Support )
REQUIRED_GCWG_PARAM( "steamID", "The ID of the user that owns the item" )
	REQUIRED_GCWG_PARAM( "itemID", "The ID of the item to describe" )
	REQUIRED_GCWG_PARAM( "newDesc", "The new description to put on the item" )
	OPTIONAL_GCWG_PARAM( "note", "The note to record in the support activity log" )
END_DECLARE_GCWG_JOB( CJobWG_SetItemDesc );


// -----------------------------------------------------------------------------
// Purpose: Gets a list of a user's transactions
// -----------------------------------------------------------------------------
class CJobWG_GetTransactionList : public CGCGameBaseWGJob
{
public:
	CJobWG_GetTransactionList( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};


bool CJobWG_GetTransactionList::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSteamID steamID( pkvRequest->GetUint64( "steamID" ) );

	static const char *pchQuery = "select tftransaction.txnID, tftransaction.steamtxnid, TimeInit, TimeLastMod, Currency, status, "
		"    timestamp, flagstatus, flagger, "
		"    SUM( Cost ) as [Total Cost], COUNT(txnlineitem.line) as [ItemCount] "
		" from TFTransaction "
		"LEFT JOIN FlaggedTransactions ON TFTransaction.TxnID = FlaggedTransactions.TxnID "
		"LEFT JOIN TxnLineItem ON TFTransaction.TxnID = TxnLineItem.TxnID "
		"WHERE TFTransaction.AccountID = ? "
		"GROUP BY TFTransaction.TxnID, TFTransaction.SteamTxnID, TimeInit, TimeLastMod, Currency, status, "
		"TimeStamp, flagstatus, flagger ";

	// read the audit records
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( steamID.GetAccountID() );
	if( !sqlAccess.BYieldingExecute( "GetTransactionList", pchQuery ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetTransactionList couldn't read transaction history for %s", steamID.Render() ), k_EResultFail );
		return true;
	}

	KeyValues *pkvTransactions = pkvResponse->FindKey( "transactions", true );

	FOR_EACH_SQL_RESULT( sqlAccess, 0, record )
	{
		uint64 ulTxnID, ulSteamTxnID;
		RTime32 unTimeInit, unTimeLastMod, unTimeFlag;
		uint8 ubCurrency, ubStatus, ubFlagStatus;
		uint32 unFlagger;
		int nCost, nItemCount;

		record.BGetUint64Value( 0, &ulTxnID );
		record.BGetUint64Value( 1, &ulSteamTxnID );
		record.BGetUint32Value( 2, &unTimeInit );
		record.BGetUint32Value( 3, &unTimeLastMod );
		record.BGetUint8Value( 4, &ubCurrency );
		record.BGetUint8Value( 5, &ubStatus );
		record.BGetUint32Value( 6, &unTimeFlag );
		record.BGetUint8Value( 7, &ubFlagStatus );
		record.BGetUint32Value( 8, &unFlagger );
		record.BGetIntValue( 9, &nCost );
		record.BGetIntValue( 10, &nItemCount );

		KeyValues *pkvTransaction = pkvTransactions->CreateNewKey();

		pkvTransaction->SetUint64( "txn_id", ulTxnID );
		pkvTransaction->SetUint64( "steam_txn_id", ulSteamTxnID );
		pkvTransaction->SetInt( "time_init", unTimeInit);
		pkvTransaction->SetInt( "time_last_mod", unTimeLastMod );
		pkvTransaction->SetString( "currency", PchNameFromECurrency( (ECurrency)ubCurrency ) );
		pkvTransaction->SetString( "status", PchNameFromEPurchaseState( (EPurchaseState)ubStatus ) );
		if( unTimeFlag )
		{
			pkvTransaction->SetInt( "flag_time", unTimeFlag );
			pkvTransaction->SetString( "flag_status", PchNameFromEPurchaseState( (EPurchaseState) ubFlagStatus ) );
			pkvTransaction->SetInt( "flag_flagger", unFlagger );
		}
		else
		{
			pkvTransaction->SetInt( "flag_time", 0 );
		}
		pkvTransaction->SetInt( "cost", nCost );
		pkvTransaction->SetInt( "item_count", nItemCount );
	}

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_GetTransactionList, "GetTransactionList", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "steamID", "The user to fetch transactions for" )
END_DECLARE_GCWG_JOB( CJobWG_GetTransactionList );


// -----------------------------------------------------------------------------
// Purpose: Gets the details for a single transaction
// -----------------------------------------------------------------------------
class CJobWG_GetTransactionDetails : public CGCGameBaseWGJob
{
public:
	CJobWG_GetTransactionDetails( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_GetTransactionDetails::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	uint64 ulTxnID = pkvRequest->GetUint64( "txnID" );

	// read the transaction itself records
	CSQLAccess sqlAccess;
	CUtlVector<CSchTFTransaction> vecTransactions;
	sqlAccess.AddBindParam( ulTxnID );
	if( !sqlAccess.BYieldingReadRecordsWithWhereClause( &vecTransactions, "TxnID = ?", CSET_FULL( CSchTFTransaction ) ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetTransactionList couldn't read transaction history for %llu", ulTxnID ), k_EResultFail );
		return true;
	}

	if( !vecTransactions.Count() )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetTransactionList find transaction %llu", ulTxnID ), k_EResultFail );
		return true;
	}

	Assert( vecTransactions.Count() == 1 );

	KeyValues *pkvTransaction = pkvResponse->FindKey( "transaction", true );
	const CSchTFTransaction & schTransaction = vecTransactions[0];

	pkvTransaction->SetUint64( "txn_id", ulTxnID );
	pkvTransaction->SetInt( "account_id", schTransaction.m_unAccountID );
	pkvTransaction->SetUint64( "steam_txn_id", schTransaction.m_ulSteamTxnID );
	pkvTransaction->SetInt( "time_init", schTransaction.m_RTime32Init );
	pkvTransaction->SetInt( "time_last_mod", schTransaction.m_RTime32LastMod );
	pkvTransaction->SetString( "currency", PchNameFromECurrency( (ECurrency)schTransaction.m_eCurrency ) );
	pkvTransaction->SetString( "status", PchNameFromEPurchaseState( (EPurchaseState)schTransaction.m_eStatus ) );

	// read all the line items
	CUtlVector<CSchTxnLineItem> vecLineItems;
	sqlAccess.AddBindParam( ulTxnID );
	if( !sqlAccess.BYieldingReadRecordsWithWhereClause( &vecLineItems, "TxnID = ?", CSET_FULL( CSchTxnLineItem ) ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetTransactionList couldn't read transaction line items for %s", ulTxnID ), k_EResultFail );
		return true;
	}

	KeyValues *pkvItems = pkvTransaction->FindKey( "items", true );

	FOR_EACH_VEC( vecLineItems, nItem )
	{
		const CSchTxnLineItem & lineItem = vecLineItems[nItem];
		KeyValues *pkvItem = pkvItems->CreateNewKey();

		pkvItem->SetInt( "line_number", lineItem.m_ucLine );
		pkvItem->SetUint64( "item_id", lineItem.m_ulItemID );
		pkvItem->SetInt( "cost", lineItem.m_unCost );
		pkvItem->SetString( "name", PchNameFromDefIndex( lineItem.m_usDefIndex ) );
		pkvItem->SetString( "image", PchIconURLFromDefIndex( lineItem.m_usDefIndex ) );
	}

	// read the flag for the transaction if there is one
	CSchFlaggedTransactions schFlag;
	schFlag.m_ulTxnID = ulTxnID;
	if( sqlAccess.BYieldingReadRecordWithWhereColumns( &schFlag, CSET_FULL( CSchFlaggedTransactions ), CSET_1_COL( CSchFlaggedTransactions, k_iField_ulTxnID ) ) )
	{
		pkvTransaction->SetInt( "flag_time", schFlag.m_RTime32Stamp );
		pkvTransaction->SetInt( "flag_account", schFlag.m_unFlagger );
		pkvTransaction->SetString( "flag_reason", PchNameFromEPurchaseState( (EPurchaseState)schFlag.m_eFlagStatus ) );
	}

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_GetTransactionDetails, "GetTransactionDetails", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "txnID", "The TF transaction ID to fetch " )
END_DECLARE_GCWG_JOB( CJobWG_GetTransactionDetails );

// -----------------------------------------------------------------------------
// Purpose: Finds the transaction where an item was purchased
// -----------------------------------------------------------------------------
class CJobWG_FindItemTransaction : public CGCGameBaseWGJob
{
public:
	CJobWG_FindItemTransaction( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_FindItemTransaction::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	uint64 ulItemID = pkvRequest->GetUint64( "itemID" );

	// read the transaction itself records
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( ulItemID );
	uint64 ulTxnID = 0;
	uint32 unOwnerID = 0;
	if( !sqlAccess.BYieldingExecute( "FindItemTransaction", "SELECT TxnLineItem.TxnID, AccountID FROM TxnLineItem, TFTransaction WHERE TxnLineItem.ItemID = ? AND TxnLineItem.TxnID = TFTransaction.TxnID" ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "FindItemTransaction couldn't find line item for %llu", ulItemID ), k_EResultFail );
		return true;
	}

	// if we have a result, use it
	if( sqlAccess.GetResultSetCount() == 1 && sqlAccess.GetResultSetRowCount( 0 ) )
	{
		CSQLRecord record = sqlAccess.GetResultRecord( 0, 0 );
		record.BGetUint64Value( 0, &ulTxnID );
		record.BGetUint32Value( 1, &unOwnerID );
	}

	pkvResponse->SetUint64( "txn_id", ulTxnID );
	pkvResponse->SetInt( "owner_id", unOwnerID );

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_FindItemTransaction, "FindItemTransaction", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "itemID", "The ID of the item to find a transaction for" )
END_DECLARE_GCWG_JOB( CJobWG_FindItemTransaction );


// -----------------------------------------------------------------------------
// Purpose: Gets the list of flagged transactions
// -----------------------------------------------------------------------------
class CJobWG_GetFlaggedTransactions : public CGCGameBaseWGJob
{
public:
	CJobWG_GetFlaggedTransactions( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};


bool CJobWG_GetFlaggedTransactions::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	const char *pchQuery = "SELECT FlaggedTransactions.TimeStamp, FlagStatus, Flagger, AccountID, TFTransaction.TxnID, SteamTxnID, TimeInit, TimeLastMod, Currency, Status "
		"FROM TFTransaction, FlaggedTransactions "
		"WHERE TFTransaction.TxnID = FlaggedTransactions.TxnID ";


	// read the audit records
	CSQLAccess sqlAccess;
	if( !sqlAccess.BYieldingExecute( "GetFlaggedTransactions", pchQuery ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetFlaggedTransactions couldn't read flagged transaction list" ), k_EResultFail );
		return true;
	}

	if( sqlAccess.GetResultSetCount() != 1 )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetFlaggedTransactions got %d result sets instead of 1", sqlAccess.GetResultSetCount() ), k_EResultFail );
		return true;
	}

	Assert( 10 == sqlAccess.GetResults()->GetResultSet( 0 )->GetColumnCount() );

	KeyValues *pkvTransactions = pkvResponse->FindKey( "transactions", true );

	FOR_EACH_SQL_RESULT( sqlAccess, 0, record )
	{
		uint32 unAccountID, unFlaggerID;
		uint64 ulTxnID, ulSteamTxnID;
		uint8 eCurrency, eStatus, eFlaggedStatus;
		RTime32 rtime32Init, rtime32LastMod, rtime32Flagged;

		record.BGetUint32Value( 0, &rtime32Flagged );
		record.BGetUint8Value( 1, &eFlaggedStatus);
		record.BGetUint32Value( 2, &unFlaggerID );
		record.BGetUint32Value( 3, &unAccountID );
		record.BGetUint64Value( 4, &ulTxnID );
		record.BGetUint64Value( 5, &ulSteamTxnID );
		record.BGetUint32Value( 6, &rtime32Init );
		record.BGetUint32Value( 7, &rtime32LastMod );
		record.BGetUint8Value( 8, &eCurrency );
		record.BGetUint8Value( 9, &eStatus);

		KeyValues *pkvTransaction = pkvTransactions->CreateNewKey();

		pkvTransaction->SetUint64( "flag_timestamp", rtime32Flagged );
		pkvTransaction->SetUint64( "flagger_id", unFlaggerID );
		pkvTransaction->SetUint64( "account_id", unAccountID );
		pkvTransaction->SetUint64( "txn_id", ulTxnID );
		pkvTransaction->SetUint64( "steam_txn_id", ulSteamTxnID );
		pkvTransaction->SetInt( "time_init", rtime32Init );
		pkvTransaction->SetInt( "time_last_mod", rtime32LastMod );
		pkvTransaction->SetString( "currency", PchNameFromECurrency( (ECurrency)eCurrency ) );
		pkvTransaction->SetString( "status", PchNameFromEPurchaseState( (EPurchaseState)eStatus ) );
		pkvTransaction->SetString( "flagged_status", PchNameFromEPurchaseState( (EPurchaseState)eFlaggedStatus ) );
	}

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_GetFlaggedTransactions, "GetFlaggedTransactions", k_EGCWebApiPriv_Support )
END_DECLARE_GCWG_JOB( CJobWG_GetFlaggedTransactions );


// -----------------------------------------------------------------------------
// Purpose: Flag the transaction
// -----------------------------------------------------------------------------
class CJobWG_FlagTransaction : public CGCGameBaseWGJob
{
public:
	CJobWG_FlagTransaction( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};


bool CJobWG_FlagTransaction::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	uint64 ulTxnID = pkvRequest->GetUint64( "txn_id", 0 );
	CSteamID steamID( pkvRequest->GetUint64( "steamID" ) );
	CSteamID actorID( pkvRequest->GetUint64( "token/steamid" ) );

	if( !ulTxnID )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "FlagTransaction was missing txn_id param" ), k_EResultInvalidParam );
		return true;
	}

	if( !BYieldingFlagTransaction( ulTxnID, k_EPurchaseStateInvalid, actorID.GetAccountID() ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "FlagTransaction failed for %llu", ulTxnID ), k_EResultFail);
		return true;
	}

	CFmtStr1024 sDataURL = GetTransactionHistoryURL( steamID, ulTxnID );
	CFmtStr1024 sData( "Flagged Transaction %llu|%s", ulTxnID, sDataURL.Access() );
	GGCBase()->BYieldingRecordSupportAction( actorID, steamID, sData, pkvRequest->GetString( "note", "Flagged Transaction" ) );

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_FlagTransaction, "FlagTransaction", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "txn_id", "The ID of the transaction to flag" )
	REQUIRED_GCWG_PARAM( "steamID", "The SteamID of the user for this transaction" )
	REQUIRED_GCWG_PARAM( "note", "The note to record for this flagging" )
END_DECLARE_GCWG_JOB( CJobWG_FlagTransaction );


// -----------------------------------------------------------------------------
// Purpose: Marks a flagged transaction as resolved
// -----------------------------------------------------------------------------
class CJobWG_ResolveTransactionFlag : public CGCGameBaseWGJob
{
public:
	CJobWG_ResolveTransactionFlag( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};


bool CJobWG_ResolveTransactionFlag::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	uint64 ulTxnID = pkvRequest->GetUint64( "txn_id", 0 );
	CSteamID steamID( pkvRequest->GetUint64( "steamID" ) );
	CSteamID actorID( pkvRequest->GetUint64( "token/steamid" ) );

	if( !ulTxnID )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "FlagTransaction was missing txn_id param" ), k_EResultInvalidParam );
		return true;
	}

	// read the flag
	CSQLAccess sqlAccess;
	CSchFlaggedTransactions schFlag;
	schFlag.m_ulTxnID = ulTxnID;
	if( !sqlAccess.BYieldingReadRecordWithWhereColumns( &schFlag, CSET_FULL( CSchFlaggedTransactions ), CSET_1_COL( CSchFlaggedTransactions, k_iField_ulTxnID ) ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Unable to load transaction flag for %llu", ulTxnID ), k_EResultFail);
		return true;
	}

	// start a transaction because we might have two changes to make
	sqlAccess.BBeginTransaction( "ResolveTxnFlag" );

	// remove the flag itself
	if( !sqlAccess.BYieldingDeleteRecord( schFlag, CSET_1_COL( CSchFlaggedTransactions, k_iField_ulTxnID ) ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Unable to add flag delete to transaction for %llu", ulTxnID ), k_EResultFail);
		sqlAccess.RollbackTransaction();
		return true;
	}

	// if the flag isn't of type Invalid, set the transaction to match the flagged value and clear the flag
	if( schFlag.m_eFlagStatus != k_EPurchaseStateInvalid )
	{
		CSchTFTransaction schTransaction;
		schTransaction.m_ulTxnID = ulTxnID;
		schTransaction.m_eStatus = schFlag.m_eFlagStatus;

		if( !sqlAccess.BYieldingUpdateRecord( schTransaction, CSET_1_COL( CSchTFTransaction, k_iField_ulTxnID ), CSET_1_COL( CSchTFTransaction, k_iField_eStatus ) ) )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "Unable to add txn update for resolve for %llu", ulTxnID ), k_EResultFail);
			sqlAccess.RollbackTransaction();
			return true;
		}
	}

	// commit the changes
	if( !sqlAccess.BCommitTransaction() )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "failed to commit transaction resolve for %llu", ulTxnID ), k_EResultFail);
		return true;
	}

	CFmtStr1024 sDataURL = GetTransactionHistoryURL( steamID, ulTxnID );
	CFmtStr1024 sData( "Resolved %s flag on Txn %llu|%s", schFlag.m_eFlagStatus == k_EPurchaseStateInvalid ? "Support" : PchNameFromEPurchaseState( (EPurchaseState)schFlag.m_eFlagStatus ), ulTxnID, sDataURL.Access() );
	GGCBase()->BYieldingRecordSupportAction( actorID, steamID, sData, pkvRequest->GetString( "note", "Flagged Transaction" ) );

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_ResolveTransactionFlag, "ResolveTransactionFlag", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "txn_id", "The ID of the transaction to flag" )
	REQUIRED_GCWG_PARAM( "steamID", "The SteamID of the user for this transaction" )
	REQUIRED_GCWG_PARAM( "note", "The note to record for this flagging" )
END_DECLARE_GCWG_JOB( CJobWG_ResolveTransactionFlag );


// -----------------------------------------------------------------------------
// Purpose: Gets the list of flagged transactions
// -----------------------------------------------------------------------------
class CJobWG_GetDropHistory : public CGCGameBaseWGJob
{
public:
	CJobWG_GetDropHistory( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};


bool CJobWG_GetDropHistory::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSteamID steamID( pkvRequest->GetUint64( "steamID" ) );

	static const char *pchQuery = "SELECT ItemID, DefIndex, timestamp, ServerIP, ServerPort, Data "
		"FROM ItemAudit INNER JOIN Item ON ID=ItemID "
		"WHERE OwnerID = ? AND Action = 7; " // 7 = k_EItemActionAwardTime
		"SELECT TimeStamp, RewardPoints, NextRewardAt, PointCap, LastCapRollover "
		"FROM PointCapAudit "
		"WHERE AccountID = ?; ";

	// read the audit records
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( steamID.GetAccountID() );
	sqlAccess.AddBindParam( steamID.GetAccountID() );
	if( !sqlAccess.BYieldingExecute( "GetDropHistory", pchQuery ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetDropHistory couldn't read flagged drop history" ), k_EResultFail );
		return true;
	}

	if( sqlAccess.GetResultSetCount() != 2 )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetFlaggedTransactions got %d result sets instead of 2", sqlAccess.GetResultSetCount() ), k_EResultFail );
		return true;
	}

	Assert( 6 == sqlAccess.GetResults()->GetResultSet( 0 )->GetColumnCount() );
	Assert( 5 == sqlAccess.GetResults()->GetResultSet( 1 )->GetColumnCount() );

	KeyValues *pkvDrops = pkvResponse->FindKey( "drops", true );

	FOR_EACH_SQL_RESULT( sqlAccess, 0, record )
	{	// ItemID, DefIndex, timestamp, ServerIP, ServerPort, data
		uint32 unServerIP, unData;
		uint16 usDefIndex, usServerPort;
		uint64 ulItemID;
		RTime32 rtime32Drop;

		record.BGetUint64Value( 0, &ulItemID );
		record.BGetUint16Value( 1, &usDefIndex);
		record.BGetUint32Value( 2, &rtime32Drop );
		record.BGetUint32Value( 3, &unServerIP );
		record.BGetUint16Value( 4, &usServerPort );
		record.BGetUint32Value( 5, &unData);

		KeyValues *pkvDrop = pkvDrops->CreateNewKey();

		pkvDrop->SetUint64( "item_id", ulItemID );
		pkvDrop->SetInt( "timestamp", rtime32Drop );
		pkvDrop->SetInt( "server_ip", unServerIP );
		pkvDrop->SetInt( "server_port", usServerPort );
		pkvDrop->SetString( "type", PchNameFromDefIndex( usDefIndex ) );
		pkvDrop->SetString( "icon_url", PchIconURLFromDefIndex( usDefIndex ) );
		pkvDrop->SetInt( "data", unData );
	}

	KeyValues *pkvRollovers = pkvResponse->FindKey( "rollovers", true );

	FOR_EACH_SQL_RESULT( sqlAccess, 1, record )
	{	// TimeStamp, RewardPoints, NextRewardAt, PointCap, LastCapRollover
		uint32 unRewardPoints, unNextReward, unPointCap;
		RTime32 rtime32Audit, rtime32Rollover;

		record.BGetUint32Value( 0, &rtime32Audit );
		record.BGetUint32Value( 1, &unRewardPoints);
		record.BGetUint32Value( 2, &unNextReward );
		record.BGetUint32Value( 3, &unPointCap );
		record.BGetUint32Value( 4, &rtime32Rollover );

		KeyValues *pkvRollover = pkvRollovers->CreateNewKey();

		pkvRollover->SetInt( "timestamp", rtime32Audit );
		pkvRollover->SetInt( "reward_points", unRewardPoints );
		pkvRollover->SetInt( "next_reward", unNextReward );
		pkvRollover->SetInt( "point_cap", unPointCap );
		pkvRollover->SetInt( "last_rollover", rtime32Rollover );
	}

	CGCSharedObjectCache *pSOCache = m_pGCGameBase->YieldingGetLockedSOCache( steamID );
	if( !pSOCache )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetDropHistory unable to get So cache for %s", steamID.Render()), k_EResultFail );
		return true;
	}

	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconGameAccount::k_nTypeID );
	if( !pTypeCache )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetDropHistory unable to get So type cache for items for %s", steamID.Render()), k_EResultFail );
		return true;
	}
	if( !pTypeCache->GetCount() )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetDropHistory unable to get CEconGameAccount %s", steamID.Render()), k_EResultFail );
		return true;
	}

	CEconGameAccount *pAccount = (CEconGameAccount *)pTypeCache->GetObject( 0 );
	pkvResponse->SetInt( "last_rollover", pAccount->Obj().m_unLastCapRollover );
	pkvResponse->SetInt( "next_reward", pAccount->Obj().m_unNextRewardAt );
	pkvResponse->SetInt( "next_crate", pAccount->Obj().m_unNextSupplyCrateAt );
	pkvResponse->SetInt( "reward_points", pAccount->Obj().m_unRewardPoints );
	pkvResponse->SetInt( "point_cap", pAccount->Obj().m_unPointCap );

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_GetDropHistory, "GetDropHistory", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "steamID", "The user to fetch a drop history for" )
END_DECLARE_GCWG_JOB( CJobWG_GetDropHistory);


// -----------------------------------------------------------------------------
// Purpose: Gets the list of trades the user has participated in
// -----------------------------------------------------------------------------
class CJobWG_GetTradeHistory : public CGCGameBaseWGJob
{
public:
	CJobWG_GetTradeHistory( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};


bool CJobWG_GetTradeHistory::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSteamID steamID( pkvRequest->GetUint64( "steamID" ) );

	// read the audit records
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( steamID.GetAccountID() );
	sqlAccess.AddBindParam( steamID.GetAccountID() );
	CUtlVector< CSchTradeAudit > vecTrades;
	if ( !sqlAccess.BYieldingReadRecordsWithWhereClause( &vecTrades, "AccountIDPartyA = ? OR AccountIDPartyB = ?", CSET_FULL( CSchTradeAudit ) ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetTradeHistory couldn't read trade audit history" ), k_EResultFail );
		return true;
	}

	KeyValues *pkvTrades = pkvResponse->FindKey( "trades", true );

	FOR_EACH_VEC( vecTrades, i )
	{
		const CSchTradeAudit &tradeAudit = vecTrades[i];
		KeyValues *pkvTrade = pkvTrades->CreateNewKey();

		pkvTrade->SetInt( "timestamp", tradeAudit.m_RTime32Stamp );
		pkvTrade->SetInt( "accountid_partya", tradeAudit.m_unAccountIDPartyA );
		pkvTrade->SetInt( "accountid_partyb", tradeAudit.m_unAccountIDPartyB );
		pkvTrade->SetInt( "numitems_partya", tradeAudit.m_unItemCountPartyA );
		pkvTrade->SetInt( "numitems_partyb", tradeAudit.m_unItemCountPartyB );
		pkvTrade->SetInt( "data", tradeAudit.m_unData  );
	}

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_GetTradeHistory, "GetTradeHistory", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "steamID", "The user to fetch a trade history for" )
END_DECLARE_GCWG_JOB( CJobWG_GetTradeHistory);



// -----------------------------------------------------------------------------
// Purpose: Reloads the SO cache for an account
// -----------------------------------------------------------------------------
class CJobWG_ReloadAccount : public CGCGameBaseWGJob
{
public:
	CJobWG_ReloadAccount( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_ReloadAccount::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSteamID ownerID( pkvRequest->GetUint64( "steamID" ) );

	CGCSharedObjectCache *pSOCache = m_pGCGameBase->YieldingGetLockedSOCache( ownerID );
	if( !pSOCache )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Unable to get SO cache for %s", ownerID.Render() ), k_EResultFail );
		return true;
	}

	m_pGCGameBase->YieldingReloadCache( pSOCache );

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_ReloadAccount, "ReloadAccount", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "steamID", "The ID of the user that owns the item" )
END_DECLARE_GCWG_JOB( CJobWG_ReloadAccount );


// -----------------------------------------------------------------------------
// Purpose: Deletes all items for an account
// -----------------------------------------------------------------------------
class CJobWG_DeleteAll : public CGCGameBaseWGJob
{
public:
	CJobWG_DeleteAll( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_DeleteAll::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSteamID steamID( pkvRequest->GetUint64( "steamID" ) );
	CSteamID actorID( pkvRequest->GetUint64( "token/steamid" ) );

	CGCSharedObjectCache *pSOCache = m_pGCGameBase->YieldingGetLockedSOCache( steamID );
	if( !pSOCache )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Unable to get SO cache for %s", steamID.Render() ), k_EResultFail );
		return true;
	}

	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconItem::k_nTypeID );
	if( !pTypeCache )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "%s had no items to delete", steamID.Render() ), k_EResultFail );
		return true;
	}

	CUtlVector< CEconItem * > vecItems;
	CFmtStr1024 sItemIDs;
	for( uint32 unIndex = 0; unIndex < pTypeCache->GetCount(); unIndex++ )
	{
		CEconItem *pItem = (CEconItem *)pTypeCache->GetObject( unIndex );
		vecItems.AddToTail( pItem );
	}

	if( vecItems.Count() > 0 && !BYieldingRemoveItemsFromPlayer( pSOCache, vecItems, k_EItemActionSupportDelete, actorID.GetAccountID() ) )
	{
		SetErrorMessage( pkvResponse, "Unable to write deleted items to the DB" , k_EResultFail );
		return true;
	}


	CFmtStr1024 sDataURL = GetAccountHistoryURL( steamID, NULL, 0 );
	CFmtStr1024 sData( "Delete all items|%s", sDataURL.Access() );
	GGCBase()->BYieldingRecordSupportAction( actorID, steamID, sData, pkvRequest->GetString( "note", "Items removed by support" ) );

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_DeleteAll, "DeleteAll", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "steamID", "The ID of the user that owns the item" )
	OPTIONAL_GCWG_PARAM( "note", "The note to record in the support activity log" )
END_DECLARE_GCWG_JOB( CJobWG_DeleteAll );


// -----------------------------------------------------------------------------
// Purpose: Deletes all non-purchased items for an account
// -----------------------------------------------------------------------------
class CJobWG_DeleteNonPurchasedItems : public CGCGameBaseWGJob
{
public:
	CJobWG_DeleteNonPurchasedItems( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_DeleteNonPurchasedItems::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSteamID steamID( pkvRequest->GetUint64( "steamID" ) );
	CSteamID actorID( pkvRequest->GetUint64( "token/steamid" ) );

	CGCSharedObjectCache *pSOCache = m_pGCGameBase->YieldingGetLockedSOCache( steamID );
	if( !pSOCache )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Unable to get SO cache for %s", steamID.Render() ), k_EResultFail );
		return true;
	}

	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconItem::k_nTypeID );
	if( !pTypeCache )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "%s had no items to delete", steamID.Render() ), k_EResultFail );
		return true;
	}

	CUtlVector< CEconItem * > vecItems;
	CFmtStr1024 sItemIDs;
	for( uint32 unIndex = 0; unIndex < pTypeCache->GetCount(); unIndex++ )
	{
		CEconItem *pItem = (CEconItem *)pTypeCache->GetObject( unIndex );
		if ( pItem->GetOrigin() == kEconItemOrigin_Purchased || pItem->GetOrigin() == kEconItemOrigin_StorePromotion || pItem->GetOrigin() == kEconItemOrigin_Achievement )
			continue;
		vecItems.AddToTail( pItem );
	}

	if( vecItems.Count() > 0 && !BYieldingRemoveItemsFromPlayer( pSOCache, vecItems, k_EItemActionSupportDelete, actorID.GetAccountID() ) )
	{
		SetErrorMessage( pkvResponse, "Unable to write deleted items to the DB" , k_EResultFail );
		return true;
	}


	CFmtStr1024 sDataURL = GetAccountHistoryURL( steamID, NULL, 0 );
	CFmtStr1024 sData( "Delete all non-purchased items|%s", sDataURL.Access() );
	GGCBase()->BYieldingRecordSupportAction( actorID, steamID, sData, pkvRequest->GetString( "note", "Items removed by support" ) );

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_DeleteNonPurchasedItems, "DeleteNonPurchasedItems", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "steamID", "The ID of the user that owns the items" )
	OPTIONAL_GCWG_PARAM( "note", "The note to record in the support activity log" )
END_DECLARE_GCWG_JOB( CJobWG_DeleteNonPurchasedItems );


// -----------------------------------------------------------------------------
// Purpose: Checks to see if the user has items 
// -----------------------------------------------------------------------------
class CJobWG_HasItems : public CGCGameBaseWGJob
{
public:
	CJobWG_HasItems( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_HasItems::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSteamID steamID( pkvRequest->GetUint64( "steamID" ) );

	CGCSharedObjectCache *pSOCache = m_pGCGameBase->YieldingGetLockedSOCache( steamID );
	if( !pSOCache )
	{
		pkvResponse->SetInt( "result", k_EResultFail );
		return true;
	}

	pkvResponse->SetInt( "result", k_EResultOK );

	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconItem::k_nTypeID );
	if( pTypeCache && pTypeCache->GetCount() )
	{
		pkvResponse->SetInt( "has_items", 1 );
		return true;
	}

	pTypeCache = pSOCache->GetTypeCache( CEconGameAccount::k_nTypeID );
	if( pTypeCache && pTypeCache->GetCount() )
	{
		CEconGameAccount *pGameAccount = (CEconGameAccount *)pTypeCache->GetObject( 0 );
		if( pGameAccount->Obj().m_unRewardPoints > 0 )
		{
			pkvResponse->SetInt( "has_items", 1 );
			return true;
		}
	}

	pkvResponse->SetInt( "has_items", 0 );

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_HasItems, "HasItems", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "steamID", "The ID of the user to check" )
END_DECLARE_GCWG_JOB( CJobWG_HasItems );


