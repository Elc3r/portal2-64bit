//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Jobs related to the TF in-game store
//=============================================================================//

#include "cbase.h"
#include "gcsdk/accountdetails.h"
#include "gcsdk/sharedobjecttransaction.h"
#include "gcsdk/gcleaderboardapi.h"
#include "gcsdk/http.h"
#include "econ_contribution.h"
#include "econ/econ_sharedobjectcache.h"
#include "econ/econ_jobs_store.h"
#include "tf_jobs_store.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
static const uint32 kItemDefID_MapLoverHat = 1899;

//-----------------------------------------------------------------------------
// Purpose: Handle any special instructions for the item.
//-----------------------------------------------------------------------------

CGCEconStoreJobHandler::EHandleSpecialItemResult CGCTFStoreJobHandler::HandleSpecialItem( GCSDK::CSharedObjectTransaction &transaction, 
																						  CGCSharedObjectCache *pSOCache,
																						  CUtlVector< CEconItem * > &vecItems,
																						  CEconItem *pItem, 
																						  const CEconItemDefinition* pItemDef,
																						  uint32 unData,
																						  bool bBundledItem )
{
	CSteamID steamID = pSOCache->GetOwner();

	// If it is a map token, then add a map lover's hat.
	if ( !Q_strncmp( pItemDef->GetItemClass(), "map_token", ARRAYSIZE( "map_token" ) ) )
	{
		if ( HandleMapToken( transaction, pSOCache, pItemDef->GetDefinitionIndex(), vecItems, unData ) == false )
		{
			return kHandleSpecialResult_Error;
		}

		if ( !bBundledItem && pItem ) 
		{
			// mark it as "deleted" by setting account id to 0
			pItem->SetAccountID( 0 );

			// add an audit record that says the map token was handled
			YieldingAddAuditRecord( &transaction.GetSQLAccess(), pItem, steamID.GetAccountID(), k_EItemActionHandleMapToken, unData );
		}

		return kHandleSpecialResult_Handled;
	}

	// Check if they are buying a decal-ready item, then throw in a "free" decal tool
	if ( pItemDef->GetCapabilities() & ITEM_CAP_CAN_CUSTOMIZE_TEXTURE )
	{
		static CSchemaItemDefHandle pItemDef_DecalTool( "Customize Texture Tool" );
		if ( pItemDef_DecalTool == NULL )
		{
			Assert( pItemDef_DecalTool );
			GCSDK::EmitError( GCSDK::SPEW_GC, "Could not create free decal tool, because could not find decal tool definition!\n" );
			return kHandleSpecialResult_Error;
		}

		CEconGameAccount *pGameAccount = GetEconGameAccount( pSOCache );
		CEconItem *pTool = CreatePurchasedItem( steamID, pGameAccount, pItemDef_DecalTool->GetDefinitionIndex(), kEconItemOrigin_StorePromotion );
		if ( !pTool )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Could not create decal tool for user %s\n", steamID.Render() );
			return kHandleSpecialResult_Error;
		}

		// Setup audit records and notifications as a "promotional item"
		SetupPromotionalItem( transaction.GetSQLAccess(), pGameAccount, pTool );

		// add to vector
		vecItems.AddToTail( pTool );
	}

	// If they are buying a wedding ring, throw in the gift wrap and the nametag "for free".
	static CSchemaItemDefHandle pItemDef_WeddingRing( "Something Special For Someone Special (Tool)" );
	if ( pItemDef_WeddingRing == NULL )
	{
		GCSDK::EmitError( GCSDK::SPEW_GC, "Could not find wedding ring definition '%s' for comparison/free item granting!\n", pItemDef_WeddingRing.GetName() );
	}

	if ( pItemDef == pItemDef_WeddingRing )
	{
		static CSchemaItemDefHandle pItemDef_GiftWrap( "Gift Wrap" );
		static CSchemaItemDefHandle pItemDef_NameTag( "Name Tag" );

		if ( pItemDef_GiftWrap == NULL || pItemDef_GiftWrap == NULL )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Could not create free tools for wedding ring purchase -- missing gift wrap/name tag definition!\n" );
			return kHandleSpecialResult_Error;
		}

		CEconGameAccount *pGameAccount = GetEconGameAccount( pSOCache );
		CEconItem *pGiftWrap = CreatePurchasedItem( steamID, pGameAccount, pItemDef_GiftWrap->GetDefinitionIndex(), kEconItemOrigin_StorePromotion );
		CEconItem *pNameTag = CreatePurchasedItem( steamID, pGameAccount, pItemDef_NameTag->GetDefinitionIndex(), kEconItemOrigin_StorePromotion );
		if ( pGiftWrap == NULL || pNameTag == NULL )
		{
			// Clean up anything we made that didn't work.
			delete pGiftWrap;
			delete pNameTag;

			GCSDK::EmitError( GCSDK::SPEW_GC, "Could not create gift wrap/name tag tools for user %s for wedding ring purchase\n", steamID.Render() );
			return kHandleSpecialResult_Error;
		}

		// Setup audit records and notifications as a "promotional item"
		SetupPromotionalItem( transaction.GetSQLAccess(), pGameAccount, pGiftWrap );
		SetupPromotionalItem( transaction.GetSQLAccess(), pGameAccount, pNameTag );

		vecItems.AddToTail( pGiftWrap );
		vecItems.AddToTail( pNameTag );
	}

	return kHandleSpecialResult_NotSpecial;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CGCTFStoreJobHandler::HasMapLoverHat( CGCSharedObjectCache *pSOCache )
{
	GCSDK::CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconItem::k_nTypeID, true );
	if ( pTypeCache )
	{
		for ( uint32 i = 0; i < pTypeCache->GetCount(); ++i )
		{
			CEconItem *pItem = (CEconItem*)( pTypeCache->GetObject( i ) );
			if ( pItem->GetDefinitionIndex() == kItemDefID_MapLoverHat )
			{
				return true;
			}
		}
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CGCTFStoreJobHandler::HandleMapToken( CSharedObjectTransaction &transaction, CGCSharedObjectCache *pSOCache, 
										  uint16 unMapTokenDefIndex, CUtlVector< CEconItem * > &vecItems, uint32 unData )
{
	CSteamID steamID = pSOCache->GetOwner();
	CEconGameAccount *pGameAccount = GetEconGameAccount( pSOCache );

	// give out the hat if we haven't already
	{
		bool bHasMapLoverHat = HasMapLoverHat( pSOCache );

		// check vector of added items
		if ( !bHasMapLoverHat )
		{
			FOR_EACH_VEC( vecItems, i )
			{
				CEconItem *pItem = vecItems[i];
				if ( pItem->GetDefinitionIndex() == kItemDefID_MapLoverHat )
				{
					bHasMapLoverHat = true;
					break;
				}
			}
		}

		// if we don't have the hat, then add it
		if ( !bHasMapLoverHat )
		{
			CEconItem *pHat = CreatePurchasedItem( steamID, pGameAccount, kItemDefID_MapLoverHat );
			if ( !pHat )
			{
				GCSDK::EmitError( GCSDK::SPEW_GC, "Could not create map lover hat for user %s", steamID.Render() );
				return false;
			}
			// add to vector
			vecItems.AddToTail( pHat );
			// add item to DB
			pHat->BYieldingAddInsertToTransaction( transaction.GetSQLAccess() );
			// add audit record for the add of the bundled item
			YieldingAddAuditRecord( &transaction.GetSQLAccess(), pHat, steamID.GetAccountID(), k_EItemActionPurchase, unData );
		}
	}

	// add map contribution--either add one or increment the value of an existing one
	GCSDK::CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CTFMapContribution::k_nTypeID, true );
	if ( pTypeCache )
	{
		CTFMapContribution queryItem;
		queryItem.Obj().set_account_id( steamID.GetAccountID() );
		queryItem.Obj().set_def_index( unMapTokenDefIndex );
		CTFMapContribution *pMapContribution = (CTFMapContribution*)transaction.FindSharedObject( pSOCache, queryItem );
		if ( pMapContribution )
		{
			transaction.AddManagedObject( pSOCache, pMapContribution );
			pMapContribution->Obj().set_contribution_level( pMapContribution->Obj().contribution_level() + 1 );
			transaction.BModifiedObject( pMapContribution, CSOTFMapContribution::kContributionLevelFieldNumber );
		}
		else
		{
			pMapContribution = new CTFMapContribution();
			pMapContribution->Obj() = queryItem.Obj();
			pMapContribution->Obj().set_contribution_level( 1 );
			transaction.BAddNewObject( pSOCache, pMapContribution );
		}
	}

	// stats tracking for purchased map stamps
	GGCEcon()->BYieldingIncrementPeriodicScore( transaction.GetSQLAccess(),
												steamID.GetAccountID(),
												kPeriodicScoreEvent_MapStampsPurchased,
												1 );

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
EPurchaseResult CGCTFStoreJobHandler::YieldingOnCompleteTransaction( CSchTFTransaction & schTransaction, CUtlVector< CEconItem * > & vecItems )
{
	// Steam ID of the purchaser
	CSteamID steamID( schTransaction.m_unAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );

	GCSDK::CGCSharedObjectCache *pSOCache = GGCTF()->YieldingFindOrLoadSOCache( steamID );
	if ( pSOCache )
	{
		GCSDK::CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CTFMapContribution::k_nTypeID, true );
		if ( pTypeCache )
		{
			for ( uint32 i = 0, n = pTypeCache->GetCount(); i < n; ++i )
			{
				CTFMapContribution *pMapContribution = (CTFMapContribution*)pTypeCache->GetObject( i );
				bool bUpdateLeaderboard = false;
				// For each map contribution that changed, update the leaderboards.
				FOR_EACH_VEC( vecItems, j )
				{
					CEconItem *pItem = vecItems[j];
					const CEconItemDefinition *pItemDef = GEconManager()->GetItemSchema()->GetItemDefinition( pItem->GetDefinitionIndex() );
					if ( pItemDef )
					{
						const bundleinfo_t *pBundleInfo = pItemDef->GetBundleInfo();
						if ( pBundleInfo )
						{
							FOR_EACH_VEC( pBundleInfo->vecItemDefIDs, k )
							{
								if ( pBundleInfo->vecItemDefIDs[k] == pMapContribution->Obj().def_index() )
								{
									bUpdateLeaderboard = true;
									break;
								}
							}
						}
						else if ( pItem->GetDefinitionIndex() == pMapContribution->Obj().def_index() )
						{
							bUpdateLeaderboard = true;
						}

						if ( bUpdateLeaderboard )
						{
							uint32 unLeaderboardID = GGCTF()->Leaderboard_GetForMapToken( pMapContribution->Obj().def_index() );
							if ( unLeaderboardID != 0 )
							{
								Leaderboard_YieldingSetScore( unLeaderboardID, steamID.ConvertToUint64(), k_ELeaderboardUploadScoreMethodKeepBest, pMapContribution->Obj().contribution_level() );
							}
						}
						break;
					}
				}
			}
		}
	}

	return k_EPurchaseResultOK;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const CEconItemDefinition *CGCTFStoreJobHandler::EndingTrialAccount_GetUpgradeItem() const
{
	static CSchemaItemDefHandle pItemDef_FreeTrialPremiumUpgrade( "Free Trial Premium Upgrade" );
	
	return pItemDef_FreeTrialPremiumUpgrade;
}

//-----------------------------------------------------------------------------
// Purpose: Perform any game specific trial account behavior.
//-----------------------------------------------------------------------------
void CGCTFStoreJobHandler::EndingTrialAccount( CEconSharedObjectCache *pSOCache )
{
	CTFSharedObjectCache* pTFSOCache = (CTFSharedObjectCache*) pSOCache;
	CTFPlayerInfo *pPlayerInfo = pTFSOCache->GetPlayerInfo();
	if ( pPlayerInfo )
	{
		pPlayerInfo->Obj().set_trial_account( false );
		pSOCache->DirtyObjectField( pPlayerInfo, CSOTFPlayerInfo::kTrialAccountFieldNumber );
	}

	// let them know that they got converted
	CProtoBufMsg< CMsgTFFreeTrialConvertedToPremium > msg( k_EMsgGCFreeTrial_ConvertedToPremium );
	GGCGameBase()->BSendGCMsgToClient( pSOCache->GetOwner(), msg );
}

//-----------------------------------------------------------------------------
// Purpose: Perform any game specific trial account behavior.
//-----------------------------------------------------------------------------
uint32 CGCTFStoreJobHandler::GetNumAdditionalConcreteItemsForPurchase( CEconSharedObjectCache *pSOCache, const CUtlVector< ItemInfo_t > &vecItems,
																	   ECurrency eCurrency, uint32 unTotalPrice )
{
	// Let base class have its say - it will account for any per-$20 free items and any upgrade item, if this is a customer's first purchase.
	uint32 nResult = CGCEconStoreJobHandler::GetNumAdditionalConcreteItemsForPurchase( pSOCache, vecItems, eCurrency, unTotalPrice );

	// Check for any map stamps in the item list.
	bool bBuyingAtLeastOneMapStamp = false;
	FOR_EACH_VEC( vecItems, i )
	{
		const CEconItemDefinition *pItemDef = GEconManager()->GetItemSchema()->GetItemDefinition( vecItems[i].m_unDefIndex );
		if ( pItemDef && !Q_strncmp( pItemDef->GetItemClass(), "map_token", ARRAYSIZE( "map_token" ) ) )
		{
			bBuyingAtLeastOneMapStamp = true;
			break;
		}
	}

	// If the user's buying at least one map stamp and doesn't already have a map lover's hat, account for it here
	if ( bBuyingAtLeastOneMapStamp && !HasMapLoverHat( pSOCache ) )
	{
		++nResult;
	}

	return nResult;
}