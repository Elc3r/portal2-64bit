//========= Copyright 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "swarm_gc.h"
#include "tier1/interface.h"
#include "swarm_gcmessages.h"
#include "gcsdk/sqlaccess/schemaupdate.h"
#include "swarm_game_account_client.h"
#include "filesystem.h"
#include "shared_gcmessages.h"
#include "tier1/tier1.h"
#include "tier2/tier2.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

extern void InitGCSwarmMessageTypes();
extern void InitGCSharedMessageTypes();


CGCSwarm g_GCSwarm;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CGCSwarm, IGameCoordinator, GAMECOORDINATOR_INTERFACE_VERSION, g_GCSwarm );

CGCSwarm *GGCSwarm()
{
	return &g_GCSwarm;
}


CGCSwarm::CGCSwarm( ) 
: m_kvAchievementConfig( "achievementconfig" )
{
}


CGCSwarm::~CGCSwarm()
{
}


//-----------------------------------------------------------------------------
// Purpose: Performs initialization of stuff that the game-specific GC needs to
//			init
//-----------------------------------------------------------------------------
bool CGCSwarm::OnInit()
{
	InitGCSwarmMessageTypes();
	InitGCSharedMessageTypes();

	if( !Base::OnInit() )
		return false;

	// read the achievement config file
	if ( !m_kvAchievementConfig->LoadFromFile( g_pFullFileSystem, "achievementconfig.vdf", "CONFIG" ) )
	{
		EmitError( SPEW_GC, "Unable to load cross-game achievement config file \"achievementconfig.vdf\"\n" );
		return false;
	}

	SWARM_GCSCHEMA::GenerateIntrinsicSQLSchema( GSchemaFull() );

	REG_SCHEMA_SHARED_OBJECT_SUBCLASS( CSwarmGameAccountClient, k_SOFlag_SendToUsers );
	
	CJobUpdateSchema *pUpdateJob = new CJobUpdateSchema( this, SWARM_GCSCHEMA::ITABLE_STATS_BEGIN );
	pUpdateJob->StartJob( NULL );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Final step before the DLL is unloaded
//-----------------------------------------------------------------------------
void CGCSwarm::OnUninit( )
{
	Base::OnUninit();
}


//-----------------------------------------------------------------------------
// Purpose: Called every frame. Mostly updates times and pulses the job manager
//-----------------------------------------------------------------------------
bool CGCSwarm::OnMainLoopOncePerFrame( CLimitTimer &limitTimer )
{
	bool bRet = CGCGameBase::OnMainLoopOncePerFrame( limitTimer );

	return bRet;
}


//-----------------------------------------------------------------------------
// Purpose: Perform any post-SQL startup work
//-----------------------------------------------------------------------------
bool CGCSwarm::BYieldingFinishStartup()
{
	return GetStatsSchema()->BYieldingInit();
}


//-----------------------------------------------------------------------------
// Purpose: Loads all Swarm shared objects into the cache
//-----------------------------------------------------------------------------
bool CGCSwarm::BYieldingLoadSOCache( CSharedObjectCache *pSOCache )
{
	// Game servers don't have anything in their caches.
	if( !pSOCache->GetOwner().BIndividualAccount() )
		return true;

	/*
	uint32 unAccountID = pSOCache->GetOwner().GetAccountID();

	// Create the column for the hero win/loss data for the SOCache.
	static const CColumnSet csHeroStandings = CSET_3_COL( CSchGameHeroStandings, k_iField_unHeroID, k_iField_unWins, k_iField_unLosses );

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

		// Load the hero data record(s) for this user - Table(0).
		BuildSelectStatementText( &sStatement, CSET_FULL( CSchGameAccountClient ) );
		sStatement.Append( " WHERE AccountID = @AccountID " );
		sLoadQuery.Append( sStatement );
	}

	// Load the cache from SQL.
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( unAccountID );
	if( !sqlAccess.BYieldingExecute( "CGCSwarm::BYieldingLoadSOCache", sLoadQuery ) )
		return false;

	// Did we get the number of results we expect?
	if ( sqlAccess.GetResultSetCount() != 2 )
		return false;

	// Ensure space for the population of the cache.
	uint32 nRecordCount = sqlAccess.GetResultSetRowCount( 0 );
	pSOCache->GetTypeCache( CSwarmHeroStandings::k_iTable, true )->EnsureCapacity( nRecordCount );

	// Get the hero data from the result and add them to the cache.
	for ( uint32 iRecord = 0; iRecord < nRecordCount; ++iRecord )
	{
		// Create a new hero data object.
		CSwarmHeroStandings *pHeroData = new CSwarmHeroStandings( unAccountID );
		if ( !pHeroData )
		{
//			Debug message!
			return false;
		}

		// Get the current record data and copy it.
		CSQLRecord recCurrent = sqlAccess.GetResultRecord( 0, iRecord );
		recCurrent.BWriteToRecord( &pHeroData->Obj(), csHeroStandings );

		pSOCache->AddObject( pHeroData );
	}

	// Load the player summary.
	if ( !pSOCache->BYieldingLoadSchSingleton<CSwarmGameAccountClient>( sqlAccess.GetResults()->GetResultSet( 1 ), CSET_FULL( CSchGameAccountClient ), CSwarmGameAccountClient( unAccountID ) ) )
		return false;

	*/

	return true;
}


void CGCSwarm::YieldingSessionStartPlaying( CGCUserSession *pSession )
{
	CGCBase::YieldingSessionStartPlaying( pSession );
//	EmitInfo( SPEW_GC, 3, 3, "SessionStartPlaying(%s)\n", pSession->GetSteamID().Render() );
	
	// subscribe the owner of the cache to its own cache
	pSession->GetSOCache()->AddSubscriber( pSession->GetSteamID() );
}


void CGCSwarm::YieldingSessionStopPlaying( CGCUserSession *pSession )
{
	CGCBase::YieldingSessionStopPlaying( pSession );
//	EmitInfo( SPEW_GC, 3, 3, "SessionStopPlaying(%s)\n", pSession->GetSteamID().Render() );
	pSession->GetSOCache()->RemoveSubscriber( pSession->GetSteamID() );
}


void CGCSwarm::YieldingSessionStartServer( CGCGSSession *pSession )
{
	CGCBase::YieldingSessionStartServer( pSession );
//	EmitInfo( SPEW_GC, 3, 3, "SessionStartServer(%s)\n", pSession->GetSteamID().Render() );
}


void CGCSwarm::YieldingSessionStopServer( CGCGSSession *pSession )
{
	CGCBase::YieldingSessionStopServer( pSession );
	//	EmitInfo( SPEW_GC, 3, 3, "SessionStopServer(%s)\n", pSession->GetSteamID().Render() );
	RemoveSOCache( pSession->GetSteamID() );
	pSession->RemoveSOCache();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void CGCSwarm::YieldingPreTestSetup()
{
	CSQLAccess sqlAccess;
	for ( int iTable = SWARM_GCSCHEMA::ITABLE_STATS_BEGIN - 1; iTable >= 0; iTable-- )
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
// Purpose: Creates a Swarm-specific subclass of CGCUserSession so it can store
//			extra stuff.
// Input  : steamID - the user to create a session for
//			pSOCache - the shared object cache of that user
//-----------------------------------------------------------------------------
CGCUserSession *CGCSwarm::CreateUserSession( const CSteamID & steamID, CSharedObjectCache *pSOCache ) const
{
	CSwarmUserSession *pSession = new CSwarmUserSession( steamID, pSOCache );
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
// Purpose: Creates a Swarm-specific subclass of CGCUserSession so it can store
//			extra stuff.
// Input  : steamID - the user to create a session for
//			pSOCache - the shared object cache of that user
//-----------------------------------------------------------------------------
CGCGSSession *CGCSwarm::CreateGSSession( const CSteamID & steamID, CSharedObjectCache *pSOCache, uint32 unServerAddr, uint16 usServerPort ) const
{
	return new CSwarmGSSession( steamID, pSOCache, unServerAddr, usServerPort );
}

//-----------------------------------------------------------------------------
// Purpose: Processes a k_EGCMsgAchievementAwarded message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobAchievementEarned : public CGCSwarmJob
{
public:
	CGCJobAchievementEarned( CGCSwarm *pGC ) : CGCSwarmJob( pGC ) { }
	bool BYieldingRunJobFromMsg( CNetPacket *pNetPacket );
};

bool CGCJobAchievementEarned::BYieldingRunJobFromMsg( CNetPacket *pNetPacket )
{
	CGCMsg<MsgGCAchievementAwarded_t> msg( pNetPacket );

	// get the achievement name
	CUtlString sAchievementName;
	if( !msg.BReadStr( &sAchievementName ) )
	{
		EmitError( SPEW_GC, "Unable to read achievement name out of k_EGCMsgAchievementAwarded message\n" );
		return false;
	}

	AppId_t appIdTarget = (AppId_t)m_pGCSwarm->GetAchievementConfig()->GetInt( sAchievementName, (int)k_uAppIdInvalid );
	if( appIdTarget == k_uAppIdInvalid )
		return true;

	// forward this if appropriate
	CGCInterMsg<MsgInterGCAchievementAwarded_t> msgForward( k_EMsgInterGCAchievementAwarded );
	msgForward.Body().m_ulSteamID = msg.Hdr().m_ulSteamID;
	msgForward.AddStrData( sAchievementName );
	msgForward.ExpectingReply( GetJobID() );
	m_pGC->BSendGCInterMessage( appIdTarget, msgForward );

	CGCInterMsg< MsgInterGCAchievementAwardedResponse_t > msgForwardReply;
	if( !BYieldingWaitForMsg( &msgForwardReply, k_EMsgInterGCAchievementAwardedResponse ) )
	{
		return false;
	}

	CGCMsg< MsgGCHatCreated_t > msgToClient( k_EMsgGCHatCreated );
	msgToClient.Body().m_bAppPlayed = msgForwardReply.Body().m_bAppPlayed;
	msgToClient.Body().m_unItemId = msgForwardReply.Body().m_ulItemID;

	m_pGC->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msgToClient );

	return true;
}

GC_REG_JOB( CGCSwarm, CGCJobAchievementEarned, "CGCJobAchievementEarned", k_EGCMsgAchievementAwarded, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Gets a notification when steam has refreshed metadata and reloads
//	the stats and achievements schema
//-----------------------------------------------------------------------------
bool CGCJobAppInfoUpdated::BYieldingRunGCJob()
{
	return m_pGCSwarm->GetStatsSchema()->BYieldingInit();
}

GC_REG_JOB( CGCSwarm, CGCJobAppInfoUpdated, "CGCJobAppInfoUpdated", k_EGCMsgAppInfoUpdated, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Responds to a request from another GC to learn if a user has a 
//			particular set of achievements.
//-----------------------------------------------------------------------------
class CGCJobLoadAchievements : public CGCSwarmJob
{
public:
	CGCJobLoadAchievements( CGCSwarm *pGC ) : CGCSwarmJob( pGC ) { }
	bool BYieldingRunJobFromMsg( CNetPacket *pNetPacket );
};

bool CGCJobLoadAchievements::BYieldingRunJobFromMsg( CNetPacket *pNetPacket)
{
	CGCInterMsg< MsgInterGCLoadAchievements_t > msgInter( pNetPacket );

	// Build a message asking for the stats for this user that contain achievements
	const CUtlVector<uint16> &vecStatIDs = m_pGCSwarm->GetStatsSchema()->GetAchievementStatIDs();
	if ( 0 == vecStatIDs.Count() )
	{
		EmitError( SPEW_GC, "This game does not have any achievements\n" );
		return true;
	}

	CGCMsg<MsgGetUserStats_t> msg( k_EGCMsgGetUserStats );
	msg.ExpectingReply( GJobCur().GetJobID() );
	msg.Body().m_ulSteamID = msgInter.Body().m_ulSteamID;
	msg.Body().m_cStatIDs = vecStatIDs.Count();
	msg.AddVariableLenData( vecStatIDs.Base(), sizeof(uint16) * vecStatIDs.Count() );

	CGCMsg<MsgGetUserStatsResponse_t> msgReply;
	if ( !( (CGCJob&)GJobCur() ).BYldSendMessageAndGetReply( CSteamID(), msg, 30, &msgReply, k_EGCMsgGetUserStatsResponse ) ||
		!msgReply.Body().m_bSuccess )
	{
		EmitError( SPEW_GC, "No response from Steam for achievement query for %s from %d\n", CSteamID( msgInter.Body().m_ulSteamID ).Render(), msgInter.Hdr().m_unSourceAppId );
		return true;
	}

	Assert( msgInter.Body().m_ulSteamID == msgReply.Body().m_ulSteamID );

	CGCInterMsg< MsgInterGCLoadAchievementsResponse_t > msgInterReply( k_EMsgInterGCLoadAchievementResponse, msgInter );
	msgInterReply.Body().m_ulSteamID = msgInter.Body().m_ulSteamID;
	msgInterReply.Body().m_cAchievements = msgInter.Body().m_cAchievements;

	// pull all the stats into a nice map so we can test them quickly
	CUtlMap<uint16, uint32> mapStats( DefLessFunc( uint16 ) );
	for ( int i = 0; i < msgReply.Body().m_cStats; i++ )
	{
		int16 u16StatID;
		int32 u32Data;
		bool bRet = msgReply.BReadInt16Data( &u16StatID );
		bRet &= msgReply.BReadIntData( &u32Data );

		if ( bRet )
		{
			mapStats.Insert( u16StatID, u32Data );
		}
		else
		{
			EmitError( SPEW_GC, "Got corrupt stats data from steam\n" );
		}
	}

	// walk through the list of requested achievements and see if this player has unlocked them
	for( uint32 i = 0; i< msgInter.Body().m_cAchievements; i++ )
	{
		CUtlString sAchievementName;
		if( !msgInter.BReadStr( &sAchievementName ) )
		{
			EmitError( SPEW_GC, "Got corrupt request for achievements from GC %d from steam\n", msgInter.Hdr().m_unSourceAppId );
			break;
		}

		uint16 usStatID;
		uint16 usBitID;
		bool bUnlocked = false;
		if( !m_pGCGameBase->GetStatsSchema()->BGetAchievementBit( sAchievementName, &usStatID, &usBitID ) )
		{
			EmitError( SPEW_GC, "Request for nonexistent achievement %s from %d\n", sAchievementName.Get(), msgInter.Hdr().m_unSourceAppId );
		}
		else
		{
			int nStatIndex = mapStats.Find( usStatID );
			if( mapStats.IsValidIndex( nStatIndex ) )
			{
				bUnlocked = 0 != (mapStats[nStatIndex] & ( 0x1<< usBitID ) );
			}
		}
		msgInterReply.AddBoolData( bUnlocked );
	}

	return m_pGCGameBase->BSendGCInterMessage( msgInter.Hdr().m_unSourceAppId, msgInterReply );
}

GC_REG_JOB( CGCSwarm, CGCJobLoadAchievements, "CGCJobLoadAchievements", k_EMsgInterGCLoadAchievements, k_EServerTypeGC );
