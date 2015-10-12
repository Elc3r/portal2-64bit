//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Holds the CAccountDetails class.
//
//=============================================================================

#include "stdafx.h"
#include "accountdetails.h"
#include "rtime.h"

#include "memdbgon.h" // needs to be the last include in the file

namespace GCSDK
{
GCConVar cv_account_details_cache_time( "account_details_cache_time", "30" );
GCConVar cv_account_details_failure_cache_time( "account_details_failure_cache_time", "10" );

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CAccountDetails::CAccountDetails()
:	m_rtimeCached( CRTime::RTime32TimeCur() ),
	m_bValid( false ),
	m_bPublicProfile( false ),
	m_bVacBanned( false ),
	m_bCyberCafe( false ),
	m_bSchoolAccount( false ),
	m_bFreeTrialAccount( false ),
	m_bSubscribed( false ),
	m_bLowViolence( false ),
	m_bLimited( false ),
	m_bTrusted( false ),
	m_unPackage( 0 )
{
}


//-----------------------------------------------------------------------------
// Purpose: Initializes the structure with data from Steam
//-----------------------------------------------------------------------------
void CAccountDetails::Init( KeyValues *pkvDetails )
{
	m_bValid = true;
	m_sAccountName = pkvDetails->GetString( "accountName", "UNKNOWN" );
	m_sPersonaName = pkvDetails->GetString( "personaName", "" );
	m_bPublicProfile = pkvDetails->GetInt( "publicProfile", 0 ) != 0;
	m_bPublicInventory = pkvDetails->GetInt( "publicInventory", 0 ) != 0;
	m_bVacBanned = pkvDetails->GetInt( "vacBanned", 0 ) != 0;
	m_bCyberCafe = pkvDetails->GetInt( "cyberCafe", 0 ) != 0;
	m_bSchoolAccount = pkvDetails->GetInt( "schoolAccount", 0 ) != 0;
	m_bFreeTrialAccount = pkvDetails->GetInt( "freeTrialAccount", 0 ) != 0;
	m_bSubscribed = pkvDetails->GetInt( "subscribed", 0 ) != 0;
	m_bLowViolence = pkvDetails->GetInt( "lowViolence", 0 ) != 0;
	m_bLimited = pkvDetails->GetInt( "limited", 0 ) != 0;
	m_bTrusted = pkvDetails->GetInt( "trusted", 0 ) != 0;
	m_unPackage = pkvDetails->GetInt( "package", 0 );
}


//-----------------------------------------------------------------------------
// Purpose: Returns true if it's time to remove this entry from the cache
//-----------------------------------------------------------------------------
bool CAccountDetails::BIsExpired() const
{
	int nCacheSeconds = BIsValid() ? cv_account_details_cache_time.GetInt() : cv_account_details_failure_cache_time.GetInt();

	return m_rtimeCached + nCacheSeconds < CRTime::RTime32TimeCur();
}


//-----------------------------------------------------------------------------
// Purpose: Returns true if the account is free trial or the game is a demo (m_unPackage == 0)
//-----------------------------------------------------------------------------
GCConVar cv_force_not_demo( "cv_force_not_demo", "0" );
bool CAccountDetails::BIsFreeTrialAccountOrDemo() const
{
	return m_bFreeTrialAccount || ( m_unPackage == 0 && !cv_force_not_demo.GetBool() );
}


//-----------------------------------------------------------------------------
// Purpose: Reverts this to an invalid record
//-----------------------------------------------------------------------------
void CAccountDetails::Reset()
{
	m_bValid = false;
	m_rtimeCached = CRTime::RTime32TimeCur();
}


#ifdef DBGFLAG_VALIDATE
//-----------------------------------------------------------------------------
// Purpose: Claims all the memory for the AccountDetails object
//-----------------------------------------------------------------------------
void CAccountDetails::Validate( CValidator &validator, const char *pchName )
{
	VALIDATE_SCOPE();
	ValidateObj( m_sAccountName );
	ValidateObj( m_sPersonaName );
}
#endif // DBGFLAG_VALIDATE


//-----------------------------------------------------------------------------
// Purpose: Sends a message to Steam to get a CAccountDetails object
//-----------------------------------------------------------------------------
class CGCJobSendGetAccountDetailsRequest : public CGCJob
{
	CAccountDetailsManager *m_pManager;
	CSteamID m_SteamID;

public:
	CGCJobSendGetAccountDetailsRequest( CGCBase *pGC, CAccountDetailsManager *pManager, const CSteamID &steamID )
		: CGCJob( pGC ), m_pManager( pManager ), m_SteamID( steamID ) {}
	virtual bool BYieldingRunGCJob()
	{
		// Yield immediately to be sure that the calling job gets in the wakeup list
		BYield();

		CGCMsg< MsgGCGetAccountDetails_t > msg( k_EGCMsgGetAccountDetails );
		msg.Body().m_ulSteamID = m_SteamID.ConvertToUint64();
		msg.ExpectingReply( GJobCur().GetJobID() );
		CGCMsg< MsgGCEmpty_t > msgReply;

		// try to get the account details at most 2 times
		const int kMaxTries = 2;
		for ( int iTries = 0; iTries < kMaxTries; iTries++ )
		{
			if( !m_pGC->BSendSystemMessage( msg ) )
			{
				EmitWarning( SPEW_GC, 2, "Unable to send GetAccountDetails system message\n" );
				continue;
			}

			if( !BYieldingWaitForMsg( &msgReply, k_EGCMsgGenericReply ) )
			{
				EmitWarning( SPEW_GC, 2, "Timeout waiting for GetAccountDetails reply\n" );
				continue;
			}

			CAccountDetails *pAccount = m_pManager->m_hashAccountDetailsCache.PvRecordFind( m_SteamID.GetAccountID() );
			if ( NULL == pAccount )
			{
				pAccount = m_pManager->m_hashAccountDetailsCache.PvRecordInsert( m_SteamID.GetAccountID() );
			}
			else
			{
				// If the record isn't expired, why is it there?
				Assert( pAccount->BIsExpired() );
				pAccount->Reset();
			}

			if( !msgReply.CubVarData() )
			{
				// Steam replied that the account could not be loaded, either because it doesn't exist
				// or because it's too busy. Either way, cache the failure. We can try again when the 
				// cached record expires
				EmitInfo( SPEW_GC, 4, 4, "GetAccountDetails reply contained no additional data\n" );
			}
			else
			{
				CUtlBuffer bufReply( msgReply.PubVarData(), msgReply.CubVarData(), CUtlBuffer::READ_ONLY );
				KeyValuesAD pkvAccount( "account" );
				KVPacker packer;
				if( !packer.ReadAsBinary( pkvAccount, bufReply ) )
				{
					EmitError( SPEW_GC, "Unable to parse KeyValues GetAccountDetails reply\n" );
					continue;
				}

				pAccount->Init( pkvAccount );
			}

			// We got a response, so we shouldn't try again
			break;
		}

		m_pManager->WakeWaitingJobs( m_SteamID );
		return true;
	}
};


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CAccountDetailsManager::CAccountDetailsManager()
	: m_hashAccountDetailsCache( k_nAccountDetailsRunInterval / k_cMicroSecPerShellFrame )
{
	m_hashAccountDetailsCache.Init( k_cAccountDetailsInit, k_cBucketAccountDetails );
}


//-----------------------------------------------------------------------------
// Purpose: Gets a CAccountDetails object
//-----------------------------------------------------------------------------
CAccountDetails *CAccountDetailsManager::YieldingGetAccountDetails( const CSteamID &steamID )
{
	AssertRunningJob();
	if( !steamID.IsValid() || !steamID.BIndividualAccount() )
		return NULL;

	// Check the local cache
	CAccountDetails *pAccountDetails = NULL;
	if ( BFindInLocalCache( steamID, &pAccountDetails ) )
		return pAccountDetails; 
		
	// Not in the local cache, ask Steam
	int iMapIndex = m_mapQueuedRequests.Find( steamID );
	if ( !m_mapQueuedRequests.IsValidIndex( iMapIndex ) )
	{
		iMapIndex = m_mapQueuedRequests.Insert( steamID );
		CGCJobSendGetAccountDetailsRequest *pJob = new CGCJobSendGetAccountDetailsRequest( GGCBase(), this, steamID );
		pJob->StartJob( NULL );
	}

	m_mapQueuedRequests[iMapIndex].AddToTail( GJobCur().GetJobID() );
	GJobCur().BYieldingWaitForWorkItem();
	
	// Check again, if it's not there then it's not there
	BFindInLocalCache( steamID, &pAccountDetails );
	return pAccountDetails;
}


//-----------------------------------------------------------------------------
// Purpose: Finds an AccountDetails object in the local cache. Returns true
//	if it was found, false if it should be checked remotely
//-----------------------------------------------------------------------------
bool CAccountDetailsManager::BFindInLocalCache( const CSteamID &steamID, CAccountDetails **ppAccount )
{
	CAccountDetails *pAccountLocal = m_hashAccountDetailsCache.PvRecordFind( steamID.GetAccountID() );
	if( NULL == pAccountLocal || pAccountLocal->BIsExpired() )
		return false;

	*ppAccount = pAccountLocal->BIsValid() ? pAccountLocal : NULL;
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Wakes any jobs waiting on this result
//-----------------------------------------------------------------------------
void CAccountDetailsManager::WakeWaitingJobs( const CSteamID &steamID )
{
	int iMapIndex = m_mapQueuedRequests.Find( steamID );
	if ( !m_mapQueuedRequests.IsValidIndex( iMapIndex ) )
		return; 

	CCopyableUtlVector<JobID_t> &vecJobsWaiting = m_mapQueuedRequests[iMapIndex];
	FOR_EACH_VEC( vecJobsWaiting, i )
	{
		GGCBase()->GetJobMgr().BRouteWorkItemCompletedDelayed( vecJobsWaiting[i], false );
	}
	m_mapQueuedRequests.RemoveAt( iMapIndex );
}


//-----------------------------------------------------------------------------
// Purpose: Purges old data from the cache. Returns true if there is more
//	work to do
//-----------------------------------------------------------------------------
bool CAccountDetailsManager::BExpireAccountDetails( CLimitTimer &limitTimer )
{
	VPROF_BUDGET( "Expire account details", VPROF_BUDGETGROUP_STEAM );

	for ( CAccountDetails *pDetails = m_hashAccountDetailsCache.PvRecordRun(); NULL != pDetails; pDetails = m_hashAccountDetailsCache.PvRecordRun() )
	{
		if ( pDetails->BIsExpired() )
		{
			m_hashAccountDetailsCache.Remove( pDetails );
		}

		if ( limitTimer.BLimitReached() )
			return true;
	}

	return false;
}


//-----------------------------------------------------------------------------
// Purpose: Prints status
//-----------------------------------------------------------------------------
void CAccountDetailsManager::Dump() const
{
	int nRequestsInFlight = 0;
	FOR_EACH_MAP_FAST( m_mapQueuedRequests, iMap )
	{
		nRequestsInFlight += m_mapQueuedRequests[iMap].Count();
	}

	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tAccount Details: %d cached, %d requests in flight\n", m_hashAccountDetailsCache.Count(), nRequestsInFlight );
}


} // namespace GCSDK
