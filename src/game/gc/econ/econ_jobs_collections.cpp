//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with collecting items
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "econ_jobs.h"
#include "econ_item_tools.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

// TODO
// - Update econ wg handlers / assetapi context

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
class CGCCollectItem : public CGCToolJob
{
public:
	CGCCollectItem( CGCEcon *pGC ) : CGCToolJob( pGC ) {}
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
	EGCMsgResponse PerformCollectItem( GCSDK::CGCMsg< MsgGCCollectItem_t > *msg );
};

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CGCCollectItem::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg< MsgGCCollectItem_t > msg( pNetPacket );

	EGCMsgResponse response = k_EGCMsgResponseInvalid;
	if ( InitToolJob( msg.Hdr().m_ulSteamID ) )
	{
		response = PerformCollectItem( &msg );
	}

	// Send a response to the guy collecting.
#if 0
	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCCollectItemResponse );
	msg_response.Body().m_nResponseIndex = 0;
	msg_response.Body().MsgGC_Duel_Response_t = response;
	GGCEcon()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msg_response );
#endif

	return true;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
EGCMsgResponse CGCCollectItem::PerformCollectItem( CGCMsg< MsgGCCollectItem_t > *msg )
{
	// We need collection attributes to do any collections.
	CEconItemAttributeDefinition* pCollectionAttrib = GetItemSchema()->GetAttributeDefinitionByName( "collection bits" );
	if ( !pCollectionAttrib )
		return k_EGCMsgResponseNoMatch;
	CEconItemAttributeDefinition* pCompletedAttrib = GetItemSchema()->GetAttributeDefinitionByName( "completed collection id" );
	if ( !pCompletedAttrib )
		return k_EGCMsgResponseNoMatch;

	// Validate that we own the collection tool.
	CEconItem* pTool = GetValidatedOwnedItem( msg->Body().m_unToolItemID );
	if ( !pTool )
		return k_EGCMsgResponseNoMatch;

	// We require a tool def to continue.
	const GameItemDefinition_t *pToolDef = pTool->GetItemDefinition();
	if ( pToolDef == NULL )
		return k_EGCMsgResponseNoMatch;

	// This tool must have a collectable set defined.
	int iItemSetIndex = pToolDef->GetItemSetIndex();
	if ( iItemSetIndex < 0 )
		return k_EGCMsgResponseNoMatch;
	const CEconItemSetDefinition *pItemSet = GetItemSchema() ? GetItemSchema()->GetItemSetByIndex( iItemSetIndex ) : NULL;
	if ( !pItemSet || !pItemSet->m_bIsCollection )
		return k_EGCMsgResponseNoMatch;

	// Validate that we own the item to be collected.
	CEconItem* pItem = GetValidatedOwnedItem( msg->Body().m_unSubjectItemID );
	if ( !pItem )
		return k_EGCMsgResponseNoMatch;

	// ToolCanApplyTo will call CanCollect and check that pItem exists in pTool's list of collectables and hasn't already been collected.
	if ( !CEconSharedToolSupport::ToolCanApplyTo( pTool, pItem ) )
	{
		EmitError( SPEW_GC, "Collect item request for %s, but item %llu cannot collect %llu.\n", m_ownerID.Render(), msg->Body().m_unToolItemID, msg->Body().m_unSubjectItemID );
		return k_EGCMsgResponseNoMatch;
	}

	// Get the index of the subject into our item set.
	uint32 iCollectableIndex = 0;
	for ( int i=0; i<pItemSet->m_iItemDefs.Count(); i++ )
	{
		unsigned int iIndex = pItemSet->m_iItemDefs[i];

		const CEconItemDefinition *pItemDef = GetItemSchema()->GetItemDefinition( iIndex );
		if ( !pItemDef )
			continue;

		if ( pItem->GetItemDefinition()->GetDefinitionIndex() == pItemDef->GetDefinitionIndex() )
		{
			iCollectableIndex = i;
			break;
		}
	}

	// For the purposes of transaction tracking, create a new item and update it.
	CEconItem* pNewCollection = new CEconItem;
	*pNewCollection = *pTool;
	pNewCollection->SetItemID( GEconManager()->GetItemFactory().GetNextID() );

	// Mark the new collection has having collected this item.
	uint32 iCollectionBits = 0;
	pTool->HasCustomIntAttribute( pCollectionAttrib->GetDefinitionIndex(), &iCollectionBits );
	iCollectionBits |= 1 << iCollectableIndex;
	pNewCollection->AddOrSetCustomIntAttribute( pCollectionAttrib->GetDefinitionIndex(), iCollectionBits );

	// If the collection has been completed, created a completed collection object instead.
	if ( CEconSharedToolSupport::CollectionCompleted( pNewCollection ) )
	{
		CEconItem* pOldCollection = pNewCollection;
		pNewCollection = new CEconItem;
		*pNewCollection = *pOldCollection;
		delete pOldCollection;

		pNewCollection->SetItemID( GEconManager()->GetItemFactory().GetNextID() );

		float flValue = 0;
		pTool->HasAttribute( pCompletedAttrib->GetDefinitionIndex(), *GEconManager()->GetItemSchema(), &flValue );
		uint32 iCompletedId = (uint32) flValue;
		pNewCollection->SetDefinitionIndex( iCompletedId );
		pNewCollection->SetQuality( AE_COMPLETED );
	}

	// START TRANSACTION
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "CollectItem" );

	// Try to delete the item to be collected.
	bool bSuccess = true;

	bSuccess &= m_pSession->BYieldingAddRemoveItemToTransaction( &sqlAccess, pTool, k_EItemActionCollectItem_RemoveCollection, 0 );		// Remove the old collection tool.
	bSuccess &= m_pSession->BYieldingAddRemoveItemToTransaction( &sqlAccess, pItem, k_EItemActionCollectItem_CollectedItem, 0 );		// Remove the item that we collected.
	bSuccess &= m_pSession->BYieldingAddItemToTransaction( &sqlAccess, pNewCollection, k_EItemActionCollectItem_UpdateCollection, 0 );	// Add the updated collection.

	if ( !bSuccess )
	{
		// Commit nothing if we fail.
		delete pNewCollection;
		return k_EGCMsgResponseNoMatch;
	}

	// Commit transaction to database.
	if ( sqlAccess.BCommitTransaction() )
	{
		CEconEquipInstance::TransferEquippedState( m_ownerID.GetAccountID(), m_pSession, pTool, pNewCollection );

		m_pSession->GetSOCache()->SendAllNetworkUpdates();
		m_pSession->GetSOCache()->BDestroyObject( *pItem, false );
		m_pSession->GetSOCache()->BDestroyObject( *pTool, false );
		ADDOBJECT( m_pSession->GetSOCache(), pNewCollection );
	}
	else
	{
		EmitError( SPEW_GC, "Collect Item request for %s, using tool %llu on item %llu. Database commit failure.\n", 
			m_ownerID.Render(), msg->Body().m_unToolItemID, msg->Body().m_unSubjectItemID );
		delete pNewCollection;
		return k_EGCMsgResponseInvalid;
	}

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCCollectItem, "CGCCollectItem", k_EMsgGCCollectItem, k_EServerTypeGC );
