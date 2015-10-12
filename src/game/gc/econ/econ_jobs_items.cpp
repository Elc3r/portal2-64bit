//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with items
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "econ_jobs.h"
#include "econ_item_preset.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//-----------------------------------------------------------------------------
// Purpose: Handles a request from a GS to force a cache subscription to
//			be renewed on that GS.
//-----------------------------------------------------------------------------
class CGCJobVerifyCacheSubscription : public CGCEconJob
{
public:
	CGCJobVerifyCacheSubscription( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobVerifyCacheSubscription::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	// ignore these messages when we're in logon surge. If it's important they'll call back.
	if( m_pGCEcon->BIsInLogonSurge() )
		return true;

	CGCMsg<MsgGCVerifyCacheSubscription_t> msg( pNetPacket );

	CSteamID playerID = msg.Body().m_ulSteamID;
	CSteamID gsID = msg.Hdr().m_ulSteamID;

	CEconGSSession *pGSSession = m_pGCEcon->FindEconGSSession( gsID );
	CFmtStr sServerAddr;
	if( pGSSession )
	{
		netadr_t netadr;
		netadr.SetIPAndPort( pGSSession->GetAddr(), pGSSession->GetPort() );
		sServerAddr = netadr.ToString();
	}

	// if the steam ID isn't for a user, just ignore the hax0r
	if( !playerID.BIndividualAccount() )
	{
		EmitInfo( SPEW_SHAREDOBJ, 4, LOG_ALWAYS, "VerifyCacheSubscription for %s from %s (%s): ignoring because it isn't a user\n", playerID.Render(), gsID.Render(),  sServerAddr.Access() );
		return true;
	}

	// remember if they had a session before we locked it
	CEconUserSession *pUserSession = (CEconUserSession *) m_pGCEcon->FindUserSession( playerID );
	bool bHadSession = pUserSession != NULL;
	CSteamID steamIDOldGS = pUserSession ? pUserSession->GetSteamIDGS() : CSteamID();

	// get the locked session. This 
	pUserSession = m_pGCEcon->YieldingGetLockedEconUserSession( playerID );
	if( !pUserSession )
	{
		EmitInfo( SPEW_SHAREDOBJ, 4, 4, CFmtStr( "CGCJobVerifyCacheSubscription request for %s from %s (%s), but he didn't have a session\n", playerID.Render(),  gsID.Render(),  sServerAddr.Access() ) );
		return true;
	}

	// make sure the requesting GS is actually the right one for this user
	if( pUserSession->GetSteamIDGS() != gsID )
	{
		pUserSession = (CEconUserSession *)m_pGCEcon->YieldingRequestSession( playerID );
		if( !pUserSession )
		{
			EmitInfo( SPEW_SHAREDOBJ, 4, 4, "VerifyCacheSubscription for %s from %s (%s) resulted in that session going away.\n", playerID.Render(), gsID.Render(), sServerAddr.Access() );
			return true;
		}

		// if the GS IDs still don't agree it's possibly a bogus request from the GS
		if( pUserSession->GetSteamIDGS() != gsID )
		{
			EmitInfo( SPEW_SHAREDOBJ, 4, 4, "Denying VerifyCacheSubscription for %s from %s (%s): AM thinks they are on %s.\n", playerID.Render(), gsID.Render(), sServerAddr.Access(), pUserSession->GetSteamIDGS().Render() );
			return true;
		}

		EmitInfo( SPEW_SHAREDOBJ, 4, 4, "VerifyCacheSubscription for %s from %s (%s) resulted in a change of gameservers\n", playerID.Render(), gsID.Render(), sServerAddr.Access() );
		return true;
	}

	// see if we just sent the subscription
	if( bHadSession )
	{
		if( steamIDOldGS != gsID )
		{
			EmitInfo( SPEW_SHAREDOBJ, 4, 4, "VerifyCacheSubscription for %s from %s (%s): GS changed from %s to requestor\n", playerID.Render(), gsID.Render(),  sServerAddr.Access(), steamIDOldGS.Render() );
		}
		else
		{
			// unsubscribe and resubscribe the GS to this user's SO Cache
			EmitInfo( SPEW_SHAREDOBJ, 4, 4, "VerifyCacheSubscription for %s from %s (%s): resubscribing\n", playerID.Render(), gsID.Render(),  sServerAddr.Access() );
			pUserSession->GetSOCache()->RemoveSubscriber( gsID );
			pUserSession->GetSOCache()->AddSubscriber( gsID );
		}
	}
	else
	{
		EmitInfo( SPEW_SHAREDOBJ, 4, 4, "VerifyCacheSubscription for %s from %s (%s): Verify caused session creation\n", playerID.Render(), gsID.Render(),  sServerAddr.Access() );
	}

	return true;
}

GC_REG_JOB( CGCEcon, CGCJobVerifyCacheSubscription, "CGCJobVerifyCacheSubscription", k_EMsgGCVerifyCacheSubscription, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Processes a SetItemPosition message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobSetItemPosition : public CGCEconJob
{
public:
	CGCJobSetItemPosition( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobSetItemPosition::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCSetItemPosition_t> msg( pNetPacket );

	CSteamID steamID( msg.Hdr().m_ulSteamID );
	if( !steamID.BIndividualAccount() )
	{
		return false;
	}

	CEconUserSession *pSession = m_pGCEcon->YieldingGetLockedEconUserSession( steamID );
	if( !pSession )
	{
		EmitError( SPEW_GC, "Unable to get locked session for %s in SetItemPosition\n", CSteamID( msg.Hdr().m_ulSteamID ).Render() );
		return true;
	}

	CEconItem soIndex;
	soIndex.SetItemID( msg.Body().m_unItemID );
	CEconItem *pItem = (CEconItem *)pSession->GetSOCache()->FindSharedObject( soIndex );
	if( !pItem )
	{
		EmitInfo( SPEW_GC, 4, 2, "Unable to find %s's item %llu to set position\n", CSteamID( msg.Hdr().m_ulSteamID ).Render(), msg.Body().m_unItemID );
		return true;
	}

	bool bOldPositionUnacknowledged = IsUnacknowledged( pItem->GetInventoryToken() );
	bool bNewPositionUnacknowledged = IsUnacknowledged( msg.Body().m_unNewPosition );

	// Don't allow the client to move an acknowledged item back into an unacknowledged state.
	if( !bOldPositionUnacknowledged && bNewPositionUnacknowledged )
	{
		return true;
	}

	if( bOldPositionUnacknowledged && !bNewPositionUnacknowledged && pSession->GetSteamIDGS().IsValid() )
	{
		int nMethod = GetUnacknowledgedReason( pItem->GetInventoryToken() );

		// don't show purchased items, support drops, or other items marked as unack'd promotional items (such as package items)
		if( nMethod != UNACK_ITEM_PURCHASED && nMethod != UNACK_ITEM_SUPPORT && nMethod != UNACK_ITEM_PROMOTION && nMethod != UNACK_ITEM_PREVIEW_ITEM && nMethod != UNACK_ITEM_PREVIEW_ITEM_PURCHASED )
		{
			// Send the server a gc message so it can send an event to clients
			GCSDK::CProtoBufMsg<CMsgItemAcknowledged> msg_response( k_EMsgGCItemAcknowledged );

			// pItem->SerializeToProtoBufItem( *msg_response.Body().mutable_item() );
			msg_response.Body().set_account_id( pItem->GetAccountID() );
			msg_response.Body().set_inventory( pItem->GetInventoryToken() );
			msg_response.Body().set_def_index( pItem->GetDefinitionIndex() );
			msg_response.Body().set_quality( pItem->GetQuality() );
			GGCEcon()->BSendGCMsgToClient( pSession->GetSteamIDGS(), msg_response );
		}
	}
	

	// finally update the position
	pItem->SetInventoryToken( msg.Body().m_unNewPosition );
	pSession->GetSOCache()->DirtyObjectField( pItem, CSOEconItem::kInventoryFieldNumber );
	pSession->GetSOCache()->SendAllNetworkUpdates();
	m_pGCEcon->AddCacheToWritebackQueue( pSession->GetSOCache() );

	return true;
}

GC_REG_JOB( CGCEcon, CGCJobSetItemPosition, "CGCJobSetItemPosition", k_EMsgGCSetItemPosition, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Processes a AdjustItemEquippedState message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobAdjustItemEquippedState : public CGCEconJob
{
public:
	CGCJobAdjustItemEquippedState( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobAdjustItemEquippedState::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgAdjustItemEquippedState> msg( pNetPacket );
	
	CSteamID steamID( msg.GetClientSteamID() );
	if( !steamID.BIndividualAccount() )
		return false;

	CEconUserSession *pSession = m_pGCEcon->YieldingGetLockedEconUserSession( steamID );
	if( !pSession )
	{
		EmitError( SPEW_GC, "Unable to get locked session for %s in AdjustItemEquippedState\n", steamID.Render() );
		return true;
	}

	CEconItem soIndex;
	soIndex.SetItemID( msg.Body().item_id() );
	CEconItem *pItem = (CEconItem *)pSession->GetSOCache()->FindSharedObject( soIndex );
	if( !pItem )
	{
		EmitInfo( SPEW_GC, 4, 2, "Unable to find %s's item %llu to set equipped state\n", steamID.Render(), msg.Body().item_id() );
		return true;
	}

	const equipped_class_t unClass = msg.Body().new_class();
	const equipped_slot_t  unSlot  = msg.Body().new_slot();

	if ( !pSession->ValidateEquippedStateChange( pItem, unClass, unSlot ) )
	{
		EmitInfo( SPEW_GC, 4, 2, "Unable to validate %s's item %llu equip attempt for class/slot %i / %i\n", steamID.Render(), msg.Body().item_id(), unClass, unSlot );
		return true;
	}

	CEconEquipInstance::AssignItemToSlot( steamID.GetAccountID(), pSession->GetEconSOCache(), pItem, unClass, unSlot, pSession );
		
	m_pGCEcon->AddCacheToWritebackQueue( pSession->GetSOCache() );

	return true;
}

GC_REG_JOB( CGCEcon, CGCJobAdjustItemEquippedState, "CGCJobAdjustItemEquippedState", k_EMsgGCAdjustItemEquippedState, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Processes a SortItems message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCSortItems : public CGCEconJob
{
public:
	CGCSortItems( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCSortItems::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgSortItems> msg( pNetPacket );

	CSteamID steamID( msg.Hdr().client_steam_id() );
	if( !steamID.BIndividualAccount() )
	{
		EmitError( SPEW_GC, "Steam ID is not a user in SortItems\n", CSteamID( msg.Hdr().client_steam_id() ).Render() );
		return true;
	}

	CEconUserSession *pSession = m_pGCEcon->YieldingGetLockedEconUserSession( steamID );
	if( !pSession )
	{
		EmitError( SPEW_GC, "Unable to get locked session for %s in SortItems\n", CSteamID( msg.Hdr().client_steam_id() ).Render() );
		return true;
	}

	CEconSharedObjectCache *pSOCache = dynamic_cast<CEconSharedObjectCache *>( pSession->GetSOCache() );
	CGCSharedObjectTypeCache *pTypeCache = pSOCache ? pSOCache->GetTypeCache( CEconItem::k_nTypeID ) : NULL;
	if ( pTypeCache == NULL )
	{
		EmitError( SPEW_GC, "No CGCSharedObjectTypeCache for %s in SortItems\n", CSteamID( msg.Hdr().client_steam_id() ).Render() );
		return true;
	}

	int iCount = pTypeCache->GetCount();
	CUtlVector<CEconItem *> vecSortItemsList( 1, iCount );
	for ( int i = 0; i < iCount; i++ )
	{
		vecSortItemsList.AddToTail( (CEconItem *)pTypeCache->GetObject( i ) );
	}

	// Punt to the game-specific SO cache to allow it to sort by whatever criteria was passed in.
	int iSortType = msg.Body().sort_type();
	if ( !pSOCache->SortItems( vecSortItemsList, iSortType ) )
	{
		EmitError( SPEW_GC, "Unknown sort type %i for %s in SortItems\n", iSortType, CSteamID( msg.Hdr().client_steam_id() ).Render() );
		return true;
	}

	if ( pSOCache->OrderItemsInBackpack( vecSortItemsList ) )
	{
		pSOCache->SendAllNetworkUpdates();
		m_pGCEcon->AddCacheToWritebackQueue( pSOCache );
	}

	// Tell the client that his sort has finished
	GCSDK::CGCMsg<GCSDK::MsgGCEmpty_t> msg_response( k_EMsgGCBackpackSortFinished );
	GGCEcon()->BSendGCMsgToClient( msg.GetClientSteamID(), msg_response );

	return true;
}

GC_REG_JOB( CGCEcon, CGCSortItems, "CGCSortItems", k_EMsgGCSortItems, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCDev_NewItemRequest : public CGCEconJob
{
public:
	CGCDev_NewItemRequest( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
	bool BYieldingPerformNewItem( CProtoBufMsg<CMsgDevNewItemRequest> *msg, EGCMsgResponse *pResponse, uint64 *piItemCreated );
};

bool CGCDev_NewItemRequest::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgDevNewItemRequest> msg( pNetPacket );

	// If we're in the public universe, ignore this for extra security.
	if ( GGCHost()->GetUniverse() == k_EUniversePublic )
		return true;

	EGCMsgResponse iResponse;
	uint64 iItemCreated;
	bool bSucceeded = BYieldingPerformNewItem( &msg, &iResponse, &iItemCreated );

	// Send the response
	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCDev_NewItemRequestResponse );
	msg_response.Body().m_nResponseIndex = 0;
	msg_response.Body().m_eResponse = iResponse;
	GGCEcon()->BSendGCMsgToClient( msg.GetClientSteamID(), msg_response );

	return bSucceeded;
}

bool CGCDev_NewItemRequest::BYieldingPerformNewItem( CProtoBufMsg<CMsgDevNewItemRequest> *msg, EGCMsgResponse *pResponse, uint64 *piItemCreated )
{
	*piItemCreated = 0;

	CSteamID ownerID = msg->Body().receiver();
	CEconUserSession *pSession = m_pGCEcon->YieldingGetLockedEconUserSession( ownerID );
	if( !pSession )
	{
		EmitError( SPEW_GC, CFmtStr( "New Item Request for %s, but he didn't have a session.\n",  ownerID.Render() ) );
		*pResponse = k_EGCMsgResponseNotLoggedOn;
		return true;
	}

	CItemSelectionCriteria criteria;
	if ( !criteria.BDeserializeFromMsg( msg->Body().criteria() ) )
	{
		EmitError( SPEW_GC, CFmtStr( "New Item Request for %s, but invalid criteria specified.\n",  ownerID.Render() ) );
		*pResponse = k_EGCMsgResponseInvalid;
		return true;
	}

	// create the item
	CEconItem *pItem = pSession->YieldingCreateRandomItem( criteria, k_EItemActionGSCreate, 0 );
	if( !pItem )
	{
		*pResponse = k_EGCMsgResponseNoMatch;
		return true;
	}

	*piItemCreated = pItem->GetItemID();
	*pResponse = k_EGCMsgResponseOK;
	return true;
}

GC_REG_JOB( CGCEcon, CGCDev_NewItemRequest, "CGCDev_NewItemRequest", k_EMsgGCDev_NewItemRequest, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCDev_DebugRollLootRequest : public CGCEconJob
{
public:
	CGCDev_DebugRollLootRequest( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
	bool BYieldingPerformRollItems( CProtoBufMsg<CMsgDevDebugRollLootRequest> *msg, EGCMsgResponse *pResponse );
};

bool CGCDev_DebugRollLootRequest::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgDevDebugRollLootRequest> msg( pNetPacket );

	// If we're in the public universe, ignore this for extra security.
	if ( GGCHost()->GetUniverse() == k_EUniversePublic )
		return true;

	EGCMsgResponse eResponse;
	const bool bSucceeded = BYieldingPerformRollItems( &msg, &eResponse );

	// Send the response
	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCDev_NewItemRequestResponse );
	msg_response.Body().m_nResponseIndex = 0;
	msg_response.Body().m_eResponse = eResponse;
	GGCEcon()->BSendGCMsgToClient( msg.GetClientSteamID(), msg_response );

	return bSucceeded;
}

bool CGCDev_DebugRollLootRequest::BYieldingPerformRollItems( CProtoBufMsg<CMsgDevDebugRollLootRequest> *msg, EGCMsgResponse *pResponse )
{
	CSteamID ownerID = msg->Body().receiver();

	const char *pszLootListName = msg->Body().loot_list_name().c_str();
	const CEconLootListDefinition *pLootListDef = GetItemSchema()->GetLootListByName( pszLootListName );
	if ( !pLootListDef )
	{
		EmitError( SPEW_GC, CFmtStr( "Dev Loot List Roll Request for %s could not find loot list named '%s'.\n",  ownerID.Render(), pszLootListName ) );
		*pResponse = k_EGCMsgResponseNoMatch;
		return true;
	}
	
	CEconUserSession *pSession = m_pGCEcon->YieldingGetLockedEconUserSession( ownerID );
	if( !pSession )
	{
		EmitError( SPEW_GC, CFmtStr( "Dev Loot List Roll Request for %s, but he didn't have a session.\n",  ownerID.Render() ) );
		*pResponse = k_EGCMsgResponseNotLoggedOn;
		return true;
	}

	// have the loot list roll the items
	CUtlVector<CEconItem *> vecItems;
	if ( !pLootListDef->GenerateSingleRollRandomItems( pSession->GetEconGameAccount(), pSession->GetEconSOCache(), &vecItems ) )
	{
		EmitError( SPEW_GC, CFmtStr( "Dev Loot List Roll Request for %s, but failed to roll new items.\n",  ownerID.Render() ) );
		*pResponse = k_EGCMsgResponseNoMatch;
		return true;
	}

	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "CGCDev_DebugRollLootRequest::BYieldingPerformRollItems()" );

	bool bRunningSuccess = true;

	FOR_EACH_VEC( vecItems, i )
	{
		if ( !pSession->BYieldingAddItemToTransaction( &sqlAccess, vecItems[i], k_EItemActionDev_ClientLootListRoll, i ) )
		{
			bRunningSuccess = false;
			break;
		}
	}
	
	// commit the item and audit record
	if( !bRunningSuccess || !sqlAccess.BCommitTransaction() )
	{
		EmitError( SPEW_GC, "Failed to complete Item Create request for %s\n.", ownerID.Render() );
		*pResponse = k_EGCMsgResponseUnknownError;
		return false;
	}

	FOR_EACH_VEC( vecItems, i )
	{
		ADDOBJECT( pSession->GetEconSOCache(), vecItems[i] );
	}

	*pResponse = k_EGCMsgResponseOK;
	return true;
}

GC_REG_JOB( CGCEcon, CGCDev_DebugRollLootRequest, "CGCDev_DebugRollLootRequest", k_EMsgGCDev_DebugRollLootRequest, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Processes a Delete message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobDeleteItem : public CGCEconJob
{
public:
	CGCJobDeleteItem( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobDeleteItem::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCDelete_t> msg( pNetPacket );

	CSteamID ownerID = msg.Hdr().m_ulSteamID;
	CEconUserSession *pSession = m_pGCEcon->YieldingGetLockedEconUserSession( ownerID );
	if( !pSession )
	{
		EmitError( SPEW_GC, CFmtStr( "Delete Item request for %s, but he didn't have a session\n", ownerID.Render() ) );
		return true;
	}

	CTradingSession *pTradingSession = GEconManager()->GetTradingSessionByUser( ownerID );
	if ( pTradingSession != NULL )
	{
		EmitError( SPEW_GC, CFmtStr( "Delete Item request for %s, but he is currently in a trading session\n", ownerID.Render() ) );
		return true;
	}

	if ( !pSession->GetEconSOCache()->BAllowedToDeleteItems() )
		return true;

	CEconItem soIndex;
	soIndex.SetItemID( msg.Body().m_unItemID );
	CEconItem *pItem = (CEconItem *)pSession->GetSOCache()->FindSharedObject( soIndex );
	if ( !pItem )
	{
		EmitError( SPEW_GC, "Item Delete request for %s, using item %llu, which he doesn't own.\n", ownerID.Render(), msg.Body().m_unItemID );
		return true;
	}

	// cannot delete an item that is in-use
	if ( pItem->GetInUse() )
	{
		EmitError( SPEW_GC, "Item Delete request for %s, using item %llu is in-use.\n", ownerID.Render(), msg.Body().m_unItemID );
		return true;
	}

	pSession->BYieldingDeleteItem( pItem, k_EItemActionDelete, 0 );
	return true;
}

GC_REG_JOB( CGCEcon, CGCJobDeleteItem, "CGCJobDeleteItem", k_EMsgGCDelete, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Client requests inventory refresh
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCEconRequestInventoryRefresh: public CGCEconJob
{
public:
	CGCEconRequestInventoryRefresh( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCEconRequestInventoryRefresh::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	// ignore these messages when we're in logon surge. If it's important they'll call back.
	if( m_pGCEcon->BIsInLogonSurge() )
		return true;

	CProtoBufMsg<CMsgRequestInventoryRefresh> msg( pNetPacket );

	CSteamID steamID( msg.Hdr().client_steam_id() );

	if ( m_pGCEcon->BIsSOCacheBeingLoaded( steamID ) )
		return true;

	CEconUserSession *pUserSession = m_pGCEcon->YieldingGetLockedEconUserSession( steamID );
	if ( !pUserSession )
	{
		return false;
	}
	// @note Tom Bui: we don't remove/add subscribers like we did in the past,
	// because that caused all listeners to be removed, which basically meant the loadout
	// was unavailable, because no listener would hear that the cache was subscribed
	pUserSession->GetSOCache()->SendSubscriberMessage( steamID );

	return true;
}

GC_REG_JOB( CGCEcon, CGCEconRequestInventoryRefresh, "CGCEconRequestInventoryRefresh", k_EMsgGCRequestInventoryRefresh, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Processes a AdjustPresetItemState message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobAdjustPresetItemPosition : public CGCEconJob
{
public:
	CGCJobAdjustPresetItemPosition( CGCEcon *pGC ) : CGCEconJob( pGC ) { }

	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgSetPresetItemPosition> msg( pNetPacket );
		
		CSteamID steamID( msg.GetClientSteamID() );
		if( !steamID.BIndividualAccount() )
			return false;

		CEconUserSession *pUserSession = m_pGCEcon->YieldingGetLockedEconUserSession( steamID );
		if( !pUserSession )
		{
			EmitError( SPEW_GC, "Unable to get locked session for %s in AdjustItemEquippedState\n", steamID.Render() );
			return true;
		}

		CGCSharedObjectCache *pSOCache = pUserSession->GetSOCache();
		if ( !pSOCache )
			return false;

		// Try to find an existing record
		CEconItemPresetInstance soIndex( steamID.GetAccountID(), msg.Body().preset_id(), msg.Body().class_id(), msg.Body().slot_id() );
		CEconItemPresetInstance *pExistingRecord = static_cast< CEconItemPresetInstance * >( pSOCache->FindSharedObject( soIndex ) );

		if ( pExistingRecord )
		{
			Assert( pExistingRecord->m_unAccountID == steamID.GetAccountID() &&
					pExistingRecord->m_unPresetID == msg.Body().preset_id() &&
					pExistingRecord->m_unClassID == msg.Body().class_id() &&
					pExistingRecord->m_unSlotID == msg.Body().slot_id() );

			pExistingRecord->m_ulItemID = msg.Body().item_id();
			pSOCache->DirtyObjectField( pExistingRecord, CSOEconItemPresetInstance::kItemIdFieldNumber );
			m_pGCEcon->AddCacheToWritebackQueue( pSOCache );
			pSOCache->SendAllNetworkUpdates();
		}
		else
		{
			CEconItemPresetInstance *pNewSORecord = new CEconItemPresetInstance(
				steamID.GetAccountID(),
				msg.Body().preset_id(),
				msg.Body().class_id(),
				msg.Body().slot_id(),
				msg.Body().item_id()
			);

			if ( !pNewSORecord->BYieldingAddToDatabase() )
			{
				delete pNewSORecord;
				return false;
			}

			pSOCache->AddObject( pNewSORecord );
		}

		return true;
	}
};
GC_REG_JOB( CGCEcon, CGCJobAdjustPresetItemPosition, "CGCJobAdjustPresetItemPosition", k_EMsgGCPresets_SetItemPosition, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Client set an item preset
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGC_Econ_SelectPresetForClass : public CGCEconJob
{
public:
	CGC_Econ_SelectPresetForClass( CGCEcon *pGC ) : CGCEconJob( pGC ) { }

	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg< CMsgSelectItemPresetForClass > msg( pNetPacket );
		GCSDK::CProtoBufMsg< CMsgSelectItemPresetForClassReply > msgReply( k_EMsgGCPresets_SelectPresetForClassReply, msg );

		bool bResult = false;

		CSteamID steamID( msg.Hdr().client_steam_id() );

		CGCUserSession *pUserSession = m_pGC->YieldingGetLockedUserSession( steamID );
		if ( pUserSession != NULL )
		{
			CGCSharedObjectCache *pSOCache = pUserSession->GetSOCache();
			if ( pSOCache )
			{
				// Try to find an existing record - otherwise add a new one
				CSelectedItemPreset soIndex( steamID.GetAccountID(), msg.Body().class_id() );
				CSelectedItemPreset *pExistingRecord = static_cast< CSelectedItemPreset * >( pSOCache->FindSharedObject( soIndex ) );

				if ( pExistingRecord )
				{
					pExistingRecord->Obj().set_preset_id( msg.Body().preset_id() );
					pSOCache->DirtyObjectField( pExistingRecord, CSOSelectedItemPreset::kPresetIdFieldNumber );
					m_pGCEcon->AddCacheToWritebackQueue( pSOCache );
					pSOCache->SendAllNetworkUpdates();
					bResult = true;
				}
				else
				{
					CSelectedItemPreset *pNewSORecord = new CSelectedItemPreset( steamID.GetAccountID(), msg.Body().class_id(), msg.Body().preset_id() );

					if ( pNewSORecord->BYieldingAddToDatabase() )
					{
						pSOCache->AddObject( pNewSORecord );
						bResult = true;
					}
					else
					{
						delete pNewSORecord;
					}
				}
			}
		}

		msgReply.Body().set_success( bResult );
		m_pGC->BSendGCMsgToClient( steamID, msgReply );

		return true;
	}
};
GC_REG_JOB( CGCEcon, CGC_Econ_SelectPresetForClass, "CGC_Econ_SelectPresetForClass", k_EMsgGCPresets_SelectPresetForClass, GCSDK::k_EServerTypeGC );
