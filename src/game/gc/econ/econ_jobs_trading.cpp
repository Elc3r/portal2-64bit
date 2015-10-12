//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that interact with CTradingSession
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "econ_trading_session.h"

#include "rtime.h"
#include "gcsdk/accountdetails.h"
#include "gcsdk/gcmsg.h"
#include "gcsdk/sqlaccess/sqlaccess.h"
#include "econ_gcmessages.h"
#include "econ_sharedobjectcache.h"
#include "gcsdk/enumutils.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//---------------------------------------------------------------------------------

GCConVar cv_trading_disabled( "cv_trading_disabled", "0" );
GCConVar cv_trading_time_between_trade_requests( "cv_trading_time_between_trade_requests", "30" );
GCConVar cv_trading_time_between_trade_requests_penalty( "cv_trading_time_between_trade_requests_penalty", "120" );
GCConVar cv_trading_min_declined_before_penalty( "cv_trading_min_declined_before_penalty", "5" );
GCConVar cv_trading_declined_ratio_for_penalty( "cv_trading_declined_ratio_for_penalty", "0.5" );

const uint16 iCannotTradeAttribDefIndex = 153;

enum ESteamEconTradeResponse
{
	k_ESteamEconTradeResponse_Invalid				 = -1,
	k_ESteamEconTradeResponse_Accepted				= 0,
	k_ESteamEconTradeResponse_Declined				= 1,
	k_ESteamEconTradeResponse_TradeBanned_Initiator	= 2,
	k_ESteamEconTradeResponse_TradeBanned_Target	= 3,
	k_ESteamEconTradeResponse_Target_Already_Trading= 4,
	k_ESteamEconTradeResponse_Disabled				= 5,
	k_ESteamEconTradeResponse_NotLoggedIn			= 6,
	k_ESteamEconTradeResponse_Cancel				= 7,
	k_ESteamEconTradeResponse_TooSoon				= 8,
	k_ESteamEconTradeResponse_TooSoonPenalty		= 9,
	k_ESteamEconTradeResponse_ConnectionFailed		= 10,
	k_ESteamEconTradeResponse_Already_Trading		= 11,
	k_ESteamEconTradeResponse_Already_Has_Trade_Request = 12,
	k_ESteamEconTradeResponse_NoResponse			= 13,
	k_ESteamEconTradeResponse_CyberCafe_Initiator	= 14,
	k_ESteamEconTradeResponse_CyberCafe_Target		= 15,
	k_ESteamEconTradeResponse_SchoolLab_Initiator	= 16,
	k_ESteamEconTradeResponse_SchoolLab_Target		= 17,
};

ENUMSTRINGS_START( ESteamEconTradeResponse )
	{ k_ESteamEconTradeResponse_Invalid, "Invalid" },
	{ k_ESteamEconTradeResponse_Accepted, "Accepted" },
	{ k_ESteamEconTradeResponse_Declined, "Declined" },
	{ k_ESteamEconTradeResponse_TradeBanned_Initiator, "TradeBanned_Initiator" },
	{ k_ESteamEconTradeResponse_TradeBanned_Target, "TradeBanned_Target" },
	{ k_ESteamEconTradeResponse_Target_Already_Trading, "Target_Already_Trading" },
	{ k_ESteamEconTradeResponse_Disabled, "Disabled" },
	{ k_ESteamEconTradeResponse_NotLoggedIn, "NotLoggedIn" },
	{ k_ESteamEconTradeResponse_Cancel, "Cancel" },
	{ k_ESteamEconTradeResponse_TooSoon, "TooSoon" },
	{ k_ESteamEconTradeResponse_TooSoonPenalty, "TooSoonPenalty" },
	{ k_ESteamEconTradeResponse_ConnectionFailed, "ConnectionFailed" },
	{ k_ESteamEconTradeResponse_Already_Trading, "Already_Trading" },
	{ k_ESteamEconTradeResponse_Already_Has_Trade_Request, "Already_Has_Trade_Request" },
	{ k_ESteamEconTradeResponse_NoResponse, "NoResponse" },
	{ k_ESteamEconTradeResponse_CyberCafe_Initiator, "CyberCafe_Initiator" },
	{ k_ESteamEconTradeResponse_CyberCafe_Target, "CyberCafe_Target" },
	{ k_ESteamEconTradeResponse_SchoolLab_Initiator, "SchoolLab_Initiator" },
	{ k_ESteamEconTradeResponse_SchoolLab_Target, "SchoolLab_Target" },
ENUMSTRINGS_REVERSE( ESteamEconTradeResponse, k_ESteamEconTradeResponse_Invalid );

/**
 * Send a message indicating that the trading session is closed.
 * @param steamID
 * @param eReason
 */
void SendSessionClosedMessage( const CSteamID &steamID, EGCMsgSessionClosed eReason )
{
	GCSDK::CGCMsg<MsgGCTrading_SessionClosed_t> msg( k_EMsgGCTrading_SessionClosed );
	msg.Body().m_eReason = eReason;
	GGCBase()->BSendGCMsgToClient( steamID.ConvertToUint64(), msg );
}

/**
 * Send a message to the initiator telling the status of a trade request
 * @param steamID
 * @param eResponse
 */
static void SendTradeRequestResponseMessage( const CSteamID &steamID, EGCMsgInitiateTradeResponse eResponse, uint32 unTradeRequestID = 0 )
{
	GCSDK::CGCMsg<MsgGCTrading_InitiateTradeResponse_t> msg( k_EMsgGCTrading_InitiateTradeResponse );
	msg.Body().m_eResponse = eResponse;
	msg.Body().m_unTradeRequestID = unTradeRequestID;
	GGCBase()->BSendGCMsgToClient( steamID.ConvertToUint64(), msg );
}

/**
 * Send an update message to both clients with the contents of the entire trade
 * @param pTradingSession
 */
static void SendTradeUpdateMessage( CTradingSession *pTradingSession )
{
	GCSDK::CGCMsg<MsgGCTrading_UpdateTradeInfo_t> msg( k_EMsgGCTrading_UpdateTradeInfo );
	msg.Body().m_unSessionVersion = pTradingSession->GetVersion();

	for ( int iParty = 0; iParty < 2; iParty++ )
	{
		const CTradingSession::party_data_t *pParty = pTradingSession->GetParty(iParty);

		// Showcase items first
		for ( int i = 0; i < MAX_SHOWCASE_ITEMS_PER_TRADE; i++ )
		{
			msg.AddUint64Data( pParty->giaShowcaseItems[i] );
		}

		// Then the trade items
		for ( int i = 0; i < MAX_ITEMS_PER_TRADE; i++ )
		{
			msg.AddUint64Data( pParty->giaItems[i] );
		}
	}

	GGCBase()->BSendGCMsgToClient( pTradingSession->GetSteamIDPartyA().ConvertToUint64(), msg );
	GGCBase()->BSendGCMsgToClient( pTradingSession->GetSteamIDPartyB().ConvertToUint64(), msg );
}

/**
 * Notifies all users that have requested a trade with the specified player that they are now busy.
 * @param steamID
 */
static void NotifyThatUserStartedTrading( const CSteamID &steamID )
{
	CEconManager::tTradeRequestVector *pTradeRequests = GEconManager()->GetTradeRequestsForUser( steamID );
	if ( pTradeRequests )
	{
		FOR_EACH_VEC( *pTradeRequests, idx )
		{
			TradeRequest_t *pTradeRequest = GEconManager()->GetTradeRequest( (*pTradeRequests)[idx] );
			if ( pTradeRequest )
			{
				SendTradeRequestResponseMessage( pTradeRequest->steamIDPartyA, k_EGCMsgInitiateTradeResponse_Target_Already_Trading );
			}
		}
		GEconManager()->DeleteAllTradeRequestsForUser( steamID );
	}
}

/**
 * Starts a trading session between the two users.  Does no validation!
 * @param steamIDPartyA
 * @param steamIDPartyB
 */
static void YieldingStartTradingSession( const CSteamID steamIDPartyA, const CSteamID steamIDPartyB )
{
	Assert( GGCBase()->IsSteamIDLocked( steamIDPartyA ) );
	Assert( GGCBase()->IsSteamIDLocked( steamIDPartyB ) );

	{
		MEM_ALLOC_CREDIT_( "YieldingStartTradingSession" );

		// Tell the econ server to start a trade between these two people
		CSteamAPIRequest startTradeRequest( k_EHTTPMethodGET, "ISteamEconomy", "StartTrade", 1 );
		startTradeRequest.SetGETParamUInt32( "appid", GGCBase()->GetAppID() );
		startTradeRequest.SetGETParamUInt64( "partya", steamIDPartyA.ConvertToUint64() );
		startTradeRequest.SetGETParamUInt64( "partyb", steamIDPartyB.ConvertToUint64() );
		KeyValuesAD pkvStartTradeResponse( "response" );

		if( !GGCBase()->BYieldingSendHTTPRequest( &startTradeRequest, pkvStartTradeResponse ) )
		{
			return;
		}

		if( !pkvStartTradeResponse->GetBool( "success", false ) )
		{
//			ESteamEconTradeResponse eTradeResponse = GetTradeResponseFromSteamTradeResponse( pkvStartTradeResponse->GetInt( "reason", k_ESteamEconTradeResponse_Invalid ) );
			return;
		}

		// send a message to both party A and B to start the session
		GCSDK::CGCMsg<MsgGCTrading_StartSession_t> msgStart( k_EMsgGCTrading_StartSession );
		msgStart.Body().m_ulSteamIDPartyA = steamIDPartyA.ConvertToUint64();
		msgStart.Body().m_ulSteamIDPartyB = steamIDPartyB.ConvertToUint64();
		// add names
		GCSDK::CAccountDetails *pAccountDetailsPartyA = GGCBase()->YieldingGetAccountDetails( steamIDPartyA );
		msgStart.AddStrData( pAccountDetailsPartyA ? pAccountDetailsPartyA->GetPersonaName() : "" );
		GCSDK::CAccountDetails *pAccountDetailsPartyB = GGCBase()->YieldingGetAccountDetails( steamIDPartyB );
		msgStart.AddStrData( pAccountDetailsPartyB ? pAccountDetailsPartyB->GetPersonaName() : "" );
		// finally send to both parties
		GGCBase()->BSendGCMsgToClient( steamIDPartyA.ConvertToUint64(), msgStart );
		GGCBase()->BSendGCMsgToClient( steamIDPartyB.ConvertToUint64(), msgStart );

		// okay, so now go through all trade requests for each party and tell the other parties that partyA and partyB and now busy
		NotifyThatUserStartedTrading( steamIDPartyA );
		NotifyThatUserStartedTrading( steamIDPartyB );
	}
}

/**
 * Purpose: Adds an audit record to the DB for a trade
 * @param sqlaccess
 * @param steamIDPartyA
 * @param steamIDPartyB
 * @param unNumItemsPartyA
 * @param unNumItemsPartyB
 * @parma unData
 */
void YieldingAddTradeAuditRecord( GCSDK::CSQLAccess *sqlAccess, const CSteamID &steamIDPartyA, const CSteamID &steamIDPartyB, uint32 unNumItemsPartyA, uint32 unNumItemsPartyB, uint32 unData )
{
	// Prepare the audit record
	CSchTradeAudit schTradeAudit;
	schTradeAudit.m_RTime32Stamp = CRTime::RTime32TimeCur();
	schTradeAudit.m_unAccountIDPartyA = steamIDPartyA.GetAccountID();
	schTradeAudit.m_unAccountIDPartyB = steamIDPartyB.GetAccountID();
	schTradeAudit.m_unItemCountPartyA = unNumItemsPartyA;
	schTradeAudit.m_unItemCountPartyB = unNumItemsPartyB;
	schTradeAudit.m_unData = unData;
	// and finally insert it
	DbgVerify( sqlAccess->BYieldingInsertRecord( &schTradeAudit ) );
}

// party A wants to trade with party B
class CGCTrading_InitiateTradeRequest : public CGCGameBaseJob
{
public:
	CGCTrading_InitiateTradeRequest( CGCGameBase *pGC ) : CGCGameBaseJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
};

EGCMsgInitiateTradeResponse GetTradeResponseFromSteamTradeResponse( ESteamEconTradeResponse eSteamResponse )
{
	switch( eSteamResponse )
	{
		case k_ESteamEconTradeResponse_Invalid: return k_EGCMsgInitiateTradeResponse_Service_Unavailable;
		case k_ESteamEconTradeResponse_Accepted: return k_EGCMsgInitiateTradeResponse_Accepted;
		case k_ESteamEconTradeResponse_Declined: return k_EGCMsgInitiateTradeResponse_Declined;
		case k_ESteamEconTradeResponse_TradeBanned_Initiator: return k_EGCMsgInitiateTradeResponse_Trade_Banned_Initiator;
		case k_ESteamEconTradeResponse_TradeBanned_Target: return k_EGCMsgInitiateTradeResponse_Trade_Banned_Target;
		case k_ESteamEconTradeResponse_Target_Already_Trading: return k_EGCMsgInitiateTradeResponse_Target_Already_Trading;
		case k_ESteamEconTradeResponse_Disabled: return k_EGCMsgInitiateTradeResponse_Disabled;
		case k_ESteamEconTradeResponse_NotLoggedIn: return k_EGCMsgInitiateTradeResponse_NotLoggedIn;
		case k_ESteamEconTradeResponse_Cancel: return k_EGCMsgInitiateTradeResponse_Cancel;
		case k_ESteamEconTradeResponse_TooSoon: return k_EGCMsgInitiateTradeResponse_TooSoon;
		case k_ESteamEconTradeResponse_TooSoonPenalty: return k_EGCMsgInitiateTradeResponse_TooSoonPenalty;
		case k_ESteamEconTradeResponse_ConnectionFailed: return k_EGCMsgInitiateTradeResponse_Service_Unavailable;
		case k_ESteamEconTradeResponse_Already_Trading: return k_EGCMsgInitiateTradeResponse_Target_Already_Trading;
		case k_ESteamEconTradeResponse_Already_Has_Trade_Request: return k_EGCMsgInitiateTradeResponse_Target_Already_Trading;
		case k_ESteamEconTradeResponse_NoResponse: return k_EGCMsgInitiateTradeResponse_Declined;
		case k_ESteamEconTradeResponse_CyberCafe_Initiator: return k_EGCMsgInitiateTradeResponse_Shared_Account_Initiator;
		case k_ESteamEconTradeResponse_CyberCafe_Target: return k_EGCMsgInitiateTradeResponse_Shared_Account_Initiator;
		case k_ESteamEconTradeResponse_SchoolLab_Initiator: return k_EGCMsgInitiateTradeResponse_Shared_Account_Initiator;
		case k_ESteamEconTradeResponse_SchoolLab_Target: return k_EGCMsgInitiateTradeResponse_Shared_Account_Initiator;
		default: return k_EGCMsgInitiateTradeResponse_Service_Unavailable;
	}
}


bool CGCTrading_InitiateTradeRequest::BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
{
	GCSDK::CGCMsg<MsgGCTrading_InitiateTradeRequest_t> msg( pNetPacket );
	CSteamID steamIDPartyA( msg.Hdr().m_ulSteamID );
	CSteamID steamIDPartyB( msg.Body().m_ulOtherSteamID );

	// disallow trading with themselves, as this can cause bad things to happen
	if ( steamIDPartyA == steamIDPartyB )
	{
		GCSDK::EmitWarning( GCSDK::SPEW_GC, SPEW_ALWAYS, "User %s tried to trade with themselves!\n", steamIDPartyA.Render() );
		return true;
	}

	GCSDK::CGCMsg<MsgGCTrading_InitiateTradeRequest_t> msgForward( k_EMsgGCTrading_InitiateTradeRequest );
	msgForward.Body().m_ulOtherSteamID = steamIDPartyA.ConvertToUint64();

	// cannot trade?
	GCSDK::CAccountDetails *pAccountDetails = m_pGCGameBase->YieldingGetAccountDetails( steamIDPartyA );
	CEconUserSession *pUserSessionPartyA = m_pGCGameBase->FindEconUserSession( steamIDPartyA );
	if ( pAccountDetails == NULL || pUserSessionPartyA == NULL )
	{
		SendTradeRequestResponseMessage( steamIDPartyA, k_EGCMsgInitiateTradeResponse_VAC_Banned_Initiator );
		return true;
	}
	/*EGCMsgInitiateTradeResponse*/ uint32 eInitiatorDisallowTradeReason;
	if ( !pUserSessionPartyA->GetEconSOCache()->BAllowedToInitiateTrade( &eInitiatorDisallowTradeReason ) )
	{
		SendTradeRequestResponseMessage( steamIDPartyA, (EGCMsgInitiateTradeResponse)eInitiatorDisallowTradeReason );
		return true;
	}

	// add the initiator's name
	const char* pPlayerName = pAccountDetails->GetPersonaName();
	msgForward.AddStrData( pPlayerName );

	// doing some work, lock both
	m_pGCGameBase->BYieldingLockSteamIDPair( steamIDPartyA, steamIDPartyB );

	// target cannot trade?
	CEconUserSession *pUserSessionPartyB = m_pGCGameBase->FindEconUserSession( steamIDPartyB );
	if ( pUserSessionPartyB == NULL )
	{
		SendTradeRequestResponseMessage( steamIDPartyA, k_EGCMsgInitiateTradeResponse_NotLoggedIn );
		return true;
	}
	/*EGCMsgInitiateTradeResponse*/ uint32 eTargetDisallowTradeReason;
	if ( !pUserSessionPartyB->GetEconSOCache()->BAllowedToRespondToTrade( &eTargetDisallowTradeReason ) )
	{
		SendTradeRequestResponseMessage( steamIDPartyA, (EGCMsgInitiateTradeResponse)eTargetDisallowTradeReason );
		return true;
	}

	// notify if trades are disabled
	if ( cv_trading_disabled.GetInt() != 0 )
	{
		SendTradeRequestResponseMessage( steamIDPartyA, k_EGCMsgInitiateTradeResponse_Disabled );
		return true;
	}

	// if party B is not logged in, notify party A
	pUserSessionPartyB = m_pGCGameBase->FindEconUserSession( steamIDPartyB );
	if ( pUserSessionPartyB == NULL )
	{
		SendTradeRequestResponseMessage( steamIDPartyA, k_EGCMsgInitiateTradeResponse_NotLoggedIn );
		return true;
	}

	// ask the econ server if the user is allowed to trade
	CSteamAPIRequest canTradeRequest( k_EHTTPMethodGET, "ISteamEconomy", "CanTrade", 1 );
	canTradeRequest.SetGETParamUInt32( "appid", GGCBase()->GetAppID() );
	canTradeRequest.SetGETParamUInt64( "steamid", steamIDPartyA.ConvertToUint64() );
	canTradeRequest.SetGETParamUInt64( "targetid", steamIDPartyB.ConvertToUint64() );
	KeyValuesAD pkvCanTradeResponse( "response" );

	if( !m_pGC->BYieldingSendHTTPRequest( &canTradeRequest, pkvCanTradeResponse ) )
	{
		SendTradeRequestResponseMessage( steamIDPartyA, k_EGCMsgInitiateTradeResponse_Service_Unavailable );
		return true;
	}

	if( !pkvCanTradeResponse->GetBool( "success", false ) )
	{
		EGCMsgInitiateTradeResponse eTradeResponse = GetTradeResponseFromSteamTradeResponse( (ESteamEconTradeResponse)pkvCanTradeResponse->GetInt( "reason", k_ESteamEconTradeResponse_Invalid ) );
		SendTradeRequestResponseMessage( steamIDPartyA, eTradeResponse );
		return true;
	}

	// look to see if party B has any trade requests for party A
	// if so, then just treat this as an auto-accept!
	CEconManager::tTradeRequestVector *pTradeRequests = GEconManager()->GetTradeRequestsForUser( steamIDPartyA );
	if ( pTradeRequests )
	{
		FOR_EACH_VEC( *pTradeRequests, idx )
		{
			uint32 unTradeRequestID = (*pTradeRequests)[idx];
			TradeRequest_t *pTradeRequest = GEconManager()->GetTradeRequest( unTradeRequestID );
			if ( pTradeRequest )
			{
				if ( steamIDPartyB == pTradeRequest->steamIDPartyA )
				{
					GEconManager()->DeleteTradeRequest( unTradeRequestID );
					YieldingStartTradingSession( pTradeRequest->steamIDPartyA, pTradeRequest->steamIDPartyB );
					return true;
				}
			}
		}
	}

	// is user still logged in?
	pUserSessionPartyA = m_pGCGameBase->YieldingGetLockedEconUserSession( steamIDPartyA );
	if ( pUserSessionPartyA == NULL )
	{
		return true;
	}

	// already have a trade request outstanding?
	if ( pUserSessionPartyA->GetCurrentTradeRequestID() != 0 && GEconManager()->HasTradeRequest( pUserSessionPartyA->GetCurrentTradeRequestID() ) )
	{
		GCSDK::EmitError( GCSDK::SPEW_GC, "User %s tried to start another trade, but has an outstanding trade request!\n", steamIDPartyA.Render() );
		return true;
	}

	// check to see if this user has tried to do this too soon
	RTime32 rtLastTimeInitiated = pUserSessionPartyA->GetTradeRequestLastTimeInitiated();
	if ( rtLastTimeInitiated != 0 )
	{
		RTime32 rtCurrentTime = CRTime::RTime32TimeCur();
		uint32 unNumDeclined = pUserSessionPartyA->GetNumTradeRequestsDeclined();
		uint32 unNumAccepted = pUserSessionPartyA->GetNumTradeRequestsAccepted();
		float flDeclinedRatio = (float)unNumDeclined / max( 1.0f, (float)unNumDeclined + (float)unNumAccepted );
		bool bInPenalty = ( pUserSessionPartyA->GetNumTradeRequestsDeclined() > (uint32)cv_trading_min_declined_before_penalty.GetInt() && 
							flDeclinedRatio > cv_trading_declined_ratio_for_penalty.GetFloat() );
		RTime32 rtThreshold = CRTime::RTime32DateAdd( rtLastTimeInitiated, bInPenalty ? cv_trading_time_between_trade_requests_penalty.GetInt() : cv_trading_time_between_trade_requests.GetInt(), k_ETimeUnitSecond );
		if ( rtThreshold > rtCurrentTime )
		{
			SendTradeRequestResponseMessage( steamIDPartyA, bInPenalty ? k_EGCMsgInitiateTradeResponse_TooSoonPenalty : k_EGCMsgInitiateTradeResponse_TooSoon );
			return true;
		}
	}

	// passes all checks, create a trade request from party A to party B
	// and record that party A initiated a trade request
	uint32 unTradeRequestID = GEconManager()->CreateTradeRequest( steamIDPartyA, steamIDPartyB );
	pUserSessionPartyA->SetCurrentTradeRequestID( unTradeRequestID );
	pUserSessionPartyA->OnTradeRequestInitiated();

	// forward the request onto party B if they are logged in
	msgForward.Body().m_unTradeRequestID = unTradeRequestID;
	m_pGCGameBase->BSendGCMsgToClient( steamIDPartyB.ConvertToUint64(), msgForward );

	return true;
}
GC_REG_JOB( CGCGameBase, CGCTrading_InitiateTradeRequest, "CGCTrading_InitiateTradeRequest", k_EMsgGCTrading_InitiateTradeRequest, GCSDK::k_EServerTypeGC );

// party B has responded to the request
class CGCTrading_InitiateTradeResponse : public CGCGameBaseJob
{
public:
	CGCTrading_InitiateTradeResponse( CGCGameBase *pGC ) : CGCGameBaseJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
};
bool CGCTrading_InitiateTradeResponse::BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
{
	GCSDK::CGCMsg<MsgGCTrading_InitiateTradeResponse_t> msg( pNetPacket );
	CSteamID steamIDResponder( msg.Hdr().m_ulSteamID );

	// disabled?
	if ( cv_trading_disabled.GetInt() != 0 )
	{
		SendSessionClosedMessage( steamIDResponder, k_EGCMsgSessionClosed_Disabled );
		return true;
	}

	// is there still a trade request?
	uint32 unTradeRequestID = msg.Body().m_unTradeRequestID;
	TradeRequest_t *pTradeRequest = GEconManager()->GetTradeRequest( unTradeRequestID );
	if ( pTradeRequest == NULL )
	{
		SendSessionClosedMessage( steamIDResponder, k_EGCMsgSessionClosed_Canceled );
		return true;
	}

	// make sure we are actually a party in this trade request...(someone spoofed a packet or something?)
	if ( pTradeRequest->steamIDPartyB != steamIDResponder )
	{
		GCSDK::EmitError( GCSDK::SPEW_GC, "User %s tried to accept a trade request for %s!\n", steamIDResponder.Render(), pTradeRequest->steamIDPartyB.Render() );
		SendSessionClosedMessage( steamIDResponder, k_EGCMsgSessionClosed_Canceled );
		return true;
	}

	CSteamID steamIDPartyA = pTradeRequest->steamIDPartyA;
	CSteamID steamIDPartyB = pTradeRequest->steamIDPartyB;
	// remove the trade request
	GEconManager()->DeleteTradeRequest( unTradeRequestID );

	// lock both steam ids
	m_pGCGameBase->BYieldingLockSteamIDPair( steamIDPartyA, steamIDPartyB );

	// is user A logged in?
	CEconUserSession *pUserSessionPartyA = m_pGCGameBase->YieldingGetLockedEconUserSession( steamIDPartyA );
	if ( pUserSessionPartyA == NULL )
	{
		SendSessionClosedMessage( steamIDPartyB, k_EGCMsgSessionClosed_Canceled );
		return true;
	}
	// and their current trade request is with party B?
	if ( pUserSessionPartyA->GetCurrentTradeRequestID() != unTradeRequestID )
	{
		SendSessionClosedMessage( steamIDPartyB, k_EGCMsgSessionClosed_Canceled );
		return true;
	}
	pUserSessionPartyA->SetCurrentTradeRequestID( 0 );

	// party B rejected, let party A know
	if ( msg.Body().m_eResponse != k_EGCMsgInitiateTradeResponse_Accepted )
	{
		SendTradeRequestResponseMessage( steamIDPartyA, k_EGCMsgInitiateTradeResponse_Declined );
		pUserSessionPartyA->IncrementNumTradeRequestsDeclined();
		return true;
	}
	// otherwise, tell party A that party B accepted
	else
	{
		SendTradeRequestResponseMessage( steamIDPartyA, k_EGCMsgInitiateTradeResponse_Accepted );
		pUserSessionPartyA->IncrementNumTradeRequestsAccepted();
	}

	// @note Tom Bui: this should never happen, but apparently it does
	if ( GEconManager()->GetTradingSessionByUser( steamIDPartyA ) != NULL )
	{
		GCSDK::EmitError( GCSDK::SPEW_GC, "Trading (Initiate Trade Response) - user %s shouldn't have a trading session, but does, ignoring initiate trade response from %s\n", steamIDPartyA.Render(), steamIDPartyB.Render() );
		return true;
	}
	if ( GEconManager()->GetTradingSessionByUser( steamIDPartyB ) != NULL )
	{
		GCSDK::EmitError( GCSDK::SPEW_GC, "Trading (Initiate Trade Response) - user %s shouldn't have a trading session, but does, ignoring their initiate trade response!\n", steamIDPartyB.Render() );
		return true;
	}

	// finally accept the trade request
	YieldingStartTradingSession( steamIDPartyA, steamIDPartyB );

	return true;
}
GC_REG_JOB( CGCGameBase, CGCTrading_InitiateTradeResponse, "CGCTrading_InitiateTradeResponse", k_EMsgGCTrading_InitiateTradeResponse, GCSDK::k_EServerTypeGC );

// someone added an item or moved its position
class CGCTrading_SetItem : public CGCGameBaseJob
{
public:
	CGCTrading_SetItem( CGCGameBase *pGC ) : CGCGameBaseJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
};
bool CGCTrading_SetItem::BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
{
	GCSDK::CGCMsg<MsgGCTrading_SetItem_t> msg( pNetPacket );
	CSteamID steamID( msg.Hdr().m_ulSteamID );

	// get the trading session
	CTradingSession *pTradingSession = GEconManager()->GetTradingSessionByUser( steamID );
	if ( pTradingSession == NULL )
	{
		GCSDK::EmitWarning( GCSDK::SPEW_GC, SPEW_ALWAYS, "User %s tried set an item in the trade, but the trade session is gone!\n", steamID.Render() );
		SendSessionClosedMessage( steamID, k_EGCMsgSessionClosed_Canceled );
		return true;
	}

	// add the item or move its position
	pTradingSession->SetItem( steamID, msg.Body().m_unItemID, msg.Body().m_unPosition, msg.Body().m_bShowcase );
	// send an update message regardless
	SendTradeUpdateMessage( pTradingSession );
	return true;
}
GC_REG_JOB( CGCGameBase, CGCTrading_SetItem, "CGCTrading_SetItem", k_EMsgGCTrading_SetItem, GCSDK::k_EServerTypeGC );

// someone removed an item
class CGCTrading_RemoveItem : public CGCGameBaseJob
{
public:
	CGCTrading_RemoveItem( CGCGameBase *pGC ) : CGCGameBaseJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
};
bool CGCTrading_RemoveItem::BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
{
	GCSDK::CGCMsg<MsgGCTrading_RemoveItem_t> msg( pNetPacket );
	CSteamID steamID( msg.Hdr().m_ulSteamID );

	// get the trading session
	CTradingSession *pTradingSession = GEconManager()->GetTradingSessionByUser( steamID );
	if ( pTradingSession == NULL )
	{
		GCSDK::EmitWarning( GCSDK::SPEW_GC, SPEW_ALWAYS, "User %s tried remove an item in the trade, but the trade session is gone!\n", steamID.Render() );
		SendSessionClosedMessage( steamID, k_EGCMsgSessionClosed_Canceled );
		return true;
	}

	// remove the item
	pTradingSession->RemoveItem( steamID, msg.Body().m_unItemID );
	// send an update message regardless
	SendTradeUpdateMessage( pTradingSession );
	return true;
}
GC_REG_JOB( CGCGameBase, CGCTrading_RemoveItem, "CGCTrading_RemoveItem", k_EMsgGCTrading_RemoveItem, GCSDK::k_EServerTypeGC );

static void SendTradeAcceptanceMessage( CTradingSession *pTradingSession )
{
	CSteamID steamIDPartyA = pTradingSession->GetSteamIDPartyA();
	CSteamID steamIDPartyB = pTradingSession->GetSteamIDPartyB();
	bool bIsReadyPartyA = pTradingSession->IsReadyToTrade( steamIDPartyA );
	bool bIsReadyPartyB = pTradingSession->IsReadyToTrade( steamIDPartyB );
	bool bConfirmedByPartyA = pTradingSession->GetTradeConfirmation( steamIDPartyA );
	bool bConfirmedByPartyB = pTradingSession->GetTradeConfirmation( steamIDPartyB );

	// send a message to both party A and B about the current acceptance status
	GCSDK::CGCMsg<MsgGCTrading_ReadinessResponse_t> msgResponse( k_EMsgGCTrading_ReadinessResponse );
	msgResponse.Body().m_unSessionVersion = pTradingSession->GetVersion();
	msgResponse.Body().m_bIsReadyPartyA = bIsReadyPartyA;
	msgResponse.Body().m_bIsReadyPartyB = bIsReadyPartyB;
	msgResponse.Body().m_bConfirmedByPartyA = bConfirmedByPartyA;
	msgResponse.Body().m_bConfirmedByPartyB = bConfirmedByPartyB;
	GGCBase()->BSendGCMsgToClient( steamIDPartyA.ConvertToUint64(), msgResponse );
	GGCBase()->BSendGCMsgToClient( steamIDPartyB.ConvertToUint64(), msgResponse );
}

// change readiness status
class CGCTrading_SetReadiness : public CGCGameBaseJob
{
public:
	CGCTrading_SetReadiness( CGCGameBase *pGC ) : CGCGameBaseJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
};
bool CGCTrading_SetReadiness::BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
{
	GCSDK::CGCMsg<MsgGCTrading_SetReadiness_t> msg( pNetPacket );
	CSteamID steamID( msg.Hdr().m_ulSteamID );

	// get the trading session
	CTradingSession *pTradingSession = GEconManager()->GetTradingSessionByUser( steamID );
	if ( pTradingSession == NULL )
	{
		SendSessionClosedMessage( steamID, k_EGCMsgSessionClosed_Canceled );
		return true;
	}

	// already processing the trade?
	if ( pTradingSession->GetCanModify() == false )
	{
		return true;
	}

	// attempt to set the user as ready
	pTradingSession->SetIsReadyToTrade( steamID, msg.Body().m_bReady, msg.Body().m_unSessionVersion );

	SendTradeAcceptanceMessage( pTradingSession );

	return true;
}

GC_REG_JOB( CGCGameBase, CGCTrading_SetReadiness, "CGCTrading_SetReadiness", k_EMsgGCTrading_SetReadiness, GCSDK::k_EServerTypeGC );

// confirm trade
class CGCTrading_ConfirmOffer : public CGCEconJob
{
public:
	CGCTrading_ConfirmOffer( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
	bool TransferItems( const tTradeItemsVector &items, const CSteamID &steamIDGiver, const CSteamID &steamIDRecipient, GCSDK::CSQLAccess &sqlAccess, CUtlVector< CEconItem* > &oldItems, CUtlVector< CEconItem* > &newItems );
	void CommitItemsToSharedObjectCache( const CSteamID &steamID, CUtlVector< CEconItem* > &oldItems, CUtlVector< CEconItem* > &newItems );
};
bool CGCTrading_ConfirmOffer::BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
{
	GCSDK::CGCMsg<MsgGCTrading_ConfirmOffer_t> msg( pNetPacket );
	CSteamID steamID( msg.Hdr().m_ulSteamID );

	// get the trading session
	CTradingSession *pTradingSession = GEconManager()->GetTradingSessionByUser( steamID );
	if ( pTradingSession == NULL )
	{
		SendSessionClosedMessage( steamID, k_EGCMsgSessionClosed_Canceled );
		return true;
	}

	CSteamID steamIDPartyA = pTradingSession->GetSteamIDPartyA();
	CSteamID steamIDPartyB = pTradingSession->GetSteamIDPartyB();
	
	// check to make sure they aren't trading with themselves
	if ( steamIDPartyA == steamIDPartyB )
	{
		SendSessionClosedMessage( steamIDPartyA, k_EGCMsgSessionClosed_Disabled );
		GEconManager()->DeleteTradingSession( pTradingSession );
		return true;
	}

	// already processing the trade?
	if ( pTradingSession->GetCanModify() == false )
	{
		return true;
	}

	// attempt to change the acceptance status for this user
	pTradingSession->SetTradeConfirmed( steamID, true, msg.Body().m_unConfirmedSessionVersion );

	SendTradeAcceptanceMessage( pTradingSession );

	// both have accepted, let's finally transfer the items
	if ( pTradingSession->AllowTrade() )
	{
		pTradingSession->SetCanModify( false );

		// lock both steam ids
		if ( !m_pGCGameBase->BYieldingLockSteamIDPair( steamIDPartyA, steamIDPartyB ) )
		{
			SendSessionClosedMessage( steamIDPartyA, k_EGCMsgSessionClosed_Error );
			SendSessionClosedMessage( steamIDPartyB, k_EGCMsgSessionClosed_Error );
			return true;
		}
		// lock from steam trading
		CEconSharedObjectCache *pSOCachePartyA = (CEconSharedObjectCache*)m_pGCGameBase->YieldingGetLockedSOCache( steamIDPartyA );
		CEconSharedObjectCache *pSOCachePartyB = (CEconSharedObjectCache*)m_pGCGameBase->YieldingGetLockedSOCache( steamIDPartyB );
		if ( !pSOCachePartyA || pSOCachePartyA->BIsLockedForTrading() || !pSOCachePartyB || pSOCachePartyB->BIsLockedForTrading() )
		{
			SendSessionClosedMessage( steamIDPartyA, k_EGCMsgSessionClosed_Error );
			SendSessionClosedMessage( steamIDPartyB, k_EGCMsgSessionClosed_Error );
			return true;
		}
		pSOCachePartyA->SetIsLockedForTrading( true );
		pSOCachePartyB->SetIsLockedForTrading( true );

		// make a copy so any changes to the lists in the trading session are ignored (there's a guard in there, but just in case)
		tTradeItemsVector itemsPartyA;
		itemsPartyA = pTradingSession->GetItemsPartyA();
		tTradeItemsVector itemsPartyB; 
		itemsPartyB = pTradingSession->GetItemsPartyB();

		// just in case, if there are no items to trade (and the UI didn't catch it)...
		if ( itemsPartyA.Count() == 0 && itemsPartyB.Count() == 0 )
		{
			SendSessionClosedMessage( steamIDPartyA, k_EGCMsgSessionClosed_NoItems );
			SendSessionClosedMessage( steamIDPartyB, k_EGCMsgSessionClosed_NoItems );
			GEconManager()->DeleteTradingSession( pTradingSession );
			pSOCachePartyA->SetIsLockedForTrading( false );
			pSOCachePartyB->SetIsLockedForTrading( false );
			return true;
		}

		// last minute check
		if ( cv_trading_disabled.GetInt() != 0 )
		{
			SendSessionClosedMessage( steamIDPartyA, k_EGCMsgSessionClosed_Disabled );
			SendSessionClosedMessage( steamIDPartyB, k_EGCMsgSessionClosed_Disabled );
			GEconManager()->DeleteTradingSession( pTradingSession );
			pSOCachePartyA->SetIsLockedForTrading( false );
			pSOCachePartyB->SetIsLockedForTrading( false );
			return true;
		}

		GCSDK::CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( "TradeItems" );			 

		CUtlVector< CEconItem* > oldItemsPartyA;
		CUtlVector< CEconItem* > oldItemsPartyB;
		CUtlVector< CEconItem* > newItemsPartyA;
		CUtlVector< CEconItem* > newItemsPartyB;

		// transfer party A's items to party B
		// AND
		// transfer party B's items to party A
		if ( TransferItems( itemsPartyA, steamIDPartyA, steamIDPartyB, sqlAccess, oldItemsPartyA, newItemsPartyB ) == false ||
			 TransferItems( itemsPartyB, steamIDPartyB, steamIDPartyA, sqlAccess, oldItemsPartyB, newItemsPartyA ) == false)
		{
			newItemsPartyA.PurgeAndDeleteElements();
			newItemsPartyB.PurgeAndDeleteElements();
			pTradingSession = GEconManager()->GetTradingSessionByUser( steamIDPartyA );
			GEconManager()->DeleteTradingSession( pTradingSession );
			pSOCachePartyA->SetIsLockedForTrading( false );
			pSOCachePartyB->SetIsLockedForTrading( false );
			return true;
		}

		// add audit record for the entire trade--note that we record the # of items the party gave away
		uint32 unNumItemsPartyA = oldItemsPartyA.Count();
		uint32 unNumItemsPartyB = oldItemsPartyB.Count();
		YieldingAddTradeAuditRecord( &sqlAccess, steamIDPartyA, steamIDPartyB, unNumItemsPartyA, unNumItemsPartyB, 0 );

		// commit
		if ( !sqlAccess.BCommitTransaction() )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Failed to trade items between %s and %s\n", steamIDPartyA.Render(), steamIDPartyB.Render() );
			SendSessionClosedMessage( steamIDPartyA, k_EGCMsgSessionClosed_Error );
			SendSessionClosedMessage( steamIDPartyB, k_EGCMsgSessionClosed_Error );
			pTradingSession = GEconManager()->GetTradingSessionByUser( steamIDPartyA );
			GEconManager()->DeleteTradingSession( pTradingSession );
			newItemsPartyA.PurgeAndDeleteElements();
			newItemsPartyB.PurgeAndDeleteElements();
			pSOCachePartyA->SetIsLockedForTrading( false );
			pSOCachePartyB->SetIsLockedForTrading( false );
			return true;
		}

		// make changes to both CGCSharedObjectCaches
		CommitItemsToSharedObjectCache( steamIDPartyA, oldItemsPartyA, newItemsPartyA );
		CommitItemsToSharedObjectCache( steamIDPartyB, oldItemsPartyB, newItemsPartyB );

		// re-retrieve the trading session (we've been yielding) and nuke it
		pTradingSession = GEconManager()->GetTradingSessionByUser( steamIDPartyA );
		GEconManager()->DeleteTradingSession( pTradingSession );

		// unlock from trading
		pSOCachePartyA->SetIsLockedForTrading( false );
		pSOCachePartyB->SetIsLockedForTrading( false );

		// notify both parties that the trade was successful
		SendSessionClosedMessage( steamIDPartyA, k_EGCMsgSessionClosed_ItemsTraded );
		SendSessionClosedMessage( steamIDPartyB, k_EGCMsgSessionClosed_ItemsTraded );
	}

	return true;
}

bool CGCTrading_ConfirmOffer::TransferItems( const tTradeItemsVector &items, const CSteamID &steamIDGiver, const CSteamID &steamIDRecipient, 
											 GCSDK::CSQLAccess &sqlAccess, CUtlVector< CEconItem* > &oldItems, CUtlVector< CEconItem* > &newItems )
{
	// retrieve the giver's CGCSharedObjectCache so we can lookup items from it
	CEconSharedObjectCache *pSOCacheGiver = m_pGCEcon->YieldingFindOrLoadEconSOCache( steamIDGiver );
	if ( pSOCacheGiver == NULL )
	{
		GCSDK::EmitError( GCSDK::SPEW_GC, "Failed to trade items between either %s and %s, because owner %s has no CGCSharedObjectCache\n", 
						  steamIDGiver.Render(), steamIDRecipient.Render(), steamIDGiver.Render() );
		SendSessionClosedMessage( steamIDGiver, k_EGCMsgSessionClosed_Error );
		SendSessionClosedMessage( steamIDRecipient, k_EGCMsgSessionClosed_Error );
		return false;
	}

	// how many non-empty items are we trying to trade?
	unsigned int nRealItemCount = 0;
	FOR_EACH_VEC( items, i )
	{
		if ( items[i] != (itemid_t)0 )
		{
			nRealItemCount++;
		}
	}

	// immediately abort if the giver's SO cache is attached to a trial account and he has outgoing items
	uint32 unTradeDisallowedReason;
	if ( nRealItemCount > 0 && !pSOCacheGiver->BAllowedToInitiateTrade( &unTradeDisallowedReason ) )
	{
		GCSDK::EmitError( GCSDK::SPEW_GC, "Failed to trade items between %s and %s; because owner %s had outgoing items even though outgoing items are disallowed for reason %i\n", 
						  steamIDGiver.Render(), steamIDRecipient.Render(), steamIDGiver.Render(), unTradeDisallowedReason );
		SendSessionClosedMessage( steamIDGiver, k_EGCMsgSessionClosed_Error );
		SendSessionClosedMessage( steamIDRecipient, k_EGCMsgSessionClosed_Error );
		return false;
	}

	// verify items are still owned by the giver and are tradable
	FOR_EACH_VEC( items, idx )
	{
		itemid_t iItemID = items[idx];
		if ( iItemID == 0 )
		{
			continue;
		}
		CEconItem soIndex;
		soIndex.SetItemID( iItemID );
		CEconItem *pOldItem = (CEconItem *)pSOCacheGiver->FindSharedObject( soIndex );
		if ( pOldItem == NULL )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Failed to trade items between %s and %s (giver no longer owns item %llu)\n", 
							  steamIDGiver.Render(), steamIDRecipient.Render(), iItemID );
			SendSessionClosedMessage( steamIDGiver, k_EGCMsgSessionClosed_DoesNotOwnItems );
			SendSessionClosedMessage( steamIDRecipient, k_EGCMsgSessionClosed_DoesNotOwnItems );
			return false;
		}
		if ( pOldItem->IsTradable() == false )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Failed to trade items between %s and %s, because item %llu is untradable!)\n", 
							  steamIDGiver.Render(), steamIDRecipient.Render(), iItemID );
			SendSessionClosedMessage( steamIDGiver, k_EGCMsgSessionClosed_UntradableItems );
			SendSessionClosedMessage( steamIDRecipient, k_EGCMsgSessionClosed_UntradableItems );
			return false;
		}
		// build "remove item" sql and add audit record
		if ( !pOldItem->BYieldingAddRemoveToTransaction( sqlAccess ) )
		{
			sqlAccess.RollbackTransaction();
			GCSDK::EmitError( GCSDK::SPEW_GC, "Failed to find remove item %llu in trade\n", iItemID );
			SendSessionClosedMessage( steamIDGiver, k_EGCMsgSessionClosed_Error );
			SendSessionClosedMessage( steamIDRecipient, k_EGCMsgSessionClosed_Error );
			return false;
		}
		YieldingAddAuditRecord( &sqlAccess, pOldItem, steamIDGiver.GetAccountID(), k_EItemActionItemTraded_Remove, steamIDRecipient.GetAccountID() );
		oldItems.AddToTail( pOldItem );

		// now copy the item and add the new item to the transaction
		CEconItem *pNewItem = new CEconItem();
		*pNewItem = *pOldItem;
		pNewItem->SetItemID( GEconManager()->GetItemFactory().GetNextID() );
		pNewItem->SetAccountID( steamIDRecipient.GetAccountID() );
		pNewItem->SetInventoryToken( GetUnacknowledgedPositionFor(UNACK_ITEM_TRADED) );

		pNewItem->OnTraded();

		// build "add item" sql and add audit record
		if ( !pNewItem->BYieldingAddInsertToTransaction( sqlAccess ) )
		{
			sqlAccess.RollbackTransaction();
			GCSDK::EmitError( GCSDK::SPEW_GC, "Failed to find add new item %llu in trade\n", pNewItem->GetItemID() );
			SendSessionClosedMessage( steamIDGiver, k_EGCMsgSessionClosed_Error );
			SendSessionClosedMessage( steamIDRecipient, k_EGCMsgSessionClosed_Error );
			return false;
		}
		YieldingAddAuditRecord( &sqlAccess, pNewItem, steamIDRecipient.GetAccountID(), k_EItemActionItemTraded_Add, steamIDGiver.GetAccountID() );
		newItems.AddToTail( pNewItem );
	}

	return true;
}

void CGCTrading_ConfirmOffer::CommitItemsToSharedObjectCache( const CSteamID &steamID, CUtlVector< CEconItem* > &oldItems, CUtlVector< CEconItem* > &newItems )
{
	Assert( GGCBase()->IsSteamIDLocked( steamID ) );

	CGCSharedObjectCache *pSOCache = m_pGCGameBase->YieldingGetLockedSOCache( steamID );
	if ( pSOCache == NULL )
	{
		GCSDK::EmitError( GCSDK::SPEW_GC, "Failed to CGCSharedObjectCache for %s\n", steamID.Render() );
		return;
	}

	// destroy old items
	FOR_EACH_VEC( oldItems, idx )
	{
		CEconItem *pOldItem = oldItems[idx];
		pSOCache->BDestroyObject( *pOldItem, false );
	}

	// add new items
	FOR_EACH_VEC( newItems, idx )
	{
		// copy and add to recipient's CGCSharedObjectCache
		CEconItem *pNewItem = newItems[idx];
		ADDOBJECT( pSOCache, pNewItem );
	}
}

GC_REG_JOB( CGCEcon, CGCTrading_ConfirmOffer, "CGCTrading_ConfirmOffer", k_EMsgGCTrading_ConfirmOffer, GCSDK::k_EServerTypeGC );

// cancel trading session
class CGCTrading_CancelSession : public CGCGameBaseJob
{
public:
	CGCTrading_CancelSession( CGCGameBase *pGC ) : CGCGameBaseJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
};
bool CGCTrading_CancelSession::BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
{
	GCSDK::CGCMsg<MsgGCTrading_CancelSession_t> msg( pNetPacket );
	CSteamID steamID( msg.Hdr().m_ulSteamID );

	CEconUserSession *pUserSession = m_pGCGameBase->YieldingGetLockedEconUserSession( steamID );
	if ( pUserSession == NULL )
	{
		return true;
	}

	// if there's an outstanding trade request from this user, then remove it
	TradeRequest_t *pTradeRequest = GEconManager()->GetTradeRequest( pUserSession->GetCurrentTradeRequestID() );
	if ( pTradeRequest )
	{
		// notify other player, to remove the notification
		SendTradeRequestResponseMessage( pTradeRequest->steamIDPartyB, k_EGCMsgInitiateTradeResponse_Cancel, pUserSession->GetCurrentTradeRequestID() );
		// send cancel message to this player
		SendSessionClosedMessage( steamID, k_EGCMsgSessionClosed_Canceled );
		GEconManager()->DeleteTradeRequest( pUserSession->GetCurrentTradeRequestID() );
		pUserSession->SetCurrentTradeRequestID( 0 );
		return true;
	}

	// get the trading session
	CTradingSession *pTradingSession = GEconManager()->GetTradingSessionByUser( steamID );
	if ( pTradingSession == NULL )
	{
		SendSessionClosedMessage( steamID, k_EGCMsgSessionClosed_Canceled );
		return true;
	}

	// cancel it
	GEconManager()->BCancelTradingSession( pTradingSession );
	return true;
}

GC_REG_JOB( CGCGameBase, CGCTrading_CancelSession, "CGCTrading_CancelSession", k_EMsgGCTrading_CancelSession, GCSDK::k_EServerTypeGC );



// chat message between party A and party B while trading
class CGCMsgGCTrading_TradeChatMsg : public CGCGameBaseJob
{
public:
	CGCMsgGCTrading_TradeChatMsg( CGCGameBase *pGC ) : CGCGameBaseJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
};
bool CGCMsgGCTrading_TradeChatMsg::BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
{
	GCSDK::CGCMsg<MsgGCTrading_TradeChatMsg_t> msg( pNetPacket );
	CSteamID steamID( msg.Hdr().m_ulSteamID );

	// get the trading session
	CTradingSession *pTradingSession = GEconManager()->GetTradingSessionByUser( steamID );
	if ( pTradingSession == NULL )
	{
		SendSessionClosedMessage( steamID, k_EGCMsgSessionClosed_Canceled );
		return true;
	}

	// keep it alive
	pTradingSession->Touch();

	// Read the chat msg out
	char chatmsg[128];
	if ( msg.BReadStr( chatmsg, sizeof( chatmsg ) ) == false )
	{
		GCSDK::EmitError( GCSDK::SPEW_GC, "User %s tried to send an invalid trade chat string!\n", steamID.Render() );
		return true;
	}

	// Assemble a new message
	GCSDK::CGCMsg<MsgGCTrading_TradeChatMsg_t> forwardedMsg( k_EMsgGCTrading_TradeChatMsg );
	forwardedMsg.AddStrData( chatmsg );

	// Send it to the other player in the trade
	if ( steamID == pTradingSession->GetSteamIDPartyA() )
	{
		m_pGCGameBase->BSendGCMsgToClient( pTradingSession->GetSteamIDPartyB(), forwardedMsg );
	}
	else if ( steamID == pTradingSession->GetSteamIDPartyB() )
	{
		m_pGCGameBase->BSendGCMsgToClient( pTradingSession->GetSteamIDPartyA(), forwardedMsg );
	}

	return true;
}
GC_REG_JOB( CGCGameBase, CGCMsgGCTrading_TradeChatMsg, "CGCMsgGCTrading_TradeChatMsg", k_EMsgGCTrading_TradeChatMsg, GCSDK::k_EServerTypeGC );


// typing a chat message between party A and party B while trading
class CGCMsgGCTrading_TradeTypingChatMsg : public CGCGameBaseJob
{
public:
	CGCMsgGCTrading_TradeTypingChatMsg( CGCGameBase *pGC ) : CGCGameBaseJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
};
bool CGCMsgGCTrading_TradeTypingChatMsg::BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
{
	GCSDK::CGCMsg<MsgGCTrading_TradeTypingChatMsg_t> msg( pNetPacket );
	CSteamID steamID( msg.Hdr().m_ulSteamID );

	// get the trading session
	CTradingSession *pTradingSession = GEconManager()->GetTradingSessionByUser( steamID );
	if ( pTradingSession == NULL )
	{
		SendSessionClosedMessage( steamID, k_EGCMsgSessionClosed_Canceled );
		return true;
	}

	// keep it alive
	pTradingSession->Touch();

	// Assemble a new message
	GCSDK::CGCMsg<MsgGCTrading_TradeChatMsg_t> forwardedMsg( k_EMsgGCTrading_TradeTypingChatMsg );

	// Send it to the other player in the trade
	if ( steamID == pTradingSession->GetSteamIDPartyA() )
	{
		m_pGCGameBase->BSendGCMsgToClient( pTradingSession->GetSteamIDPartyB(), forwardedMsg );
	}
	else if ( steamID == pTradingSession->GetSteamIDPartyB() )
	{
		m_pGCGameBase->BSendGCMsgToClient( pTradingSession->GetSteamIDPartyA(), forwardedMsg );
	}

	return true;
}
GC_REG_JOB( CGCGameBase, CGCMsgGCTrading_TradeTypingChatMsg, "CGCMsgGCTrading_TradeTypingChatMsg", k_EMsgGCTrading_TradeTypingChatMsg, GCSDK::k_EServerTypeGC );
