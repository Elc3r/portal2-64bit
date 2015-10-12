//=============================================================================//
//
// Purpose: Holds the CEconSharedObjectCache object
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "econ/econ_sharedobjectcache.h"

#include <algorithm>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

GCConVar cv_free_trial_training_required( "free_trial_training_required", "0" );
GCConVar cv_free_trial_training_min_minutes( "cv_free_trial_training_min_minutes", "10" );

CEconSharedObjectCache::CEconSharedObjectCache( const CSteamID & steamIDOwner )
	: CGCSharedObjectCache( steamIDOwner )
	, m_bIsVACBanned( false )
	, m_bIsSchoolAccount( false )
	, m_bIsCafeAccount( false )
	, m_bIsLimited( false )
	, m_bIsLockedForTrading( false )
{
}

CEconSharedObjectCache::~CEconSharedObjectCache()
{
}

bool CEconSharedObjectCache::BHasTemporaryTradeBan() const
{
	CEconGameAccount *pGameAccount = GetGameAccount();
	return pGameAccount->Obj().m_rtime32TradeBanExpiration > CRTime::RTime32TimeCur();
}

bool CEconSharedObjectCache::BAllowedToTrade( bool bInitiator, uint32 *out_peTradeDisallowReason ) const
{
	Assert( out_peTradeDisallowReason != NULL );

	if ( m_bIsVACBanned )
	{
		*out_peTradeDisallowReason = bInitiator ? k_EGCMsgInitiateTradeResponse_VAC_Banned_Initiator : k_EGCMsgInitiateTradeResponse_VAC_Banned_Target;
		return false;
	}

	if ( m_bIsSchoolAccount || m_bIsCafeAccount )
	{
		*out_peTradeDisallowReason = k_EGCMsgInitiateTradeResponse_Shared_Account_Initiator;
		return false;
	}

	if ( BHasTemporaryTradeBan() )
	{
		*out_peTradeDisallowReason = bInitiator ? k_EGCMsgInitiateTradeResponse_Trade_Banned_Initiator : k_EGCMsgInitiateTradeResponse_Trade_Banned_Target;
		return false;
	}

	return true;
}

bool CEconSharedObjectCache::BAllowedToInitiateTrade( uint32 *out_peTradeDisallowReason ) const
{
	return BAllowedToTrade( true, out_peTradeDisallowReason );
}

bool CEconSharedObjectCache::BAllowedToRespondToTrade( uint32 *out_peTradeDisallowReason ) const
{
	return BAllowedToTrade( false, out_peTradeDisallowReason );
}

bool CEconSharedObjectCache::BAllowedToGiftItems() const
{
	return m_bIsVACBanned == false && m_bIsSchoolAccount == false && m_bIsCafeAccount == false && GetIsFreeAccount() == false && BHasTemporaryTradeBan() == false;
}

bool CEconSharedObjectCache::BAllowedToCraft() const
{
	return m_bIsVACBanned == false && m_bIsSchoolAccount == false && m_bIsCafeAccount == false;
}

bool CEconSharedObjectCache::BAllowedToShop() const
{
	return m_bIsVACBanned == false && m_bIsSchoolAccount == false && m_bIsCafeAccount == false;
}

bool CEconSharedObjectCache::BAllowedToGainItems_SteamWorkshopContributions() const
{
	return m_bIsVACBanned == false && m_bIsSchoolAccount == false && m_bIsCafeAccount == false;
}

bool CEconSharedObjectCache::BAllowedToGainItems_Achievements() const
{
	return m_bIsVACBanned == false && m_bIsSchoolAccount == false && m_bIsCafeAccount == false;
}

bool CEconSharedObjectCache::BAllowedToGainItems_TimedRewards() const
{
	return m_bIsVACBanned == false && m_bIsSchoolAccount == false && m_bIsCafeAccount == false;
}

bool CEconSharedObjectCache::BAllowedToGainItems_PackageSubscriptions() const
{
	// @note Tom Bui: school and internet cafe accounts have items granted to them that they cannot remove
	return m_bIsVACBanned == false;
}

bool CEconSharedObjectCache::BAllowedToGainItems_AutoGrants() const
{
	return m_bIsVACBanned == false && m_bIsSchoolAccount == false && m_bIsCafeAccount == false;
}

bool CEconSharedObjectCache::BAllowedToGainItems_Gifts() const
{
	return m_bIsVACBanned == false && m_bIsSchoolAccount == false && m_bIsCafeAccount == false && BHasTemporaryTradeBan() == false;
}

bool CEconSharedObjectCache::BAllowedToDeleteItems() const
{
	return m_bIsVACBanned == false && m_bIsSchoolAccount == false && m_bIsCafeAccount == false;
}

bool CEconSharedObjectCache::BAllowedToUseTools() const
{
	return m_bIsVACBanned == false && m_bIsSchoolAccount == false && m_bIsCafeAccount == false;
}

bool CEconSharedObjectCache::BAllowedToPlayOnGameServers( const CEconGameAccountClient *pGameAccountClient ) const
{
	const bool bIsFreeAccount = pGameAccountClient != NULL
							  ? pGameAccountClient->Obj().trial_account()
							  : GetIsFreeAccount();

	// if not a free account, early out
	if ( bIsFreeAccount == false )
		return true;

	// training required and is a limited account?
	if ( cv_free_trial_training_required.GetBool() && m_bIsLimited )
	{
		// unless they've started training at least xxx minutes ago
		CEconGameAccount *pGameAccount = GetGameAccount();
		if ( pGameAccount->Obj().m_rtime32StartedTraining == 0 )
			return false;

		const uint32 kMinTrainingTime = cv_free_trial_training_min_minutes.GetInt();
		RTime32 rtMinTime = CRTime::RTime32DateAdd( pGameAccount->Obj().m_rtime32StartedTraining, kMinTrainingTime, k_ETimeUnitMinute );
		return rtMinTime < CRTime::RTime32TimeCur();
	}

	return true;
}

bool CEconSharedObjectCache::BAllowedToCreateOwnedGameServerAccount() const
{
	return GetIsFreeAccount() == false && m_bIsVACBanned == false && m_bIsSchoolAccount == false && m_bIsCafeAccount == false;
}

bool CEconSharedObjectCache::BAllowedToCoach() const
{
	return GetIsFreeAccount() == false && m_bIsVACBanned == false && m_bIsSchoolAccount == false && m_bIsCafeAccount == false;
}

bool CEconSharedObjectCache::GetIsFreeAccount() const
{
	CEconGameAccountClient *pGameAccountClient = GetGameAccountClient();
	Assert( pGameAccountClient != NULL );

	return pGameAccountClient->Obj().trial_account();
}

// finds an item by ID
CEconItem *CEconSharedObjectCache::FindItem( uint64 ulItemID )
{
	CEconItem indexItem;
	indexItem.SetItemID( ulItemID );
	return (CEconItem *)this->FindSharedObject( indexItem );
}

CEconItem *CEconSharedObjectCache::FirstFirstItemForOriginalID( uint64 ulOriginalID )
{
	CSharedObjectTypeCache *pItemTypeCache = GetTypeCache( CEconItem::k_nTypeID );
	if ( !pItemTypeCache )
		return NULL;

	for ( uint32 i = 0; i < pItemTypeCache->GetCount(); i++ )
	{
		CEconItem *pItem = assert_cast<CEconItem *>( pItemTypeCache->GetObject(i) );
		if ( pItem->GetOriginalID() == ulOriginalID )
			return pItem;
	}

	return NULL;
}

// -------------------------------------------------------------------------
// Purpose: Returns the number of backpack slots allowed for this user
// -------------------------------------------------------------------------
uint32 CEconSharedObjectCache::GetNumBackpackSlots( bool bIsFreeAcount ) const
{
	uint32 unNumBackpackSlots = bIsFreeAcount ? DEFAULT_NUM_BACKPACK_SLOTS_FREE_TRIAL_ACCOUNT : DEFAULT_NUM_BACKPACK_SLOTS;
	const CEconGameAccountClient *pGameAccountClient = GetGameAccountClient();
	if ( pGameAccountClient )
	{
		unNumBackpackSlots += pGameAccountClient->Obj().additional_backpack_slots();
	}
	unNumBackpackSlots = min( unNumBackpackSlots, MAX_NUM_BACKPACK_SLOTS );
	return unNumBackpackSlots;
}

// -------------------------------------------------------------------------
// Purpose: Returns the number of backpack slots allowed for this user
// -------------------------------------------------------------------------
uint32 CEconSharedObjectCache::GetNumBackpackSlots() const
{
	return GetNumBackpackSlots( GetIsFreeAccount() );
}

// -------------------------------------------------------------------------
// Purpose: Returns the number of backpack slots allowed for this user, but assumes they are a premium account.
// This is useful if we are checking for available backpack slots for a user who has a free account, but want
// to know how many slots will be available once they upgrade and get the additional space.
// -------------------------------------------------------------------------
uint32 CEconSharedObjectCache::GetNumBackpackSlotsAsPremiumAccount() const
{
	return GetNumBackpackSlots( false );
}

//----------------------------------------------------------------------------
// Purpose:
//----------------------------------------------------------------------------
int SortItemsComparitor_SortByCustomName ( const CEconItem *pItemA, const CEconItem *pItemB )
{
	const CEconItemDefinition *pItemDefA = GEconManager()->GetItemSchema()->GetItemDefinition( pItemA->GetDefinitionIndex() );
	const CEconItemDefinition *pItemDefB = GEconManager()->GetItemSchema()->GetItemDefinition( pItemB->GetDefinitionIndex() );

	const char *szCompareNameA = pItemA->GetCustomName() ? pItemA->GetCustomName() : pItemDefA->GetItemBaseName();
	const char *szCompareNameB = pItemB->GetCustomName() ? pItemB->GetCustomName() : pItemDefB->GetItemBaseName();

	return Q_stricmp( szCompareNameA, szCompareNameB );
}

//----------------------------------------------------------------------------
// Purpose:
//----------------------------------------------------------------------------
int SortItemsComparitor_SortByDefinitionIndex ( const CEconItem *pItemA, const CEconItem *pItemB )
{
	return pItemA->GetDefinitionIndex() - pItemB->GetDefinitionIndex();
}

//----------------------------------------------------------------------------
// Purpose:
//----------------------------------------------------------------------------
int SortItemsComparitor_SortByTypeName ( const CEconItem *pItemA, const CEconItem *pItemB )
{
	const CEconItemDefinition *pItemDefA = GEconManager()->GetItemSchema()->GetItemDefinition( pItemA->GetDefinitionIndex() );
	const CEconItemDefinition *pItemDefB = GEconManager()->GetItemSchema()->GetItemDefinition( pItemB->GetDefinitionIndex() );
	int nComp = Q_stricmp( pItemDefA->GetItemTypeName(), pItemDefB->GetItemTypeName() );
	if ( nComp != 0 )
		return nComp;

	// If the type matches, then sort by the item name
	return Q_stricmp( pItemDefA->GetItemBaseName(), pItemDefB->GetItemBaseName() );
}

//----------------------------------------------------------------------------
// Purpose:
//----------------------------------------------------------------------------
int SortItemsComparitor_SortByRarity ( const CEconItem *pItemA, const CEconItem *pItemB )
{
	return EconQuality_GetRarityScore( (EEconItemQuality)pItemA->GetQuality() )
		 - EconQuality_GetRarityScore( (EEconItemQuality)pItemB->GetQuality() );
}

//----------------------------------------------------------------------------
// Purpose:
//----------------------------------------------------------------------------
int SortItemsComparitor_SortByLevel ( const CEconItem *pItemA, const CEconItem *pItemB )
{
	return pItemA->GetItemLevel() - pItemB->GetItemLevel();
}

//----------------------------------------------------------------------------
// Purpose:
//----------------------------------------------------------------------------
int SortItemsComparitor_SortByQuantity ( const CEconItem *pItemA, const CEconItem *pItemB )
{
	return pItemA->GetQuantity() - pItemB->GetQuantity();
}

//----------------------------------------------------------------------------
// Purpose:
//----------------------------------------------------------------------------
class SortItemSortOrderer
{
public:
	SortItemSortOrderer ( CUtlVector<CEconItem *>& vecSortedItemsList_, const CUtlVector<comparitorFunc_t>& vecCompareFuncs_ )
		: vecSortedItemsList( vecSortedItemsList_ )
		, vecCompareFuncs( vecCompareFuncs_ )
	{
		//
	}

	bool operator() ( const CEconItem *pItemA, const CEconItem *pItemB ) const
	{
		FOR_EACH_VEC( vecCompareFuncs, i )
		{
			int iCompareResult = (*vecCompareFuncs[i])( pItemA, pItemB );
			if ( iCompareResult != 0 )
				return iCompareResult < 0;
		}

		return false;
	}

	bool Sort ( )
	{
		std::sort( &vecSortedItemsList[0],
				   &vecSortedItemsList[ vecSortedItemsList.Count() ],
				   *this );

		return true;
	}

private:
	CUtlVector<CEconItem *>& vecSortedItemsList;
	const CUtlVector<comparitorFunc_t>& vecCompareFuncs;
};

bool CEconSharedObjectCache::SortItems( CUtlVector<CEconItem *>& vecSortedItemsList, int iSortType )
{
	// Short-circuit if passed in our sentinel value.
	if ( iSortType == kGCItemSort_NoSort )
		return true;

	CUtlVector<comparitorFunc_t> vecComparitors;

	// Punt to subclasses to generate the order of comparisons we'll run to order
	// our items.
	GenerateSortItemComparators( iSortType, &vecComparitors );
	if ( vecComparitors.Count() == 0 )
		return false;

	SortItemSortOrderer sorter( vecSortedItemsList, vecComparitors );
	return sorter.Sort();
}

//----------------------------------------------------------------------------
// Purpose:
//----------------------------------------------------------------------------
void CEconSharedObjectCache::GenerateSortItemComparators( int iSortType, CUtlVector<comparitorFunc_t> *out_pVecComparitors ) const
{
	if ( iSortType == kGCItemSort_SortByName )
	{
		AddSortItemCommonComparators( out_pVecComparitors );
	}
	else if ( iSortType == kGCItemSort_SortByDefIndex )
	{
		out_pVecComparitors->AddToTail( &SortItemsComparitor_SortByDefinitionIndex );
		AddSortItemCommonComparators( out_pVecComparitors );
	}
	else if ( iSortType == kGCItemSort_SortByRarity )
	{
		out_pVecComparitors->AddToTail( &SortItemsComparitor_SortByRarity );
		AddSortItemCommonComparators( out_pVecComparitors );
	}
	else if ( iSortType == kGCItemSort_SortByType )
	{
		out_pVecComparitors->AddToTail( &SortItemsComparitor_SortByTypeName );
		AddSortItemCommonComparators( out_pVecComparitors );
	}
}

//----------------------------------------------------------------------------
// Purpose:
//----------------------------------------------------------------------------
bool CEconSharedObjectCache::OrderItemsInBackpack( const CUtlVector<CEconItem *>& vecSortedItemsList )
{
	return false;
}

//----------------------------------------------------------------------------
// Purpose:
//----------------------------------------------------------------------------
void CEconSharedObjectCache::AddSortItemCommonComparators( CUtlVector<comparitorFunc_t> *out_pVecComparitors ) const
{
	out_pVecComparitors->AddToTail( &SortItemsComparitor_SortByCustomName );
	out_pVecComparitors->AddToTail( &SortItemsComparitor_SortByRarity );
	out_pVecComparitors->AddToTail( &SortItemsComparitor_SortByLevel );
	out_pVecComparitors->AddToTail( &SortItemsComparitor_SortByQuantity );
}
