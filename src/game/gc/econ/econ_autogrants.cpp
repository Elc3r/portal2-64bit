//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CEconUserSession object
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "econ/econ_user_session.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

// -------------------------------------------------------------------------
// Purpose: Convert all the auto grant item names to def indices
// -------------------------------------------------------------------------
bool CEconAutogrants::BAddAutogrant( uint32 unAutograntID, const char *pchAutograntName, const char **rpchDefnNames, uint32 cDefn, AUTOGRANT_FUNC pFn, uint32 unFlags )
{
	// make sure this ID isn't used already
	FOR_EACH_VEC( m_vecGrants, nGrant )
	{
		if( m_vecGrants[nGrant].unID == unAutograntID )
		{
			EmitError( SPEW_GC, "Failed to add autogrant %s because ID %d is already used by %s\n", pchAutograntName, unAutograntID, m_vecGrants[nGrant].pchName );
			return false;
		}
	}

	if( 0 == ( AG_DISABLED & unFlags ) && cDefn == 0 )
	{
		EmitError( SPEW_GC, "Failed to add autogrant %s it had no item definitions\n", pchAutograntName );
		return false;
	}

	int nIndex = m_vecGrants.AddToTail();
	autogrant_entry_t & autogrant = m_vecGrants[nIndex];

	autogrant.unID = unAutograntID;
	autogrant.unFlags = unFlags;
	autogrant.pchName = pchAutograntName;
	autogrant.pGrantFunc = pFn;

	for( uint32 unDefn = 0; unDefn < cDefn; unDefn++ )
	{
		const char *pchDefnName = rpchDefnNames[unDefn];
		const CEconItemDefinition *pItemDef = GEconManager()->GetItemSchema()->GetItemDefinitionByName( pchDefnName );
		if( !pItemDef )
		{
			EmitError( SPEW_GC, "CEconUserSession::InitAutoGrant() failed. Couldn't find an item def matching name: '%s'\n", pchDefnName );
			return false;
		}

		autogrant.vecDefIndices.AddToTail( pItemDef->GetDefinitionIndex() );
	}

	return true;
}


// -------------------------------------------------------------------------
// Purpose: Loop through the autogrant list and give any autogranted items to 
//			the player, if they haven't been granted before.
// -------------------------------------------------------------------------
void CEconAutogrants::YieldingHandleAutogrants( CEconUserSession *pSession )
{
	MEM_ALLOC_CREDIT_("StartPlaying - HandleAutogrants" );

	VPROF_BUDGET( "CEconAutogrants::YieldingHandleAutogrants()", VPROF_BUDGETGROUP_STEAM );

	// Make sure this session is allowed to gain items
	if( !pSession->GetEconSOCache()->BAllowedToGainItems_AutoGrants() )
		return;


	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "AutoGrantItems" );
	CGCSharedObjectTypeCache *pItemTypeCache = pSession->GetSOCache()->GetTypeCache( CEconItem::k_nTypeID );
	CUtlVector< CEconItem * > vecItems;

	FOR_EACH_VEC( m_vecGrants, nGrant )
	{
		const autogrant_entry_t & autogrant = m_vecGrants[nGrant];
		if ( autogrant.unFlags & AG_DISABLED )
		{
			continue;
		}

		// Check to see if we're eligible
		int nGrantResults = (*autogrant.pGrantFunc)(pSession);
		if ( nGrantResults  == AG_NOT_ELIGIBLE )
			continue;
		if ( nGrantResults  >= autogrant.vecDefIndices.Count() )
			continue;

		// Convert the result to the def index chosen by the grant function
		uint32 unDefIndex  = autogrant.vecDefIndices[ nGrantResults  ];

		if ( (autogrant.unFlags & AG_FLAG_CHECK_INVENTORY) && pItemTypeCache )
		{
			// See if the player has an item of this type.
			bool bFound = false;
			for( uint32 unItem = 0; unItem < pItemTypeCache->GetCount() && !bFound; unItem++ )
			{
				CEconItem *pItem = (CEconItem *)pItemTypeCache->GetObject( unItem );
				if ( pItem )
				{
					// See if we have any of the items in the autogrant list
					FOR_EACH_VEC( autogrant.vecDefIndices, def )
					{
						if ( (int)pItem->GetDefinitionIndex() == autogrant.vecDefIndices[def] )
						{
							bFound = true;
							break;
						}
					}
				}
			}

			// If it's in the inventory, we consider it granted.
			if ( bFound )
			{
				nGrantResults  = AG_NOT_ELIGIBLE;
				continue;
			}
		}

		// Check to see if the autogrant has already been granted
		if( pSession->BHasItemAudit( k_EItemActionAutoGrantItem, autogrant.unID ) )
			continue;

		// make the actual item
		CEconItem * pItem = GEconManager()->GetItemFactory().CreateSpecificItem( pSession->GetSOCache(), unDefIndex  );
		if ( !pItem )
		{
			EmitError( SPEW_GC, "Could not create item for autogrant - defindex %d", nGrantResults );
			continue;
		}

		pItem->SetAccountID( pSession->GetSteamID().GetAccountID() );
		pItem->BYieldingAddInsertToTransaction( sqlAccess );
		YieldingAddAuditRecord( &sqlAccess, pItem, pSession->GetSteamID().GetAccountID(), k_EItemActionAutoGrantItem, autogrant.unID );
		vecItems.AddToTail( pItem );
	}

	if ( 0 == vecItems.Count() )
	{
		sqlAccess.RollbackTransaction();
		RETURN_WITH_ERROR( NULL, "This client is not missing any autogrant items.", k_EResultIgnored );
	}

	if ( !sqlAccess.BCommitTransaction() )
	{
		vecItems.PurgeAndDeleteElements();
		RETURN_WITH_ERROR( NULL, "Unable to commit new items to SQL", k_EResultFail );
	}

	FOR_EACH_VEC( vecItems, i )
	{
		ADDOBJECT( pSession->GetSOCache(), vecItems[i] );
	}
}
