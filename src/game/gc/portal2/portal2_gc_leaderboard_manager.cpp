//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: A big ole singleton to hold all sorts of portal2 leaderboard data on the GC
//
//=============================================================================
#include "cbase.h"

#include "portal2_gc_leaderboard_manager.h"
#include "gcsdk/gcleaderboardapi.h"
#include "keyvalues.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//-----------------------------------------------------------------------------
// Purpose: Bucketize all leaderboards 
//-----------------------------------------------------------------------------
class CGCJobBucketizeLeaderboards : public CGCGameBaseJob
{
public:
	CGCJobBucketizeLeaderboards( CGCGameBase *pGC ) : CGCGameBaseJob( pGC ) {}

	bool BYieldingRunGCJob();
};

bool CGCJobBucketizeLeaderboards::BYieldingRunGCJob()
{
	GPortal2LeaderboardManager()->OnJobStart();

	KeyValuesAD kvLeaderboards( "response" );
	if ( !Leaderboard_YieldingGetLeaderboardsForGame( &kvLeaderboards ) )
	{
		return false;
	}
	GPortal2LeaderboardManager()->InitLeaderboards( kvLeaderboards );

	GPortal2LeaderboardManager()->YieldingBucketizeLeaderboards();

	GPortal2LeaderboardManager()->OnJobFinish();

	return true;
}

CGCPortal2LeaderboardManager g_PortalLeaderboardManager;

CGCPortal2LeaderboardManager *GPortal2LeaderboardManager()
{
	return &g_PortalLeaderboardManager;
}


CGCPortal2LeaderboardManager::CGCPortal2LeaderboardManager() : m_unActiveLeaderboards(0),
																m_rtLastUpdate( 0 ),
																m_rtJobFinish(0)
{
}


CGCPortal2LeaderboardManager::~CGCPortal2LeaderboardManager()
{
	ClearLeaderboardData();
}


//-----------------------------------------------------------------------------
// Purpose: starts a settlement job is there isn't one running already
//-----------------------------------------------------------------------------
static JobID_t g_jobIDBucketizeLeadeboards = k_GIDNil;

void StartBucketizingLeaderboards()
{
	// do nothing if we're still running the last one
	if( GGCGameBase()->GetJobMgr().BJobExists( g_jobIDBucketizeLeadeboards ) )
		return;

	CGCJobBucketizeLeaderboards *pJob = new CGCJobBucketizeLeaderboards( GGCGameBase() );
	pJob->StartJob( NULL );
	g_jobIDBucketizeLeadeboards = pJob->GetJobID();
}


bool CGCPortal2LeaderboardManager::OnInit()
{
	m_rtLastUpdate = CRTime::RTime32TimeCur();

	StartBucketizingLeaderboards();

	return true;
}


void CGCPortal2LeaderboardManager::OnUninit()
{
	ClearLeaderboardData();
}


GCConVar cv_portal2_leaderboard_update_interval( "cv_portal2_leaderboard_update_interval", "1", 0, "A job that bucketizes Portal2 leaderbaords every N hour." );
bool CGCPortal2LeaderboardManager::OnMainLoopOncePerFrame( CLimitTimer &limitTimer )
{
	// Update SQL data every 10 minutes
	RTime32 rtMinTime = CRTime::RTime32DateAdd( m_rtLastUpdate, cv_portal2_leaderboard_update_interval.GetInt(), k_ETimeUnitHour );
	if ( rtMinTime < CRTime::RTime32TimeCur() )
	{
		m_rtLastUpdate = CRTime::RTime32TimeCur();

		StartBucketizingLeaderboards();
	}

	return true;
}


void CGCPortal2LeaderboardManager::Dump() const
{
	EmitInfo( SPEW_LEADERBOARD, SPEW_ALWAYS, LOG_ALWAYS, "CGCPortal2LeaderboardManager: Job start time: %s\n", CRTime::RTime32ToString( m_rtLastUpdate ) );
	EmitInfo( SPEW_LEADERBOARD, SPEW_ALWAYS, LOG_ALWAYS, "CGCPortal2LeaderboardManager: Job Finish time: %s\n", CRTime::RTime32ToString( m_rtJobFinish ) );
}


void CGCPortal2LeaderboardManager::OnJobStart()
{
}


void CGCPortal2LeaderboardManager::OnJobFinish()
{
	m_rtJobFinish = CRTime::RTime32TimeCur();
}


void CGCPortal2LeaderboardManager::InitLeaderboards( KeyValues *pKVLeaderboards )
{
	const uint8 unWorkingLeaderboard = m_unActiveLeaderboards ? 0 : 1;
	ClearLeaderboardData( unWorkingLeaderboard );

	const uint32 unLeaderboardCount = pKVLeaderboards->GetInt( "leaderBoardCount", 0 );
	if ( unLeaderboardCount > 0 )
	{
		m_leaderboards[ unWorkingLeaderboard ].EnsureCount( unLeaderboardCount );

		uint32 unValidLeaderboards = 0;
		for ( KeyValues *pSubKey = pKVLeaderboards->GetFirstTrueSubKey(); pSubKey != NULL; pSubKey = pSubKey->GetNextKey() )
		{
			const char* pLeaderboardName = pSubKey->GetName();
			// check if it's valid portal2 leaderboard
			if ( V_stristr( pLeaderboardName, "challenge_portals_" ) != NULL || V_stristr( pLeaderboardName, "challenge_besttime_" ) != NULL )
			{
				CLeaderboardBucketizer* pBucket = &m_leaderboards[ unWorkingLeaderboard ][ unValidLeaderboards ];

				const uint32 unLeaderboardID = pSubKey->GetInt( "leaderBoardID", 0 );
				const uint32 unNumEntries = pSubKey->GetInt( "leaderBoardEntries", 0 );
				pBucket->Init( unLeaderboardID, unNumEntries );

				m_leaderboardsByName[ unWorkingLeaderboard ][ pLeaderboardName ] = pBucket;

				++unValidLeaderboards;
			}
		}

		// remove extra allocation
		m_leaderboards[ unWorkingLeaderboard ].RemoveMultipleFromTail( unLeaderboardCount - unValidLeaderboards );
	}
}


GCConVar cv_portal2_leaderboard_num_query( "cv_portal2_leaderboard_num_query", "5000", 0, "Query this number of leaderboard entries from Steam to bucketize them." );
GCConVar cv_portal2_graph_data_discard_percent( "cv_portal2_graph_data_discard_percent", "0", 0, "Percentage of data that will be discarded from the global graph." );
void CGCPortal2LeaderboardManager::YieldingBucketizeLeaderboards()
{
	const uint8 unWorkingLeaderboard = m_unActiveLeaderboards ? 0 : 1;
	const uint32 unNumQuery = cv_portal2_leaderboard_num_query.GetInt();
	for ( int i=0; i<m_leaderboardsByName[unWorkingLeaderboard].GetNumStrings(); ++i )
	{
		const char* pLeaderboardName = m_leaderboardsByName[unWorkingLeaderboard].String( i );
		CLeaderboardBucketizer *pBucket = m_leaderboardsByName[unWorkingLeaderboard][i];

		const uint32 unLeaderboardID = pBucket->GetLeaderboardID();
		if ( unLeaderboardID == 0 )
		{
			EmitError( SPEW_LEADERBOARD, CFmtStr( "Failed to get leaderboard id for %s.", pLeaderboardName ) );
			continue;
		}

		float flDiscardPercent = (float)cv_portal2_graph_data_discard_percent.GetInt() / 100.f;
		const uint32 unNumEntries = pBucket->GetNumEntries() - flDiscardPercent * pBucket->GetNumEntries();

		// find min and max range
		{
			bool bIsPortalChallenge = (V_stristr( pLeaderboardName, "challenge_portals_" ) != NULL);
			const int32 nMaxScore = bIsPortalChallenge ? LEADERBOARD_MAX_PORTAL_COUNT : LEADERBOARD_MAX_COMPLETE_TIME;
			pBucket->SetRange( 0, nMaxScore );
		}

		for ( uint32 i=1; i<unNumEntries; i+= unNumQuery )
		{
			KeyValuesAD kvLeaderboardEntries( "response" );
			if ( !Leaderbaord_YieldingGetLeaderboardEntries( i, i + unNumQuery, NULL, unLeaderboardID, k_ELeaderboardDataRequestGlobal, &kvLeaderboardEntries ) )
			{
				EmitError( SPEW_LEADERBOARD, CFmtStr( "Failed to get leaderboard entries from [%d,%d] for %s.", i, i + unNumQuery, pLeaderboardName ) );
				continue;
			}

			pBucket->ProcessLeaderboardEntries( kvLeaderboardEntries );
		}
	}

	ClearLeaderboardData( m_unActiveLeaderboards );
	m_unActiveLeaderboards = unWorkingLeaderboard;
}


CLeaderboardBucketizer* CGCPortal2LeaderboardManager::GetBucketizedLeaderboard( const char* pLeaderboardName )
{
	UtlSymId_t index = m_leaderboardsByName[m_unActiveLeaderboards].Find( pLeaderboardName );
	if ( index != m_leaderboardsByName[m_unActiveLeaderboards].InvalidIndex() )
	{
		return m_leaderboardsByName[m_unActiveLeaderboards][index];
	}

	return NULL;
}


void CGCPortal2LeaderboardManager::ClearLeaderboardData()
{
	for ( uint8 i=0; i<2; ++i )
	{
		ClearLeaderboardData(i);
	}
}


void CGCPortal2LeaderboardManager::ClearLeaderboardData( uint8 i )
{
	m_leaderboards[i].Purge();
	m_leaderboardsByName[i].Purge();
}


//-----------------------------------------------------------------------------
// WEBAPIs for Portal2 leaderboard.
//-----------------------------------------------------------------------------
BEGIN_GCWEB_INTERFACE_BLOCK( IPortal2Leaderboards )

	DECLARE_GCWEBAPI_METHOD( "GetBucketizedData", 1, k_EHTTPMethodGET, "CPortal2LeaderboardJobGetBucketizedData", k_EWebApiPriv_None )
		REQUIRED_GCWEBAPI_PARAM( "leaderboardName", k_EWebApiParamTypeString, "The leaderboard name to fetch data for." );
	END_GCWEBAPI_METHOD()

END_GCWEB_INTERFACE_BLOCK( IPortal2Leaderboards )


	//-----------------------------------------------------------------------------
	// Purpose: WebAPI GetBucketizedData handler class
	//-----------------------------------------------------------------------------
class CPortal2LeaderboardJobGetBucketizedData : public CWebAPIJob
{
public:
	CPortal2LeaderboardJobGetBucketizedData( CGCGameBase *pGC ) : CWebAPIJob( pGC ) {}
	virtual ~CPortal2LeaderboardJobGetBucketizedData() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IPortal2Leaderboards", "GetBucketizedData" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGetContextsV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetContextsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );
};
REG_WEBAPI_JOB( CGCGameBase, CPortal2LeaderboardJobGetBucketizedData, "CPortal2LeaderboardJobGetBucketizedData", k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GetBucketizedData
//-----------------------------------------------------------------------------
GCConVar cv_portal2_leaderboard_webapi_expire( "cv_portal2_leaderboard_webapi_expire", "3600", 0, "Tells client to cache off response for Portal2 leaderbaords for N seconds" );
bool CPortal2LeaderboardJobGetBucketizedData::BYieldingHandleGetContextsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "bucketizedData" );
	pAPIResponse->SetExpirationSeconds( cv_portal2_leaderboard_webapi_expire.GetInt() );

	const char* pchLeaderboardName = pHTTPRequest->GetGETParamString( "leaderboardName", NULL );
	if ( !pchLeaderboardName )
		return false;

	CLeaderboardBucketizer *pBucketizer = GPortal2LeaderboardManager()->GetBucketizedLeaderboard( pchLeaderboardName );
	if ( pBucketizer )
	{
		const LeaderboardBuckets_t& buckets = pBucketizer->GetBuckets();

		pRoot->CreateChildObject( "bucketCount" )->SetInt32Value( buckets.Count() );
		pRoot->CreateChildObject( "min" )->SetInt32Value( pBucketizer->GetMin() );
		pRoot->CreateChildObject( "max" )->SetInt32Value( pBucketizer->GetMax() );
		pRoot->CreateChildObject( "numEntries" )->SetInt32Value( pBucketizer->GetNumEntries() );
		CWebAPIValues *pBuckets = pRoot->CreateChildArray( "buckets", "bucket" );

		// Iterate through the registered contexts and add them to the result set.
		for ( int i=0; i<buckets.Count(); i++ )
		{
			CWebAPIValues *pBucketEntry = pBuckets->AddChildObjectToArray();
			pBucketEntry->CreateChildObject( "playerCount" )->SetUInt64Value( buckets[i] );
		}
	}

	return true;
}
