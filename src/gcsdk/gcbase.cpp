//========= Copyright 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "stdafx.h"
#include "gcbase.h"
#include "tier1/interface.h"
#include "gcjob.h"
#include "sqlaccess/schemaupdate.h"
#include "gcsystemmsgs.h"
#include "rtime.h"
#include "msgprotobuf.h"
#include "gcsdk_gcmessages.pb.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace GCSDK
{

CGCBase *g_pGCBase = NULL;


GCConVar cv_concurrent_start_playing_limit( "concurrent_start_playing_limit", "1000" );
GCConVar cv_logon_surge_start_playing_limit( "logon_surge_start_playing_limit", "100" );

//-----------------------------------------------------------------------------
// Purpose: Overrides the spew func used by Msg and DMsg to print to the console
//-----------------------------------------------------------------------------
//SpewRetval_t ConsoleSpewFunc( SpewType_t type, const tchar *pMsg )
//{
//	if ( sizeof( tchar ) == sizeof( char ) )
//	{
//		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "%hs", pMsg );
//	}
//	else
//	{
//		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "%ls", pMsg );
//	}
//
//	return SPEW_CONTINUE;
//}


class CGCShutdownJob : public CGCJob
{
public:
	CGCShutdownJob( CGCBase *pGC ) : CGCJob( pGC ) {}

	virtual bool BYieldingRunGCJob()
	{
		m_pGC->SetIsShuttingDown( true );

		// tell the job manager that we are shutting down, so it can timeout all the jobs
		m_pGC->GetJobMgr().SetIsShuttingDown( true );

		// Log off all of the game servers and users, so that if something
		// in the log off dirties caches they can be written back
		CUtlVector<CSteamID> vecIDsToStop;
		for( CGCGSSession **ppSession = m_pGC->GetFirstGSSession(); ppSession != NULL; ppSession = m_pGC->GetNextGSSession( ppSession ) )
		{
			vecIDsToStop.AddToTail( (*ppSession)->GetSteamID() );
		}

		FOR_EACH_VEC( vecIDsToStop, i )
		{
			m_pGC->YieldingStopGameserver( vecIDsToStop[i] );
			m_pGC->UnlockSteamID( vecIDsToStop[i] );
		}

		vecIDsToStop.RemoveAll();

		for( CGCUserSession **ppSession = m_pGC->GetFirstUserSession(); ppSession != NULL; ppSession = m_pGC->GetNextUserSession( ppSession ) )
		{
			vecIDsToStop.AddToTail( (*ppSession)->GetSteamID() );
		}

		FOR_EACH_VEC( vecIDsToStop, i )
		{
			m_pGC->YieldingStopPlaying( vecIDsToStop[i] );
			m_pGC->UnlockSteamID( vecIDsToStop[i] );
		}

		// wait for jobs to finish (except this one!)
		const int kMaxIterations = 100;
		int cIter = 0;
		while ( cIter++ < kMaxIterations && m_pGC->GetJobMgr().CountJobs() > 1 )
		{
			BYieldingWaitOneFrame();
		}

		m_pGC->YieldingGracefulShutdown();
		GGCHost()->ShutdownComplete();

		return false; 
	}

};


class CPreTestSetupJob : public CGCJob
{
public:
	CPreTestSetupJob( CGCBase *pGC ) : CGCJob( pGC ) {}

	virtual bool BYieldingRunGCJob( GCSDK::CNetPacket *pNetPacket )
	{
		CGCMsg<MsgGCEmpty_t> msg( pNetPacket );
		m_pGC->YieldingPreTestSetup();

		return true; 
	}
};

GC_REG_JOB( CGCBase, CPreTestSetupJob, "CPreTestSetupJob", k_EGCMsgPreTestSetup, k_EServerTypeGC );


class CStartPlayingJob : public CGCJob
{
public:
	CStartPlayingJob( CGCBase *pGC ) : CGCJob( pGC ) {}

	virtual bool BYieldingRunGCJob( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CGCMsg<MsgGCStartPlaying_t> msg( pNetPacket );

		// @note Tom Bui/Joe Ludwig: This can happen for PS3 Steam accounts
		if ( !msg.Body().m_steamID.IsValid() )
			return true;

		m_pGC->QueueStartPlaying( msg.Body().m_steamID, msg.Body().m_steamIDGS, msg.Body().m_unServerAddr, msg.Body().m_usServerPort, msg.PubVarData(), msg.CubVarData() );

		return true; 
	}
};

GC_REG_JOB(CGCBase, CStartPlayingJob, "CStartPlayingJob", k_EGCMsgStartPlaying, k_EServerTypeGC);

class CExecuteStartPlayingJob : public CGCJob
{
public:
	CExecuteStartPlayingJob( CGCBase *pGC ) : CGCJob( pGC ) {}

	virtual bool BYieldingRunGCJob( )
	{
		m_pGC->YieldingExecuteNextStartPlaying();
		return true; 
	}
};


class CStopPlayingJob : public CGCJob
{
public:
	CStopPlayingJob( CGCBase *pGC ) : CGCJob( pGC ) {}

	virtual bool BYieldingRunGCJob( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CGCMsg<MsgGCStopSession_t> msg( pNetPacket );

		// @note Tom Bui/Joe Ludwig: This can happen for PS3 Steam accounts
		if ( !msg.Body().m_steamID.IsValid() )
			return true;

		m_pGC->YieldingStopPlaying( msg.Body().m_steamID );

		return true; 
	}
};

GC_REG_JOB(CGCBase, CStopPlayingJob, "CStopPlayingJob", k_EGCMsgStopPlaying, k_EServerTypeGC);

class CStartGameserverJob : public CGCJob
{
public:
	CStartGameserverJob( CGCBase *pGC ) : CGCJob( pGC ) {}

	virtual bool BYieldingRunGCJob( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CGCMsg<MsgGCStartGameserver_t> msg( pNetPacket );
		m_pGC->YieldingStartGameserver( msg.Body().m_steamID, msg.Body().m_unServerAddr, msg.Body().m_usServerPort, msg.PubVarData(), msg.CubVarData() );

		return true; 
	}
};

GC_REG_JOB(CGCBase, CStartGameserverJob, "CStartGameserverJob", k_EGCMsgStartGameserver, k_EServerTypeGC);

class CStopGameserverJob : public CGCJob
{
public:
	CStopGameserverJob( CGCBase *pGC ) : CGCJob( pGC ) {}

	virtual bool BYieldingRunGCJob( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CGCMsg<MsgGCStopSession_t> msg( pNetPacket );
		m_pGC->YieldingStopGameserver( msg.Body().m_steamID );

		return true; 
	}
};

GC_REG_JOB(CGCBase, CStopGameserverJob, "CStopGameserverJob", k_EGCMsgStopGameserver, k_EServerTypeGC);

class CRegWebAPIJob : public CGCJob
{
public:
	CRegWebAPIJob( CGCBase *pGC ) : CGCJob( pGC ) {}

	virtual bool BYieldingRunGCJob( GCSDK::IMsgNetPacket *pNetPacket )
	{
		m_pGC->BSendWebApiRegistration();

		return true; 
	}
};

GC_REG_JOB(CGCBase, CRegWebAPIJob, "CRegWebAPIJob", k_EGCMsgWebAPIRegistrationRequested, k_EServerTypeGC);

class CGetSystemStatsJob : public CGCJob
{
public:
	CGetSystemStatsJob( CGCBase *pGC ) : CGCJob( pGC ) {}

	virtual bool BYieldingRunGCJob( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CGCMsgGetSystemStats> msg( pNetPacket );

		CProtoBufMsg<CGCMsgGetSystemStatsResponse> msgResponse( k_EGCMsgGetSystemStatsResponse );
		msgResponse.Body().set_gc_app_id( m_pGC->GetAppID() );

		// @note Tom Bui: we don't support dynamic stats yet, but once we do, we can use the KV stuff
		m_pGC->SystemStats_Update( msgResponse.Body() );

		//		KVPacker packer;
		//		KeyValuesAD pKVStats( "GCStats" );
		//		CUtlBuffer buffer;
		//		if ( packer.WriteAsBinary( pKVStats, buffer ) )
		//		{			
		//			msgResponse.Body().set_stats_kv( buffer.Base(), buffer.TellPut() );			
		//		}
		return m_pGC->BSendSystemMessage( msgResponse );
	}
};

GC_REG_JOB(CGCBase, CGetSystemStatsJob, "CGetSystemStatsJob", k_EGCMsgGetSystemStats, k_EServerTypeGC);


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CGCBase::CGCBase( )
: 	m_mapSOCache( DefLessFunc( CSteamID ) ),
	m_rbtreeSOCachesBeingLoaded( DefLessFunc( CSteamID ) ),
	m_rbtreeSOCachesWithDirtyVersions( DefLessFunc( CSteamID ) ),
	m_hashUserSessions( k_nUserSessionRunInterval/ k_cMicroSecPerShellFrame ),
	m_hashGSSessions( k_nGSSessionRunInterval/ k_cMicroSecPerShellFrame ),
	m_hashSteamIDLocks( k_nLocksRunInterval / k_cMicroSecPerShellFrame ),
	m_bStartupComplete( false ),
	m_bIsShuttingDown( false ),
	m_bStartProfiling( false ),
	m_bStopProfiling( false ),
	m_bDumpVprofImbalances( false ),
	m_GSSessionsByTypeMap( DefLessFunc( int ) ),
	m_mapGSSessionsByNetAddress( DefLessFunc( uint64 ) ),
	m_nStartPlayingJobCount( 0 )
{
}


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CGCBase::~CGCBase()
{
}


//-----------------------------------------------------------------------------
// Purpose: Remembers the app ID and host
//-----------------------------------------------------------------------------
bool CGCBase::BInit( AppId_t unAppID, const char *pchAppPath, IGameCoordinatorHost *pHost )
{
	VPROF_BUDGET( "CGCBase::BInit", VPROF_BUDGETGROUP_STEAM );

// Make sure we can't deploy debug GCs outside the dev environment
#ifdef _DEBUG
	if ( pHost->GetUniverse() != k_EUniverseDev )
	{
		pHost->EmitMessage( SPEW_GC, SPEW_ERROR, SPEW_ALWAYS, LOG_ALWAYS, 
			CFmtStr( "The GC for App %u is a debug binary. Shutting down.\n", unAppID ) );
		return false;
	}
#endif

	m_unAppID = unAppID;
	m_pHost = pHost;
	m_sPath = pchAppPath;
	SetGCHost( pHost );

	g_pGCBase = this;

	// Make sure the assert dialog doesn't come up and hang the process in production
	//SetAssertDialogDisabled( pHost->GetUniverse() != k_EUniverseDev );
	//SetAssertFailedNotifyFunc( CGCBase::AssertCallbackFunc );

	// init the time very early so CRTime::RTime32TimeCur will return the right thing
	CRTime::UpdateRealTime();

	m_hashUserSessions.Init( k_cGCUserSessionInit, k_cBucketGCUserSession );
	m_hashGSSessions.Init( k_cGCGSSessionInit, k_cBucketGCGSSession );
	m_hashSteamIDLocks.Init( k_cGCLocksInit, k_cBucketGCLocks );

	/*m_OutputFuncPrev = GetSpewOutputFunc();
	SpewOutputFunc( &ConsoleSpewFunc );*/

	if ( !OnInit() )
		return false;

	InitGCSystemMessageTypes();

	DbgVerify( g_theMessageList.BInit( ) );

	/* 
	// @note Tom Bui: we don't need dynamic stats...yet.
	// when we do, we'll need to specify the how the values are aggregated over all the same GCs
	// and how the values should be treated
	KeyValuesAD pKVStats( "GCStats" );
	SystemStats_Update( pKVStats );
	CUtlBuffer buffer;
	KVPacker packer;
	if ( packer.WriteAsBinary( pKVStats, buffer ) )
	{
		CProtoBufMsg< CGCMsgSystemStatsSchema > msg( GCSDK::k_EGCMsgSystemStatsSchema );
		msg.Body().set_gc_app_id( GetAppID() );
		msg.Body().set_schema_kv( buffer.Base(), buffer.TellPut() );
		BSendSystemMessage( msg );
	}
	*/

	return BSendWebApiRegistration();
}


//-----------------------------------------------------------------------------
// Purpose: Report back to the host that startup is complete
//-----------------------------------------------------------------------------
void CGCBase::SetStartupComplete( bool bSuccess )
{
	m_bStartupComplete = true;
	GGCHost()->StartupComplete( bSuccess );
}
 
 
//-----------------------------------------------------------------------------
// Purpose: Starts a job to perform graceful shutdown
//-----------------------------------------------------------------------------
void CGCBase::Shutdown()
{
	VPROF_BUDGET( "CGCBase::Shutdown", VPROF_BUDGETGROUP_STEAM );

	CGCShutdownJob *pJob = new CGCShutdownJob( this );
	pJob->StartJob( NULL );
}


//-----------------------------------------------------------------------------
// Purpose: Cleans up the GC to prepare for shutdown
//-----------------------------------------------------------------------------
void CGCBase::Uninit( )
{
	VPROF_BUDGET( "CGCBase::Uninit", VPROF_BUDGETGROUP_STEAM );

	UninitTempTextBuffers( );
	OnUninit();

	// clean up all of the sessions and caches here so we can be sure it happens before the memory pools go away at static destruction time
	for( CGCUserSession **ppSession = m_hashUserSessions.PvRecordFirst(); ppSession != NULL; ppSession = m_hashUserSessions.PvRecordNext( ppSession ) )
	{
		delete (*ppSession);
	}
	m_hashUserSessions.RemoveAll();
	for( CGCGSSession **ppSession = m_hashGSSessions.PvRecordFirst(); ppSession != NULL; ppSession = m_hashGSSessions.PvRecordNext( ppSession ) )
	{
		delete (*ppSession);
	}
	m_hashGSSessions.RemoveAll();
	FOR_EACH_MAP_FAST( m_mapSOCache, nIndex )
	{
		// Remove from map before deleting, to prevent some debug
		// code from getting tangled up
		CGCSharedObjectCache *pCache = m_mapSOCache[nIndex];
		m_mapSOCache[nIndex] = NULL;
		m_mapSOCache.RemoveAt( nIndex );
		delete pCache;
	}
	m_mapSOCache.RemoveAll();
	m_rbtreeSOCachesBeingLoaded.RemoveAll();
	m_rbtreeSOCachesWithDirtyVersions.RemoveAll();
	m_hashSteamIDLocks.RemoveAll();
	
	GSchemaFull().Uninit();
	//SpewOutputFunc( m_OutputFuncPrev );
	UninitTempTextBuffers( );
}


//-----------------------------------------------------------------------------
// Purpose: Called every frame. Mostly updates times and pulses the job manager
//-----------------------------------------------------------------------------
bool CGCBase::BMainLoopOncePerFrame( uint64 ulLimitMicroseconds )
{
	// if we don't have a GCHost yet, don't do any work per frame
	if( !GGCHost() )
		return false;

#ifndef STEAM
	CRTime::UpdateRealTime();
#endif


#ifdef VPROF_ENABLED
	// Make sure we end the frame at the root node
	if ( !g_VProfCurrentProfile.AtRoot() && m_bDumpVprofImbalances )
	{
		EmitWarning( SPEW_GC, SPEW_ALWAYS, "VProf not at root at end of frame. Stack:\n" );
	}

	for( int i = 0; !g_VProfCurrentProfile.AtRoot() && i < 100; i++ )
	{
		if ( m_bDumpVprofImbalances )
		{
			EmitWarning( SPEW_GC, SPEW_ALWAYS, "  %s\n", g_VProfCurrentProfile.GetCurrentNode()->GetName() );
		}
		g_VProfCurrentProfile.ExitScope();
	}

	g_VProfCurrentProfile.MarkFrame();

	if ( m_bStopProfiling || m_bStartProfiling )
	{
		while ( g_VProfCurrentProfile.IsEnabled() )
		{
			g_VProfCurrentProfile.Stop();
		}
		m_bStopProfiling = false;

		if ( m_bStartProfiling )
		{
			g_VProfCurrentProfile.Reset();
			g_VProfCurrentProfile.Start();
			m_bStartProfiling = false;
		}
	}
#endif

	VPROF_BUDGET( "Main Loop", VPROF_BUDGETGROUP_STEAM );

	CLimitTimer limitTimer;
	limitTimer.SetLimit( ulLimitMicroseconds );
	CJobTime::UpdateJobTime( k_cMicroSecPerShellFrame );

	bool bWorkRemaining = m_JobMgr.BFrameFuncRunSleepingJobs( limitTimer );

	{
		VPROF_BUDGET( "Run Sessions", VPROF_BUDGETGROUP_STEAM );

		m_AccountDetailsManager.MarkFrame();
		m_hashUserSessions.StartFrameSchedule( true );
		m_hashGSSessions.StartFrameSchedule( true );
		m_hashSteamIDLocks.StartFrameSchedule( true );
		bool bUsersFinished = false, bGSFinished = false;
		while( !limitTimer.BLimitReached() && ( !bUsersFinished || !bGSFinished ) )
		{
			if( !bUsersFinished )
			{
				CGCUserSession **ppSession = m_hashUserSessions.PvRecordRun();
				if ( ppSession && *ppSession )
				{
					(*ppSession)->Run();
				}	
				else
				{
					bUsersFinished = true;
				}
			}

			if( !bGSFinished )
			{
				CGCGSSession **ppSession = m_hashGSSessions.PvRecordRun();
				if ( ppSession && *ppSession )
				{
					(*ppSession)->Run();
				}	
				else
				{
					bGSFinished = true;
				}
			}
		}
	}

	bWorkRemaining |= GSDOCache().BFrameFuncRunSQLQueriesOnce( limitTimer );

	{
		VPROF_BUDGET( "UpdateSOCacheVersions", VPROF_BUDGETGROUP_STEAM );
		UpdateSOCacheVersions();
	}

	if( m_llStartPlaying.Count() > 0 )
	{
		VPROF_BUDGET( "StartStartPlayingJobs", VPROF_BUDGETGROUP_STEAM );

		int nJobsNeeded = min( m_llStartPlaying.Count(), cv_concurrent_start_playing_limit.GetInt() - m_nStartPlayingJobCount );
		while( nJobsNeeded > 0 )
		{
			nJobsNeeded--;
			m_nStartPlayingJobCount++;

			CExecuteStartPlayingJob *pJob = new CExecuteStartPlayingJob( this );
			pJob->StartJob( NULL );
		}
	}
	bool bSubRet = OnMainLoopOncePerFrame( limitTimer );
	return bWorkRemaining || bSubRet;
}


bool CGCBase::BMainLoopUntilFrameCompletion( uint64 ulLimitMicroseconds )
{
	VPROF_BUDGET( "Main Loop", VPROF_BUDGETGROUP_STEAM );

	CLimitTimer limitTimer;
	limitTimer.SetLimit( ulLimitMicroseconds );
	bool bRet = m_JobMgr.BFrameFuncRunYieldingJobs( limitTimer );

	bRet |= GSDOCache().BFrameFuncRunJobsUntilCompleted( limitTimer );
	bRet |= GSDOCache().BFrameFuncRunMemcachedQueriesUntilCompleted( limitTimer );
	bRet |= m_AccountDetailsManager.BExpireAccountDetails( limitTimer );

	bool bSubRet = OnMainLoopUntilFrameCompletion( limitTimer );

	{
		VPROF_BUDGET( "Expire locks", VPROF_BUDGETGROUP_STEAM );

		for ( CLock *pLock = m_hashSteamIDLocks.PvRecordRun(); NULL != pLock; pLock = m_hashSteamIDLocks.PvRecordRun() )
		{
			if ( !pLock->BIsLocked() && pLock->GetMicroSecondsSinceLock() > k_cMicroSecLockLifetime )
			{
				m_hashSteamIDLocks.Remove( pLock );
			}

			if ( limitTimer.BLimitReached() )
				return true;
		}
	}

	return bRet || bSubRet;
}


//-----------------------------------------------------------------------------
// Purpose: Queues up a start playing request that we should process when we
//			get a chance.
//-----------------------------------------------------------------------------
void CGCBase::QueueStartPlaying( const CSteamID & steamID, const CSteamID & gsSteamID, uint32 unServerAddr, uint16 usServerPort, const uint8 *pubVarData, uint32 cubVarData )
{
	MEM_ALLOC_CREDIT_( "QueueStartPlaying" );

	int nWork = m_llStartPlaying.AddToTail();
	StartPlayingWork_t & work = m_llStartPlaying[ nWork ];
	work.m_steamID = steamID;
	work.m_gsSteamID = gsSteamID;
	work.m_unServerAddr = unServerAddr;
	work.m_usServerPort = usServerPort;

	if( cubVarData )
	{
		work.m_pVarData = new CUtlBuffer;
		work.m_pVarData->Put( pubVarData, cubVarData );
	}
	else
	{
		work.m_pVarData = NULL;
	}
}


//-----------------------------------------------------------------------------
// Purpose: returns true if the GC is in the middle of logon surge.
//-----------------------------------------------------------------------------
bool CGCBase::BIsInLogonSurge() const
{
	return m_llStartPlaying.Count() >= cv_logon_surge_start_playing_limit.GetInt();
}


//-----------------------------------------------------------------------------
// Purpose: Queues up a start playing request that we should process when we
//			get a chance.
//-----------------------------------------------------------------------------
void CGCBase::YieldingExecuteNextStartPlaying()
{
	// maybe we have nothing to do!
	if( m_llStartPlaying.Count() > 0 )
	{
		int nWork = m_llStartPlaying.Head();
		StartPlayingWork_t work = m_llStartPlaying[ nWork ];
		m_llStartPlaying.Remove( nWork );

		YieldingStartPlaying( work.m_steamID, work.m_gsSteamID, work.m_unServerAddr, work.m_usServerPort, work.m_pVarData );
		delete work.m_pVarData;
	}
	m_nStartPlayingJobCount--;
}


//-----------------------------------------------------------------------------
// Purpose: Does the real work when a player starts playing (inside a job)
//-----------------------------------------------------------------------------
void CGCBase::YieldingStartPlaying( const CSteamID & steamID, const CSteamID & gsSteamID, uint32 unServerAddr, uint16 usServerPort, CUtlBuffer *pVarData )
{
	if ( m_bIsShuttingDown )
		return;

	if( !BYieldingLockSteamID( steamID ) )
	{
		EmitError( SPEW_GC, "Failed to lock steamID %s in YieldingStartPlaying\n", steamID.Render() );
		return;
	}

	// if var data came with this StartPlaying message, parse it into a KV and stick it on the session
	KeyValues *pkvDetails = NULL;
	if( pVarData )
	{
		MEM_ALLOC_CREDIT_("StartPlaying - SessionDetails" );
		pkvDetails = new KeyValues( "SessionDetails" );
		KVPacker packer;
		if( !packer.ReadAsBinary( pkvDetails, *pVarData ) )
		{
			EmitError( SPEW_GC, "Unable to parse session details for %s\n", steamID.Render() );
			pkvDetails->deleteThis();
			pkvDetails = NULL;
		}
	}

	CGCUserSession *pSession = FindUserSession( steamID );
	if( !pSession )
	{
		CGCSharedObjectCache *pSOCache = YieldingGetLockedSOCache( steamID );
		if ( !pSOCache )
		{
			EmitError( SPEW_GC, "Failed to get cache for user %s\n", steamID.Render() );
			return;
		}

		pSession = CreateUserSession( steamID, pSOCache );
		if ( !pSession )
		{
			EmitError( SPEW_GC, "Failed to create user session for %s\n", steamID.Render() );
			return;
		}

		RemoveCacheFromLRU( pSOCache );

		CGCUserSession **ppSession = m_hashUserSessions.PvRecordInsert( steamID.ConvertToUint64() );
		*ppSession = pSession;
		YieldingSessionStartPlaying( pSession );
	}
	else if ( pSession->BIsShuttingDown() )
	{
		pkvDetails->deleteThis();
		pkvDetails = NULL;
		return;
	}

	if( pkvDetails )
	{
		pSession->m_unIPPublic = pkvDetails->GetInt( "ip", 0 );
		pSession->m_osType = static_cast<EOSType>( pkvDetails->GetInt( "osType", k_eOSUnknown ) );
		pSession->m_bIsTestSession = pkvDetails->GetInt( "isTestSession", 0 ) != 0;
		pkvDetails->deleteThis();
	}

	// Make sure the server exists and then try to join it
	YieldingFindOrCreateGSSession( gsSteamID, unServerAddr, usServerPort, NULL, 0 );
	pSession->BSetServer( gsSteamID );
}


//-----------------------------------------------------------------------------
// Purpose: Called when a player stops playing our game
//-----------------------------------------------------------------------------
void CGCBase::YieldingStopPlaying( const CSteamID & steamID )
{
	if ( !BLockSteamIDImmediate( steamID ) )
	{
		CGCUserSession *pSession = FindUserSession( steamID );
		if ( !pSession )
		{
			return;
		}

		pSession->SetIsShuttingDown( true );
		if( !BYieldingLockSteamID( steamID ) )
		{
			EmitError( SPEW_GC, "Unable to lock steamID %s in YieldingStopPlaying\n", steamID.Render() );
			return;
		}
	}

	CGCUserSession *pSession = FindUserSession( steamID );
	if( pSession )
	{
		pSession->BLeaveServer();
		YieldingSessionStopPlaying( pSession );
		if( pSession->GetSOCache() )
		{
			AddCacheToLRU( pSession->GetSOCache() );
		}
		m_hashUserSessions.Remove( steamID.ConvertToUint64() );
		delete pSession;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Called when a gameserver stops running for our game
//-----------------------------------------------------------------------------
void CGCBase::YieldingStartGameserver( const CSteamID & steamID, uint32 unServerAddr, uint16 usServerPort, const uint8 *pubVarData, uint32 cubVarData )
{
	if ( m_bIsShuttingDown )
		return;
		
	if( !BYieldingLockSteamID( steamID ) )
	{
		EmitError( SPEW_GC, "Failed to lock steamID %s in YieldingStartGameserver\n", steamID.Render() );
		return;
	}

	YieldingFindOrCreateGSSession( steamID, unServerAddr, usServerPort, pubVarData, cubVarData );
}


//-----------------------------------------------------------------------------
// Purpose: Called when a gameserver stops running for our game
//-----------------------------------------------------------------------------
void CGCBase::YieldingStopGameserver( const CSteamID & steamID )
{
	if ( !BLockSteamIDImmediate( steamID ) )
	{
		CGCGSSession *pSession = FindGSSession( steamID );
		if ( !pSession )
		{
			return;
		}

		pSession->SetIsShuttingDown( true );
		if( !BYieldingLockSteamID( steamID ) )
		{
			EmitError( SPEW_GC, "Unable to lock steamID %s in YieldingStopGameserver\n", steamID.Render() );
			return;
		}
	}
	
	CGCGSSession *pSession = FindGSSession( steamID );
	if( pSession )
	{
		pSession->RemoveAllUsers();
		YieldingSessionStopServer( pSession );
		if( pSession->GetSOCache() )
		{
			AddCacheToLRU( pSession->GetSOCache() );
		}
		m_hashGSSessions.Remove( steamID.ConvertToUint64() );

		CGCGSSessionServerTypeMap_t::IndexType_t oldTypeIndex = m_GSSessionsByTypeMap.Find( pSession->m_serverType );
		if (oldTypeIndex != m_GSSessionsByTypeMap.InvalidIndex())
		{
			m_GSSessionsByTypeMap.Element(oldTypeIndex).Remove( pSession );
		}

		delete pSession;
	}
}

IMsgNetPacket *CreateIMsgNetPacket( const CSteamID & senderID, uint32 unMsgType, void *pubData, uint32 cubData )
{
	IMsgNetPacket *pMsgNetPacket = NULL;
	if( 0 != ( unMsgType & k_EMsgProtoBufFlag ) )
	{
		// Determine the size of the packet. sizeof(GCMsgHdr_t) was not sent as part of the data
		uint8 *pFullPacket = (uint8 *)g_MemPoolMsg.Alloc( cubData );

		// copy the bits for the message over to the full size buffer
		Q_memcpy( pFullPacket, pubData, cubData );

		// make a new packet for the message so we can dispatch it
		// The CNetPacket takes ownership of the buffer allocated above
		CNetPacket *pGCPacket = CNetPacketPool::AllocNetPacket();
		pGCPacket->Init( pFullPacket, cubData, pFullPacket );

		pMsgNetPacket = new CProtoBufNetPacket( pGCPacket, senderID, unMsgType & 0x7FFFFFFF );

		// release the packet
		pGCPacket->Release();
	}
	else
	{
		// Determine the size of the packet. sizeof(GCMsgHdr_t) was not sent as part of the data
		uint32 unFullSize = cubData + sizeof( GCMsgHdr_t );
		uint8 *pFullPacket = (uint8 *)g_MemPoolMsg.Alloc( unFullSize );

		// get the header so we can fix it up
		GCMsgHdrEx_t *pHdr = (GCMsgHdrEx_t *)pFullPacket;
		pHdr->m_eMsg = unMsgType;
		pHdr->m_ulSteamID = senderID.ConvertToUint64();

		// copy the bits for the message over to the full size buffer
		Q_memcpy( pFullPacket+sizeof(GCMsgHdr_t), pubData, cubData );

		// make a new packet for the message so we can dispatch it
		// The CNetPacket takes ownership of the buffer allocated above
		CNetPacket *pGCPacket = CNetPacketPool::AllocNetPacket();
		pGCPacket->Init( pFullPacket, unFullSize, pFullPacket );
		pMsgNetPacket = new CStructNetPacket( pGCPacket );

		// release the packet
		pGCPacket->Release();
	}
	return pMsgNetPacket;
}


//-----------------------------------------------------------------------------
// Purpose: Processes an incoming message from the client by turning it into a 
//			CGCMsg and sending it on to a job.
//-----------------------------------------------------------------------------
void CGCBase::MessageFromClient( const CSteamID & senderID, uint32 unMsgType, void *pubData, uint32 cubData )
{
	VPROF_BUDGET( "CGCBase::MessageFromClient", VPROF_BUDGETGROUP_STEAM );
 
	// if we don't have a GCHost yet, we won't be able to do much with this message
	if( !GGCHost() )
		return;

	if ( OnMessageFromClient( senderID, unMsgType, pubData, cubData ) )
		return;

	IMsgNetPacket *pMsgNetPacket = CreateIMsgNetPacket( senderID, unMsgType, pubData, cubData );

	// dispatch the packet (some messages require special consideration) 
	switch( unMsgType )
	{
		case k_EGCMsgWGRequest:
			m_wgJobMgr.BHandleMsg( pMsgNetPacket );
			g_theMessageList.TallySendmessage( pMsgNetPacket->GetEMsg(), cubData );
			break;

		case k_EGCMsgReceiveInterAppMessage:
		{
			CGCMsg< MsgGCInterAppMessage_t > msg( pMsgNetPacket->GetCNetPacket() );

			// Make a second packet for the message so we can dispatch it as its actual type
			// this won't actually copy the data unless a job refs it (which all jobs do)

			CNetPacket *pGCInterPacket = CNetPacketPool::AllocNetPacket();
			pGCInterPacket->Init( msg.PubVarData(), msg.CubVarData() );
			CIMsgNetPacketAutoRelease pMsgInterNetPacket( pGCInterPacket );

			// Prevent appId spoofing
			IMsgNetPacket *pNetPacketInside = pMsgInterNetPacket.Get();
			pNetPacketInside->SetSourceAppID( msg.Body().m_unAppID );

			// route it to its handling job
			JobMsgInfo_t jobInfo( pNetPacketInside->GetEMsg(), pNetPacketInside->GetSourceJobID(), pNetPacketInside->GetTargetJobID(), k_EServerTypeGC );
			GetJobMgr().BRouteMsgToJob( this, pMsgInterNetPacket.Get(), jobInfo );

			// keep track of how much we've sent/received this message
			g_theMessageList.TallySendmessage( pNetPacketInside->GetEMsg(), msg.CubVarData() );

			// release the packet
			pGCInterPacket->Release();
		}
			break;

		default:
			GetJobMgr().BRouteMsgToJob( this, pMsgNetPacket, JobMsgInfo_t( pMsgNetPacket->GetEMsg(), pMsgNetPacket->GetSourceJobID(), pMsgNetPacket->GetTargetJobID(), k_EServerTypeGC ) );
			g_theMessageList.TallySendmessage( pMsgNetPacket->GetEMsg(), cubData );
			break;
	}

	// release the packet
	pMsgNetPacket->Release();
}


//-----------------------------------------------------------------------------
// Purpose: Sends a message to the given SteamID
//-----------------------------------------------------------------------------
bool CGCBase::BSendGCMsgToClient( const CSteamID & steamIDTarget, const CGCMsgBase& msg )
{
	g_theMessageList.TallySendmessage( msg.Hdr().m_eMsg, msg.CubPkt() - sizeof(GCMsgHdr_t) );
	VPROF_BUDGET( "GCHost", VPROF_BUDGETGROUP_STEAM );
	{
		VPROF_BUDGET( "GCHost - SendMessageToClient", VPROF_BUDGETGROUP_STEAM );
		return m_pHost->BSendMessageToClient( m_unAppID, steamIDTarget, msg.Hdr().m_eMsg, msg.PubPkt() + sizeof(GCMsgHdr_t), msg.CubPkt() - sizeof(GCMsgHdr_t) );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Used to send protobuf system messages into the GC
//-----------------------------------------------------------------------------
class CProtoBufGCHostSendHandler : public IProtoBufMsg::IProtoBufSendHandler
{
public:
	CProtoBufGCHostSendHandler( IGameCoordinatorHost *pGCHost, AppId_t unAppID, const CSteamID & steamIDTarget ) 
		: m_unAppID( unAppID ), m_steamIDTarget( steamIDTarget ), m_pHost( pGCHost ) {}
	virtual bool BAsyncSend( MsgType_t eMsg, const uint8 *pubMsgBytes, uint32 cubSize ) 
	{	
		g_theMessageList.TallySendmessage( eMsg & ~k_EMsgProtoBufFlag, cubSize );
		VPROF_BUDGET( "GCHost", VPROF_BUDGETGROUP_STEAM );
		{
			VPROF_BUDGET( "GCHost - SendMessageToClient (ProtoBuf)", VPROF_BUDGETGROUP_STEAM );
			return m_pHost->BSendMessageToClient( m_unAppID, m_steamIDTarget, eMsg | k_EMsgProtoBufFlag, pubMsgBytes, cubSize );
		}
	}

private:
	AppId_t m_unAppID;
	CSteamID m_steamIDTarget;
	IGameCoordinatorHost *m_pHost;
};


//-----------------------------------------------------------------------------
// Purpose: Sends a message to the given SteamID
//-----------------------------------------------------------------------------
bool CGCBase::BSendGCMsgToClient( const CSteamID & steamIDTarget, const IProtoBufMsg& msg )
{
	CProtoBufGCHostSendHandler sender( m_pHost, m_unAppID, steamIDTarget );
	return msg.BAsyncSend( sender );
}


//-----------------------------------------------------------------------------
// Purpose: Sends a system message to the GC Host
//-----------------------------------------------------------------------------
bool CGCBase::BSendSystemMessage( const CGCMsgBase& msg )
{
	return BSendGCMsgToClient( CSteamID(), msg );
}


//-----------------------------------------------------------------------------
// Purpose: Sends a system message to the GC Host
//-----------------------------------------------------------------------------
bool CGCBase::BSendSystemMessage( const IProtoBufMsg & msg )
{
	return BSendGCMsgToClient( CSteamID(), msg );
}


//-----------------------------------------------------------------------------
// Purpose: Wraps this message up in a system message and sends it
//-----------------------------------------------------------------------------
bool CGCBase::BSendGCInterMessage( AppId_t unAppID, const IProtoBufMsg &msg )
{
	class CSendHandler : public IProtoBufMsg::IProtoBufSendHandler
	{
	public:
		CSendHandler( CGCBase *pGCBase, AppId_t unAppID ) : m_pGCBase( pGCBase ), m_unAppID( unAppID ) {}
		virtual bool BAsyncSend( MsgType_t eMsg, const uint8 *pubMsgBytes, uint32 cubSize ) 
		{
			CGCMsg< MsgGCInterAppMessage_t > msgWrapper( k_EGCMsgSendInterAppMessage );
			msgWrapper.Body().m_unAppID = m_unAppID;
			msgWrapper.AddVariableLenData( pubMsgBytes, cubSize );
			return m_pGCBase->BSendSystemMessage( msgWrapper );
		}
	private:
		CGCBase *m_pGCBase;
		AppId_t m_unAppID;
	};

	CSendHandler sender( this, unAppID );
	return msg.BAsyncSend( sender );
}


//-----------------------------------------------------------------------------
// Purpose: send msgOut to the place that msgIn came from
//-----------------------------------------------------------------------------
bool CGCBase::BReplyToMessage( CGCMsgBase &msgOut, const CGCMsgBase &msgIn )
{
	// Don't reply if the source is not expecting it
	if ( !msgIn.BIsExpectingReply() )
		return true;

	msgOut.Hdr().m_JobIDTarget = msgIn.Hdr().m_JobIDSource;
	return BSendGCMsgToClient( msgIn.Hdr().m_ulSteamID, msgOut );
}


//-----------------------------------------------------------------------------
// Purpose: send msgOut to the place that msgIn came from
//-----------------------------------------------------------------------------
bool CGCBase::BReplyToMessage( IProtoBufMsg &msgOut, const IProtoBufMsg &msgIn )
{
	// Don't reply if the source is not expecting it
	if ( !msgIn.GetJobIDSource() )
		return true;

	msgOut.SetJobIDTarget( msgIn.GetJobIDSource() );
	return BSendGCMsgToClient( msgIn.GetClientSteamID(), msgOut );
}


//-----------------------------------------------------------------------------
// Purpose: Creates a new session for the steam ID
//-----------------------------------------------------------------------------
CGCUserSession *CGCBase::CreateUserSession( const CSteamID & steamID, CGCSharedObjectCache *pSOCache ) const
{
	return new CGCUserSession( steamID, pSOCache );
}


//-----------------------------------------------------------------------------
// Purpose: Creates a new session for the steam ID
//-----------------------------------------------------------------------------
CGCGSSession *CGCBase::CreateGSSession( const CSteamID & steamID, CGCSharedObjectCache *pSOCache, uint32 unServerAddr, uint16 usServerPort ) const
{
	return new CGCGSSession( steamID, pSOCache, unServerAddr, usServerPort );
}


//-----------------------------------------------------------------------------
// Purpose: Locks the session for this steam ID and returns it.  Returns NULL
//			if the lock could not be granted or if the session could not be
//			found.
//-----------------------------------------------------------------------------
CGCUserSession *CGCBase::YieldingGetLockedUserSession( const CSteamID & steamID )
{
	if( !steamID.BIndividualAccount() )
		return NULL;

	if( !BYieldingLockSteamID( steamID ) )
		return NULL;

	CGCUserSession *pSession = FindUserSession( steamID );
	if( !pSession )
	{
		//EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Unable to find session %s to lock it. Attempting to fetch it from the AM\n", steamID.Render() );
		pSession = (CGCUserSession *)YieldingRequestSession( steamID );
		if( !pSession )
		{
			UnlockSteamID( steamID );
		}
	}

	return pSession;
}


//-----------------------------------------------------------------------------
// Purpose: Returns the session for this steamID or NULL if that session could
//			not be found.
//-----------------------------------------------------------------------------
CGCUserSession *CGCBase::FindUserSession( const CSteamID & steamID ) const
{
	// we should only call this on individual ids
	Assert( steamID.BIndividualAccount() );
	CGCUserSession **ppSession = m_hashUserSessions.PvRecordFind( steamID.ConvertToUint64() );
	if( ppSession )
	{
		(*ppSession)->MarkAccess();
		return *ppSession;
	}
	else
	{
		return NULL;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Returns true if the session associated with the steam id is online, false otherwise
//-----------------------------------------------------------------------------
bool CGCBase::BYieldingIsOnline( const CSteamID & steamID )
{
	CGCMsg< MsgGCValidateSession_t > msg( k_EGCMsgValidateSession );
	msg.Body().m_ulSteamID = steamID.ConvertToUint64();
	msg.ExpectingReply( GJobCur().GetJobID() );
	if( !BSendSystemMessage( msg ) )
		return false;

	CGCMsg< MsgGCValidateSessionResponse_t > msgReply;
	if( !GJobCur().BYieldingWaitForMsg( &msgReply, k_EGCMsgValidateSessionResponse ) )
	{
		EmitWarning( SPEW_GC, LOG_ALWAYS, "Didn't get reply from AM for %s in YieldingRequestSession\n", steamID.Render() );
		return false;
	}

	return msgReply.Body().m_bOnline;
}


//-----------------------------------------------------------------------------
// Purpose: Looks up a session from the AM for the provided steam ID.
//-----------------------------------------------------------------------------
CGCSession *CGCBase::YieldingRequestSession( const CSteamID & steamID )
{
	AssertRunningJob();
	if( !steamID.BIndividualAccount() && !steamID.BGameServerAccount() )
		return NULL;
	Assert( IsSteamIDUnlockedOrLockedByCurJob( steamID ) );

	CGCMsg< MsgGCValidateSession_t > msg( k_EGCMsgValidateSession );
	msg.Body().m_ulSteamID = steamID.ConvertToUint64();
	msg.ExpectingReply( GJobCur().GetJobID() );
	if( !BSendSystemMessage( msg ) )
		return NULL;

	CGCMsg< MsgGCValidateSessionResponse_t > msgReply;
	if( !GJobCur().BYieldingWaitForMsg( &msgReply, k_EGCMsgValidateSessionResponse ) )
	{
		EmitWarning( SPEW_GC, LOG_ALWAYS, "Didn't get reply from AM for %s in YieldingRequestSession\n", steamID.Render() );
		return NULL;
	}

	if( steamID.BIndividualAccount() )
	{
		if( msgReply.Body().m_bOnline )
		{
			CUtlBuffer bufVarData;
			if( msgReply.CubVarData() )
			{
				bufVarData.Put( msgReply.PubVarData(), msgReply.CubVarData() );
			}
			YieldingStartPlaying( steamID, msgReply.Body().m_ulSteamIDGS, msgReply.Body().m_unServerAddr, msgReply.Body().m_usServerPort, msgReply.CubVarData() ? &bufVarData : NULL );
			return FindUserSession( steamID );
		}
		else
		{
			//EmitWarning( SPEW_GC, LOG_ALWAYS, "Reply from AM is logging off %s in YieldingRequestSession\n", steamID.Render() );
			YieldingStopPlaying( steamID );
			return NULL;
		}
	}
	else 
	{
		if( msgReply.Body().m_bOnline )
		{
			YieldingStartGameserver( steamID, msgReply.Body().m_unServerAddr, msgReply.Body().m_usServerPort, msgReply.PubVarData(), msgReply.CubVarData() );
			return FindGSSession( steamID );
		}
		else
		{
			//EmitWarning( SPEW_GC, LOG_ALWAYS, "Reply from AM is stopping %s in YieldingRequestSession\n", steamID.Render() );
			YieldingStopGameserver( steamID );
			return NULL;
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Send outgoing HTTP request to some other server. Probably a WebAPI
//			request to steam itself, but it could be a request on a more
//			remote server.
//-----------------------------------------------------------------------------
bool CGCBase::BYieldingSendHTTPRequest( CHTTPRequest *pRequest, CHTTPResponse *pResponse )
{
	Assert( pRequest && pResponse );
	if ( !pRequest || !pResponse )
		return false;

	CProtoBufMsg<CMsgHttpRequest> msgRequest( k_EGCMsgSendHTTPRequest );
	pRequest->SerializeIntoProtoBuf( msgRequest.Body() );
	msgRequest.ExpectingReply( GJobCur().GetJobID() );

	
	if( !BSendSystemMessage( msgRequest ) )
	{
		EmitError( SPEW_GC, "Failed to send HTTP system message for %s\n", pRequest->GetURL() );
		return false;
	}

	CProtoBufMsg<CMsgHttpResponse> msgResponse;
	if( !GJobCur().BYieldingWaitForMsg( &msgResponse, k_EGCMsgSendHTTPRequestResponse ) )
	{
		EmitError( SPEW_GC, "No response to HTTP system message for %s\n", pRequest->GetURL() );
		return false;
	}

	if ( !msgResponse.Body().has_status_code() )
	{
		EmitError( SPEW_GC, "No status code on HTTP response for %s\n", pRequest->GetURL() );
		return false;
	}

	pResponse->DeserializeFromProtoBuf( msgResponse.Body() );
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Send an outgoing HTTP request and parse the result into KeyValues.
//-----------------------------------------------------------------------------
bool CGCBase::BYieldingSendHTTPRequest( CHTTPRequest *pRequest, KeyValues *pKVResponse )
{
	CHTTPResponse apiResponse;
	if ( !BYieldingSendHTTPRequest( pRequest, &apiResponse ) )
		return false;

	if ( k_EHTTPStatusCode200OK != apiResponse.GetStatusCode() )
	{
		EmitError( SPEW_GC, "Web call to %s got failure code %d\n", pRequest->GetURL(), apiResponse.GetStatusCode() );
		return false;
	}

	pKVResponse->UsesEscapeSequences( true );
	if( !pKVResponse->LoadFromBuffer( "webResponse", *apiResponse.GetBodyBuffer() ) )
	{
		EmitError( SPEW_GC, "Web call to %s count not parse response\n", pRequest->GetURL() );
		return false;
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Locks the session for this steam ID and returns it.  Returns NULL
//			if the lock could not be granted or if the session could not be
//			found.
//-----------------------------------------------------------------------------
CGCGSSession *CGCBase::YieldingGetLockedGSSession( const CSteamID & steamID )
{
	if( !steamID.BGameServerAccount() )
		return NULL;

	if( !BYieldingLockSteamID( steamID ) )
		return NULL;

	CGCGSSession *pSession = FindGSSession( steamID );
	if( !pSession )
	{
		pSession = (CGCGSSession *)YieldingRequestSession( steamID );
		if( !pSession )
		{
			UnlockSteamID( steamID );
		}
	}

	return pSession;
}


//-----------------------------------------------------------------------------
// Purpose: Returns the session for this steamID or NULL if that session could
//			not be found.
//-----------------------------------------------------------------------------
CGCGSSession *CGCBase::YieldingFindOrCreateGSSession( const CSteamID & steamID, uint32 unServerAddr, uint16 usServerPort, const uint8 *pubVarData, uint32 cubVarData )
{
	// If it's not a game server ID, then we shouldn't make a session for it.
	if( !steamID.BGameServerAccount() )
		return NULL;

	MEM_ALLOC_CREDIT_( "YieldingFindOrCreateGSSession" );

	// if var data came with this StartPlaying message, parse it into a KV and stick it on the session
	KeyValues *pkvDetails = NULL;
	if( pubVarData && cubVarData )
	{
		CUtlBuffer bufDetails;
		bufDetails.Put( pubVarData, cubVarData );
		pkvDetails = new KeyValues( "SessionDetails" );
		KVPacker packer;
		if( !packer.ReadAsBinary( pkvDetails, bufDetails ) )
		{
			EmitError( SPEW_GC, "Unable to parse session details for %s\n", steamID.Render() );
			pkvDetails->deleteThis();
			pkvDetails = NULL;
		}
	}

	CGCGSSession *pSession = FindGSSession( steamID );
	if( !pSession )
	{
		CGCSharedObjectCache *pSOCache = YieldingFindOrLoadSOCache( steamID );
		pSession = CreateGSSession( steamID, pSOCache, unServerAddr, usServerPort );
		Assert( pSession );
		if ( !pSession )
		{
			AssertMsg1( false, "Failed creating GC GS session for %llu", steamID.ConvertToUint64() );
			if ( pkvDetails )
			{
				pkvDetails->deleteThis();
			}
			return NULL;
		}
		RemoveCacheFromLRU( pSOCache );

		CGCGSSession **ppSession = m_hashGSSessions.PvRecordInsert( steamID.ConvertToUint64() );
		*ppSession = pSession;

		CGCGSSessionServerTypeMap_t::IndexType_t newTypeIndex = m_GSSessionsByTypeMap.Find( pSession->m_serverType );
		if (newTypeIndex == m_GSSessionsByTypeMap.InvalidIndex())
		{
			newTypeIndex = m_GSSessionsByTypeMap.Insert( pSession->m_serverType );
		}
		m_GSSessionsByTypeMap.Element(newTypeIndex).Insert( pSession );

		YieldingSessionStartServer( pSession );
	}
	else
	{
		pSession->SetIPAndPort( unServerAddr, usServerPort );
	}

	if( pkvDetails )
	{
		pSession->m_unIPPublic = pkvDetails->GetInt( "ip", 0 );
		pSession->m_osType = static_cast<EOSType>( pkvDetails->GetInt( "osType", k_eOSUnknown ) );
		pSession->m_bIsTestSession = pkvDetails->GetInt( "isTestSession", 0 ) != 0;
		pkvDetails->deleteThis();
	}

	return pSession;
}


//-----------------------------------------------------------------------------
// Purpose: Returns the session for this steamID or NULL if that session could
//			not be found.
//-----------------------------------------------------------------------------
CGCGSSession *CGCBase::FindGSSession( const CSteamID & steamID ) const
{
	// we should only call this on server ids
	Assert( steamID.BGameServerAccount() );
	CGCGSSession **ppSession = m_hashGSSessions.PvRecordFind( steamID.ConvertToUint64() );
	if( ppSession )
	{
		(*ppSession)->MarkAccess();
		return *ppSession;
	}
	else
	{
		return NULL;
	}
}



//-----------------------------------------------------------------------------
// Purpose: Wakes up the job waiting for this SQL result
//-----------------------------------------------------------------------------
void CGCBase::SQLResults( GID_t gidContextID )
{
	VPROF_BUDGET( "CGCBase::SQLResults", VPROF_BUDGETGROUP_STEAM );
	m_JobMgr.BResumeSQLJob( gidContextID );
}


//-----------------------------------------------------------------------------
// Purpose: Finds the cache in the map for a new session
//-----------------------------------------------------------------------------
CGCSharedObjectCache *CGCBase::FindSOCache( const CSteamID & steamID )
{
	CUtlMap< CSteamID, CGCSharedObjectCache *, int >::IndexType_t nCache = m_mapSOCache.Find( steamID );
	if( m_mapSOCache.IsValidIndex( nCache ) )
		return m_mapSOCache[nCache];
	else
		return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CGCBase::BYieldingLoadSOCache( CGCSharedObjectCache *pSOCache )
{
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CGCBase::YieldingSOCacheLoaded( CGCSharedObjectCache *pSOCache )
{
	// remove it, so we don't stomp the copy in memcached
	m_rbtreeSOCachesWithDirtyVersions.Remove( pSOCache->GetOwner() );

	// stomp the version with the one we set in memcached previously if possible, otherwise, re-add it to the set
	if ( !BYieldingRetrieveCacheVersion( pSOCache ) )
	{
		m_rbtreeSOCachesWithDirtyVersions.InsertIfNotFound( pSOCache->GetOwner() );
	}	
}


//-----------------------------------------------------------------------------
// Purpose: Removes the cache for this steamID
//-----------------------------------------------------------------------------
void CGCBase::RemoveSOCache( const CSteamID & steamID )
{	
	CUtlMap< CSteamID, CGCSharedObjectCache *, int >::IndexType_t nCache = m_mapSOCache.Find( steamID );
	if( m_mapSOCache.IsValidIndex( nCache ) )
	{
		CGCSharedObjectCache *pSOCache = m_mapSOCache[nCache];
		pSOCache->RemoveAllSubscribers();

		if( pSOCache->BIsDatabaseDirty() )
		{
			EmitError( SPEW_GC, "Attempting to remove SO Cache %s while it was dirty. Adding to Writeback instead\n", steamID.Render() );
			pSOCache->DumpDirtyObjects();
			AddCacheToWritebackQueue( pSOCache );

			// adding the cache to the LRU list too, just so it will go away once writeback does its thing
			if( !m_listCachesToUnload.IsValidIndex( pSOCache->GetLRUHandle() ) )
			{
				AddCacheToLRU( pSOCache );
			}
		}
		else
		{
			RemoveCacheFromLRU(pSOCache);

			delete pSOCache;
			m_mapSOCache.RemoveAt( nCache );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Finds the cache in the map for a new session and locks it
//-----------------------------------------------------------------------------
bool CGCBase::UnloadUnusedCaches( uint32 unMaxCacheCount, CLimitTimer *pLimitTimer )
{
	VPROF_BUDGET( "UnloadUnusedCaches", VPROF_BUDGETGROUP_STEAM );

	uint32 unCachesUnloaded = 0;
	for( uint32 unCache = m_listCachesToUnload.Head(), unNextCache = m_listCachesToUnload.InvalidIndex(); unCache != m_listCachesToUnload.InvalidIndex(); unCache = unNextCache )
	{
		unNextCache = m_listCachesToUnload.Next( unCache );

		// only remove caches until we are under our limit
		if( m_mapSOCache.Count() <= unMaxCacheCount )
			return false;

		// only loop until we need to stop consuming heartbeat time. We'll finish in later frames
		if( pLimitTimer && pLimitTimer->BLimitReached() )
			return true;

		CSteamID ownerID = m_listCachesToUnload[ unCache ];
		CGCSharedObjectCache *pSOCache = FindSOCache( ownerID );
		Assert( pSOCache );
		if( !pSOCache )
		{
			EmitError( SPEW_GC, "Cache for %s could not be found even though it is in the LRU list\n", ownerID.Render() );
			m_listCachesToUnload.Remove( unCache );
			continue;
		}

		// make sure there's no session using this cache
		if( ( ownerID.BIndividualAccount() && FindUserSession( ownerID ) ) 
			|| ( ownerID.BGameServerAccount() && FindGSSession( ownerID ) ) )
		{
			EmitError( SPEW_GC, "Cache for %s has a session even though it is in the LRU list\n", ownerID.Render() );
			Assert( pSOCache->GetLRUHandle() == unCache );
			if ( pSOCache->GetLRUHandle() != unCache )
			{
				EmitError( SPEW_GC, "Cache for %s has a different LRU handle than the one retrieved from the iterator! 0x%08x vs 0x%08x\n", ownerID.Render(), pSOCache->GetLRUHandle(), unCache );
			}

			RemoveCacheFromLRU( pSOCache );
			continue;
		}

		// Locked steam IDs mean someone is using the cache. 
		// Being in the writeback queue means that you haven't actually been unused for very long.
		// Just move on to the next one in those cases.
		if( IsSteamIDLocked( ownerID ) || pSOCache->GetInWriteback() )
			continue;

		// either count down by one or still in LRU?
		int iPreRemoveCount = m_listCachesToUnload.Count();

		// remove and delete the cache (which will remove it from the LRU list too.)
		RemoveSOCache( ownerID );
		unCachesUnloaded++;

		if ( iPreRemoveCount != m_listCachesToUnload.Count() + 1 &&
			 iPreRemoveCount != m_listCachesToUnload.Count() )
		{
			EmitError( SPEW_GC, "CGCBase::UnloadUnusedCaches() sanity check failed! List size changed dramatically removing 0x%08x; delta %i\n", unCache, iPreRemoveCount - m_listCachesToUnload.Count() );
		}
	}

	return false;
}


//-----------------------------------------------------------------------------
// Purpose: Does some sanity checks on the SO cache LRU
//-----------------------------------------------------------------------------
void CGCBase::VerifySOCacheLRU()
{
	CUtlRBTree<CSteamID, int> rbTreeUsersEncountered( 0, m_listCachesToUnload.Count(), DefLessFunc( CSteamID ) );

	for( uint32 unCache = m_listCachesToUnload.Head(), unNextCache = m_listCachesToUnload.InvalidIndex(); unCache != m_listCachesToUnload.InvalidIndex(); unCache = unNextCache )
	{
		unNextCache = m_listCachesToUnload.Next( unCache );
		CSteamID ownerID = m_listCachesToUnload[ unCache ];
		CGCSharedObjectCache *pSOCache = FindSOCache( ownerID );
		if ( !pSOCache )
		{
			EmitError( SPEW_GC, "CGCBase::UnloadUnusedCaches() sanity[0] check failed! Empty cache in list in slot 0x%08x\n", unCache );
			continue;
		}

		if ( pSOCache->GetLRUHandle() != unCache )
		{
			EmitError( SPEW_GC, "CGCBase::UnloadUnusedCaches() sanity[1] check failed! Cache entry mismatch [ 0x%08x vs 0x%08x ] (owner: %s)\n", pSOCache->GetLRUHandle(), unCache, pSOCache->GetOwner().Render() );
		}

		if ( !rbTreeUsersEncountered.IsValidIndex( rbTreeUsersEncountered.InsertIfNotFound( ownerID ) ) )
		{
			EmitError( SPEW_GC, "CGCBase::UnloadUnusedCaches() sanity[2] check failed! Duplicate entry in list for 0x%08x (owner: %s)\n", unCache, pSOCache->GetOwner().Render() );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Adds the cache to the LRU list
//-----------------------------------------------------------------------------
void CGCBase::AddCacheToLRU( CGCSharedObjectCache * pSOCache )
{
	Assert( pSOCache->GetLRUHandle() == m_listCachesToUnload.InvalidIndex() );
#if WITH_SOCACHE_LRU_DEBUGGING
	if ( pSOCache->GetLRUHandle() != m_listCachesToUnload.InvalidIndex() )
	{
		EmitError( SPEW_GC, "CGCBase::AddCacheToLRU() sanity[4] check failed! Adding SO Cache with existing LRU handle: 0x%08x\n", pSOCache->GetLRUHandle() );
	}
#endif
	
	// remove it just in case. Crashes are bad.
	RemoveCacheFromLRU( pSOCache );

#if WITH_SOCACHE_LRU_DEBUGGING
	Assert( pSOCache->GetLRUHandle() == m_listCachesToUnload.InvalidIndex() );
	if ( pSOCache->GetLRUHandle() != m_listCachesToUnload.InvalidIndex() )
	{
		EmitError( SPEW_GC, "CGCBase::AddCacheToLRU() sanity[5] check failed! Adding SO Cache with existing LRU handle: 0x%08x\n", pSOCache->GetLRUHandle() );
	}
#endif

	pSOCache->SetLRUHandle( m_listCachesToUnload.AddToTail( pSOCache->GetOwner() ) );
}


//-----------------------------------------------------------------------------
// Purpose: Removes the cache from the LRU list
//-----------------------------------------------------------------------------
void CGCBase::RemoveCacheFromLRU( CGCSharedObjectCache * pSOCache )
{
#if WITH_SOCACHE_LRU_DEBUGGING
	if ( m_listCachesToUnload.IsValidIndex( pSOCache->GetLRUHandle() ) == ( pSOCache->GetLRUHandle() == m_listCachesToUnload.InvalidIndex() ) )
	{
		EmitError( SPEW_GC, "CGCBase::RemoveCacheFromLRU() sanity[6] check failed! SO Cache has an invalid index, but IsValidIndex() is returning true: 0x%08x\n", pSOCache->GetLRUHandle() );
	}
#endif
	if( m_listCachesToUnload.IsValidIndex( pSOCache->GetLRUHandle() ) )
	{
		if( m_listCachesToUnload[ pSOCache->GetLRUHandle() ] != pSOCache->GetOwner() )
		{
			EmitError( SPEW_GC, "CGCBase::RemoveCacheFromLRU() Attempting to remove SOCache LRU index %d for %s, which really holds %s\n",
					   pSOCache->GetLRUHandle(), pSOCache->GetOwner().Render(), m_listCachesToUnload[ pSOCache->GetLRUHandle() ].Render() );
		}
		else
		{
			m_listCachesToUnload.Remove( pSOCache->GetLRUHandle() );
		}
	}
	pSOCache->SetLRUHandle( m_listCachesToUnload.InvalidIndex() );
}


//-----------------------------------------------------------------------------
// Purpose: Finds the cache in the map for a new session and locks it
//-----------------------------------------------------------------------------
CGCSharedObjectCache *CGCBase::YieldingGetLockedSOCache( const CSteamID &steamID )
{
	if( !BYieldingLockSteamID( steamID ) )
		return NULL;

	return YieldingFindOrLoadSOCache( steamID );
}


//-----------------------------------------------------------------------------
// Purpose: Finds the cache in the map for a new session
//-----------------------------------------------------------------------------
CGCSharedObjectCache *CGCBase::YieldingFindOrLoadSOCache( const CSteamID &steamID )
{
	if( !steamID.IsValid() )
	{
		AssertMsg( false, "Unable to load SO cache for invalid steam ID" );
		EmitError( SPEW_GC, "Unable to load SO cache for invalid steam ID %s (instance: %d)\n", steamID.Render(), steamID.GetUnAccountInstance() );
		return NULL;
	}

	// check to see if the SO cache is being loaded--if so, then we yield until it is done
	// the reason we are not just locking the steam id is because the current job may have
	// a lock on something else, and jobs can only have one lock active at a time.
	while ( m_rbtreeSOCachesBeingLoaded.Find( steamID ) != m_rbtreeSOCachesBeingLoaded.InvalidIndex() )
	{
		GJobCur().BYieldingWaitOneFrame();
	}

	CGCSharedObjectCache *pSOCache = FindSOCache( steamID );
	if( !pSOCache )
	{
		m_rbtreeSOCachesBeingLoaded.Insert( steamID );
		pSOCache = CreateSOCache( steamID );
		if( BYieldingLoadSOCache( pSOCache ) )
		{
			if ( FindSOCache( steamID ) != NULL )
			{
				EmitError( SPEW_GC, "HOLY FUCKING SHIT WE ARE DUPLICATING SO CACHES [%s]\n", steamID.Render() );
			}
			m_mapSOCache.Insert( steamID, pSOCache );

			YieldingSOCacheLoaded( pSOCache );
			AddCacheToLRU( pSOCache ); // in case the cache isn't about to be attached to a session
			m_rbtreeSOCachesBeingLoaded.Remove( steamID );
		}
		else
		{
			AssertMsg1( false, "Unable to load SO cache for %llu", steamID.ConvertToUint64() );
			EmitError( SPEW_GC, "Unable to load SO cache for %llu\n", steamID.ConvertToUint64() );
			delete pSOCache;
			m_rbtreeSOCachesBeingLoaded.Remove( steamID );
			return NULL;
		}
	}
	else
	{
		// if the cache is in the LRU, move it to the end of the list
		if( m_listCachesToUnload.IsValidIndex( pSOCache->GetLRUHandle() ) )
		{
			RemoveCacheFromLRU( pSOCache );
			AddCacheToLRU( pSOCache );
		}
	}

	return pSOCache;
}


//-----------------------------------------------------------------------------
// Purpose: Reloads the SO cache
//-----------------------------------------------------------------------------
void CGCBase::YieldingReloadCache( CGCSharedObjectCache *pSOCache )
{
	Assert( IsSteamIDLockedByJob( pSOCache->GetOwner(), &GJobCur() ) );
	if( !IsSteamIDLockedByJob( pSOCache->GetOwner(), &GJobCur() ) )
		return;

	// make sure we don't lose any changes
	pSOCache->CleanAllWrites();

	// load the data into a new cache
	CGCSharedObjectCache *pNewCache = CreateSOCache( pSOCache->GetOwner() );
	if( !BYieldingLoadSOCache( pNewCache ) )
	{
		EmitError( SPEW_SHAREDOBJ, "Unable to reload cache for %s because of a SQL error", pSOCache->GetOwner().Render() );
		return;
	}

	// process every object in the new cache and move it to the old one if necessary
	FOR_EACH_MAP_FAST( CSharedObject::GetFactories(), nType )
	{
		int nTypeID = CSharedObject::GetFactories().Key( nType );

		// remove all the old items of this type
		CSharedObjectTypeCache *pOldTypeCache = pSOCache->GetTypeCache( nTypeID );
		if( pOldTypeCache )
		{
			while( pOldTypeCache->GetCount() )
				pSOCache->RemoveObject( *pOldTypeCache->GetObject( 0 ) );
		}

		// add all the new objects of this type
		CSharedObjectTypeCache *pNewTypeCache = pNewCache->GetTypeCache( nTypeID );
		if( pNewTypeCache )
		{
			for( uint unObject = 0; unObject < pNewTypeCache->GetCount(); unObject++ )
			{
				pSOCache->AddObject( pNewTypeCache->GetObject( unObject ) );
			}
		}
	}

	// remove all the objects in the new cache
	pNewCache->RemoveAllObjectsWithoutDeleting();
	delete pNewCache;

	// if there's a session for this cache, tell it about the reload
	if( pSOCache->GetOwner().BIndividualAccount() )
	{
		CGCUserSession *pUserSession = FindUserSession( pSOCache->GetOwner() );
		if( pUserSession )
			pUserSession->YieldingSOCacheReloaded();
	}
	else if( pSOCache->GetOwner().BGameServerAccount() )
	{
		CGCGSSession *pGSSession = FindGSSession( pSOCache->GetOwner() );
		if( pGSSession )
			pGSSession->YieldingSOCacheReloaded();
	}
}


//-----------------------------------------------------------------------------
// Purpose: Factory method to create a CGCSharedObjectCache
// Input  : &steamID - steamID that will own the CGCSharedObjectCache
// Output : Returns a new CGCSharedObjectCache
//-----------------------------------------------------------------------------
CGCSharedObjectCache *CGCBase::CreateSOCache( const CSteamID &steamID )
{
	return new CGCSharedObjectCache( steamID );
}


//-----------------------------------------------------------------------------
// Purpose: yields until the lock on the specified steamID is taken
// Input  : &steamID - steamID to lock
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CGCBase::BYieldingLockSteamID( const CSteamID &steamID )
{
	AssertRunningJob();
	Assert( steamID.GetEAccountType() != k_EAccountTypePending );

	// lookup
	CLock *pLock = m_hashSteamIDLocks.PvRecordFind( steamID );
	if ( !pLock )
	{
		// no lock yet, insert one
		pLock = m_hashSteamIDLocks.PvRecordInsert( steamID );
		pLock->SetName( steamID );
		pLock->SetLockSubType( steamID.GetAccountID() );
	}

	Assert( pLock );
	if ( !pLock )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Unable to create lock for %s\n", steamID.Render() );
		return false;
	}

	// we're already locking it
	if ( pLock->GetJobLocking() == &GJobCur() )
		return true;

	return GJobCur().BYieldingAcquireLock( pLock );
}


//-----------------------------------------------------------------------------
// Purpose: locks a pair of steam IDs, grabbing the highest account ID first
//			to satisfy the deadlock-avoidance code in the job system
//-----------------------------------------------------------------------------
bool CGCBase::BYieldingLockSteamIDPair( const CSteamID &steamIDA, const CSteamID &steamIDB )
{
	if( steamIDA == steamIDB )
		return BYieldingLockSteamID( steamIDA );

	if( steamIDA.GetAccountID() < steamIDB.GetAccountID() )
	{
		if( !BYieldingLockSteamID( steamIDB ) )
			return false;
		return BYieldingLockSteamID( steamIDA );
	}
	else
	{
		if( !BYieldingLockSteamID( steamIDA ) )
			return false;
		return BYieldingLockSteamID( steamIDB );
	}
}


//-----------------------------------------------------------------------------
// Purpose: unlocks the specified steamID
// Input  : &steamID - steamID to unlock
//-----------------------------------------------------------------------------
bool CGCBase::BLockSteamIDImmediate( const CSteamID &steamID )
{
	AssertRunningJob();
	Assert( steamID.GetEAccountType() != k_EAccountTypePending );

	// lookup
	CLock *pLock = m_hashSteamIDLocks.PvRecordFind( steamID );
	if ( !pLock )
	{
		// no lock yet, insert one
		pLock = m_hashSteamIDLocks.PvRecordInsert( steamID );
		pLock->SetName( steamID );
		pLock->SetLockSubType( steamID.GetAccountID() );
	}

	Assert( pLock );
	if ( !pLock )
		return false;

	// we're already locking it
	if ( pLock->GetJobLocking() == &GJobCur() )
		return true;

	return GJobCur().BAcquireLockImmediate( pLock );
}


//-----------------------------------------------------------------------------
// Purpose: unlocks the specified steamID
// Input  : &steamID - steamID to unlock
//-----------------------------------------------------------------------------
void CGCBase::UnlockSteamID( const CSteamID &steamID )
{
	AssertRunningJob();
	Assert( steamID.GetEAccountType() != k_EAccountTypePending );

	// lookup
	CLock *pLock = m_hashSteamIDLocks.PvRecordFind( steamID );
	Assert( pLock );
	if ( !pLock )
		return;

	if ( pLock->GetJobLocking() != &GJobCur() )
	{
		AssertMsg1( false, "UnlockSteamID() called when job (%s) doesn't own the lock", GJobCur().GetName() );
		return;
	}

	GJobCur().ReleaseLock( pLock );
}


//-----------------------------------------------------------------------------
// Purpose: returns true if the specified steamID is locked
//-----------------------------------------------------------------------------
bool CGCBase::IsSteamIDLocked( const CSteamID &steamID )
{
	CLock *pLock = m_hashSteamIDLocks.PvRecordFind( steamID );
	if ( pLock )
		return pLock->BIsLocked();

	return false;
}


//-----------------------------------------------------------------------------
// Purpose: returns true if the specified steamID is locked by the specified job
//-----------------------------------------------------------------------------
bool CGCBase::IsSteamIDLockedByJob( const CSteamID &steamID, const CJob *pJob )
{
	CLock *pLock = m_hashSteamIDLocks.PvRecordFind( steamID );
	if ( pLock )
		return ( pLock->GetJobLocking() == pJob );

	return false;
}


//-----------------------------------------------------------------------------
// Purpose: returns true if the specified steamID is unlocked, or locked by the current job
//-----------------------------------------------------------------------------
bool CGCBase::IsSteamIDUnlockedOrLockedByCurJob( const CSteamID &steamID )
{
	AssertRunningJob();

	// lookup
	CLock *pLock = m_hashSteamIDLocks.PvRecordFind( steamID );
	if ( !pLock )
	{
		// Unlocked
		return true;
	}

	// It is in the hash of locks and is locked return true only if it is locked by the current job
	if ( pLock->BIsLocked() )
	{
		return ( pLock->GetJobLocking() == &GJobCur() );
	}
	else
	{
		return true;
	}
}


//-----------------------------------------------------------------------------
// Purpose: returns a pointer to the lock for the steamID, or NULL if none
//-----------------------------------------------------------------------------
const CLock *CGCBase::FindLock( const CSteamID &steamID )
{
	// lookup
	return m_hashSteamIDLocks.PvRecordFind( steamID );
}


//-----------------------------------------------------------------------------
// Purpose: returns a pointer to the job holding the lock for this steamID, NULL if none
//-----------------------------------------------------------------------------
CJob *CGCBase::PJobHoldingLock( const CSteamID &steamID )
{
	AssertRunningJob();

	// lookup
	CLock *pLock = m_hashSteamIDLocks.PvRecordFind( steamID );
	if ( !pLock || !pLock->BIsLocked() )
	{
		// Unlocked
		return NULL;
	}

	// Return the job holding the lock
	return pLock->GetJobLocking();
}


//-----------------------------------------------------------------------------
// Purpose: returns a pointer to the job holding the lock for this steamID, NULL if none
//-----------------------------------------------------------------------------
bool CGCBase::YieldingWritebackDirtyCaches( uint32 unSecondToDelayWrite )
{
	CSQLAccess sqlAccess;
	CUtlVector< CGCSharedObjectCache * > vecCachesWritten;
	uint32 unWrittenCount = 0;
	sqlAccess.BBeginTransaction( "CGCBase::YieldingWritebackDirtyCaches()" );
	RTime32 unFirstTimeToWrite = time( NULL ) - unSecondToDelayWrite;
	FOR_EACH_VEC( m_vecCacheWritebacks, nCache )
	{
		CGCSharedObjectCache *pSOCache = m_vecCacheWritebacks[ nCache ];

		// if this cache entered the writeback list too frequently, skip it for now
		if( unSecondToDelayWrite > 0 && pSOCache->GetWritebackTime() > unFirstTimeToWrite )
		{
			continue;
		}

		// if we can't get the lock for ourselves, catch it on the next time around
		if( !BLockSteamIDImmediate( pSOCache->GetOwner() ) )
		{
			continue;
		}

		unWrittenCount += pSOCache->AddAllWritesToTransaction( sqlAccess );
		vecCachesWritten.AddToTail( pSOCache );
		m_vecCacheWritebacks.Remove( nCache );
		nCache--;

		// don't hog all the CPU. Yield and wait for the next frame if
		// we've been running for too long. Go ahead and write these
		// caches so we don't hold their locks forever though.
		if( GJobCur().GetMicrosecondsRun() > 10 * k_nThousand )
		{
			// we've spend enough time accumulating work. Time to run some SQL
			// queries. 
			break;
		}
	}

	// Commit the transaction
	if( !sqlAccess.BCommitTransaction( true ) )
	{
		// the transaction failed.  Put those caches back on the TODO list
		EmitError( SPEW_GC, "CGCBase::YieldingWritebackDirtyCaches() - Writeback failed\n" );
		
		m_vecCacheWritebacks.AddMultipleToTail( vecCachesWritten.Count(), vecCachesWritten.Base() );
		FOR_EACH_VEC( vecCachesWritten, nCache )
		{
			CGCSharedObjectCache *pSOCache = vecCachesWritten[nCache];
			UnlockSteamID( pSOCache->GetOwner() );
		}
		return false;
	}
	else
	{
		// the transaction was successful. Tell those caches to forget their dirtiness
		FOR_EACH_VEC( vecCachesWritten, nCache )
		{
			CGCSharedObjectCache *pSOCache = vecCachesWritten[nCache];
			pSOCache->SetInWriteback( false );
			pSOCache->CleanAllWrites();
			UnlockSteamID( pSOCache->GetOwner() );
		}
		return true;
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CGCBase::AddCacheToWritebackQueue( CGCSharedObjectCache *pSOCache )
{
	Assert( PJobHoldingLock( pSOCache->GetOwner() ) == &GJobCur() );
	if( !pSOCache->GetInWriteback() )
	{
		m_vecCacheWritebacks.AddToTail( pSOCache );
		pSOCache->SetInWriteback( true );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CGCBase::BYieldingRetrieveCacheVersion( CGCSharedObjectCache *pSOCache )
{
	CFmtStr1024 key( "SOCacheVersion_%llu", pSOCache->GetOwner().ConvertToUint64() );

	CMsgSOCacheVersion data;
	if ( !BYieldingMemcachedGet( key.Access(), data ) )
	{
#ifdef _DEBUG
		EmitInfo( SPEW_CONSOLE, 3, 3, "SOCacheVersion - Failed to retrieve SO Cache version for: %s\n", pSOCache->GetOwner().Render() );
#endif
		return false;
	}
	pSOCache->SetVersion( data.version() );
#ifdef _DEBUG
	EmitInfo( SPEW_CONSOLE, 3, 3, "SOCacheVersion - Loaded version from memcached for %s (%llu)\n", pSOCache->GetOwner().Render(), data.version() );
#endif
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CGCBase::AddCacheToVersionChangedList( CGCSharedObjectCache *pSOCache )
{
	m_rbtreeSOCachesWithDirtyVersions.InsertIfNotFound( pSOCache->GetOwner() );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CGCBase::UpdateSOCacheVersions()
{
	for ( int idx = m_rbtreeSOCachesWithDirtyVersions.FirstInorder(); idx != m_rbtreeSOCachesWithDirtyVersions.InvalidIndex(); idx = m_rbtreeSOCachesWithDirtyVersions.NextInorder( idx ) )
	{
		const CSteamID &steamID = m_rbtreeSOCachesWithDirtyVersions[idx];

		// if the SO Cache is being loaded, ignore
		if ( m_rbtreeSOCachesBeingLoaded.Find( steamID ) != m_rbtreeSOCachesBeingLoaded.InvalidIndex() )
		{
			continue;
		}

		CFmtStr1024 key( "SOCacheVersion_%llu", steamID.ConvertToUint64() );
				
		CSharedObjectCache *pSOCache = FindSOCache( steamID );
		if ( pSOCache )
		{
			CMsgSOCacheVersion data;
			data.set_version( pSOCache->GetVersion() );
			BMemcachedSet( key.Access(), data );
#ifdef _DEBUG
			EmitInfo( SPEW_CONSOLE, 3, 3, "SOCacheVersion - storing version in memcached for %s (%llu).\n", steamID.Render(), data.version() );
#endif
		}
		else
		{
			// SO Cache is gone, so to be safe, remove the cached version number from memcached
			BMemcachedDelete( key.Access() );
#ifdef _DEBUG
			EmitInfo( SPEW_CONSOLE, 3, 3, "SOCacheVersion - no SO Cache, removing version in memcached for %s.\n", steamID.Render() );
#endif
		}
	}
	m_rbtreeSOCachesWithDirtyVersions.RemoveAll();
}


//-----------------------------------------------------------------------------
// Purpose: Returns the publisher access key for Steam Web APIs. This is just
//	a stub and must be implimented by a child class if they want this 
//	funtionality.
//-----------------------------------------------------------------------------
const char *CGCBase::GetSteamAPIKey()
{
	AssertMsg( false, "GetWebAPIKey(): Implement me!" );
	EmitError( SPEW_CONSOLE, "GetWebAPIKey(): Implement me!\n" );

	return "InvalidKey";
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if the protobuf object was stored successfully, false otherwise
//-----------------------------------------------------------------------------
bool CGCBase::BMemcachedSet( const char *pKey, const ::google::protobuf::Message &protoBufObj )
{
	// build key
	CUtlVector< CUtlString > vecKeys;
	int idx = vecKeys.AddToTail();
	vecKeys[idx].Set( pKey );

	// allocate buffer we will use to stuff into the memcached buffer
	CUtlVector< CGCBase::GCMemcachedBuffer_t > vecValues;
	uint32 unSize = protoBufObj.ByteSize();
	void *pvBuf = stackalloc( unSize );
	protoBufObj.SerializeWithCachedSizesToArray( (uint8*)pvBuf );

	// stuff the data into the memcached buffer
	CGCBase::GCMemcachedBuffer_t buffer;
	buffer.m_pubData = pvBuf;
	buffer.m_cubData = unSize;
	vecValues.AddToTail( buffer );

	return BMemcachedSet( vecKeys, vecValues );
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if the memcached value stored via pKey was removed succesfully, false otherwise
//-----------------------------------------------------------------------------
bool CGCBase::BMemcachedDelete( const char *pKey )
{
	CUtlVector< CUtlString > vecKeys;
	int idx = vecKeys.AddToTail();
	vecKeys[idx].Set( pKey );
	return BMemcachedDelete( vecKeys );
}

//-----------------------------------------------------------------------------
// Purpose: Returns true if the protobuf object was retrieved from memcached successfully, false otherwise
//-----------------------------------------------------------------------------
bool CGCBase::BYieldingMemcachedGet( const char *pKey, ::google::protobuf::Message &protoBufMsg )
{
	// build key
	CUtlVector< CUtlString > vecKeys;
	int idx = vecKeys.AddToTail();
	vecKeys[idx].Set( pKey );

	// get results
	CUtlVector< CGCBase::GCMemcachedGetResult_t > vecResults;
	if ( !BYieldingMemcachedGet( vecKeys, vecResults ) || vecResults.Count() != 1 || vecResults[0].m_bKeyFound == false )
	{
		return false;
	}
	if ( !protoBufMsg.ParseFromArray( vecResults[0].m_bufValue.Base(), vecResults[0].m_bufValue.Count() ) )
	{
		return false;
	}
	if ( !protoBufMsg.IsInitialized() )
	{
		return false;
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Set the keys and values into memcached
//-----------------------------------------------------------------------------
bool CGCBase::BMemcachedSet( const CUtlVector<CUtlString> &vecKeys, const CUtlVector<GCMemcachedBuffer_t> &vecValues )
{
	Assert( vecKeys.Count() == vecValues.Count() );
	if ( vecKeys.Count() != vecValues.Count() )
		return false;

	CProtoBufMsg<CGCMsgMemCachedSet> msgRequest( k_EGCMsgMemCachedSet );
	for ( int i = 0; i < vecKeys.Count(); ++i )
	{
		CGCMsgMemCachedSet_KeyPair *keypair = msgRequest.Body().add_keys();
		keypair->set_name( vecKeys[i].String() );
		keypair->set_value( vecValues[i].m_pubData, vecValues[i].m_cubData );
	}

	if( !BSendSystemMessage( msgRequest ) )
		return false;

	// There is no reply to setting in memcached
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Overload for a single key/value
//-----------------------------------------------------------------------------
bool CGCBase::BMemcachedSet( const CUtlString &strKey, const CUtlBuffer &buf )
{
	CUtlVector<CUtlString> memcachedMemberKeys( 0, 1 );
	CUtlVector<CGCBase::GCMemcachedBuffer_t> memcachedMemberValues( 0, 1 );

	memcachedMemberKeys.AddToTail( strKey );

	CGCBase::GCMemcachedBuffer_t &memcachedBuffer = memcachedMemberValues[ memcachedMemberValues.AddToTail() ];
	memcachedBuffer.m_pubData = buf.Base();
	memcachedBuffer.m_cubData = buf.TellPut();

	return BMemcachedSet( memcachedMemberKeys, memcachedMemberValues );
}


//-----------------------------------------------------------------------------
// Purpose: Delete the keys in memcached
//-----------------------------------------------------------------------------
bool CGCBase::BMemcachedDelete( const CUtlVector<CUtlString> &vecKeys )
{
	CProtoBufMsg<CGCMsgMemCachedDelete> msgRequest( k_EGCMsgMemCachedDelete );
	for ( int i = 0; i < vecKeys.Count(); ++i )
	{
		msgRequest.Body().add_keys( vecKeys[i].String() );
	}

	if( !BSendSystemMessage( msgRequest ) )
		return false;

	// There is no reply to deleting in memcached
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Overload for a single key/value
//-----------------------------------------------------------------------------
bool CGCBase::BMemcachedDelete( const CUtlString &strKey )
{
	CUtlVector<CUtlString> vecKeys( 0, 1 );
	vecKeys.AddToTail( strKey );
	return BMemcachedDelete( vecKeys );
}


//-----------------------------------------------------------------------------
// Purpose: Get the key's values from memcached
//-----------------------------------------------------------------------------
bool CGCBase::BYieldingMemcachedGet( const CUtlVector<CUtlString> &vecKeys, CUtlVector<GCMemcachedGetResult_t> &vecResults )
{
	CProtoBufMsg<CGCMsgMemCachedGet> msgRequest( k_EGCMsgMemCachedGet );
	for ( int i = 0; i < vecKeys.Count(); ++i )
	{
		msgRequest.Body().add_keys( vecKeys[i].String() );
	}
	msgRequest.ExpectingReply( GJobCur().GetJobID() );
	if( !BSendSystemMessage( msgRequest ) )
		return false;

	CProtoBufMsg<CGCMsgMemCachedGetResponse> msgResponse;
	if( !GJobCur().BYieldingWaitForMsg( &msgResponse, k_EGCMsgMemCachedGetResponse ) )
	{
		EmitWarning( SPEW_GC, LOG_ALWAYS, "Didn't get reply from IS for BYieldingMemcachedGet\n" );
		return false;
	}

	Assert( msgRequest.Body().keys_size() == msgResponse.Body().values_size() );
	if ( msgRequest.Body().keys_size() != msgResponse.Body().values_size() )
	{
		EmitWarning( SPEW_GC, LOG_ALWAYS, "Mismatched reply from IS for BYieldingMemcachedGet, asked for %d keys, got %d back\n", (int)msgRequest.Body().keys_size(), (int)msgResponse.Body().values_size() );
		return false; // Doesn't match what we asked for!
	}

	vecResults.Purge();
	vecResults.EnsureCapacity( msgResponse.Body().values_size() );
	for ( int i = 0; i < msgResponse.Body().values_size(); ++i )
	{
		GCMemcachedGetResult_t &result = vecResults[ vecResults.AddToTail() ];
		result.m_bKeyFound = msgResponse.Body().values(i).found();
		if ( result.m_bKeyFound )
		{
			result.m_bufValue.Copy( &(*msgResponse.Body().values(i).value().begin()), msgResponse.Body().values(i).value().size() );
		}
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Overload for a single key/value
//-----------------------------------------------------------------------------
bool CGCBase::BYieldingMemcachedGet( const CUtlString &strKeys, GCMemcachedGetResult_t &result )
{
	CUtlVector<CUtlString> memcachedMemberKeys( 0, 1 );
	CUtlVector<GCMemcachedGetResult_t> memcachedResults;

	memcachedMemberKeys.AddToTail( strKeys );
	bool bRet = BYieldingMemcachedGet( memcachedMemberKeys, memcachedResults );
	if ( !bRet )
		return false;

	Assert( 1 == memcachedResults.Count() );
	if ( 1 != memcachedResults.Count() )
		return false;

	result.m_bKeyFound = memcachedResults[0].m_bKeyFound;
	result.m_bufValue.Swap( memcachedResults[0].m_bufValue );
	return true;
}


//-----------------------------------------------------------------------------
bool CGCBase::BYieldingGetIPLocations( CUtlVector<uint32> &vecIPs, CUtlVector<CIPLocationInfo> &infos )
{
	CProtoBufMsg<CGCMsgGetIPLocation> msgRequest( k_EGCMsgGetIPLocation );
	FOR_EACH_VEC( vecIPs, i )
	{
		msgRequest.Body().add_ips( vecIPs[i] );
	}

	msgRequest.ExpectingReply( GJobCur().GetJobID() );
	if( !BSendSystemMessage( msgRequest ) )
		return false;

	CProtoBufMsg<CGCMsgGetIPLocationResponse> msgResponse;
	if( !GJobCur().BYieldingWaitForMsg( &msgResponse, k_EGCMsgGetIPLocationResponse ) )
	{
		EmitWarning( SPEW_GC, LOG_ALWAYS, "Didn't get reply from IS for BYieldingGetIPLocation\n" );
		return false;
	}

	for ( int i = 0; i < msgResponse.Body().infos_size(); i++ )
	{
		infos.AddToTail( msgResponse.Body().infos( i ) );
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Populate the KeyValues with the stats
//-----------------------------------------------------------------------------
void CGCBase::SystemStats_Update( CGCMsgGetSystemStatsResponse &msgStats )
{
	msgStats.set_active_jobs( m_JobMgr.CountJobs() );
	msgStats.set_yielding_jobs( m_JobMgr.CountYieldingJobs() );
	msgStats.set_user_sessions( m_hashUserSessions.Count() );
	msgStats.set_game_server_sessions( m_hashGSSessions.Count() );
	msgStats.set_socaches( m_mapSOCache.Count() );
	msgStats.set_socaches_to_unload( m_listCachesToUnload.Count() );
	msgStats.set_socaches_loading( m_rbtreeSOCachesBeingLoaded.Count() );
	msgStats.set_writeback_queue( m_vecCacheWritebacks.Count() );
	msgStats.set_steamid_locks( m_hashSteamIDLocks.Count() );
	msgStats.set_logon_queue( m_llStartPlaying.Count() );
	msgStats.set_logon_jobs( m_nStartPlayingJobCount );
}


//-----------------------------------------------------------------------------
// Purpose: Returns the singleton GC object
//-----------------------------------------------------------------------------
CGCBase *GGCBase()
{
	return g_pGCBase;
}


//-----------------------------------------------------------------------------
// Purpose: Spews information about the active locks on the GC
//-----------------------------------------------------------------------------
int LockSortFunc( CLock  * const  *lhs, CLock * const  *rhs )
{
	return (*rhs)->GetWaitingCount() - (*lhs)->GetWaitingCount();
}

void CGCBase::DumpLocks( bool bFull, int nMax )
{
	CUtlVector<CLock *> vecLocks;
	for( CLock *pLock = m_hashSteamIDLocks.PvRecordFirst(); NULL != pLock; pLock = m_hashSteamIDLocks.PvRecordNext( pLock ) )
	{
		if( pLock->BIsLocked() )
		{
			vecLocks.AddToTail( pLock );
		}
	}

	vecLocks.Sort( LockSortFunc );

	if( nMax > vecLocks.Count() || bFull )
	{
		nMax = vecLocks.Count();
	}

	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "%d locks total. %d locked, %d displayed\n", m_hashSteamIDLocks.Count(), vecLocks.Count(), nMax );
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Lock                     Holding Job            First Waiting Job      Wait Count  Lock Time\n" );

	for( int nLock = 0; nLock < nMax; nLock++ )
	{
		CLock *pLock = vecLocks[nLock];
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "%-24s %-22s %-22s %-11d %d\n", 
			pLock->GetName(), 
			pLock->GetJobLocking() ? pLock->GetJobLocking()->GetName() : "--",
			pLock->GetJobWaitingQueueHead() ? pLock->GetJobWaitingQueueHead()->GetName() : "--",
			pLock->GetWaitingCount(),
			(int) ( pLock->GetMicroSecondsSinceLock() / k_nMillion ) );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Dumps informations about currently running jobs
//-----------------------------------------------------------------------------
void CGCBase::DumpJobs( int nMax ) const
{
	m_JobMgr.DebugListJobs( nMax );
}


//-----------------------------------------------------------------------------
// Purpose: Returns counts of core objects
//-----------------------------------------------------------------------------
int CGCBase::GetSOCacheCount() const
{
	return m_mapSOCache.Count();
}

#ifdef DEBUG
bool CGCBase::IsSOCached( CSharedObject *pObj, int nTypeID )
{
	// OPT: If there are many caches, this is very slow - it would be faster have a ref count on the shared object to track this.
	// However this is debug only code.
	CUtlMap<CSteamID, CGCSharedObjectCache *, int>::IndexType_t i;
	for ( i = m_mapSOCache.FirstInorder(); i != m_mapSOCache.LastInorder(); i = m_mapSOCache.NextInorder( i ) )
	{
		CGCSharedObjectCache *pCache = m_mapSOCache[ i ];
		if ( pCache->IsObjectCached( pObj, nTypeID ) )
		{
			return true;
		}
		if ( pCache->IsObjectDirty( pObj ) )
		{
			Assert( false );
			return true;
		}
	}
	return false;
}
#endif

int CGCBase::GetUserSessionCount() const
{
	return m_hashUserSessions.Count();
}

int CGCBase::GetGSSessionCount() const
{
	return m_hashGSSessions.Count();
}

CGCBase::CGCGSSessionSortedVector_t const *CGCBase::GetGSSessionVectorByType( int serverType )	
{ 
	CGCGSSessionServerTypeMap_t::IndexType_t index = m_GSSessionsByTypeMap.Find( serverType );
	if (index == m_GSSessionsByTypeMap.InvalidIndex())
	{
		return NULL;
	}

	return &m_GSSessionsByTypeMap.Element(index);
}

void CGCBase::SetGSServerType( CGCGSSession *pGSSession, int serverType )
{
	if ( pGSSession->m_serverType == serverType )
	{
		return;
	}

	CGCGSSessionServerTypeMap_t::IndexType_t oldTypeIndex = m_GSSessionsByTypeMap.Find( pGSSession->m_serverType );
	CGCGSSessionServerTypeMap_t::IndexType_t newTypeIndex = m_GSSessionsByTypeMap.Find( serverType );
	if (newTypeIndex == m_GSSessionsByTypeMap.InvalidIndex())
	{
		newTypeIndex = m_GSSessionsByTypeMap.Insert( serverType );
	}

	if (oldTypeIndex != m_GSSessionsByTypeMap.InvalidIndex())
	{
		m_GSSessionsByTypeMap.Element(oldTypeIndex).Remove( pGSSession );
	}
	pGSSession->m_serverType = serverType;
	m_GSSessionsByTypeMap.Element(newTypeIndex).Insert( pGSSession );
}


//-----------------------------------------------------------------------------
// Purpose: Sets whether we are profiling or not
//-----------------------------------------------------------------------------
void CGCBase::SetProfilingEnabled( bool bEnabled )
{
	if ( bEnabled )
	{
		m_bStartProfiling = true;
	}
	else
	{
		m_bStopProfiling = true;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Sets whether to spew about vprof imbalances
//-----------------------------------------------------------------------------
void CGCBase::SetDumpVprofImbalances( bool bEnabled )
{
	m_bDumpVprofImbalances = bEnabled;
}


//-----------------------------------------------------------------------------
// Purpose: Returns whether we are spewing vprof imbalances
//-----------------------------------------------------------------------------
bool CGCBase::GetVprofImbalances()
{
	return m_bDumpVprofImbalances;
}


//-----------------------------------------------------------------------------
// Purpose: Returns a steam ID for a user-provided input. Works with accountID,
//			steam account name, or steam ID.
//-----------------------------------------------------------------------------
CSteamID CGCBase::YieldingGuessSteamIDFromInput( const char *pchInput )
{
	AssertRunningJob();

	if( !pchInput )
	{
		EmitError( SPEW_CONSOLE, "Invalid NULL string passed to YieldingGuessSteamIDFromInput\n" );
		return CSteamID();
	}

	EUniverse localUniverse = m_pHost->GetUniverse();

	// Is it a 64 bit Steam ID?
	if ( pchInput[0] >= '0' && pchInput[0] <= '9' )
	{
		CSteamID steamID;
		steamID.SetFromString( pchInput, localUniverse );
		if ( steamID.IsValid() )
			return steamID;
	}

	// See if it's a profile link. If it is, clip the SteamID from it.
	const char *pszProfilePrepend = "steamcommunity.com/profiles/";
	int iInputLen = Q_strlen(pchInput);
	int iProfilePrependLen = Q_strlen(pszProfilePrepend);
	const char *pszFound = NULL;
	if ( (pszFound = Q_stristr( pchInput, pszProfilePrepend )) != NULL )
	{
		if ( iInputLen > ((pszFound + iProfilePrependLen) - pchInput) )
		{
			CSteamID steamID;
			steamID.SetFromString( (pszFound + iProfilePrependLen), localUniverse );
			if ( steamID.IsValid() )
				return steamID;
		}
	}

	// See if it's an id link.
	const char *pszIDPrepend = "steamcommunity.com/id/";
	int iIDPrependLen = Q_strlen(pszIDPrepend);
	if ( (pszFound = Q_stristr( pchInput, pszIDPrepend )) != NULL )
	{
		if ( iInputLen > ((pszFound + iIDPrependLen) - pchInput) )
		{
			char szMaxURL[512];
			Q_strncpy( szMaxURL, (pszFound + iIDPrependLen), sizeof(szMaxURL) );

			// Trim off a trailing slash
			int iURLLen = Q_strlen(szMaxURL);
			if ( szMaxURL[iURLLen-1] == '/' || pchInput[iURLLen-1] == '\\' )
			{
				szMaxURL[iURLLen-1] = '\0';
			}

			CUtlVector< CSteamID > vecIDs;
			if ( BYieldingLookupAccount( k_EFindAccountTypeURL, szMaxURL, &vecIDs ) )
			{
				// Should only ever find a single account for a URL
				if ( vecIDs.Count() == 1 )
					return vecIDs[0];
			}
		}
	}

	CGCMsg< MsgGCEmpty_t > msg( k_EGCMsgLookupAccountFromInput );
	msg.AddStrData( pchInput );
	msg.ExpectingReply( GJobCur().GetJobID() );
	if( !BSendSystemMessage( msg ) )
	{
		EmitError( SPEW_CONSOLE, "Unable to query GCHost in YieldingGuessSteamIDFromInput\n" );
		return CSteamID();
	}

	CGCMsg< MsgGCLookupAccountResponse > msgReply;
	if( !GJobCur().BYieldingWaitForMsg( &msgReply, k_EGCMsgGenericReply ) )
	{
		EmitError( SPEW_CONSOLE, "No response from GCHost in YieldingGuessSteamIDFromInput\n" );
		return CSteamID();
	}

	return CSteamID( msgReply.Body().m_ulSteamID );
}


//-----------------------------------------------------------------------------
// Purpose: Returns all matching Steam IDs for the specified query.
// Returns: true if a response was received from Steam. The list may still be
//			empty in that case.
//-----------------------------------------------------------------------------
bool CGCBase::BYieldingLookupAccount( EAccountFindType eFindType, const char *pchInput, CUtlVector< CSteamID > *prSteamIDs )
{
	if ( eFindType == k_EFindAccountTypeURL )
	{
		CSteamAPIRequest apiRequest( k_EHTTPMethodGET, "ISteamUser", "ResolveVanityURL", 1 );
		apiRequest.SetGETParamString( "vanityurl", pchInput );

		KeyValuesAD kvAPIResponse( "response" );
		CUtlString sWebApiErrMsg;
		EResult eResult = YieldingSendWebAPIRequest( apiRequest, kvAPIResponse, sWebApiErrMsg, false );
		if ( k_EResultOK != eResult )
		{
			// Emit an error on the less-common errors
			if ( k_EResultNoMatch != eResult )
			{
				EmitError( SPEW_GC, CFmtStr( "WebAPI error looking up vanity URL by GC.  %s\n", sWebApiErrMsg.String() ) );
			}

			return false;
		}

		prSteamIDs->AddToTail( CSteamID( kvAPIResponse->GetUint64( "steamid" ) ) );

		return true;
	}
	else
	{
		CProtoBufMsg< CMsgAMFindAccounts > msg( k_EGCMsgFindAccounts );
		msg.Body().set_search_type( eFindType );
		msg.Body().set_search_string( pchInput );
		msg.ExpectingReply( GJobCur().GetJobID() );

		if( !BSendSystemMessage( msg ) )
		{
			EmitError( SPEW_GC, "Unable to send GCMsgFindAccounts\n" );
			return false;
		}

		CProtoBufMsg< CMsgAMFindAccountsResponse > response;
		if( !GJobCur().BYieldingWaitForMsg( &response, k_EGCMsgGenericReply ) )
		{
			EmitError( SPEW_GC, "No response to GCMsgFindAccounts\n" );
			return false;
		}

		for( int i=0; i<response.Body().steam_id_size(); i++ )
		{
			prSteamIDs->AddToTail( CSteamID( response.Body().steam_id( i ) ) );
		}

		return true;
	}
}

GC_CON_COMMAND( gc_search_vanityurl, "Tests searching for an account by vanity URL" )
{
	CUtlVector< CSteamID > vecIDs;
	if ( GGCBase()->BYieldingLookupAccount( k_EFindAccountTypeURL, args[1], &vecIDs ) )
	{
		Msg( "Search success.\n" );
		FOR_EACH_VEC( vecIDs, i )
		{
			CSteamID result = vecIDs[i];
			Msg( "Result: %llu\n", result.ConvertToUint64() );
		}
	}
	else
	{
		Msg( "Search failure.\n" );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Dumps a summary of the GC's status
//-----------------------------------------------------------------------------
bool CGCBase::BYieldingRecordSupportAction( const CSteamID & actorID, const CSteamID & targetID, const char *pchData, const char *pchNote )
{
	CGCMsg< MsgGCRecordSupportAction_t > msgRecordSupportAction( k_EGCMsgRecordSupportAction );
	msgRecordSupportAction.Body().m_unAccountID = targetID.GetAccountID();
	msgRecordSupportAction.Body().m_unActorID = actorID.GetAccountID();
	msgRecordSupportAction.AddStrData( pchData );
	msgRecordSupportAction.AddStrData( pchNote );
	msgRecordSupportAction.ExpectingReply( GJobCur().GetJobID() );
	GGCBase()->BSendSystemMessage( msgRecordSupportAction );

	CGCMsg< MsgGCEmpty_t > msgReply;
	if( !GJobCur().BYieldingWaitForMsg( &msgReply, k_EGCMsgGenericReply ) )
	{
		EmitError( SPEW_GC, "No reply received to support action message\n" );
		return false;
	}
	else
	{
		return true;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Posts a steam alert to the alert alias for this GC's app.
//-----------------------------------------------------------------------------
void CGCBase::PostAlert( EAlertType eAlertType, bool bIsCritical, const char *pchAlertText, const CUtlVector< CUtlString > *pvecExtendedInfo, bool bAlsoSpew )
{
	CProtoBufMsg< CMsgNotifyWatchdog > msg( k_EGCMsgPostAlert );
	msg.Body().set_alert_type( eAlertType );
	msg.Body().set_critical( bIsCritical );

	if( !pvecExtendedInfo )
	{
		msg.Body().set_text( pchAlertText );
	}
	else
	{
		// put all the messages in one giant string and set that as the text

		// figure out how big "giant" is
		uint32 unSize = Q_strlen( pchAlertText ) + 2; // header + \n + null
		FOR_EACH_VEC( *pvecExtendedInfo, nLine )
		{
			unSize += pvecExtendedInfo->Element( nLine ).Length();
		}

		// walk the strings again to assemble the buffer
		CUtlBuffer bufMessage( 0, unSize, CUtlBuffer::TEXT_BUFFER );
		bufMessage.PutString( pchAlertText );
		bufMessage.PutString( "\n" );
		FOR_EACH_VEC( *pvecExtendedInfo, nLine )
		{
			bufMessage.PutString( pvecExtendedInfo->Element( nLine ).Get() );
		}

		msg.Body().set_text( (const char *)bufMessage.Base() );
	}

	if( bAlsoSpew )
	{
		EmitError( SPEW_GC, msg.Body().text().c_str() );
	}

	BSendSystemMessage( msg );
}


//-----------------------------------------------------------------------------
// Purpose: Fills the vector with all package IDs this account has a license to
//-----------------------------------------------------------------------------
bool CGCBase::BYieldingGetAccountLicenses( const CSteamID & steamID, CUtlVector< PackageLicense_t > & vecPackages )
{
	CProtoBufMsg< CMsgAMGetLicenses > msg( k_EGCMsgGetLicenses );
	msg.Body().set_steamid( steamID.ConvertToUint64() );
	msg.ExpectingReply( GJobCur().GetJobID() );
	if( !BSendSystemMessage( msg ) )
	{
		EmitWarning( SPEW_GC, SPEW_ALWAYS, "Unable to send GetAccountLicenses system message\n" );
		return false;
	}

	CProtoBufMsg< CMsgAMGetLicensesResponse > msgReply;
	if( !GJobCur().BYieldingWaitForMsg( &msgReply, k_EGCMsgGenericReply ) )
	{
		EmitWarning( SPEW_GC, SPEW_ALWAYS, "Timeout waiting for GetAccountLicenses reply\n" );
		return false;
	}

	if( msgReply.Body().result() != k_EResultOK )
	{
		EmitWarning( SPEW_GC, SPEW_ALWAYS, "GetAccountLicenses for %s failed with %d\n", steamID.Render(), msgReply.Body().result() );
		return false;
	}

	vecPackages.RemoveAll();
	vecPackages.EnsureCapacity( msgReply.Body().license_size() );

	for( int i=0; i<msgReply.Body().license_size(); i++ )
	{
		const CMsgPackageLicense &msgPackage = msgReply.Body().license( i );

		PackageLicense_t package;
		package.m_unPackageID = msgPackage.package_id();
		package.m_rtimeCreated = msgPackage.time_created();
		vecPackages.AddToTail( package );
	}

	return true;
}



//-----------------------------------------------------------------------------
// Purpose: Fills the vector with all package IDs this account has a license to
//-----------------------------------------------------------------------------
bool CGCBase::BYieldingAddFreeLicense( const CSteamID & steamID, uint32 unPackageID, uint32 unIPPublic, const char *pchStoreCountryCode )
{
	CProtoBufMsg< CMsgAMAddFreeLicense > msg( k_EGCMsgAddFreeLicense );
	msg.Body().set_steamid( steamID.ConvertToUint64() );
	msg.Body().set_packageid( unPackageID );
	if( unIPPublic )
		msg.Body().set_ip_public( unIPPublic );
	if( pchStoreCountryCode )
		msg.Body().set_store_country_code( pchStoreCountryCode );
	msg.ExpectingReply( GJobCur().GetJobID() );
	if( !BSendSystemMessage( msg ) )
	{
		EmitWarning( SPEW_GC, SPEW_ALWAYS, "Unable to send GetAccountLicenses system message\n" );
		return false;
	}

	CProtoBufMsg< CMsgAMAddFreeLicenseResponse > msgReply;
	if( !GJobCur().BYieldingWaitForMsg( &msgReply, k_EGCMsgAddFreeLicenseResponse ) )
	{
		EmitWarning( SPEW_GC, SPEW_ALWAYS, "Timeout waiting for GetAccountLicenses reply\n" );
		return false;
	}

	if( msgReply.Body().eresult() != k_EResultOK )
	{
		EmitWarning( SPEW_GC, SPEW_ALWAYS, "BYieldingAddFreeLicense for %s failed with %d\n", steamID.Render(), msgReply.Body().eresult() );
		return false;
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Gets data for an account
//-----------------------------------------------------------------------------
CAccountDetails *CGCBase::YieldingGetAccountDetails( const CSteamID & steamID )
{
	return m_AccountDetailsManager.YieldingGetAccountDetails( steamID );
}


//-----------------------------------------------------------------------------
// Purpose: Sends a message to the web API servers letting them know what the
//			methods and interfaces are for this GC.
//-----------------------------------------------------------------------------
bool CGCBase::BSendWebApiRegistration()
{
	// if we aren't initialized enough to have a GCHost, just skip this 
	// registration request. We'll register later in our init process.
	if( !m_pHost )
		return false;

	if( CGCWebAPIInterfaceMapRegistrar::VecInstance().Count() > 0 )
	{
		CGCMsg< MsgGCWebAPIRegisterInterfaces_t > msgWebRegistration( k_EGCMsgWebAPIRegisterInterfaces );
		msgWebRegistration.Body().m_cInterfaces = CGCWebAPIInterfaceMapRegistrar::VecInstance().Count();
		CUtlBuffer bufRegistrations;
		FOR_EACH_VEC( CGCWebAPIInterfaceMapRegistrar::VecInstance(), nInterface )
		{
			KeyValues *pkvInterface = CGCWebAPIInterfaceMapRegistrar::VecInstance()[ nInterface ]();
			Assert( pkvInterface );
			if( !pkvInterface )
				return false;

			KVPacker packer;
			packer.WriteAsBinary( pkvInterface, bufRegistrations );
			pkvInterface->deleteThis();
		}
		msgWebRegistration.AddVariableLenData( bufRegistrations.Base(), bufRegistrations.TellPut() );
		if( !BSendSystemMessage( msgWebRegistration ) )
			return false;
	}
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Dumps a summary of the GC's status
//-----------------------------------------------------------------------------
void CGCBase::Dump() const
{
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "GC Status for %d: path=%s\n", m_unAppID, m_sPath.Get() );
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tStartPlaying: waiting=%d, jobs running=%d of %d\n", m_llStartPlaying.Count(), m_nStartPlayingJobCount, cv_concurrent_start_playing_limit.GetInt() );
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tJobs: active=%d, yielding=%d\n", m_JobMgr.CountJobs(), m_JobMgr.CountYieldingJobs() );
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tSessions: user=%d, gameserver=%d\n", m_hashUserSessions.Count(), m_hashGSSessions.Count() );
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tCaches: %d (%d waiting to unload, %d currently loading)\n", m_mapSOCache.Count(), m_listCachesToUnload.Count(), m_rbtreeSOCachesBeingLoaded.Count() );
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tWriteback Queue: %d (oldest: %s)\n", m_vecCacheWritebacks.Count(), m_vecCacheWritebacks.Count() > 0 ? CRTime::Render( m_vecCacheWritebacks[0]->GetWritebackTime() ) : "none" );
	m_AccountDetailsManager.Dump();
}


//-----------------------------------------------------------------------------
// Purpose: Dumps a summary of the GC's status
//-----------------------------------------------------------------------------
const char *CGCBase::GetCDNURL() const
{
	if( m_sCDNURL.IsEmpty() )
	{
		switch( m_pHost->GetUniverse() )
		{
		case k_EUniverseDev:
		case k_EUniverseBeta:
			m_sCDNURL.Format( "http://cdntest.steampowered.com/apps/%d/", GetAppID() );
			break;
		case k_EUniversePublic:
		default:
			m_sCDNURL.Format( "http://media.steampowered.com/apps/%d/", GetAppID() );
			break;
		}
	}

	return m_sCDNURL.Get();
}


//-----------------------------------------------------------------------------
// Purpose: Prints an assert to the console
//-----------------------------------------------------------------------------
void CGCBase::AssertCallbackFunc( const char *pchFile, int nLine, const char *pchMessage )
{
	EmitError( SPEW_CONSOLE, "%s (%d): %s\n", V_GetFileName( pchFile ), nLine, pchMessage );
}


//-----------------------------------------------------------------------------
// Purpose: Claims all the memory for the GC
//-----------------------------------------------------------------------------
void CGCBase::Validate( CValidator &validator, const char *pchName )
{
	VPROF_BUDGET( "CGCBase::Validate", VPROF_BUDGETGROUP_STEAM );

	// these are INSIDE the function instead of outside so the interface 
	// doesn't change
#ifdef DBGFLAG_VALIDATE
	VALIDATE_SCOPE();

	// Validate the global message list
	g_theMessageList.Validate( validator, "g_theMessageList" );

	// Validate the network global memory pool
	g_MemPoolMsg.Validate( validator, "g_MemPoolMsg" );

	CNetPacketPool::ValidateGlobals( validator );

	CJobMgr::ValidateStatics( validator, "CJobMgr" );
	CJob::ValidateStatics( validator, "CJob" );
	ValidateTempTextBuffers( validator );

	ValidateObj( m_JobMgr );
	ValidateObj( m_sPath );

	ValidateObj( m_hashUserSessions );
	for( CGCUserSession **ppSession = m_hashUserSessions.PvRecordFirst(); ppSession != NULL; ppSession = m_hashUserSessions.PvRecordNext( ppSession ) )
	{

		ValidatePtr( *ppSession );
	}
	ValidateObj( m_hashGSSessions );
	for( CGCGSSession **ppSession = m_hashGSSessions.PvRecordFirst(); ppSession != NULL; ppSession = m_hashGSSessions.PvRecordNext( ppSession ) )
	{
		ValidatePtr( *ppSession );
	}

	// validate the SQL access layer
	CRecordBase::ValidateStatics( validator, "CRecordBase" );
	GSchemaFull().Validate( validator, "GSchemaFull" );
	CRecordInfo::ValidateStatics( validator, "CRecordInfo" );
	CSharedObject::ValidateStatics( validator );

	OnValidate( validator, pchName );
#endif // DBGFLAG_VALIDATE
}

EResult YieldingSendWebAPIRequest( CSteamAPIRequest &request, KeyValues *pKVResponse, CUtlString &errMsg, bool b200MeansSuccess )
{
	CHTTPResponse apiResponse;
	if ( !GGCBase()->BYieldingSendHTTPRequest( &request, &apiResponse ) )
	{
		errMsg.Format( "Did not get a response" );
		return k_EResultTimeout;
	}

	if ( k_EHTTPStatusCode200OK != apiResponse.GetStatusCode() )
	{
		errMsg.Format( "HTTP status code %d", apiResponse.GetStatusCode() );

		//		if ( k_EResultOK != pKVResponse->GetInt( "result", k_EResultFail ) )
		//		{
		//			EmitError( SPEW_GC, "Web call to %s failed with error %d: %s\n", 
		//					   request.GetURL(),
		//					   pKVResponse->GetInt( "error/errorcode", k_EResultFail ), 
		//					   pKVResponse->GetString( "error/errordesc" ) );
		//			return pKVResponse->GetInt( "error/errorcode", k_EResultFail );
		//		}

		return k_EResultFail;
	}

	if ( b200MeansSuccess )
	{
		return k_EResultOK;
	}

	pKVResponse->UsesEscapeSequences( true );
	if ( !pKVResponse->LoadFromBuffer( "webResponse", *apiResponse.GetBodyBuffer() ) )
	{
		errMsg.Format( "Failed to parse keyvalues result" );
		return k_EResultFail;
	}

	int result = pKVResponse->GetInt( "success", -1 );
	if ( result < 0 )
	{
		errMsg = "Reply missing result code";
		return k_EResultFail;
	}
	errMsg = pKVResponse->GetString( "message", "" );
	if ( result != k_EResultOK && errMsg.IsEmpty() )
	{
		errMsg = "(Unknown error)";
	}
	return (EResult)result;
}

} // namespace GCSDK



