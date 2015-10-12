//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with item previews and rentals.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "econ_jobs.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//-----------------------------------------------------------------------------
// Return true if a player can preview a thing.
//-----------------------------------------------------------------------------
bool CanPlayerPreview( CEconGameAccount *pGameAccount, item_definition_index_t unItemDefIndex )
{
	if ( !pGameAccount )
		return false;

	// The preview period values must be defined.
	const CEconStorePriceSheet *pPriceSheet = GEconManager()->GetPriceSheet();
	if ( !pPriceSheet )
		return false;
	if ( pPriceSheet->GetPreviewPeriod() == 0 )
		return false;
	if ( pPriceSheet->GetBonusDiscountPeriod() == 0 )
		return false;

	// This item must be in the store and valid for previews.
	const econ_store_entry_t *pStoreEntry = pPriceSheet->GetEntry( unItemDefIndex );
	if ( !pStoreEntry )
		return false;
	if ( !pStoreEntry->CanPreview())
		return false;

	// We must be outside a previous preview period.
	RTime32 previewTime = pGameAccount->Obj().m_rtime32PreviewTime;
	RTime32 curTime = CRTime::RTime32TimeCur();
	RTime32 timePassed = curTime - previewTime;
	if ( timePassed > GEconManager()->GetPriceSheet()->GetPreviewPeriod() )
		return true;
	else
		return false;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
class CGCCheckItemPreviewStatus : public CGCGameBaseJob
{
public:
	CGCCheckItemPreviewStatus( CGCEcon *pGC ) : CGCGameBaseJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

//-----------------------------------------------------------------------------
// Tell the client if the given player can preview an item.
//-----------------------------------------------------------------------------
bool CGCCheckItemPreviewStatus::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg< MsgGCCheckItemPreviewStatus_t > msg( pNetPacket );

	CSteamID steamID( msg.Hdr().m_ulSteamID );
	if ( !steamID.BIndividualAccount() ) // Must be a user account making the request.
		return true;

	CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache*) m_pGCGameBase->YieldingGetLockedSOCache( steamID );
	if ( !pSOCache )
		return true;

	GCSDK::CGCMsg<MsgGCItemPreviewCheckStatusResponse_t> msg_response( k_EMsgGCItemPreviewStatusResponse );
	msg_response.Body().m_unItemDefIndex = msg.Body().m_unItemDefIndex;
	msg_response.Body().m_timePreviewTime = pSOCache->GetGameAccount()->Obj().m_rtime32PreviewTime;

	if ( !CanPlayerPreview( pSOCache->GetGameAccount(), msg.Body().m_unItemDefIndex ) )
	{
		// Tell the client that the player cannot preview an item.
		msg_response.Body().m_eResponse = k_EGCMsgResponseDenied;
	}
	else
	{
		// Tell the client that the player can preview an item.
		msg_response.Body().m_eResponse = k_EGCMsgResponseOK;
	}

	GGCEcon()->BSendGCMsgToClient( steamID, msg_response );
	return true;
};

GC_REG_JOB( CGCEcon, CGCCheckItemPreviewStatus, "CGCCheckItemPreviewStatus", k_EMsgGCItemPreviewCheckStatus, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// A client wants to preview an item.
//-----------------------------------------------------------------------------
class CGCPreviewItem : public CGCGameBaseJob
{
public:
	CGCPreviewItem( CGCEcon *pGC ) : CGCGameBaseJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

//-----------------------------------------------------------------------------
// Tell the client if the given player can preview an item.
//-----------------------------------------------------------------------------
bool CGCPreviewItem::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg< MsgGCItemPreviewRequest_t > msg( pNetPacket );

	CSteamID steamID( msg.Hdr().m_ulSteamID );
	if( !steamID.BIndividualAccount() ) // Must be a user account making the request.
		return true;

	CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache*) m_pGCGameBase->YieldingGetLockedSOCache( steamID );
	if ( !pSOCache )
		return true;

	CEconGameAccount *pGameAccount = pSOCache->GetGameAccount();
	CEconGameAccountClient *pGameAccountClient = pSOCache->GetGameAccountClient();
	CEconUserSession *pSession = m_pGCGameBase->YieldingGetLockedEconUserSession( steamID );
	static CSchemaAttributeDefHandle pExpirationAttrib( "expiration date" );
	if ( !pGameAccount || !pGameAccountClient || !pSession || !pExpirationAttrib ) // Required properties.
		return true;

	uint32 itemDef = msg.Body().m_unItemDefIndex; // ID of the item we are going to preview.

	if ( !CanPlayerPreview( pGameAccount, itemDef ) )
		return true;

	const econ_store_entry_t* itemEntry = GEconManager()->GetPriceSheet()->GetEntry( itemDef );
	Assert( itemEntry && itemEntry->CanPreview() );

	if ( !itemEntry || !itemEntry->CanPreview() ) // Don't let them preview the item if it's an invalid type. The UI won't get here, but players sending messages to the GC might try.
		return true;

	// Update the client's preview time and id. (If item creation succeeded.)
	CSQLAccess sqlAccess;
	CSharedObjectTransaction transaction( sqlAccess, "Preview Item" );
	transaction.AddManagedObject( pSOCache, pGameAccount );
	pGameAccount->Obj().m_rtime32PreviewTime = CRTime::RTime32TimeCur();
	pGameAccount->Obj().m_unPreviewItemDef = itemDef;
	transaction.BModifiedObject( pGameAccount, CSchGameAccount::k_iField_rtime32PreviewTime );
	transaction.BModifiedObject( pGameAccount, CSchGameAccount::k_iField_unPreviewItemDef );

	pGameAccountClient->Obj().set_preview_item_def( itemDef );
	pSession->GetSOCache()->DirtyObjectField( pGameAccountClient, CSOEconGameAccountClient::kPreviewItemDefFieldNumber );

	// Create the preview item.
	CEconItem *pPreviewItem = GEconManager()->GetItemFactory().CreateSpecificItem( pGameAccount, itemDef );
	if ( !pPreviewItem )
	{
		// We couldn't create the preview item.
		return true;
	}
	pPreviewItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_PREVIEW_ITEM ) );
	pPreviewItem->SetOrigin( kEconItemOrigin_PreviewItem );
	pPreviewItem->SetAccountID( steamID.GetAccountID() );

	// We need to add an expiration date to the item so that isn't around forever.
	pPreviewItem->AddOrSetCustomIntAttribute( pExpirationAttrib->GetDefinitionIndex(), CRTime::RTime32TimeCur() + GEconManager()->GetPriceSheet()->GetPreviewPeriod() );

	// Add the item to our transaction.
	if ( !pSession->BYieldingAddItemToTransaction( &sqlAccess, pPreviewItem, k_EItemActionPreviewItem_BeginPreviewPeriod, itemDef ) )
	{
		delete pPreviewItem;
		return true;
	}

	// Record this event in the database.
	CSchItemPreviews dbEvent;
	dbEvent.m_RTime32Stamp = CRTime::RTime32TimeCur();
	dbEvent.m_unAccountID = steamID.ConvertToUint64();
	dbEvent.m_unItemID = pPreviewItem->GetItemID();
	dbEvent.m_unItemDefIndex = pPreviewItem->GetDefinitionIndex();
	dbEvent.m_unNewItemID = 0;
	dbEvent.m_unEventID = k_EEconItemPreview_Start;
	transaction.GetSQLAccess().BYieldingInsertRecord( &dbEvent );

	// Commit the transaction.
	if ( !transaction.BYieldingCommit() )
	{
		EmitError( SPEW_GC, "Preview Item request for %s on item definition %llu. Database commit failure.\n", steamID.Render(), itemDef );
		delete pPreviewItem;
		return true;
	}

	pSession->GetSOCache()->SendAllNetworkUpdates();
	ADDOBJECT( pSession->GetSOCache(), pPreviewItem );

	// Notify the client that the item preview has begun.
	GCSDK::CGCMsg<MsgGCItemPreviewRequestResponse_t> msg_response( k_EMsgGCItemPreviewRequestResponse );
	msg_response.Body().m_eResponse = k_EGCMsgResponseOK;
	msg_response.Body().m_unItemDefIndex = itemDef;
	GGCEcon()->BSendGCMsgToClient( steamID, msg_response );

	// Remove any other expiring items now, but mainly set a session timer for a future expiration check.
	pSession->YieldingExpireItems();

	return true;
};

GC_REG_JOB( CGCEcon, CGCPreviewItem, "CGCPreviewItem", k_EMsgGCItemPreviewRequest, k_EServerTypeGC );
