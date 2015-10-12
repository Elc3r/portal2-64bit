//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "gcsdk/sqlaccess/sqlaccess.h"
#include "econ_gc.h"
#include "econ_experiment.h"
#include "econ_jobs_store.h"
#include "econ_jobs_consumables.h"
#include "econ_assetapi_context.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//-----------------------------------------------------------------------------

GCConVar cv_session_startup_check_enable( "cv_session_startup_check_enable", "0" );
GCConVar cv_session_startup_check_num_tries( "cv_session_startup_check_num_tries", "48" ); // 4 minutes max in startup check
GCConVar cv_session_startup_check_wait_time( "cv_session_startup_check_wait_secs", "2" );

//-----------------------------------------------------------------------------

CGCEcon *g_pGCEcon = NULL;

CGCEcon *GGCEcon()
{
	return g_pGCEcon;
}

CGCEcon::CGCEcon()
	: CGCGameBase()
	, m_pStoreJobHandler( NULL )
	, m_mapPeriodicScores_PreviouslyHandledTimePeriods( DefLessFunc( int ) )
	, m_rtLastUpdateTime(0)
	, m_jobIDHourlyUpdate( k_GIDNil )
{
	g_pGCEcon = this;
}


CGCEcon::~CGCEcon()
{
	delete m_pStoreJobHandler;
}

//-----------------------------------------------------------------------------
// Purpose: Creates a Econ-specific subclass of CGCUserSession so it can store extra stuff.
// Input  : steamID - the user to create a session for
//			pSOCache - the shared object cache of that user
//-----------------------------------------------------------------------------
CGCUserSession *CGCEcon::CreateUserSession( const CSteamID & steamID, CGCSharedObjectCache *pSOCache ) const
{
	CEconUserSession *pSession = new CEconUserSession( steamID, pSOCache );
	if ( !pSession->BInit() )
	{
		delete pSession;
		return NULL;
	}
	else
	{
		return pSession;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Factory method to create a CGCSharedObjectCache
// Input  : &steamID - steamID that will own the CGCSharedObjectCache
// Output : Returns a new CGCSharedObjectCache
//-----------------------------------------------------------------------------
CGCSharedObjectCache *CGCEcon::CreateSOCache( const CSteamID &steamID )
{
	return new CEconSharedObjectCache( steamID );
}


//-----------------------------------------------------------------------------
// Purpose: Factory method to create a CGCStoreJobHandler
// Game specific gc's should override this if they need to interdict generic store jobs.
//-----------------------------------------------------------------------------
CGCEconStoreJobHandler* CGCEcon::GetStoreJobHandler( )
{
	if( !m_pStoreJobHandler )
		m_pStoreJobHandler = CreateStoreJobHandler();
	return m_pStoreJobHandler;
}
CGCEconStoreJobHandler* CGCEcon::CreateStoreJobHandler( )
{
	return new CGCEconStoreJobHandler();
}


//-----------------------------------------------------------------------------
// Purpose: Performs initialization of stuff that the game-specific GC needs to init.
//-----------------------------------------------------------------------------
bool CGCEcon::OnInit()
{
	if ( !CGCGameBase::OnInit() )
		return false;

	if ( !CEconContext::OnInit() )
	{
		return false;
	}

	if ( !GEconManager()->OnInit() )
	{
		return false;
	}

	m_rtLastUpdateTime = CRTime::RTime32TimeCur();

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Final step before the DLL is unloaded.
//-----------------------------------------------------------------------------
void CGCEcon::OnUninit( )
{
	CGCGameBase::OnUninit();

	CEconContext::OnUninit();

	GEconManager()->OnUninit();
}

//-----------------------------------------------------------------------------
// Purpose: Performs post-SQL init work.
//-----------------------------------------------------------------------------
bool CGCEcon::BYieldingFinishStartup()
{	
	bool bSuccess = Base::BYieldingFinishStartup();
	bSuccess &= GEconManager()->BYieldingFinishStartup();

	// what was the last time period we handled for each periodic score?
	{
		CUtlVector< CSchPeriodicScoreAccumulationLastHandled > vecRecords;
		CFmtStr1024 sStatement;
		static const CColumnSet csPeriodicScoreLastHandled = CSET_FULL( CSchPeriodicScoreAccumulationLastHandled );
		BuildSelectStatementText( &sStatement, csPeriodicScoreLastHandled );
		CSQLAccess sqlAccess;
		sqlAccess.BYieldingReadRecordsWithQuery< CSchPeriodicScoreAccumulationLastHandled >( &vecRecords, sStatement, csPeriodicScoreLastHandled );
		FOR_EACH_VEC( vecRecords, i )
		{
			const CSchPeriodicScoreAccumulationLastHandled& rec = vecRecords[i];
			m_mapPeriodicScores_PreviouslyHandledTimePeriods.Insert( rec.m_unEventID, rec.m_unTimePeriod );
		}
	}

	return bSuccess;
}

//-----------------------------------------------------------------------------
// Purpose: Performs post-startup work.
//-----------------------------------------------------------------------------
bool CGCEcon::BYieldingPostStartup()
{	
	bool bSuccess = Base::BYieldingPostStartup();
	if ( bSuccess )
	{
		YieldingStartPostStartupEconJobs();
	}

	return bSuccess;
}

//-----------------------------------------------------------------------------
// Purpose: A session is playing the game.
//-----------------------------------------------------------------------------
void CGCEcon::YieldingSessionStartPlaying( CGCUserSession *pSession )
{
	CGCGameBase::YieldingSessionStartPlaying( pSession );

	CEconUserSession *pEconSession = (CEconUserSession*) pSession;

	if ( !BYieldingStartupCheck( pSession->GetSteamID() ) )
	{
		return;
	}

	// Load all itemAudit records that we're likely to query.
	pEconSession->BYieldingLoadAuditHistory();

	// If the user has more items than they are allowed, throw some away.
	pEconSession->YieldingDiscardExtraItems();

	// Handle item auto-granting.
	GEconManager()->GetAutogrants().YieldingHandleAutogrants( pEconSession );

	// Handle experiments.
	pEconSession->YieldingHandleExperiments();

	// Expire any items.
	pEconSession->YieldingExpireItems();

	// Subscribe the owner of the cache to its own cache.
	pEconSession->GetSOCache()->AddSubscriber( pEconSession->GetSteamID() );

	// remove cached subscription message for this user, since this takes up a bunch of memory
	pEconSession->GetSOCache()->ClearCachedSubscriptionMessage();

	// Schedule granting of any missing achievement items
// 	CJob *pJob = new CGCJobDelayedGrantMissingItems( pSession->GetSteamID() );
// 	pJob->StartJob( NULL );

	// Run grant missing items inline in the start playing job
	GEconManager()->YieldingGrantMissingItems( pSession->GetSteamID() );
}

//-----------------------------------------------------------------------------
// Purpose: A session has ended playing the game.
//-----------------------------------------------------------------------------
void CGCEcon::YieldingSessionStopPlaying( CGCUserSession *pSession )
{
	CGCGameBase::YieldingSessionStopPlaying( pSession );

	CEconUserSession *pEconSession = (CEconUserSession*) pSession;

	GEconManager()->CleanupUserSession( pEconSession );

	// Unsubscribe from our so cache.
	pSession->GetSOCache()->RemoveSubscriber( pSession->GetSteamID() );
}

//-----------------------------------------------------------------------------
// Purpose: A game server has connected to the GC.
//-----------------------------------------------------------------------------
void CGCEcon::YieldingSessionStartServer( CGCGSSession *pSession )
{
	CGCGameBase::YieldingSessionStartServer( pSession );

	BYieldingStartupCheck( pSession->GetSteamID() );
}

//-----------------------------------------------------------------------------
// Purpose: A game server has disconnected from the GC.
//-----------------------------------------------------------------------------
void CGCEcon::YieldingSessionStopServer( CGCGSSession *pSession )
{
	CGCGameBase::YieldingSessionStopServer( pSession );

	RemoveSOCache( pSession->GetSteamID() );
	pSession->RemoveSOCache();
}

//-----------------------------------------------------------------------------
// Purpose: Loads all econ shared objects into the cache.
//-----------------------------------------------------------------------------
bool CGCEcon::BYieldingLoadSOCache( CGCSharedObjectCache *pSOCache )
{
	if( !pSOCache->GetOwner().BIndividualAccount() )
		return true;

	if ( !Base::BYieldingLoadSOCache( pSOCache ) )
		return false;

	CEconSharedObjectCache *pEconSOCache = (CEconSharedObjectCache*) pSOCache;
	if ( !GEconManager()->BYieldingLoadIndividualSOCache( pEconSOCache ) )
		return false;

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Perform any post-SQL startup work
//-----------------------------------------------------------------------------
bool CGCEcon::OnMainLoopOncePerFrame( CLimitTimer &limitTimer )
{
	bool bRet = CGCGameBase::OnMainLoopOncePerFrame( limitTimer );

	if ( !BIsStartupComplete() )
		return bRet;

	// Update the econ manager.
	GEconManager()->OnMainLoopOncePerFrame( limitTimer );

	// Perform a daily update.
	CRTime now;
	now.SetToCurrentTime();
	if ( now.GetDayOfYear() != m_rtLastUpdateTime.GetDayOfYear() )
	{
		OnDailyUpdate();
	}

	// And an hourly update.
	if ( now.GetHour() != m_rtLastUpdateTime.GetHour() )
	{
		OnHourlyUpdate();
	}
	m_rtLastUpdateTime = now;

	return bRet;
}


//-----------------------------------------------------------------------------
// Purpose: Lock a pair of Steam IDs while this object is in scope and automatically
//			unlock them when it falls out of scope. The first Steam ID needs to
//			be valid and the second can be empty, in which case only one will be
//			locked.
//
//			Note: construction does not lock the IDs (can't return success and
//			generally trying to avoid yielding in constructors) -- BYieldingPerformLock()
//			must be manually called.
//-----------------------------------------------------------------------------
class CScopedSteamIDLockPair
{
public:
	CScopedSteamIDLockPair( const CSteamID& a, const CSteamID& b )
		: m_bLockedSuccesfully( false )
		, m_a( a )
		, m_b( b )
	{
		// It would be nice to be able to assert in construction, but because this guy
		// lives at scope level, he may or may not know the data is valid when he gets
		// created. We assert in the lock itself.
		// Assert( m_a.IsValid() );
	}

	bool BYieldingPerformLock()
	{
		Assert( m_a.IsValid() );

		m_bLockedSuccesfully = BInternalYieldingPerformLock();
		return m_bLockedSuccesfully;
	}

	bool IsLocked() const
	{
		return m_bLockedSuccesfully;
	}

	~CScopedSteamIDLockPair()
	{
		if ( m_bLockedSuccesfully )
		{
			if ( m_b.IsValid() )
			{
				GGCEcon()->UnlockSteamID( m_b );
			}

			GGCEcon()->UnlockSteamID( m_a );
		}
	}

private:
	bool BInternalYieldingPerformLock()
	{
		if ( m_b.IsValid() )
		{
			return GGCEcon()->BYieldingLockSteamIDPair( m_a, m_b );
		}

		return GGCEcon()->BYieldingLockSteamID( m_a );
	}

private:
	bool m_bLockedSuccesfully;
	CSteamID m_a;
	CSteamID m_b;
};

//-----------------------------------------------------------------------------
// Purpose: Free the memory pointed to if this container object falls out of
//			scope. Intended for simple uses to not have to remember which objects
//			to clean up during early returns, etc.
//-----------------------------------------------------------------------------
template < typename T >
class CScopedPointerCleanupHelper
{
public:
	CScopedPointerCleanupHelper( T *pObject = NULL )
	{
		AssignPointer( pObject );
	}

	void AssignPointer( T *pObject )
	{
		m_pObject = pObject;
	}

	~CScopedPointerCleanupHelper()
	{
		delete m_pObject;
	}

private:
	T *m_pObject;
};

//-----------------------------------------------------------------------------
// Purpose: Update the PeriodicScoreAccumulationLastHandled table based on a
//			(so-far) successful update for this time period
//-----------------------------------------------------------------------------
bool BYieldingOnHandledPeriodicScoreTimePeriod( CSharedObjectTransaction *pTransaction, int iEventIndex, uint32 unCurrentTimePeriod )
{
	Assert( pTransaction );

	CSQLAccess& pSQL = pTransaction->GetSQLAccess();
	
	const char *pszUpdateOrInsert = "MERGE PeriodicScoreAccumulationLastHandled AS tblLastHandled " \
									"USING (SELECT ? AS EventID) AS tblThisEventLastHandled " \
									"ON (tblLastHandled.EventID = tblThisEventLastHandled.EventID) " \
									"WHEN MATCHED THEN " \
										"UPDATE SET tblLastHandled.TimePeriod = ? " \
									"WHEN NOT MATCHED BY TARGET THEN " \
										"INSERT (EventID, TimePeriod) VALUES (?, ?);";

	pSQL.AddBindParam( iEventIndex );			// USING (SELECT ... AS EventID)
	pSQL.AddBindParam( unCurrentTimePeriod );	// UPDATE SET ...
	pSQL.AddBindParam( iEventIndex );			// INSERT (EventId)
	pSQL.AddBindParam( unCurrentTimePeriod );	// INSERT (TimePeriod)

	const bool bQuerySuccess = pSQL.BYieldingExecute( "BYieldingOnHandledPeriodicScoreTimePeriod", pszUpdateOrInsert );

	pSQL.ClearParams();

	return bQuerySuccess;
}

//-----------------------------------------------------------------------------
// Purpose: Update the PeriodicScoreAccumulationGrantedReward table based on a
//			(so-far) successful grant
//-----------------------------------------------------------------------------
bool BYieldingOnHandledPeriodicScoreTimePeriodReward( CSharedObjectTransaction *pTransaction, int iEventIndex, uint32 unTimePeriod, uint32 unNewWinnerAccountID, const CEconItem *pGrantedItem )
{
	Assert( pTransaction );

	CSQLAccess& pSQL = pTransaction->GetSQLAccess();

	CSchPeriodicScoreAccumulationGrantedReward schGrantedReward;
	schGrantedReward.m_unEventID		= iEventIndex;
	schGrantedReward.m_unTimePeriod		= unTimePeriod;
	schGrantedReward.m_unAccountID		= unNewWinnerAccountID;
	schGrantedReward.m_unItemOriginalID = pGrantedItem->GetOriginalID();

	return pSQL.BYieldingInsertRecord( &schGrantedReward );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool BYieldingGrantAndRemovePeriodicScoreItemRewards( int iEventIndex, eEconPeriodicScoreEvents eEventType, uint32 unNewWinnerAccountID, uint32 unLastUpdatedTimePeriod, uint32 unTimePeriod, const CEconItemDefinition *pRewardItemDef )
{
	Assert( pRewardItemDef );

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Periodic Scores: Beginning processing for event index %i (type: %i)...\n", iEventIndex, eEventType );
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Periodic Scores:\t- previous/current time periods: %u / %u\n", unLastUpdatedTimePeriod, unTimePeriod );
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Periodic Scores:\t- new winner account ID: %u\n", unNewWinnerAccountID );
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Periodic Scores:\t- reward item definition: '%s'\n", pRewardItemDef->GetDefinitionName() );
	
	CSQLAccess sql;
	CScopedPointerCleanupHelper<CEconItem> ScopedItemPointer;

	// Unfortunately, the code has to do work that looks like:
	//		- do complicated work that may or may not involve creating new items in the database
	//		- wait for the database transaction to complete/fail
	//		- update the in-memory structures based on that success or failure
	// Because of that, we wind up having to declare a bunch of variables at a higher level because they're
	// used by both the inner scopes that set them and the final code that updates in-memory structures.
	CEconSharedObjectCache *pNewWinnerSOCache = NULL,
						   *pPreviousWinnerSOCache = NULL;
	CEconItem *pPreviousGrantedItem = NULL,					// if the item we granted last time period still exists, this will point to it
			  *pGrantedItem = NULL,							// if we granted an item to someone, whether the same winner or someone different, this will point to the reward item
			  *pNewItem = NULL;								// if we *created* a new item for the grant (the item changed hands), this will point to it (memory handled by ScopedItemPointer)

	// Figure out who the winner of the previous time period we handled was. We need to do this before
	// doing anything else because we need to understand which two Steam IDs to lock.
	static const CColumnSet csetGrantedReward = CSET_FULL( CSchPeriodicScoreAccumulationGrantedReward );

	uint32 unPreviousWinnerAccountID = 0;

	CSchPeriodicScoreAccumulationGrantedReward schGrantedReward;
	schGrantedReward.m_unEventID = iEventIndex;
	schGrantedReward.m_unTimePeriod = unLastUpdatedTimePeriod;
	if ( sql.BYieldingReadRecordWithWhereColumns( &schGrantedReward, csetGrantedReward, CSET_2_COL( CSchPeriodicScoreAccumulationGrantedReward, k_iField_unEventID, k_iField_unTimePeriod ) ) )
	{
		unPreviousWinnerAccountID = schGrantedReward.m_unAccountID;
	}

	// We have to create our transaction *after* doing the read above.
	CSharedObjectTransaction transaction( sql, "BYieldingGrantAndRemovePeriodicScoreItemRewards" );

	// Load our SO caches for the previous and current winners. It's possible at this point that the new winner
	// account and the previous winner account are the same!
	CSteamID steamIDNewWinner( unNewWinnerAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual ),
			 steamIDPreviousWinner( unPreviousWinnerAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );

	CScopedSteamIDLockPair ScopedSteamIDLock( steamIDNewWinner, steamIDPreviousWinner );

	// If we don't have a new winner account, we skip doing all of the item grant work. We still want to
	// do the high-level "we processed this time period" update work.
	if ( unNewWinnerAccountID != 0 )
	{
		if ( !ScopedSteamIDLock.BYieldingPerformLock() )
		{
			EmitError( SPEW_GC, CFmtStr( "Periodic score item grant (event: %i; time: %i): couldn't lock Steam IDs for current/previous winner! (Steam IDs: '%s', '%s')\n", 
										 iEventIndex, unTimePeriod,
										 steamIDNewWinner.Render(), steamIDPreviousWinner.Render() ) );
			return false;
		}

		pNewWinnerSOCache = GGCEcon()->YieldingFindOrLoadEconSOCache( steamIDNewWinner );
		if ( !pNewWinnerSOCache )
		{
			EmitError( SPEW_GC, CFmtStr( "Periodic score item grant (event: %i; time: %i): couldn't load SO cache for new winner! (Steam ID: '%s')\n",
										 iEventIndex, unTimePeriod,
										 steamIDNewWinner.Render() ) );
			return false;
		}

		// Not having a previous winner account is fine. It might be the first time we've handled this score.
		pPreviousWinnerSOCache = NULL;
		if ( unPreviousWinnerAccountID != 0 )
		{
			pPreviousWinnerSOCache = GGCEcon()->YieldingFindOrLoadEconSOCache( steamIDPreviousWinner );
			if ( !pPreviousWinnerSOCache )
			{
				EmitError( SPEW_GC, CFmtStr( "Periodic score item grant (event: %i; time: %i): couldn't load SO cache for previous winner! (Steam ID: '%s')\n",
											 iEventIndex, unTimePeriod,
											 steamIDPreviousWinner.Render() ) );
				return false;
			}
		}

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Periodic Scores:\t- previous winner account ID: %u\n", unPreviousWinnerAccountID );

		// Find an item granted previously if we have one.
		pPreviousGrantedItem = pPreviousWinnerSOCache
							 ? pPreviousWinnerSOCache->FirstFirstItemForOriginalID( schGrantedReward.m_unItemOriginalID )
							 : NULL;

		// If the previous winner was the same as the current winner, this item isn't going to change hats
		// so we can skip the new item construction. Note: this means that if someone gets granted the reward
		// for time period N, deletes the item, and then wins again for time period N+1, they won't get a new
		// item granted.
		pGrantedItem = pPreviousGrantedItem;

		if ( unNewWinnerAccountID != unPreviousWinnerAccountID )
		{
			// If we have a previous version of this item, make a copy of that to grant for the new reward. This
			// will copy over renames, history, etc.
			pNewItem = NULL;
			if ( pPreviousGrantedItem )
			{
				pNewItem = new CEconItem;
				*pNewItem = *pPreviousGrantedItem;
			}
			// If we don't have an older version of this item, grant a new version based on the item definition.
			else
			{
				pNewItem = GEconManager()->GetItemFactory().CreateSpecificItem( pNewWinnerSOCache->GetGameAccount(), pRewardItemDef->GetDefinitionIndex() );
			}

			Assert( pNewItem );
			pGrantedItem = pNewItem;
			ScopedItemPointer.AssignPointer( pNewItem );

			// Set this new item to be unclaimed so it appears new to the winner of this round.
			pNewItem->SetItemID( GEconManager()->GetItemFactory().GetNextID() );
			pNewItem->SetAccountID( unNewWinnerAccountID );
			pNewItem->SetInventoryToken( GetUnacknowledgedPositionFor(UNACK_ITEM_PERIODIC_SCORE_REWARD) );
			pNewItem->SetOrigin( kEconItemOrigin_PeriodicScoreReward );

			// Database side: add the new item to the new guy's inventory and remove the previous item.
			if ( pPreviousGrantedItem )
			{
				EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Periodic Scores:\t- removing item ID %ull from previous owner\n", pPreviousGrantedItem->GetItemID() );

				if ( !pPreviousGrantedItem->BYieldingAddRemoveToTransaction( sql ) )
				{
					EmitError( SPEW_GC, CFmtStr( "Periodic score item grant (event: %i; time: %i): unable to remove previous winner's item! (Steam ID: '%s'; item ID: %lld)\n",
												 iEventIndex, unTimePeriod,
												 steamIDPreviousWinner.Render(), pPreviousGrantedItem->GetItemID() ) );
					return false;
				}
			}

			EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Periodic Scores:\t- adding new item ID %ull\n", pNewItem->GetItemID() );

			if ( !pNewItem->BYieldingAddInsertToTransaction( sql ) )
			{
				EmitError( SPEW_GC, CFmtStr( "Periodic score item grant (event: %i; time: %i): unable to add new winner's reward item! (Steam ID: '%s')\n",
											 iEventIndex, unTimePeriod,
											 steamIDNewWinner.Render() ) );
				return false;
			}

			// Audit history.
			if ( pPreviousGrantedItem )
			{
				YieldingAddAuditRecord( &transaction.GetSQLAccess(), pPreviousGrantedItem, unPreviousWinnerAccountID, k_EItemActionPeriodicScoreReward_Remove, unTimePeriod );
			}

			YieldingAddAuditRecord( &transaction.GetSQLAccess(), pNewItem, unNewWinnerAccountID, k_EItemActionPeriodicScoreReward_Add, unTimePeriod );
		}

		// Note that we've given out this item to the new winner. The item might be a newly-created item or it might
		// be the same item as last time if it didn't change hands.
		if ( !BYieldingOnHandledPeriodicScoreTimePeriodReward( &transaction, iEventIndex, unTimePeriod, unNewWinnerAccountID, pGrantedItem ) )
		{
			EmitError( SPEW_GC, CFmtStr( "Periodic score item grant (event: %i; time: %i): failed to update handled database record! (new winner account ID: '%u')\n",
										 iEventIndex, unTimePeriod,
										 unNewWinnerAccountID ) );
		}
	}

	// If we don't have a new winner, for example if no-one gave out any gifts at all for the
	// entire time period, or if we did get a new winner and successfully updated the item state,
	// we update the database so we know we handled this time period.
	if ( !BYieldingOnHandledPeriodicScoreTimePeriod( &transaction, iEventIndex, unTimePeriod ) )
	{
		EmitError( SPEW_GC, CFmtStr( "Periodic score item grant (event: %i; time: %i): failed to update handled database record! (new winner account ID: '%u')\n",
									 iEventIndex, unTimePeriod,
									 unNewWinnerAccountID ) );
	}

	// Commit this whole mess.
	if ( !transaction.BYieldingCommit() )
	{
		EmitError( SPEW_GC, CFmtStr( "Periodic score item grant (event: %i; time: %i): failed to commit transaction! (new winner account ID: '%u')\n",
									 iEventIndex, unTimePeriod,
									 unNewWinnerAccountID ) );
		return false;
	}

	// We've updated the database -- update the in-memory representation of the current/previous winner caches to
	// reflect the item changes.

	// Remove from previous winner.
	if ( pPreviousWinnerSOCache && pPreviousGrantedItem )
	{
		Assert( ScopedSteamIDLock.IsLocked() );

		CEconUserSession *pUserSession = GGCEcon()->FindEconUserSession( steamIDPreviousWinner );
		if ( pUserSession )
		{
			pUserSession->YieldingCheckItemDeletion( *pPreviousGrantedItem );
		}
		pPreviousWinnerSOCache->BDestroyObject( *pPreviousGrantedItem, false );
	}

	// Add to current winner.
	if ( pNewWinnerSOCache )
	{
		Assert( ScopedSteamIDLock.IsLocked() );

		Assert( pNewItem );

		ADDOBJECT( pNewWinnerSOCache, pNewItem );
	}

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Periodic Scores:\t- complete!\n" );

	// We succeeded. Tell our scope helpers that we don't have to cleanup the memory when we fall out of scope.
	ScopedItemPointer.AssignPointer( NULL );

	// Steam IDs will automatically be unlocked when we fall out of scope. We're done!
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Debugging tools for the periodic score item granting system
//-----------------------------------------------------------------------------
GC_CON_COMMAND( econ_periodic_score_grants_dump, "Output information on the in-memory structure describing which events we care about and when we last handled them." )
{
	for ( int i = 0; i < GetItemSchema()->GetPeriodicScoreTypeCount(); i++ )
	{
		const CEconItemSchema::periodic_score_t& PeriodicScore = GetItemSchema()->GetPeriodicScoreInfo( i );

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "\t - event index: %i\n", i );
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "\t\t - type: %i\n", PeriodicScore.m_eEventType );
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "\t\t - period length (s): %i\n", PeriodicScore.m_unTimePeriodLengthInSeconds );
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "\t\t - reward item definition: '%s'\n", PeriodicScore.m_pRewardItemDefinition->GetDefinitionName() );

		uint32 unCurrentTimePeriod = GGCEcon()->GetPeriodicScoreCurrentTimePeriod( i );
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "\t\t - current time region: %u\n", unCurrentTimePeriod );

		uint32 unPreviousTimePeriod = GGCEcon()->GetPeriodicScoreLastHandledTimePeriod( i );
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "\t\t - last-handled time region: %u\n", unPreviousTimePeriod );

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "\t\t - last-time winning account ID: %u\n", GGCEcon()->YieldingGetPeriodicScoreWinningAccountID( i, unPreviousTimePeriod ) );
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "\t\t - currently-winning account ID: %u\n", GGCEcon()->YieldingGetPeriodicScoreWinningAccountID( i, unCurrentTimePeriod ) );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Do any hourly update work.
//-----------------------------------------------------------------------------
GC_CON_COMMAND( econ_force_hourly_update, "Run all the code as if we had crossed over an hour boundary." )
{
	GGCEcon()->OnHourlyUpdate();
}

GCConVar cv_econ_force_periodic_regrants( "econ_force_periodic_regrants", "0", 0, "Next time we run a periodic score update, force all events to detect a time change and grant/ungrant items based on current stats." );

class CJobHourlyUpdate : public CGCGameBaseJob
{
public:
	CJobHourlyUpdate() : CGCGameBaseJob ( GGCGameBase() ) { }

	virtual bool BYieldingRunGCJob();
};

bool CJobHourlyUpdate::BYieldingRunGCJob()
{
	// Do we have any periodic scores that we want to update, maybe? Iterate through
	// each score we're tracking and see if the last time we updated it matches the
	// current time. It's also possible that there will be no last time if we've never
	// updated this score at all, in which case we do so immediately.
	for ( int i = 0; i < GetItemSchema()->GetPeriodicScoreTypeCount(); i++ )
	{
		// When is it now? This will return 0 for "don't perform updates" or "we don't know".
		const uint32 unCurrentTimePeriod = GGCEcon()->GetPeriodicScoreCurrentTimePeriod( i );
		if ( unCurrentTimePeriod == 0 )
			continue;
		
		// Are we in the same time block as previously? Skip this check if we're forcing an update, but still
		// calculate the current time period for writing out results.
		const uint32 unLastUpdatedPeriod = GGCEcon()->GetPeriodicScoreLastHandledTimePeriod( i );

		if ( unLastUpdatedPeriod == unCurrentTimePeriod && !cv_econ_force_periodic_regrants.GetBool() )
			continue;

		const CEconItemSchema::periodic_score_t& PeriodicScore = GetItemSchema()->GetPeriodicScoreInfo( i );

		// Do we have a new winner?
		const uint32 unWinnerAccountID = GGCEcon()->YieldingGetPeriodicScoreWinningAccountID( i, unLastUpdatedPeriod );
		if ( BYieldingGrantAndRemovePeriodicScoreItemRewards( i,
															  PeriodicScore.m_eEventType,
															  unWinnerAccountID,
															  unLastUpdatedPeriod,
															  unCurrentTimePeriod,
															  PeriodicScore.m_pRewardItemDefinition ) )
		{
			// Update our in-memory representation.
			GGCEcon()->OnHandledPeriodicScoreTimePeriod( i, unLastUpdatedPeriod );
		}
	}

	// Once we've been through here once, we've done whatever forcing needed to be done.
	cv_econ_force_periodic_regrants.SetValue( 0 );

	// We're done!
	return true;
}

void CGCEcon::OnHourlyUpdate( void )
{
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Performing hourly update.\n" );

	// Is our last job still running? This would mean we couldn't finish our hourly update job in
	// an hour, which would be really bad.
	if ( m_jobIDHourlyUpdate != k_GIDNil &&
		 GetJobMgr().BJobExists( m_jobIDHourlyUpdate ) )
	{
		PostAlert( k_EAlertTypeInfo, true, CFmtStr( "Hourly update failed because the previous update job was still running!" ) );

		// Abort here so we don't queue up another job while this one is running. We'll catch whatever
		// work is left to be done when this finishes.
		return;
	}

	// Make a new job -- we need to do work that might yield and so we can't do it directly from within
	// the hourly update itself.
	CJobHourlyUpdate *pHourlyUpdateJob = new CJobHourlyUpdate();
	pHourlyUpdateJob->StartJob( NULL );
	m_jobIDHourlyUpdate = pHourlyUpdateJob->GetJobID();
}

//-----------------------------------------------------------------------------
// Purpose: Do any daily update work.
//-----------------------------------------------------------------------------
void CGCEcon::OnDailyUpdate( void )
{
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Performing daily update.\n" );

	// Purge the daily popular items list, then seed some simple entries.
	ClearPopularItems();
	SeedPopularItems();
}

struct StartupCheckTimeoutData
{
	uint uTimeoutSecs;
	bool bSendMessage;
};
static const StartupCheckTimeoutData kTimeouts[] =
{ 
	{ 10, true },
	{ 10, false },
	{ 10, false },
};
static const int kNumTimeouts = ARRAYSIZE( kTimeouts );

//-----------------------------------------------------------------------------
// Purpose: Perform any post-SQL startup work
//-----------------------------------------------------------------------------
bool CGCEcon::BYieldingStartupCheck( const CSteamID & steamID )
{
	MEM_ALLOC_CREDIT_("StartPlaying - StartupCheck" );

	if ( !cv_session_startup_check_enable.GetBool() )
		return true;

	// Tell them what the latest item schema is, and where to get the latest one
	// if they don't have it
	CProtoBufMsg< CMsgUpdateItemSchema > msg_update_item_schema( k_EMsgGCUpdateItemSchema );
	msg_update_item_schema.Body().set_item_schema_version( GEconManager()->GetItemsGameVersion() );

	// Check if we should send them a URL, or the data.
	const char *szURL = GEconManager()->GetItemsGameURL();
	if ( szURL[0] )
	{
		// It's distributed via the CDN, send them a link where they can get it.
		msg_update_item_schema.Body().set_items_game_url( szURL );
	}
	else
	{

		// This could be a huge performance problem, so
		// it really must only happen on a dev universe
		Assert( GGCHost()->GetUniverse() == k_EUniverseDev );

		// No URL, just send them the data
		const CUtlBuffer *pBufItemsGame = GEconManager()->GetSerializedItemsGame();
		msg_update_item_schema.Body().set_items_game( pBufItemsGame->Base(), pBufItemsGame->TellPut() );
	}

	BSendGCMsgToClient( steamID, msg_update_item_schema );
	return true;
}

//-----------------------------------------------------------------------------
// Send item schema data.  (Temp hack for game servers, who cannot fetch
// it for themselves from the CDN via HTTP.)
//-----------------------------------------------------------------------------
class CGCRequestItemSchemaData : public CGCEconJob
{
public:
	CGCRequestItemSchemaData( CGCEcon *pGC )
		: CGCEconJob( pGC )
	{
	}

	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg< CMsgRequestItemSchemaData > msg( pNetPacket );
		CSteamID steamID(msg.GetClientSteamID());
		Assert( steamID.BGameServerAccount() );

		CProtoBufMsg< CMsgUpdateItemSchema > msgReply( k_EMsgGCUpdateItemSchema );
		msgReply.Body().set_item_schema_version( GEconManager()->GetItemsGameVersion() );

		// No URL, just send them the data
		const CUtlBuffer *pBufItemsGame = GEconManager()->GetSerializedItemsGame();
		msgReply.Body().set_items_game( pBufItemsGame->Base(), pBufItemsGame->TellPut() );

		m_pGC->BSendGCMsgToClient( steamID, msgReply );
		return true;
	}
};
GC_REG_JOB( CGCEcon, CGCRequestItemSchemaData, "CGCRequestItemSchemaData", k_EMsgGCRequestItemSchemaData, k_EServerTypeGC );

bool CGCEcon::FormatCDNHashedFileUrl( const char* szGameFilename, const char *szDigest, char *szOutResult, int cchResultSize )
{
	// Their input name shouldn't start with a slash
	Assert( szGameFilename[0] != '/' );

	// They must know the digest properly
	Assert( Q_strlen(szDigest) == 40 ); // fixed size of SHA1

	// Get the root
	const char *pRoot = GetCDNURL();
	if ( pRoot == NULL || !pRoot[0] )
	{
		return false;
	}
	char szRoot[512];
	Q_strncpy( szRoot, pRoot, sizeof(szRoot) );
	Q_AppendSlash( szRoot, sizeof(szRoot) );

	// OK, format the URL
	char szDirAndFname[ MAX_PATH ];
	Q_StripExtension( szGameFilename, szDirAndFname, sizeof(szDirAndFname) );
	const char *szExt = Q_GetFileExtension( szGameFilename );
	const char *szDot = "";
	if ( szExt == NULL )
	{
		szExt = "";
	}
	else
	{
		Assert( szExt[0] != '.' );
		szDot = ".";
	}
	Q_snprintf( szOutResult, cchResultSize, "%s%s.%s%s%s", szRoot, szDirAndFname, szDigest, szDot, szExt );
	Q_FixSlashes( szOutResult, '/' );
	return true;
}

//-----------------------------------------------------------------------------
// Increase an item's popularity
//-----------------------------------------------------------------------------
void CGCEcon::UpdateItemPopularity( uint32 itemDef, uint32 quantity )
{
	// Don't add entries that aren't in the store. These can come from item grants
	// or store promotions or anything else that isn't a direct purchase.
	if ( !GEconManager()->GetPriceSheet() || !GEconManager()->GetPriceSheet()->GetEntry( itemDef ) )
		return;

	// Update the existing entry.
	FOR_EACH_VEC( m_PopularItems, idx )
	{
		if ( m_PopularItems[idx].itemDef == itemDef )
		{
			m_PopularItems[idx].quantity += quantity;
			return;
		}
	}

	// Otherwise insert a new entry.
	tPopularItem pop_item;
	pop_item.itemDef = itemDef;
	pop_item.quantity = quantity;
	m_PopularItems.Insert( pop_item );
}

//-----------------------------------------------------------------------------
// Resort the item popularity list.
//-----------------------------------------------------------------------------
void CGCEcon::ResortItemPopularities( void )
{
	m_PopularItems.RedoSort( true );
}

//-----------------------------------------------------------------------------
// Reset the popularity of all items.
//-----------------------------------------------------------------------------
void CGCEcon::ClearPopularItems( void )
{
	m_PopularItems.Purge();
}

//-----------------------------------------------------------------------------
// Add a few default popular items.
//-----------------------------------------------------------------------------
void CGCEcon::SeedPopularItems( void )
{
	const CEconItemSchema::ItemDefinitionMap_t& mapItemDefs = GEconItemSchema().GetItemDefinitionMap();
	FOR_EACH_MAP( mapItemDefs, i )
	{
		if ( mapItemDefs[i]->GetPopularitySeed() > 0 )
		{
			UpdateItemPopularity( mapItemDefs[i]->GetDefinitionIndex(), mapItemDefs[i]->GetPopularitySeed() );
		}
	}
	ResortItemPopularities();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
uint32 CGCEcon::YieldingGetPeriodicScoreWinningAccountID( int iEventType, uint32 unTimePeriod ) const
{
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( iEventType );
	sqlAccess.AddBindParam( unTimePeriod );

	// Of everyone who has the highest score, pick someone randomly.
	uint32 unWinnerAccountID;
	if ( !sqlAccess.BYieldingExecuteScalarUint32WithDefault( "YieldingGetPeriodicScoreWinningAccountID()",
														     "SELECT TOP 1 AccountID FROM PeriodicScoreAccumulation " \
																"WHERE EventID = ? AND TimePeriod = ? " \
																"ORDER BY Score DESC, NEWID()",
														     &unWinnerAccountID,
															 0 ) )
	{
		EmitError( SPEW_GC, "Failed to execute query to find winning account for periodic score %i / %u\n", iEventType, unTimePeriod );
		return 0;
	}
	
	return unWinnerAccountID;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool CGCEcon::BYieldingIncrementPeriodicScore( CSQLAccess& pSQLAccess, uint32 unAccountID, eEconPeriodicScoreEvents eEventType, uint32 unScoreIncrement )
{
	if ( unScoreIncrement == 0 )
		return true;

	const char *pszUpdateOrInsert = "MERGE PeriodicScoreAccumulation AS tblScore " \
									"USING (SELECT ? AS AccountID, ? AS EventID, ? AS TimePeriod) AS tblPreviousScore " \
									"ON (tblScore.AccountID = tblPreviousScore.AccountID AND tblScore.EventID = tblPreviousScore.EventID AND tblScore.TimePeriod = tblPreviousScore.TimePeriod) " \
									"WHEN MATCHED THEN " \
										"UPDATE SET tblScore.Score = (tblScore.Score + ?) " \
									"WHEN NOT MATCHED BY TARGET THEN " \
										"INSERT (AccountID, EventID, TimePeriod, Score) VALUES (?, ?, ?, ?);";

	for ( int i = 0; i < GetItemSchema()->GetPeriodicScoreTypeCount(); i++ )
	{
		const CEconItemSchema::periodic_score_t& PeriodicScore = GetItemSchema()->GetPeriodicScoreInfo( i );

		if ( PeriodicScore.m_eEventType != eEventType )
			continue;

		const uint32 unCurrentTimePeriod = GetPeriodicScoreCurrentTimePeriod( i );

		pSQLAccess.AddBindParam( unAccountID );				// USING (SELECT ... AS AccountID)
		pSQLAccess.AddBindParam( i );						// USING (SELECT ... AS EventID)
		pSQLAccess.AddBindParam( unCurrentTimePeriod );		// USING (SELECT ... AS TimePeriod)
		pSQLAccess.AddBindParam( unScoreIncrement );		// UPDATE SET ...
		pSQLAccess.AddBindParam( unAccountID );				// INSERT (AccountID)
		pSQLAccess.AddBindParam( i );						// INSERT (EventID)
		pSQLAccess.AddBindParam( unCurrentTimePeriod );		// INSERT (TimePeriod)
		pSQLAccess.AddBindParam( unScoreIncrement );		// INSERT (Score)

		const bool bQuerySuccess = pSQLAccess.BYieldingExecute( "YieldingIncrementPeriodicScore", pszUpdateOrInsert );

		pSQLAccess.ClearParams();

		if ( !bQuerySuccess )
			return false;
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
uint32 CGCEcon::GetPeriodicScoreCurrentTimePeriod( int iPeriodicScoreIndex ) const
{
	const CEconItemSchema::periodic_score_t& PeriodicScore = GetItemSchema()->GetPeriodicScoreInfo( iPeriodicScoreIndex );

	// Disabled?
	if ( PeriodicScore.m_unTimePeriodLengthInSeconds == 0 )
		return 0;

	// How many of these time regions have we passed through?
	return CRTime::RTime32TimeCur() / PeriodicScore.m_unTimePeriodLengthInSeconds;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
uint32 CGCEcon::GetPeriodicScoreLastHandledTimePeriod( int iEventIndex ) const
{
	tPeriodicScoreLastUpdateMap::IndexType_t i = m_mapPeriodicScores_PreviouslyHandledTimePeriods.Find( iEventIndex );

	return i == tPeriodicScoreLastUpdateMap::InvalidIndex()
		 ? 0
		 : m_mapPeriodicScores_PreviouslyHandledTimePeriods.Element( i );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CGCEcon::OnHandledPeriodicScoreTimePeriod( int iEventIndex, uint32 unTimePeriod )
{
	m_mapPeriodicScores_PreviouslyHandledTimePeriods.InsertOrReplace( iEventIndex, unTimePeriod );
}

//-----------------------------------------------------------------------------
// Purpose: Dumps info specific to the GC
//-----------------------------------------------------------------------------
void CGCEcon::Dump() const
{
	CGCGameBase::Dump();

	GEconManager()->Dump();
}

GC_CON_COMMAND( gc_create_specific_item, "<accountID> <defIndex> Creates a specific item by definition index" )
{
	if ( !BCheckArgs( 2, args, gc_create_specific_item_command ) )
		return;

	int nAccountID = V_atoi( args[1] );
	if ( 0 == nAccountID )
	{
		EmitError( SPEW_CONSOLE, "Invalid AccountID %s\n", args[1] );
		return;
	}

	CSteamID ownerID( nAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	CEconUserSession *pSession = GGCEcon()->YieldingGetLockedEconUserSession( ownerID );
	if( !pSession )
	{
		EmitError( SPEW_CONSOLE, CFmtStr( "Could not get a locked session for %s\n",  ownerID.Render() ) );
		return;
	}

	// create the item
	uint16 usDefIndex = (uint16)V_atoi( args[2] );
	pSession->YieldingCreateSpecificItem( usDefIndex, k_EItemActionManualCreate, 0 );
}


GC_CON_COMMAND( dump_items, "Dumps information about all loaded item definitions" )
{
	EmitInfo( SPEW_GC, 0, 0, "---------Items----------------------------------------------\n" );
	const CEconItemSchema::ItemDefinitionMap_t& mapItemDefs = GEconManager()->GetItemSchema()->GetItemDefinitionMap();
	FOR_EACH_MAP( mapItemDefs, i )
	{
		CEconItemDefinition *pItemDef = mapItemDefs[i];

		EmitInfo( SPEW_GC, 0, 0, "%u\t%s\t%s\t%s\t%s\n", 
			pItemDef->GetDefinitionIndex(),
			pItemDef->GetDefinitionName(),
			pItemDef->GetItemClass(),
			pItemDef->GetRawDefinition()->GetString( "craft_class" ),
			pItemDef->GetRawDefinition()->GetString( "item_slot" ) );
	}
}


namespace GCSDK
{
	extern int g_nMaxSpewLevel;
	extern int g_nMaxLogLevel;
}

GC_CON_COMMAND( set_spew_level, "<max spew level to show>" )
{
	if ( BCheckArgs( 1, args, set_spew_level_command ) )
	{
		GCSDK::g_nMaxSpewLevel = V_atoi( args[1] );
	}

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Spew level set to %d\n", GCSDK::g_nMaxSpewLevel );
}

GC_CON_COMMAND( set_log_level, "<max log level to show>" )
{
	if ( BCheckArgs( 1, args, set_log_level_command ) )
	{
		GCSDK::g_nMaxLogLevel = V_atoi( args[1] );
	}

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Log level set to %d\n", GCSDK::g_nMaxLogLevel );
}

GC_CON_COMMAND( dump_popular_items, "Dumps a list of the full popular items list" )
{
	const CGCEcon::tPopularItemsList& vPopularItems = GGCEcon()->GetPopularItems();	
	FOR_EACH_VEC( vPopularItems, i )
	{
		const CEconItemDefinition *pItemDef = GetItemSchema()->GetItemDefinition( vPopularItems[i].itemDef );

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "\t#%i:\t%i (\"%s\")\t\t[%i]\n",
				  i,
				  vPopularItems[i].itemDef,
				  pItemDef ? pItemDef->GetDefinitionName() : "UNKNOWN",
				  vPopularItems[i].quantity );
	}
}

GC_CON_COMMAND( reset_popular_items, "Resets our list of popular items as if the GC had just started up or started a new day" )
{
	GGCEcon()->ClearPopularItems();
	GGCEcon()->SeedPopularItems();
}