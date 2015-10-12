//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds general jobs and job helper classes.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "gcsdk/accountdetails.h"
#include "econ_jobs.h"

#include "econ/localization_provider.h"
#include "common/language.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

extern GCConVar cv_microtxn_interface;

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
CGCToolJob::CGCToolJob( CGCEcon *pGC ) : CGCEconJob( pGC )
{
	m_pSession = NULL;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CGCToolJob::InitToolJob( CSteamID ownerID )
{
	m_ownerID = ownerID;
	m_pSession = m_pGCEcon->YieldingGetLockedEconUserSession( m_ownerID );
	if ( !m_pSession )
	{
		EmitError( SPEW_GC, CFmtStr( "Job request for %s, but he didn't have a session\n", m_ownerID.Render() ) );
		return false;
	}

	if( !m_pSession->GetEconSOCache()->BAllowedToUseTools() )
	{
		return false;
	}

	return true;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
CEconItem* CGCToolJob::GetValidatedOwnedItem( uint64 ulItemID )
{
	CEconItem soIndex;
	soIndex.SetItemID( ulItemID );
	CEconItem *pItem = (CEconItem *) m_pSession->GetSOCache()->FindSharedObject( soIndex );
	if ( !pItem )
	{
		EmitError( SPEW_GC, "Failed to find owned item for %s, using id %llu.\n", m_ownerID.Render(), ulItemID );
		return NULL;
	}
	const CEconItemDefinition *pItemDef = pItem->GetItemDefinition();
	if ( !pItemDef )
	{
		EmitError( SPEW_GC, "Failed to find definition for owned item for %s, using id %llu.\n", m_ownerID.Render(), ulItemID );
		return NULL;
	}
	return pItem;
}

//-----------------------------------------------------------------------------
// Purpose: Processes a k_EGCMsgAchievementAwarded message.
//-----------------------------------------------------------------------------
class CGCJobAchievementEarned : public CGCEconJob
{
public:
	CGCJobAchievementEarned( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobAchievementEarned::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCAchievementAwarded_t> msg( pNetPacket );

	// get the achievement name
	CUtlString sAchievementName;
	if( !msg.BReadStr( &sAchievementName ) )
	{
		EmitError( SPEW_GC, "Unable to read achievement name out of k_EGCMsgAchievementAwarded message\n" );
		return true;
	}

	// see if there's an item for this achievement
	const AchievementAward_t *pAward =  GEconManager()->GetItemSchema()->GetAchievementReward( sAchievementName, m_pGCEcon->GetAppID() );
	if( !pAward )
	{
		// no reward for this achievement
		return true;
	}

	// make sure this guy is logged in
	CSteamID ownerID = msg.Hdr().m_ulSteamID;
	CEconUserSession *pSession = m_pGCEcon->YieldingGetLockedEconUserSession( ownerID );
	if( !pSession )
	{
		EmitError( SPEW_GC, CFmtStr( "Achievement %s awarded for %s, but he didn't have a session\n",  sAchievementName.Get(), ownerID.Render() ) );
		return true;
	}

	// make sure this user is eligible for items
	if( !pSession->GetEconSOCache()->BAllowedToGainItems_Achievements() )
		return true;

	// grant the actual item
	CGCGameBase::AchievementEarned_t achievement;
	achievement.m_usStatID = msg.Body().m_usStatID;
	achievement.m_unBitID = msg.Body().m_ubBit;
	achievement.m_sNativeName = sAchievementName;
	achievement.m_unSourceAppId = m_pGCEcon->GetAppID();
	GEconManager()->YieldingAwardAchievementItems( pSession, &achievement, 1 );
	return true;
}

GC_REG_JOB( CGCEcon, CGCJobAchievementEarned, "CGCJobAchievementEarned", k_EGCMsgAchievementAwarded, k_EServerTypeGC );

//-----------------------------------------------------------------------------
class CGCEconPostStartupJob : public CGCEconJob
{
public:
	CGCEconPostStartupJob( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	virtual bool BYieldingRunJob( void *pvStartParam );

	bool BYieldingSteamWorkshop();
	bool BYieldingPopulateItemDescriptions();
};

bool CGCEconPostStartupJob::BYieldingRunJob( void *pvStartParam )
{
	// Notify Steam what items we are using
	if ( !BYieldingPopulateItemDescriptions() )
	{
		EmitError( SPEW_GC, "Problem telling Steam about our items!\n" );
		return true;
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Communicate with Steam and let it know about the items we have
//-----------------------------------------------------------------------------
bool CGCEconPostStartupJob::BYieldingPopulateItemDescriptions()
{
	int nDefCount = GetItemSchema()->GetItemDefinitionMap().Count();
	CFmtStrMax fmt;

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Notifying Steam of item descriptions\n" );

	CWebAPIResponse webAPIResponse;

	CHTTPRequest apiRequest( k_EHTTPMethodPOST, "api.steampowered.com", CFmtStr(  "/%s/%s/v%04d/", cv_microtxn_interface.GetString(), "PopulateItemDescriptions", 1 ) );
	apiRequest.SetGETParamString( "format", "vdf" );
	apiRequest.SetGETParamString( "key", GGCBase()->GetSteamAPIKey() );
	apiRequest.SetRequestHeaderValue( "content-type", "application/json; charset=UTF-8" );
	apiRequest.SetGETParamUInt32( "appid", GGCBase()->GetAppID() );

	CWebAPIValues *pWebAPIValues = webAPIResponse.CreateRootValue( "item_descriptions" );

	CWebAPIValues *pDescriptions = pWebAPIValues->CreateChildArray( "descriptions", "descriptions" );
	uint32 unNumItems = 0;
	for ( int iLang = 0; iLang < k_Lang_MAX; iLang++ )
	{
		CGCLocalizationProvider localizationProvider( GGCGameBase(), (ELanguage)iLang );
		const char *pLanguageICUName = GetLanguageICUName( (ELanguage)iLang );
		CWebAPIValues *pLanguageBlock = pDescriptions->AddChildObjectToArray();
		pLanguageBlock->SetChildStringValue( "language", pLanguageICUName );

		CWebAPIValues *pItems = pLanguageBlock->CreateChildArray( "items", "item" );		
		for ( int idx = 0 ; idx < nDefCount ; ++idx )
		{
			CEconItemDefinition *pItemDef = GetItemSchema()->GetItemDefinitionMap()[idx];
			if ( !pItemDef->GetItemBaseName() || pItemDef->IsBaseItem() || pItemDef->IsImported() || pItemDef->IsHidden() )
				continue;

			const locchar_t *pLocalizedItemName = localizationProvider.Find( pItemDef->GetItemBaseName() );
			if ( !pLocalizedItemName || !pLocalizedItemName[0] )
				continue;

			CWebAPIValues *pItem = pItems->AddChildObjectToArray();
			pItem->SetChildUInt32Value( "item_id", pItemDef->GetDefinitionIndex() );
			pItem->SetChildStringValue( "description", pLocalizedItemName );
			++unNumItems;
		}
	}

	if ( unNumItems > 0 )
	{
		const uint32 kMaxSize = 50000000;
		CUtlBuffer *pBuffer = apiRequest.GetBodyBuffer();
		if ( !webAPIResponse.BEmitFormattedOutput( k_EWebAPIOutputFormat_JSON, *pBuffer, kMaxSize ) )
		{
			EmitError( SPEW_GC, "Failed to notify Steam of item descriptions, because emitted JSON is larger than %u bytes!\n", kMaxSize );
			return false;
		}
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Notifying Steam of %u item descriptions\n", unNumItems );
		CHTTPResponse apiResponse;
		if ( !GGCGameBase()->BYieldingSendHTTPRequest( &apiRequest, &apiResponse ) )
		{
			EmitError( SPEW_GC, "Web call to %s did not get a response.\n", apiRequest.GetURL() );
			return false;
		}

		if ( k_EHTTPStatusCode200OK != apiResponse.GetStatusCode() )
		{
			EmitError( SPEW_GC, "Web call to %s got failure code %d\n", apiRequest.GetURL(), apiResponse.GetStatusCode() );
			return false;
		}

		KeyValuesAD pKVResponse( "response" );
		pKVResponse->UsesEscapeSequences( true );
		pKVResponse->LoadFromBuffer( "webResponse", *apiResponse.GetBodyBuffer() );

		if ( 0 != stricmp( "OK", pKVResponse->GetString( "result" ) ) )
		{
			EmitError( SPEW_MICROTXN, "Web call to %s failed!  Result: %s.  Error %d: %s\n", 
				apiRequest.GetURL(),
				pKVResponse->GetString( "result" ),
				pKVResponse->GetInt( "error/errorcode", k_EPurchaseResultFail ), 
				pKVResponse->GetString( "error/errordesc" ) );
			return false;
		}
	}

	return true;
}

//-----------------------------------------------------------------------------
void YieldingStartPostStartupEconJobs()
{
	CGCEconPostStartupJob *pJob = new CGCEconPostStartupJob( GGCEcon() );
	pJob->StartJob( NULL );
}

//-----------------------------------------------------------------------------
class CGCLookupAccount : public CGCEconJob
{
public:
	CGCLookupAccount( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCLookupAccount::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCLookupAccount_t> msg( pNetPacket );

	CSteamID steamID( msg.Hdr().m_ulSteamID );
	if( !steamID.BIndividualAccount() )
		return false;

	CUtlString strSearch;
	msg.BReadStr( &strSearch );

	GCSDK::EAccountFindType findType = (GCSDK::EAccountFindType)msg.Body().m_uiFindType;
	if ( findType != k_EFindAccountTypePersonaName && findType != k_EFindAccountTypeURL )
	{
		EmitError( SPEW_GC, "Got bad find type %i in MsgGCLookupAccount_t message\n", findType );
		return false;
	}

	CUtlVector< CSteamID > vecIDs;
	bool bSuccess = GGCBase()->BYieldingLookupAccount( findType, strSearch, &vecIDs );

	// Assemble a response
	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCLookupAccountResponse );
	msg_response.Body().m_nResponseIndex = 0;
	msg_response.Body().m_eResponse = bSuccess ? k_EGCMsgResponseOK : k_EGCMsgResponseNoMatch;

	// Send all the IDs back that match, with a sane max count.
	uint8 iNumToSend = min( vecIDs.Count(), 128 );
	msg_response.AddUint8Data( iNumToSend );
	for ( int i = 0; i < iNumToSend; i++ )
	{
		msg_response.AddUint64Data( vecIDs[i].ConvertToUint64() );
	}

	GGCEcon()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msg_response );

	return true;
}
GC_REG_JOB( CGCEcon, CGCLookupAccount, "CGCLookupAccount", k_EMsgGCLookupAccount, k_EServerTypeGC );

//-----------------------------------------------------------------------------

class CGCLookupAccountName : public CGCEconJob
{
public:
	CGCLookupAccountName( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCLookupAccountName::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCLookupAccountName_t> msg( pNetPacket );

	CSteamID steamID( msg.Hdr().m_ulSteamID );
	if( !steamID.BIndividualAccount() )
		return false;

	CSteamID steamIDLookup = steamID;
	steamIDLookup.SetAccountID( msg.Body().m_unAccountID );
	CAccountDetails *pAccountDetails = m_pGCEcon->YieldingGetAccountDetails( steamIDLookup );
	if ( pAccountDetails == NULL )
	{
		EmitError( SPEW_GC, "Unable to process request by %s to find account %s when looking up account name.\n", steamID.Render(), steamIDLookup.Render() );
		return true;
	}

	// Assemble a response
	GCSDK::CGCMsg<MsgGCLookupAccountNameResponse_t> msg_response( k_EMsgGCLookupAccountNameResponse );
	msg_response.Body().m_unAccountID = msg.Body().m_unAccountID;
	const char* pPlayerName = pAccountDetails->GetPersonaName();
	msg_response.AddStrData( pPlayerName );
	GGCEcon()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msg_response );

	return true;
}
GC_REG_JOB( CGCEcon, CGCLookupAccountName, "CGCLookupAccountName", k_EMsgGCLookupAccountName, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Gets a notification when steam has refreshed metadata and reloads
//	the stats and achievements schema
//-----------------------------------------------------------------------------
class CGCJobAppInfoUpdated : public CGCEconJob
{
public:
	CGCJobAppInfoUpdated( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket ) { return BYieldingRunGCJob(); }
	bool BYieldingRunGCJob();
};

//-----------------------------------------------------------------------------
// Purpose: Gets a notification when steam has refreshed metadata and reloads
//	the stats and achievements schema
//-----------------------------------------------------------------------------
bool CGCJobAppInfoUpdated::BYieldingRunGCJob()
{
	return m_pGCEcon->BYieldingLoadStats( m_pGCEcon->GetAppID(), true );
}
GC_REG_JOB( CGCEcon, CGCJobAppInfoUpdated, "CGCJobAppInfoUpdated", k_EGCMsgAppInfoUpdated, k_EServerTypeGC );

CGCEconJob::CGCEconJob( CGCEcon *pGC ) : CGCGameBaseJob( pGC ), m_pGCEcon( pGC )
{

}

CGCWGEconJob::CGCWGEconJob( CGCEcon *pGC ) : CGCGameBaseWGJob( pGC ), 
m_pGCEcon( pGC )
{

}


//-----------------------------------------------------------------------------
// Purpose: Process an in-game abuse report, forward to steam through webapi call
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobReportAbuse : public CGCJob
{
public:
	CGCJobReportAbuse( CGCEcon *pGC ) : CGCJob( pGC ) { }

	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgGCReportAbuse> msg( pNetPacket );

		// Do work
		CUtlString errMsg;
		EResult eResult = BYieldingDoJob( msg, errMsg );

		// Send back reply
		CProtoBufMsg<CMsgGCReportAbuseResponse> msgReply( k_EMsgGC_ReportAbuseResponse, msg );
		msgReply.Body().set_target_steam_id( msg.Body().target_steam_id() );
		msgReply.Body().set_result( eResult );
		if ( !errMsg.IsEmpty() )
		{
			msgReply.Body().set_error_message( errMsg );
		}
		GGCEcon()->BSendGCMsgToClient( msg.Hdr().client_steam_id(), msgReply );
		return true;
	}

	EResult BYieldingDoJob( CProtoBufMsg<CMsgGCReportAbuse> &msg, CUtlString &errMsg )
	{

		CSteamID actorSteamID( msg.Hdr().client_steam_id() );
		CSteamID targetSteamID( msg.Body().target_steam_id() );

		const int k_EAbuseReportContentActorUGCImage = 15; // !KLUDGE! Gross!  Need to figure out a better way to include the shared enums properly

		if ( !targetSteamID.IsValid() )
		{
			errMsg = "Invalid steam ID";
			return k_EResultInvalidParam;
		}

		// Check arguments
		bool bGameServer = false;
		CGCGSSession *pGSSession = NULL;
		uint32 unGameServerIP = msg.Body().target_game_server_ip();
		uint16 usGameServerPort = msg.Body().target_game_server_port();
		if ( targetSteamID.BGameServerAccount() )
		{
			bGameServer = true;
			if ( unGameServerIP == 0 || usGameServerPort == 0 )
			{
				errMsg = "Missing game server IP / port";
				return k_EResultInvalidParam;
			}

			pGSSession = m_pGC->YieldingGetLockedGSSession( targetSteamID );

			// Make sure IP and port match, if we found a session
			if ( pGSSession )
			{
				if ( pGSSession->GetAddr() != unGameServerIP || pGSSession->GetPort() != usGameServerPort )
				{
					errMsg = "IP/port mismatch for that steam ID";
					return k_EResultInvalidParam;
				}
			}
		}

		CGCUserSession *pActorSession = m_pGC->YieldingGetLockedUserSession( actorSteamID );
		if ( pActorSession == NULL )
		{
			errMsg = "Can't find user session; is user not online?";
			return k_EResultInvalidParam;
		}

		// Make sure they were recently connected to that server, if reporting a game server
		if ( bGameServer )
		{
			if ( pActorSession->GetSteamIDGS() != targetSteamID && pActorSession->GetSteamIDGSPrev() != targetSteamID )
			{
				errMsg = "Attempted to report a game server, but it isn't the one you're currently connected to, or were previously connected to";
				return k_EResultInvalidParam;
			}
		}

		// Check if they are attaching a UGC file of some sort

		uint64 gid = msg.Body().gid();
		if ( msg.Body().content_type() == k_EAbuseReportContentActorUGCImage )
		{
			if ( gid == 0 )
			{
				errMsg = "GID is required for this content type";
				return k_EResultInvalidParam;
			}

			// Make web API request to mark the file as used by the GC.
			{
				CSteamAPIRequest apiRequest( k_EHTTPMethodPOST, "ISteamRemoteStorage", "SetUGCUsedByGC", 1 );
				apiRequest.SetPOSTParamUInt64( "steamid",  actorSteamID.ConvertToUint64() );
				apiRequest.SetPOSTParamUInt32( "appid", GGCBase()->GetAppID() );
				apiRequest.SetPOSTParamUInt64( "ugcid", gid );
				apiRequest.SetPOSTParamBool( "used", true );

				KeyValuesAD kvAPIResponse( "response" );
				CUtlString sWebApiErrMsg;
				EResult eResult = YieldingSendWebAPIRequest( apiRequest, kvAPIResponse, sWebApiErrMsg, true );
				if ( k_EResultOK != eResult )
				{
					errMsg.Format( "WebAPI error marking UGC as used by GC.  %s", sWebApiErrMsg.String() );
					return eResult;
				}
			}
		}

		// Reporting a game server?
		if ( bGameServer )
		{

			//
			// This just inserts a new record, but only if there isn't an existing blacklist or abuse record
			// for the same IP.
			//
			// This is probably sufficient rate limiting for now.  But it's pretty easy for a persistent jackass
			// to behave according to his true nature
			//

			const char *pchQuery = "IF( NOT EXISTS( SELECT * from BlacklistServer WHERE AccountID = ? AND IP = ? ) ) "
				"BEGIN "
				"  INSERT INTO BlacklistServer ( AccountID, IP, Port, Source, Timestamp, Description ) "
				"      VALUES( ?, ?, ?, ?, ?, ? ) "
				"END ";

			CSQLAccess sqlAccess;
			sqlAccess.AddBindParam( actorSteamID.GetAccountID() );
			sqlAccess.AddBindParam( unGameServerIP ); // int32 because SQL doesn't have unsigned types
			sqlAccess.AddBindParam( actorSteamID.GetAccountID() );
			sqlAccess.AddBindParam( (int32)unGameServerIP ); // int32 because SQL doesn't have unsigned types
			sqlAccess.AddBindParam( (int16)usGameServerPort ); // int16 because SQL doesn't have unsigned types
			sqlAccess.AddBindParam( 2 ); // !KLUDGE! Hardcoded source value that means "from abuse report"
			sqlAccess.AddBindParam( CRTime::RTime32TimeCur() );
			sqlAccess.AddBindParam( msg.Body().description().c_str() );

			uint32 nRowsAffected = 9999;
			if ( !sqlAccess.BYieldingExecute( "Upsert Abuse report Blacklist", pchQuery, &nRowsAffected ) )
			{
				errMsg = "SQL error";
				return k_EResultFail;
			}
			if ( nRowsAffected != 1 )
			{
				Assert( nRowsAffected == 0 );
				errMsg = "Already blacklisted or reported abuse for a server at this IP";
				return k_EResultLimitExceeded;
			}
			return k_EResultOK;
		}
		else 
		{

			// Reporting an individual
			Assert( targetSteamID.BIndividualAccount() );

			// Convert to WebAPI request
			CSteamAPIRequest apiRequest( k_EHTTPMethodPOST, "ISteamCommunity", "ReportAbuse", 1 );
			apiRequest.SetPOSTParamUInt64( "steamidActor",  actorSteamID.ConvertToUint64() );
			apiRequest.SetPOSTParamUInt64( "steamidTarget",  targetSteamID.ConvertToUint64() );
			apiRequest.SetPOSTParamUInt32( "appid", GGCBase()->GetAppID() );
			apiRequest.SetPOSTParamUInt32( "abuseType", msg.Body().abuse_type() );
			apiRequest.SetPOSTParamUInt32( "contentType", msg.Body().content_type() );
			apiRequest.SetPOSTParamString( "description", msg.Body().description().c_str() );
			if ( gid != 0 )
			{
				apiRequest.SetPOSTParamUInt64( "gid", gid );
			}

			// Forward to Steam as WebAPI request, and await reply
			KeyValuesAD kvAPIResponse( "response" );
			return YieldingSendWebAPIRequest( apiRequest, kvAPIResponse, errMsg, false );
		}
	}
};

GC_REG_JOB( CGCEcon, CGCJobReportAbuse, "CGCJobReportAbuse", k_EMsgGC_ReportAbuse, k_EServerTypeGC );


#ifdef GC_DLL

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CGCJobSubscribeToMap : public CGCEconJob
{
public:
	CGCJobSubscribeToMap( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobSubscribeToMap::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCCommunityMapSubscribe_t> msg( pNetPacket );

	// Make sure this user is logged in
	CSteamID steamIDOwner( msg.Hdr().m_ulSteamID );

	uint32 unMapID = msg.Body().m_unMapID;

	// Setup our friends list API query
	CSteamAPIRequest apiReq( k_EHTTPMethodPOST, "ISteamRemoteStorage", "SubscribePublishedFile", 1 );
	CSteamID betaID = steamIDOwner;
	if ( GGCHost()->GetUniverse() == k_EUniverseDev )
	{
		betaID.SetEUniverse( k_EUniverseBeta );
		apiReq.SetHostname( "api-beta.steampowered.com" );
	}

	// Setup our parameters to send up
	apiReq.SetPOSTParamUInt64( "steamid", betaID.ConvertToUint64() );
	apiReq.SetPOSTParamString( "key", GGCBase()->GetSteamAPIKey() );
	apiReq.SetPOSTParamInt32( "appid", GGCBase()->GetAppID() );
	apiReq.SetPOSTParamUInt64( "publishedfileid", unMapID );

	CHTTPResponse apiResponse;
	if ( !GGCGameBase()->BYieldingSendHTTPRequest( &apiReq, &apiResponse ) )
	{
		EmitError( SPEW_GC, "Web call to %s did not get a response.\n", apiReq.GetURL() );
		return false;
	}

	// Check for an error code from the server
	if ( apiResponse.GetStatusCode() != k_EHTTPStatusCode200OK )
	{
		EmitError( SPEW_GC, "Web call to %s got failure code %d.\n", apiReq.GetURL(), apiResponse.GetStatusCode() );

		// try to give more info
		if ( apiResponse.GetBodyBuffer() )
		{
			CWebAPIValuesAD pResponse;
			pResponse.Take( CWebAPIValues::ParseJSON( *apiResponse.GetBodyBuffer() ) );
			if ( pResponse )
			{
				CWebAPIValues *pRoot = pResponse->GetFirstChild();
				if ( pRoot )
				{
					CUtlString strErrorValue;
					pRoot->GetChildStringValue( strErrorValue, "error", "<not found>" );
					EmitError( SPEW_GC, "Web call result code and error for %s: %d.\n", steamIDOwner.Render(), pRoot->GetChildInt32Value( "result", k_EResultFail ), strErrorValue.Get() );
				}
			}
		}

		return false;
	}

	// Send a message down to the client that something has been updated
	GCSDK::CGCMsg<MsgGCCommunityMapSubscribeResponse_t> msg_response( k_EMsgGCCommunityMapSubscribeResponse );
	msg_response.Body().m_unMapID = unMapID;
	GGCEcon()->BSendGCMsgToClient( steamIDOwner, msg_response );

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobSubscribeToMap, "CGCJobSubscribeToMap", k_EMsgGCCommunityMapSubscribe, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Processes a k_EGCMsgAchievementAwarded message.
//-----------------------------------------------------------------------------
class CGCJobUnsubscribeFromMap : public CGCEconJob
{
public:
	CGCJobUnsubscribeFromMap( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobUnsubscribeFromMap::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCCommunityMapUnsubscribe_t> msg( pNetPacket );

	// Make sure this user is logged in
	CSteamID steamIDOwner( msg.Hdr().m_ulSteamID );
	
	uint32 unMapID = msg.Body().m_unMapID;

	// Setup our friends list API query
	CSteamAPIRequest apiReq( k_EHTTPMethodPOST, "ISteamRemoteStorage", "UnsubscribePublishedFile", 1 );
	CSteamID betaID = steamIDOwner;
	if ( GGCHost()->GetUniverse() == k_EUniverseDev )
	{
		betaID.SetEUniverse( k_EUniverseBeta );
		apiReq.SetHostname( "api-beta.steampowered.com" );
	}

	// Setup our parameters to send up
	apiReq.SetPOSTParamUInt64( "steamid", betaID.ConvertToUint64() );
	apiReq.SetPOSTParamString( "key", GGCBase()->GetSteamAPIKey() );
	apiReq.SetPOSTParamInt32( "appid", GGCBase()->GetAppID() );
	apiReq.SetPOSTParamUInt64( "publishedfileid", unMapID );

	CHTTPResponse apiResponse;
	if ( !GGCGameBase()->BYieldingSendHTTPRequest( &apiReq, &apiResponse ) )
	{
		EmitError( SPEW_GC, "Web call to %s did not get a response.\n", apiReq.GetURL() );
		return false;
	}

	// Check for an error code from the server
	if ( apiResponse.GetStatusCode() != k_EHTTPStatusCode200OK )
	{
		EmitError( SPEW_GC, "Web call to %s got failure code %d.\n", apiReq.GetURL(), apiResponse.GetStatusCode() );

		// try to give more info
		if ( apiResponse.GetBodyBuffer() )
		{
			CWebAPIValuesAD pResponse;
			pResponse.Take( CWebAPIValues::ParseJSON( *apiResponse.GetBodyBuffer() ) );
			if ( pResponse )
			{
				CWebAPIValues *pRoot = pResponse->GetFirstChild();
				if ( pRoot )
				{
					CUtlString strErrorValue;
					pRoot->GetChildStringValue( strErrorValue, "error", "<not found>" );
					EmitError( SPEW_GC, "Web call result code and error for %s: %d.\n", steamIDOwner.Render(), pRoot->GetChildInt32Value( "result", k_EResultFail ), strErrorValue.Get() );
				}
			}
		}

		return false;
	}

	// Send a message down to the client that something has been updated
	GCSDK::CGCMsg<MsgGCCommunityMapUnsubscribeResponse_t> msg_response( k_EMsgGCCommunityMapUnsubscribeResponse );
	msg_response.Body().m_unMapID = unMapID;
	GGCEcon()->BSendGCMsgToClient( steamIDOwner, msg_response );

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobUnsubscribeFromMap, "CGCJobUnsubscribeFromMap", k_EMsgGCCommunityMapUnsubscribe, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCCommunityMapVote message.
//-----------------------------------------------------------------------------
class CGCJobCommunityMapVote : public CGCEconJob
{
public:
	CGCJobCommunityMapVote( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobCommunityMapVote::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCCommunityMapVote_t> msg( pNetPacket );

	// Make sure this user is logged in
	CSteamID steamIDOwner( msg.Hdr().m_ulSteamID );

	uint32 unPublishedFileID = msg.Body().m_unPublishedFileID;
	bool bVoteUp = msg.Body().m_bVoteUp;

	// Setup our friends list API query
	CSteamAPIRequest apiReq( k_EHTTPMethodPOST, "ISteamPublishedItemVoting", "Vote", 1 );
	CSteamID betaID = steamIDOwner;
	if ( GGCHost()->GetUniverse() == k_EUniverseDev )
	{
		betaID.SetEUniverse( k_EUniverseBeta );
		apiReq.SetHostname( "api-beta.steampowered.com" );
	}

	// Setup our parameters to send up
	apiReq.SetPOSTParamInt32( "appid", GGCBase()->GetAppID() );
	apiReq.SetPOSTParamUInt64( "steamid", betaID.ConvertToUint64() );
	apiReq.SetPOSTParamString( "key", GGCBase()->GetSteamAPIKey() );
	apiReq.SetPOSTParamUInt64( "publishedfileid", unPublishedFileID );
	apiReq.SetPOSTParamBool( "voteup", bVoteUp );

	CHTTPResponse apiResponse;
	if ( !GGCGameBase()->BYieldingSendHTTPRequest( &apiReq, &apiResponse ) )
	{
		EmitError( SPEW_GC, "Web call to %s did not get a response.\n", apiReq.GetURL() );
		return false;
	}

	// Check for an error code from the server
	if ( apiResponse.GetStatusCode() != k_EHTTPStatusCode200OK )
	{
		EmitError( SPEW_GC, "Web call to %s got failure code %d.\n", apiReq.GetURL(), apiResponse.GetStatusCode() );

		// try to give more info
		if ( apiResponse.GetBodyBuffer() )
		{
			CWebAPIValuesAD pResponse;
			pResponse.Take( CWebAPIValues::ParseJSON( *apiResponse.GetBodyBuffer() ) );
			if ( pResponse )
			{
				CWebAPIValues *pRoot = pResponse->GetFirstChild();
				if ( pRoot )
				{
					CUtlString strErrorValue;
					pRoot->GetChildStringValue( strErrorValue, "error", "<not found>" );
					EmitError( SPEW_GC, "Web call result code and error for %s: %d.\n", steamIDOwner.Render(), pRoot->GetChildInt32Value( "result", k_EResultFail ), strErrorValue.Get() );
				}
			}
		}

		return k_EGCMsgResponseServerError;
	}

	// Done
	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobCommunityMapVote, "CGCJobCommunityMapVote", k_EMsgGCCommunityMapVote, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCCommunityMapItemVoteSummary message.
//-----------------------------------------------------------------------------
class CGCJobCommunityMapItemVoteSummary : public CGCEconJob
{
public:
	CGCJobCommunityMapItemVoteSummary( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobCommunityMapItemVoteSummary::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgCommunityMapItemVoteSummary> msg( pNetPacket );

	// Make sure this user is logged in
	CSteamID steamIDOwner( msg.Hdr().client_steam_id() );
	
	// Number of IDs we expect to find in our message
	uint32 unNumIDs = msg.Body().total_count();

	// Pull out all the IDs we want to query
	CUtlVector< PublishedFileId_t >	vecFileIDs;
	for ( uint32 i = 0; i < unNumIDs; i++ )
	{
		// Add it to the list
		vecFileIDs.AddToTail( msg.Body().map_id( i ) );
	}

	// Now, we have a list of all the file IDs we want to query for, so build the WebAPI call (until we have a client version)

	// Setup our friends list API query
	CSteamAPIRequest apiReq( k_EHTTPMethodPOST, "ISteamPublishedItemVoting", "ItemVoteSummary", 1 );

	// Setup our parameters to send up
	apiReq.SetPOSTParamInt32( "appid", GGCBase()->GetAppID() );
	apiReq.SetPOSTParamUInt64( "steamid", steamIDOwner.ConvertToUint64() );
	apiReq.SetPOSTParamUInt32( "count", unNumIDs );
	apiReq.SetPOSTParamString( "key", GGCBase()->GetSteamAPIKey() );
	apiReq.SetPOSTParamString( "format", "json" );

	// Add post params for all our items
	for ( int i = 0; i < vecFileIDs.Count(); i++ )
	{
		char szFieldName[128];
		V_snprintf( szFieldName, ARRAYSIZE(szFieldName), "publishedfileid[%d]", i );
		apiReq.SetPOSTParamUInt64( szFieldName, vecFileIDs[i] );
	}

	CHTTPResponse apiResponse;
	if ( !GGCGameBase()->BYieldingSendHTTPRequest( &apiReq, &apiResponse ) )
	{
		EmitError( SPEW_GC, "Web call to %s did not get a response.\n", apiReq.GetURL() );
		return false;
	}

	// Check for an error code from the server
	if ( apiResponse.GetStatusCode() != k_EHTTPStatusCode200OK )
	{
		EmitError( SPEW_GC, "Web call to %s got failure code %d.\n", apiReq.GetURL(), apiResponse.GetStatusCode() );

		// try to give more info
		if ( apiResponse.GetBodyBuffer() )
		{
			CWebAPIValuesAD pResponse;
			pResponse.Take( CWebAPIValues::ParseJSON( *apiResponse.GetBodyBuffer() ) );
			if ( pResponse )
			{
				CWebAPIValues *pRoot = pResponse->GetFirstChild();
				if ( pRoot )
				{
					CUtlString strErrorValue;
					pRoot->GetChildStringValue( strErrorValue, "error", "<not found>" );
					EmitError( SPEW_GC, "Web call result code and error for %s: %d.\n", steamIDOwner.Render(), pRoot->GetChildInt32Value( "result", k_EResultFail ), strErrorValue.Get() );
				}
			}
		}

		return false;
	}

	// Parse out our return information
	if ( apiResponse.GetBodyBuffer() == NULL )
	{
		EmitError( SPEW_GC, "Web call for vote summary had no response body!" );
		return false;
	}

	CWebAPIValuesAD pResponse;
	pResponse.Take( CWebAPIValues::ParseJSON( *apiResponse.GetBodyBuffer() ) );
	if ( pResponse == NULL )
	{
		EmitError( SPEW_GC, "Web call for vote summary failed to parse JSON data!" );
		return false;
	}

	CWebAPIValues *pRoot = pResponse->GetFirstChild();
	if ( pRoot == NULL )
	{
		EmitError( SPEW_GC, "Web call for vote summary had no root child!" );
		return false;
	}

	CWebAPIValues *pPublishedFiles = pRoot->FindChild( "publishedfiles" );
	if ( !pPublishedFiles )
	{
		EmitError( SPEW_GC, "Web call for vote summary had no returned file details!" );
		return false;
	}

	CProtoBufMsg<CMsgCommunityMapItemVoteSummaryResponse> msg_response( k_EMsgGCCommunityMapItemVoteSummaryResponse );

	uint32 nNumResultsReturned = 0;

	// Fish out our details for each item in the response
	FOR_EACH_WEBAPI_CHILD( pPublishedFiles, pPublishedFile )
	{
		// Pull our file ID out first
		CUtlString strID;
		pPublishedFile->GetChildStringValue( strID, "id", "0" );
		uint64 unID = V_atoui64( strID );
		if ( unID != 0 )
		{
			// Pull the vote data out from the return
			uint32 unVotesFor = (uint32) pPublishedFile->GetChildUInt32Value( "votesfor" );
			uint32 unVotesAgainst = (uint32) pPublishedFile->GetChildUInt32Value( "votesagainst" );
			float flScore = pPublishedFile->GetChildDoubleValue( "score" );
			
			// Add this block of information to the message
			msg_response.Body().add_map_id( unID );
			msg_response.Body().add_score( flScore );
			msg_response.Body().add_up_votes( unVotesFor );
			msg_response.Body().add_down_votes( unVotesAgainst );

			// Denote another valid return
			nNumResultsReturned++;
		}
		else
		{
			EmitError( SPEW_GC, "Found poorly formatted return value from ISteamPublishedItemVoting/ItemVoteSummary!\n" );
			continue;
		}
	}

	// Total responses to expect in the return 
	// NOTE: We filter out error cases and only return the number we actually found, so users should check the request amount against the returned amount
	msg_response.Body().set_total_count( nNumResultsReturned );

	// Send the results back
	GGCEcon()->BSendGCMsgToClient( steamIDOwner, msg_response );

	// Done
	return true;
}

GC_REG_JOB( CGCEcon, CGCJobCommunityMapItemVoteSummary, "CGCJobCommunityMapItemVoteSummary", k_EMsgGCCommunityMapItemVoteSummary, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Processes a k_EGCMsgAchievementAwarded message.
//-----------------------------------------------------------------------------
class CGCJobCommunityMapUserVoteSummary : public CGCEconJob
{
public:
	CGCJobCommunityMapUserVoteSummary( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobCommunityMapUserVoteSummary::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCCommunityMapUserVoteSummary_t> msg( pNetPacket );

	// Make sure this user is logged in
	CSteamID steamIDOwner( msg.Hdr().m_ulSteamID );
	uint32 unPublishedFileID = msg.Body().m_unPublishedFileID;

	// Setup our friends list API query
	CSteamAPIRequest apiReq( k_EHTTPMethodPOST, "ISteamPublishedItemVoting", "UserVoteSummary", 1 );
	CSteamID betaID = steamIDOwner;
	if ( GGCHost()->GetUniverse() == k_EUniverseDev )
	{
		betaID.SetEUniverse( k_EUniverseBeta );
		apiReq.SetHostname( "api-beta.steampowered.com" );
	}

	// Setup our parameters to send up
	apiReq.SetPOSTParamInt32( "appid", GGCBase()->GetAppID() );
	apiReq.SetPOSTParamUInt64( "steamid", betaID.ConvertToUint64() );
	apiReq.SetPOSTParamUInt32( "count", 1 );
	apiReq.SetPOSTParamUInt64( "publishedfileid[0]", unPublishedFileID );
	apiReq.SetPOSTParamString( "key", GGCBase()->GetSteamAPIKey() );
	apiReq.SetPOSTParamString( "format", "json" );

	CHTTPResponse apiResponse;
	if ( !GGCGameBase()->BYieldingSendHTTPRequest( &apiReq, &apiResponse ) )
	{
		EmitError( SPEW_GC, "Web call to %s did not get a response.\n", apiReq.GetURL() );
		return false;
	}

	// Check for an error code from the server
	if ( apiResponse.GetStatusCode() != k_EHTTPStatusCode200OK )
	{
		EmitError( SPEW_GC, "Web call to %s got failure code %d.\n", apiReq.GetURL(), apiResponse.GetStatusCode() );

		// try to give more info
		if ( apiResponse.GetBodyBuffer() )
		{
			CWebAPIValuesAD pResponse;
			pResponse.Take( CWebAPIValues::ParseJSON( *apiResponse.GetBodyBuffer() ) );
			if ( pResponse )
			{
				CWebAPIValues *pRoot = pResponse->GetFirstChild();
				if ( pRoot )
				{
					CUtlString strErrorValue;
					pRoot->GetChildStringValue( strErrorValue, "error", "<not found>" );
					EmitError( SPEW_GC, "Web call result code and error for %s: %d.\n", steamIDOwner.Render(), pRoot->GetChildInt32Value( "result", k_EResultFail ), strErrorValue.Get() );
				}
			}
		}

		return false;
	}

	// Parse out our return information
	if ( apiResponse.GetBodyBuffer() == NULL )
	{
		EmitError( SPEW_GC, "Web call for vote summary had no response body!" );
		return false;
	}
	
	CWebAPIValuesAD pResponse;
	pResponse.Take( CWebAPIValues::ParseJSON( *apiResponse.GetBodyBuffer() ) );
	if ( pResponse == NULL )
	{
		EmitError( SPEW_GC, "Web call for vote summary failed to parse JSON data!" );
		return false;
	}
	
	CWebAPIValues *pRoot = pResponse->GetFirstChild();
	if ( pRoot == NULL )
	{
		EmitError( SPEW_GC, "Web call for vote summary had no root child!" );
		return false;
	}

	CWebAPIValues *pPublishedFiles = pRoot->FindChild( "publishedfiles" );
	if ( !pPublishedFiles )
	{
		EmitError( SPEW_GC, "Web call for vote summary had no returned file details!" );
		return false;
	}

	// Fish out our details for each item in the response
	FOR_EACH_WEBAPI_CHILD( pPublishedFiles, pPublishedFile )
	{
		// FIXME: The JSON parser thinks the ID is a string, we need to parse it out
		CUtlString strID;
		pPublishedFile->GetChildStringValue( strID, "id", "-1" );
		uint32 unID = (uint32) V_atoi( strID );
		if ( unID == unPublishedFileID )
		{
			uint32 unVotesFor = (uint32) pPublishedFile->GetChildUInt32Value( "votesfor" );
			uint32 unVotesAgainst = (uint32) pPublishedFile->GetChildUInt32Value( "votesagainst" );
			Assert( unVotesFor <= 1 && unVotesAgainst <= 1 );
			bool bVoted = ( unVotesFor != 0 || unVotesAgainst != 0 );
			bool bVotedUp = ( bVoted && ( unVotesFor > unVotesAgainst ) );

			// Send the response down
			GCSDK::CGCMsg<MsgGCCommunityMapUserVoteSummaryResponse_t> msg_response( k_EMsgGCCommunityMapUserVoteSummaryResponse );
			msg_response.Body().m_unPublishedFileID = msg.Body().m_unPublishedFileID;
			msg_response.Body().m_bVotedUp = bVotedUp;
			msg_response.Body().m_bVoted = bVoted;
			GGCEcon()->BSendGCMsgToClient( steamIDOwner, msg_response );
			break; // FIXME: We could, in theory, send multiple messages for multiple query items in the future
		}
		else
		{
			EmitError( SPEW_GC, "Failed to match published file %d to %d!\n", unID, unPublishedFileID );
		}
	}

	// Done
	return true;
}

GC_REG_JOB( CGCEcon, CGCJobCommunityMapUserVoteSummary, "CGCJobCommunityMapUserVoteSummary", k_EMsgGCCommunityMapUserVoteSummary, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Processes a k_EGCMsgAchievementAwarded message.
//-----------------------------------------------------------------------------
class CGCJobCommunityMapFollowAuthor : public CGCEconJob
{
public:
	CGCJobCommunityMapFollowAuthor( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobCommunityMapFollowAuthor::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCCommunityMapFollowAuthor_t> msg( pNetPacket );

	// Make sure this user is logged in
	CSteamID ownerID( msg.Hdr().m_ulSteamID );
	CSteamID authorID( msg.Body().m_ulAuthorID );	

	CSQLAccess sqlAccess;
	const char *sQuery =	"SELECT *\n"
							"FROM CommunityMapFollowList\n"
							"WHERE FollowerID = ? AND AuthorID = ?";

	sqlAccess.AddBindParam( ownerID.GetAccountID() );
	sqlAccess.AddBindParam( authorID.GetAccountID() );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "FollowAuthor", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return false;
	}

	// Make sure we got something back from our query
	if ( sqlAccess.GetResultSetRowCount( 0 ) != 0 )
		return k_EGCMsgResponseOK;

	// Add the new row to the database
	// Add the ownership of this map to the caller
	CSchCommunityMapFollowList schFollowList;
	schFollowList.m_unAuthorID = authorID.GetAccountID();
	schFollowList.m_unFollowerID = ownerID.GetAccountID();

	// Add the record
	if ( !sqlAccess.BYieldingInsertRecord( &schFollowList ) )
	{
		EmitError( SPEW_GC, "Failed to follow author!\n" );
		return k_EGCMsgResponseUnknownError;
	}

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobCommunityMapFollowAuthor, "CGCJobCommunityMapFollowAuthor", k_EMsgGCCommunityMapFollowAuthor, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Processes a k_EGCMsgAchievementAwarded message.
//-----------------------------------------------------------------------------
class CGCJobCommunityMapStopFollowingAuthor : public CGCEconJob
{
public:
	CGCJobCommunityMapStopFollowingAuthor( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobCommunityMapStopFollowingAuthor::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCCommunityMapStopFollowingAuthor_t> msg( pNetPacket );

	// Make sure this user is logged in
	CSteamID ownerID( msg.Hdr().m_ulSteamID );
	CSteamID authorID( msg.Body().m_ulAuthorID );	

	// Don't allow users to follow themselves
	if ( ownerID == authorID )
		return k_EGCMsgResponseDenied;

	CSchCommunityMapFollowList schFollowList;
	schFollowList.m_unAuthorID = authorID.GetAccountID();
	schFollowList.m_unFollowerID = ownerID.GetAccountID();

	// Delete the row for this user / author combination
	CSQLAccess sqlAccess;
	if ( !sqlAccess.BYieldingDeleteRecord( schFollowList, CSET_2_COL( CSchCommunityMapFollowList, k_iField_unAuthorID, k_iField_unFollowerID ) ) )
	{
		EmitError( SPEW_GC, "Failed to stop following author!\n" );
		return k_EGCMsgResponseUnknownError;
	}

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobCommunityMapStopFollowingAuthor, "CGCJobCommunityMapStopFollowingAuthor", k_EMsgGCCommunityMapStopFollowingAuthor, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Processes a k_EGCMsgAchievementAwarded message.
//-----------------------------------------------------------------------------
class CGCJobCommunityMapIsFollowingAuthor : public CGCEconJob
{
public:
	CGCJobCommunityMapIsFollowingAuthor( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobCommunityMapIsFollowingAuthor::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgGCCommunityMapIsFollowingAuthor_t> msg( pNetPacket );

	// Make sure this user is logged in
	CSteamID ownerID( msg.Hdr().m_ulSteamID );
	CSteamID authorID( msg.Body().m_ulAuthorID );	

	// Don't allow users to follow themselves
	if ( ownerID == authorID )
		return k_EGCMsgResponseDenied;

	CSQLAccess sqlAccess;
	const char *sQuery =	"SELECT * "
							"FROM CommunityMapFollowList "
							"WHERE FollowerID = ? AND AuthorID = ?";

	sqlAccess.AddBindParam( ownerID.GetAccountID() );
	sqlAccess.AddBindParam( authorID.GetAccountID() );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "FollowAuthor", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return k_EGCMsgResponseServerError;
	}

	// Make sure we got something back from our query
	bool bFollowingAuthor = ( sqlAccess.GetResultSetRowCount( 0 ) != 0 );

	// Send a message down to the client with the result
	GCSDK::CGCMsg<MsgGCCommunityMapIsFollowingAuthorResponse_t> msg_response( k_EMsgGCCommunityMapIsFollowingAuthorResponse );
	msg_response.Body().m_ulAuthorID = msg.Body().m_ulAuthorID;
	msg_response.Body().m_bFollowing = bFollowingAuthor;
	GGCEcon()->BSendGCMsgToClient( ownerID, msg_response );

	// Build the return message
	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobCommunityMapIsFollowingAuthor, "CGCJobCommunityMapIsFollowingAuthor", k_EMsgGCCommunityMapIsFollowingAuthor, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCPlaytestReportDemo message.
//-----------------------------------------------------------------------------
class CGCJobPlaytestReportDemo : public CGCEconJob
{
public:
	CGCJobPlaytestReportDemo( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobPlaytestReportDemo::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgPlaytestReportDemo> msg( pNetPacket );

	// Get the info from the message
	CSteamID ownerID( msg.Hdr().client_steam_id() );
	CSteamID authorID( msg.Body().author_id() );
	CSteamID playerID( msg.Body().player_id() );
	UGCHandle_t demoHandle( msg.Body().ugc_handle() );
	PublishedFileId_t mapID( msg.Body().map_id() );
	UGCHandle_t mapFileID( msg.Body().map_file_id() );

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestReportDemo: Protobuf data:\n"
				"          MapAuthorAccountID: %u   PlayerAccountID: %u   CloudOwnerAccountID: %u   DemoUGCHandle: %llu   MapFileID: %llu   MapID: %llu\n", 
						   authorID.GetAccountID(), playerID.GetAccountID(), ownerID.GetAccountID(), demoHandle,          mapFileID,        mapID  );

	CSQLAccess sqlAccess;
	const char *sQuery =	"SELECT * "
							"FROM PlaytestAuthorDemoList "
							"WHERE MapAuthorAccountID = ? "
							"AND DemoUGCHandle = ?";

	sqlAccess.AddBindParam( authorID.GetAccountID() );
	sqlAccess.AddBindParam( demoHandle );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "ReportDemo", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return false;
	}

	// Make sure we got something back from our query
	if ( sqlAccess.GetResultSetRowCount( 0 ) != 0 )
		return k_EGCMsgResponseOK;

	// Add the new row to the database
	CSchPlaytestAuthorDemoList schAuthorDemoList;
	schAuthorDemoList.m_unMapAuthorAccountID = authorID.GetAccountID();
	schAuthorDemoList.m_unPlayerAccountID = playerID.GetAccountID();
	schAuthorDemoList.m_unCloudOwnerAccountID = ownerID.GetAccountID();
	schAuthorDemoList.m_unDemoUGCHandle = demoHandle;
	schAuthorDemoList.m_unMapFileID = mapFileID;
	schAuthorDemoList.m_unMarkedForDelete = 0;
	schAuthorDemoList.m_unMarkedAsNew = 1;
	schAuthorDemoList.m_unMapID = mapID;

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestReportDemo: Record being submitted:\n"
					"          MapAuthorAccountID: %u   PlayerAccountID: %u   CloudOwnerAccountID: %u   DemoUGCHandle: %llu   "
					"MapFileID: %llu   MarkedForDelete: %u   MarkedAsNew: %u   MapID: %llu\n", 
		schAuthorDemoList.m_unMapAuthorAccountID, schAuthorDemoList.m_unPlayerAccountID, schAuthorDemoList.m_unCloudOwnerAccountID, schAuthorDemoList.m_unDemoUGCHandle,
		schAuthorDemoList.m_unMapFileID, schAuthorDemoList.m_unMarkedForDelete, schAuthorDemoList.m_unMarkedAsNew, schAuthorDemoList.m_unMapID );
	

	// Add the record
	if ( !sqlAccess.BYieldingInsertRecord( &schAuthorDemoList ) )
	{
		EmitError( SPEW_GC, "Failed to report demo!\n" );
		return k_EGCMsgResponseUnknownError;
	}

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobPlaytestReportDemo, "CGCJobPlaytestReportDemo", k_EMsgGCPlaytestReportDemo, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCPlaytestRetrieveDemoHandles message.
//-----------------------------------------------------------------------------
class CGCJobPlaytestRetrieveDemoHandles : public CGCEconJob
{
public:
	CGCJobPlaytestRetrieveDemoHandles( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobPlaytestRetrieveDemoHandles::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgPlaytestRetrieveDemoHandles> msg( pNetPacket );

	// Make sure this user is logged in
	CSteamID ownerID( msg.Hdr().client_steam_id() );
	CSteamID authorID( msg.Body().author_id() );

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestRetrieveDemoHandles: owner: %u, author: %u\n", 
		ownerID.GetAccountID(), authorID.GetAccountID() );

	// we want rows which match our author id and are not marked for deletion (so we don't get double when
	// a demo has been uploaded to the author's cloud but not yet removed from the player's)
	CSQLAccess sqlAccess;
	const char *sQuery =	"SELECT PlayerAccountID, CloudOwnerAccountID, DemoUGCHandle, MapID, MapFileID, MarkedAsNew "
							"FROM PlaytestAuthorDemoList "
							"WHERE MapAuthorAccountID = ? AND MarkedForDelete = 0";

	sqlAccess.AddBindParam( authorID.GetAccountID() );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "RetrieveDemos", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return k_EGCMsgResponseServerError;
	}

	// set up a protobuf message to send all handles for this steamID back to client
	CProtoBufMsg<CMsgPlaytestRetrieveDemoHandlesResponse> msg_response( k_EMsgGCPlaytestRetrieveDemoHandlesResponse );
	msg_response.Body().set_author_id( authorID.GetAccountID() );

	int nResultSetCount = sqlAccess.GetResultSetCount();

	for ( int i = 0; i < nResultSetCount; ++i )
	{
		int nResultSetRowCount = sqlAccess.GetResultSetRowCount( i );

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestRetrieveDemoHandles: Rows returned from query: %d\n", 
			nResultSetRowCount );

		for ( int j = 0; j < nResultSetRowCount; ++j )
		{
			CSQLRecord record = sqlAccess.GetResultRecord(i, j);
			UGCHandle_t demoHandle;
			PublishedFileId_t mapID;
			UGCHandle_t mapFileID;
			uint32 cloudID;
			uint32 playerID;
			uint8 isDemoNew;
			record.BGetUint32Value( 0, &playerID );
			record.BGetUint32Value( 1, &cloudID );
			record.BGetUint64Value( 2, &demoHandle );
			record.BGetUint64Value( 3, &mapID );
			record.BGetUint64Value( 4, &mapFileID );
			record.BGetUint8Value( 5, &isDemoNew );

			EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestRetrieveDemoHandles: Record %d:\n"
					"         playerID: %u  cloudID: %u  demoHandle: %llu  mapID: %llu  mapFileID: %llu  isDemoNew: %d\n", 
							  j, playerID, cloudID, demoHandle, mapID, mapFileID, isDemoNew );

			// add the demohandle & map ID to the demo response protobuf
			msg_response.Body().add_ugc_handle( demoHandle );
			msg_response.Body().add_map_id( mapID );
			msg_response.Body().add_map_file_id( mapFileID );
			msg_response.Body().add_player_id( playerID );
			// determine if the demo is in the author's personal cloud (vs. the player's)
			msg_response.Body().add_personal_cloud( (cloudID == authorID.GetAccountID() ) ? true : false ); 
			msg_response.Body().add_new_demo( isDemoNew ? true : false );
		}
	}

	// send the completed messages
	GGCEcon()->BSendGCMsgToClient( ownerID, msg_response );

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobPlaytestRetrieveDemoHandles, "CGCJobPlaytestRetrieveDemoHandles", k_EMsgGCPlaytestRetrieveDemoHandles, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCPlaytestRemoveDemo message.
//-----------------------------------------------------------------------------
class CGCJobPlaytestRemoveDemo : public CGCEconJob
{
public:
	CGCJobPlaytestRemoveDemo( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobPlaytestRemoveDemo::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgPlaytestRemoveDemo> msg( pNetPacket );

	// Get the info from the message
	CSteamID ownerID( msg.Hdr().client_steam_id() );
	//CSteamID authorID( msg.Body().author_id() );
	UGCHandle_t demoHandle( msg.Body().ugc_handle() );

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestRemoveDemo: owner: %u, demo: %llu\n", 
		ownerID.GetAccountID(), demoHandle );

	CSchPlaytestAuthorDemoList schDemoList;
	schDemoList.m_unCloudOwnerAccountID = ownerID.GetAccountID();
	schDemoList.m_unDemoUGCHandle = demoHandle;

	// Delete the row for this author / handle combination
	CSQLAccess sqlAccess;
	if ( !sqlAccess.BYieldingDeleteRecord( schDemoList, CSET_2_COL( CSchPlaytestAuthorDemoList, k_iField_unCloudOwnerAccountID, k_iField_unDemoUGCHandle ) ) )
	{
		EmitError( SPEW_GC, "Failed to remove demo file!\n" );
		return k_EGCMsgResponseUnknownError;
	}

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobPlaytestRemoveDemo, "CGCJobPlaytestRemoveDemo", k_EMsgGCPlaytestRemoveDemo, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCPlaytestMarkDemoDeleted message.
//-----------------------------------------------------------------------------
class CGCJobPlaytestMarkDemoForDelete : public CGCEconJob
{
public:
	CGCJobPlaytestMarkDemoForDelete( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobPlaytestMarkDemoForDelete::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgPlaytestMarkDemoForDelete> msg( pNetPacket );

	// Get the info from the message
	CSteamID authorID( msg.Hdr().client_steam_id() );
	CSteamID ownerID( msg.Body().cloud_owner_id() );
	UGCHandle_t demoHandle( msg.Body().ugc_handle() );

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestMarkDemoForDelete: owner: %u, author: %u, demo: %llu\n", 
		ownerID.GetAccountID(), authorID.GetAccountID(), demoHandle );

	// TEMP - Testing buildbot dependency break
	// set up a protobuf message to send the data back to client
	CProtoBufMsg<CMsgPlaytestTestMessage> msg_response( k_EMsgGCPlaytestTestMessage );
	msg_response.Body().set_test_number( 1 );
	msg_response.Body().set_test_number_two( 2 );
	msg_response.Body().set_test_number_three( 3 );
	// send the completed messages
	GGCEcon()->BSendGCMsgToClient( authorID, msg_response );


	CSchPlaytestAuthorDemoList schDemoList;
	schDemoList.m_unDemoUGCHandle = demoHandle;

	// find the row for this demo - excessively narrow search, but might as well
	CSQLAccess sqlAccess;
	const char *sQuery =	"SELECT * "
							"FROM PlaytestAuthorDemoList "
							"WHERE DemoUGCHandle = ? AND "
							"MapAuthorAccountID = ? AND "
							"CloudOwnerAccountID = ? AND MarkedForDelete = 0";

	sqlAccess.AddBindParam( demoHandle );
	sqlAccess.AddBindParam( authorID.GetAccountID() );
	sqlAccess.AddBindParam( ownerID.GetAccountID() );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "RetrieveDemos", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return k_EGCMsgResponseServerError;
	}

	AssertMsg( sqlAccess.GetResultSetCount() == 1, "CGCJobPlaytestMarkDemoForDelete: Result set != 1" );
	
	int nResultSetRowCount = sqlAccess.GetResultSetRowCount( 0 );
	AssertMsg( nResultSetRowCount <= 1, "CGCJobPlaytestMarkDemoForDelete: Row count not what expected." );

	if ( nResultSetRowCount > 0 )
	{
		CSchPlaytestAuthorDemoList schRecord;
		schRecord.m_unDemoUGCHandle = demoHandle;
		schRecord.m_unMapAuthorAccountID = authorID.GetAccountID();
		schRecord.m_unCloudOwnerAccountID = ownerID.GetAccountID();
		schRecord.m_unMarkedForDelete = true;

		if ( !sqlAccess.BYieldingUpdateRecord( schRecord,
			 CSET_3_COL( CSchPlaytestAuthorDemoList, k_iField_unDemoUGCHandle, k_iField_unMapAuthorAccountID, k_iField_unCloudOwnerAccountID ),
			 CSET_1_COL( CSchPlaytestAuthorDemoList, k_iField_unMarkedForDelete) ) )
		{
			return k_EGCMsgResponseUnknownError;
		}
	}

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobPlaytestMarkDemoForDelete, "CGCJobPlaytestMarkDemoForDelete", k_EMsgGCPlaytestMarkDemoForDelete, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCPlaytestRetrieveDemoHandles message.
//-----------------------------------------------------------------------------
class CGCJobPlaytestRetrieveMarkedForDeleteDemos : public CGCEconJob
{
public:
	CGCJobPlaytestRetrieveMarkedForDeleteDemos( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobPlaytestRetrieveMarkedForDeleteDemos::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgPlaytestRetrieveDemoHandles> msg( pNetPacket );

	// Make sure this user is logged in
	CSteamID ownerID( msg.Hdr().client_steam_id() );
	//CSteamID authorID( msg.Body().author_id() );

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestRetrieveMarkedForDeleteDemos: owner: %u\n", 
		ownerID.GetAccountID() );

	// we want rows which are in our cloud and are marked for deletion
	CSQLAccess sqlAccess;
	const char *sQuery =	"SELECT DemoUGCHandle "
							"FROM PlaytestAuthorDemoList "
							"WHERE CloudOwnerAccountID = ? AND MarkedForDelete != 0";

	sqlAccess.AddBindParam( ownerID.GetAccountID() );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "RetrieveDemos", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return k_EGCMsgResponseServerError;
	}

	// set up a protobuf message to send all handles for this steamID back to client
	CProtoBufMsg<CMsgPlaytestRetrieveDemoHandlesResponse> msg_response( k_EMsgGCPlaytestRetrieveMarkedForDeleteDemosResponse );
	msg_response.Body().set_author_id( ownerID.GetAccountID() );

	int nResultSetCount = sqlAccess.GetResultSetCount();

	for ( int i = 0; i < nResultSetCount; ++i )
	{
		int nResultSetRowCount = sqlAccess.GetResultSetRowCount( i );

		for ( int j = 0; j < nResultSetRowCount; ++j )
		{
			CSQLRecord record = sqlAccess.GetResultRecord(i, j);
			UGCHandle_t demoHandle;
			record.BGetUint64Value( 0, &demoHandle );

			// add the demohandle & map ID to the demo response protobuf
			msg_response.Body().add_ugc_handle( demoHandle ); 
		}
	}

	// send the completed messages
	GGCEcon()->BSendGCMsgToClient( ownerID, msg_response );

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobPlaytestRetrieveMarkedForDeleteDemos, "CGCJobPlaytestRetrieveMarkedForDeleteDemos", k_EMsgGCPlaytestRetrieveMarkedForDeleteDemos, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCPlaytestMarkDemoNotNew message.
//-----------------------------------------------------------------------------
class CGCJobPlaytestMarkDemoNotNew : public CGCEconJob
{
public:
	CGCJobPlaytestMarkDemoNotNew( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobPlaytestMarkDemoNotNew::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgPlaytestMarkDemoForDelete> msg( pNetPacket );

	// Get the info from the message
	CSteamID requesterID( msg.Hdr().client_steam_id() );
	UGCHandle_t demoHandle( msg.Body().ugc_handle() );

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestMarkDemoNotNew: requester: %u, demo: %llu\n", 
		requesterID.GetAccountID(), demoHandle );

	CSchPlaytestAuthorDemoList schDemoList;
	schDemoList.m_unDemoUGCHandle = demoHandle;

	// find the row for this demo - excessively narrow search, but might as well
	CSQLAccess sqlAccess;
	const char *sQuery =	"SELECT * "
							"FROM PlaytestAuthorDemoList "
							"WHERE DemoUGCHandle = ? AND MarkedAsNew = 1";

	sqlAccess.AddBindParam( demoHandle );
	
	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "RetrieveDemos", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return k_EGCMsgResponseServerError;
	}

	AssertMsg( sqlAccess.GetResultSetCount() == 1, "CGCJobPlaytestMarkDemoForDelete: Result set != 1" );

	int nResultSetRowCount = sqlAccess.GetResultSetRowCount( 0 );
	AssertMsg( nResultSetRowCount <= 1, "CGCJobPlaytestMarkDemoForDelete: Row count not what expected." );

	if ( nResultSetRowCount > 0 )
	{
		CSchPlaytestAuthorDemoList schRecord;
		schRecord.m_unDemoUGCHandle = demoHandle;
		schRecord.m_unMarkedAsNew = false;

		if ( !sqlAccess.BYieldingUpdateRecord( schRecord,
			CSET_1_COL( CSchPlaytestAuthorDemoList, k_iField_unDemoUGCHandle ),
			CSET_1_COL( CSchPlaytestAuthorDemoList, k_iField_unMarkedAsNew ) ) )
		{
			return k_EGCMsgResponseUnknownError;
		}
	}

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobPlaytestMarkDemoNotNew, "CGCJobPlaytestMarkDemoNotNew", k_EMsgGCPlaytestMarkDemoNotNew, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCPlaytestRetrieveNewDemoCount message.
//-----------------------------------------------------------------------------
class CGCJobPlaytestRetrieveNewDemoCount : public CGCEconJob
{
public:
	CGCJobPlaytestRetrieveNewDemoCount( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobPlaytestRetrieveNewDemoCount::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgPlaytestRetrieveDemoHandles> msg( pNetPacket );

	// Make sure this user is logged in
	CSteamID ownerID( msg.Hdr().client_steam_id() );
	//CSteamID authorID( msg.Body().author_id() );

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestRetrieveNewDemoCount: owner: %u\n", 
		ownerID.GetAccountID() );

	// we want the count of new demos for each map authored by the requester
	CSQLAccess sqlAccess;
	const char *sQuery =	"SELECT MapID, SUM( MarkedAsNew ) "
							"FROM PlaytestAuthorDemoList "
							"WHERE MapAuthorAccountID = ? AND MarkedForDelete <= 0 "
							"GROUP BY MapID";

	sqlAccess.AddBindParam( ownerID.GetAccountID() );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "RetrieveNewDemoCount", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return k_EGCMsgResponseServerError;
	}

	// set up a protobuf message to send the results back to client
	CProtoBufMsg<CMsgPlaytestRetrieveNewDemoCountResponse> msg_response( k_EMsgGCPlaytestRetrieveNewDemoCountResponse );

	int nResultSetCount = sqlAccess.GetResultSetCount();

	for ( int i = 0; i < nResultSetCount; ++i )
	{
		int nResultSetRowCount = sqlAccess.GetResultSetRowCount( i );

		for ( int j = 0; j < nResultSetRowCount; ++j )
		{
			CSQLRecord record = sqlAccess.GetResultRecord(i, j);
			PublishedFileId_t mapID;
			uint32 demoCount;
			record.BGetUint64Value( 0, &mapID );
			record.BGetUint32Value( 1, &demoCount );

			// add the demohandle & map ID to the demo response protobuf
			msg_response.Body().add_map_id( mapID ); 
			msg_response.Body().add_count( demoCount );
		}
	}

	// send the completed messages
	GGCEcon()->BSendGCMsgToClient( ownerID, msg_response );

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobPlaytestRetrieveNewDemoCount, "CGCJobPlaytestRetrieveNewDemoCount", k_EMsgGCPlaytestRetrieveNewDemoCount, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCPlaytestRetrieveDemoPlayersForMap message.
//-----------------------------------------------------------------------------
class CGCJobPlaytestRetrieveDemoPlayersForMap : public CGCEconJob
{
public:
	CGCJobPlaytestRetrieveDemoPlayersForMap( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobPlaytestRetrieveDemoPlayersForMap::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgPlaytestRetrieveDemoPlayersForMap> msg( pNetPacket );

	// Make sure this user is logged in
	CSteamID ownerID( msg.Hdr().client_steam_id() );
	PublishedFileId_t mapID( msg.Body().map_id() );

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestRetrieveDemoPlayersForMap: author: %u, mapID: %llu\n", 
		ownerID.GetAccountID(), mapID );

	// we want rows which match our author id and are not marked for deletion (so we don't get double when
	// a demo has been uploaded to the author's cloud but not yet removed from the player's)
	CSQLAccess sqlAccess;
	const char *sQuery =	"SELECT PlayerAccountID, SUM( MarkedAsNew ) "
							"FROM PlaytestAuthorDemoList "
							"WHERE MapID = ? AND MarkedForDelete = 0 "
							"GROUP BY PlayerAccountID";

	sqlAccess.AddBindParam( mapID );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "RetrieveDemos", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return k_EGCMsgResponseServerError;
	}

	// set up a protobuf message to send the data back to client
	CProtoBufMsg<CMsgPlaytestRetrieveDemoPlayersForMapResponse> msg_response( k_EMsgGCPlaytestRetrieveDemoPlayersForMapResponse );

	int nResultSetCount = sqlAccess.GetResultSetCount();

	for ( int i = 0; i < nResultSetCount; ++i )
	{
		int nResultSetRowCount = sqlAccess.GetResultSetRowCount( i );

		for ( int j = 0; j < nResultSetRowCount; ++j )
		{
			CSQLRecord record = sqlAccess.GetResultRecord(i, j);
			uint32 playerID;
			uint32 newCount;
			record.BGetUint32Value( 0, &playerID );
			record.BGetUint32Value( 1, &newCount );

			// add the data to the response protobuf
			msg_response.Body().add_player_id( playerID );
			msg_response.Body().add_new_count( newCount );
		}
	}

	// send the completed messages
	GGCEcon()->BSendGCMsgToClient( ownerID, msg_response );

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobPlaytestRetrieveDemoPlayersForMap, "CGCJobPlaytestRetrieveDemoPlayersForMap", k_EMsgGCPlaytestRetrieveDemoPlayersForMap, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCCommunityMapAddQueueHistoryEntry message.
//-----------------------------------------------------------------------------
class CGCJobCommunityMapAddQueueHistoryEntry : public CGCEconJob
{
public:
	CGCJobCommunityMapAddQueueHistoryEntry( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobCommunityMapAddQueueHistoryEntry::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgCommunityMapAddQueueHistoryEntry_t> msg( pNetPacket );

	CSteamID ownerID( msg.Hdr().m_ulSteamID );
	if ( ownerID.IsValid() == false )
	{
		EmitError( SPEW_GC, "CGCJobCommunityMapAddQueueHistoryEntry: Malformed Steam ID (%d)!\n", msg.Hdr().m_ulSteamID );
		return k_EGCMsgResponseServerError;
	}

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobCommunityMapAddQueueHistoryEntry: owner: %d (%d)\n", 
		ownerID.GetAccountID(), msg.Hdr().m_ulSteamID );

	// Find a previous entry for this map for this user
	CSQLAccess sqlAccess;
	const char *sQuery =	"SELECT UserID, MapID, PlayTime, CompletionTime "
							"FROM CommunityMapQueueHistoryList "
							"WHERE UserID = ? AND MapID = ?";

	sqlAccess.AddBindParam( ownerID.GetAccountID() );
	sqlAccess.AddBindParam( msg.Body().m_unPublishedFileID );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "RetrieveQueueHistoryEntry", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return k_EGCMsgResponseServerError;
	}
	
	// Check if a result was already found, or if this is a new map to add an entry for
	int nResultSetCount = sqlAccess.GetResultSetRowCount( 0 );
	if ( nResultSetCount != 0 )
	{
		CSQLRecord record = sqlAccess.GetResultRecord( 0, 0 );
		CSchCommunityMapQueueHistoryList schHistoryEntry;
		record.BGetUint32Value( 0, &schHistoryEntry.m_unUserID );
		record.BGetUint64Value( 1, &schHistoryEntry.m_unMapID );
		record.BGetUint32Value( 2, &schHistoryEntry.m_unPlayTime );
		record.BGetUint32Value( 3, &schHistoryEntry.m_unCompletionTime );

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobCommunityMapAddQueueHistoryEntry: Found previous entry (%d:%d:%d:%d)\n",
			schHistoryEntry.m_unUserID, schHistoryEntry.m_unMapID, schHistoryEntry.m_unPlayTime, schHistoryEntry.m_unCompletionTime );

		// If they've specified a time and it doesn't match what we have, take it
		if ( msg.Body().m_unPlayedTime )
		{
			schHistoryEntry.m_unPlayTime = msg.Body().m_unPlayedTime;
		}

		if ( msg.Body().m_unCompletionTime  )
		{
			schHistoryEntry.m_unCompletionTime = msg.Body().m_unCompletionTime;
		}

		// Keying off of our user ID and map ID, change the underlying times
		static const CColumnSet csetWhere = CSET_2_COL( CSchCommunityMapQueueHistoryList, k_iField_unUserID, k_iField_unMapID );
		static const CColumnSet csetUpdate = CSET_2_COL( CSchCommunityMapQueueHistoryList, k_iField_unPlayTime, k_iField_unCompletionTime );

		// If an entry exists, then we're going to modify its parameters to update the times
		sqlAccess.BYieldingUpdateRecord( schHistoryEntry, csetWhere, csetUpdate );
	}
	else
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobCommunityMapAddQueueHistoryEntry: Adding new entry (%d:%d:%d:%d)\n",
			ownerID.GetAccountID(), msg.Body().m_unPublishedFileID, msg.Body().m_unPlayedTime, msg.Body().m_unCompletionTime );

		// Otherwise, we're going to add this into the table as a new entry
		CSchCommunityMapQueueHistoryList schHistoryEntry;

		schHistoryEntry.m_unMapID = msg.Body().m_unPublishedFileID;
		schHistoryEntry.m_unUserID = ownerID.GetAccountID();
		schHistoryEntry.m_unPlayTime = msg.Body().m_unPlayedTime;
		schHistoryEntry.m_unCompletionTime = msg.Body().m_unCompletionTime;

		sqlAccess.BYieldingInsertRecord( &schHistoryEntry );
	}

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobCommunityMapAddQueueHistoryEntry, "CGCJobCommunityMapAddQueueHistoryEntry", k_EMsgGCCommunityMapAddQueueHistoryEntry, k_EServerTypeGC );

// FIXME: JDW - Convert to an SOCache!

//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCCommunityGetQueueHistory message.
//-----------------------------------------------------------------------------
class CGCJobCommunityMapGetQueueHistory : public CGCEconJob
{
public:
	CGCJobCommunityMapGetQueueHistory( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobCommunityMapGetQueueHistory::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg<MsgCommunityMapGetQueueHistory_t> msg( pNetPacket );

	CSteamID ownerID( msg.Hdr().m_ulSteamID );
	if ( ownerID.IsValid() == false )
	{
		EmitError( SPEW_GC, "CGCJobCommunityMapAddQueueHistoryEntry: Malformed Steam ID (%d)!\n", msg.Hdr().m_ulSteamID );
		return k_EGCMsgResponseServerError;
	}

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobCommunityMapGetQueueHistory: owner: %d\n", 
		ownerID.GetAccountID() );

	// we want rows which are in our cloud and are marked for deletion
	CSQLAccess sqlAccess;
	
	// We want to find all maps this user has completed, using the start index and number of items to return as boundaries
	const char *sQuery =
		"SELECT TotalRows, MapID, PlayTime, CompletionTime "
		"FROM  ( "
			"SELECT ROW_NUMBER() OVER (ORDER BY MapID DESC) AS Row, COUNT(*) OVER () AS TotalRows, * "
			"FROM ( "
				"SELECT * FROM CommunityMapQueueHistoryList WHERE UserID = ? "
			") AS MAPS "
		") AS RESULTS "
		" WHERE Row BETWEEN ? AND ?";
	
	
	sqlAccess.AddBindParam( ownerID.GetAccountID() );
	sqlAccess.AddBindParam( msg.Body().m_unStartIndex );
	sqlAccess.AddBindParam( msg.Body().m_unStartIndex+msg.Body().m_unNumItems );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "RetrieveQueueHistory", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to query for queue history!\n" );
		return k_EGCMsgResponseServerError;
	}

	// set up a protobuf message to send the results back to client
	CProtoBufMsg<CMsgCommunityMapAddQueueHistoryEntry> msg_response( k_EMsgGCCommunityGetQueueHistoryResponse );

	uint32 nTotalRows = 0;

	int nResultSetCount = sqlAccess.GetResultSetCount();
	for ( int i = 0; i < nResultSetCount; ++i )
	{
		int nResultSetRowCount = sqlAccess.GetResultSetRowCount( i );
		for ( int j = 0; j < nResultSetRowCount; ++j )
		{
			PublishedFileId_t mapID;
			uint32	unPlayTime;
			uint32	unCompletionTime;

			CSQLRecord record = sqlAccess.GetResultRecord( i, j );
			record.BGetUint32Value( 0, &nTotalRows );
			record.BGetUint64Value( 1, &mapID );
			record.BGetUint32Value( 2, &unPlayTime );
			record.BGetUint32Value( 3, &unCompletionTime );

			// Build up the message
			msg_response.Body().add_map_id( mapID ); 
			msg_response.Body().add_played_time( unPlayTime ); 
			msg_response.Body().add_completion_time( unCompletionTime ); 
		}
	}

	// Return information on how many results we have
	msg_response.Body().set_total_count( nTotalRows );

	// send the completed messages
	GGCEcon()->BSendGCMsgToClient( ownerID, msg_response );

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobCommunityMapGetQueueHistory, "CGCJobCommunityMapGetQueueHistory", k_EMsgGCCommunityGetQueueHistory, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCPlaytestReportDemoSession message.
//-----------------------------------------------------------------------------
class CGCJobPlaytestReportDemoSession : public CGCEconJob
{
public:
	CGCJobPlaytestReportDemoSession( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobPlaytestReportDemoSession::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgPlaytestReportDemoSession> msg( pNetPacket );

	// Get the info from the message
	CSteamID playerID( msg.Hdr().client_steam_id() );
	CSteamID authorID( msg.Body().author_id() );
	//UGCHandle_t demoHandle( msg.Body().ugc_handle() );
	PublishedFileId_t mapID( msg.Body().map_id() );
	UGCHandle_t mapFileID( msg.Body().map_file_id() );

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestReportDemoSession: author: %u, player: %u, mapID: %llu, mapFileID: %llu\n", 
		authorID.GetAccountID(), playerID.GetAccountID(), mapID, mapFileID );

	// check if the map data is already listed in the mapdata table
	// if so get its index for use in the new demo row
	// if not, add the info to the mapdata table and get the new index

	CSQLAccess sqlAccess;
	const char *sQuery =	"SELECT ID "
							"FROM PlaytestMapData "
							"WHERE MapFileID = ?";

	sqlAccess.AddBindParam( mapFileID );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "FindMapData", sQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read community maps\n" );
		return k_EGCMsgResponseUnknownError;
	}

	// if we get no reply
	if ( sqlAccess.GetResultSetRowCount( 0 ) == 0 )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestReportDemoSession: No results from FindMapData search.\n" );
		// Add the map to the PlaytestMapData table
		CSchPlaytestMapData schPlaytestMapData;
		schPlaytestMapData.m_unMapID = mapID;
		schPlaytestMapData.m_unMapFileID = mapFileID;
		schPlaytestMapData.m_unMapAuthorAccountID = authorID.GetAccountID();

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestReportDemoSession: Adding map data:\n"
			"      MapID: %llu   MapFileID: %llu   MapAuthorAccountID: %u\n",
				   schPlaytestMapData.m_unMapID,  schPlaytestMapData.m_unMapFileID, schPlaytestMapData.m_unMapAuthorAccountID );

		//add the record
		if ( !sqlAccess.BYieldingInsertRecord( &schPlaytestMapData ) )
		{
			EmitError( SPEW_GC, "Failed to add map record!\n" );
			return k_EGCMsgResponseUnknownError;
		}

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestReportDemoSession: Added New Map. Querying for its index with: %s\n", sQuery );

		// re-add the mapHandle bind param
		sqlAccess.ClearParams();
		sqlAccess.AddBindParam( mapFileID );

		// get the index of the new insertion
		if ( !sqlAccess.BYieldingExecute( "FindMapData", sQuery ) )
		{
			EmitError( SPEW_GC, "Unable to read community maps\n" );
			return k_EGCMsgResponseUnknownError;
		}

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestReportDemoSession: Map Query Processed with %d result sets and %d row counts.\n", sqlAccess.GetResultSetCount(), sqlAccess.GetResultSetRowCount( 0 ) );

		if ( sqlAccess.GetResultSetRowCount( 0 ) == 0 )
		{
			// still no record??
			EmitError( SPEW_GC, "Failed to read map record.\n" );
			return k_EGCMsgResponseUnknownError;
		}
	}
	else
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestReportDemoSession: Found results from first FindMapData search.\n" );
	}
	
	// get the index of the map to use as a foreign key
	AssertMsg( sqlAccess.GetResultSetCount() == 1, "CGCJobPlaytestReportDemoSession: Result set != 1" );

	AssertMsg( sqlAccess.GetResultSetRowCount( 0 ) == 1, "CGCJobPlaytestReportDemoSession: Row count not what expected." );

	uint32 nMapIndex;

	CSQLRecord record = sqlAccess.GetResultRecord( 0, 0 );
	record.BGetUint32Value( 0, &nMapIndex );

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestReportDemoSession: Map Data Index: %u\n", nMapIndex );

	// capture session id
	const char *sessionIDQuery =	"SELECT MAX(SessionNumber) "
									"FROM PlaytestDemoData "
									"WHERE PlayerAccountID = ?";

	sqlAccess.ClearParams();
	sqlAccess.AddBindParam( playerID.GetAccountID() );

	// Do our query 
	if ( !sqlAccess.BYieldingExecute( "FindSessionID", sessionIDQuery ) )
	{
		EmitError( SPEW_GC, "Unable to read session IDs\n" );
		return k_EGCMsgResponseUnknownError;
	}

	uint32 nNewSessionID;

	// if we get no results
	if ( sqlAccess.GetResultSetRowCount( 0 ) == 0 )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestReportDemoSession: No results from FindSessionID search.\n" );
		nNewSessionID = 1;
	}
	else
	{
		// otherwise take the next sessionID in order
		CSQLRecord record = sqlAccess.GetResultRecord( 0, 0 );
		record.BGetUint32Value( 0, &nNewSessionID );
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestReportDemoSession: Previous max session number: %u\n", nNewSessionID );
		++nNewSessionID;
	}


	// Add the new row to the database
	int nDemoCount = msg.Body().ugc_handle_size();
	for ( int i = 0; i < nDemoCount; ++i )
	{
		CSchPlaytestDemoData schNewDemo;
		schNewDemo.m_unDemoUGCHandle = msg.Body().ugc_handle( i );
		schNewDemo.m_unMapDataIndex = nMapIndex;
		schNewDemo.m_unPlayerAccountID = playerID.GetAccountID();
		schNewDemo.m_unCloudOwnerAccountID = playerID.GetAccountID();
		schNewDemo.m_unSessionNumber = nNewSessionID;
		schNewDemo.m_unDemoNumInSession = msg.Body().num_in_session( i );
		schNewDemo.m_unMarkedForDelete = 0;
		schNewDemo.m_unMarkedAsNew = 1;

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CGCJobPlaytestReportDemoSession: Adding new record:\n"
			"      DemoUGCHandle: %llu    MapDataIndex: %u    PlayerAccountID: %u    CloudOwnerAccountID: %u\n"
			"      SessionNumber: %u    DemoNumberInSession: %u    MarkedForDelete: %u    MarkedAsNew: %u\n",
				   schNewDemo.m_unDemoUGCHandle, schNewDemo.m_unMapDataIndex, schNewDemo.m_unPlayerAccountID, schNewDemo.m_unCloudOwnerAccountID,
				   schNewDemo.m_unSessionNumber, schNewDemo.m_unDemoNumInSession, schNewDemo.m_unMarkedForDelete, schNewDemo.m_unMarkedAsNew );

		// Add the record
		if ( !sqlAccess.BYieldingInsertRecord( &schNewDemo ) )
		{
			EmitError( SPEW_GC, "Failed to add demo!\n" );
			return k_EGCMsgResponseUnknownError;
		}
	}
	
	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCJobPlaytestReportDemoSession, "CGCJobPlaytestReportDemoSession", k_EMsgGCPlaytestReportDemoSession, k_EServerTypeGC );




#endif //GC_DLL
