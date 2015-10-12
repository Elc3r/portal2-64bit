//=============================================================================//
//
// Purpose: Holds the CTFSharedObjectCache object
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "tf_sharedobjectcache.h"
#include "tf_shareddefs.h"
#include "tf_item_schema.h"

#include "gcsdk/generated_proto/gcsdk_gcmessages.pb.h"

using namespace GCSDK;

#ifdef GC_DLL
IMPLEMENT_CLASS_MEMPOOL( CTFSharedObjectCache, 10 * 1000, CUtlMemoryPool::GROW_SLOW );
IMPLEMENT_CLASS_MEMPOOL( CTFSharedObjectTypeCache, 100 * 1000, CUtlMemoryPool::GROW_SLOW );
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


CTFSharedObjectCache::CTFSharedObjectCache( const CSteamID & steamIDOwner )
	: CEconSharedObjectCache( steamIDOwner )
{
}

CTFSharedObjectCache::~CTFSharedObjectCache()
{
}

int FirstClassThatCanUseItem ( const CEconItem *pItem )
{
	// Find the first class that can use this item
	CTFItemDefinition *pItemDef = GEconManager()->GetItemSchema()->GetTFItemDefinition( pItem->GetDefinitionIndex() );
	for ( int iClass = TF_FIRST_NORMAL_CLASS; iClass <= TF_LAST_NORMAL_CLASS; iClass++ )
	{
		if ( pItemDef->CanBeUsedByClass( iClass ) )
		{
			return iClass;
		}
	}

	return TF_CLASS_UNDEFINED;
}

int FindItemCompareClassId ( const CEconItem *pItem )
{
	CTFItemDefinition *pItemDef = GEconManager()->GetItemSchema()->GetTFItemDefinition( pItem->GetDefinitionIndex() );

	// We break items down into two big categories: things useable by everyone and things useable by a subset
	// of classes. "Everyone" items return themselves as TF_CLASS_UNDEFINED, which is a nonsensical value
	// but moves them to the front of the list for sorting. All other items find the first class that can use
	// them and return that class ID.
	//
	// This means that items useable by, say, two classes, but not all, will show up in the section for the
	// first class.
	int iFirstClassIndex = TF_CLASS_UNDEFINED - 1;
	bool bUseableByAllClasses = true;

	for ( int iClass = TF_LAST_NORMAL_CLASS - 1; iClass >= TF_FIRST_NORMAL_CLASS; iClass-- )
	{
		if ( pItemDef->CanBeUsedByClass( iClass ) )
		{
			// We iterate in backwards order so this will always be the lowest class ID.
			iFirstClassIndex = iClass;
		}
		else
		{
			bUseableByAllClasses = false;
		}
	}

	if ( bUseableByAllClasses )
		return TF_CLASS_UNDEFINED;

	// This will either be the lowest class index that we could find that uses the item, or TF_CLASS_UNDEFINED - 1,
	// which is a dummy value that will force the item to be sorted to the front of the list.
	return iFirstClassIndex;
}

int SortItemsComparitor_SortByClass ( const CEconItem *pItemA, const CEconItem *pItemB )
{
	return FindItemCompareClassId( pItemA ) - FindItemCompareClassId( pItemB );
}

int FindItemCompareEquipSlot ( const CEconItem *pItem )
{
	const CTFItemDefinition *pItemDef = pItem->GetItemDefinition();

	for ( int iClass = TF_FIRST_NORMAL_CLASS; iClass <= TF_LAST_NORMAL_CLASS; iClass++ )
	{
		if ( pItemDef->CanBeUsedByClass( iClass ) )
		{
			return pItemDef->GetLoadoutSlot( iClass );
		}
	}

	return pItemDef->GetDefaultLoadoutSlot();
}

int SortItemsComparitor_SortBySlot ( const CEconItem *pItemA, const CEconItem *pItemB )
{
	return FindItemCompareEquipSlot( pItemA ) - FindItemCompareEquipSlot( pItemB );
}

int SortItemsComparitor_SortByCrateSeries ( const CEconItem *pItemA, const CEconItem *pItemB )
{
	static CSchemaAttributeDefHandle pAttrDef_SupplyCrateSeries( "set supply crate series" );

	uint32 unCrateSeriesA = 0,
		   unCrateSeriesB = 0;

	pItemA->FindAttribute( pAttrDef_SupplyCrateSeries, &unCrateSeriesA );
	pItemB->FindAttribute( pAttrDef_SupplyCrateSeries, &unCrateSeriesB );

	return (int)unCrateSeriesA - (int)unCrateSeriesB;
}

int SortItemsComparitor_SortByKillEaterScore ( const CEconItem *pItemA, const CEconItem *pItemB )
{
	static CSchemaAttributeDefHandle pAttrDef_KillEaterScore( "kill eater" );

	uint32 unKillEaterScoreA = 0,
		   unKillEaterScoreB = 0;

	pItemA->FindAttribute( pAttrDef_KillEaterScore, &unKillEaterScoreA );
	pItemB->FindAttribute( pAttrDef_KillEaterScore, &unKillEaterScoreB );

	return (int)unKillEaterScoreA - (int)unKillEaterScoreB;
}

void CTFSharedObjectCache::GenerateSortItemComparators( int iSortType, CUtlVector<comparitorFunc_t> *out_pVecComparitors ) const
{
	if ( iSortType == kTFGCItemSort_SortByClass )
	{
		out_pVecComparitors->AddToTail( &SortItemsComparitor_SortByClass );
		out_pVecComparitors->AddToTail( &SortItemsComparitor_SortBySlot );
		AddSortItemCommonComparators( out_pVecComparitors );
	}
	else if ( iSortType == kTFGCItemSort_SortBySlot )
	{
		out_pVecComparitors->AddToTail( &SortItemsComparitor_SortBySlot );
		out_pVecComparitors->AddToTail( &SortItemsComparitor_SortByClass );
		AddSortItemCommonComparators( out_pVecComparitors );
	}
	else
	{
		CEconSharedObjectCache::GenerateSortItemComparators( iSortType, out_pVecComparitors );
	}
}

void CTFSharedObjectCache::AddSortItemCommonComparators( CUtlVector<comparitorFunc_t> *out_pVecComparitors ) const
{
	CEconSharedObjectCache::AddSortItemCommonComparators( out_pVecComparitors );

	out_pVecComparitors->AddToTail( &SortItemsComparitor_SortByCrateSeries );
	out_pVecComparitors->AddToTail( &SortItemsComparitor_SortByKillEaterScore );
}

bool CTFSharedObjectCache::OrderItemsInBackpack( const CUtlVector<CEconItem *>& vecSortedItemsList )
{
	bool bAnyPositionsUpdated = false;

	FOR_EACH_VEC( vecSortedItemsList, i )
	{
		CEconItem *pItem = vecSortedItemsList[i];

		uint32 iBackendPositionOld = pItem->GetInventoryToken();;
		uint32 iBackendPosition = iBackendPositionOld;
		uint32 unNewInventoryPos = i + 1;

		SetBackpackPosition( &iBackendPosition, unNewInventoryPos );

		// mark as new format too
		iBackendPosition |= kBackendPosition_NewFormat;

		// did it change?
		if ( iBackendPosition != iBackendPositionOld )
		{
			bAnyPositionsUpdated = true;
			pItem->SetInventoryToken( iBackendPosition );
			DirtyObjectField( pItem, CSOEconItem::kInventoryFieldNumber );
		}
	}

	return bAnyPositionsUpdated;
}

//---------------------------------------------------------------------------------
// Purpose: TF specific logic to only send down equipped items to other users and the game server
//---------------------------------------------------------------------------------
class CTFSubscriberMessageFilter : public GCSDK::CISubscriberMessageFilter
{
public:
	CTFSubscriberMessageFilter()
	{

	}

	// at the top level, we will send any item to subscribers
	virtual bool BShouldSendAnyObjectsInCache( CGCSharedObjectTypeCache *pTypeCache, uint32 unFlags ) const 
	{
		return ( pTypeCache->GetTypeID() == k_EEconTypeItem	|| ( CSharedObject::GetTypeFlags( pTypeCache->GetTypeID() ) & unFlags ) != 0 );
	}

	// at the per item level, we only send equipped items
	virtual bool BShouldSendObject( CSharedObject *pSharedObject, uint32 unFlags ) const
	{
		// default for any shared object that is not an item
		if ( pSharedObject->GetTypeID() != k_EEconTypeItem )
		{
			return ( ( CSharedObject::GetTypeFlags( pSharedObject->GetTypeID() ) & unFlags ) != 0 );
		}

		CEconItem* pItem = (CEconItem*)pSharedObject;

		// always send to owner or trading partner
		if ( ( unFlags & ( k_ESOFlag_SendToOwningUser | k_TF_SOFlag_ItemsForTrading ) ) != 0 )
			return true;

		// if it is asking for equipped items only, check to see if the item is equipped
		if ( ( unFlags & k_TF_SOFlag_EquippedItems ) != 0 )
			return pItem->IsEquipped();

		// otherwise, do not send this item!
		return false;
	}
};

const GCSDK::CISubscriberMessageFilter &CTFSharedObjectCache::GetSubscriberMessageFilter()
{
	static CTFSubscriberMessageFilter sFilter;
	return sFilter;
}

void CTFSharedObjectCache::SetTradingPartner( const CSteamID &steamID )
{
//	MEM_ALLOC_CREDIT_( "CTFSharedObjectCache::SetTradingPartner" );
	CSteamID steamIDPreviousTradingPartner = m_steamIDTradingPartner;

	m_steamIDTradingPartner = steamID;

	// re-send subscription message now that they are no longer a trading partner
	// this will remove all items and only send equipped items
	if ( steamIDPreviousTradingPartner.IsValid() )
	{
		RemoveSubscriber( steamIDPreviousTradingPartner );
		if ( BIsSubscribed( steamIDPreviousTradingPartner ) )
		{
			SendSubscriberMessage( steamIDPreviousTradingPartner );
		}
	}

	// if the new trading partner was subscribed previously, we want to send them
	// a new subscription message that contains all the items
	if ( steamID.IsValid() )
	{
		bool bWasSubscribed = BIsSubscribed( steamID );
		AddSubscriber( steamID );
		if ( bWasSubscribed )
		{
			SendSubscriberMessage( steamID );
		}
	}
}

uint32 CTFSharedObjectCache::CalcSendFlags( const CSteamID &steamID ) const
{
	uint32 unFlags = CEconSharedObjectCache::CalcSendFlags( steamID );
	if ( steamID == GetOwner() )
	{
		// do nothing extra
	}
	else if ( steamID.BIndividualAccount() )
	{
		if ( steamID == m_steamIDTradingPartner )
		{
			unFlags |= k_TF_SOFlag_ItemsForTrading;
		}
		unFlags |= k_TF_SOFlag_EquippedItems;
	}
	else if ( steamID.BGameServerAccount() )
	{
		unFlags |= k_TF_SOFlag_EquippedItems;
	}
	return unFlags;
}

CSharedObjectTypeCache *CTFSharedObjectCache::CreateTypeCache( int nClassID ) const 
{ 
	return new CTFSharedObjectTypeCache( nClassID, m_context ); 
}
