//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with socketing items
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
// Unlock crate tool job.
//-----------------------------------------------------------------------------
class CGCUnlockCrate : public CGCToolJob
{
public:
	CGCUnlockCrate( CGCEcon *pGC ) : CGCToolJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
	EGCMsgResponse PerformUnlockCrate( GCSDK::CGCMsg< MsgGCUnlockCrate_t > *msg );
};

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CGCUnlockCrate::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg< MsgGCUnlockCrate_t > msg( pNetPacket );

	EGCMsgResponse response = k_EGCMsgResponseInvalid;
	if( InitToolJob( msg.Hdr().m_ulSteamID ) )
	{
		response = PerformUnlockCrate( &msg );
	}


	// Send the response to the guy doing the unlocking.
	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCUnlockCrateResponse );
	msg_response.Body().m_nResponseIndex = 0;
	msg_response.Body().m_eResponse = response;
	GGCEcon()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msg_response );

	return true;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
EGCMsgResponse CGCUnlockCrate::PerformUnlockCrate( CGCMsg< MsgGCUnlockCrate_t > *msg )
{
	// Validate that we own the Tool
	CEconItem* pTool = GetValidatedOwnedItem( msg->Body().m_unToolItemID );
	if ( !pTool )
		return k_EGCMsgResponseNoMatch;

	// Validate that we own the subject Item
	CEconItem* pItem = GetValidatedOwnedItem( msg->Body().m_unSubjectItemID );
	if ( !pItem )
		return k_EGCMsgResponseNoMatch;

	if ( !CEconSharedToolSupport::ToolCanApplyTo( pTool, pItem ) )
	{
		EmitError( SPEW_GC, "Decode item request for %s, but item %llu cannot decode %llu.\n", m_ownerID.Render(), msg->Body().m_unToolItemID, msg->Body().m_unSubjectItemID );
		return k_EGCMsgResponseNoMatch;
	}

	CEconSharedObjectCache *pSOCache = m_pSession->GetEconSOCache();
	if ( !pSOCache )
	{
		EmitError( SPEW_GC, "Decode item request for %s, but no SO cache!\n", m_ownerID.Render() );
		return k_EGCMsgResponseNoMatch;
	}

	// Find out what series this crate belongs to.
	static CSchemaAttributeDefHandle pAttr_CrateSeries( "set supply crate series" );
	if ( !pAttr_CrateSeries )
		return k_EGCMsgResponseNoMatch;

	int iCrateSeries;
	{
		float fCrateSeries;		// crate series ID is stored as a float internally because we hate ourselves
		if ( !pItem->FindAttribute( pAttr_CrateSeries, &fCrateSeries ) || fCrateSeries == 0.0f )
		{
			EmitError( SPEW_GC, "Decode item request for %s, but target item %llu has no crate series attribute.\n", m_ownerID.Render(), msg->Body().m_unSubjectItemID );
			return k_EGCMsgResponseNoMatch;
		}
		iCrateSeries = fCrateSeries;
	}

	// Find the loot list this crate specified.
	const CEconItemSchema::RevolvingLootListDefinitionMap_t& mapRevolvingLootLists = GetItemSchema()->GetRevolvingLootLists();
	int idx = mapRevolvingLootLists.Find( iCrateSeries );
	if ( !mapRevolvingLootLists.IsValidIndex( idx ) )
		return k_EGCMsgResponseNoMatch;
	const char* pszLootList = mapRevolvingLootLists.Element( idx );

	// Get the loot list.
	const CEconLootListDefinition* lootList = GetItemSchema()->GetLootListByName( pszLootList );
	if ( !lootList )
	{
		EmitError( SPEW_GC, "Decode item request for %s, but item %llu specifies an invalid loot list %s!\n", m_ownerID.Render(), msg->Body().m_unSubjectItemID, pszLootList );
		return k_EGCMsgResponseNoMatch;
	}

	CUtlVector<CEconItem *> vecItems;

	// How many locks do we have left on this crate? If we have more than one left, we'll just remove a lock. If
	// we have one or fewer left, then we open the crate and distribute the contents.
	static CSchemaAttributeDefHandle pAttrDef_LocksRemaining( "locks remaining" );
	float fLocksRemaining = 1.0f;
	if ( pAttrDef_LocksRemaining &&
		 pItem->FindAttribute( pAttrDef_LocksRemaining, &fLocksRemaining ) &&
		 fLocksRemaining > 1.0f )
	{
		CEconItem *pNewCrateItem = GEconManager()->GetItemFactory().CreateSpecificItem( pSOCache, pItem->GetDefinitionIndex() );
		if ( !pNewCrateItem )
		{
			EmitError( SPEW_GC, "Decode item request for %s, but unable to remove a single lock from item %llu (locks remaining: %i)!\n", m_ownerID.Render(), msg->Body().m_unSubjectItemID, (uint32)fLocksRemaining );
			return k_EGCMsgResponseNoMatch;
		}

		// Copy over our relevant crate properties.
		pNewCrateItem->AddOrSetCustomAttribute( pAttr_CrateSeries->GetDefinitionIndex(), (float)iCrateSeries );		// see note above regarding attribute types and us hating ourselves
		pNewCrateItem->AddOrSetCustomAttribute( pAttrDef_LocksRemaining->GetDefinitionIndex(), (float)((uint32)fLocksRemaining - 1) );

		vecItems.AddToTail( pNewCrateItem );
	}
	else
	{
		// Roll up some items.
		bool bGeneratedItems = lootList->GenerateSingleRollRandomItems( m_pSession->GetEconGameAccount(), pSOCache, &vecItems );
		if ( !bGeneratedItems )
		{
			EmitError( SPEW_GC, "Decode item request for %s, but item %llu specified a loot list %s that failed to generate an item!\n", m_ownerID.Render(), msg->Body().m_unSubjectItemID, pszLootList );
			return k_EGCMsgResponseNoMatch;
		}
	}

	// transfer tradable after date attribute if it exists
	static CSchemaAttributeDefHandle pAttrib_TradableAfter( "tradable after date" );
	RTime32 rtTradableTimestamp = 0;
	if ( pAttrib_TradableAfter )
	{
		pTool->FindAttribute( pAttrib_TradableAfter, (float *)&rtTradableTimestamp );
	}

	bool bTransactionIncrementalSuccess = true;

	CSQLAccess sqlAccess;
	CSharedObjectTransaction transaction( sqlAccess, "UnlockCrate" );

	FOR_EACH_VEC( vecItems, i )
	{
		CEconItem *pNewItem = vecItems[i];

		pNewItem->SetInventoryToken( GetUnacknowledgedPositionFor(UNACK_ITEM_FOUND_IN_CRATE) );
		pNewItem->SetOrigin( kEconItemOrigin_FoundInCrate );

		// transfer tradable after date attribute from the tool to the uncrated item
		if ( pAttrib_TradableAfter && pNewItem->IsTradable() && rtTradableTimestamp != 0 )
		{
			pNewItem->AddOrSetCustomIntAttribute( pAttrib_TradableAfter->GetDefinitionIndex(), rtTradableTimestamp );
		}

		// See if this item needs an elevated quality.
		static CSchemaAttributeDefHandle pAttr_ElevateQuality( "elevate quality" );

		if ( pAttr_ElevateQuality )
		{
			float fNewQuality;
			if ( pNewItem->FindAttribute( pAttr_ElevateQuality, &fNewQuality ) && fNewQuality > 0.0f )
			{
				pNewItem->SetQuality( (int)fNewQuality );
			}
		}

		bTransactionIncrementalSuccess &= transaction.BAddNewObject( pSOCache, pNewItem );
		YieldingAddAuditRecord( &transaction.GetSQLAccess(), pNewItem, m_pSession->GetSteamID().GetAccountID(), k_EItemActionUnlockCrate_Add, iCrateSeries );
	}

	// Write the removal of the used items to the transaction.
	bTransactionIncrementalSuccess &= transaction.BRemoveObject( pSOCache, pTool );							// Delete the decoder ring.
	YieldingAddAuditRecord( &transaction.GetSQLAccess(), pTool, m_pSession->GetSteamID().GetAccountID(), k_EItemActionUnlockCrate_Remove, iCrateSeries );

	bTransactionIncrementalSuccess &= transaction.BRemoveObject( pSOCache, pItem );							// Delete the crate.
	YieldingAddAuditRecord( &transaction.GetSQLAccess(), pItem, m_pSession->GetSteamID().GetAccountID(), k_EItemActionUnlockCrate_Remove, iCrateSeries );
	
	// If something went wrong building the transaction, give up early.
	if ( !bTransactionIncrementalSuccess )
	{
		return k_EGCMsgResponseNoMatch;
	}

	// Commit this to the DB and the player state.
	if ( !transaction.BYieldingCommit() )
	{
		EmitError( SPEW_GC, "Unable to commit decode item request for %s to the db.\n", m_ownerID.Render() );
		return k_EGCMsgResponseNoMatch;
	}

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCUnlockCrate, "CGCUnlockCrate", k_EMsgGCUnlockCrate, k_EServerTypeGC );
