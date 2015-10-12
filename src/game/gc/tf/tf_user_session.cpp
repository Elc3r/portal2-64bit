//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CTFUserSession object
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "gcsdk/accountdetails.h"
#include "tf_item_schema.h"
#include "tf_shareddefs.h"


using namespace GCSDK;

// @note This is the item ID in items_master.txt
const uint16 kGoldenWrenchItemID = 169;
const uint16 kSaxxyItemId		 = 423;


IMPLEMENT_CLASS_MEMPOOL( CTFUserSession, 1000, CUtlMemoryPool::GROW_SLOW );

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


CTFUserSession::CTFUserSession( const CSteamID & steamID, GCSDK::CGCSharedObjectCache *pCache ) 
  : CEconUserSession( steamID, pCache )
  , m_bCanLikeCoach( true )
  , m_rtLastQuickplay( 0 )

{
}

CTFUserSession::~CTFUserSession()
{
}

// -------------------------------------------------------------------------
// Purpose: 
// -------------------------------------------------------------------------
bool CTFUserSession::BSetServer( const CSteamID &steamIDGS )
{
	if ( m_coachGameSessionSteamID != steamIDGS )
	{
		ClearCoachingData();
	}
	return CEconUserSession::BSetServer( steamIDGS );
}

// -------------------------------------------------------------------------
// Purpose: 
// -------------------------------------------------------------------------
bool CTFUserSession::BLeaveServer()
{
	// coach may have been playing somewhere, DO NOT clean up the coaching data
	if ( m_studentSteamID.IsValid() && GetSteamIDGS() == m_coachGameSessionSteamID )
	{
		ClearCoachingData();
	}
	return CEconUserSession::BLeaveServer();
}

// -------------------------------------------------------------------------
// Purpose: Clear all coaching data
// -------------------------------------------------------------------------
void CTFUserSession::ClearCoachingData()
{
	m_bCanLikeCoach = true;
	m_coachSteamID = CSteamID();
	m_studentSteamID = CSteamID();
	m_coachGameSessionSteamID = CSteamID();
}


// -------------------------------------------------------------------------
// Purpose: Performs extra cleanup/notification when certain items are deleted
// -------------------------------------------------------------------------
void CTFUserSession::YieldingCheckItemDeletion( CEconItem &item )
{
	// Golden wrench?
	if ( item.GetDefinitionIndex() == kGoldenWrenchItemID )
	{
		static const CEconItemAttributeDefinition *pAttrDef = GEconManager()->GetItemSchema()->GetAttributeDefinitionByName( "Wrench index" );
		if( !pAttrDef )
			return;

		// only notify if this golden wrench has a valid attribute
		const CUtlVector< CEconItem::attribute_t > &vecAttributes = item.CustomAttributes();
		FOR_EACH_VEC( vecAttributes, nAttr )
		{
			if ( vecAttributes[nAttr].m_unDefinitionIndex == pAttrDef->GetDefinitionIndex() )
			{
				uint32 unWrenchNumber = vecAttributes[nAttr].m_value.asUint32;

				CAccountDetails *pAccountDetails = GGCBase()->YieldingGetAccountDetails( GetSteamID() );

				// Let everyone know!
				GCSDK::CProtoBufMsg<CMsgTFGoldenWrenchBroadcast> *pMessage = new GCSDK::CProtoBufMsg<CMsgTFGoldenWrenchBroadcast>( k_EMsgGCGoldenWrenchBroadcast );
				pMessage->Body().set_wrench_number( unWrenchNumber );
				pMessage->Body().set_deleted( true );
				if ( pAccountDetails )
				{
					pMessage->Body().set_user_name( pAccountDetails->GetPersonaName() );
				}
				GGCGameBase()->BroadcastMsgToAllUserClients( pMessage );
				return;
			}
		}
	}

	// Saxxy?
	else if ( item.GetDefinitionIndex() == kSaxxyItemId )
	{
		static CSchemaFieldHandle<CEconItemAttributeDefinition> pAttr_SaxxyAwardCategory( "saxxy award category" );

		uint32 unCategoryIndex = 0;
		if ( pAttr_SaxxyAwardCategory && item.HasCustomIntAttribute( pAttr_SaxxyAwardCategory->GetDefinitionIndex(), &unCategoryIndex ) )
		{
			CAccountDetails *pAccountDetails = GGCBase()->YieldingGetAccountDetails( GetSteamID() );

			// Let everyone know!
			GCSDK::CProtoBufMsg<CMsgTFSaxxyBroadcast> *pMessage = new GCSDK::CProtoBufMsg<CMsgTFSaxxyBroadcast>( k_EMsgGCSaxxyBroadcast );
			pMessage->Body().set_category_number( unCategoryIndex );
			if ( pAccountDetails )
			{
				pMessage->Body().set_user_name( pAccountDetails->GetPersonaName() );
			}
			GGCGameBase()->BroadcastMsgToAllUserClients( pMessage );
			return;
		}
	}
}


// -------------------------------------------------------------------------
// Purpose: 
// -------------------------------------------------------------------------
void CTFUserSession::YieldingModifyCraftedItemResult( CSQLAccess *pSQLAccess, CEconItem *pItem )
{
	static CSchemaAttributeDefHandle pMakersMarkAccountIdAttrib( "makers mark id" ),
									 pUniqueCraftIndexAttrib( "unique craft index" );

	CEconItemDefinition *pItemDef = GetItemSchema()->GetItemDefinition( pItem->GetDefinitionIndex() );

	if ( !pItemDef )
	{
		EmitError( SPEW_GC, "Attempt to modify crafted item with missing item definition!" );
		return;
	}

	if ( !pSQLAccess || !pSQLAccess->BInTransaction() )
	{
		EmitError( SPEW_GC, "Cannot modify crafted results for item id %u -- missing SQL/transaction.", pItemDef->GetDefinitionIndex() );
		return;
	}

	uint16 unItemDefIndex = pItem->GetDefinitionIndex();

	// add crafting-based attributes to these items
	if ( pMakersMarkAccountIdAttrib &&
		 pItemDef->GetCapabilities() & ITEM_CAP_CAN_CRAFT_MARK )
	{
		uint32 unSteamAccountID = GetSteamID().GetAccountID();
		pItem->AddOrSetCustomIntAttribute( pMakersMarkAccountIdAttrib->GetDefinitionIndex(), unSteamAccountID );
	}

	// how many of this item have been crafted SINCE THE DAWN OF THE UNIVERSE!!
	uint32 unCraftIndex = GGCTF()->GetItemCraftCount( unItemDefIndex ) + 1;
	GGCTF()->SetItemCraftCount( unItemDefIndex, unCraftIndex );

	// ...update the DB.
	if ( unCraftIndex == 1 )
	{
		CSchCraftCount schCraftCount;
		schCraftCount.m_unDefIndex = unItemDefIndex;
		schCraftCount.m_unCraftCounter = unCraftIndex;

		pSQLAccess->BYieldingInsertRecord( &schCraftCount );
	}
	else
	{
		// We have to manually update the craft count here because we want to guarantee that
		// the stored craft count never goes down, which could happen depending on when jobs
		// yield to each other.
		pSQLAccess->AddBindParam( unCraftIndex );
		pSQLAccess->AddBindParam( unItemDefIndex );
		pSQLAccess->AddBindParam( unCraftIndex );

		uint32 unRowsAffected = 0;
		DbgVerify( pSQLAccess->BYieldingExecute( "Update Craft Count", "UPDATE CraftCount SET CraftCounter = ? WHERE DefIndex = ? AND CraftCounter < ?", &unRowsAffected ) );
	}

	// ...but only generate the attribute data if the item is tagged to want it.
	if ( pUniqueCraftIndexAttrib &&
		 pItemDef->GetCapabilities() & ITEM_CAP_CAN_CRAFT_COUNT )
	{
		pItem->AddOrSetCustomIntAttribute( pUniqueCraftIndexAttrib->GetDefinitionIndex(), unCraftIndex );
	}
}


// -------------------------------------------------------------------------
// Purpose:
// -------------------------------------------------------------------------
bool CTFUserSession::YieldingProcessCraftParamsForResult( CItemSelectionCriteria *pItemSelectionCriteria, /*const*/ KeyValues& kvCraftParams )
{
	if ( !CEconUserSession::YieldingProcessCraftParamsForResult( pItemSelectionCriteria, kvCraftParams ) )
		return false;

	const int iForcedClass = kvCraftParams.GetInt( "forced_class", -1 );
	if ( GetItemSchema()->GetClassUsabilityStrings().IsValidIndex( iForcedClass ) )
	{
		// We've got an enforced class. Add it to the criteria
		pItemSelectionCriteria->BAddCondition( "used_by_classes", k_EOperator_Subkey_Contains, GEconManager()->GetItemSchema()->GetClassUsabilityStrings()[iForcedClass], true );
		// and make sure we don't have "all_class"
		pItemSelectionCriteria->BAddCondition( "used_by_classes", k_EOperator_Subkey_Not_Contains, "all_class", true );
	}

	const int iForcedSlot = kvCraftParams.GetInt( "forced_slot", LOADOUT_POSITION_INVALID );
	if ( iForcedSlot != LOADOUT_POSITION_INVALID && iForcedSlot >= 0 && iForcedSlot < LOADOUT_POSITION_COUNT )
	{
		// We've got an enforced slot. Add it to the criteria
		pItemSelectionCriteria->BAddCondition( "item_slot", k_EOperator_String_EQ, GEconManager()->GetItemSchema()->GetLoadoutStrings()[iForcedSlot], true );
	}

	const int iForcedSetIndex = kvCraftParams.GetInt( "forced_set_index", -1 );
	if ( iForcedSetIndex >= 0 )
	{
		// We've got an enforced set index. Add it to the criteria.
		const CEconItemSetDefinition *pItemSet = GetItemSchema()->GetItemSetByIndex( iForcedSetIndex );
		if ( !pItemSet )
			return false;

		pItemSelectionCriteria->BAddCondition( "item_set", k_EOperator_String_EQ, pItemSet->m_pszName, true );
	}

	return true;
}


// -------------------------------------------------------------------------
// Purpose: kick players if they are playing on a game server when they are not allowed except on listen servers
// -------------------------------------------------------------------------
void CTFUserSession::CheckPlayOnGameServerEligibility()
{
	Base::CheckPlayOnGameServerEligibility();

	bool bAllowedToPlayOnGameServers = GetEconSOCache()->BAllowedToPlayOnGameServers();
	if ( GetSteamIDGS().BGameServerAccount() && bAllowedToPlayOnGameServers == false )
	{
		CGCGSSession *pGSSession = GGCGameBase()->FindGSSession( GetSteamIDGS() );
		if ( pGSSession && pGSSession->GetUserCount() > 1 )
		{
			GCSDK::CProtoBufMsg<CMsgTFKickPlayer> msg( k_EMsgGCKickPlayer );
			msg.Body().set_account_id_player( GetSteamID().GetAccountID() );
			msg.Body().set_kick_reason( kGCKickPlayer_FreeTrialAccountNotEligible );
			// tell the client first
			GGCGameBase()->BSendGCMsgToClient( GetSteamID(), msg );
			// as a "fallback" tell the game server, in case the client is hacked to ignore the message
			GGCGameBase()->BSendGCMsgToClient( GetSteamIDGS(), msg );
		}
	}
}

// -------------------------------------------------------------------------
// Purpose:
// -------------------------------------------------------------------------
void CTFUserSession::OnEquippedStateChange( CEconItem *pItem, bool bIsNowEquipped )
{
	Assert( pItem );
	
	// notify everyone who cares *only* about equip status
	const CSteamID &steamID = GetSteamID();
	const CUtlVector< CSteamID > & subscribers = GetSOCache()->GetSubscribers();
	FOR_EACH_VEC( subscribers, nSub )
	{
		const CSteamID &steamIDSubscriber = subscribers[nSub];
		if ( steamIDSubscriber == steamID )
			continue;

		uint32 unFlags = GetSOCache()->CalcSendFlags( steamIDSubscriber );
		// subscriber doesn't care about equipped items?
		if ( ( unFlags & k_TF_SOFlag_EquippedItems ) == 0 )
			continue;
		// subscriber cares about all items for trading?
		if ( ( unFlags & k_TF_SOFlag_ItemsForTrading ) != 0 )
			continue;

		if ( !bIsNowEquipped )
		{
			pItem->BSendDestroyToSteamID( steamIDSubscriber, steamID, GetSOCache()->GetVersion() );
		}
		else
		{
			pItem->BSendCreateToSteamID( steamIDSubscriber, steamID, GetSOCache()->GetVersion() );
		}
	}
}

// -------------------------------------------------------------------------
// Purpose:
// -------------------------------------------------------------------------
bool CTFUserSession::ValidateEquippedStateChange( CEconItem *pItem, uint16 unNewClass, uint16 unNewSlot ) const
{
	if ( unNewClass < TF_FIRST_NORMAL_CLASS || unNewClass > TF_LAST_NORMAL_CLASS )
		return false;

	// setting a slot to "invalid" is how we unequip
	if ( unNewSlot != INVALID_EQUIPPED_SLOT )
	{
		if ( unNewSlot >= LOADOUT_POSITION_COUNT )
			return false;
	}

	return Base::ValidateEquippedStateChange( pItem, unNewClass, unNewSlot );
}

// -------------------------------------------------------------------------
// Purpose:
// -------------------------------------------------------------------------
bool CTFUserSession::BCanDuel() const
{
	RTime32 rtBanExpiration = GetEconSOCache()->GetGameAccountClient()->Obj().duel_ban_expiration();
	return rtBanExpiration == 0 || rtBanExpiration < CRTime::RTime32TimeCur();
}

// -------------------------------------------------------------------------
// Purpose:
// -------------------------------------------------------------------------
void CTFUserSession::NotifyGiftsDistributed( int iNumGiftsDistributed )
{
	CEconUserSession::NotifyGiftsDistributed( iNumGiftsDistributed );

	const CSchemaItemDefHandle pItemDef_SpiritOfGiving( "Spirit Of Giving" );

	CEconSharedObjectCache *pSOCache = GetEconSOCache();
	if ( !pSOCache )
		return;

	bool bCachedDirtied = false;

	// First, update our game account, regardless of whether we've got a specific item that cares about
	// this.
	CEconGameAccount *pGameAccount = pSOCache->GetGameAccount();
	if ( pGameAccount )
	{
		pGameAccount->Obj().m_unNumGiftsGiven += iNumGiftsDistributed;
		pSOCache->DirtyDatabaseObjectField( pGameAccount, CSchGameAccount::k_iField_unNumGiftsGiven );
		bCachedDirtied = true;
	}

	// If we don't have a definition for the item that tracks gifts given out, that's not ideal but it's
	// not worth failing the whole gift grant transaction.
	if ( pItemDef_SpiritOfGiving )
	{
		// Look for the item we're going to update.
		GCSDK::CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconItem::k_nTypeID, true );
		if ( pTypeCache )
		{
			CEconItem *pSpiritOfGivingItem = NULL;
			for ( uint32 i = 0; i < pTypeCache->GetCount(); ++i )
			{
				CEconItem *pItem = (CEconItem*)( pTypeCache->GetObject( i ) );
				if ( pItem->GetItemDefinition() == pItemDef_SpiritOfGiving )
				{
					pSpiritOfGivingItem = pItem;
					break;
				}
			}

			// If we don't have an item, that's fine -- maybe we weren't around to get one at Christmas or maybe
			// we're a terrible person and deleted ours.
			if ( pSpiritOfGivingItem )
			{
				// Update the count on the item.
				PerformIncrementKillEaterAttributeScore( this, pSpiritOfGivingItem, kKillEaterEvent_GiftsGiven, (uint32)iNumGiftsDistributed, true );
				bCachedDirtied = true;
			}
		}
	}

	// If we modified this cache in any way, put it in the queue to get written back to the database.
	if ( bCachedDirtied )
	{
		GGCEcon()->AddCacheToWritebackQueue( pSOCache );
	}
}