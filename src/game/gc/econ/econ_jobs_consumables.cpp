//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with consumable items
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "gcsdk/accountdetails.h"
#include "gcsdk/gcleaderboardapi.h"
#include "gcsdk/gcmsg.h"
#include "econ_gc.h"
#include "gcsdk/sqlaccess/sqlaccess.h"
#include "gcsdk/sharedobjecttransaction.h"
#include "econ_gcmessages.h"
#include "econ_item_tools.h"
#include "econ_jobs_consumables.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------

using namespace GCSDK;

GCConVar cv_use_item_disabled( "cv_use_item_disabled", "0" );

bool BYieldingDecrementQuantityAndRemoveIfNonpositive( GCSDK::CSharedObjectTransaction &transaction, CEconUserSession *pOwnerSession, CEconItem *pItem, EItemAction itemAction, uint32 unData )
{
	bool bSuccess = false;
	int iOldQuantity = pItem->GetQuantity();
	int iNewQuantity = iOldQuantity - 1;
	if ( iNewQuantity <= 0 )
	{
		bSuccess = transaction.BRemoveObject( pOwnerSession->GetSOCache(), pItem );
		YieldingAddAuditRecord( &transaction.GetSQLAccess(), pItem, pOwnerSession->GetSteamID().GetAccountID(), itemAction, unData );
	}
	else
	{
		transaction.AddManagedObject( pOwnerSession->GetSOCache(), pItem );
		pItem->SetQuantity( iNewQuantity );
		bSuccess = transaction.BModifiedObject( pItem, CSOEconItem::kQuantityFieldNumber );
		YieldingAddAuditRecord( &transaction.GetSQLAccess(), pItem, pOwnerSession->GetSteamID().GetAccountID(), k_EItemActionQuantityChanged, iOldQuantity );
	}
	return bSuccess;
}

class CUseItemJobCleanupHelper
{
public:
	CUseItemJobCleanupHelper( CGCEconConsumableBehavior *pBehavior )
		: m_pBehavior( pBehavior )
	{
		Assert( m_pBehavior );
	}

	~CUseItemJobCleanupHelper()
	{
		for ( int i=0; i<m_pBehavior->GetAddedItemCount(); i++ )
		{
			delete m_pBehavior->GetAddedItem(i);
		}

		m_pBehavior->ClearAddedItems();

		m_pBehavior->ClearRemovedItems();
	}

private:
	CGCEconConsumableBehavior *m_pBehavior;
};

void CGCEconConsumableBehavior::SendResponseMessage( const CSteamID &steamIDOwner, EGCMsgUseItemResponse eResponse )
{
	GCSDK::CGCMsg<MsgGCUseItemResponse_t> msg_response( k_EMsgGCUseItemResponse );
	msg_response.Body().m_eResponse = eResponse;
	GGCEcon()->BSendGCMsgToClient( steamIDOwner.ConvertToUint64(), msg_response );
}

//-----------------------------------------------------------------------------
// Use item
//-----------------------------------------------------------------------------
template < typename tProtoBufMsg >
static void CopyGCMsgHeadersToProtoBufMsg( const GCMsgHdrEx_t& msgGCHeader, CProtoBufMsg<tProtoBufMsg>& out_pMsgProto )
{
	// Verify that we have been constructed with the correct message type.
	Assert( out_pMsgProto.GetEMsg() & k_EMsgProtoBufFlag );

	// Copy over any fields that we have. Fields that we don't have will remain unset instead of being
	// zero-/default-initialized.
	if ( msgGCHeader.m_ulSteamID != k_GIDNil )
	{
		out_pMsgProto.Hdr().set_client_steam_id( msgGCHeader.m_ulSteamID );
	}
	
	if ( msgGCHeader.m_JobIDSource != k_GIDNil )
	{
		out_pMsgProto.Hdr().set_job_id_source( msgGCHeader.m_JobIDSource );
	}

	if ( msgGCHeader.m_JobIDTarget != k_GIDNil )
	{
		out_pMsgProto.Hdr().set_job_id_target( msgGCHeader.m_JobIDTarget );
	}
}

class CGCUseItemJob : public CGCGameBaseJob
{
public:
	CGCUseItemJob( CGCEcon *pGC ) 
	: CGCGameBaseJob( pGC )
	, m_pBehavior(NULL)
	{
	}

	~CGCUseItemJob()
	{
		if ( m_pBehavior )
		{
			delete m_pBehavior;
			m_pBehavior = NULL;
		}
	}

	CEconItem* GetValidatedOwnedItem( CEconUserSession *pUserSession, uint64 ulItemID )
	{
		CEconItem soIndex;
		soIndex.SetItemID( ulItemID );
		CEconItem *pItem = (CEconItem *) pUserSession->GetSOCache()->FindSharedObject( soIndex );
		if ( !pItem )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Failed to find owned item for %s, using id %llu.\n", pUserSession->GetSteamID().Render(), ulItemID );
		}
		return pItem;
	}

	void InitializeFromMsgNetPacket( GCSDK::IMsgNetPacket *pNetPacket, CProtoBufMsg<CMsgUseItem>& out_pMsg )
	{
		if ( pNetPacket->GetEMsgFormatType() == k_EMsgFormatTypeProtocolBuffer )
		{
			out_pMsg.InitFromPacket( pNetPacket );
		}
		else
		{
			GCSDK::CGCMsg<MsgGCUseItemRequest_Deprecated_t> msg( pNetPacket );

			CopyGCMsgHeadersToProtoBufMsg<CMsgUseItem>( msg.Hdr(), out_pMsg );
			out_pMsg.Body().set_item_id( msg.Body().m_unItemID );
			out_pMsg.Body().set_target_steam_id( msg.Body().m_ulTargetSteamID );

			uint8 usPlayerClass;
			if ( msg.BReadUint8Data( &usPlayerClass ) )
			{
				out_pMsg.Body().set_duel__class_lock( usPlayerClass );
			}
		}
	}

	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgUseItem> msg( k_EMsgGCUseItemRequest );
		InitializeFromMsgNetPacket( pNetPacket, msg );

		const CSteamID steamIDOwner( msg.Hdr().client_steam_id() );
		const itemid_t unItemID( msg.Body().item_id() );

		// Make sure we can use the item.
		if ( cv_use_item_disabled.GetInt() != 0 )
		{
			SendBaseResponseMessage( steamIDOwner, k_EGCMsgUseItemResponse_ServerError );
			return true;
		}

		CEconUserSession *pUserSession = m_pGCGameBase->YieldingGetLockedEconUserSession( steamIDOwner );
		if ( pUserSession == NULL )
		{
			return true;
		}

		// Make sure the user owns the item and that the item is valid.
		CEconItem* pItem = GetValidatedOwnedItem( pUserSession, unItemID );
		if ( pItem == NULL )
		{
			return true;
		}

		// Make sure the item has a positive quantity.
		if ( pItem->GetQuantity() <= 0 )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Use item request for item %llu for %s, but item quantity is <= 0.\n", 
							  unItemID, steamIDOwner.Render() );
			return true;
		}

		const CEconItemDefinition *pItemDef = GetItemSchema()->GetItemDefinition( pItem->GetDefinitionIndex() );
		if ( pItemDef == NULL )
		{
			return true;
		}

		// Make sure the item has a usability cap flag.
		if ( ( pItemDef->GetCapabilities() & ITEM_CAP_USABLE_GC ) == 0 )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Use item request for item %llu (%u item def) for %s, but item is not usable on the GC.\n", 
							  unItemID, pItem->GetDefinitionIndex(), steamIDOwner.Render() );
			return true;
		}

		// Does the item require the player be in a game?
		bool bUsableOutOfGame = ( ( pItemDef->GetCapabilities() & ITEM_CAP_USABLE_OUT_OF_GAME ) != 0 );

		uint32 unUserCount = 0;
		if ( !bUsableOutOfGame )
		{
			// make sure the user is still in a game
			const CSteamID gameServerID = pUserSession->GetSteamIDGS();
			CGCGSSession *pGameSession = m_pGCGameBase->FindGSSession( gameServerID );
			if ( pGameSession == NULL )
			{
				return true;
			}
			unUserCount = pGameSession->GetUserCount();
		}

		const IEconTool *pEconTool = pItemDef->GetEconTool();
		if ( pEconTool == NULL )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Use item request for %s, but item def %u has no tool data.\n", steamIDOwner.Render(), pItemDef->GetDefinitionIndex() );
			return true;
		}

		m_pBehavior = pEconTool->CreateGCConsumableBehavior();
		if ( !m_pBehavior )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Use item request for %s, but no behavior class available!\n", steamIDOwner.Render() );
			return true;
		}

		// allocate our cleanup helper -- if we exit this function through any path besides falling out the
		// bottom after we call ClearAddedItems(), this object will clean up whatever temporary items we
		// allocated, etc.
		CUseItemJobCleanupHelper CleanupHelper( m_pBehavior );

		if ( m_pBehavior->RequiresConfirmation( steamIDOwner, msg, pItem, pItemDef ) )
		{
			return true;
		}

		// begin DB transaction
		GCSDK::CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( "UseItem" );
		GCSDK::CSharedObjectTransaction transaction( sqlAccess, "UseItem" );

		// decrement quantity of used item
		uint32 unData = unUserCount;
		if ( BYieldingDecrementQuantityAndRemoveIfNonpositive( transaction, pUserSession, pItem, k_EItemActionUseItem, unData ) == false )
		{
			sqlAccess.RollbackTransaction();
			GCSDK::EmitError( GCSDK::SPEW_GC, "Use item request for item %llu (%u item def) for %s, but failed to remove item.\n", 
							  unItemID, pItemDef->GetDefinitionIndex(), steamIDOwner.Render() );
			return true;
		}

		// finally, try to use the item
		if ( m_pBehavior->YieldingUseItem( steamIDOwner, transaction, msg, pItem ) == false )
		{
			// @note Tom Bui: No error for now, since this may just be a validation error
			return true;
		}

		// commit database changes
		if ( !transaction.BYieldingCommit() )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Failed to commit item use for item %llu for account %s\n", unItemID, steamIDOwner.Render() );
			return true;
		}

		// inform the behavior that the transaction was successful and let it do whatever it wants in response
		m_pBehavior->YieldingOnTransactionSuccess( steamIDOwner );

		pUserSession->GetSOCache()->SendAllNetworkUpdates();

		// now unlock, as we need to lock/unlock a bunch below
		m_pGCGameBase->UnlockSteamID( steamIDOwner );

		// Send response to user
		SendBaseResponseMessage( steamIDOwner, k_EGCMsgUseItemResponse_ItemUsed );

		// for each new item, add to the appropriate CGCSharedObjectCache
		for ( int i=0; i<m_pBehavior->GetAddedItemCount(); i++ )
		{
			CEconItem *pNewItem = m_pBehavior->GetAddedItem(i);
			CSteamID steamID( pNewItem->GetAccountID(), GCSDK::GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
			CGCSharedObjectCache *pCache = m_pGCGameBase->YieldingGetLockedSOCache( steamID );
			if ( pCache )
			{
				ADDOBJECT( pCache, pNewItem );
				pCache->SendAllNetworkUpdates();
			}
			else
			{
				delete pNewItem;
			}
			m_pGCGameBase->UnlockSteamID( steamID );
		}

		m_pBehavior->ClearAddedItems();

		// for each removed item, remove it from the appropriate SO cache
		for ( int i=0; i<m_pBehavior->GetRemovedItemCount(); i++ )
		{
			CEconItem *pOldItem = m_pBehavior->GetRemovedItem(i);
			CSteamID steamID( pOldItem->GetAccountID(), GCSDK::GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
			CGCSharedObjectCache *pCache = m_pGCGameBase->YieldingGetLockedSOCache( steamID );
			if ( pCache )
			{
				DbgVerify( pCache->BDestroyObject( *pOldItem, false ) );
				pCache->SendAllNetworkUpdates();
			}
			else
			{
				delete pOldItem;
			}
			m_pGCGameBase->UnlockSteamID( steamID );
		}

		m_pBehavior->ClearRemovedItems();

		return true;
	}

	void SendBaseResponseMessage( const CSteamID &steamIDOwner, EGCMsgUseItemResponse eResponse )
	{
		if ( m_pBehavior )
		{
			m_pBehavior->SendResponseMessage( steamIDOwner, eResponse );
		}
	}

protected:
	CGCEconConsumableBehavior* m_pBehavior;
};
GC_REG_JOB( CGCEcon, CGCUseItemJob, "CGCUseItemJob", k_EMsgGCUseItemRequest, GCSDK::k_EServerTypeGC );



class CGCEconWrappedGift : public CGCEconConsumableBehavior
{
public:
	virtual bool RequiresConfirmation( const CSteamID &steamIDOwner, CProtoBufMsg<CMsgUseItem>& msg, CEconItem *pItem, const CEconItemDefinition *pItemDef ) { return true; }
};


class CGCEconGift : public CGCEconConsumableBehavior
{
public:
	CGCEconGift() : m_GCMsgResponse( NULL ), m_iGiftsDistributedCredit( 0 ) { }
	~CGCEconGift() { delete m_GCMsgResponse; }

	virtual bool YieldingUseItem( const CSteamID &steamIDOwner, GCSDK::CSharedObjectTransaction &transaction, GCSDK::CProtoBufMsg<CMsgUseItem>& msg, CEconItem *pItem )
	{
		Assert( pItem );

		CSQLAccess& sqlAccess = transaction.GetSQLAccess();

		CEconUserSession *pUserSessionOwner = GGCGameBase()->FindEconUserSession( steamIDOwner );
		if ( pUserSessionOwner == NULL )
		{
			return false;
		}

		const CEconItemDefinition *pItemDef = pItem->GetItemDefinition();
		if ( !pItemDef )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Use item request for %s, but item %llu has no item definition.\n", 
				steamIDOwner.Render(), pItem->GetItemID() );
			SendResponseMessage( steamIDOwner, k_EGCMsgUseItemResponse_ServerError );
			return false;
		}

		const CEconTool_Gift *pEconToolGift = pItemDef->GetTypedEconTool<CEconTool_Gift>();
		if ( !pEconToolGift )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Use item request for %s, but item def %u is not a valid CEconTool_Gift.\n", 
				steamIDOwner.Render(), pItemDef->GetDefinitionIndex() );
			SendResponseMessage( steamIDOwner, k_EGCMsgUseItemResponse_ServerError );
			return false;
		}

		const char			 *pszLootList		= pEconToolGift->GetLootListName();
		const int			  iMaxRecipients	= pEconToolGift->GetMaxRecipients();
		const EGiftTargetRule eTargetRule		= pEconToolGift->GetTargetRule();

		// allow self-targeted gifts to be used when we're the only target (or we're offline) but not
		// normal gifts
		const CSteamID gameServerID = pUserSessionOwner->GetSteamIDGS();
		CGCGSSession *pGameSession = GGCGameBase()->FindGSSession( gameServerID );
		if ( eTargetRule != kGiftTargetRule_OnlySelf && (!pGameSession || pGameSession->GetUserCount() <= 1) )
		{
			// cannot gift when no one else is in the server
			SendResponseMessage( steamIDOwner, k_EGCMsgUseItemResponse_GiftNoOtherPlayers );
			return false;
		}

		const CEconLootListDefinition* pLootList = pszLootList != NULL ? GetItemSchema()->GetLootListByName( pszLootList ) : NULL;
		if ( pLootList == NULL )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Use item request for %s, but item def %u has no specified loot_list in it's tool usage kv.\n", 
				steamIDOwner.Render(), pItemDef->GetDefinitionIndex() );
			SendResponseMessage( steamIDOwner, k_EGCMsgUseItemResponse_ServerError );
			return false;
		}
		
		if ( iMaxRecipients <= 0 )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Use item request for %s, but item def %u has no max_recipients in it's tool usage kv.\n", 
				steamIDOwner.Render(), pItemDef->GetDefinitionIndex() );
			SendResponseMessage( steamIDOwner, k_EGCMsgUseItemResponse_ServerError );
			return false;
		}

		// which clients will we send a message to about the gift being opened? this will probably be
		// "everyone on the game server" or "the dude who opened it" depending on whether the opener
		// is online or not
		CUtlVector< CSteamID > vecListeningClients;

		// collect all the players on the server that match our restriction and those that we reject
		CUtlVector< CSteamID > vecGiftRecipients;
		CUtlVector< CSteamID > vecGiftRecipientRejects;

		if ( pGameSession )
		{
			for ( int i = 0; i < pGameSession->GetUserCount(); ++i )
			{
				const CSteamID &steamID = pGameSession->GetUserID( i );

				// always add everyone we know of on the server to the listen of people to notify about
				// the gift event, even if they don't meet the gift recipient criteria
				vecListeningClients.AddToTail( steamID );

				// should we consider this player a potential build target?
				if ( (steamID == steamIDOwner) == (eTargetRule == kGiftTargetRule_OnlySelf) )
				{
					vecGiftRecipients.AddToTail( steamID );
				}
				else
				{
					vecGiftRecipientRejects.AddToTail( steamID );
				}
			}

			// our client will have sent up a message saying who they see on the server -- we make sure that
			// all of those players are our potential gift targets; this fixes a problem where the GC would bounce
			// and players would use a gift but other someone else on the server wouldn't have a GC connection yet
			// and so they'd silently fail to get a gift
			//
			// specifically, we don't let the client be authoritative on who gets the gifts, but we say that if
			// we on the GC don't see someone that the client *does*, we abort this attempt
			for ( int iClientID = 0; iClientID < msg.Body().gift__potential_targets_size(); iClientID++ )
			{
				const CSteamID targetSteamID( msg.Body().gift__potential_targets(iClientID), GCSDK::GGCHost()->GetUniverse(), k_EAccountTypeIndividual );

				if ( !vecGiftRecipients.HasElement( targetSteamID ) &&
					 !vecGiftRecipientRejects.HasElement( targetSteamID ) )
				{
					SendResponseMessage( steamIDOwner, k_EGCMsgUseItemResponse_ServerError );
					return false;
				}
			}

			// make sure that we always send the notifications to the guy who used the gift, even
			// if he wasn't a potential target
			if ( !vecListeningClients.HasElement( steamIDOwner ) )
			{
				vecListeningClients.AddToTail( steamIDOwner );
			}
		}
		// ...or, if we aren't on a server, add ourself and only ourself
		else
		{
			if ( eTargetRule == kGiftTargetRule_OnlySelf )
			{
				// note that we don't add ourself as a notification target if we're opening a gift offline -- we're
				// offline so we know we just opened it
				vecGiftRecipients.AddToTail( steamIDOwner );
			}
		}

		// if we failed to find anyone to target, we fail to use the item
		if ( vecGiftRecipients.Count() == 0 )
		{
			return false;
		}

		if ( iMaxRecipients == 1 )
		{
			// remove all except one
			int idx = RandomInt( 0, vecGiftRecipients.Count() - 1 );
			CSteamID steamID = vecGiftRecipients[idx];
			vecGiftRecipients.RemoveAll();
			vecGiftRecipients.AddToTail( steamID );
		}
		else
		{
			while ( vecGiftRecipients.Count() > iMaxRecipients )
			{
				int idx = RandomInt( 0, vecGiftRecipients.Count() - 1 );
				vecGiftRecipients.FastRemove( idx );
			}
		}

		// start building the message
		m_GCMsgResponse = new GCSDK::CGCMsg<MsgGCGiftedItems_t>( k_EMsgGCGiftedItems );
		m_GCMsgResponse->Body().m_ulGifterSteamID = steamIDOwner.ConvertToUint64();
		m_GCMsgResponse->Body().m_bRandomPerson = iMaxRecipients == 1;

		static CSchemaAttributeDefHandle pAttr_GifterAccountID( "gifter account id" );
		static CSchemaAttributeDefHandle pAttr_EventDate( "event date" );

		// for each recipient
		for ( int i = 0; i < vecGiftRecipients.Count(); ++i )
		{
			const CSteamID &steamID = vecGiftRecipients[i];
			CEconUserSession *pUserSession = GGCGameBase()->FindEconUserSession( steamID );
			if ( pUserSession == NULL )
			{
				// user may have logged out, in which case we abort and cause the gift grant to fail
				SendResponseMessage( steamIDOwner, k_EGCMsgUseItemResponse_ServerError );
				return false;
			}
			++m_GCMsgResponse->Body().m_unNumGiftRecipients;
			m_GCMsgResponse->AddUint64Data( steamID.ConvertToUint64() );

			// should this item have "gifted by so-and-so" attributes? this is the default behavior for
			// any gift given to anyone else, but gifts we open ourselves (ie., a package) aren't really
			// gifts as far as the player is concerned
			const bool bShouldUseGiftedByAttributes = steamID != steamIDOwner;

			// create all the items
			CUtlVector<CEconItem *> vecAddedItems;
			if ( !pLootList->GenerateSingleRollRandomItems( pUserSession->GetEconGameAccount(), pUserSession->GetEconSOCache(), &vecAddedItems ) )
				return false;

			// finalize newly-created items
			FOR_EACH_VEC( vecAddedItems, k )
			{
				CEconItem *pNewItem = vecAddedItems[k];
				if ( pNewItem )
				{
					pNewItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_GIFTED ) );
					pNewItem->SetOrigin( kEconItemOrigin_Gifted );
					if ( bShouldUseGiftedByAttributes )
					{
						pNewItem->AddOrSetCustomIntAttribute( pAttr_GifterAccountID->GetDefinitionIndex(), steamIDOwner.GetAccountID() );
						pNewItem->AddOrSetCustomIntAttribute( pAttr_EventDate->GetDefinitionIndex(), CRTime::RTime32TimeCur() );
					}
					pNewItem->SetAccountID( steamID.GetAccountID() );
				}
			}

			// add each item to the transaction
			// we do this in a second step, because of the yield and we want to make sure we aren't holding onto anything in the
			// the recipient's user session
			FOR_EACH_VEC( vecAddedItems, j )
			{
				CEconItem *pNewItem = vecAddedItems[j];				
				if ( pNewItem->BYieldingAddInsertToTransaction( sqlAccess ) == false )
				{
					return false;
				}
				// add audit record for adding the item "from" the gifter
				YieldingAddAuditRecord( &sqlAccess, pNewItem, steamID.GetAccountID(), k_EItemActionAwardGift_Receiver, steamIDOwner.GetAccountID() );
				// add audit record so we can go from gifter to giftee
				YieldingAddAuditRecord( &sqlAccess, pNewItem, steamIDOwner.GetAccountID(), k_EItemActionAwardGift_Giver, steamID.GetAccountID() );
			}

			// we've added these items
			m_vecAddedItems.AddVectorToTail( vecAddedItems );

			// should we send a special message to the dude that opened us?
			if ( steamID == steamIDOwner )
			{
				m_ItemsGrantedNotificationRecipient = steamID;
			}
		}

		// how many gifts did this user just give out, ignoring anything he gave himself?
		m_iGiftsDistributedCredit = eTargetRule == kGiftTargetRule_OnlySelf
								  ? 0
								  : vecGiftRecipients.Count();

		// we update our tally here so that it's a part of the same transaction as the gifts themselves
		GGCEcon()->BYieldingIncrementPeriodicScore( sqlAccess,
													steamIDOwner.GetAccountID(),
													kPeriodicScoreEvent_GiftsDistributed,
													m_iGiftsDistributedCredit );

		// holy crap we made it this far and nothing went wrong! copy some state over so we can notify everyone on success
		// if the transaction commits
		//
		// we only queue up listening clients for the case when we gave the gift to other people -- we know that we opened
		// it because we just pushed those buttons and no-one else particularly cares
		if ( eTargetRule != kGiftTargetRule_OnlySelf )
		{
			m_vecNotifyListeningClients = vecListeningClients;
		}

		return true;
	}

	virtual void YieldingOnTransactionSuccess( const CSteamID &steamIDOwner )
	{
		Assert( m_GCMsgResponse );

		// should we send a special message to the dude that opened us?
		if ( m_ItemsGrantedNotificationRecipient.IsValid() )
		{
			SendResponseMessage( m_ItemsGrantedNotificationRecipient, k_EGCMsgUseItemResponse_ItemUsed_ItemsGranted );
		}
		
		// send the message to everyone on the game server
		if ( m_GCMsgResponse )
		{
			FOR_EACH_VEC( m_vecNotifyListeningClients, i )
			{
				GGCGameBase()->BSendGCMsgToClient( m_vecNotifyListeningClients[i], *m_GCMsgResponse );
			}
		}

		// notify the (game-specific!) user session that this guy gave out a certain number of gifts -- note that
		// we don't support failure after this point because we don't have a way of rolling back this step
		if ( m_iGiftsDistributedCredit > 0 )
		{
			CEconUserSession *pUserSessionOwner = GGCGameBase()->FindEconUserSession( steamIDOwner );

			// we don't expect to ever have a successful transaction if we didn't have a user sessin above
			Assert( pUserSessionOwner );
			if ( pUserSessionOwner )
			{
				pUserSessionOwner->NotifyGiftsDistributed( m_iGiftsDistributedCredit );
			}
		}
	}

private:
	// data built up during the gift that'll be used if we successfully commit
	CSteamID m_ItemsGrantedNotificationRecipient;
	CUtlVector< CSteamID > m_vecNotifyListeningClients;
	GCSDK::CGCMsg<MsgGCGiftedItems_t> *m_GCMsgResponse;
	int m_iGiftsDistributedCredit;
};


class CGCEconClaimCode : public CGCEconConsumableBehavior
{
public:
	virtual bool YieldingUseItem( const CSteamID &steamIDOwner, GCSDK::CSharedObjectTransaction &transaction, GCSDK::CProtoBufMsg<CMsgUseItem>& msg, CEconItem *pItem )
	{
		GCSDK::CGCSharedObjectCache *pSOCache = GGCGameBase()->YieldingGetLockedSOCache( steamIDOwner );
		if ( pSOCache == NULL )
		{
			return false;
		}

		const CEconItemDefinition *pItemDef = pItem->GetItemDefinition();
		if ( !pItemDef )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Use item request for %s, but item %llu has no item definition.\n", 
				steamIDOwner.Render(), pItem->GetItemID() );
			SendResponseMessage( steamIDOwner, k_EGCMsgUseItemResponse_ServerError );
			return false;
		}

		// Fetch a new key and update the record to be used
		CSQLAccess sqlAccessCC; // this is NOT the one we use to write the new item. That's in the transaction param
		const char *pchUpdate =	"UPDATE TOP(1) ClaimCode"
			" SET Used=1"
			" OUTPUT Deleted.Code"
			" WHERE CodeType=? AND Used=0";

		sqlAccessCC.AddBindParam( pItemDef->GetDefinitionIndex() );

		if ( !sqlAccessCC.BYieldingExecute( FILE_AND_LINE, pchUpdate ) )
		{
			EmitWarning( SPEW_GC, 3, "GrantClaimCode - ERROR: Timeout grabbing new key from DB\n" );
			return false;
		}

		if( sqlAccessCC.GetResultSetCount() != 1 )
		{
			EmitWarning( SPEW_GC, 3, "GrantClaimCode - ERROR: Incorrect number of results\n" );
			return false;
		}

		if( sqlAccessCC.GetResultSetRowCount( 0 ) != 1 )
		{
			static bool s_bAlreadyAlerted = false;
			if( !s_bAlreadyAlerted )
			{
				s_bAlreadyAlerted = true;
				GGCGameBase()->PostAlert( k_EAlertTypeReport, true, CFmtStr( "Out of claim codes for %s!", pItemDef->GetDefinitionName() ), NULL, true );
			}
			return false;
		}

		CSQLRecord record = sqlAccessCC.GetResultRecord( 0, 0 );
		CFmtStr1024 sCode;
		record.BGetStringValue( 0, &sCode );

		CEconClaimCode *pClaimCode = new CEconClaimCode();
		pClaimCode->Obj().set_account_id(  steamIDOwner.GetAccountID() );
		pClaimCode->Obj().set_code_type( pItemDef->GetDefinitionIndex() );
		pClaimCode->Obj().set_time_acquired( CRTime::RTime32TimeCur() );
		pClaimCode->Obj().set_code( sCode );
		m_pClaimCode = pClaimCode;

		return transaction.BAddNewObject( pSOCache, pClaimCode );
	}

	virtual void SendResponseMessage( const CSteamID &steamIDOwner, EGCMsgUseItemResponse eResponse )
	{
		if ( m_pClaimCode )
		{
			CUtlString redemptionURL;
			if ( BBuildRedemptionURL( m_pClaimCode, redemptionURL ) )
			{
				GCSDK::CGCMsg<MsgGCUsedClaimCodeItem_t> msg_claim_code_url( k_EMsgGCUsedClaimCodeItem );
				msg_claim_code_url.AddStrData( redemptionURL.Get() );
				GGCGameBase()->BSendGCMsgToClient( steamIDOwner.ConvertToUint64(), msg_claim_code_url );
			}
		}
	}

private:
	CEconClaimCode *m_pClaimCode;
};

class CGCEconBackpackExpander : public CGCEconConsumableBehavior
{
public:
	virtual bool YieldingUseItem( const CSteamID &steamIDOwner, GCSDK::CSharedObjectTransaction &transaction, GCSDK::CProtoBufMsg<CMsgUseItem>& msg, CEconItem *pItem )
	{
		// Expands the backpack by the number of slots specified in the item.
		CEconSharedObjectCache *pCache = (CEconSharedObjectCache *)GGCGameBase()->YieldingGetLockedSOCache( steamIDOwner );
		if ( pCache == NULL )
		{
			return false;
		}

		const CEconItemDefinition *pItemDef = pItem->GetItemDefinition();
		if ( !pItemDef )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Use item request for %s, but item %llu has no item definition.\n", 
				steamIDOwner.Render(), pItem->GetItemID() );
			SendResponseMessage( steamIDOwner, k_EGCMsgUseItemResponse_ServerError );
			return false;
		}

		const CEconTool_BackpackExpander *pEconToolBackpackExpander = pItemDef->GetTypedEconTool<CEconTool_BackpackExpander>();
		if ( !pEconToolBackpackExpander )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Use item request for %s, but item def %u does not have a CEconTool_BackpackExpander.\n", 
				steamIDOwner.Render(), pItemDef->GetDefinitionIndex() );
			SendResponseMessage( steamIDOwner, k_EGCMsgUseItemResponse_ServerError );
			return false;
		}

		uint32 unExtraSlots = pEconToolBackpackExpander->GetBackpackSlots();
		if ( unExtraSlots <= 0 )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Use item request for %s, but item def %u has an invalid number of specified backpack slots: %u.\n", 
				steamIDOwner.Render(), pItemDef->GetDefinitionIndex(), unExtraSlots );
			SendResponseMessage( steamIDOwner, k_EGCMsgUseItemResponse_ServerError );
			return false;
		}

		CEconGameAccount *pGameAccount = pCache->GetGameAccount();
		CEconGameAccountClient *pGameAccountClient = pCache->GetGameAccountClient();
		if ( !pGameAccount )
			return false;
		if( !pGameAccountClient )
			return false;

		uint32 unNewAdditionalSlots = pGameAccountClient->Obj().additional_backpack_slots() + unExtraSlots;
		uint32 unNewSize = ( DEFAULT_NUM_BACKPACK_SLOTS + unNewAdditionalSlots );
		if ( unNewSize > MAX_NUM_BACKPACK_SLOTS )
		{
			return false;
		}
		pGameAccountClient->Obj().set_additional_backpack_slots( unNewAdditionalSlots );

		// don't add this item to the transaction because it doesn't write to the DB
		pCache->DirtyObjectField( pGameAccountClient, CSOEconGameAccountClient::kAdditionalBackpackSlotsFieldNumber );

		transaction.AddManagedObject( pCache, pGameAccount );
		pGameAccount->Obj().m_unAdditionalBackpackSlots = unNewAdditionalSlots;
		transaction.BModifiedObject( pGameAccount, CSchGameAccount::k_iField_unAdditionalBackpackSlots );

		return true;
	}
};

//-----------------------------------------------------------------------------
// Collection Redemption
//-----------------------------------------------------------------------------

class CGCEconCollectionRedemption : public CGCEconConsumableBehavior
{
public:
	virtual bool YieldingUseItem( const CSteamID &steamIDOwner, GCSDK::CSharedObjectTransaction &transaction, GCSDK::CProtoBufMsg<CMsgUseItem>& msg, CEconItem *pItem )
	{
		Assert( pItem );

		CSQLAccess& sqlAccess = transaction.GetSQLAccess();

		// The user is redeeming a collection.
		// We want to add the reward object to their inventory by adding it to m_vecAddedItems.

		const CEconItemDefinition *pItemDef = pItem->GetItemDefinition();
		if ( !pItemDef )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Use item request for %s, but item %llu has no item definition.\n", 
				steamIDOwner.Render(), pItem->GetItemID() );
			SendResponseMessage( steamIDOwner, k_EGCMsgUseItemResponse_ServerError );
			return false;
		}

		CEconItemAttributeDefinition* pRewardAttribDef = GetItemSchema()->GetAttributeDefinitionByName( "collection reward id" );
		if ( !pRewardAttribDef )
			return false;

		float flValue = 0;
		bool bHasReward = pItemDef->HasStaticAttribute( pRewardAttribDef->GetDefinitionIndex(), &flValue );
		if ( !bHasReward )
			return false;
		int iRewardId = (int) flValue;

		CEconItem* pRewardItem = GEconManager()->GetItemFactory().CreateSpecificItem( GGCGameBase()->FindEconUserSession( steamIDOwner )->GetEconGameAccount(), iRewardId );
		if ( !pRewardItem )
			return false;

		pRewardItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_COLLECTION_REWARD ) );
		pRewardItem->SetOrigin( kEconItemOrigin_CollectionReward );
		pRewardItem->SetAccountID( steamIDOwner.GetAccountID() );
		m_vecAddedItems.AddToTail( pRewardItem );

		if ( pRewardItem->BYieldingAddInsertToTransaction( sqlAccess ) == false )
			return false;

		YieldingAddAuditRecord( &sqlAccess, pRewardItem, steamIDOwner.GetAccountID(), k_EItemActionCollectItem_RedeemReward, steamIDOwner.GetAccountID() );
		// Need to add an audit record for the tool linking it to this? But the tool has already been removed by this point?

		return true;
	}
};

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
class CGCEconDuelingMinigame : public CGCEconConsumableBehavior
{
public:
	void DuelMiniGame_Challenge( const CSteamID &steamIDInitiator, const CSteamID &steamIDTarget, CEconItem *pItem, uint8 usPlayerClass );
	virtual bool RequiresConfirmation( const CSteamID &steamIDOwner, GCSDK::CProtoBufMsg<CMsgUseItem>& msg, CEconItem *pItem, const CEconItemDefinition *pItemDef );
	virtual bool YieldingUseItem( const CSteamID &steamIDOwner, GCSDK::CSharedObjectTransaction &transaction, GCSDK::CProtoBufMsg<CMsgUseItem>& msg, CEconItem *pItem );
};

//-----------------------------------------------------------------------------
// Send a duel canceled message to the message recipient
//-----------------------------------------------------------------------------
bool CGCEconDuelingMinigame::RequiresConfirmation( const CSteamID &steamIDOwner, CProtoBufMsg<CMsgUseItem>& msg, CEconItem *pItem, const CEconItemDefinition *pItemDef )
{
	if ( msg.Body().has_duel__class_lock() )
	{
		DuelMiniGame_Challenge( steamIDOwner, CSteamID( msg.Body().target_steam_id() ), pItem, msg.Body().duel__class_lock() );
		return true;
	}

	return false;
}

bool BYieldingHandleDuelResponse( class CTFGSSession *pTFGameSession, const CSteamID &steamIDInitiator, const CSteamID &steamIDTarget, bool bAccepted, uint8 usPlayerClass )
{
#ifndef TF_GC_DLL
	Assert( !"BYieldingHandleDuelResponse() is unimplemented for non-TF GCs!" );
#else
	const duel_minigame_t *pDuel = pTFGameSession->Duel_GetExisting( steamIDInitiator, steamIDTarget );
	if ( pDuel == NULL )
	{
		return false;
	}

	// ignore
	if ( pDuel->m_bStarted == true )
	{
		GCSDK::EmitError( GCSDK::SPEW_GC, "Received message from %s to accept a duel that has already been started!\n",
			steamIDTarget.Render() );
		return true;
	}

	// initiator still logged in?
	CEconUserSession *pUserSessionInitiator = GGCEcon()->YieldingGetLockedEconUserSession( steamIDInitiator );
	if ( pUserSessionInitiator == NULL )
	{
		return false;
	}

	// find the item that initiated the duel
	CEconItem soIndex;
	soIndex.SetItemID( pDuel->m_iAssociatedItemID );
	CEconItem *pItem = (CEconItem *)pUserSessionInitiator->GetSOCache()->FindSharedObject( soIndex );
	if ( pItem == NULL )
	{
		return false;
	}

	GCSDK::CGCMsg<MsgGC_Duel_Response_t> msg_response( k_EMsgGC_Duel_Response );
	msg_response.Body().m_ulInitiatorSteamID = steamIDInitiator.ConvertToUint64();
	msg_response.Body().m_ulTargetSteamID = steamIDTarget.ConvertToUint64();
	msg_response.Body().m_bAccepted = bAccepted;
	msg_response.Body().m_usAsPlayerClass = usPlayerClass;

	// if not accepted, let everyone know
	if ( bAccepted == false )
	{
		pTFGameSession->Duel_Remove( steamIDInitiator, steamIDTarget );
		GGCEcon()->BSendGCMsgToClient( pTFGameSession->GetSteamID(), msg_response );
		for ( int i = 0; i < pTFGameSession->GetUserCount(); ++i )
		{
			const CSteamID &steamID = pTFGameSession->GetUserID( i );
			GGCEcon()->BSendGCMsgToClient( steamID, msg_response );
		}
		return true;
	}

	// mark in-use, so it cannot be deleted
	pItem->SetInUse( true );
	pUserSessionInitiator->GetSOCache()->SendNetworkUpdates( pItem );

	// okay, start the duel!
	pTFGameSession->Duel_Start( steamIDInitiator, steamIDTarget );

	// remove any unstarted duel requests for the initiator and the target (so they don't try to accept them)
	pTFGameSession->Duel_RemoveRequests( steamIDInitiator );
	pTFGameSession->Duel_RemoveRequests( steamIDTarget );

	// notify game server and all players that the duel has started
	GGCEcon()->BSendGCMsgToClient( pTFGameSession->GetSteamID(), msg_response );
	for ( int i = 0; i < pTFGameSession->GetUserCount(); ++i )
	{
		const CSteamID &steamID = pTFGameSession->GetUserID( i );
		GGCEcon()->BSendGCMsgToClient( steamID, msg_response );
	}
#endif // !defined( TF_GC_DLL )
	return true;
}

void CGCEconDuelingMinigame::DuelMiniGame_Challenge( const CSteamID &steamIDInitiator, const CSteamID &steamIDTarget, CEconItem *pItem, uint8 usPlayerClass )
{
#ifndef TF_GC_DLL
	Assert( !"CGCEconDuelingMinigame::DuelMiniGame_Challenge() is unimplemented for non-TF GCs!" );
#else
	CTFUserSession *pUserSessionOwner = GGCTF()->FindTFUserSession( steamIDInitiator );
	if ( pUserSessionOwner == NULL )
	{
		return;
	}

	const CSteamID gameServerID = pUserSessionOwner->GetSteamIDGS();
	CTFGSSession *pTFGameSession = GGCTF()->FindTFGSSession( gameServerID );
	if ( pTFGameSession == NULL )
	{
		return;
	}

	// if initiator already has a duel request out there or is in a started duel, ignore
	if ( pTFGameSession->Duel_HasInitiatedDuelRequest( steamIDInitiator ) ||
		 pTFGameSession->Duel_IsInADuel( steamIDInitiator ) )
	{
		GCSDK::CGCMsg<MsgGC_Duel_Status_t> msg_response( k_EMsgGC_Duel_Status );
		msg_response.Body().m_usStatus = kDuel_Status_AlreadyInDuel_Inititator;
		msg_response.Body().m_ulInitiatorSteamID = steamIDInitiator.ConvertToUint64();
		msg_response.Body().m_ulTargetSteamID = steamIDTarget.ConvertToUint64();
		GGCEcon()->BSendGCMsgToClient( steamIDInitiator, msg_response );
		return;
	}
	// can the initiator duel?
	if ( !pUserSessionOwner->BCanDuel() )	
	{
		GCSDK::CGCMsg<MsgGC_Duel_Status_t> msg_response( k_EMsgGC_Duel_Status );
		msg_response.Body().m_usStatus = kDuel_Status_DuelBanned_Initiator;
		msg_response.Body().m_ulInitiatorSteamID = steamIDInitiator.ConvertToUint64();
		msg_response.Body().m_ulTargetSteamID = steamIDTarget.ConvertToUint64();
		GGCEcon()->BSendGCMsgToClient( steamIDInitiator, msg_response );
		return;
	}

	// if the target is in a duel that has started, ignore
	if ( pTFGameSession->Duel_IsInADuel( steamIDTarget ) )
	{
		GCSDK::CGCMsg<MsgGC_Duel_Status_t> msg_response( k_EMsgGC_Duel_Status );
		msg_response.Body().m_usStatus = kDuel_Status_AlreadyInDuel_Target;
		msg_response.Body().m_ulInitiatorSteamID = steamIDInitiator.ConvertToUint64();
		msg_response.Body().m_ulTargetSteamID = steamIDTarget.ConvertToUint64();
		GGCEcon()->BSendGCMsgToClient( steamIDInitiator, msg_response );
		return;
	}
	// can the target duel?
	CTFUserSession *pUserSessionTarget = GGCTF()->FindTFUserSession( steamIDTarget );
	if ( pUserSessionTarget && !pUserSessionTarget->BCanDuel() )
	{
		GCSDK::CGCMsg<MsgGC_Duel_Status_t> msg_response( k_EMsgGC_Duel_Status );
		msg_response.Body().m_usStatus = kDuel_Status_DuelBanned_Target;
		msg_response.Body().m_ulInitiatorSteamID = steamIDInitiator.ConvertToUint64();
		msg_response.Body().m_ulTargetSteamID = steamIDTarget.ConvertToUint64();
		GGCEcon()->BSendGCMsgToClient( steamIDInitiator, msg_response );
		return;
	}

	// target has already asked this initiator to duel, auto-accept
	CSteamID steamIDTarget2;
	uint8 usPlayerClass2;
	if ( pTFGameSession->Duel_HasInitiatedDuelRequest( steamIDTarget, &steamIDTarget2, &usPlayerClass2 ) )
	{
		if ( steamIDTarget2 == steamIDInitiator && usPlayerClass == usPlayerClass2 )
		{
			BYieldingHandleDuelResponse( pTFGameSession, steamIDTarget, steamIDInitiator, true, usPlayerClass );
			return;
		}
	}

	// record that we have a duel request from the initiator to the target
	pTFGameSession->Duel_Add( steamIDInitiator, steamIDTarget, pItem->GetItemID(), usPlayerClass );

	// build message and notify the game server and all players that a duel challenge has been given
	GCSDK::CGCMsg<MsgGC_Duel_Request_t> msg( k_EMsgGC_Duel_Request );
	msg.Body().m_ulInitiatorSteamID = steamIDInitiator.ConvertToUint64();
	msg.Body().m_ulTargetSteamID = steamIDTarget.ConvertToUint64();
	msg.Body().m_usAsPlayerClass = usPlayerClass;
	GGCEcon()->BSendGCMsgToClient( gameServerID, msg );
	for ( int i = 0; i < pTFGameSession->GetUserCount(); ++i )
	{
		const CSteamID &steamID = pTFGameSession->GetUserID( i );
		GGCEcon()->BSendGCMsgToClient( steamID, msg );
	}
#endif // !defined( TF_GC_DLL )
}

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
class CGCEconWeddingRing : public CGCEconConsumableBehavior
{
public:
	CGCEconWeddingRing() : m_pGCMsgResponse( NULL ) { }
	~CGCEconWeddingRing() { delete m_pGCMsgResponse; }

	virtual bool YieldingUseItem( const CSteamID &steamIDOwner, GCSDK::CSharedObjectTransaction &transaction, GCSDK::CProtoBufMsg<CMsgUseItem>& msg, CEconItem *pItem )
	{
		Assert( pItem );
		Assert( pItem->GetAccountID() == steamIDOwner.GetAccountID() );

		// Make sure this item is the type of item we think it is.
		if ( !pItem->GetItemDefinition() || !pItem->GetItemDefinition()->GetTypedEconTool<CEconTool_WeddingRing>() )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "CGCEconWeddingRing: non-CEconTool_WeddingRing attempting to execute inside item for %s, using item id %llu.\n", steamIDOwner.Render(), pItem->GetItemID() );
			return false;
		}

		// Sanity check public.
		if ( pItem->GetQuantity() != 1 && GGCHost()->GetUniverse() == k_EUniversePublic )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "CGCEconWeddingRing: item id %llu (owner %s) has an invalid quantity %i.\n", pItem->GetItemID(), steamIDOwner.Render(), pItem->GetQuantity() );
			return false;
		}

		// Make sure this item has been gifted by someone. We could get in here without this
		// being a valid account if someone is forging messages to the GC.
		static CSchemaAttributeDefHandle pAttrDef_GifterAccountID( "gifter account id" );

		uint32 unAccountID;
		if ( !pItem->FindAttribute( pAttrDef_GifterAccountID, &unAccountID ) )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "CGCEconWeddingRing: attempt to use ring without valid gifter account ID for %s, using item id %llu.\n", steamIDOwner.Render(), pItem->GetItemID() );
			return false;
		}

		// Try to load the persona name of the account who owns the ring.
		GCSDK::CAccountDetails *pOwnerAccountDetails = GGCGameBase()->YieldingGetAccountDetails( steamIDOwner );
		const char *pOwnerPersonaName = pOwnerAccountDetails ? pOwnerAccountDetails->GetPersonaName() : NULL;

		if ( !pOwnerPersonaName )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "CGCEconWeddingRing: unable to load persona name for owner %s, using item id %llu.\n", steamIDOwner.Render(), pItem->GetItemID() );
			return false;
		}

		// Try to load the persona name of the account who gifted us the ring.
		CSteamID gifterSteamID( unAccountID, GCSDK::GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		GCSDK::CAccountDetails *pGifterAccountDetails = GGCGameBase()->YieldingGetAccountDetails( gifterSteamID );
		const char *pGifterPersonaName = pGifterAccountDetails ? pGifterAccountDetails->GetPersonaName() : NULL;

		if ( !pGifterPersonaName )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "CGCEconWeddingRing: unable to load persona name for gifter %s, using item id %llu.\n", gifterSteamID.Render(), pItem->GetItemID() );
			return false;
		}

		// Grant the new rings to both people involved in this transaction.
		static CSchemaItemDefHandle pItemDef_RewardWearableRing( "Something Special For Someone Special (Wearable)" );
		if ( !pItemDef_RewardWearableRing )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "CGCEconWeddingRing: could not find reward wearable item definition.\n", gifterSteamID.Render(), pItem->GetItemID() );
			return false;
		}

		// ...
		static CSchemaAttributeDefHandle pAttrDef_WeddingAccountID1( "accepted wedding ring account id 1" );
		static CSchemaAttributeDefHandle pAttrDef_WeddingAccountID2( "accepted wedding ring account id 2" );

		if ( !pAttrDef_WeddingAccountID1 || !pAttrDef_WeddingAccountID2 )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "CGCEconWeddingRing: unable to find definition for wedding ring account attributes.\n" );
			return false;
		}

		// We expect to have locked our user session outside this call in the parent "you used a
		// consumable" code.
		CEconUserSession *pUserSession = GGCEcon()->FindEconUserSession( steamIDOwner );
		Assert( pUserSession );
		Assert( GGCBase()->IsSteamIDLockedByJob( steamIDOwner, &GJobCur() ) );

		// Copy across our previous properties, including inventory position! We don't want this to
		// seem to the user like a new item. We then swap out the item definition index so it acts
		// like a wearable instead of a tool.
		CEconItem *pReceiverRing = new CEconItem();
		*pReceiverRing = *pItem;
		pReceiverRing->SetItemID( GEconManager()->GetItemFactory().GetNextID() );
		pReceiverRing->SetDefinitionIndex( pItemDef_RewardWearableRing->GetDefinitionIndex() );

		// Remove the gifted attribute and replace it with our two special "celebrating the union of
		// 'so-and-so'" attributes. These are split into two because we only support one account ID
		// per attribute instance.
		pReceiverRing->RemoveCustomAttribute( pAttrDef_GifterAccountID->GetDefinitionIndex() );

		pReceiverRing->AddOrSetCustomIntAttribute( pAttrDef_WeddingAccountID1->GetDefinitionIndex(), unAccountID );					// gifter account ID
		pReceiverRing->AddOrSetCustomIntAttribute( pAttrDef_WeddingAccountID2->GetDefinitionIndex(), steamIDOwner.GetAccountID() );	// accepter account ID

		// Now copy *that* item and give a new version to the person who did the original gifting. This
		// way both parties involved will get matching rings.
		CEconItem *pProposerRing = new CEconItem();
		*pProposerRing = *pReceiverRing;
		pProposerRing->SetItemID( GEconManager()->GetItemFactory().GetNextID() );
		pProposerRing->SetAccountID( unAccountID );
		pProposerRing->SetInventoryToken( GetUnacknowledgedPositionFor(UNACK_ITEM_GIFTED) );	// show up as a "gift" -- doesn't affect item origin

		if ( !pUserSession->BYieldingAddRemoveItemToTransaction( &transaction.GetSQLAccess(), pItem, k_EItemActionWeddingRing_Remove, 0 ) ||
			 !pUserSession->BYieldingAddItemToTransaction( &transaction.GetSQLAccess(), pReceiverRing, k_EItemActionWeddingRing_Add, 0 ) || 
			 !pUserSession->BYieldingAddItemToTransaction( &transaction.GetSQLAccess(), pProposerRing, k_EItemActionWeddingRing_Add, 0 ) )
		{
			delete pProposerRing;
			delete pReceiverRing;

			GCSDK::EmitError( GCSDK::SPEW_GC, "CGCEconWeddingRing: could not add item modifications to transaction for %s, using item id %llu.\n", steamIDOwner.Render(), pItem->GetItemID() );
			return false;
		}

		m_vecAddedItems.AddToTail( pReceiverRing );
		m_vecAddedItems.AddToTail( pProposerRing );

		// Build our spam-to-clients message.
		m_pGCMsgResponse = new GCSDK::CProtoBufMsg<CMsgGCClientDisplayNotification>( k_EMsgGCClientDisplayNotification );
		m_pGCMsgResponse->Body().set_notification_title_localization_key( "#TF_WeddingRing_ClientMessageTitle" );
		m_pGCMsgResponse->Body().set_notification_body_localization_key( "#TF_WeddingRing_ClientMessageBody" );

		// Add the user-customizable strings: the persona names for the two accounts and the name of the ring item.
		m_pGCMsgResponse->Body().add_body_substring_keys( "gifter_name" );
		m_pGCMsgResponse->Body().add_body_substring_values( pGifterPersonaName );

		m_pGCMsgResponse->Body().add_body_substring_keys( "receiver_name" );
		m_pGCMsgResponse->Body().add_body_substring_values( pOwnerPersonaName );

		// Only send down the name string if we have one. If we don't have one, we want to localize the default item
		// name into the language the client doing the display is using, not the language the GC is using.
		m_pGCMsgResponse->Body().add_body_substring_keys( "ring_name" );
		m_pGCMsgResponse->Body().add_body_substring_values( pItem->GetCustomName() ? pItem->GetCustomName() : pItem->GetItemDefinition()->GetItemBaseName() );

		// Success!
		return true;
	}

	virtual void YieldingOnTransactionSuccess( const CSteamID &steamIDOwner )
	{
		Assert( m_pGCMsgResponse );

		// Everything worked! Tell the entire world so they can celebrate!
		GGCGameBase()->BroadcastMsgToAllUserClients( m_pGCMsgResponse );

		// The GC will handle the deletion of the message once it has finished broadcasting. We set it to NULL
		// here to avoid the memory getting freed in the destructor for this behavior.
		m_pGCMsgResponse = NULL;
	}

private:
	GCSDK::CProtoBufMsg<CMsgGCClientDisplayNotification> *m_pGCMsgResponse;
};

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
bool CGCEconDuelingMinigame::YieldingUseItem( const CSteamID &steamIDOwner, GCSDK::CSharedObjectTransaction &transaction, GCSDK::CProtoBufMsg<CMsgUseItem>& msg, CEconItem *pItem )
{
	return false;
}

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
CGCEconConsumableBehavior *IEconTool::CreateGCConsumableBehavior() const
{
	return new CGCEconConsumableBehavior;
}
//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
CGCEconConsumableBehavior *CEconTool_DuelingMinigame::CreateGCConsumableBehavior() const
{
	return new CGCEconConsumableBehavior;
}

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
CGCEconConsumableBehavior *CEconTool_WrappedGift::CreateGCConsumableBehavior() const
{
	return new CGCEconWrappedGift;
}

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
CGCEconConsumableBehavior *CEconTool_WeddingRing::CreateGCConsumableBehavior() const
{
	return new CGCEconWeddingRing;
}

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
CGCEconConsumableBehavior *CEconTool_BackpackExpander::CreateGCConsumableBehavior() const
{
	return new CGCEconBackpackExpander;
}

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
CGCEconConsumableBehavior *CEconTool_ClaimCode::CreateGCConsumableBehavior() const
{
	return new CGCEconClaimCode;
}

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
CGCEconConsumableBehavior *CEconTool_Collection::CreateGCConsumableBehavior() const
{
	return new CGCEconCollectionRedemption;
}

//---------------------------------------------------------------------------------------
// Purpose:
//---------------------------------------------------------------------------------------
CGCEconConsumableBehavior *CEconTool_Gift::CreateGCConsumableBehavior() const
{
	return new CGCEconGift;
}
