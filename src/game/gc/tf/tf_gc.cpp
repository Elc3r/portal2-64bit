//========= Copyright 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "tf_gc.h"

#include "tier1/interface.h"
#include "tier1/tier1.h"
#include "tier2/tier2.h"
#include "tier1/netadr.h"

#include "shared_gcmessages.h"
#include "gc_chat.h"

#include "gcsdk/sqlaccess/schemaupdate.h"
#include "gcsdk/accountdetails.h"
#include "gcsdk/gcleaderboardapi.h"
#include "gcsdk/sharedobjecttransaction.h"

#include "econ_contribution.h"
#include "econ_crafting_recipe.h"
#include "econ_game_account_client.h"
#include "econ_game_account_server.h"
#include "econ_item.h"
#include "econ_holidays.h"
#include "econ/econ_sharedobjectcache.h"

#include "tf_autogrants.h"
#include "tf_coach_rating.h"
#include "tf_duel_summary.h"
#include "tf_halloween.h"
#include "tf_jobs_store.h"
#include "tf_party.h"
#include "tf_lobby.h"
#include "tf_lobbymanager.h"
#include "tf_partymanager.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

extern void InitGCTFMessageTypes();

// -------------------------------------------------------------------------
// Holiday Events
// -------------------------------------------------------------------------

GCConVar cv_forced_holiday_date( "cv_forced_holiday_date", "" );


// -------------------------------------------------------------------------
// Global Accessor
// -------------------------------------------------------------------------

CGCTF g_GCTF;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CGCTF, IGameCoordinator, GAMECOORDINATOR_INTERFACE_VERSION, g_GCTF );


CGCTF *GGCTF()
{
	return &g_GCTF;
}


//-----------------------------------------------------------------------------
static bool LoadKeyValuesFile( KeyValues **ppKeyValues, const char *name, const char *filename )
{
	*ppKeyValues = new KeyValues( name );
	if ( !*ppKeyValues )
	{
		Warning( "Failed to create a %s key value buffer.\n", name );
		return false;
	}

	if ( !(*ppKeyValues)->LoadFromFile( g_pFullFileSystem, filename, "GAME" ) )
	{
		Warning( "Failed to load %s!\n", filename );
		return false;
	}

	return true;
}


// -------------------------------------------------------------------------
// CGCTF
// -------------------------------------------------------------------------

CGCTF::CGCTF( ) 
  : m_mapGoldenWrenches( DefLessFunc(uint32) )
  , m_mapCraftCount( DefLessFunc(uint16) )
  , m_mapCoaches( DefLessFunc(uint32) )
  , m_unNextGameServerAccountID( 0 )
  , m_unDuelWinsLeaderboardID( 0 )
  , m_mapMapTokenToLeaderboardID( DefLessFunc( uint32 ) )
  , m_mapAuthenticatedGameServers( DefLessFunc( uint32 ) )
{
	KeyValues::SetUseGrowableStringTable( true );

	m_ActiveHolidays.ClearAll();

	m_nMatchCounter = 0;
	m_pGCChat = new CGCChat;
	m_MatchGroupVec;
	m_pMatchGroupsKeyValues = NULL;
}


CGCTF::~CGCTF()
{
	delete m_pGCChat;
}


//-----------------------------------------------------------------------------
// Purpose: Class factory that creates a TF-specific subclass of CGCUserSession so it can store extra stuff.
// Input  : steamID - the user to create a session for
//			pSOCache - the shared object cache of that user
//-----------------------------------------------------------------------------
CGCUserSession *CGCTF::CreateUserSession( const CSteamID & steamID, CGCSharedObjectCache *pSOCache ) const
{
	MEM_ALLOC_CREDIT_("StartPlaying - CreateUserSession" );

	CTFUserSession *pSession = new CTFUserSession( steamID, pSOCache );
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
// Purpose: Class factory that creates a TF-specific subclass of CGCUserSession so it can store extra stuff.
// Input  : steamID - the user to create a session for
//			pSOCache - the shared object cache of that game session, most likely NULL given how we are doing things
//-----------------------------------------------------------------------------
CGCGSSession *CGCTF::CreateGSSession( const CSteamID & steamID, CGCSharedObjectCache *pSOCache, uint32 unServerAddr, uint16 usServerPort ) const
{
	return new CTFGSSession( steamID, pSOCache, unServerAddr, usServerPort );
}


//-----------------------------------------------------------------------------
// Purpose: Factory method to create a TF specific shared object cache.
//-----------------------------------------------------------------------------
CGCSharedObjectCache* CGCTF::CreateSOCache( const CSteamID &steamID )
{
	return new CTFSharedObjectCache( steamID );
}



//-----------------------------------------------------------------------------
// Purpose: Factory method to create a CGCStoreJobHandler
// Game specific gc's should override this if they need to interdict generic store jobs.
//-----------------------------------------------------------------------------
CGCEconStoreJobHandler* CGCTF::CreateStoreJobHandler( )
{
	return new CGCTFStoreJobHandler();
}


//-----------------------------------------------------------------------------
// Purpose: Performs initialization of stuff that the game-specific GC needs to
//			init
//-----------------------------------------------------------------------------
bool CGCTF::OnInit()
{
	if ( !Base::OnInit() )
		return false;

	InitGCTFMessageTypes();

	m_nMatchCounter = 0;

	if ( !LoadKeyValuesFile( &m_pMatchGroupsKeyValues, "MatchGroups", "scripts/matchgroups.txt" ) )
	{
		return false;
	}
	if ( !ParseMatchGroups() )
		return false;

	TF_GCSCHEMA::GenerateIntrinsicSQLSchema( GSchemaFull() );

	REG_SHARED_OBJECT_SUBCLASS( CTFDuelSummary, k_ESOFlag_SendToOwningUser|k_ESOFlag_SendToOtherUsers );
	REG_SHARED_OBJECT_SUBCLASS( CTFMapContribution, k_ESOFlag_SendToOwningUser|k_ESOFlag_SendToOtherUsers );
	REG_SHARED_OBJECT_SUBCLASS( CTFPlayerInfo, k_ESOFlag_SendToOwningUser|k_ESOFlag_SendToOtherUsers );
	REG_SHARED_OBJECT_SUBCLASS( CEconGameServerAccount, 0 );
	REG_SHARED_OBJECT_SUBCLASS( CTFCoachRating, 0 );
	REG_SHARED_OBJECT_SUBCLASS( CTFParty, k_ESOFlag_SendToOwningUser );
	REG_SHARED_OBJECT_SUBCLASS( CTFLobby, k_ESOFlag_SendToOwningUser );
	REG_SHARED_OBJECT_SUBCLASS( CTFPartyInvite, k_ESOFlag_SendToOwningUser );

	// override
	REG_SHARED_OBJECT_SUBCLASS( CEconItem, k_ESOFlag_SendToOwningUser | k_TF_SOFlag_EquippedItems | k_TF_SOFlag_ItemsForTrading );

	// Create global singletons.  (Constructor assigns pointer)
	new CTFLobbyManager();
	new CTFPartyManager();

	CJobUpdateSchema *pUpdateJob = new CJobUpdateSchema( this, TF_GCSCHEMA::ITABLE_STATS_BEGIN );
	pUpdateJob->StartJob( NULL );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Final step before the DLL is unloaded
//-----------------------------------------------------------------------------
void CGCTF::OnUninit( )
{
	Base::OnUninit();

	m_mapGoldenWrenches.RemoveAll();
	m_mapCraftCount.RemoveAll();
}


//-----------------------------------------------------------------------------
bool CGCTF::ParseMatchGroups()
{
	if ( !m_pMatchGroupsKeyValues )
	{
		return false;
	}

	m_MatchGroupVec.Purge();

	for ( KeyValues *pKey = m_pMatchGroupsKeyValues->GetFirstTrueSubKey(); pKey; pKey = pKey->GetNextTrueSubKey() )
	{
		CTFMatchGroup &MatchGroup = m_MatchGroupVec[ m_MatchGroupVec.AddToTail() ];

		MatchGroup.m_name = pKey->GetName();
		MatchGroup.m_channel = pKey->GetString( "channel" );
		MatchGroup.m_displayname = pKey->GetString( "display_name" );
		MatchGroup.m_group = pKey->GetInt( "group", -1 );
		MatchGroup.m_unMatchFlags = pKey->GetInt( "matchflags", 0 );
	}

	return true;
}

//-----------------------------------------------------------------------------
const CGCTF::MatchGroupVec_t &CGCTF::GetMatchGroupVec() const
{
	return m_MatchGroupVec;
}


//-----------------------------------------------------------------------------
const CTFMatchGroup *CGCTF::GetMatchGroupByValue( uint32 MatchGroupValue ) const
{
	FOR_EACH_VEC( m_MatchGroupVec, i )
	{
		if ( m_MatchGroupVec[i].m_group == MatchGroupValue )
		{
			return &m_MatchGroupVec[i];
		}
	}
	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: Called every frame. Mostly updates times and pulses the job manager.
//-----------------------------------------------------------------------------
bool CGCTF::OnMainLoopOncePerFrame( CLimitTimer &limitTimer )
{
	bool bRet = Base::OnMainLoopOncePerFrame( limitTimer );

	if ( !BIsStartupComplete() )
		return bRet;

	{
		VPROF_BUDGET( "Holidays", VPROF_BUDGETGROUP_STEAM );

		CalculateHolidays();
		if ( IsHolidayActive( kHoliday_Halloween ) )
		{
			Halloween_ProcessPriorityGameSessions();
		}
	}

	return bRet;
}

//-----------------------------------------------------------------------------
// Purpose: Perform any post-SQL startup work
//-----------------------------------------------------------------------------
bool CGCTF::BYieldingFinishStartup()
{
	bool bSuccess = Base::BYieldingFinishStartup();
	if ( !bSuccess )
	{
		EmitError( SPEW_GC, "Failed to finish startup!\n" );
		return false;
	}

	bSuccess &= BYieldingInitLocalization( "resource/valve_", "GAME" );
	if ( !bSuccess )
	{
		EmitError( SPEW_GC, "Failed to load Valve localization files!\n" );
		return false;
	}

	bSuccess &= BYieldingInitLocalization( "resource/tf_", "GAME" );
	if ( !bSuccess )
	{
		EmitError( SPEW_GC, "Failed to load TF localization files!\n" );
		return false;
	}

	{
		CSQLAccess sqlAccess;
		bSuccess &= sqlAccess.BYieldingExecuteSingleResult<uint32, uint32>( NULL, "SELECT MAX(AccountID) FROM GameServerAccount", k_EGCSQLType_int32, &m_unNextGameServerAccountID, NULL );
		if ( bSuccess )
		{
			m_unNextGameServerAccountID++; // our next ID is one past the current max ID
		}
	}

	bSuccess &= GCTF_PerformAutogrants();
	if ( !bSuccess )
	{
		return false;
	}

	// Golden Wrench--we still need this for the web API
	{
		CUtlVector< CSchGoldenWrench > vecRecords;
		CFmtStr1024 sStatement;
		static const CColumnSet csGoldenWrench = CSET_FULL( CSchGoldenWrench );
		BuildSelectStatementText( &sStatement, csGoldenWrench );
		CSQLAccess sqlAccess;
		sqlAccess.BYieldingReadRecordsWithQuery< CSchGoldenWrench >( &vecRecords, sStatement, csGoldenWrench );
		FOR_EACH_VEC( vecRecords, i )
		{
			const CSchGoldenWrench& wrench = vecRecords[i];
			m_mapGoldenWrenches.Insert( wrench.m_unAccountID, wrench );
		}
	}

	// how many times has each item been crafted?
	{
		CUtlVector< CSchCraftCount > vecRecords;
		CFmtStr1024 sStatement;
		static const CColumnSet csCraftCount = CSET_FULL( CSchCraftCount );
		BuildSelectStatementText( &sStatement, csCraftCount );
		CSQLAccess sqlAccess;
		sqlAccess.BYieldingReadRecordsWithQuery< CSchCraftCount >( &vecRecords, sStatement, csCraftCount );
		FOR_EACH_VEC( vecRecords, i )
		{
			const CSchCraftCount& rec = vecRecords[i];
			m_mapCraftCount.Insert( rec.m_unDefIndex, rec.m_unCraftCounter );
		}
	}

	// make sure we have a status entry
	CSQLAccess sqlAccess;
	// leaderboard stuff
	{
		m_unDuelWinsLeaderboardID = Leaderboard_YieldingFind( "duel_wins", k_ELeaderboardSortMethodDescending, k_ELeaderboardDisplayTypeNumeric, true );
	
		KeyValuesAD pMapInfoKV( "MapInfo" );
		bSuccess &= pMapInfoKV->LoadFromFile( g_pFullFileSystem, "resource/mapinfo.txt", "GAME" );
		if ( bSuccess )
		{
			FOR_EACH_TRUE_SUBKEY( pMapInfoKV, pKVEntry )
			{
				const char *pMapName = pKVEntry->GetName();
				const char *pMapToken = pKVEntry->GetString( "maptoken" );
				if ( pMapToken )
				{
					const CEconItemDefinition *pItemDef = GEconManager()->GetItemSchema()->GetItemDefinitionByName( pMapToken );
					if ( pItemDef )
					{
						uint32 unLeaderboardID = Leaderboard_YieldingFind( CFmtStr( "contributions_%s", pMapName ), k_ELeaderboardSortMethodDescending, k_ELeaderboardDisplayTypeNumeric, true );
						m_mapMapTokenToLeaderboardID.Insert( pItemDef->GetDefinitionIndex(), unLeaderboardID );
					}
				}
			}
		}
		else
		{
			EmitError( SPEW_GC, "Unable to load mapinfo.txt!\n" );
			return false;
		}
	}

	return bSuccess;
}


//-----------------------------------------------------------------------------
// Purpose: Loads all TF shared objects into the cache.
//-----------------------------------------------------------------------------
bool CGCTF::BYieldingLoadSOCache( CGCSharedObjectCache *pSOGCCache )
{
	MEM_ALLOC_CREDIT_("StartPlaying - LoadSOCache" );

	CTFSharedObjectCache* pSOCache = (CTFSharedObjectCache*) pSOGCCache;

	if ( !Base::BYieldingLoadSOCache( pSOCache ) )
		return false;

	// Game servers don't have anything in their caches.
	if( !pSOCache->GetOwner().BIndividualAccount() )
		return true;

	uint32 unAccountID = pSOCache->GetOwner().GetAccountID();

	// Build the query. We only need to do that once.
	static uint32 sExpectedResultCount = 0;
	static CFmtStrMax sLoadQuery;
	if ( 0 == sLoadQuery.Length() )
	{
		sLoadQuery.Append( 
		"DECLARE @AccountID int "
		"SET @AccountID = ? " );

		// DuelSummary
		CFmtStr1024 sStatement;
		BuildSelectStatementText( &sStatement, CSET_FULL( CSchDuelSummary ) );
		sStatement.Append( " WHERE AccountID = @AccountID " );
		sLoadQuery.Append( sStatement );
		++sExpectedResultCount;

		// MapContribution
		BuildSelectStatementText( &sStatement, CSET_FULL( CSchMapContribution ) );
		sStatement.Append( " WHERE AccountID = @AccountID " );
		sLoadQuery.Append( sStatement );
		++sExpectedResultCount;

		// GameServerAccounts
		BuildSelectStatementText( &sStatement, CSET_FULL( CSchGameServerAccount ) );
		sStatement.Append( " WHERE OwnerAccountID = @AccountID " );
		sLoadQuery.Append( sStatement );
		++sExpectedResultCount;

		// Coach Rating
		static const CColumnSet csCoachRating = CSET_3_COL( CSchCoachRating, k_iField_unAccountIDStudent, k_iField_RTime32Stamp, k_iField_eRating );
		BuildSelectStatementText( &sStatement, csCoachRating );
		sStatement.Append( " WHERE AccountIDCoach = @AccountID " );
		sLoadQuery.Append( sStatement );
		++sExpectedResultCount;
	}

	// Load the cache from SQL.
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( unAccountID );
	if( !sqlAccess.BYieldingExecute( "CGCTF::BYieldingLoadSOCache", sLoadQuery ) )
	{
		EmitError( SPEW_GC, "CGCTF::BYieldingLoadSOCache -- Failed to run load query!\n" );
		return false;
	}

	if ( sqlAccess.GetResultSetCount() != sExpectedResultCount )
	{
		EmitError( SPEW_GC, "CGCTF::BYieldingLoadSOCache -- expected %d results, but got back %d!\n", sExpectedResultCount, sqlAccess.GetResultSetCount() );
		return false;
	}

	// Load the duel summary.
	static CColumnSet csDuelSummary = CSET_FULL( CSchDuelSummary );
	CSchDuelSummary schDuelSummary;
	schDuelSummary.m_unAccountID = unAccountID;
	pSOCache->BYieldingLoadProtoBufSingleton<CTFDuelSummary, CSchDuelSummary>( sqlAccess.GetResults()->GetResultSet( 0 ), csDuelSummary, schDuelSummary );

	// Load map contributions.
	static CColumnSet csMapContribution = CSET_FULL( CSchMapContribution );
	pSOCache->BYieldingLoadProtoBufObjects<CTFMapContribution, CSchMapContribution>( sqlAccess.GetResults()->GetResultSet( 1 ), csMapContribution );

	// Load game server accounts. Note we check the row count first, because we don't want to create an empty shared object type cache.
	static CColumnSet csGameServerAccount = CSET_FULL( CSchGameServerAccount );
	if ( sqlAccess.GetResults()->GetResultSet(2)->GetRowCount() > 0 )
	{
		pSOCache->BYieldingLoadSchObjects<CEconGameServerAccount>( sqlAccess.GetResults()->GetResultSet(2), csGameServerAccount, CEconGameServerAccount() );
	}

	if ( sqlAccess.GetResults()->GetResultSet(3)->GetRowCount() > 0 )
	{
		static const CColumnSet csCoachRating = CSET_3_COL( CSchCoachRating, k_iField_unAccountIDStudent, k_iField_RTime32Stamp, k_iField_eRating );
		pSOCache->BYieldingLoadSchObjects<CTFCoachRating>( sqlAccess.GetResults()->GetResultSet(3), csCoachRating, CTFCoachRating( unAccountID ) );
	}

	CAccountDetails *pAccountDetails = GGCBase()->YieldingGetAccountDetails( pSOCache->GetOwner() );
	CEconGameAccount *pGameAccount = pSOCache->GetGameAccount();

	if ( pAccountDetails && pGameAccount )
	{
		// Player info is propagated to all clients, but we may eventually remove the trial account flag or set it to false always.
		CTFPlayerInfo *pPlayerInfo = new CTFPlayerInfo();
		pPlayerInfo->Obj().set_trial_account( pAccountDetails->BIsFreeTrialAccountOrDemo() );
		pPlayerInfo->Obj().set_num_new_users_helped( pGameAccount->Obj().m_unNumNewUsersHelped );
		pSOCache->AddObject( pPlayerInfo );
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: A session is playing the game.
//-----------------------------------------------------------------------------
void CGCTF::YieldingSessionStartPlaying( CGCUserSession *pSession )
{
	Base::YieldingSessionStartPlaying( pSession );
}


//-----------------------------------------------------------------------------
// Purpose: A session has ended playing the game.
//-----------------------------------------------------------------------------
void CGCTF::YieldingSessionStopPlaying( CGCUserSession *pSession )
{
	Base::YieldingSessionStopPlaying( pSession );

	CTFUserSession *pTFUserSession = (CTFUserSession*)pSession;

	// Remove the session from the coaches list, without marking the game account client dirty
	m_mapCoaches.Remove( pTFUserSession->GetSteamID().GetAccountID() );
}


//-----------------------------------------------------------------------------
// Purpose: A game server has connected to the GC.
//-----------------------------------------------------------------------------
void CGCTF::YieldingSessionStartServer( CGCGSSession *pSession )
{
	Base::YieldingSessionStartServer( pSession );

	// Initiate authentication.
	((CTFGSSession*)pSession)->YieldingStartAuthentication();
}


//-----------------------------------------------------------------------------
// Purpose: A game server has disconnected from the GC.
//-----------------------------------------------------------------------------
void CGCTF::YieldingSessionStopServer( CGCGSSession *pSession )
{
	Base::YieldingSessionStopServer( pSession );

	CTFGSSession *pTFGameSession = (CTFGSSession*)pSession;

	// End authentication.
	RemoveAuthenticatedGameServer( pTFGameSession );
	// Holiday stuff.
	Halloween_ServerStopped( pTFGameSession );
}

//-----------------------------------------------------------------------------
// Purpose: Find out how many times a specific item definition has been crafted.
//-----------------------------------------------------------------------------
uint32 CGCTF::GetItemCraftCount( item_definition_index_t unItemDefId ) const
{
	typedef tCraftCountMap::IndexType_t index_t;
	index_t i = m_mapCraftCount.Find( unItemDefId );
	if ( i != m_mapCraftCount.InvalidIndex() )
		return m_mapCraftCount[i];

	return 0;
}

//-----------------------------------------------------------------------------
// Purpose: Set the number of times a specific item definition has been
//			crafted. This will error out and not use the new value if it's
//			lower than the current value.
//
//			Note: this does not update the database! This only updates the in-
//			memory structure!
//-----------------------------------------------------------------------------
void CGCTF::SetItemCraftCount( uint16 unItemDefId, uint32 unNewCraftCount )
{
	uint32 unCurrentCraftCount = GetItemCraftCount( unItemDefId );
	if ( unNewCraftCount <= unCurrentCraftCount )
	{
		EmitError( SPEW_GC, "Cannot lower craft count for item %u from %u to %u. Ignoring.\n", unItemDefId, unCurrentCraftCount, unNewCraftCount );
		return;
	}

	m_mapCraftCount.InsertOrReplace( unItemDefId, unNewCraftCount );
}

//-----------------------------------------------------------------------------
// Coaching
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool CGCTF::FindCoach( CTFUserSession &studentSession, CSteamID *pCoachSteamID )
{
	// @note if the coach map gets too big, we will need to do something...
	// find the best coach by checking their ratio of likes and dislikes to the number of times they have coached
	float flBestRatio = -1.0f;
	CTFUserSession *pBestCoachSession = NULL;
	FOR_EACH_MAP_FAST( m_mapCoaches, i )
	{
		CTFUserSession *pCoachSession = m_mapCoaches[i];
		// is the coach not the student and not already coaching?
		if ( pCoachSession->GetSteamID() != studentSession.GetSteamID() && pCoachSession->GetStudentSteamID().IsValid() == false )
		{
			CEconGameAccount* pCoachGameAccount = pCoachSession->GetEconGameAccount();
			int iTimesCoaching = max( pCoachGameAccount->Obj().m_unNumTimesCoaching, 1 );
			int iNumLikes = pCoachGameAccount->Obj().m_unNumLikesAsCoach;
			int iNumDislikes = pCoachGameAccount->Obj().m_unNumDislikesAsCoach;
			float flRatio = float( iNumLikes - iNumDislikes ) / float( iTimesCoaching );
			if ( flRatio > flBestRatio )
			{
				flBestRatio = flRatio;
				pBestCoachSession = pCoachSession;
			}			
		}
	}
	// if we found a coach, set them as the coach right now
	// since we are "match-making" the user can indicate that they like their coach
	if ( pBestCoachSession )
	{
		*pCoachSteamID = pBestCoachSession->GetSteamID();
		return true;
	}
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: Remove from coaches map
//-----------------------------------------------------------------------------
void CGCTF::RemoveFromCoaches( CTFUserSession &coachSession )
{
	m_mapCoaches.Remove( coachSession.GetSteamID().GetAccountID() );

	CEconGameAccountClient *pGameAccountClient = coachSession.GetEconSOCache()->GetGameAccountClient();
	if ( pGameAccountClient )
	{
		pGameAccountClient->Obj().set_in_coaches_list( false );
		coachSession.GetEconSOCache()->DirtyObjectField( pGameAccountClient, CSOEconGameAccountClient::kInCoachesListFieldNumber );
		coachSession.GetSOCache()->SendAllNetworkUpdates();
	}
}

//-----------------------------------------------------------------------------
// Purpose: Add to coaches map
//-----------------------------------------------------------------------------
void CGCTF::AddToCoaches( CTFUserSession& coachSession )
{
	m_mapCoaches.Insert( coachSession.GetSteamID().GetAccountID(), &coachSession );
	CEconGameAccountClient *pGameAccountClient = coachSession.GetEconSOCache()->GetGameAccountClient();
	if ( pGameAccountClient )
	{
		pGameAccountClient->Obj().set_in_coaches_list( true );
		coachSession.GetEconSOCache()->DirtyObjectField( pGameAccountClient, CSOEconGameAccountClient::kInCoachesListFieldNumber );
		coachSession.GetSOCache()->SendAllNetworkUpdates();
	}
}

//-----------------------------------------------------------------------------
// Purpose: Add to coaches map
//-----------------------------------------------------------------------------
bool CGCTF::IsRegisteredToCoach( const CSteamID &steamID ) const
{
	int idx = m_mapCoaches.Find( steamID.GetAccountID() );
	return m_mapCoaches.IsValidIndex( idx );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CGCTF::CalculateHolidays()
{
	CRTime currentTime( CRTime::RTime32TimeCur() );
	if ( Q_strcmp( cv_forced_holiday_date.GetString(), "" ) != 0 )
	{
		currentTime = CRTime::RTime32FromString( cv_forced_holiday_date.GetString() );
	}
	currentTime.SetToGMT( true );

	// Reset all holidays to be disabled by default.
	m_ActiveHolidays.ClearAll();

	// Ask each holiday type to describe whether it's currently active or not.
	for ( int i = 0; i < kHolidayCount; i++ )
	{
		if ( EconHolidays_IsHolidayActive( i, currentTime ) )
		{
			m_ActiveHolidays.Set( i );
		}
	}
}


//-----------------------------------------------------------------------------
// Leaderboards
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
uint32 CGCTF::Leaderboard_GetDuelWins() const
{
	return m_unDuelWinsLeaderboardID;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
uint32 CGCTF::Leaderboard_GetForMapToken( uint32 unMapTokenDefIdx ) const
{
	int idx = m_mapMapTokenToLeaderboardID.Find( unMapTokenDefIdx );
	if ( m_mapMapTokenToLeaderboardID.IsValidIndex( idx ) )
	{
		return m_mapMapTokenToLeaderboardID[idx];
	}
	return 0;
}


//-----------------------------------------------------------------------------
// Game Server Accounts
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CGCTF::IsGameServerAuthenticated( uint32 unAccountID ) const
{
	Assert( unAccountID > 0 );
	int idx = m_mapAuthenticatedGameServers.Find( unAccountID );
	if ( m_mapAuthenticatedGameServers.IsValidIndex( idx ) )
	{
		const CSteamID &steamIDGameServer = m_mapAuthenticatedGameServers[idx];
		CTFGSSession *pGameSession = FindTFGSSession( steamIDGameServer );
		return ( pGameSession != NULL );
	}
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CGCTF::AddAuthenticatedGameServer( uint32 unAccountID, const CSteamID &steamID )
{
	Assert( unAccountID > 0 );
	int idx = m_mapAuthenticatedGameServers.Find( unAccountID );
	if ( idx == m_mapAuthenticatedGameServers.InvalidIndex() )
	{
		m_mapAuthenticatedGameServers.Insert( unAccountID, steamID );
	}
	else
	{
		// Already in the map.  We had better be the guy logged into this account!
		Assert( m_mapAuthenticatedGameServers[ idx ] == steamID );
		m_mapAuthenticatedGameServers[ idx ] = steamID;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CGCTF::RemoveAuthenticatedGameServer( CTFGSSession *pGameSession )
{
	Assert( pGameSession->GetIsAuthenticated() );
	m_mapAuthenticatedGameServers.Remove( pGameSession->GetAccountID() );
	pGameSession->SetAccountID( 0 );
	pGameSession->SetOwnerSteamID( CSteamID() );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CGCTF::GetAuthenticatedServerSteamIDByAccountID( uint32 unAccountID, CSteamID &steamID )
{
	Assert( unAccountID > 0 );
	int idx = m_mapAuthenticatedGameServers.Find( unAccountID );
	if ( m_mapAuthenticatedGameServers.IsValidIndex( idx ) )
	{
		steamID = m_mapAuthenticatedGameServers[idx];
		return true;
	}
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CGCTF::NotifyGameServerChangedLevel( CTFGSSession *pGameSession, const char* pPreviousLevelName )
{
}
