//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with crafting
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "econ_jobs.h"
#include "econ_crafting_recipe.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//-----------------------------------------------------------------------------
// Purpose: Processes a Craft message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCCraft : public CGCEconJob
{
public:
	CGCCraft( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
	bool BYieldingPerformCraft( CGCMsg<MsgGCCraft_t> *msg, EGCMsgResponse *pResponse, CUtlVector<CEconItem*> *vecItemsCrafted, int16 *iRecipeUsed );
};

extern GCConVar cv_crafting_disabled;

bool CGCCraft::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCCraft_t> msg( pNetPacket );

	// reject if crafting is disabled
	if ( cv_crafting_disabled.GetInt() != 0 )
	{
		GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCCraftResponse );
		msg_response.Body().m_nResponseIndex = -1;
		msg_response.Body().m_eResponse = k_EGCMsgResponseServerError;
		msg_response.AddUint16Data( 0 );
		GGCEcon()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msg_response );

		return true;
	}

	// can user craft?
	CEconUserSession *pSession = m_pGCEcon->YieldingGetLockedEconUserSession( msg.Hdr().m_ulSteamID );
	if ( pSession == NULL || pSession->GetEconSOCache()->BAllowedToCraft() == false )
	{
		GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCCraftResponse );
		msg_response.Body().m_nResponseIndex = -1;
		msg_response.Body().m_eResponse = k_EGCMsgResponseDenied;
		msg_response.AddUint16Data( 0 );
		GGCEcon()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msg_response );
		return true;
	}

	int16 iRecipeUsed;
	EGCMsgResponse iResponse;
	CUtlVector<CEconItem*> vecItemsCrafted;
	bool bSucceeded = BYieldingPerformCraft( &msg, &iResponse, &vecItemsCrafted, &iRecipeUsed );

	// Send the response to the crafter
	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCCraftResponse );
	msg_response.Body().m_nResponseIndex = iRecipeUsed;
	msg_response.Body().m_eResponse = iResponse;
	msg_response.AddUint16Data( vecItemsCrafted.Count() );
	FOR_EACH_VEC( vecItemsCrafted, i )
	{
		msg_response.AddUint64Data( vecItemsCrafted[i]->GetItemID() );
	}
	GGCEcon()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msg_response );

	return bSucceeded;
}

bool CGCCraft::BYieldingPerformCraft( CGCMsg<MsgGCCraft_t> *msg, EGCMsgResponse *pResponse, CUtlVector<CEconItem*> *vecItemsCrafted, int16 *iRecipeUsed )
{
	*pResponse = k_EGCMsgResponseOK;
	*iRecipeUsed = -1;

	CSteamID ownerID = msg->Hdr().m_ulSteamID;
	CEconUserSession *pSession = m_pGCEcon->YieldingGetLockedEconUserSession( ownerID );
	if( !pSession )
	{
		EmitError( SPEW_GC, CFmtStr( "Craft Request for %s, but he didn't have a session\n", ownerID.Render() ) );
		*pResponse = k_EGCMsgResponseNotLoggedOn;
		return true;
	}

	if( !pSession->GetEconSOCache()->BAllowedToCraft() )
	{
		*pResponse = k_EGCMsgResponseDenied;
		return true;
	}

	CTradingSession *pTradingSession = GEconManager()->GetTradingSessionByUser( ownerID );
	if ( pTradingSession != NULL )
	{
		EmitError( SPEW_GC, CFmtStr( "Craft Request for %s, but he is currently in a trading session\n", ownerID.Render() ) );
		*pResponse = k_EGCMsgResponseDenied;
		return true;
	}

	// Read the items to craft out of the message
	CUtlVector<uint64> vecCraftingIndices;
	vecCraftingIndices.SetSize( msg->Body().m_nItemCount );
	for ( int i = 0; i < msg->Body().m_nItemCount; i++ )
	{
		if( !msg->BReadUint64Data( &vecCraftingIndices[i] ) )
		{
			EmitError( SPEW_GC, "Unable to read item index out of k_EMsgGCCraft message\n" );
			*pResponse = k_EGCMsgResponseInvalid;
			return true;
		}
	}

	// Validate that we own all these items, and store them in a vector
	CUtlVector<CEconItem*> vecCraftingItems;
	for ( int i = 0; i < vecCraftingIndices.Count(); i++ )
	{
		CEconItem soIndex;
		soIndex.SetItemID( vecCraftingIndices[i] );
		CEconItem *pItem = (CEconItem *)pSession->GetSOCache()->FindSharedObject( soIndex );
		if ( !pItem )
		{
			EmitError( SPEW_GC, "Craft Request for %s, using item %llu, which he doesn't own.\n", ownerID.Render(), vecCraftingIndices[i] );
			*pResponse = k_EGCMsgResponseNoMatch;
			return true;
		}

		const CEconItemDefinition *pItemDef = GEconManager()->GetItemSchema()->GetItemDefinition( pItem->GetDefinitionIndex() );
		if ( !pItemDef )
		{
			EmitError( SPEW_GC, "Craft Request for %s, using item %llu, but its item def %u is invalid.\n", ownerID.Render(), vecCraftingIndices[i], pItem->GetDefinitionIndex() );
			*pResponse = k_EGCMsgResponseNoMatch;
			return true;
		}

		// item allowed in crafted?
		if ( pItem->IsUsableInCrafting() == false )
		{
			EmitError( SPEW_GC, "Craft Request for %s, using item %llu, but item is not allowed in crafting.\n", ownerID.Render(), vecCraftingIndices[i] );
			*pResponse = k_EGCMsgResponseNoMatch;
			return true;
		}

		vecCraftingItems.AddToTail( pItem );
	}

	// If we don't have a specified recipe (index is -1), we're trying to match it to all known recipes
	// We also try to match all recipes if they pass in an invalid recipe index, or a recipe they don't know.
	int16 iRecipe = msg->Body().m_nRecipeDefIndex;
	const CEconCraftingRecipeDefinition *pRequestedRecipe = NULL;
	if ( iRecipe >= 0 )
	{
		const CEconCraftingRecipeDefinition *pRecipeDefn = GEconManager()->GetItemSchema()->GetRecipeDefinition( iRecipe );
		if( pRecipeDefn )
		{
			// Always-known recipes are always allowed to be used when crafting a specific recipe.
			if ( pRecipeDefn->IsAlwaysKnown() )
			{
				pRequestedRecipe = pRecipeDefn;
			}
			// Not-always-known recipes are only allowed to be used if they're in the user's cache (ie., the user has
			// already discovered them). If they haven't discovered a recipe but have the ingredients correct, it'll be
			// found when going through all recipes below.
			else
			{
				CEconCraftingRecipe soRIndex( pRecipeDefn );
				CEconCraftingRecipe *pRecipe = (CEconCraftingRecipe *)pSession->GetSOCache()->FindSharedObject( soRIndex );
				if ( pRecipe )
				{
					pRequestedRecipe = pRecipe->GetDefinition();
				}
			}
		}
	}

	if ( pRequestedRecipe )
	{
		if ( pSession->YieldingAttemptToCraft( pRequestedRecipe, &vecCraftingItems, vecItemsCrafted ) )
		{
			*iRecipeUsed = pRequestedRecipe->GetDefinitionIndex();
			return true;
		}
	}
	else
	{
		// Loop through all recipes, and attempt to craft each one.
		const CUtlMap<int, CEconCraftingRecipeDefinition*, int> &m_mapRecipes = GEconManager()->GetItemSchema()->GetRecipeDefinitionMap();
		FOR_EACH_MAP_FAST( m_mapRecipes, i )
		{
			if ( pSession->YieldingAttemptToCraft( m_mapRecipes[i], &vecCraftingItems, vecItemsCrafted ) )
			{
				CEconCraftingRecipeDefinition *pUsedCraftingRecipeDef = m_mapRecipes[i];
				Assert( pUsedCraftingRecipeDef );

				*iRecipeUsed = pUsedCraftingRecipeDef->GetDefinitionIndex();

				// if this recipe isn't always known, we want to add it to their known list
				if ( !pUsedCraftingRecipeDef->IsAlwaysKnown() )
				{
					// see if they already know this recipe
					CEconCraftingRecipe soRIndex( pUsedCraftingRecipeDef );
					CEconCraftingRecipe *pRecipe = (CEconCraftingRecipe *)pSession->GetSOCache()->FindSharedObject( soRIndex );
					
					// if it's new to them, add it to their list
					if( !pRecipe )
					{
						// Add the recipe to the player's known recipe list
						CEconCraftingRecipe *pRecipe = new CEconCraftingRecipe( pUsedCraftingRecipeDef );
						
						// Don't add recipes to the database that are always known to all players
						CSchRecipe schRecipe;
						schRecipe.m_unAccountID = ownerID.GetAccountID();
						schRecipe.m_unDefIndex = pUsedCraftingRecipeDef->GetDefinitionIndex();

						CSQLAccess sqlAccess;
						sqlAccess.BYieldingInsertRecord( &schRecipe );
						
						pSession->GetSOCache()->AddObject( pRecipe );
					}
				}

				return true;
			}
		}
	}

	// Didn't match a recipe.
	*pResponse = k_EGCMsgResponseNoMatch;
	return true;
}

GC_REG_JOB( CGCEcon, CGCCraft, "CGCCraft", k_EMsgGCCraft, k_EServerTypeGC );