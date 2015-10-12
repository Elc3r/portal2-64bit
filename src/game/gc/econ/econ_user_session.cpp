//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CEconUserSession object
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include <time.h>
#include "convar.h"
#include "rtime.h"
#include "econ_crafting_recipe.h"
#include "econ_experiment.h"
#include "econ/econ_sharedobjectcache.h"
#include "gcsdk/sharedobjecttransaction.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

GCConVar cv_user_session_stale_seconds( "user_session_stale_seconds", "300" );

GCConVar cv_min_players_for_item_points( "min_players_for_item_points", "1" );
GCConVar cv_max_players_for_item_points( "max_players_for_item_points", "1" );
GCConVar cv_seconds_per_item_point_public( "seconds_per_item_point_public", "60" );
GCConVar cv_seconds_per_item_point_beta( "seconds_per_item_point_beta", "60" );
GCConVar cv_max_items_in_inventory_delta( "max_items_in_inventory_delta", "50" );
GCConVar cv_max_items_for_reward_delta( "max_items_for_reward_delta", "1" ); // needs to be at least higher than the size of the backpack

// 60 seconds per point = 60 points per hour 
GCConVar cv_max_point_cap( "max_point_cap", "840" ); // two weeks of seven hours per week = 14*60
GCConVar cv_max_points_per_week( "max_points_per_week", "300" ); // five hours per week, max = 5*60
GCConVar cv_max_points_per_week_range( "max_points_per_week_range", "240" ); // four additional hours per week = 4*60
GCConVar cv_point_cap_rollover( "point_cap_rollover", "1.00" );

GCConVar cv_write_point_cap_audit ( "write_point_cap_audit", "1" );

GCConVar cv_credittimeplayed_send_toappid ( "credittimeplayed_send_toappid", "0" ); // If nonzero, we'll send our time played to this app
GCConVar cv_credittimeplayed_recv_max ( "credittimeplayed_recv_max", "120" );
GCConVar cv_credittimeplayed_recv_fromappid ( "credittimeplayed_recv_fromappid", "0" ); // App ID allowed us to send us time.

// -------------------------------------------------------------------------
// Purpose: Sets the values in the pGameAccount if they have changed.  Returns true if modified.
// -------------------------------------------------------------------------
static bool RecordRewardVariables( CGCSharedObjectCache *pSOCache, CEconGameAccount *pGameAccount, uint32 unNewScore, uint32 unNextRewardAt, uint32 unNextSupplyCrateAt )
{
	bool bModified = false;
	if ( unNewScore > pGameAccount->Obj().m_unRewardPoints )
	{
		pGameAccount->Obj().m_unRewardPoints = unNewScore;
		pSOCache->DirtyObjectField( pGameAccount, CSchGameAccount::k_iField_unRewardPoints );
		bModified = true;
	}
	if ( unNextRewardAt != pGameAccount->Obj().m_unNextRewardAt )
	{
		pGameAccount->Obj().m_unNextRewardAt = unNextRewardAt;
		pSOCache->DirtyObjectField( pGameAccount, CSchGameAccount::k_iField_unNextRewardAt );
		bModified = true;
	}
	if ( unNextSupplyCrateAt != pGameAccount->Obj().m_unNextSupplyCrateAt )
	{
		pGameAccount->Obj().m_unNextSupplyCrateAt = unNextSupplyCrateAt;
		pSOCache->DirtyObjectField( pGameAccount, CSchGameAccount::k_iField_unNextSupplyCrateAt );
		bModified = true;
	}
	return bModified;
}

// Check if we should send time credited to another app, and if so,
// make the WebAPI request to do so.
static void YieldingSendCreditTimePlayed( CSteamID steamIDUser, uint32 nPoints )
{
	uint32 nAppID = cv_credittimeplayed_send_toappid.GetInt();
	if ( nAppID == 0 )
	{
		// Not forwarding to another app
		return;
	}

	// Setup WebAPI request
	CSteamAPIRequest apiRequest( k_EHTTPMethodPOST, CFmtStr("IEconItems_%d", nAppID), "CreditTimePlayed", 1 );
	apiRequest.SetPOSTParamUInt64( "steamid",  steamIDUser.ConvertToUint64() );
	apiRequest.SetPOSTParamUInt32( "appid", GGCBase()->GetAppID() );
	apiRequest.SetPOSTParamUInt32( "points", nPoints );

	// Forward to Steam as WebAPI request, and await reply
	CHTTPResponse apiResponse;
	CUtlString msg;
	int result = -1;
	if ( !GGCBase()->BYieldingSendHTTPRequest( &apiRequest, &apiResponse ) )
	{
		msg = "Did not get a response";
	}
	else if ( k_EHTTPStatusCode200OK != apiResponse.GetStatusCode() )
	{
		msg.Format( "HTTP status code %d", apiResponse.GetStatusCode() );
	}
	else
	{

		// Parse response
		KeyValuesAD kvAPIResponse( "response" );
		kvAPIResponse->UsesEscapeSequences( true );
		if ( !kvAPIResponse->LoadFromBuffer( "webResponse", *apiResponse.GetBodyBuffer() ) )
		{
			msg = "Failed to parse keyvalues result";
		}
		else
		{
			result = kvAPIResponse->GetInt( "result/status", -2 );
			msg = kvAPIResponse->GetString( "result/statusdetail", "" );
		}
	}

	// Log the action, as appropriate
	if ( result != k_EResultOK )
	{
		EmitInfo( SPEW_GC, 4, LOG_ALWAYS, "CreditTimePlayed: Successfully credited %d points to appID %d for %s.  %s\n", nPoints, nAppID, steamIDUser.Render(), msg.String() );
	}
	else
	{
		EmitError( SPEW_GC, "CreditTimePlayed: Failed to credit %d points to appID %d for %s with status %d.  %s\n", nPoints, nAppID, steamIDUser.Render(), result, msg.String() );
	}
}

class CJobAddTimeRewardItemToUser : public CGCGameBaseJob
{
public:
	CJobAddTimeRewardItemToUser( const CSteamID & steamIDUser, 
		CEconItem *pItem, 
		CEconItem *pSupplyCrateItem, 
		EItemAction eAction, 
		uint32 unData,
		uint32 unNewScore, 
		uint32 unNextRewardAt,
		uint32 unNextSupplyCrateAt,
		RTime32 rtimeScoreCalculated )
		: CGCGameBaseJob( GGCGameBase() ), 
		m_steamIDUser( steamIDUser ), 
		m_pItem( pItem ), 
		m_pSupplyCrateItem( pSupplyCrateItem ),
		m_eAction( eAction ), 
		m_unData( unData ),
		m_unNewScore( unNewScore ),
		m_unNextRewardAt( unNextRewardAt ),
		m_unNextSupplyCrateAt( unNextSupplyCrateAt ),
		m_rtimeScoreCalculated( rtimeScoreCalculated )
	{
	}

	virtual bool BYieldingRunGCJob()
	{
		CEconUserSession *pUser = m_pGCGameBase->YieldingGetLockedEconUserSession( m_steamIDUser );

		if ( !pUser )
		{
			EmitWarning( SPEW_GC, LOG_ALWAYS, "Unable to create item for %s because a locked session could not be acquired\n", m_steamIDUser.Render() );
			delete m_pItem;
			delete m_pSupplyCrateItem;
			return true;
		}

		GCSDK::CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( "AddTimeRewardItemToUser" );

		// add items to transaction
		if ( m_pItem )
		{
			if ( m_pItem->BYieldingAddInsertToTransaction( sqlAccess ) == false )
			{
				EmitWarning( SPEW_GC, LOG_ALWAYS, "Unable to create item for %s\n", m_steamIDUser.Render() );
				delete m_pItem;
				delete m_pSupplyCrateItem;
				sqlAccess.RollbackTransaction();
				return true;
			}
			YieldingAddAuditRecord( &sqlAccess, m_pItem, m_steamIDUser.GetAccountID(), m_eAction, m_unData );
		}
		if ( m_pSupplyCrateItem )
		{
			if ( m_pSupplyCrateItem->BYieldingAddInsertToTransaction( sqlAccess ) == false )
			{
				EmitWarning( SPEW_GC, LOG_ALWAYS, "Unable to create supply crate item for %s\n", m_steamIDUser.Render() );
				delete m_pItem;
				delete m_pSupplyCrateItem;
				sqlAccess.RollbackTransaction();
				return true;
			}
			YieldingAddAuditRecord( &sqlAccess, m_pSupplyCrateItem, m_steamIDUser.GetAccountID(), m_eAction, m_unData );
		}

		// update game account
		CGCSharedObjectCache *pSOCache = pUser->GetSOCache();
		CEconGameAccount *pGameAccount = pUser->GetEconGameAccount();
		uint32 unRewardPoints = pGameAccount->Obj().m_unRewardPoints;
		uint32 unNextRewardAt = pGameAccount->Obj().m_unNextRewardAt;
		uint32 unNextSupplyCrateAt = pGameAccount->Obj().m_unNextSupplyCrateAt;

		bool bModified = RecordRewardVariables( pSOCache, pGameAccount, m_unNewScore, m_unNextRewardAt, m_unNextSupplyCrateAt );
		if ( bModified && ( pSOCache->BYieldingAddWriteToTransaction( pGameAccount, sqlAccess ) == false ) )
		{
			EmitError( SPEW_GC, "Add Time Reward Item to %s, but failed to record reward points\n.", m_steamIDUser.Render() );
			delete m_pItem;
			delete m_pSupplyCrateItem;
			pGameAccount->Obj().m_unRewardPoints = unRewardPoints;
			pGameAccount->Obj().m_unNextRewardAt = unNextRewardAt;
			pGameAccount->Obj().m_unNextSupplyCrateAt = unNextSupplyCrateAt;
			sqlAccess.RollbackTransaction();
			return true;
		}

		// commit to DB
		if ( !sqlAccess.BCommitTransaction() )
		{
			EmitError( SPEW_GC, "Add Time Reward Item to %s, but failed to commit transaction\n.", m_steamIDUser.Render() );
			delete m_pItem;
			delete m_pSupplyCrateItem;
			pGameAccount->Obj().m_unRewardPoints = unRewardPoints;
			pGameAccount->Obj().m_unNextRewardAt = unNextRewardAt;
			pGameAccount->Obj().m_unNextSupplyCrateAt = unNextSupplyCrateAt;
			return true;
		}

		// commit to memory
		pUser->SetLastTimedRewardUpdate( m_rtimeScoreCalculated );
		if ( m_pItem )
		{
			ADDOBJECT( pUser->GetSOCache(), m_pItem );
		}
		if ( m_pSupplyCrateItem )
		{
			ADDOBJECT( pUser->GetSOCache(), m_pSupplyCrateItem );
		}

		// refresh the first expire time so this item can expire if appropriate
		pUser->YieldingExpireItems();

		// Check for crediting time played to another app
		// !KLUDGE! We really don't need to keep the steam ID locked while we
		// wait on this webapi to complete.  but currently this is only on beta,
		// so not worth optimizing.
		if ( m_unNewScore > unRewardPoints )
		{
			YieldingSendCreditTimePlayed( m_steamIDUser, m_unNewScore - unRewardPoints );
		}

		return true;
	}

private:
	CSteamID m_steamIDUser;
	CEconItem *m_pItem;
	CEconItem *m_pSupplyCrateItem;
	EItemAction m_eAction;
	uint32 m_unData;
	uint32 m_unNewScore;
	uint32 m_unNextRewardAt;
	uint32 m_unNextSupplyCrateAt;
	RTime32 m_rtimeScoreCalculated;
};


// -------------------------------------------------------------------------
// Purpose: Calls YieldingRecordNewPointCap() on a locked session
// -------------------------------------------------------------------------
class CJobRolloverPointCap : public CGCGameBaseJob
{
public:
	CJobRolloverPointCap( const CSteamID & steamIDUser )
		: CGCGameBaseJob( GGCGameBase() ), m_steamIDUser( steamIDUser )
	{
	}

	virtual bool BYieldingRunGCJob()
	{
		CEconUserSession *pUser = m_pGCGameBase->YieldingGetLockedEconUserSession( m_steamIDUser );
		if( pUser )
		{
			pUser->YieldingRolloverPointCap();
		}
		else
		{
			EmitWarning( SPEW_GC, LOG_ALWAYS, "Unable to write new point cap for %s because a locked session could not be acquired", m_steamIDUser.Render() );
		}

		return true;
	}

private:
	CSteamID m_steamIDUser;
};



// -------------------------------------------------------------------------
// Purpose: Delete a set of items owned by this user
// -------------------------------------------------------------------------
class CJobExpireUserItems : public CGCGameBaseJob
{
public:
	CJobExpireUserItems( const CSteamID & steamIDOwner )
		: CGCGameBaseJob ( GGCGameBase() ), m_steamIDOwner( steamIDOwner )
	{
	}

	virtual bool BYieldingRunGCJob( );
private:
	CSteamID m_steamIDOwner;
};

bool CJobExpireUserItems::BYieldingRunGCJob( )
{
	CEconUserSession *pSession = m_pGCGameBase->YieldingGetLockedEconUserSession( m_steamIDOwner );
	if( !pSession )
	{
		// they must have logged out. No big deal. We'll catch then next time
		return true;
	}

	pSession->YieldingExpireItems();
	return true;
}




CEconUserSession::CEconUserSession( const CSteamID & steamID, GCSDK::CGCSharedObjectCache *pCache ) 
: CGCUserSession( steamID, pCache ),
m_unLastTimedRewardProcessed( 0 ),
m_unLastTimedRewardUpdate( 0 ),
m_pGameAccount( NULL ),
m_pPointRolloverJob( NULL ),
m_ulLastBroadcastedMessageCounter( 0 ),
m_jobIDReward( k_GIDNil ),
m_jobIDExpireItems( k_GIDNil ),
m_rtFirstItemExpiration( 0 ),
m_unCurrentTradeRequestID( 0 ),
m_rtLastTradeRequest_Initiated( 0 ),
m_unNumTradeRequestsAccepted( 0 ),
m_unNumTradeRequestsDeclined( 0 ),
m_bAuditRecordsRead( false )
{
}

CEconUserSession::~CEconUserSession()
{
}

bool CEconUserSession::BInit()
{
	if ( NULL == GetSOCache() )
		return false;

	m_pGameAccount = GetEconSOCache()->GetGameAccount();
	if ( m_pGameAccount == NULL )
	{
		EmitError( SPEW_GC, "Game account load failed. Session for %s will be thrown out.\n", GetSteamID().Render() );
		return false;
	}
	m_unLastTimedRewardProcessed = m_pGameAccount->Obj().m_unRewardPoints;

	SetLastTimedRewardUpdate( CRTime::RTime32TimeCur() );
	MarkAccess();

	return BaseClass::BInit();
}


void CEconUserSession::YieldingSOCacheReloaded()
{
	m_pGameAccount = GetEconSOCache()->GetGameAccount();
	if ( m_pGameAccount == NULL )
	{
		EmitError( SPEW_GC, "Game account reload failed. Session for %s will be thrown out.\n", GetSteamID().Render() );
		return;
	}
}


bool CEconUserSession::BSetServer( const CSteamID &steamIDGS )
{
	if ( CGCUserSession::BSetServer( steamIDGS ) )
	{
		if( steamIDGS.IsValid() )
		{
			GetSOCache()->AddSubscriber( steamIDGS );
		}
		SetLastTimedRewardUpdate( CRTime::RTime32TimeCur() );
		return true;
	}

	return false;
}


bool CEconUserSession::BLeaveServer()
{
	if ( GetSteamIDGS().BGameServerAccount() )
	{
		GetSOCache()->RemoveSubscriber( GetSteamIDGS() );
	}

	return CGCUserSession::BLeaveServer();
}


void CEconUserSession::SetLastTimedRewardUpdate( RTime32 rtimeUpdated )
{
	m_unLastTimedRewardUpdate = max( m_unLastTimedRewardUpdate, rtimeUpdated );
}


bool CEconUserSession::BYieldingAddItemToUser( CEconItem *pItem, EItemAction eAction, uint32 unData )
{
	bool bRet = YieldingAddItemToDatabase( pItem, GetSteamID(), eAction, unData );
	if( bRet )
	{
		ADDOBJECT( GetSOCache(), pItem );
	}

	return bRet;
}

bool CEconUserSession::BYieldingAddRemoveItemToTransaction( CSQLAccess *pSQLAccess, CEconItem *pItem, EItemAction eAction, uint32 unData )
{
	if( !pItem->BYieldingAddRemoveToTransaction( *pSQLAccess ) )
	{
		pSQLAccess->RollbackTransaction();
		return false;
	}

	YieldingAddAuditRecord( pSQLAccess, pItem, GetSteamID().GetAccountID(), eAction, unData );
	return true;
}

CEconItem *CEconUserSession::BYieldingAddCreateRandomItemToTransaction( CSQLAccess *pSQLAccess, CItemSelectionCriteria &criteria, EItemAction eAction, uint32 unData, eEconItemOrigin eOrigin, uint32 unInventoryToken, uint32 unFlags )
{
	CEconItem *pItem = BCreateRandomItem( criteria, unData, eOrigin, unInventoryToken, unFlags );
	BYieldingAddItemToTransaction( pSQLAccess, pItem, eAction, unData );
	return pItem;
}

CEconItem *CEconUserSession::BCreateRandomItem( CItemSelectionCriteria &criteria, uint32 unData, eEconItemOrigin eOrigin, uint32 unInventoryToken, uint32 unFlags )
{
	CEconItem *pItem = GEconManager()->GetItemFactory().CreateRandomItem( m_pGameAccount, criteria );
	if( !pItem )
	{
		EmitWarning( SPEW_GC, SPEW_ALWAYS, "Unable to create random item for %s\n", GetSteamID().Render() );
		return NULL;
	}

	pItem->SetOrigin( eOrigin );
	pItem->SetInventoryToken( unInventoryToken );
	pItem->SetFlags( unFlags );

	return pItem;
}

bool CEconUserSession::BYieldingAddItemToTransaction( CSQLAccess *pSQLAccess, CEconItem *pItem, EItemAction eAction, uint32 unData )
{
	if ( !pItem )
		return false;

	pItem->SetAccountID( GetSteamID().GetAccountID() );
	if( !pItem->BYieldingAddInsertToTransaction( *pSQLAccess ) )
	{
		pSQLAccess->RollbackTransaction();
		return false;
	}

	YieldingAddAuditRecord( pSQLAccess, pItem, GetSteamID().GetAccountID(), eAction, unData );
	return true;
}

bool CEconUserSession::BYieldingDeleteItem( CEconItem *pItem, EItemAction eAction, uint32 unData )
{
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "CEconUserSession::BYieldingDeleteItem()" );

	BYieldingAddRemoveItemToTransaction( &sqlAccess, pItem, eAction, unData );

	// commit the item and audit record
	if( !sqlAccess.BCommitTransaction() )
	{
		EmitError( SPEW_GC, "Failed to complete Item Delete request for %s, on item %llu\n.", GetSteamID().Render(), pItem->GetItemID() );
		return false;
	}

	YieldingCheckItemDeletion( *pItem );

	return GetSOCache()->BDestroyObject( *pItem, false );
}

CEconItem *CEconUserSession::YieldingCreateSpecificItem( uint16 usDefIndex, EItemAction eAction, uint32 unData )
{
	CEconItem *pItem = GEconManager()->GetItemFactory().CreateSpecificItem( m_pGameAccount, usDefIndex );
	if( !pItem )
	{
		EmitWarning( SPEW_GC, SPEW_ALWAYS, "Unable to create specific item %d for %s\n", usDefIndex, GetSteamID().Render() );
		return NULL;
	}

	if ( !BYieldingAddItemToUser( pItem, eAction, unData ) )
	{
		delete pItem;
		return NULL;
	}

	return pItem;
}

CEconItem *CEconUserSession::YieldingCreateRandomItem( CItemSelectionCriteria &criteria, EItemAction eAction, uint32 unData )
{
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "CEconUserSession::YieldingCreateRandomItem()" );

	CEconItem *pItem = BYieldingAddCreateRandomItemToTransaction( &sqlAccess, criteria, eAction, unData, kEconItemOrigin_Drop, GetUnacknowledgedPositionFor( UNACK_ITEM_DROPPED ), 0 );

	// commit the item and audit record
	if( !sqlAccess.BCommitTransaction() )
	{
		EmitError( SPEW_GC, "Failed to complete Item Create request for %s\n.", GetSteamID().Render() );
		return false;
	}

	ADDOBJECT( GetSOCache(), pItem );
	return pItem;
}

bool CEconUserSession::YieldingAttemptToCraft( const CEconCraftingRecipeDefinition *pRecipe, CUtlVector<CEconItem*> *vecCraftingItems, CUtlVector<CEconItem*> *vecItemsCrafted )
{
	Assert( pRecipe != NULL );

	// If this recipe is meant for premium accounts only and we are a free account immediately abort.
	if ( pRecipe->IsPremiumAccountOnly() && GetEconSOCache()->GetIsFreeAccount() )
		return false;

	if ( pRecipe->IsDisabled() )
		return false;

	// Try to ascertain whether this recipe can be crafted with the items given. This will also
	// fill our secondary information in the "craft_params" KV, like which slot/class the user
	// picked, etc.
	KeyValuesAD kvCraftParams( "craft_params" );
	if ( !pRecipe->ItemListMatchesInputs( vecCraftingItems, (KeyValues *)kvCraftParams ) )
		return false;

	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "CEconUserSession::YieldingAttemptToCraft()" );

	bool bTradable = true;

	// Destroy craft items
	FOR_EACH_VEC( *vecCraftingItems, i )
	{
		if ( !BYieldingAddRemoveItemToTransaction( &sqlAccess, vecCraftingItems->Element(i), k_EItemActionCraftDestroy, pRecipe->GetDefinitionIndex() ) )
			return false;
		bTradable &= vecCraftingItems->Element(i)->IsTradable();
	}

	// Add the output items
	CUtlVector<CItemSelectionCriteria> vecOutputItems;
	vecOutputItems = pRecipe->GetOutputItems();

	uint32 unFlags = bTradable == false ? kEconItemFlag_CannotTrade : 0;

	FOR_EACH_VEC( vecOutputItems, i )
	{
		if ( !YieldingProcessCraftParamsForResult( &vecOutputItems[i], *kvCraftParams ) )
			return false;

		// Now add all the input item defs, so we can't craft an output item that matches one
		FOR_EACH_VEC( *vecCraftingItems, iInput )
		{
			const CEconItemDefinition *pItemDef = GEconManager()->GetItemSchema()->GetItemDefinition( vecCraftingItems->Element(iInput)->GetDefinitionIndex() );
			if ( pItemDef )
			{
				vecOutputItems[i].BAddCondition( "name", k_EOperator_String_Not_EQ, pItemDef->GetDefinitionName(), true );
			}
		}

		CEconItem *pItem = BCreateRandomItem( vecOutputItems[i], pRecipe->GetDefinitionIndex(), kEconItemOrigin_Crafted, GetUnacknowledgedPositionFor(UNACK_ITEM_CRAFTED), unFlags );
		if ( !pItem )
		{
			EmitError( SPEW_GC, "Craft recipe failed to generate output item. Recipe %d.\n", pRecipe->GetDefinitionIndex() );
			return false;
		}

		vecItemsCrafted->AddToTail( pItem );
	}

	
	// finalize our items once they've all been created
	FOR_EACH_VEC( *vecItemsCrafted, i )
	{
		CEconItem *pItem = vecItemsCrafted->Element(i);

		// give GC subclasses a chance to modify these results
		YieldingModifyCraftedItemResult( &sqlAccess, pItem );

		BYieldingAddItemToTransaction( &sqlAccess, pItem, k_EItemActionCraftCreate, pRecipe->GetDefinitionIndex() );
	}
	
	// commit the craft
	if( !sqlAccess.BCommitTransaction() )
	{
		EmitError( SPEW_GC, "Failed to complete Craft request for %s.\n.", GetSteamID().Render() );
		return false;
	}

	FOR_EACH_VEC( *vecCraftingItems, i )
	{
		CEconItem *pItem = vecCraftingItems->Element(i);
		// check to see if they are deleting a Golden Wrench
		YieldingCheckItemDeletion( *pItem );
		GetSOCache()->BDestroyObject( *pItem, false );
	}

	FOR_EACH_VEC( *vecItemsCrafted, i )
	{
		ADDOBJECT( GetSOCache(), vecItemsCrafted->Element(i) );
	}

	return true;
}

// -------------------------------------------------------------------------
// Purpose: Runs on each session once every five seconds.  If you have 
//			periodic work for the session to do, add it here. This does not
//			run as part of a job, so long-running work will need to run a 
//			job to perform that work.
// -------------------------------------------------------------------------
void CEconUserSession::Run()
{
	VPROF_BUDGET( "CEconUserSession::Run()", VPROF_BUDGETGROUP_STEAM );

	// If we're locked try again later
	if ( GGCGameBase()->IsSteamIDLocked( GetSteamID() ) )
		return;

	CGCUserSession::Run();

	// maybe start a job to expire items
	if( m_rtFirstItemExpiration < CRTime::RTime32TimeCur() && !GGCGameBase()->GetJobMgr().BJobExists( m_jobIDExpireItems ) )
	{
		CJobExpireUserItems *pJob = new CJobExpireUserItems( GetSteamID() );
		pJob->StartJob( NULL );
		m_jobIDExpireItems = pJob->GetJobID();
	}

	RunTimedRewards();

	CheckPlayOnGameServerEligibility();

	CheckForMessagesToBroadcast();

	// If the session is stale, check to see if it's still around on Steam
	if ( CRTime::RTime32TimeCur() > m_rTime32LastAccess &&
		CRTime::RTime32TimeCur() - m_rTime32LastAccess > (uint32)cv_user_session_stale_seconds.GetInt() )
	{
		CGCJob *pJob = new CGCJobVerifySession( GGCGameBase(), GetSteamID() );
		pJob->StartJob( NULL );
	}
}


// -------------------------------------------------------------------------
// Purpose: Make a note that the session was accessed so that we can age
//			them out as appropriate.
// -------------------------------------------------------------------------
void CEconUserSession::MarkAccess()
{
	m_rTime32LastAccess = CRTime::RTime32TimeCur();
}


// -------------------------------------------------------------------------
// Purpose: Returns the number of item reward points the user qualifies for
// -------------------------------------------------------------------------
uint32 CEconUserSession::CalculateRewardPoints( uint32 unUserCount ) const
{

	RTime32 unNow = CRTime::RTime32TimeCur();
	uint32 unElapsedSeconds = 0;
	if( unNow > m_unLastTimedRewardUpdate )
	{
		unElapsedSeconds = unNow - m_unLastTimedRewardUpdate;
	}

	static ConVar & cv_secs_per_point = GGCHost()->GetUniverse() == k_EUniversePublic ? cv_seconds_per_item_point_public : cv_seconds_per_item_point_beta;

	uint32 unCoplayCount = 0;
	if( unUserCount >= (uint32)cv_min_players_for_item_points.GetInt() )
	{
		unCoplayCount = min( unUserCount, (uint32)cv_max_players_for_item_points.GetInt() );
		unCoplayCount *= unElapsedSeconds / cv_secs_per_point.GetInt();
	}

	uint32 unCurrentPoints = m_pGameAccount->Obj().m_unRewardPoints + unCoplayCount;
	if( m_pGameAccount->Obj().m_unPointCap > 0 )
		return MIN( unCurrentPoints, m_pGameAccount->Obj().m_unPointCap );
	else
		return unCurrentPoints;
}

uint32 CEconUserSession::CalculateRewardPoints( ) const
{
	int nPlayerCount = 0;
	if( GetSteamIDGS().BGameServerAccount() )
	{
		CGCGSSession *pGSSession = GGCGameBase()->FindGSSession( GetSteamIDGS() );
		if( pGSSession )
		{
			nPlayerCount = pGSSession->GetUserCount();
		}
	}

	return CalculateRewardPoints( nPlayerCount );
}

// -------------------------------------------------------------------------
// Purpose: Calls BYieldingRecordItemRewardPoints() on a locked session
// -------------------------------------------------------------------------
class CJobRecordItemRewardPoints : public CGCGameBaseJob
{
public:
	CJobRecordItemRewardPoints( const CSteamID & steamIDUser, uint32 unScoreToRecord, uint32 unNextRewardAt, uint32 unNextSupplyCrateAt, RTime32 rtimeScoreCalculated )
		: CGCGameBaseJob( GGCGameBase() ), 
		m_steamIDUser( steamIDUser ), 
		m_unScoreToRecord( unScoreToRecord ),
		m_unNextRewardAt( unNextRewardAt ),
		m_unNextSupplyCrateAt( unNextSupplyCrateAt ),
		m_rtimeScoreCalculated( rtimeScoreCalculated )
	{
	}

	virtual bool BYieldingRunGCJob()
	{
		CEconSharedObjectCache *pTFSOCache = (CEconSharedObjectCache*)m_pGCGameBase->YieldingGetLockedSOCache( m_steamIDUser );
		if ( !pTFSOCache )
			return true;

		// Update the game account
		CEconGameAccount *pGameAccount = pTFSOCache->GetGameAccount();
		if ( pGameAccount == NULL )
			return true;

		uint32 unRewardPoints = pGameAccount->Obj().m_unRewardPoints;
		uint32 unNextRewardAt = pGameAccount->Obj().m_unNextRewardAt;
		uint32 unNextSupplyCrateAt = pGameAccount->Obj().m_unNextSupplyCrateAt;

		bool bModified = RecordRewardVariables( pTFSOCache, pGameAccount, m_unScoreToRecord, m_unNextRewardAt, m_unNextSupplyCrateAt );

		if ( bModified )
		{
			GCSDK::CSQLAccess sqlAccess;
			sqlAccess.BBeginTransaction( "RecordItemRewardPoints" );
			if ( pTFSOCache->BYieldingAddWriteToTransaction( pGameAccount, sqlAccess ) == false ||
				sqlAccess.BCommitTransaction()== false )
			{
				EmitError( SPEW_GC, "Record item reward points request for %s, but failed to record item reward points.\n", m_steamIDUser.Render() );
				pGameAccount->Obj().m_unRewardPoints = unRewardPoints;
				pGameAccount->Obj().m_unNextRewardAt = unNextRewardAt;
				pGameAccount->Obj().m_unNextSupplyCrateAt = unNextSupplyCrateAt;
				return false;
			}
		}

		// If there happens to be a session around (and there may not be because
		// this can be called after the user has logged off), then update the time
		// the rewards were last updated for calculation purposes.
		CEconUserSession *pUserSession = m_pGCGameBase->FindEconUserSession( m_steamIDUser );
		if ( pUserSession )
		{
			pUserSession->SetLastTimedRewardUpdate( m_rtimeScoreCalculated );
		}

		// Check for crediting time played to another app
		// !KLUDGE! We really don't need to keep the steam ID locked while we
		// wait on this webapi to complete.  but currently this is only on beta,
		// so not worth optimizing.
		if ( m_unScoreToRecord > unRewardPoints )
		{
			YieldingSendCreditTimePlayed( m_steamIDUser, m_unScoreToRecord - unRewardPoints );
		}

		return true;
	}

private:
	CSteamID m_steamIDUser;
	uint32 m_unScoreToRecord;
	uint32 m_unNextRewardAt;
	uint32 m_unNextSupplyCrateAt;
	RTime32 m_rtimeScoreCalculated;
};


// -------------------------------------------------------------------------
// Purpose: Returns a CEconItem created for this user based on the pTimedReward
// -------------------------------------------------------------------------
CEconItem* CEconUserSession::DropItem( const CTimedItemRewardDefinition *pTimedReward )
{
	if ( pTimedReward->GetChance() > 0.0f && RandomFloat() <= pTimedReward->GetChance() )
	{
		CGCSharedObjectTypeCache *pTypeCache = GetSOCache()->GetTypeCache( CEconItem::k_nTypeID, true );
		const uint32 unMaxItemsForReward = GetNumBackpackSlots() + (uint32)cv_max_items_for_reward_delta.GetInt();
		if( pTypeCache->GetCount() <= unMaxItemsForReward )
		{
			CEconItem *pItem = NULL;

			// If we have a loot list, we use that first. Otherwise, we find something that matches the criteria.
			const CEconLootListDefinition *pLL = pTimedReward->GetLootList();
			if ( pLL )
			{
				pItem = pLL->GenerateSingleRollSingleItem( m_pGameAccount );
			}
			else
			{
				pItem = GEconManager()->GetItemFactory().CreateRandomItem( m_pGameAccount, pTimedReward->GetCriteria() );
			}			
			if ( pItem == NULL )
			{
				EmitError( SPEW_GC, "Could not create a random item for time-based reward.\n" );
			}
			return pItem;
		}
	}
	return NULL;
}

// -------------------------------------------------------------------------
// Purpose: Checks to see if the user qualifies for one or more item rewards
//			and gives them the items if they do
// -------------------------------------------------------------------------
void CEconUserSession::RunTimedRewards()
{
	VPROF_BUDGET( "CEconUserSession::RunTimedRewards()", VPROF_BUDGETGROUP_STEAM );

	if ( !GetSteamIDGS().BGameServerAccount() )
		return;

	// Make sure this session is allowed to gain items
	if( !GetEconSOCache()->BAllowedToGainItems_TimedRewards() )
		return;

	// Get the session so we can access it, we're not getting it locked
	// and we're not in a job so no yielding functions
	CGCGSSession *pGSSession = GGCGameBase()->FindGSSession( GetSteamIDGS() );
	if( !pGSSession )
	{
		// Huh, it appears the GC has gone away without updating us. We'd better leave it
		EmitError( SPEW_GC, "Could not get GSSession for GS %s in RunTimedRewards, leaving server\n", GetSteamIDGS().Render() );
		BLeaveServer();
		return;
	}

	eTimedRewardType eTimedRewardDrop = GetEconSOCache()->GetIsFreeAccount() ? kTimedRewards_FreeTrialDrop : kTimedRewards_RegularDrop;
	const CTimedItemRewardDefinition *pRegularDrop = GEconManager()->GetItemSchema()->GetTimedReward( eTimedRewardDrop );
	const CTimedItemRewardDefinition *pSupplyCrateDrop = GEconManager()->GetItemSchema()->GetTimedReward( kTimedRewards_SupplyCrate );
	if ( pRegularDrop == NULL || pSupplyCrateDrop == NULL )
		return;

	// make sure the cap is still right
	RTime32 unNow = CRTime::RTime32TimeCur();
	if( BWeekShouldRollover( m_pGameAccount->Obj().m_unLastCapRollover, unNow ) && !m_pPointRolloverJob )
	{
		m_pPointRolloverJob = new CJobRolloverPointCap( GetSteamID() );
		m_pPointRolloverJob->StartJob( NULL );
	}

	// early out if the number of reward points hasn't changed
	uint32 unCurrentScore = CalculateRewardPoints( pGSSession->GetUserCount() );
	if( unCurrentScore == m_unLastTimedRewardProcessed )
		return;

	// if we still have a reward job from the last reward, don't check again
	if( GGCGameBase()->GetJobMgr().BJobExists( m_jobIDReward ) )
		return;

	uint32 unNextDropAt = m_pGameAccount->Obj().m_unNextRewardAt;
	uint32 unNextSupplyCrateAt = m_pGameAccount->Obj().m_unNextSupplyCrateAt;

	bool bGiveRegularDrop = unNextDropAt && unNextDropAt <= unCurrentScore;
	bool bGiveSupplyCrate = unNextSupplyCrateAt && unNextSupplyCrateAt <= unCurrentScore;

	// Detect the case where we've reduced the drop rate times below the next drop for this player, or where we have no database entry for this player yet.
	if ( !bGiveRegularDrop || !bGiveSupplyCrate )
	{
		bool bStartJob = false;
		if ( !unNextDropAt || (unNextDropAt > (unCurrentScore + pRegularDrop->GetMaxFrequency())) )
		{
			unNextDropAt = unCurrentScore + pRegularDrop->GetRandomFrequency();
			bStartJob = true;
		}
		if ( !unNextSupplyCrateAt || (unNextSupplyCrateAt > (unCurrentScore + pSupplyCrateDrop->GetMaxFrequency())) )
		{
			unNextSupplyCrateAt = unCurrentScore + pSupplyCrateDrop->GetRandomFrequency();
			bStartJob = true;
		}		
		if ( bStartJob )
		{
			CJob *pJob = new CJobRecordItemRewardPoints( GetSteamID(), m_pGameAccount->Obj().m_unRewardPoints, unNextDropAt, unNextSupplyCrateAt, CRTime::RTime32TimeCur() );
			pJob->StartJob( NULL );
		}
	}

	// dropping a regular item or a supply crate?
	if ( bGiveRegularDrop || bGiveSupplyCrate )
	{
		// Push ahead the drop time now. 
		// We push ahead off the time we rewarded (now), not the time they were supposed to get an item.
		if ( bGiveRegularDrop )
		{
			unNextDropAt = unCurrentScore + pRegularDrop->GetRandomFrequency();
		}
		if ( bGiveSupplyCrate )
		{
			unNextSupplyCrateAt = unCurrentScore + pSupplyCrateDrop->GetRandomFrequency();
		}

		CEconItem *pItem = bGiveRegularDrop ? DropItem( pRegularDrop ) : NULL;
		CEconItem *pSupplyCrate = bGiveSupplyCrate ? DropItem( pSupplyCrateDrop ) : NULL;

		if ( pItem || pSupplyCrate )
		{
			CJob *pJob = new CJobAddTimeRewardItemToUser( GetSteamID(), 
				pItem, 
				pSupplyCrate,
				k_EItemActionAwardTime, 
				unCurrentScore,	// This is written in the Data piece in the audit for the item drop
				unCurrentScore, 
				unNextDropAt,
				unNextSupplyCrateAt,
				CRTime::RTime32TimeCur() );

			pJob->StartJob( NULL );
			m_jobIDReward = pJob->GetJobID();
		}
	}

	m_unLastTimedRewardProcessed = unCurrentScore;
}


// -------------------------------------------------------------------------
// Purpose: Checks to see if the GC has any messages it wants to broadcast
// and if so, sends a message to this connect client
// -------------------------------------------------------------------------
void CEconUserSession::CheckForMessagesToBroadcast()
{
	if ( GGCGameBase()->GetBroadcastedMessageCounter() != m_ulLastBroadcastedMessageCounter )
	{
		const CGCEcon::tMessagesToBroadcast& messages = GGCGameBase()->GetMessagesToBroadcast();
		FOR_EACH_MAP( messages, idx )
		{
			uint64 key = messages.Key( idx );
			// @note Tom Bui: I *really* hope this never wraps...
			if ( key > m_ulLastBroadcastedMessageCounter )
			{
				const GCMsgToBroadcast& msg = messages[idx];
				GGCGameBase()->BSendGCMsgToClient( GetSteamID(), *msg.m_pMessage );
			}			
		}
		m_ulLastBroadcastedMessageCounter = GGCGameBase()->GetBroadcastedMessageCounter();
	}
}

// -------------------------------------------------------------------------
// Purpose: kick players if they are playing on a game server when they are not allowed
// except on listen servers
// -------------------------------------------------------------------------
void CEconUserSession::CheckPlayOnGameServerEligibility()
{
	// Cache away...
	CEconGameAccountClient *pGameAccountClient = GetEconSOCache()->GetGameAccountClient();
	bool bAllowedToPlayOnGameServers = GetEconSOCache()->BAllowedToPlayOnGameServers();
	if ( bAllowedToPlayOnGameServers != pGameAccountClient->Obj().eligible_for_online_play() )
	{
		pGameAccountClient->Obj().set_eligible_for_online_play( bAllowedToPlayOnGameServers );
		GetEconSOCache()->DirtyObjectField( pGameAccountClient, CSOEconGameAccountClient::kEligibleForOnlinePlayFieldNumber );
		GetEconSOCache()->SendNetworkUpdates( pGameAccountClient );
	}

	// Override this method and do game specific kicking after calling the base.
}

// -------------------------------------------------------------------------
// Purpose: Schedules a commit of the user's item reward points
// -------------------------------------------------------------------------
void CEconUserSession::RecordRewardPoints( CGCGSSession *pGSSession )
{
	uint32 unNewScore = CalculateRewardPoints( pGSSession->GetUserCount() );
	if( unNewScore != m_pGameAccount->Obj().m_unRewardPoints )
	{
		CJob *pJob = new CJobRecordItemRewardPoints( GetSteamID(), unNewScore, m_pGameAccount->Obj().m_unNextRewardAt, m_pGameAccount->Obj().m_unNextSupplyCrateAt,CRTime::RTime32TimeCur() );
		pJob->StartJob( NULL );
	}
}


// -------------------------------------------------------------------------
// Purpose: Compares two CEconItems by definition index for sorting 
//			purposes
// -------------------------------------------------------------------------
int CompareEconItemsByDefIndex( CEconItem * const *pLHS, CEconItem * const *pRHS )
{
	return (int)(*pRHS)->GetDefinitionIndex() - (int)(*pLHS)->GetDefinitionIndex();
}


// -------------------------------------------------------------------------
// Purpose: Schedules a writeback of the user's item reward points
// -------------------------------------------------------------------------
void CEconUserSession::YieldingDiscardExtraItems()
{
	MEM_ALLOC_CREDIT_("StartPlaying - DiscardExtraItems" );

	VPROF_BUDGET( "CEconUserSession::YieldingDiscardExtraItems()", VPROF_BUDGETGROUP_STEAM );

	CGCSharedObjectTypeCache *pTypeCache = GetSOCache()->GetTypeCache( CEconItem::k_nTypeID );
	const uint32 unMaxItems = GetNumBackpackSlots() + (uint32)cv_max_items_in_inventory_delta.GetInt();
	if( !pTypeCache || pTypeCache->GetCount() <= unMaxItems )
		return;

	// fill up a vector with all this guy's items and sort it by definition index
	CUtlVector<CEconItem *> vecItems;
	for( uint32 unItem = 0; unItem < pTypeCache->GetCount(); unItem++ )
	{
		vecItems.AddToTail( (CEconItem *)pTypeCache->GetObject( unItem ) );
	}
	vecItems.Sort( CompareEconItemsByDefIndex );

	// figure out how many items we need to nuke
	uint32 unCountToDestroy = pTypeCache->GetCount() - unMaxItems;

	// destroy those in two passes:
	// 1. Only discard duplicates that are unclaimed
	// 2. Discard dups from the backpack
	bool bUnclaimedOnly = true;
	for( int iPass = 0; iPass < 2 && unCountToDestroy > 0; iPass++, bUnclaimedOnly = false )
	{
		uint32 unLastDefIndex = 0xFFFFFFFF;
		FOR_EACH_VEC( vecItems, nItem )
		{
			CEconItem *pItem = vecItems[nItem];
			if( !pItem )
				continue;

			if( ( pItem->GetDefinitionIndex() == unLastDefIndex) && ( !bUnclaimedOnly || IsUnacknowledged(pItem->GetInventoryToken()) ) )
			{
				if( BYieldingDeleteItem( pItem, k_EItemActionLimitExceeded, unMaxItems ) )
				{
					unCountToDestroy--;
					vecItems[nItem] = NULL;
					pItem = NULL;
				}

				if( unCountToDestroy == 0 )
					break;
			}
			else
			{
				unLastDefIndex = pItem->GetDefinitionIndex();
			}
		}
	}
	Assert( unCountToDestroy == 0 );
}

// -------------------------------------------------------------------------
// Purpose: Schedules a writeback of the user's item reward point cap
// -------------------------------------------------------------------------
void CEconUserSession::YieldingRolloverPointCap( )
{
	Assert( m_pPointRolloverJob == &GJobCur() );

	RTime32 unNow = CRTime::RTime32TimeCur();
	uint32 unCurrentPoints = CalculateRewardPoints();

	CSchGameAccount schOldValues = m_pGameAccount->Obj();

	if( m_pGameAccount->Obj().m_unLastCapRollover == 0 )
	{
		// If we never had a cap, set the cap to the current number of points
		// so that we won't get any rollover bonus the first time.
		m_pGameAccount->Obj().m_unLastCapRollover = unNow - k_cSecondsPerWeek;
		m_pGameAccount->Obj().m_unPointCap = unCurrentPoints;
	}

	while( BWeekShouldRollover( m_pGameAccount->Obj().m_unLastCapRollover, unNow) )
	{
		uint32 unNewCap = cv_max_points_per_week.GetInt();
		unNewCap += RandomInt( 0, cv_max_points_per_week_range.GetInt() );

		uint32 unRollover = (uint32)( cv_point_cap_rollover.GetFloat() * (float)( m_pGameAccount->Obj().m_unPointCap - unCurrentPoints ) );

		m_pGameAccount->Obj().m_unPointCap = unCurrentPoints + MIN( (uint32)cv_max_point_cap.GetInt(), unNewCap + unRollover );
		m_pGameAccount->Obj().m_unLastCapRollover += k_cSecondsPerWeek;
	}

	GetSOCache()->DirtyObjectField( m_pGameAccount, CSchGameAccount::k_iField_unPointCap );
	GetSOCache()->DirtyObjectField( m_pGameAccount, CSchGameAccount::k_iField_unLastCapRollover );
	GGCGameBase()->AddCacheToWritebackQueue( GetSOCache() );

	// record the old point total for debugging
	if( cv_write_point_cap_audit.GetBool() )
	{
		CSQLAccess sqlAccess;

		CSchPointCapAudit schAudit;
		schAudit.m_unAccountID = schOldValues.m_unAccountID;
		schAudit.m_unRewardPoints = unCurrentPoints;
		schAudit.m_unNextRewardAt = schOldValues.m_unNextRewardAt;
		schAudit.m_unPointCap = schOldValues.m_unPointCap;
		schAudit.m_unLastCapRollover = schOldValues.m_unLastCapRollover;
		schAudit.m_RTime32Stamp = CRTime::RTime32TimeCur();

		sqlAccess.BYieldingInsertRecord( &schAudit );
	}

	m_pPointRolloverJob = NULL;
}


// -------------------------------------------------------------------------
// Purpose: Returns true if the week should rollover
// -------------------------------------------------------------------------
bool CEconUserSession::BWeekShouldRollover( RTime32 unStartTime, RTime32 unEndTime )
{
	if( unStartTime > unEndTime )
		return false;

	// If the difference is more than 6 days, we crossed a week boundary
	uint32 unElapsed = unEndTime - unStartTime;
	if ( unElapsed >= k_cSecondsPerWeek )
	{
		return true;
	}
	else
	{
		CRTime timeStart( unStartTime );
		CRTime timeEnd( unEndTime );

		// get day of week shifted so that 0 is Thursday
		int nDayStart = ( timeStart.GetDayOfWeek() + 3) % 7;
		int nDayEnd = ( timeEnd.GetDayOfWeek() + 3) % 7;

		return unElapsed >= k_cSecondsPerDay && nDayEnd <= nDayStart;
	}
}


// -------------------------------------------------------------------------
// Purpose: Clear all trade request data
// -------------------------------------------------------------------------
void CEconUserSession::OnTradeRequestInitiated()
{
	m_rtLastTradeRequest_Initiated = CRTime::RTime32TimeCur();
}


// -------------------------------------------------------------------------
// Purpose: Returns the number of backpack slots allowed for this user
// -------------------------------------------------------------------------
uint32 CEconUserSession::GetNumBackpackSlots()
{
	return GetEconSOCache()->GetNumBackpackSlots();
}


// -------------------------------------------------------------------------
// Purpose: Dumps useful information about the TF user session
// -------------------------------------------------------------------------
void CEconUserSession::Dump( bool bFull ) const
{
	CGCUserSession::Dump( bFull );

	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tPoints: %d of %d; points stored at %s. Cap set at %s\n", 
		CalculateRewardPoints( ), m_pGameAccount->Obj().m_unPointCap, 
		CRTime::Render( m_unLastTimedRewardUpdate ),
		CRTime::Render( m_pGameAccount->Obj().m_unLastCapRollover ) );
}


// -------------------------------------------------------------------------
// Purpose: If the user isn't in a valid experiment, add them to one
// -------------------------------------------------------------------------
void CEconUserSession::YieldingHandleExperiments()
{
	MEM_ALLOC_CREDIT_("StartPlaying - HandleExpiriments" );
	VPROF_BUDGET( "CEconUserSession::YieldingHandleExperiments()", VPROF_BUDGETGROUP_STEAM );

	CUtlVector< CExperimentDefinition > &experimentDefs = GEconManager()->GetItemSchema()->GetExperiments();
	CGCSharedObjectTypeCache *pItemTypeCache = GetSOCache()->GetTypeCache( CEconExperiment::k_nTypeID, true );
	for ( uint32 i = 0; i < pItemTypeCache->GetCount(); ++i )
	{
		CEconExperiment *pExperiment = (CEconExperiment*)pItemTypeCache->GetObject( i );
		if ( pExperiment == NULL )
		{
			continue;
		}
		if ( pExperiment->Obj().m_unExperimentID >= (uint32)experimentDefs.Count() )
		{
			continue;
		}
		CExperimentDefinition &experimentDef = experimentDefs[ pExperiment->Obj().m_unExperimentID ];
		if ( experimentDef.IsEnabled() )
		{
			// for now, can only be in one active experiment at a time
			return;
		}
	}

	// not in any active experiment, find one
	CUtlVector< uint32 > vecEligibleExperiments;
	FOR_EACH_VEC( experimentDefs, i )
	{
		CExperimentDefinition &experimentDef = experimentDefs[i];
		if ( experimentDef.IsEnabled() && experimentDef.IsFull() == false )
		{
			vecEligibleExperiments.AddToTail( i );
		}
	}
	if ( vecEligibleExperiments.Count() == 0 )
	{
		return;
	}
	uint32 experimentID = vecEligibleExperiments[ RandomInt( 0, vecEligibleExperiments.Count() - 1 ) ];
	CExperimentDefinition &experimentDef = experimentDefs[ experimentID ];
	uint32 groupNumber = 0;
	if ( experimentDef.ChooseGroup( groupNumber ) )
	{
		CEconExperiment *pExperiment = new CEconExperiment();
		pExperiment->Obj().m_unAccountID = GetSteamID().GetAccountID();
		pExperiment->Obj().m_unExperimentID = experimentID;
		pExperiment->Obj().m_unGroupNumber = groupNumber;
		pExperiment->Obj().m_RTime32Stamp = CRTime::RTime32TimeCur();

		CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( "AddExperiment" );

		// add experiment to DB
		if ( pExperiment->BYieldingAddInsertToTransaction( sqlAccess ) == false )
		{
			delete pExperiment;
			return;
		}

		// update number of participants in the experiment group
		uint32 unNumParticipants = experimentDef.GetGroups()[ groupNumber ].m_unNumParticipants;
		CSchExperimentGroup experimentGroupRow;
		experimentGroupRow.m_unExperimentID = experimentDef.GetID();
		experimentGroupRow.m_unGroupNumber = groupNumber;
		experimentGroupRow.m_unNumParticipants = unNumParticipants;
		static const CColumnSet csWhere = CSET_2_COL( CSchExperimentGroup, k_iField_unExperimentID, k_iField_unGroupNumber );
		static const CColumnSet csUpdate = CSET_1_COL( CSchExperimentGroup, k_iField_unNumParticipants );
		if ( sqlAccess.BYieldingUpdateRecord( experimentGroupRow, csWhere, csUpdate ) == false )
		{
			delete pExperiment;
			return;
		}

		if ( !sqlAccess.BCommitTransaction() )
		{
			delete pExperiment;
			return;
		}

		GetSOCache()->AddObject( pExperiment );		
	}
}


// -------------------------------------------------------------------------
// Purpose: Return true if the player is eligible to receive: "Employee Badge"
// -------------------------------------------------------------------------
bool CEconUserSession::BHasItemAudit( EItemAction eAction, uint32 unData )
{
	FOR_EACH_VEC( m_vecItemAudit, nAudit )
	{
		const SessionItemAudit_t & audit = m_vecItemAudit[nAudit];
		if( audit.m_eAction == eAction && audit.m_unData == unData )
			return true;
	}

	return false;
}


// -------------------------------------------------------------------------
// Purpose: Return true if the player is eligible to receive: "Employee Badge"
// -------------------------------------------------------------------------
bool CEconUserSession::BYieldingLoadAuditHistory()
{
	MEM_ALLOC_CREDIT_("StartPlaying - LoadAuditHistory" );

	VPROF_BUDGET( "CEconUserSession::BYieldingLoadAuditHistory()", VPROF_BUDGETGROUP_STEAM );

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( GetSteamID().GetAccountID() );
	CUtlVector<CSchItemAudit> vecActual;

	static CFmtStr1024 sQuery;
	if( sQuery.Length() == 0 )
	{
		sQuery = "OwnerID = ? AND Action IN (";
		bool bFirst = true;
		for( int i=0; i<255; i++) // this is stored in a uint8. No room for more than 255
		{
			if( !BIsCachedAuditAction( (EItemAction)i ) )
				continue;

			if( !bFirst )
			{
				sQuery += ", ";
			}

			sQuery.AppendFormat( "%d", i );
			bFirst = false;
		}
		sQuery.Append( ")" );
		Assert( sQuery.Length() < 1023 ); // make sure we aren't overflowing now
	}

	static const CColumnSet csRead = CSET_3_COL( CSchItemAudit, k_iField_ulItemID, k_iField_unData, k_iField_eAction ); 
	if ( !sqlAccess.BYieldingReadRecordsWithWhereClause( &vecActual, sQuery, csRead ) )
	{
		EmitError( SPEW_GC, "Unable to read audit records for %s\n", GetSteamID().Render() );
		m_bAuditRecordsRead = false;
		return false;
	}

	m_vecItemAudit.EnsureCapacity( vecActual.Count() );
	FOR_EACH_VEC( vecActual, nAudit )
	{
		RecordAuditRecord( vecActual[nAudit] );
	}
	m_bAuditRecordsRead = true;

	return true;
}


// -------------------------------------------------------------------------
// Purpose:
// -------------------------------------------------------------------------
void CEconUserSession::RecordAuditRecord( const CSchItemAudit & schAudit )
{
	if( !BIsCachedAuditAction( (EItemAction)schAudit.m_eAction ) )
		return;

	MEM_ALLOC_CREDIT_("CEconUserSession::RecordAuditRecord" );
	SessionItemAudit_t audit;
	audit.m_ulItemID = schAudit.m_ulItemID;
	audit.m_unData = schAudit.m_unData;
	audit.m_eAction = (EItemAction)schAudit.m_eAction;
	m_vecItemAudit.AddToTail( audit );
}


// -------------------------------------------------------------------------
// Purpose: Return true if the item audit action is supposed to be cached
// -------------------------------------------------------------------------
bool CEconUserSession::BIsCachedAuditAction( EItemAction eAction )
{
	switch( eAction )
	{
	case k_EItemActionAwardAchievement:
	case k_EItemActionCrossGameAchievement:
	case k_EItemActionPackageItem:
	case k_EItemActionPackageItem_Revoked:
	case k_EItemActionAutoGrantItem:
	case k_EItemActionSteamWorkshopContributor:
		return true;

	default:
		return false;
	}
}


// -------------------------------------------------------------------------
// Purpose: Check for expiring items and delete them if necessary
// -------------------------------------------------------------------------
void CEconUserSession::YieldingExpireItems()
{
	MEM_ALLOC_CREDIT_("StartPlaying - ExpireItems" );
	VPROF_BUDGET( "CEconUserSession::YieldingExpireItems()", VPROF_BUDGETGROUP_STEAM );

	AssertRunningJob();

	// if we're already running an expiration job, no need to check to start another
	if( GGCBase()->GetJobMgr().BJobExists( m_jobIDExpireItems ) && m_jobIDExpireItems != GJobCur().GetJobID() )
		return;

	CSQLAccess sqlAccess;
	CSharedObjectTransaction soTrans( sqlAccess, "ExpiredItems" );

	static CSchemaAttributeDefHandle pExpirationAttrib( "expiration date" );
	
	// walk through the items looking for stuff to expire
	m_rtFirstItemExpiration = 0xFFFFFFFF;
	CEconSharedObjectCache *pCache = GetEconSOCache();
	CSharedObjectTypeCache *pTypeCache = pCache->GetTypeCache( CEconItem::k_nTypeID, true );
	for( uint32 i=0; i<pTypeCache->GetCount(); i++ )
	{
		CEconItem *pItem = (CEconItem *)pTypeCache->GetObject( i );

		RTime32 time_ExpirationDate = 0;

		// SUPPORT FOR NEW EXPIRATION DATE ATTRIBUTE:
		if ( pExpirationAttrib )
		{
			float flValue = 0;
			if ( pItem->HasAttribute( pExpirationAttrib->GetDefinitionIndex(), *GEconManager()->GetItemSchema(), &flValue ) )
			{
				// This item has an expiration attribute!
				time_ExpirationDate = *(RTime32*) &flValue;
			}
		}

		// SUPPORT FOR OLD, STATIC DEF EXPIRATION DATES:
		if ( !time_ExpirationDate )
		{
			CEconItemDefinition *pDefn = GEconManager()->GetItemSchema()->GetItemDefinition( pItem->GetDefinitionIndex() );
			time_ExpirationDate = pDefn->GetExpirationDate();
		}

		if ( !time_ExpirationDate )
			continue;

		if ( time_ExpirationDate < CRTime::RTime32TimeCur() )
		{
			EItemAction iItemAction = k_EItemActionExpired;
			if ( pItem->GetOrigin() == kEconItemOrigin_PreviewItem )
			{
				iItemAction = k_EItemActionPreviewItem_EndPreviewPeriodExpired;

				// Perform this check again when the special discount period ends.
				m_rtFirstItemExpiration = min( CRTime::RTime32TimeCur() + GEconManager()->GetPriceSheet()->GetBonusDiscountPeriod(), m_rtFirstItemExpiration );

				// Send the player a notification that their preview period item was removed.
				GCSDK::CGCMsg<MsgGCItemPreviewExpireNotification_t> msg( k_EMsgGCItemPreviewExpireNotification );
				msg.Body().m_unItemDefIndex = pItem->GetDefinitionIndex();
				GGCEcon()->BSendGCMsgToClient( GetSteamID(), msg );

				// Record this event in the database.
				CSchItemPreviews dbEvent;
				dbEvent.m_RTime32Stamp = CRTime::RTime32TimeCur();
				dbEvent.m_unAccountID = GetSteamID().ConvertToUint64();
				dbEvent.m_unItemID = pItem->GetItemID();
				dbEvent.m_unItemDefIndex = pItem->GetDefinitionIndex();
				dbEvent.m_unNewItemID = 0;
				dbEvent.m_unEventID = k_EEconItemPreview_Expired;
				soTrans.GetSQLAccess().BYieldingInsertRecord( &dbEvent );
			}

			soTrans.BRemoveObject( pCache, pItem );
			YieldingAddAuditRecord( &sqlAccess, pItem, GetSteamID().GetAccountID(), iItemAction, 0 );
		}
		else
		{
			m_rtFirstItemExpiration = min( time_ExpirationDate, m_rtFirstItemExpiration );
		}
	}

	if( !soTrans.BYieldingCommit( true ) )
	{
		EmitError( SPEW_GC, "Failed to commit item expiration for %s\n", GetSteamID().Render( ) );
		return;
	}

	YieldingExpirePreview();
}

// -------------------------------------------------------------------------
// Purpose: Check for expiring preview state and clean it up.
// -------------------------------------------------------------------------
void CEconUserSession::YieldingExpirePreview()
{
	CSQLAccess sqlAccess;
	CSharedObjectTransaction soTrans( sqlAccess, "Preview State Expiration" );

	// Check to see if we need to expire the users item preview state.
	CEconGameAccount *pGameAccount = GetEconSOCache()->GetGameAccount();
	if ( !pGameAccount )
		return;
	CEconGameAccountClient *pGameAccountClient = GetEconSOCache()->GetGameAccountClient();
	if ( !pGameAccountClient )
		return;

	RTime32 previewTime = pGameAccount->Obj().m_rtime32PreviewTime;
	RTime32 curTime = CRTime::RTime32TimeCur();
	RTime32 timePassed = curTime - previewTime;
	if ( timePassed < ( GEconManager()->GetPriceSheet()->GetPreviewPeriod() + GEconManager()->GetPriceSheet()->GetBonusDiscountPeriod() ) )
		return;

	soTrans.AddManagedObject( GetEconSOCache(), pGameAccount );
	pGameAccount->Obj().m_rtime32PreviewTime = 0;
	pGameAccount->Obj().m_unPreviewItemDef = 0;
	soTrans.BModifiedObject( pGameAccount, CSchGameAccount::k_iField_rtime32PreviewTime );
	soTrans.BModifiedObject( pGameAccount, CSchGameAccount::k_iField_unPreviewItemDef );

	if( !soTrans.BYieldingCommit( true ) )
	{
		EmitError( SPEW_GC, "Failed to commit preview period expiration for %s\n", GetSteamID().Render( ) );
		return;
	}

	CEconUserSession *pSession = GGCGameBase()->YieldingGetLockedEconUserSession( GetSteamID() );
	if ( !pSession )
		return;

	pGameAccountClient->Obj().set_preview_item_def( 0 );
	pSession->GetSOCache()->DirtyObjectField( pGameAccountClient, CSOEconGameAccountClient::kPreviewItemDefFieldNumber );
	pSession->GetSOCache()->SendNetworkUpdates( pGameAccountClient );
}

//-----------------------------------------------------------------------------
// Purpose: WebAPI to credit time played from another game
//-----------------------------------------------------------------------------
class CCreditTimePlayedJob : public CWebAPIJob
{
public:
	CCreditTimePlayedJob( CGCEcon *pGC ) : m_pGC( pGC ), CWebAPIJob( pGC ) {}
	virtual ~CCreditTimePlayedJob() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconItems", "CreditTimePlayed" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleCreditTimePlayedV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleCreditTimePlayedV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
		CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

		CUtlString msg;
		EResult result = BYieldingReallyHandleCreditTimePlayedV001( pHTTPRequest, msg );
		pRoot->CreateChildObject( "status" )->SetInt32Value( result );

		// Loggish.  Log everything for now.
		if ( result == k_EResultOK )
		{
			EmitInfo( SPEW_GC, 4, LOG_ALWAYS, "CreditTimePlayed OK. %s.  SteamID=%s, nPoints=%d, AppID=%d\n",
				msg.String(),
				m_steamIDPlayer.Render(),
				m_nPoints,
				m_nAppID
			);
		}
		else
		{
			EmitWarning( SPEW_GC, 1, "CreditTimePlayed FAILED with code %d. %s.  SteamID=%s, nPoints=%d, AppID=%d\n",
				result,
				msg.String(),
				m_steamIDPlayer.Render(),
				m_nPoints,
				m_nAppID
			);
			pRoot->CreateChildObject( "statusDetail" )->SetStringValue( msg );
		}

		return true;
	}

private:

	CSteamID m_steamIDPlayer;
	uint32 m_nPoints;
	uint32 m_nAppID;

	EResult BYieldingReallyHandleCreditTimePlayedV001( CHTTPRequest *pHTTPRequest, CUtlString &msg )
	{
		m_steamIDPlayer = pHTTPRequest->GetPOSTParamUInt64( "SteamID", 0 );
		m_nPoints = pHTTPRequest->GetPOSTParamUInt32( "Points", 0 );
		m_nAppID = pHTTPRequest->GetPOSTParamUInt32( "AppID", 0 );

		if( !m_steamIDPlayer.IsValid() )
		{
			msg = "Invalid 'SteamID' parameter";
			return k_EResultInvalidParam;
		}

		if( m_nPoints < 1 || m_nPoints > (uint32)cv_credittimeplayed_recv_max.GetInt() )
		{
			msg = "Invalid 'Points' Parameter";
			return k_EResultInvalidParam;
		}

		if( m_nAppID == 0 )
		{
			msg = "Invalid 'AppID' Parameter";
			return k_EResultInvalidParam;
		}
		if ( m_nAppID != (uint32)cv_credittimeplayed_recv_fromappid.GetInt() )
		{
			msg = "Not allowed to credit time from this AppID";
			return k_EResultAccessDenied;
		}

		// Lock their Steam ID
		CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache*)m_pGC->YieldingGetLockedSOCache( m_steamIDPlayer );
		CEconGameAccount *pGameAccount = pSOCache ? pSOCache->GetGameAccount() : NULL;

		// Update the game account
		if ( pSOCache == NULL || pGameAccount == NULL )
		{
			msg = "Unable to locate account for that Steam ID";
			return k_EResultInvalidSteamID;
		}

		// Make sure they don't have a session
		if ( m_pGC->FindEconUserSession( m_steamIDPlayer ) != NULL )
		{
			msg = "Player is already playing this game, cannot double-credit time!";
			return k_EResultAccessDenied;
		}

		// Credit the points, but leave all other fields unchanged
		uint32 nOldScore = pGameAccount->Obj().m_unRewardPoints;
		uint32 nNewScore = nOldScore + m_nPoints;
		if ( nNewScore > pGameAccount->Obj().m_unPointCap )
		{
			nNewScore = pGameAccount->Obj().m_unPointCap;
		}

		pGameAccount->Obj().m_unRewardPoints = nNewScore;

		pSOCache->DirtyObjectField( pGameAccount, CSchGameAccount::k_iField_unRewardPoints );

		// Queue to flush these changes to disk
		m_pGC->AddCacheToWritebackQueue( pSOCache );

		msg.Format( "%d points credited, %d -> %d", m_nPoints, nOldScore, nNewScore );
		return k_EResultOK;
	}

protected:
	CGCEcon *m_pGC;
};


REG_WEBAPI_JOB( CGCEcon, CCreditTimePlayedJob, "CCreditTimePlayedJob", k_EServerTypeGC ) 
