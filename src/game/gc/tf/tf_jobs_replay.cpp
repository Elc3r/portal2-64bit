//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "tf_gc.h"
#include "rtime.h"

#include "tf_gcschema.h"
#include "econ/econ_assetapi_context.h"
#include "gcsdk/accountdetails.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;


// -------------------------------------------------------------------------

GCConVar cv_replay_contest_expiration( "cv_replay_contest_expiration", "2011-05-21 00:00:00" );
GCConVar cv_replay_contest_judging_expiration( "cv_replay_contest_judging_expiration", "2011-05-27 00:00:00" );
GCConVar cv_replay_contest_max_votes_per_user( "cv_replay_contest_max_votes_per_user", "100" );
GCConVar cv_replay_contest_max_flags_per_user( "cv_replay_contest_max_flags_per_user", "100" );
GCConVar cv_replay_contest_max_times_flagged_voter( "cv_replay_contest_max_times_flagged_voter", "1000" );

// -------------------------------------------------------------------------

GC_CON_COMMAND( gc_award_saxxy, "<true/false to broadcast message> <category> <steamID1> ... <steamIDn>\n\t - Gives the specified accounts a Saxxy Award." )
{
	if ( !BCheckArgs( 3, args, gc_award_saxxy_command ) )
		return;

	static const uint32 kItemDef_SaxxyAward = 423;
	static const CEconItemAttributeDefinition *pAttribAwardCategory = GEconManager()->GetItemSchema()->GetAttributeDefinitionByName( "saxxy award category" );
	static const CEconItemAttributeDefinition *pAttribDate = GEconManager()->GetItemSchema()->GetAttributeDefinitionByName( "event date" );

	if ( pAttribAwardCategory == NULL || pAttribDate == NULL )
	{
		EmitError( SPEW_GC, "Could not find appropriate attributes for saxxy award.\n" );
		return;
	}

	bool bBroadcastMessage = !Q_stricmp( "true", args[1] );

	uint32 unCategory = atoi( args[2] );

	// gather player ids
	CUtlVector< CSteamID > vecPlayerIDs;
	for ( int i = 3; i < args.ArgC(); ++i )
	{
		const char *pPlayerIdentifier = args[i];
		CSteamID playerID = GGCGameBase()->YieldingGuessSteamIDFromInput( pPlayerIdentifier );
		if ( !playerID.IsValid() )
		{
			EmitError( SPEW_CONSOLE, "Invalid AccountID: %s\n", pPlayerIdentifier );
			return;
		}
		if ( playerID.GetEUniverse() != GGCHost()->GetUniverse() )
		{
			EmitError( SPEW_GC, "Wrong universe for Steam ID.\n" );
			return;
		}
		vecPlayerIDs.AddToTail( playerID );
	}

	GCSDK::CProtoBufMsg< CMsgSaxxyAwarded > *pMessageToBroadcast = new GCSDK::CProtoBufMsg< CMsgSaxxyAwarded >( k_EMsgGCSaxxy_Awarded );
	pMessageToBroadcast->Body().set_category( unCategory );

	// now add
	FOR_EACH_VEC( vecPlayerIDs, i )
	{
		const CSteamID &playerID = vecPlayerIDs[i];

		CGCSharedObjectCache *pSOCache = GGCTF()->YieldingGetLockedSOCache( playerID );
		if( !pSOCache )
		{
			EmitError( SPEW_GC, "Could not load inventory for %s.\n", playerID.Render() );
			return;
		}

		CEconItem *pItem = GEconManager()->GetItemFactory().CreateSpecificItem( pSOCache, kItemDef_SaxxyAward );
		if ( pItem )
		{
			// Set the category
			pItem->AddOrSetCustomIntAttribute( pAttribAwardCategory->GetDefinitionIndex(), unCategory );

			// Set the date
			pItem->AddOrSetCustomIntAttribute( pAttribDate->GetDefinitionIndex(), CRTime::RTime32TimeCur() );

			// record that this item came from the support tool
			pItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_SUPPORT ) );
			pItem->SetOrigin( kEconItemOrigin_SupportGranted );

			// add it to the DB
			if ( !YieldingAddItemToDatabase( pItem, playerID, k_EItemActionManualCreate, 0 ) )
			{
				delete pItem;
				EmitError( SPEW_GC, "Could not add saxxy award for '%s' to the database.\n", playerID.Render() );
			}
			else
			{
				ADDOBJECT( pSOCache, pItem );
				CAccountDetails *pAccountDetails = GGCBase()->YieldingGetAccountDetails( playerID );
				if ( pAccountDetails )
				{
					pMessageToBroadcast->Body().add_winner_names( pAccountDetails->GetPersonaName() );
					EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, " -> Granted saxxy award to: %s (%s aka %s).\n", playerID.Render(), pAccountDetails->GetAccountName(), pAccountDetails->GetPersonaName() );
				}
				else
				{
					EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, " -> Granted saxxy award to: %s, but could not get account details!\n", playerID.Render() );
				}
			}
		}

		GGCGameBase()->UnlockSteamID( playerID );
	}

	if ( bBroadcastMessage )
	{
		GGCGameBase()->BroadcastMsgToAllUserClients( pMessageToBroadcast, 60 );
	}	
	else
	{
		delete pMessageToBroadcast;
	}
}

// -------------------------------------------------------------------------

class CGC_Replay_SubmitContestEntry : public CGCTFJob
{
public:
	CGC_Replay_SubmitContestEntry( CGCTF *pGC ) : CGCTFJob( pGC ) { }

	bool BSendResponse( const CSteamID &steamID, bool bSuccess )
	{
		GCSDK::CProtoBufMsg< CMsgReplaySubmitContestEntryResponse > msg_response( k_EMsgGCReplay_SubmitContestEntryResponse );
		msg_response.Body().set_success( bSuccess );
		m_pGCTF->BSendGCMsgToClient( steamID, msg_response );
		return true;
	}

	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg< CMsgReplaySubmitContestEntry > msg( pNetPacket );
		CSteamID steamID( msg.Hdr().client_steam_id() );

		CTFUserSession *pUserSession = m_pGCTF->FindTFUserSession( steamID );
		if ( pUserSession == NULL )
		{
			return true;
		}

		// don't accept entries if the contest is over
		CRTime now;
		now.SetToCurrentTime();
		now.SetToGMT( true );

		CRTime deadline = CRTime::RTime32FromString( cv_replay_contest_expiration.GetString() );
		deadline.SetToGMT( true );
		if ( now > deadline )
		{
			return BSendResponse( steamID, false );
		}

		CUtlString videoID;

		// find parameter start
		static const char *kParameterStart = "?";
		static const uint32 kParameterStartLen = strlen( kParameterStart );
		const char *pParameterStart = strstr( msg.Body().youtube_url().c_str(), kParameterStart );
		if ( pParameterStart == NULL )
			return BSendResponse( steamID, false );
		pParameterStart += kParameterStartLen;

		// find video id
		static const char *kStart = "v=";
		static const uint32 kStartLen = strlen( kStart );
		const char *pStart = strstr( pParameterStart, kStart );
		if ( pStart == NULL )
			return BSendResponse( steamID, false );
		pStart += kStartLen;

		// find end
		static const char *kEnd = "&";
		static const uint32 kEndLen = strlen( kEnd );
		const char *pEnd = strstr( pStart, kEnd );
		if ( pEnd != NULL )
		{
			videoID.SetDirect( pStart, pEnd - pStart );			
		}
		else
		{
			videoID = pStart;
		}

		// insert record
		CSchReplayContestYouTubeVideos entry;
		entry.m_unAccountID = steamID.GetAccountID();
		entry.m_RTime32Stamp = CRTime::RTime32TimeCur();
		entry.m_usCategory = msg.Body().category();
		entry.m_unNumRatings = 0;
		entry.m_unNumPositiveRatings = 0;
		entry.m_unNumTimesFlagged = 0;
		entry.m_usActive = 1;
		WRITE_VAR_CHAR_FIELD( entry, m_youTubeVideoID, videoID.Get() );

		GCSDK::CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( "ReplayContestEntry" );

		// deactivate the old record if any
		static const char *pchQuery = "UPDATE ReplayContestYouTubeVideos SET Active = 0 WHERE AccountID = ? AND Active = 1 AND Category = ?";
		sqlAccess.AddBindParam( entry.m_unAccountID );
		sqlAccess.AddBindParam( entry.m_usCategory );
		sqlAccess.BYieldingExecute( "CJobWG_HasRelatedVideosInSession", pchQuery );

		// insert the new record
		sqlAccess.BYieldingInsertRecord( &entry );

		if ( !sqlAccess.BCommitTransaction() )
		{
			EmitError( SPEW_GC, "Unable to insert replay contest entry for %s into database.\n", steamID.Render() );
			return BSendResponse( steamID, false );
		}

		return BSendResponse( steamID, true );
	}
};
GC_REG_JOB( CGCTF, CGC_Replay_SubmitContestEntry, "CGC_Replay_SubmitContestEntry", k_EMsgGCReplay_SubmitContestEntry, GCSDK::k_EServerTypeGC );

// -----------------------------------------------------------------------------
// Purpose: Returns true/false if there are more videos associated with the session id
// -----------------------------------------------------------------------------
class CJobWG_HasRelatedVideosInSession : public CGCWGTFJob
{
public:
	CJobWG_HasRelatedVideosInSession( CGCTF *pGC ) : CGCWGTFJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
	{
		uint64 ulTxnID = pkvRequest->GetUint64( "sessionID", 0 );
		if ( ulTxnID == 0 )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "HasRelatedVideosInSession was missing session_id param" ), k_EResultInvalidParam );
			return true;
		}

		static const char *pchQuery = "SELECT COUNT(*) FROM ReplayYouTubeVideos WHERE SessionID = ?";

		int nNumVideos = 0;
		CSQLAccess sqlAccess;
		sqlAccess.AddBindParam( ulTxnID );
		if( !sqlAccess.BYieldingExecuteScalarInt( "CJobWG_HasRelatedVideosInSession", pchQuery, &nNumVideos ) )
		{
			EmitError( SPEW_GC, "Unable to read number of related videos\n" );
			return false;
		}

		nNumVideos = max( 0, nNumVideos - 1 );
		pkvResponse->SetInt( "num_related_videos", nNumVideos );

		return true;
	}

};
DECLARE_GCWG_JOB( CGCTF, CJobWG_HasRelatedVideosInSession, "HasRelatedVideosInSession", k_EGCWebApiPriv_None )
	REQUIRED_GCWG_PARAM( "sessionID", "The session/match id to see if there are more videos in the match" )
END_DECLARE_GCWG_JOB( CJobWG_HasRelatedVideosInSession );

static void ReplayContestData_BuildKey( CUtlString &key, const CSteamID &steamID )
{
	key.Format( "ReplayContestVoting_%d", steamID.GetAccountID() );
}

static bool ReplayContestData_BYieldingGetForUser( CGCBase *pGC, const CSteamID &steamID, CReplayCachedContestData &data )
{
	// build key
	CUtlString key;
	ReplayContestData_BuildKey( key, steamID );
	// get results
	return pGC->BYieldingMemcachedGet( key.Get(), data );
}

static bool ReplayContestData_BYieldingUpdateForUser( CGCBase *pGC, const CSteamID &steamID, const CReplayCachedContestData &data )
{
	// build key
	CUtlString key;
	ReplayContestData_BuildKey( key, steamID );
	return pGC->BMemcachedSet( key.Get(), data );
}

static bool ReplayContest_HasJudgingDeadlinePassed()
{
	CRTime now;
	now.SetToCurrentTime();
	now.SetToGMT( true );

	CRTime deadline = CRTime::RTime32FromString( cv_replay_contest_judging_expiration.GetString() );
	deadline.SetToGMT( true );
	return now > deadline;
}

static void ReplayContest_PopulateVideoData( KeyValues *pKVVideos, const CSchReplayContestYouTubeVideos &video, bool bForSupport )
{
	KeyValues *pkvVideo = pKVVideos->FindKey( CFmtStr( "%d", video.m_unEntryID ), true );
	pkvVideo->SetInt( "entryID", video.m_unEntryID );
	pkvVideo->SetInt( "accountID", video.m_unAccountID );
	pkvVideo->SetInt( "timestamp", video.m_RTime32Stamp );
	const char *pYouTubeVideoID = READ_VAR_CHAR_FIELD( video, m_youTubeVideoID );
	pkvVideo->SetString( "videoID", pYouTubeVideoID );
	if ( bForSupport )
	{
		pkvVideo->SetInt( "numTimesFlagged", video.m_unNumTimesFlagged );
		pkvVideo->SetInt( "numRatings", video.m_unNumRatings );
		pkvVideo->SetInt( "numPositiveRatings", video.m_unNumPositiveRatings );
	}
}

// -----------------------------------------------------------------------------
// Purpose: Returns a random set of videos to vote on
// -----------------------------------------------------------------------------
class CJobWG_ReplayContest_GetRandomVideoSet : public CGCWGTFJob
{
public:
	CJobWG_ReplayContest_GetRandomVideoSet( CGCTF *pGC ) : CGCWGTFJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
	{
		CSteamID actorID( pkvRequest->GetUint64( "token/steamid" ) );

		CUtlVector<CSchReplayContestYouTubeVideos> vecEntries;
		CSQLAccess sqlAccess;
		static const char *pchQuery = "SELECT TOP 2 AccountID, [TimeStamp], YouTubeVideoID, EntryID FROM ReplayContestYouTubeVideos WHERE Active = 1 AND Category = ? AND NumTimesFlagged <= ? ORDER BY NEWID()";
		sqlAccess.AddBindParam( pkvRequest->GetInt( "category", 0 ) );
		sqlAccess.AddBindParam( cv_replay_contest_max_times_flagged_voter.GetInt() );

		if ( !sqlAccess.BYieldingReadRecordsWithQuery( &vecEntries, pchQuery, CSET_4_COL( CSchReplayContestYouTubeVideos, k_iField_unAccountID, k_iField_RTime32Stamp, k_iField_youTubeVideoID, k_iField_unEntryID ) ) )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_GetRandomVideoSet unable to find videos" ), k_EResultFail );
			return true;
		}

		if ( vecEntries.Count() != 2 )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_GetRandomVideoSet unable to find enough videos in category" ), k_EResultFail );
			return true;
		}
		
		// retrieve contest data from memcached
		CReplayCachedContestData data;
		if ( !ReplayContestData_BYieldingGetForUser( m_pGC, actorID, data ) )
		{
			data.set_timestamp( CRTime::RTime32TimeCur() );
			data.set_num_votes_last_day( 0 );
			data.set_num_flags_last_day( 0 );
		}
		else
		{
			data.clear_video_entry_ids();
		}		

		KeyValues *pKVVideos = pkvResponse->FindKey( "videos", true );
		FOR_EACH_VEC( vecEntries, i )
		{
			ReplayContest_PopulateVideoData( pKVVideos, vecEntries[i], false );
			data.add_video_entry_ids( vecEntries[i].m_unEntryID );
		}

		// update memcached
		ReplayContestData_BYieldingUpdateForUser( m_pGC, actorID, data );

		return true;
	}
};
DECLARE_GCWG_JOB( CGCTF, CJobWG_ReplayContest_GetRandomVideoSet, "ReplayContest_GetRandomVideoSet", k_EGCWebApiPriv_Approved )
REQUIRED_GCWG_PARAM( "category", "Contest category" )
END_DECLARE_GCWG_JOB( CJobWG_ReplayContest_GetRandomVideoSet );

// -----------------------------------------------------------------------------
// Purpose: Returns the top 10 videos in a category
// -----------------------------------------------------------------------------
class CJobWG_ReplayContest_GetTopVideos : public CGCWGTFJob
{
public:
	CJobWG_ReplayContest_GetTopVideos( CGCTF *pGC ) : CGCWGTFJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
	{
		CSteamID actorID( pkvRequest->GetUint64( "token/steamid" ) );

		CUtlVector<CSchReplayContestYouTubeVideos> vecEntries;
		CSQLAccess sqlAccess;
		CFmtStr1024 query( "SELECT TOP %d AccountID, [TimeStamp], YouTubeVideoID, EntryID, NumRatings, NumPositiveRatings, NumTimesFlagged FROM ReplayContestYouTubeVideos WHERE Active = 1 AND Category = %d AND NumTimesFlagged <= %d ORDER BY CAST( NumPositiveRatings AS Float)/CAST(NumRatings AS FLOAT) DESC", 
							min( pkvRequest->GetInt( "numvideos", 10 ), 100 ),
							pkvRequest->GetInt( "category", 0 ),
							cv_replay_contest_max_times_flagged_voter.GetInt() );

		if ( !sqlAccess.BYieldingReadRecordsWithQuery( &vecEntries, query.Access(), CSET_7_COL( CSchReplayContestYouTubeVideos, k_iField_unAccountID, k_iField_RTime32Stamp, k_iField_youTubeVideoID, k_iField_unEntryID, k_iField_unNumRatings, k_iField_unNumPositiveRatings, k_iField_unNumTimesFlagged ) ) )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "CJobWG_ReplayContest_GetTopVideos unable to find videos" ), k_EResultFail );
			return true;
		}		

		KeyValues *pKVVideos = pkvResponse->FindKey( "videos", true );
		FOR_EACH_VEC( vecEntries, i )
		{
			ReplayContest_PopulateVideoData( pKVVideos, vecEntries[i], true );
		}

		return true;
	}
};
DECLARE_GCWG_JOB( CGCTF, CJobWG_ReplayContest_GetTopVideos, "ReplayContest_GetTopVideos", k_EGCWebApiPriv_Approved )
	REQUIRED_GCWG_PARAM( "numvideos", "Number of videos to display" )
	REQUIRED_GCWG_PARAM( "category", "Contest category" )
END_DECLARE_GCWG_JOB( CJobWG_ReplayContest_GetTopVideos );

// -----------------------------------------------------------------------------
// Purpose: 
// -----------------------------------------------------------------------------
class CJobWG_ReplayContest_Vote : public CGCWGTFJob
{
public:
	CJobWG_ReplayContest_Vote( CGCTF *pGC ) : CGCWGTFJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
	{
		CSteamID actorID( pkvRequest->GetUint64( "token/steamid" ) );

		// don't accept judgments after a certain date
		if ( ReplayContest_HasJudgingDeadlinePassed() )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_Vote judgement deadline has passed" ), k_EResultAccessDenied );
			return true;
		}

		CReplayCachedContestData data;
		if ( !ReplayContestData_BYieldingGetForUser( m_pGC, actorID, data ) )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_Vote user has no stored contest data and so cannot vote" ), k_EResultInvalidParam );
			return true;
		}

		// should expire their voting period?
		RTime32 rtExpire = CRTime::RTime32DateAdd( data.timestamp(), 1, k_ETimeUnitDay ); 
		RTime32 rtNow = CRTime::RTime32TimeCur();
		if ( rtExpire <= rtNow )
		{
			data.set_timestamp( rtNow );
			data.set_num_votes_last_day( 0 );
			data.set_num_flags_last_day( 0 );
		}

		// voted too often in the last day?
		if ( data.num_votes_last_day() > (uint32)cv_replay_contest_max_votes_per_user.GetInt() )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_Vote user has voted too many times in the last 24 hours" ), k_EResultIgnored );
			return true;
		}

		// retrieve required parameters
		uint32 unEntryWinner = pkvRequest->GetInt( "entryID", 0 );
		if ( unEntryWinner == 0 )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_Vote entryID is invalid" ), k_EResultInvalidParam );
			return true;
		}

		static const char *pchQuery_Winner = "UPDATE ReplayContestYouTubeVideos SET NumRatings = ( NumRatings + 1 ), NumPositiveRatings = ( NumPositiveRatings + 1 ) WHERE EntryID = ?";
		static const char *pchQuery_Loser  = "UPDATE ReplayContestYouTubeVideos SET NumRatings = ( NumRatings + 1 ) WHERE EntryID = ?";
		
		bool bHasWinner = false;
		CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( "ReplayContestVote" );
		for ( int i = 0; i < data.video_entry_ids_size(); ++i )
		{
			uint32 unEntryID = data.video_entry_ids( i );
			bool bIsWinner = unEntryID == unEntryWinner;
			bHasWinner |= bIsWinner;
			const char *pchQuery = bIsWinner ? pchQuery_Winner : pchQuery_Loser;
			sqlAccess.AddBindParam( unEntryID );
			sqlAccess.BYieldingExecute( "ReplayContestVote", pchQuery );
		}

		// validate at the entry was in the list of stored entries
		if ( !bHasWinner )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_Vote stale vote" ), k_EResultAccessDenied );
			sqlAccess.RollbackTransaction();
			return true;
		}

		// add audit
		CSchReplayContestVotes vote;
		vote.m_unAccountID = actorID.GetAccountID();
		vote.m_unEntryID = unEntryWinner;
		vote.m_RTime32Stamp = CRTime::RTime32TimeCur();
		if ( !sqlAccess.BYieldingInsertRecord( &vote ) )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_Vote unable to insert vote into database" ), k_EResultAccessDenied );
			return true;
		}
		
		if ( !sqlAccess.BCommitTransaction() )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_Vote unable to write vote to database" ), k_EResultFail );
			return true;
		}

		// update
		data.clear_video_entry_ids();
		data.set_num_votes_last_day( data.num_votes_last_day() + 1 );
		ReplayContestData_BYieldingUpdateForUser( m_pGC, actorID, data );

		return true;
	}
};
DECLARE_GCWG_JOB( CGCTF, CJobWG_ReplayContest_Vote, "ReplayContest_Vote", k_EGCWebApiPriv_Approved )
	REQUIRED_GCWG_PARAM( "entryID", "Entry ID of the winner" )
END_DECLARE_GCWG_JOB( CJobWG_ReplayContest_Vote );

// -----------------------------------------------------------------------------
// Purpose: 
// -----------------------------------------------------------------------------
class CJobWG_ReplayContest_Flag : public CGCWGTFJob
{
public:
	CJobWG_ReplayContest_Flag( CGCTF *pGC ) : CGCWGTFJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
	{
		CSteamID actorID( pkvRequest->GetUint64( "token/steamid" ) );

		// don't accept judgments after a certain date
		if ( ReplayContest_HasJudgingDeadlinePassed() )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_Flag judgment deadline has passed" ), k_EResultAccessDenied );
			return true;
		}

		CReplayCachedContestData data;
		if ( !ReplayContestData_BYieldingGetForUser( m_pGC, actorID, data ) )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_Flag user has no stored contest data and so cannot flag" ), k_EResultInvalidParam );
			return true;
		}
				
		// flagged too often in the last day?
		if ( data.num_flags_last_day() > (uint32)cv_replay_contest_max_flags_per_user.GetInt() )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_Flag user has flagged videos too many times in the last 24 hours" ), k_EResultIgnored );
			return true;
		}

		// retrieve required parameters
		uint32 unFlaggedEntryID = pkvRequest->GetInt( "entryID", 0 );
		if ( unFlaggedEntryID == 0 )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_Flag entryID is invalid" ), k_EResultInvalidParam );
			return true;
		}

		static const char *pchQuery  = "UPDATE ReplayContestYouTubeVideos SET NumTimesFlagged = ( NumTimesFlagged + 1 ) WHERE EntryID = ?";

		bool bHasEntry = false;
		CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( "ReplayContestFlag" );
		for ( int i = 0; i < data.video_entry_ids_size(); ++i )
		{
			uint32 unEntryID = data.video_entry_ids( i );
			if ( unFlaggedEntryID == unEntryID )
			{
				// "clear"
				data.set_video_entry_ids( i, 0 );
				bHasEntry = true;
				sqlAccess.AddBindParam( unEntryID );
				sqlAccess.BYieldingExecute( "ReplayContestFlag", pchQuery );
				break;
			}
		}

		// validate at the entry was in the list of stored entries
		if ( !bHasEntry )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_Flag stale flag request" ), k_EResultAccessDenied );
			sqlAccess.RollbackTransaction();
			return true;
		}

		// add audit
		CSchReplayContestFlags flag;
		flag.m_unAccountID = actorID.GetAccountID();
		flag.m_unEntryID = unFlaggedEntryID;
		flag.m_RTime32Stamp = CRTime::RTime32TimeCur();
		if ( !sqlAccess.BYieldingInsertRecord( &flag ) )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_Flag unable to insert flag into database" ), k_EResultAccessDenied );
			return true;
		}

		if ( !sqlAccess.BCommitTransaction() )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_Flag unable to write flag to database" ), k_EResultFail );
			return true;
		}

		// update
		data.set_num_flags_last_day( data.num_flags_last_day() + 1 );
		ReplayContestData_BYieldingUpdateForUser( m_pGC, actorID, data );

		return true;
	}
};
DECLARE_GCWG_JOB( CGCTF, CJobWG_ReplayContest_Flag, "ReplayContest_Flag", k_EGCWebApiPriv_Approved )
	REQUIRED_GCWG_PARAM( "entryID", "Entry ID of the video to flag" )
END_DECLARE_GCWG_JOB( CJobWG_ReplayContest_Flag );

// -----------------------------------------------------------------------------
// Purpose: 
// -----------------------------------------------------------------------------
class CJobWG_ReplayContest_GetFlaggedEntries : public CGCWGTFJob
{
public:
	CJobWG_ReplayContest_GetFlaggedEntries( CGCTF *pGC ) : CGCWGTFJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
	{
		static const char *pchWhereClause = "Active = 1 AND Category = ? AND NumTimesFlagged <= ?";

		const int kMaxNumTimesFlagged = max( pkvRequest->GetInt( "numtimesflagged", 1 ), 1 );

		CUtlVector< CSchReplayContestYouTubeVideos > vecReplayContestEntries;
		CSQLAccess sqlAccess;
		sqlAccess.AddBindParam( pkvRequest->GetInt( "category", 0 ) );
		sqlAccess.AddBindParam( kMaxNumTimesFlagged );
		if ( !sqlAccess.BYieldingReadRecordsWithWhereClause( &vecReplayContestEntries, pchWhereClause, CSET_FULL( CSchReplayContestYouTubeVideos ) ) || vecReplayContestEntries.Count() == 0 )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_GetFlaggedEntries unable to find any entries flagged at most %d times.", kMaxNumTimesFlagged ), k_EResultFail );
			return true;
		}

		KeyValues *pKVVideos = pkvResponse->FindKey( "videos", true );
		FOR_EACH_VEC( vecReplayContestEntries, i )
		{
			ReplayContest_PopulateVideoData( pKVVideos, vecReplayContestEntries[i], true );
		}

		return true;
	}
};
DECLARE_GCWG_JOB( CGCTF, CJobWG_ReplayContest_GetFlaggedEntries, "ReplayContest_GetFlaggedEntries", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "category", "Contest category" )
	REQUIRED_GCWG_PARAM( "numtimesflagged", "Number of times the entry needs to have been flagged" )
END_DECLARE_GCWG_JOB( CJobWG_ReplayContest_GetFlaggedEntries );

// -----------------------------------------------------------------------------
// Purpose: 
// -----------------------------------------------------------------------------
class CJobWG_ReplayContest_HandleFlaggedEntry : public CGCWGTFJob
{
public:
	CJobWG_ReplayContest_HandleFlaggedEntry( CGCTF *pGC ) : CGCWGTFJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
	{
		// retrieve required parameters
		uint32 unFlaggedEntryID = pkvRequest->GetInt( "entryID", 0 );
		if ( unFlaggedEntryID == 0 )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_HandleFlaggedEntry entryID is invalid" ), k_EResultInvalidParam );
			return true;
		}
		uint32 unAction = pkvRequest->GetInt( "entryaction", 0 );
		if ( unFlaggedEntryID == 0 )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_HandleFlaggedEntry entryID is invalid" ), k_EResultInvalidParam );
			return true;
		}

		const char *pchQuery = NULL;
		enum
		{
			kAction_UnFlag = 0,
			kAction_Deactivate = 1,
		};
		switch ( unAction )
		{
			case kAction_UnFlag:
				pchQuery = "UPDATE ReplayContestYouTubeVideos SET NumTimesFlagged = 0 WHERE EntryID = ?";
				break;
			case kAction_Deactivate:
				pchQuery = "UPDATE ReplayContestYouTubeVideos SET Active = 0 WHERE EntryID = ?";
				break;
		} // switch

		if ( pchQuery == NULL )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_HandleFlaggedEntry invalid action: %d", unAction ), k_EResultInvalidParam );
			return true;
		}

		CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( "ReplayContest_HandleFlaggedEntry" );
		sqlAccess.AddBindParam( unFlaggedEntryID );
		sqlAccess.BYieldingExecute( "ReplayContest_HandleFlaggedEntry", pchQuery );

		if ( !sqlAccess.BCommitTransaction() )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "ReplayContest_HandleFlaggedEntry unable to updated flagged entry in database" ), k_EResultFail );
			return true;
		}

		return true;
	}
};
DECLARE_GCWG_JOB( CGCTF, CJobWG_ReplayContest_HandleFlaggedEntry, "ReplayContest_HandleFlaggedEntry", k_EGCWebApiPriv_Support )
	REQUIRED_GCWG_PARAM( "entryID", "Entry ID of the video to flag" )
	REQUIRED_GCWG_PARAM( "entryAction", "0 = unflag, 1 = deactivate" )
END_DECLARE_GCWG_JOB( CJobWG_ReplayContest_HandleFlaggedEntry );

// -----------------------------------------------------------------------------
// Purpose: 
// -----------------------------------------------------------------------------
class CJobWG_GetReplayContestStats : public CGCWGTFJob
{
public:
	CJobWG_GetReplayContestStats( CGCTF *pGC ) : CGCWGTFJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
	{
		static const char *pchQuery = 
			"SELECT COUNT(*), Category, Active FROM ReplayContestYouTubeVideos GROUP BY Category, Active "
			"SELECT COUNT(*) FROM ReplayContestYouTubeVideos WHERE Active = 1 and NumTimesFlagged > 1";

		CSQLAccess sqlAccess;
		if ( !sqlAccess.BYieldingExecute( "GetReplayContestStats", pchQuery ) || sqlAccess.GetResultSetCount() != 2 )
		{
			SetErrorMessage( pkvResponse, CFmtStr( "GetReplayContestStats unable to find stats" ), k_EResultFail );
			return true;
		}

		KeyValues *pKVStats = pkvResponse->FindKey( "stats", true );
		const uint32 unNumRecords = sqlAccess.GetResultSetRowCount( 0 );
		for ( uint32 i = 0; i < unNumRecords; ++i )
		{
			CSQLRecord record = sqlAccess.GetResultRecord( 0, i );
			KeyValues *pKVStat = pKVStats->FindKey( CFmtStr( "%d", i ), true );
			uint32 unCount;
			uint8 usCategory;
			uint8 usActive;
			if ( record.BGetUint32Value( 0, &unCount ) && record.BGetByteValue( 1, &usCategory ) && record.BGetByteValue( 2, &usActive ) )
			{
				pKVStat->SetInt( "count", unCount );
				pKVStat->SetInt( "category", usCategory );
				pKVStat->SetInt( "active", usActive );
			}
		}

		CSQLRecord record = sqlAccess.GetResultRecord( 1, 0 );
		uint32 unCount;
		record.BGetUint32Value( 0, &unCount );
		pkvResponse->SetInt( "numflaggedvideos", unCount );

		return true;
	}
};
DECLARE_GCWG_JOB( CGCTF, CJobWG_GetReplayContestStats, "GetReplayContestStats", k_EGCWebApiPriv_Support )
END_DECLARE_GCWG_JOB( CJobWG_GetReplayContestStats );




//-----------------------------------------------------------------------------
// Purpose: Replay  Context
//-----------------------------------------------------------------------------
class CEconContextReplayContest : public CEconContext
{
public:
	CEconContextReplayContest( CGCEcon *pGC ) :
	  CEconContext( pGC )
	  {
		  SetCategories( k_EEconContextCategory_History );
	  }

	  virtual bool GetUserHistory( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, RTime32 rtStart, RTime32 rtEnd );
};
REG_ECON_CONTEXT( CGCEcon, CEconContextReplayContest, "Replay Contest", k_EEconContextReplayContest )

const char *PchNameFromEReplayCategory( uint16 usCategory )
{
	switch( usCategory )
	{
		case 0: return       "0 - Most Inventive Kill";
		case 1: return       "1 - Best Mid-air Murder";
		case 2: return       "2 - Biggest Massacre";
		case 3: return       "3 - Funniest Replay";
		case 4: return       "4 - Best Getaway ";
		case 5: return       "5 - Best Revenge";
		case 6: return       "6 - Mostest Pwnage";
		case 7: return       "7 - Most Heroic";
		case 8: return       "8 - Best Set Design";
		case 9: return       "9 - Best Team Costume";
		case 10: return           "10 - Best Original Soundtrack";
		case 11: return           "11 - Best 30 second trailer";
		case 12: return           "12 - best coordinated combat";
		case 13: return           "13 - Most Dramatic";
		case 14: return           "14 - Best Cinematography";
		case 15: return           "15 - Best Editing";
		case 16: return           "16 - Most Epic Fail";
		case 17: return           "17 - Most extreme stunt";
		default: return "Unknown";
	}
}


bool CEconContextReplayContest::GetUserHistory( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, RTime32 rtStart, RTime32 rtEnd )
{
	static const char *pchWhere = " ( AccountID = ? ) AND TimeStamp >= ? AND TimeStamp < ? ";
	static CColumnSet csRead = CSET_FULL( CSchReplayContestYouTubeVideos );

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( steamIDPlayer.GetAccountID() );
	sqlAccess.AddBindParam( rtStart );
	sqlAccess.AddBindParam( rtEnd );
	CUtlVector< CSchReplayContestYouTubeVideos > vecEntries;
	VERIFY_PARAM( sqlAccess.BYieldingReadRecordsWithWhereClause( &vecEntries, pchWhere, csRead ) );

	CWebAPIValues *pTransactions = pRoot->CreateChildArray( "transactions", "transaction" );
	FOR_EACH_VEC( vecEntries, nEntry )
	{
		CSchReplayContestYouTubeVideos & schEntry = vecEntries[nEntry];
		const char *pYouTubeVideoID = READ_VAR_CHAR_FIELD( schEntry, m_youTubeVideoID );

		CWebAPIValues *pTransaction = pTransactions->AddChildObjectToArray();
		pTransaction->CreateChildObject( "timestamp" )->SetUInt32Value( schEntry.m_RTime32Stamp );

		pTransaction->CreateChildObject( "action" )->SetStringValue( CFmtStr( "Replay %s%s", PchNameFromEReplayCategory( schEntry.m_usCategory ), schEntry.m_usActive == 0 ? "INACTIVE" : "" ) );

		CWebAPIValues *pAuditRecords = pTransaction->CreateChildArray( "records", "record" );

		CWebAPIValues *pRecord = pAuditRecords->AddChildObjectToArray();
		pRecord->CreateChildObject( "action" )->SetStringValue( "URL" );
		pRecord->CreateChildObject( "name" )->SetStringValue( CFmtStr( "http://www.youtube.com/watch?v=%s", pYouTubeVideoID ) );

		pRecord = pAuditRecords->AddChildObjectToArray();
		pRecord->CreateChildObject( "action" )->SetStringValue( "Rating" );
		pRecord->CreateChildObject( "name" )->SetStringValue( CFmtStr( "%2.0f%% positive of %d, %d flags", 100.f * ( (float)schEntry.m_unNumPositiveRatings / (float)schEntry.m_unNumRatings ), schEntry.m_unNumRatings, schEntry.m_unNumTimesFlagged ) );
	}

	return true;
}


