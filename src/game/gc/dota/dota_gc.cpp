//========= Copyright 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "dota_gc.h"
#include "tier1/interface.h"
#include "dota_gcmessages.h"
#include "gc_chat.h"
#include "gcsdk/sqlaccess/schemaupdate.h"
#include "gcsdk/accountdetails.h"
#include "filesystem.h"
#include "dota_party.h"
#include "dota_lobby.h"
#include "dota_gs_session.h"
#include "dota_lobbymanager.h"

#include "tier1/tier1.h"
#include "tier2/tier2.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

extern void InitGCDOTAMessageTypes();


CGCDOTA g_GCDOTA;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CGCDOTA, IGameCoordinator, GAMECOORDINATOR_INTERFACE_VERSION, g_GCDOTA );

CGCDOTA *GGCDOTA()
{
	return &g_GCDOTA;
}


CGCDOTA::CGCDOTA( ) 
{
	m_pHeroesKeyValues = NULL;
	m_pAbilitiesKeyValues = NULL;
	m_pItemsKeyValues = NULL;

	m_pGCChat = new CGCChat();
}


CGCDOTA::~CGCDOTA()
{
	delete m_pGCChat;
}


//-----------------------------------------------------------------------------
// Purpose: Performs initialization of stuff that the game-specific GC needs to
//			init
//-----------------------------------------------------------------------------
bool CGCDOTA::OnInit()
{
	InitGCDOTAMessageTypes();

	if( !Base::OnInit() )
		return false;

	m_nMatchCounter = 0;

	if ( !LoadKeyValuesFiles() )
		return false;

	DOTA_GCSCHEMA::GenerateIntrinsicSQLSchema( GSchemaFull() );

	REG_SHARED_OBJECT_SUBCLASS( CDOTAHeroStandings, k_SOFlag_SendToUsers );
	REG_SHARED_OBJECT_SUBCLASS( CDOTAGameAccountClient, k_SOFlag_SendToUsers );	
	REG_SHARED_OBJECT_SUBCLASS( CDOTAParty, k_SOFlag_SendToUsers );
	REG_SHARED_OBJECT_SUBCLASS( CDOTALobby, k_SOFlag_SendToUsers | k_SOFlag_SendToGameservers );
	
	CJobUpdateSchema *pUpdateJob = new CJobUpdateSchema( this, DOTA_GCSCHEMA::ITABLE_STATS_BEGIN );
	pUpdateJob->StartJob( NULL );	

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Final step before the DLL is unloaded
//-----------------------------------------------------------------------------
void CGCDOTA::OnUninit( )
{
	Base::OnUninit();
}

#define DOTA_HERO_HEROES_FILE "scripts/npc/npc_heroes.txt"
#define DOTA_ABILITIES_FILE "scripts/npc/npc_abilities.txt"
#define DOTA_ITEMS_FILE "scripts/npc/items.txt"

//-----------------------------------------------------------------------------
bool CGCDOTA::LoadKeyValuesFiles()
{
	// Create a key values buffer and load the heroes file.
	m_pHeroesKeyValues = new KeyValues( "DOTAHeroes" );
	if ( !m_pHeroesKeyValues )
	{
		Warning( "Failed to create a DOTA heroes key value buffer.\n" );
		return false;
	}

	if ( !m_pHeroesKeyValues->LoadFromFile( g_pFullFileSystem, DOTA_HERO_HEROES_FILE, "GAME" ) )
	{
		Warning( "Failed to load %s!\n", DOTA_HERO_HEROES_FILE );
		return false;
	}
	
	// Create a key values buffer and load the abilities file.
	m_pAbilitiesKeyValues = new KeyValues( "DOTAAbilities" );
	if ( !m_pAbilitiesKeyValues )
	{
		Warning( "Failed to create a DOTA abilities key value buffer.\n" );
		return false;
	}

	if ( !m_pAbilitiesKeyValues->LoadFromFile( g_pFullFileSystem, DOTA_ABILITIES_FILE, "GAME" ) )
	{
		Warning( "Failed to load %s!\n", DOTA_ABILITIES_FILE );
		return false;
	}

	// Create a key values buffer and load the heroes file.
	m_pItemsKeyValues = new KeyValues( "DOTAItems" );
	if ( !m_pItemsKeyValues )
	{
		Warning( "Failed to create a DOTA items key value buffer.\n" );
		return false;
	}

	if ( !m_pItemsKeyValues->LoadFromFile( g_pFullFileSystem, DOTA_ITEMS_FILE, "GAME" ) )
	{
		Warning( "Failed to load %s!\n", DOTA_ITEMS_FILE );
		return false;
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Called every frame. Mostly updates times and pulses the job manager
//-----------------------------------------------------------------------------
bool CGCDOTA::OnMainLoopOncePerFrame( CLimitTimer &limitTimer )
{
	bool bRet = CGCGameBase::OnMainLoopOncePerFrame( limitTimer );

	return bRet;
}


//-----------------------------------------------------------------------------
// Purpose: Perform any post-SQL startup work
//-----------------------------------------------------------------------------
bool CGCDOTA::BYieldingFinishStartup()
{
	if ( !Base::BYieldingFinishStartup() )
		return false;

	CSQLAccess sqlAccess;
	if( !sqlAccess.BYieldingExecuteSingleResult<uint32, uint32>( NULL, "SELECT MAX(MatchID) FROM Matches", k_EGCSQLType_int32, &m_nMatchCounter, NULL ) )
	{
		EmitError( SPEW_GC, "Failed to read max MatchID\n" );
		return false;
	}
	// disable stats schema for public
	//if ( !GetStatsSchema()->BYieldingInit() )
	//{
		//EmitError( SPEW_GC, "Failed to init stats schema\n" );
		//return false;
	//}
	m_nMatchCounter++;  // our next ID is one past the current max ID

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Loads all DOTA shared objects into the cache
//-----------------------------------------------------------------------------
bool CGCDOTA::BYieldingLoadSOCache( CGCSharedObjectCache *pSOCache )
{
	// Game servers don't have anything in their caches.
	if( !pSOCache->GetOwner().BIndividualAccount() )
		return Base::BYieldingLoadSOCache( pSOCache );

	uint32 unAccountID = pSOCache->GetOwner().GetAccountID();
	
	static const CColumnSet csHeroStandings = CSET_3_COL( CSchGameHeroStandings, k_iField_unHeroID, k_iField_unWins, k_iField_unLosses );		// Create the column for the hero win/loss data for the SOCache.
	static const CColumnSet csGameAccountClient = CSET_FULL( CSchGameAccountClient );

	// Build the query. We only need to do that once.
	static CFmtStr1024 sLoadQuery;
	if ( sLoadQuery.Length() == 0 )
	{
		sLoadQuery.Append( 
		"DECLARE @AccountID int "
		"SET @AccountID = ? " );

		CFmtStr1024 sStatement;

		// Load the hero data record(s) for this user - Table(0).
		BuildSelectStatementText( &sStatement, csHeroStandings );
		sStatement.Append( " WHERE AccountID = @AccountID " );
		sLoadQuery.Append( sStatement );

		// Load the account record for this user - Table(1).
		BuildSelectStatementText( &sStatement, csGameAccountClient );
		sStatement.Append( " WHERE AccountID = @AccountID " );
		sLoadQuery.Append( sStatement );
	}

	// Load the cache from SQL.
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( unAccountID );
	if( !sqlAccess.BYieldingExecute( "CGCDOTA::BYieldingLoadSOCache", sLoadQuery ) )
		return false;

	// Did we get the number of results we expect?
	if ( sqlAccess.GetResultSetCount() != 2 )
		return false;

	// Ensure space for the population of the cache.
	uint32 nRecordCount = sqlAccess.GetResultSetRowCount( 0 );
	pSOCache->GetTypeCache( CDOTAHeroStandings::k_nTypeID, true )->EnsureCapacity( nRecordCount );

	// Get the hero data from the result and add them to the cache.
	for( CSQLRecord record( 0, sqlAccess.GetResults()->GetResultSet( 0 ) ); record.IsValid(); record.NextRow() )
	{
		CSchGameHeroStandings schRecord;
		record.BWriteToRecord( &schRecord, csHeroStandings );

		// Create a new hero data object.
		CDOTAHeroStandings *pObj = new CDOTAHeroStandings();
		pObj->Obj().set_account_id( unAccountID );
		pObj->ReadFromRecord( schRecord );
		pSOCache->AddObject( pObj );
	}

 	CSchGameAccountClient schGameAccountClient;
 	schGameAccountClient.m_unAccountID = unAccountID;
 	pSOCache->BYieldingLoadProtoBufSingleton<CDOTAGameAccountClient, CSchGameAccountClient>( sqlAccess.GetResults()->GetResultSet( 1 ), csGameAccountClient, schGameAccountClient );

	return Base::BYieldingLoadSOCache( pSOCache );
}


void CGCDOTA::YieldingSessionStartPlaying( CGCUserSession *pSession )
{
	Base::YieldingSessionStartPlaying( pSession );
//	EmitInfo( SPEW_GC, 3, 3, "SessionStartPlaying(%s)\n", pSession->GetSteamID().Render() );

	// subscribe the owner of the cache to its own cache
	pSession->GetSOCache()->AddSubscriber( pSession->GetSteamID() );
}


void CGCDOTA::YieldingSessionStopPlaying( CGCUserSession *pSession )
{
	Base::YieldingSessionStopPlaying( pSession );
//	EmitInfo( SPEW_GC, 3, 3, "SessionStopPlaying(%s)\n", pSession->GetSteamID().Render() );
	pSession->GetSOCache()->RemoveSubscriber( pSession->GetSteamID() );

	if ( m_pGCChat )
	{
		m_pGCChat->OnUserStoppedPlaying( pSession->GetSteamID() );
	}
}


void CGCDOTA::YieldingSessionStartServer( CGCGSSession *pSession )
{
	Base::YieldingSessionStartServer( pSession );
//	EmitInfo( SPEW_GC, 3, 3, "SessionStartServer(%s)\n", pSession->GetSteamID().Render() );

	// server subscribes to his own cache
	pSession->GetSOCache()->AddSubscriber( pSession->GetSteamID() );

	GCSDK::CGCMsg<MsgGCOnSessionStartServer_t> msg( k_EMsgGCOnSessionStartServer );
	BSendGCMsgToClient( pSession->GetSteamID(), msg );
}


void CGCDOTA::YieldingSessionStopServer( CGCGSSession *pSession )
{
	Base::YieldingSessionStopServer( pSession );

	if ( pSession && pSession->GetSOCache() )
	{
		pSession->GetSOCache()->RemoveSubscriber( pSession->GetSteamID() );
	}

	//	EmitInfo( SPEW_GC, 3, 3, "SessionStopServer(%s)\n", pSession->GetSteamID().Render() );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void CGCDOTA::YieldingPreTestSetup()
{
	CSQLAccess sqlAccess;
	for ( int iTable = DOTA_GCSCHEMA::ITABLE_STATS_BEGIN - 1; iTable >= 0; iTable-- )
	{
		CSchema &refSchema = GCSDK::GSchemaFull().GetSchema( iTable );

		// And it's policy is to wipe ...
		if ( refSchema.GetTestWipePolicy() != GCSDK::k_EWipePolicyPreserveAlways )
		{
			// Wipe the table.
			bool bSuccess = sqlAccess.BYieldingWipeTable( iTable );
			Assert( bSuccess );

			EmitInfo( SPEW_GC, 4, 4, "Wiping table %s ... %s\n", refSchema.GetPchName(), bSuccess ? "successful" : "failed" );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Creates a DOTA-specific subclass of CGCUserSession so it can store
//			extra stuff.
// Input  : steamID - the user to create a session for
//			pSOCache - the shared object cache of that user
//-----------------------------------------------------------------------------
CGCUserSession *CGCDOTA::CreateUserSession( const CSteamID & steamID, CGCSharedObjectCache *pSOCache ) const
{
	CDOTAUserSession *pSession = new CDOTAUserSession( steamID, pSOCache );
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
// Purpose: Creates a DOTA-specific subclass of CGCUserSession so it can store
//			extra stuff.
// Input  : steamID - the user to create a session for
//			pSOCache - the shared object cache of that user
//-----------------------------------------------------------------------------
CGCGSSession *CGCDOTA::CreateGSSession( const CSteamID & steamID, CGCSharedObjectCache *pSOCache, uint32 unServerAddr, uint16 usServerPort ) const
{
	return new CDOTAGSSession( steamID, pSOCache, unServerAddr, usServerPort );
}

//-----------------------------------------------------------------------------
uint32 CGCDOTA::GetNextMatchID()
{
	Assert( m_nMatchCounter > 0 );
	if ( m_nMatchCounter == 0 )
	{
		EmitWarning( SPEW_CONSOLE, 1, "Attempt to use uninitialized match counter\n" );
		return 0;
	}
	return m_nMatchCounter++;
}

//-----------------------------------------------------------------------------
void CGCDOTA::SetHighestMatchID( int nMatchID )
{
	m_nMatchCounter = MAX( 1, nMatchID + 1 );
}

//-----------------------------------------------------------------------------
// Finds a game server without an associated CDOTALobby
// TODO: Expand this to look at lobby member geolocation, etc.
//-----------------------------------------------------------------------------
CDOTAGSSession *CGCDOTA::FindFreeGSSessionForLobby( CDOTALobby *pLobby, const char *key )
{
	for ( CGCGSSession **ppGSSession = GetFirstGSSession(); ppGSSession; ppGSSession = GGCGameBase()->GetNextGSSession( ppGSSession ) )
	{
		CDOTAGSSession *pDOTAGSSession = static_cast<CDOTAGSSession*>( *ppGSSession );

		if ( DOTALobbyManager()->FindLobbyByServerID( pDOTAGSSession->GetSteamID() ) ||
			 pDOTAGSSession->GetUserCount() > 0 )
			continue;

		if ( !pDOTAGSSession->m_serverKey.IsEmpty() )
		{
			if ( !key || Q_strcmp( key, pDOTAGSSession->m_serverKey.String() ) )
			{
				continue;
			}
		}

		return pDOTAGSSession;
	}
	return NULL;
}

//=============================================================================
//
// Job - Find highest used match ID
//

//-----------------------------------------------------------------------------
bool CGCJobFindHighestMatchID::BYieldingRunJob( void * )
{
	CSQLAccess sqlAccess;
	int nHighestMatchID = 0;
	if( !sqlAccess.BYieldingExecuteScalarInt( __FUNCTION__, 
		"SELECT MAX(MatchID) FROM ( SELECT MatchID FROM Matches UNION ALL SELECT 0 ) m", 
		&nHighestMatchID ) )
		return false;

	m_pGCDOTA->SetHighestMatchID( nHighestMatchID );
	return true;
}

#if 0
// JMS: Revisit this job when we get externaltests running.  Ideally the external test would be doing exactly the same thing as our game server (a match signout message), rather than running a custom job.

//=============================================================================
//
// Job - Hero standings data.
//
class CGCJobHeroStandings : public CGCDOTAJob
{
public:

	CGCJobHeroStandings( CGCDOTA *pGC ) : CGCDOTAJob( pGC )	{}
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
	bool BYieldingAddStandings( const CSteamID &steamID, CGCMsg<MsgGCHeroStandingsData_t> *pMsg, EGCMsgResponse *pResponse );
};

GC_REG_JOB( CGCDOTA, CGCJobHeroStandings, "CGCJobHeroStandings", k_EMsgGCHeroStandings, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pNetPacket - 
// Output : Returns true on success, false on failure
//-----------------------------------------------------------------------------
bool CGCJobHeroStandings::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	// Get the GC message from the packet.
	CGCMsg<MsgGCHeroStandingsData_t> msg( pNetPacket );
			
	// Get the SteamID of the player sending the packet and make sure it is an individual.
	CSteamID steamID( msg.Hdr().m_ulSteamID );
	if( !steamID.BIndividualAccount() )
		return false;

	// Act on message.
	EGCMsgResponse nResponse;
	bool bResult = BYieldingAddStandings( steamID, &msg, &nResponse );

	// Send the response.
	GCSDK::CGCMsg<MsgGCGeneralResponse_t> msgResponse( k_EMsgGCGeneralResponse );
	msgResponse.Body().m_nResponse = nResponse;
	GGCDOTA()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msgResponse );

	// Return success or failure.
	return bResult;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pMsg - 
//			*pResponse - 
// Output : Returns true on success, false on failure
//-----------------------------------------------------------------------------
bool CGCJobHeroStandings::BYieldingAddStandings( const CSteamID &steamID, CGCMsg<MsgGCHeroStandingsData_t> *pMsg, EGCMsgResponse *pResponse )
{
	// Get the user's session.
	CDOTAUserSession *pUserSession = m_pGCDOTA->YieldingGetLockedDOTAUserSession( steamID );
	if( !pUserSession )
	{
		EmitError( SPEW_GC, CFmtStr( "CGCJobHeroStandings request for %s, but he didn't have a session\n", steamID.Render() ) );
		*pResponse = k_EGCMsgResponseNotLoggedOn;
		return true;
	}

	// Verify that the data we want to update is updating the correct SOCache!
	uint32 unAccountID = pUserSession->GetSOCache()->GetOwner().GetAccountID();
	if ( pMsg->Hdr().m_ulSteamID == static_cast<uint64>( unAccountID ) )
	{
		*pResponse = k_EGCMsgResponseNoMatch;
		return true;
	}

	// Unpack the message.
	uint32 unHeroID = pMsg->Body().m_unHeroID;
	bool bWin = pMsg->Body().m_bWin;

	// Start the SQLAccess transaction.
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "StandingsData" );

	// If the user has played with this hero before find the record and update it.
	if ( !pUserSession->FindAndModifyStandingsData( sqlAccess, unHeroID, bWin ) )
	{
		// The user has not played with this hero before create a new record and populate it.
		if ( !pUserSession->CreateStandingsData( sqlAccess, unHeroID, bWin ) )
		{
			*pResponse = k_EGCMsgFailedToCreate;
			return true;
		}
	}

	// Commit the SQLAccess transaction.
	if ( sqlAccess.BCommitTransaction() )
	{
		pUserSession->GetSOCache()->SendAllNetworkUpdates();
	}

	*pResponse = k_EGCMsgResponseOK;
	return true;
}
#endif

//-----------------------------------------------------------------------------
// Purpose: Force a resend of this client's SO cache (via resubscription).
//			This is only needed because the Steam client doesn't always send us a SessionStartPlaying if they relaunch the game quickly.
//-----------------------------------------------------------------------------
class CGCJobResendSOCache : public CGCDOTAJob
{
public:
	CGCJobResendSOCache( CGCDOTA *pGC ) : CGCDOTAJob( pGC ) { }

	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgForceSOCacheResend> msg( pNetPacket );
		CSteamID steamID = msg.Hdr().client_steam_id();

		CGCSharedObjectCache *pSOCache = GGCDOTA()->YieldingGetLockedSOCache( steamID );
		if ( pSOCache )
		{
			//pSOCache->RemoveSubscriber( steamID );
			//pSOCache->AddSubscriber( steamID );
			pSOCache->SendSubscriberMessage( steamID );
		}

		return true;
	}
};
GC_REG_JOB( CGCDOTA, CGCJobResendSOCache, "CGCJobResendSOCache", k_EMsgForceSOCacheResend, k_EServerTypeGC );


class CGCJobPrintSteamID : public CGCDOTAJob
{
public:

	CGCJobPrintSteamID( CGCDOTA *pGC, uint64 unSteamID ) : CGCDOTAJob( pGC ), m_unSteamID( unSteamID ) { }
	bool BYieldingRunGCJob()
	{
		CSteamID steamID( m_unSteamID );
		CAccountDetails *pDetails = GGCDOTA()->YieldingGetAccountDetails( steamID );
		if ( pDetails )
		{
			EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Account: %s Name: %s\n", pDetails->GetAccountName(), pDetails->GetPersonaName() );
		}
		return true;
	}
	uint64 m_unSteamID;
};

GC_CON_COMMAND( print_steam_id_64, "Renders a uint64 SteamID" )
{
	if ( args.ArgC() != 2 )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Usage: print_steam_id <64bit steamid>\n" );
		return;
	}
	//args[0];
	uint64 unID = Q_atoi64( args[1] );
	CSteamID steamID( unID );
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "SteamID: %s\n", steamID.Render() );
	CGCJobPrintSteamID *pJob = new CGCJobPrintSteamID( GGCDOTA(), unID );
	pJob->StartJob( NULL );
}

GC_CON_COMMAND( print_steam_id, "Renders a uint32 Dota AccountID" )
{
	if ( args.ArgC() != 2 )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Usage: print_steam_id <32bit accountid>\n" );
		return;
	}
	//args[0];
	uint32 unAccountID = atoi( args[1] );
	CSteamID steamID( unAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "SteamID: %s\n", steamID.Render() );
	CGCJobPrintSteamID *pJob = new CGCJobPrintSteamID( GGCDOTA(), steamID.ConvertToUint64() );
	pJob->StartJob( NULL );
}