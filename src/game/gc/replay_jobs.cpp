//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with gifting items
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

// -------------------------------------------------------------------------

/**
 * @param request
 * @param pKVResponse
 * @return k_EResultOK if successful, an error code otherwise
 */
static int SendRequest( GCSDK::CSteamAPIRequest &request, KeyValues *pKVResponse )
{
	CHTTPResponse apiResponse;
	if ( !GGCBase()->BYieldingSendHTTPRequest( &request, &apiResponse ) )
	{
		EmitError( SPEW_GC, "Web call to %s did not get a response.\n", request.GetURL() );
		return k_EResultTimeout;
	}

	if ( k_EHTTPStatusCode200OK != apiResponse.GetStatusCode() )
	{
		EmitError( SPEW_GC, "Web call to %s got failure code %d\n", request.GetURL(), apiResponse.GetStatusCode() );
		return k_EResultFail;
	}

	pKVResponse->UsesEscapeSequences( true );
	pKVResponse->LoadFromBuffer( "webResponse", *apiResponse.GetBodyBuffer() );

	int iResult = pKVResponse->GetInt( "result", k_EResultFail );
	if ( k_EResultOK != iResult )
	{
		EmitError( SPEW_GC, "Web call to %s failed with error %d.\n", 
				   request.GetURL(),
				   iResult );
		return iResult;
	}

	return k_EResultOK;
}

// -------------------------------------------------------------------------

class CGC_Replay_UploadedToYouTube : public CGCGameBaseJob
{
public:
	CGC_Replay_UploadedToYouTube( CGCGameBase* pGC ) : CGCGameBaseJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg< CMsgReplayUploadedToYouTube > msg( pNetPacket );
		CSteamID steamID( msg.Hdr().client_steam_id() );

		CEconUserSession *pUserSession = GGCGameBase()->FindEconUserSession( steamID );
		if ( pUserSession == NULL )
		{
			return true;
		}

		// ignore these
		if ( msg.Body().session_id() == 0 )
		{
			return true;
		}

		CSchReplayYouTubeVideos videoInfo;
		videoInfo.m_unAccountID = steamID.GetAccountID();
		videoInfo.m_RTime32Stamp = CRTime::RTime32TimeCur();
		videoInfo.m_ulSessionID = msg.Body().session_id();
		WRITE_VAR_CHAR_FIELD( videoInfo, m_youTubeURL, msg.Body().youtube_url().c_str() );

		GCSDK::CSQLAccess sqlAccess;
		if ( !sqlAccess.BYieldingInsertRecord( &videoInfo ) )
		{
			EmitError( SPEW_GC, "Unable to insert replay youtube video record for %s into database.\n", steamID.Render() );
			return false;
		}

		// record on community
		{
			static const char *kStart = "uploads/";
			static const uint32 kStartLen = strlen( kStart );
			static const char *kEnd = "?";
			static const uint32 kEndLen = strlen( kEnd );
			const char *pStart = strstr( msg.Body().youtube_url().c_str(), kStart );
			if ( pStart == NULL )
				return false;
			pStart += kStartLen;
			const char *pEnd = strstr( pStart, kEnd );
			if ( pEnd == NULL )
				return false;
			CUtlString videoid;
			videoid.SetDirect( pStart, pEnd - pStart );
			CSteamAPIRequest apiRequest( k_EHTTPMethodPOST, "ISteamVideo", "AddVideo", 1 );
			apiRequest.SetPOSTParamUInt64( "steamid", steamID.ConvertToUint64() );
			apiRequest.SetPOSTParamUInt32( "appid", GGCBase()->GetAppID() );
			apiRequest.SetPOSTParamString( "videoid", videoid.Get() );
			apiRequest.SetPOSTParamString( "accountname", msg.Body().youtube_account_name().c_str() );

			KeyValuesAD kvAPIResponse( "response" );
			const int iResult = SendRequest( apiRequest, kvAPIResponse );
			return ( k_EResultOK == iResult );
		}

		return true;
	}
};
GC_REG_JOB( CGCGameBase, CGC_Replay_UploadedToYouTube, "CGC_Replay_UploadedToYouTube", k_EMsgGCReplay_UploadedToYouTube, GCSDK::k_EServerTypeGC );

// -------------------------------------------------------------------------
