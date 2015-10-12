//========= Copyright (c), Valve LLC, All rights reserved. ============
//
// Purpose:
//
// $NoKeywords: $
//=============================================================================

#include "stdafx.h"

#include "gcsdk/enumutils.h"
#include "gcsdk/gcbase.h"
#include "gcsdk/http.h"
#include "gcsdk/job.h"
#include "steam/isteamuserstats.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

// @note Tom Bui: copied from steam
ENUMSTRINGS_START( ELeaderboardSortMethod )
{ k_ELeaderboardSortMethodNone, "" },
{ k_ELeaderboardSortMethodAscending, "Ascending" },
{ k_ELeaderboardSortMethodDescending, "Descending" },
ENUMSTRINGS_REVERSE( ELeaderboardSortMethod, k_ELeaderboardSortMethodNone )

ENUMSTRINGS_START( ELeaderboardDisplayType )
{ k_ELeaderboardDisplayTypeNone, "" }, 
{ k_ELeaderboardDisplayTypeNumeric, "Numeric" },
{ k_ELeaderboardDisplayTypeTimeSeconds, "Seconds" },
{ k_ELeaderboardDisplayTypeTimeMilliSeconds, "MilliSeconds" },
ENUMSTRINGS_REVERSE( ELeaderboardDisplayType, k_ELeaderboardDisplayTypeNone )

ENUMSTRINGS_START( ELeaderboardUploadScoreMethod )
{ k_ELeaderboardUploadScoreMethodNone, "" }, 
{ k_ELeaderboardUploadScoreMethodKeepBest, "KeepBest" },
{ k_ELeaderboardUploadScoreMethodForceUpdate, "ForceUpdate" },
ENUMSTRINGS_REVERSE( ELeaderboardUploadScoreMethod, k_ELeaderboardUploadScoreMethodNone )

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
		EmitError( SPEW_LEADERBOARD, "Web call to %s did not get a response.\n", request.GetURL() );
		return k_EResultTimeout;
	}

	if ( k_EHTTPStatusCode200OK != apiResponse.GetStatusCode() )
	{
		EmitError( SPEW_LEADERBOARD, "Web call to %s got failure code %d\n", request.GetURL(), apiResponse.GetStatusCode() );
		return k_EResultFail;
	}

	pKVResponse->UsesEscapeSequences( true );
	pKVResponse->LoadFromBuffer( "webResponse", *apiResponse.GetBodyBuffer() );

	return k_EResultOK;
}

namespace GCSDK
{
	uint32 Leaderboard_YieldingFind( const char *pName, ELeaderboardSortMethod eLeaderboardSortMethod, ELeaderboardDisplayType eLeaderboardDisplayType, bool bCreateIfNotFound )
	{
		CSteamAPIRequest apiRequest( k_EHTTPMethodPOST, "ISteamLeaderboards", "FindOrCreateLeaderboard", 1 );
		apiRequest.SetPOSTParamUInt32( "appid", GGCBase()->GetAppID() );
		apiRequest.SetPOSTParamString( "name", pName );

		apiRequest.SetPOSTParamString( "sortmethod", PchNameFromELeaderboardSortMethod( eLeaderboardSortMethod ) );
		apiRequest.SetPOSTParamString( "displaytype", PchNameFromELeaderboardDisplayType( eLeaderboardDisplayType ) );
		apiRequest.SetPOSTParamBool( "createifnotfound", bCreateIfNotFound );

		KeyValuesAD kvAPIResponse( "response" );
		const int iResult = SendRequest( apiRequest, kvAPIResponse );
		if ( k_EResultOK == iResult )
		{
			KeyValues *pKVEntry = kvAPIResponse->FindKey( pName );
			if ( pKVEntry )
			{
				return pKVEntry->GetInt( "leaderBoardID", 0 );
			}			
		}
		return 0;
	}

	bool Leaderboard_YieldingSetScore( uint32 unLeaderboardID, const CSteamID &steamID, ELeaderboardUploadScoreMethod eLeaderboardUploadScoreMethod, int score, uint8* pDetails, uint32 unDetailsLength )
	{
		CSteamAPIRequest apiRequest( k_EHTTPMethodPOST, "ISteamLeaderboards", "SetLeaderboardScore", 1 );
		apiRequest.SetPOSTParamUInt32( "appid", GGCBase()->GetAppID() );
		apiRequest.SetPOSTParamUInt32( "leaderboardid", unLeaderboardID );
		apiRequest.SetPOSTParamUInt64( "steamid", steamID.ConvertToUint64() );
		apiRequest.SetPOSTParamInt32( "score", score );

		apiRequest.SetPOSTParamString( "scoremethod", PchNameFromELeaderboardUploadScoreMethod( eLeaderboardUploadScoreMethod ) );

		if ( pDetails && unDetailsLength > 0 )
		{
			apiRequest.SetPOSTParamRaw( "details", pDetails, unDetailsLength );
		}

		KeyValuesAD kvAPIResponse( "response" );
		const int iResult = SendRequest( apiRequest, kvAPIResponse );
		return ( k_EResultOK == iResult );
	}

	bool Leaderboard_YieldingGetLeaderboardsForGame( KeyValuesAD* pKVOutput )
	{
		CSteamAPIRequest apiRequest( k_EHTTPMethodGET, "ISteamLeaderboards", "GetLeaderboardsForGame", 1 );
		apiRequest.SetGETParamString( "key", GGCBase()->GetSteamAPIKey() );
		apiRequest.SetGETParamUInt32( "appid", GGCBase()->GetAppID() );

		int iResult = SendRequest( apiRequest, *pKVOutput );
		return ( k_EResultOK == iResult );
	}

	bool Leaderbaord_YieldingGetLeaderboardEntries( int32 nRangeStart, int32 nRangeEnd, CSteamID* pSteamID, int32 unLeaderboardID, ELeaderboardDataRequest eDataRequestType, KeyValuesAD* pKVOutput )
	{
		CSteamAPIRequest apiRequest( k_EHTTPMethodGET, "ISteamLeaderboards", "GetLeaderboardEntries", 1 );
		apiRequest.SetGETParamString( "key", GGCBase()->GetSteamAPIKey() );
		apiRequest.SetGETParamUInt32( "appid", GGCBase()->GetAppID() );
		apiRequest.SetGETParamInt32( "rangestart", nRangeStart );
		apiRequest.SetGETParamInt32( "rangeend", nRangeEnd );
		if ( pSteamID )
		{
			apiRequest.SetGETParamUInt64( "steamid", pSteamID->ConvertToUint64() );
		}
		apiRequest.SetGETParamInt32( "leaderboardid", unLeaderboardID );
		apiRequest.SetGETParamUInt32( "datarequest", eDataRequestType );

		int iResult = SendRequest( apiRequest, *pKVOutput );
		return ( k_EResultOK == iResult );
	}

}; // namespace GCSDK
