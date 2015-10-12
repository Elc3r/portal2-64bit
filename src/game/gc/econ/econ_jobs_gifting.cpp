//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with gifting items
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "econ_jobs.h"
#include "econ_item_tools.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//-----------------------------------------------------------------------------
// Gift wrap an item job.
//-----------------------------------------------------------------------------
class CGCGiftWrapItem : public CGCToolJob
{
public:
	CGCGiftWrapItem( CGCEcon *pGC ) : CGCToolJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
	EGCMsgResponse PerformGiftWrapItem( GCSDK::CGCMsg< MsgGCGiftWrapItem_t > *msg );
};

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CGCGiftWrapItem::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg< MsgGCGiftWrapItem_t > msg( pNetPacket );

	EGCMsgResponse response = k_EGCMsgResponseInvalid;
	if( InitToolJob( msg.Hdr().m_ulSteamID ) )
	{
		response = PerformGiftWrapItem( &msg );
	}

	// Send the response to the player.
	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCGiftWrapItemResponse );
	msg_response.Body().m_nResponseIndex = 0;
	msg_response.Body().m_eResponse = response;
	GGCEcon()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msg_response );

	return true;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
EGCMsgResponse CGCGiftWrapItem::PerformGiftWrapItem( CGCMsg< MsgGCGiftWrapItem_t > *msg )
{
	// Validate that we own the wrapping paper tool.
	CEconItem* pTool = GetValidatedOwnedItem( msg->Body().m_unToolItemID );
	if ( !pTool )
		return k_EGCMsgResponseNoMatch;

	// Validate that we own the item to be gift wrapped.
	CEconItem* pItem = GetValidatedOwnedItem( msg->Body().m_unSubjectItemID );
	if ( !pItem )
		return k_EGCMsgResponseNoMatch;

	// Verify that we can wrap this item.
	if ( !CEconSharedToolSupport::ToolCanApplyTo( pTool, pItem ) ||
		 pItem->GetItemID() == 0 )
	{
		EmitError( SPEW_GC, "Gift wrap item request for %s, but item %llu is not a wrappable quality/ID.\n", m_ownerID.Render(), msg->Body().m_unSubjectItemID );
		return k_EGCMsgResponseNoMatch;
	}

	// START TRANSACTION
	CSQLAccess sqlAccess;
	GCSDK::CSharedObjectTransaction transaction( sqlAccess, "GiftWrap" );

	// Create a new gift item.
	static CSchemaItemDefHandle pItem_WrappedGift( "Wrapped Gift" );
	if ( !pItem_WrappedGift )
	{
		EmitError( SPEW_GC, "Gift wrap item request but no Wrapped Gift item definition found!\n" );
		return k_EGCMsgResponseNoMatch;
	}

	CEconItem *pGiftBoxItem = GEconManager()->GetItemFactory().CreateSpecificItem( m_pSession->GetEconGameAccount(), pItem_WrappedGift->GetDefinitionIndex() );
	if ( !pGiftBoxItem )
	{
		EmitError( SPEW_GC, "Gift wrap item request but unable to create a Wrapped Gift item!\n" );
		return k_EGCMsgResponseNoMatch;
	}

	pGiftBoxItem->SetInventoryToken( GetUnacknowledgedPositionFor(UNACK_ITEM_GIFT_WRAPPED) );
	pGiftBoxItem->SetOrigin( kEconItemOrigin_GiftWrapped );

	// Preserve the item ID of the item we are wrapping.
	uint64 wrappedItemId = pItem->GetItemID();
	uint32 wrappedItemIdLow = wrappedItemId;
	uint32 wrappedItemIdHigh = ( wrappedItemId >> 32 );

	// Add the low...
	static CSchemaAttributeDefHandle pAttribLow( "referenced item id low" );
	static CSchemaAttributeDefHandle pAttribHigh( "referenced item id high" );
	static CSchemaAttributeDefHandle pAttribItemDef( "referenced item def" );
	static CSchemaAttributeDefHandle pAttribGifterAccountID( "gifter account id" );

	if ( pAttribLow )
	{
		pGiftBoxItem->AddOrSetCustomIntAttribute( pAttribLow->GetDefinitionIndex(), wrappedItemIdLow );
	}

	// Add the high...
	if ( pAttribHigh && wrappedItemIdHigh > 0 )
	{
		pGiftBoxItem->AddOrSetCustomIntAttribute( pAttribHigh->GetDefinitionIndex(), wrappedItemIdHigh );
	}

	// Add the item def (for peeking)...
	if ( pAttribItemDef )
	{
		pGiftBoxItem->AddOrSetCustomIntAttribute( pAttribItemDef->GetDefinitionIndex(), pItem->GetDefinitionIndex() );
	}

	// Add the gifter's id...
	if ( pAttribGifterAccountID )
	{
		pGiftBoxItem->AddOrSetCustomIntAttribute( pAttribGifterAccountID->GetDefinitionIndex(), m_ownerID.GetAccountID() );
	}

	// we've been having problems where the "referenced item id low" and "referenced item def" have been stored as floating point numbers!
	{
		uint32 unItemLow = 0;
		uint32 unItemHigh = 0;
		pGiftBoxItem->HasCustomAttribute( pAttribLow->GetDefinitionIndex(), (float*)&unItemLow );
		pGiftBoxItem->HasCustomAttribute( pAttribHigh->GetDefinitionIndex(), (float*)&unItemHigh );
		uint64 ulItemID = uint64( unItemHigh ) << 32 | uint64( unItemLow );
		uint32 unItemDef = 0;
		pGiftBoxItem->HasCustomAttribute( pAttribItemDef->GetDefinitionIndex(), (float*)&unItemDef );

		if ( ulItemID != wrappedItemId || unItemDef != pItem->GetDefinitionIndex() )
		{
			CFmtStr1024 errorText( "Gift wrap item request for %s, but integer attributes are stored incorrectly! Item ID: %llu vs %llu.  Def Index: %u vs %u.\n", m_ownerID.Render(), wrappedItemId, ulItemID, unItemDef, pItem->GetDefinitionIndex() );
			m_pGCEcon->PostAlert( k_EAlertTypeAssert, false, errorText.Access() );
			transaction.Rollback();			
			return k_EGCMsgResponseUnknownError;
		}
	}

	// Transact the new item.
	YieldingAddAuditRecord( &sqlAccess, pGiftBoxItem, m_ownerID.GetAccountID(), k_EItemActionGiftWrap_Add, 0 );
	if ( !transaction.BAddNewObject( m_pSession->GetSOCache(), pGiftBoxItem ) )
	{
		EmitError( SPEW_GC, "Gift wrap item request but unable to add item to transaction. Aborted.\n" );
		transaction.Rollback();
		return k_EGCMsgResponseNoMatch;
	}

	// Delete the gift wrap.
	YieldingAddAuditRecord( &sqlAccess, pTool, m_ownerID.GetAccountID(), k_EItemActionGiftWrap_Remove, 0 );
	if ( !transaction.BRemoveObject( m_pSession->GetSOCache(), pTool ) )
	{
		transaction.Rollback();
		return k_EGCMsgResponseNoMatch;
	}

	// Delete the item being wrapped.
	YieldingAddAuditRecord( &sqlAccess, pItem, m_ownerID.GetAccountID(), k_EItemActionGiftWrap_Remove, 0 );
	if ( !transaction.BRemoveObject( m_pSession->GetSOCache(), pItem ) )
	{
		transaction.Rollback();
		return k_EGCMsgResponseNoMatch;
	}

	// Commit this to the db.
	if ( transaction.BYieldingCommit() )
	{
		m_pSession->GetSOCache()->SendAllNetworkUpdates();
	}
	else
	{
		EmitError( SPEW_GC, "Unable to commit gift wrap item request for %s to the db.\n", m_ownerID.Render() );
		return k_EGCMsgResponseNoMatch;
	}

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCGiftWrapItem, "CGCGiftWrapItem", k_EMsgGCGiftWrapItem, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Gift delivery item job.
//-----------------------------------------------------------------------------
class CGCDeliverGift : public CGCToolJob
{
public:
	CGCDeliverGift( CGCEcon *pGC ) : CGCToolJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
	EGCMsgResponse PerformGiftDelivery( GCSDK::CGCMsg< MsgGCDeliverGift_t > *msg );
};

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CGCDeliverGift::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg< MsgGCDeliverGift_t > msg( pNetPacket );

	EGCMsgResponse response = k_EGCMsgResponseInvalid;
	if( InitToolJob( msg.Hdr().m_ulSteamID ) )
	{
		response = PerformGiftDelivery( &msg );
	}

	// Send the response to the giver.
	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCDeliverGiftResponseGiver );
	msg_response.Body().m_nResponseIndex = 0;
	msg_response.Body().m_eResponse = response;
	GGCEcon()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msg_response );

	return true;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
EGCMsgResponse CGCDeliverGift::PerformGiftDelivery( CGCMsg< MsgGCDeliverGift_t > *msg )
{
	uint64 giftID = msg->Body().m_unGiftID;

	// Validate that we own the gift being given.
	CEconItem* pGift = GetValidatedOwnedItem( giftID );
	if ( !pGift )
		return k_EGCMsgResponseNoMatch;

	// Validate that this is actually a wrapped gift
	const CEconItemDefinition *pGiftDef = pGift->GetItemDefinition();
	if ( !pGiftDef )
	{
		EmitError( SPEW_GC, "Gift delivery request for %s, but gift %llu has no item definition.\n", m_ownerID.Render(), giftID );
		return k_EGCMsgResponseNoMatch;
	}
	const CEconTool_WrappedGift *pEconToolGift = pGiftDef->GetTypedEconTool<CEconTool_WrappedGift>();
	if ( !pEconToolGift )
	{
		EmitError( SPEW_GC, "Gift delivery request for %s, but tool %llu is not allowed to be delivered.\n", m_ownerID.Render(), giftID );
		return k_EGCMsgResponseNoMatch;
	}

	CSteamID steamIDGiver( m_ownerID );
	CSteamID steamIDTarget( msg->Body().m_ulTargetSteamID );

	// Validate that the sender is not the receiver.
	if ( steamIDGiver == steamIDTarget )
	{
		EmitError( SPEW_GC, "Gift delivery request for %s, but gift %llu has a giver's steam id that matches the receiver's.\n", m_ownerID.Render(), giftID );
		return k_EGCMsgResponseNoMatch;
	}

	// no permissions?
	if ( m_pSession->GetEconSOCache()->BAllowedToGiftItems() == false )
	{
		return k_EGCMsgResponseNoMatch;
	}

	// Validate that the receiver is a real steam ID?
	CEconSharedObjectCache *pSOCacheRecipient = GGCEcon()->YieldingFindOrLoadEconSOCache( steamIDTarget );
	if ( pSOCacheRecipient == NULL || pSOCacheRecipient->BAllowedToGainItems_Gifts() == false )
	{
		EmitError( SPEW_GC, "Gift delivery request for %s, but user %s does not exist or is VAC banned's.\n", m_ownerID.Render(), steamIDTarget.Render() );
		return pSOCacheRecipient == NULL ? k_EGCMsgResponseNoMatch : k_EGCMsgResponseDenied;
	}

	// START TRANSACTION
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "GiftDelivery" );

	// Remove the item from the giver.
	if ( !pGift->BYieldingAddRemoveToTransaction( sqlAccess ) )
	{
		sqlAccess.RollbackTransaction();
		GCSDK::EmitError( GCSDK::SPEW_GC, "Failed to find remove item %llu during gift delivery!\n", giftID );
		return k_EGCMsgResponseNoMatch;
	}

	YieldingAddAuditRecord( &sqlAccess, pGift, steamIDGiver.GetAccountID(), k_EItemActionGiftDelivery_Remove, steamIDTarget.GetAccountID() );

	// Copy the gift and give it to the receiver.
	CEconItem *pNewItem = new CEconItem();
	*pNewItem = *pGift;
	pNewItem->SetItemID( GEconManager()->GetItemFactory().GetNextID() );
	pNewItem->SetAccountID( steamIDTarget.GetAccountID() );
	pNewItem->SetInventoryToken( GetUnacknowledgedPositionFor(UNACK_ITEM_GIFTED) );
	pNewItem->SetOrigin( kEconItemOrigin_Gifted );

	// Create the item add transaction.
	if ( !pNewItem->BYieldingAddInsertToTransaction( sqlAccess ) )
	{
		sqlAccess.RollbackTransaction();
		GCSDK::EmitError( GCSDK::SPEW_GC, "Failed to find add new item %llu during gift delivery.\n", pNewItem->GetItemID() );
		return k_EGCMsgResponseNoMatch;
	}

	YieldingAddAuditRecord( &sqlAccess, pNewItem, steamIDTarget.GetAccountID(), k_EItemActionGiftDelivery_Add, steamIDGiver.GetAccountID() );

	if ( sqlAccess.BCommitTransaction() )
	{
		CGCSharedObjectCache *pSOCache = m_pGCEcon->YieldingGetLockedSOCache( steamIDGiver );
		if ( pSOCache != NULL )
		{
			pSOCache->BDestroyObject( *pGift, false );
		}
		//		pSOCache->SendAllNetworkUpdates();
		m_pGCEcon->UnlockSteamID( steamIDGiver );

		pSOCache = m_pGCEcon->YieldingGetLockedSOCache( steamIDTarget );
		if ( pSOCache != NULL )
		{
			pSOCache->AddObject( pNewItem );
		}
		//		pSOCache->SendAllNetworkUpdates();
		m_pGCEcon->UnlockSteamID( steamIDTarget );
	}

	// Send the response to the receiver.
	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCDeliverGiftResponseReceiver );
	msg_response.Body().m_nResponseIndex = 0;
	msg_response.Body().m_eResponse = k_EGCMsgResponseOK;
	GGCEcon()->BSendGCMsgToClient( steamIDTarget, msg_response );

	return k_EGCMsgResponseOK;
}
GC_REG_JOB( CGCEcon, CGCDeliverGift, "CGCDeliverGift", k_EMsgGCDeliverGift, GCSDK::k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Unwrap a gift item job.
//-----------------------------------------------------------------------------
class CGCUnwrapGift : public CGCToolJob
{
public:
	CGCUnwrapGift( CGCEcon *pGC ) : CGCToolJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
	EGCMsgResponse PerformUnwrapGift( GCSDK::CGCMsg< MsgGCUnwrapGiftRequest_t > *msg );
};

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CGCUnwrapGift::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg< MsgGCUnwrapGiftRequest_t > msg( pNetPacket );

	EGCMsgResponse response = k_EGCMsgResponseInvalid;
	if( InitToolJob( msg.Hdr().m_ulSteamID ) )
	{
		response = PerformUnwrapGift( &msg );
	}

	// Send the response to the player.
	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCGiftWrapItemResponse );
	msg_response.Body().m_nResponseIndex = 0;
	msg_response.Body().m_eResponse = response;
	GGCEcon()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msg_response );

	return true;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
EGCMsgResponse CGCUnwrapGift::PerformUnwrapGift( CGCMsg< MsgGCUnwrapGiftRequest_t > *msg )
{
	CSteamID playerID = msg->Hdr().m_ulSteamID;

	// Validate that we own the gift.
	CEconItem* pGift = GetValidatedOwnedItem( msg->Body().m_unItemID );
	if ( !pGift )
		return k_EGCMsgResponseNoMatch;

	// Validate that this is actually a gift.
	const CEconItemDefinition *pGiftDef = pGift->GetItemDefinition();
	if ( !pGiftDef )
	{
		EmitError( SPEW_GC, "Unwrap gift request for %s, but gift %llu has no item definition.\n", m_ownerID.Render(), msg->Body().m_unItemID );
		return k_EGCMsgResponseNoMatch;
	}
	const CEconTool_WrappedGift *pEconToolWrappedGift = pGiftDef->GetTypedEconTool<CEconTool_WrappedGift>();
	if ( !pEconToolWrappedGift )
	{
		EmitError( SPEW_GC, "Unwrap gift request for %s, but gift %llu is not allowed to be unwrapped.\n", m_ownerID.Render(), msg->Body().m_unItemID );
		return k_EGCMsgResponseNoMatch;
	}
	
	// Look for that item in the database.
	uint64 wrappedItemId = pGift->GetInteriorItemId();

	CSQLAccess dbQueryAccess;

	CColumnSet csetItem = CSET_FULL( CSchItem );
	CSchItem schItem;
	schItem.m_ulID = wrappedItemId;
	if ( !dbQueryAccess.BYieldingReadRecordWithWhereColumns( &schItem, csetItem, CSET_1_COL( CSchItem, k_iField_ulID ) ) )
	{
		EmitError( SPEW_GC, "Unwrap gift request for %s, but wrapped item %llu does not exist in the database!\n", m_ownerID.Render(), wrappedItemId );
		return k_EGCMsgResponseNoMatch;
	}

	// Create a new econ item from the db schema.
	// @note Tom Bui: we keep the origin the same, so that the item does NOT become tradable again, store-
	//				  bought items continue to be uncraftable, etc.
	CEconItem *pNewItem = new CEconItem();
	pNewItem->DeserializeFromSchemaItem( schItem );
	pNewItem->SetItemID( GEconManager()->GetItemFactory().GetNextID() );
	pNewItem->SetAccountID( playerID.GetAccountID() );
	pNewItem->SetInventoryToken( GetUnacknowledgedPositionFor(UNACK_ITEM_GIFTED) );

	// Free accounts that received an item as a gift can trade that item back out to someone else.
	pNewItem->SetFlag( kEconItemFlag_CanBeTradedByFreeAccounts );

	// Now read the attributes for this item.
	dbQueryAccess.AddBindParam( wrappedItemId );
	CUtlVector<CSchItemAttribute> vecAttrs;
	dbQueryAccess.BYieldingReadRecordsWithWhereClause( &vecAttrs, "ItemID = ?", CSET_2_COL( CSchItemAttribute, k_iField_unAttrDefIndex, k_iField_unValue ) );

	// And put these attributes on our new item.
	FOR_EACH_VEC( vecAttrs, nAttr )
	{
		pNewItem->AddOrSetCustomIntAttribute( vecAttrs[nAttr].m_unAttrDefIndex, vecAttrs[nAttr].m_unValue );
	}

	// Extract the gifter's id.
	static CSchemaAttributeDefHandle pAttrib_GifterAccountID( "gifter account id" );

	// Add the gifter's id...
	float flValue = 0;				// so our account ID is actually an integer, but we read and store the value as a float
									// because: a) we've always done it this way; b) we're really just doing a bit-wise copy
	//								// anyway; and c) we hate ourselves.
	if ( pAttrib_GifterAccountID && pGift->FindAttribute( pAttrib_GifterAccountID, &flValue ) )
	{
		pNewItem->AddOrSetCustomAttribute( pAttrib_GifterAccountID->GetDefinitionIndex(), flValue );
	}

	// Add the gift date...
	static CSchemaAttributeDefHandle pAttrib_EventData( "event date" );

	if ( pAttrib_EventData )
	{
		pNewItem->AddOrSetCustomIntAttribute( pAttrib_EventData->GetDefinitionIndex(), CRTime::RTime32TimeCur() );
	}

	// START TRANSACTION
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "UnwrapGift" );

	if ( !m_pSession->BYieldingAddItemToTransaction( &sqlAccess, pNewItem, k_EItemActionGiftUnwrap_Add, 0 ) ||				// Transact the new item.
		 !m_pSession->BYieldingAddRemoveItemToTransaction( &sqlAccess, pGift, k_EItemActionGiftUnwrap_Remove, 0 ) ||		// Delete the wrapped box.
		 !sqlAccess.BCommitTransaction() )																					// Commit this to the db.
	{
		delete pNewItem;

		EmitError( SPEW_GC, "Unwrap gift request but unable to add new item, remove old item, and commit transaction. Aborted.\n" );
		return k_EGCMsgResponseNoMatch;
	}
	
	// Give the player his wrapped item.
	ADDOBJECT( m_pSession->GetSOCache(), pNewItem );
	
	m_pSession->GetSOCache()->SendAllNetworkUpdates();
	m_pSession->GetSOCache()->BDestroyObject( *pGift, false );

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCUnwrapGift, "CGCUnwrapGift", k_EMsgGCUnwrapGiftRequest, k_EServerTypeGC );
