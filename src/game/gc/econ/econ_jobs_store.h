//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef ECON_JOBS_STORE_H
#define ECON_JOBS_STORE_H
#ifdef _WIN32
#pragma once
#endif

#include "gcsdk/gcsdk.h"
#include "gcsdk/gclogger.h"
#include "gcsdk/http.h"
#include "gcsdk/sqlaccess/sqlaccess.h"
#include "gcsdk/sharedobjecttransaction.h"
#include "econ_jobs.h"
#include "econ_item_system.h"

class CGCEconStoreJobHandler;

//-----------------------------------------------------------------------------
// Purpose: Status values that are returned from the settlement report
//-----------------------------------------------------------------------------
enum EPurchaseReportStatus
{ 
	k_EPurchaseReportStatusUnknown = -1,
	k_EPurchaseReportStatusPending,
	k_EPurchaseReportStatusSucceeded,
	k_EPurchaseReportStatusFailed,
	k_EPurchaseReportStatusRefunded,
	k_EPurchaseReportStatusChargeback,
	k_EPurchaseReportStatusInDispute
};


//-----------------------------------------------------------------------------
// Purpose: Base class for microtransaction jobs.
//-----------------------------------------------------------------------------
class CGCEconStoreJob : public CGCGameBaseJob
{
public:
	CGCEconStoreJob( CGCGameBase *pGCGameBase );
	~CGCEconStoreJob();

	CGCEconStoreJobHandler* JobHandler( void ) { return m_JobHandler; }


private:
	CGCEconStoreJobHandler* m_JobHandler;
};


//-----------------------------------------------------------------------------
// Allows game specific override of store transactions.
// Internal object owned by CGCEconStoreJob
//-----------------------------------------------------------------------------
class CGCEconStoreJobHandler
{
protected:
	enum EHandleSpecialItemResult
	{
		kHandleSpecialResult_Error		= 0,		// something went wrong! cancel the whole transaction
		kHandleSpecialResult_Handled,				// this was a special item and we did whatever logic was appropriate -- *do not create normal items, etc.*
		kHandleSpecialResult_NotSpecial,			// there was nothing special about this item, so do normal work instead
	};

public:
	struct OrderToProcess_t
	{
		uint64 m_ulTxnID ;
		uint64 m_ulSteamTxnID ;
		CSteamID m_steamID;
		RTime32 m_unTime;
		EPurchaseReportStatus m_eStatus;
		ECurrency m_eCurrency;
	};

	CGCEconStoreJobHandler( )  {}
	virtual ~CGCEconStoreJobHandler() {}

	bool BYieldingProcessTransaction( uint64 ulTxnID );
	bool BYieldingInsertOrReadTransaction( CSchTFTransaction & schTransaction, KeyValues *pkvOrder, EPurchaseState eStatusToInsert );

	virtual EPurchaseResult YieldingOnCompleteTransaction( CSchTFTransaction & schTransaction, CUtlVector< CEconItem * > & vecItems ) { return k_EPurchaseResultOK; }

	virtual EHandleSpecialItemResult HandleSpecialItem( GCSDK::CSharedObjectTransaction &transaction, 
														CGCSharedObjectCache *pSOCache,
														CUtlVector< CEconItem * > &vecItems,
														CEconItem *pItem, 
														const CEconItemDefinition* pItemDef,
														uint32 unData,
														bool bBundledItem )
	{
		return kHandleSpecialResult_NotSpecial;
	}

	// returns the item definition for the upgrade from trial account item
	virtual const CEconItemDefinition *EndingTrialAccount_GetUpgradeItem() const { return NULL; }

	virtual void EndingTrialAccount( CEconSharedObjectCache *pSOCache ) {} // This player's trial account is ending.

	CEconGameAccount *GetEconGameAccount( CGCSharedObjectCache *pSOCache );
	bool IsItemInTransaction( CEconItem *pItem, CUtlVector< CEconItem * > & vecItems ) const;

	EPurchaseResult SendMicrotransactionRequest( GCSDK::CSteamAPIRequest &request, KeyValues *pKVResponse );
	EPurchaseResult YieldingCompleteTransaction( CSchTFTransaction & schTransaction, CUtlVector< CEconItem * > & vecItems );

	CEconItem *CreatePurchasedItem( const CSteamID &SteamID, CEconGameAccount *pGameAccount, uint16 usDefIndex, eEconItemOrigin eOrigin = kEconItemOrigin_Purchased );
	void SetupPromotionalItem( GCSDK::CSQLAccess &sqlAccess, CEconGameAccount *pGameAccount, CEconItem *pPromotionalItem );

	// Items like bundles need special processing.
	bool HandleSpecialItem( GCSDK::CSharedObjectTransaction &transaction, CGCSharedObjectCache *pSOCache, 
		CUtlVector< CEconItem * > &vecItems, CEconItem *pItem, CEconItemDefinition* pItemDef, uint32 unData, 
		eEconItemOrigin eOrigin );
	void AttachBundleAttributes( CEconItem *pNewItem, CEconItemDefinition* pBundleDef );

	void HandlePreviewItemPurchase( CEconItem* pNewItem, CEconSharedObjectCache *pSOCache, GCSDK::CSharedObjectTransaction &transaction, CSteamID& steamID );

	bool BYieldingFinishProcessing( const OrderToProcess_t & order, CSchTFTransaction & schTransaction );

	bool BYieldingProcessSucceededOrder( const OrderToProcess_t & order, CSchTFTransaction & schTransaction );
	bool BYieldingProcessFailedOrder( const OrderToProcess_t & order, CSchTFTransaction & schTransaction );
	bool BYieldingProcessRefundedOrder( const OrderToProcess_t & order, CSchTFTransaction & schTransaction );
	bool BYieldingProcessChargebackOrder( const OrderToProcess_t & order, CSchTFTransaction & schTransaction );
	bool BYieldingProcessDisputedOrder( const OrderToProcess_t & order, CSchTFTransaction & schTransaction );

	bool BYieldingCompleteTransaction( CSchTFTransaction & schTransaction );
	bool BYieldingFailTransaction( CSchTFTransaction & schTransaction );

	bool BYieldingFindAllTransactionItems( CUtlVector<uint64> & vecItemIDs, CSchTFTransaction & schTransaction );
	bool BYieldingAttemptRemovePurchase( CSchTFTransaction & schTransaction, EPurchaseState ePurchaseState );

	struct ItemInfo_t
	{
		ItemInfo_t()
		:	m_unDefIndex( (item_definition_index_t)INVALID_ITEM_INDEX ),
			m_unPrice( 0 ),
			m_unQuantity( 0 )
		{
		}

		item_definition_index_t		m_unDefIndex;
		item_price_t				m_unPrice;
		item_transaction_quantity_t	m_unQuantity;
	};

	struct InitItemTransactionResult_t
	{
		InitItemTransactionResult_t()
		:	m_ePurchaseResult( k_EPurchaseResultFail ),
			m_pUserMsgToken( NULL ),
			m_ulTxnID( 0L )
		{
		}

		EPurchaseResult				m_ePurchaseResult;
		CFmtStr						m_fmtError;
		const char					*m_pUserMsgToken;	// Localization token for user-facing message

		// NOTE: Only one of these two data members will be valid depending on where
		// YieldingInitItemTransaction() is called from.
		uint64						m_ulTxnID;
		CFmtStr						m_fmtURL;
	};

	bool ShouldApplyDiscountToItem( const econ_store_entry_t *pStoreEntry, CEconSharedObjectCache *pEconSOCache );
	item_price_t ApplyDiscountsToItem( item_price_t unBasePrice, const econ_store_entry_t *pStoreEntry, CEconSharedObjectCache *pEconSOCache );
	uint32 GetLineItemsTotalPrice( const CUtlVector<CSchTxnLineItem> &vecLineItems ) const;

	virtual uint32 GetNumAdditionalConcreteItemsForPurchase( CEconSharedObjectCache *pSOCache, const CUtlVector< ItemInfo_t > &vecItems,
														     ECurrency eCurrency, uint32 unTotalPrice );

	// NOTE: This does not check for overflows - you should check before calling!
	void YieldingInitItemTransaction( bool bIsWeb, const CUtlVector< ItemInfo_t > &vecItems, const CSteamID &SteamID,
									  ECurrency eCurrency, ELanguage eLanguage, CEconSharedObjectCache *pEconSOCache,
									  const CEconItemDefinition *pUpgradeItem, const char *pIPAddress, const char *pReferrerURL,
									  InitItemTransactionResult_t &Result );

	struct FinalizeItemTransactionResult_t
	{
		FinalizeItemTransactionResult_t()
		:	m_ePurchaseResult( k_EPurchaseResultFail ),
			m_pUserMsgToken( NULL )
		{
		}

		EPurchaseResult			m_ePurchaseResult;
		CFmtStr					m_fmtError;
		const char				*m_pUserMsgToken;	// Localization token for user-facing message

		struct ItemInfo_t
		{
			uint64				m_ulItemID;
			AccountID_t			m_unOwnerID;
		};

		CUtlVector< ItemInfo_t >				m_vecItems;
	};

	void BYieldingFinalizeItemTransaction( bool bIsWeb, const CSteamID &SteamID, uint64 ulTxnID, FinalizeItemTransactionResult_t &Result );
private:

	uint32 GetNumSpendForFreeItems( const CEconStorePriceSheet *pPriceSheet, ECurrency eCurrency, uint32 unTotalPrice ) const;
};


#endif // ECON_JOBS_STORE_H