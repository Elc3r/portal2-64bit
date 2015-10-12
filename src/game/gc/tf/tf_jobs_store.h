//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef TF_JOBS_STORE_H
#define TF_JOBS_STORE_H
#ifdef _WIN32
#pragma once
#endif

#include "gcsdk/accountdetails.h"
#include "gcsdk/sharedobjecttransaction.h"
#include "econ_contribution.h"
#include "econ/econ_sharedobjectcache.h"
#include "econ/econ_jobs_store.h"


//-----------------------------------------------------------------------------
// Allows game specific override of store transactions.
// Internal object owned by the GC, so it is a SINGLETON.
//-----------------------------------------------------------------------------
class CGCTFStoreJobHandler : public CGCEconStoreJobHandler
{
public:
	typedef CGCEconStoreJobHandler Base;

	CGCTFStoreJobHandler( ) {}

	virtual EHandleSpecialItemResult HandleSpecialItem( GCSDK::CSharedObjectTransaction &transaction, 
														CGCSharedObjectCache *pSOCache,
														CUtlVector< CEconItem * > &vecItems,
														CEconItem *pItem, 
														const CEconItemDefinition* pItemDef,
														uint32 unData,
														bool bBundledItem );

	virtual EPurchaseResult YieldingOnCompleteTransaction( CSchTFTransaction & schTransaction, CUtlVector< CEconItem * > & vecItems );

	virtual const CEconItemDefinition *EndingTrialAccount_GetUpgradeItem() const;
	virtual void EndingTrialAccount( CEconSharedObjectCache *pSOCache );

	virtual uint32 GetNumAdditionalConcreteItemsForPurchase( CEconSharedObjectCache *pSOCache, const CUtlVector< ItemInfo_t > &vecItems,
														     ECurrency eCurrency, uint32 unTotalPrice );

private:
	bool HasMapLoverHat( CGCSharedObjectCache *pSOCache );
	bool HandleMapToken( GCSDK::CSharedObjectTransaction &transaction, CGCSharedObjectCache *pSOCache, 
		uint16 unMapTokenDefIndex, CUtlVector< CEconItem * > &vecItems, uint32 unData );
};


#endif // TF_JOBS_STORE_H