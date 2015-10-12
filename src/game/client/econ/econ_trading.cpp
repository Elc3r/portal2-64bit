//========= Copyright © 2010, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================
#include "cbase.h"

#include "econ_trading.h"

// for messaging with the GC
#include "econ_gcmessages.h"
#include "econ_item_inventory.h"
#include "econ_trading_session.h"
#include "trading_panel.h"
#include "econ_gcmessages.h"
#include "econ_ui.h"

// other
#include "c_baseplayer.h"
#include "c_playerresource.h"

// UI
#include "confirm_dialog.h"
#include "econ_controls.h"
#include "vgui/ILocalize.h"
#include "econ_notifications.h"

#ifdef TF_CLIENT_DLL
#include "c_tf_gamestats.h"
#endif

#include "gc_clientsystem.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

//-----------------------------------------------------------------------------

const char *g_FriendRelationship[] =
{
	"none"
	"blocked",
	"request_recipient",
	"friend",
	"request_initiator",
	"ignored",
	"ignored_friend"
};

const char *g_RejectedReasons[] =
{
	"accepted",
	"declined",
	"vac_banned_initiator",
	"vac_banned_target",
	"target_already_trading",
	"trading_disabled",
	"user_not_logged_in"
};

const char *g_ClosedReasons[] =
{
	"traded",
	"canceled",
	"error",
	"does_not_own_items",
	"untradable_items",
	"no_items",
	"trading_disabled"
};

enum
{
	kShowTradeRequestsFrom_FriendsOnly			   = 1,
	kShowTradeRequestsFrom_FriendsAndCurrentServer = 2,
	kShowTradeRequestsFrom_Anyone				   = 3,
	kShowTradeRequestsFrom_NoOne				   = 4,
};

ConVar cl_trading_show_requests_from( "cl_trading_show_requests_from", "3", FCVAR_ARCHIVE, "View trade requests from a certain group only." );

static bool sbTestingSelfTrade = false;

static int iTradeRequests = 0;
static int iTradeAttempts = 0;
static int iTradeOffers = 0;

CTradingSession g_tradingSession;

const uint32 kTradeRequestLifetime = 30.0f;

// waiting dialog
class CTradingWaitDialog : public CGenericWaitingDialog
{
public:
	CTradingWaitDialog( const char *pText = "#TF_Trading_Timeout_Text", const wchar_t *pPlayerName = NULL ) 
		: CGenericWaitingDialog( NULL )
		, m_pText( pText )
		, m_pKeyValues( NULL )
	{
		if ( pPlayerName != NULL && wcsicmp( pPlayerName, L"" ) != 0 )
		{
			m_pKeyValues = new KeyValues( "CTradingWaitDialog" );
			m_pKeyValues->SetWString( "other_player", pPlayerName );
		}
	}

	virtual ~CTradingWaitDialog()
	{
		if ( m_pKeyValues != NULL )
		{
			m_pKeyValues->deleteThis();
		}
	}

protected:
	virtual void OnTimeout()
	{
		ShowMessageBox( "#TF_Trading_Timeout_Title", m_pText, m_pKeyValues, "#GameUI_OK" );
	}

	virtual void OnUserClose()
	{
		GCSDK::CGCMsg< MsgGCTrading_CancelSession_t > msg( k_EMsgGCTrading_CancelSession );
		GCClientSystem()->BSendMessage( msg );
		g_tradingSession.Reset();
		// @note not sure we need to wait for the GC here, but we will just in case...
		ShowWaitingDialog( new CTradingWaitDialog(), "#TF_Trading_WaitingForCancel", true, false, 20.0f );
	}

	KeyValues *m_pKeyValues;
	const char* m_pText;
};

// used by the waiting dialogs
static void TradeCompleteDialogClosed( bool bConfirmed, void *pContext )
{
	if ( bConfirmed )
	{
		InventoryManager()->ShowItemsPickedUp( true );
	}
}


//-----------------------------------------------------------------------------
// jobs
class CTFTradeRequestNotification : public CEconNotification
{
public:
	CTFTradeRequestNotification( uint64 ulInitiatorSteamID, uint32 unTradeRequestID, const char* pPlayerName ) 
		: CEconNotification() 
		, m_unTradeRequestID( unTradeRequestID )
	{
		SetSteamID( ulInitiatorSteamID );
		g_pVGuiLocalize->ConvertANSIToUnicode( pPlayerName, m_wszPlayerName, sizeof(m_wszPlayerName) );
		SetLifetime( kTradeRequestLifetime );
		SetText( "#TF_Trading_JoinText" );
		AddStringToken( "initiator", m_wszPlayerName );
	}
	virtual bool CanBeTriggered()
	{
		return true;
	}
	virtual void Trigger()
	{
		CTFGenericConfirmDialog *pDialog = ShowConfirmDialog( "#TF_Trading_JoinTitle",  "#TF_Trading_JoinText", "#GameUI_OK", "#TF_Trading_JoinCancel", &ConfirmJoinTradeSession );
		pDialog->SetContext( this );
		pDialog->AddStringToken( "initiator", m_wszPlayerName );
		// so we aren't deleted
		SetIsInUse( true );
	}
	virtual bool CanBeAcceptedOrDeclined()
	{
		return true;
	}
	virtual void Accept()
	{
		ConfirmJoinTradeSession( true, this );
	}
	virtual void Decline()
	{
		ConfirmJoinTradeSession( false, this );
	}
	static void ConfirmJoinTradeSession( bool bConfirmed, void *pContext )
	{
		CTFTradeRequestNotification *pNotification = (CTFTradeRequestNotification*)pContext;
		GCSDK::CGCMsg< MsgGCTrading_InitiateTradeResponse_t > msg( k_EMsgGCTrading_InitiateTradeResponse );
		msg.Body().m_eResponse = bConfirmed ? k_EGCMsgInitiateTradeResponse_Accepted : k_EGCMsgInitiateTradeResponse_Declined;
		msg.Body().m_unTradeRequestID = pNotification->m_unTradeRequestID;
		GCClientSystem()->BSendMessage( msg );
		if ( bConfirmed )
		{
			ShowWaitingDialog( new CTradingWaitDialog(), "#TF_Trading_WaitingForServer", true, false, kTradeRequestLifetime );
		}
		// now we can be deleted
		pNotification->SetIsInUse( false );
		pNotification->MarkForDeletion();
	}

	static bool IsTradingNotification( CEconNotification * pNotification )
	{
		return dynamic_cast< CTFTradeRequestNotification * >( pNotification ) != NULL;
	}

public:
	uint32 m_unTradeRequestID;
	wchar_t m_wszPlayerName[MAX_PLAYER_NAME_LENGTH];
};

// request from party A (through GC) to start trading
class CGCTrading_InitiateTradeRequest : public GCSDK::CGCClientJob
{
public:
	CGCTrading_InitiateTradeRequest( GCSDK::CGCClient *pClient ) : GCSDK::CGCClientJob( pClient ) {}

	void SendDeclinedMessage( uint32 unTradeRequestID )
	{
		GCSDK::CGCMsg< MsgGCTrading_InitiateTradeResponse_t > msgResponse( k_EMsgGCTrading_InitiateTradeResponse );
		msgResponse.Body().m_eResponse = k_EGCMsgInitiateTradeResponse_Declined;
		msgResponse.Body().m_unTradeRequestID = unTradeRequestID;
		GCClientSystem()->BSendMessage( msgResponse );
	}

	virtual bool BYieldingRunGCJob( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CGCMsg<MsgGCTrading_InitiateTradeRequest_t> msg( pNetPacket );
		CUtlString playerName;
		msg.BReadStr( &playerName );

		if ( sbTestingSelfTrade )
		{
			CloseWaitingDialog();
		}
		else if ( msg.Body().m_ulOtherSteamID == Trading_GetLocalPlayerSteamID().ConvertToUint64() )
		{
			CloseWaitingDialog();
		}

		iTradeRequests++;
#ifdef TF_CLIENT_DLL
		C_CTF_GameStats.Event_Trading( IE_TRADING_REQUEST_RECEIVED, msg.Body().m_ulOtherSteamID, iTradeRequests );
#endif

		// auto-decline for ignored or blocked peoples
		if ( steamapicontext == NULL || steamapicontext->SteamFriends() == NULL )
		{
			return true;
		}
		CSteamID steamIDOther( msg.Body().m_ulOtherSteamID );
		EFriendRelationship eRelationship = steamapicontext->SteamFriends()->GetFriendRelationship( steamIDOther );
		switch ( eRelationship )
		{
			case k_EFriendRelationshipBlocked:
			case k_EFriendRelationshipIgnored:
			case k_EFriendRelationshipIgnoredFriend:
			{
				SendDeclinedMessage( msg.Body().m_unTradeRequestID );
				return true;
			}
			break;
		} // switch

		switch ( cl_trading_show_requests_from.GetInt() )
		{
			case kShowTradeRequestsFrom_FriendsOnly:
			{
				if ( eRelationship != k_EFriendRelationshipFriend )
				{
					SendDeclinedMessage( msg.Body().m_unTradeRequestID );
					return true;
				}
			}
			break;
			case kShowTradeRequestsFrom_FriendsAndCurrentServer:
			{
				if ( eRelationship == k_EFriendRelationshipFriend )
					break;
				bool bInCurrentGame = false;
				if ( engine->IsInGame() )
				{
					// otherwise, test if they are in the current game
					for( int iPlayerIndex = 1 ; iPlayerIndex <= MAX_PLAYERS; iPlayerIndex++ )
					{
						if ( g_PR && g_PR->IsConnected( iPlayerIndex ) ) 
						{
							player_info_t pi;
							if ( !engine->GetPlayerInfo( iPlayerIndex, &pi ) )
								continue;
							if ( !pi.friendsID )
								continue;
							
							CSteamID steamID( pi.friendsID, 1, steamapicontext->SteamUtils()->GetConnectedUniverse(), k_EAccountTypeIndividual );
							if ( steamID == steamIDOther )
							{
								bInCurrentGame = true;
								break;
							}
						}
					}
				}
				if ( bInCurrentGame == false )
				{
					SendDeclinedMessage( msg.Body().m_unTradeRequestID );
					return true;
				}
			}
			break;
			case kShowTradeRequestsFrom_Anyone:
			{
				// nothing to check
			}
			break;
			case kShowTradeRequestsFrom_NoOne:
			{
				SendDeclinedMessage( msg.Body().m_unTradeRequestID );
				return true;
			}
			break;
		}
		
		NotificationQueue_Add( new CTFTradeRequestNotification( msg.Body().m_ulOtherSteamID, msg.Body().m_unTradeRequestID, playerName.Get() ) );
		return true;
	}
protected:
};
GC_REG_JOB( GCSDK::CGCClient, CGCTrading_InitiateTradeRequest, "CGCTrading_InitiateTradeRequest", k_EMsgGCTrading_InitiateTradeRequest, GCSDK::k_EServerTypeGCClient );

#ifdef _DEBUG
#ifdef CLIENT_DLL
CON_COMMAND( cl_trading_test, "Tests the trade ui notification." )
{
	if ( steamapicontext == NULL || steamapicontext->SteamUser() == NULL )
		return;

	CSteamID steamID = steamapicontext->SteamUser()->GetSteamID();
	NotificationQueue_Add( new CTFTradeRequestNotification( steamID.ConvertToUint64(), steamID.ConvertToUint64(), "Biff" ) );
}
#endif
#endif // _DEBUG

/**
 * Remove notification that matches the trade request
 */
class CEconNotificationVisitor_RemoveTradeRequest	: public CEconNotificationVisitor
{
public: 
	CEconNotificationVisitor_RemoveTradeRequest( uint32 unTradeRequestID ) : m_unTradeRequestID( unTradeRequestID ) {}
	virtual void Visit( CEconNotification &notification )
	{
		if ( CTFTradeRequestNotification::IsTradingNotification( &notification ) )
		{
			CTFTradeRequestNotification &tradeNotification = dynamic_cast< CTFTradeRequestNotification& >( notification );
			if ( tradeNotification.m_unTradeRequestID == m_unTradeRequestID )
			{
				tradeNotification.MarkForDeletion();
			}
		}
	}
private:
	uint32 m_unTradeRequestID;
};

// GC notification of trade request status
static const char *g_pszTradeResponseDescLocKeys[] =
{
	"#TF_Trading_BusyText",					// k_EGCMsgInitiateTradeResponse_Accepted (should never be used!)
	"#TF_Trading_DeclinedText",				// k_EGCMsgInitiateTradeResponse_Declined
	"#TF_Trading_VACBannedText",			// k_EGCMsgInitiateTradeResponse_VAC_Banned_Initiator
	"#TF_Trading_VACBanned2Text",			// k_EGCMsgInitiateTradeResponse_VAC_Banned_Target
	"#TF_Trading_BusyText",					// k_EGCMsgInitiateTradeResponse_Target_Already_Trading
	"#TF_Trading_DisabledText",				// k_EGCMsgInitiateTradeResponse_Disabled
	"#TF_Trading_NotLoggedIn",				// k_EGCMsgInitiateTradeResponse_NotLoggedIn
	"#TF_Trading_BusyText",					// k_EGCMsgInitiateTradeResponse_Cancel (should never be used!)
	"#TF_Trading_TooSoon",					// k_EGCMsgInitiateTradeResponse_TooSoon
	"#TF_Trading_TooSoonPenalty",			// k_EGCMsgInitiateTradeResponse_TooSoonPenalty
	"#TF_Trading_TradeBannedText",			// (was k_EGCMsgInitiateTradeResponse_Free_Account_Initiator_DEPRECATED)
	"#TF_Trading_TradeBanned2Text",			// k_EGCMsgInitiateTradeResponse_Trade_Banned_Target
	"#TF_Trading_FreeAccountInitiate",		// k_EGCMsgInitiateTradeResponse_Free_Account_Initiator
	"#TF_Trading_SharedAccountInitiate",	// k_EGCMsgInitiateTradeResponse_Shared_Account_Initiator
	"#TF_Trading_Service_Unavailable",		// k_EGCMsgInitiateTradeResponse_Service_Unavailable
};

class CGCTrading_InitiateTradeResponse : public GCSDK::CGCClientJob
{
public:
	CGCTrading_InitiateTradeResponse( GCSDK::CGCClient *pClient ) : GCSDK::CGCClientJob( pClient ) {}
	virtual bool BYieldingRunGCJob( GCSDK::IMsgNetPacket *pNetPacket )
	{
		// If this assertion fails it probably means you added a new value to EGCMsgInitiateTradeResponse
		// but didn't add a string to the array that tracks the user-facing response strings.
		Assert( ARRAYSIZE( g_pszTradeResponseDescLocKeys ) == k_EGCMsgInitiateTradeResponse_Count );

		CloseWaitingDialog();

		GCSDK::CGCMsg<MsgGCTrading_InitiateTradeResponse_t> msg( pNetPacket );
		const uint32 eResponse = msg.Body().m_eResponse;
		switch ( eResponse )
		{
			case k_EGCMsgInitiateTradeResponse_Accepted:
#ifdef TF_CLIENT_DLL
				C_CTF_GameStats.Event_Trading( IE_TRADING_REQUEST_ACCEPTED, iTradeRequests, g_RejectedReasons[msg.Body().m_eResponse]  );
#endif
				ShowWaitingDialog( new CTradingWaitDialog(), "#TF_Trading_WaitingForStart", true, false, 30.0f );
				return true; // !

			case k_EGCMsgInitiateTradeResponse_Cancel:
			{
				CEconNotificationVisitor_RemoveTradeRequest visitor( msg.Body().m_unTradeRequestID );
				NotificationQueue_Visit( visitor );
				break;
			}

			case k_EGCMsgInitiateTradeResponse_Declined:
			case k_EGCMsgInitiateTradeResponse_VAC_Banned_Initiator:
			case k_EGCMsgInitiateTradeResponse_VAC_Banned_Target:
			case k_EGCMsgInitiateTradeResponse_Target_Already_Trading:
			case k_EGCMsgInitiateTradeResponse_Disabled:
			case k_EGCMsgInitiateTradeResponse_NotLoggedIn:
			case k_EGCMsgInitiateTradeResponse_TooSoon:
			case k_EGCMsgInitiateTradeResponse_TooSoonPenalty:
			case k_EGCMsgInitiateTradeResponse_Trade_Banned_Initiator:
			case k_EGCMsgInitiateTradeResponse_Trade_Banned_Target:
			case k_EGCMsgInitiateTradeResponse_Shared_Account_Initiator:
				ShowMessageBox( "#TF_Trading_StatusTitle",  g_pszTradeResponseDescLocKeys[eResponse], "#GameUI_OK" );
				g_tradingSession.Reset();
				break;

			default:
#ifdef TF_CLIENT_DLL
				C_CTF_GameStats.Event_Trading( IE_TRADING_REQUEST_REJECTED, iTradeRequests, "unknown" );
#endif
				ShowMessageBox( "#TF_Trading_StatusTitle",  "#TF_Trading_BusyText", "#GameUI_OK" );
				g_tradingSession.Reset();
				return true;
		} // switch

#ifdef TF_CLIENT_DLL
		C_CTF_GameStats.Event_Trading( IE_TRADING_REQUEST_REJECTED, iTradeRequests, g_RejectedReasons[msg.Body().m_eResponse] );
#endif

		return true;
	}
};
GC_REG_JOB( GCSDK::CGCClient, CGCTrading_InitiateTradeResponse, "CGCTrading_InitiateTradeResponse", k_EMsgGCTrading_InitiateTradeResponse, GCSDK::k_EServerTypeGCClient );

// start trading session
class CGCTrading_StartSession : public GCSDK::CGCClientJob
{
public:
	CGCTrading_StartSession( GCSDK::CGCClient *pClient ) : GCSDK::CGCClientJob( pClient ) {}
	virtual bool BYieldingRunGCJob( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CGCMsg<MsgGCTrading_StartSession_t> msg( pNetPacket );

		steamapicontext->SteamFriends()->ActivateGameOverlayToUser( "jointrade", msg.Body().m_ulSteamIDPartyB );

		CloseWaitingDialog();

		// remove all trading notifications
		NotificationQueue_Remove( &CTFTradeRequestNotification::IsTradingNotification );

		return true;
	}
};
GC_REG_JOB( GCSDK::CGCClient, CGCTrading_StartSession, "CGCTrading_StartSession", k_EMsgGCTrading_StartSession, GCSDK::k_EServerTypeGCClient );

// full update of trade info
class CGCTrading_UpdateTradeInfo : public GCSDK::CGCClientJob
{
public:
	CGCTrading_UpdateTradeInfo( GCSDK::CGCClient *pClient ) : GCSDK::CGCClientJob( pClient ) {}
	bool ReadAndAddItems( GCSDK::CGCMsg<MsgGCTrading_UpdateTradeInfo_t> &msg, const CSteamID &steamID )
	{
		// First the showcase
		for ( int i = 0; i < MAX_SHOWCASE_ITEMS_PER_TRADE; ++i )
		{
			uint64 unItemID = 0;
			if ( msg.BReadUint64Data( &unItemID ) == false )
				return false;

			g_tradingSession.SetItem( steamID, unItemID, i, true );
		}

		// Then the items
		for ( int i = 0; i < MAX_ITEMS_PER_TRADE; ++i )
		{
			uint64 unItemID = 0;
			if ( msg.BReadUint64Data( &unItemID ) == false )
				return false;

			g_tradingSession.SetItem( steamID, unItemID, i, false );
		}
		return true;
	}
	virtual bool BYieldingRunGCJob( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CGCMsg<MsgGCTrading_UpdateTradeInfo_t> msg( pNetPacket );
		AssertMsg( g_tradingSession.GetVersion() < msg.Body().m_unSessionVersion, "Tom Bui: Trading version is not correct!\n" );
		g_tradingSession.SetVersion( msg.Body().m_unSessionVersion );

		g_tradingSession.RemoveAllItems();
		g_tradingSession.OnItemContentsChanged();
		ReadAndAddItems( msg, g_tradingSession.GetSteamIDPartyA() );
		// Minor hack for testing: if someone's trading to themselves, don't update B
		if ( g_tradingSession.GetSteamIDPartyA() != g_tradingSession.GetSteamIDPartyB() )
		{
			ReadAndAddItems( msg, g_tradingSession.GetSteamIDPartyB() );
		}

		if ( GetTradingPanel() )
		{
			GetTradingPanel()->UpdateTradeInfo();
		}
		return true;
	}
};
GC_REG_JOB( GCSDK::CGCClient, CGCTrading_UpdateTradeInfo, "CGCTrading_UpdateTradeInfo", k_EMsgGCTrading_UpdateTradeInfo, GCSDK::k_EServerTypeGCClient );

// readiness/confirmation change
class CGCTrading_ReadinessResponse : public GCSDK::CGCClientJob
{
public:
	CGCTrading_ReadinessResponse( GCSDK::CGCClient *pClient ) : GCSDK::CGCClientJob( pClient ) {}
	virtual bool BYieldingRunGCJob( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CGCMsg<MsgGCTrading_ReadinessResponse_t> msg( pNetPacket );
		AssertMsg( g_tradingSession.GetVersion() <= msg.Body().m_unSessionVersion, "Tom Bui: Trading version is not correct!\n" );
		g_tradingSession.SetVersion( msg.Body().m_unSessionVersion );
		g_tradingSession.SetIsReadyToTrade( g_tradingSession.GetSteamIDPartyA(), msg.Body().m_bIsReadyPartyA, msg.Body().m_unSessionVersion );
		g_tradingSession.SetIsReadyToTrade( g_tradingSession.GetSteamIDPartyB(), msg.Body().m_bIsReadyPartyB, msg.Body().m_unSessionVersion );
		// both have accepted! wait for the GC to transfer the items...
		if ( msg.Body().m_bIsReadyPartyA && msg.Body().m_bIsReadyPartyB && 
			 msg.Body().m_bConfirmedByPartyA && msg.Body().m_bConfirmedByPartyB )
		{
			iTradeAttempts++;
#ifdef TF_CLIENT_DLL
			C_CTF_GameStats.Event_Trading( IE_TRADING_TRADE_NEGOTIATED, iTradeRequests, iTradeAttempts );
#endif

			LogTradeAttemptItems();

			ShowWaitingDialog( new CTradingWaitDialog(), "#TF_Trading_WaitingForTrade", true, false, 30.0f );
		}
		if ( GetTradingPanel() )
		{
			GetTradingPanel()->UpdateTradeInfo();
		}
		return true;
	}

	void LogTradeAttemptItems()
	{
		bool localPlayerIsA = false;
		if ( g_tradingSession.GetSteamIDPartyA() == steamapicontext->SteamUser()->GetSteamID() )
		{
			localPlayerIsA = true;
		}

#ifdef TF_CLIENT_DLL
		int party_a_event = localPlayerIsA ? IE_TRADING_ITEM_GIVEN : IE_TRADING_ITEM_RECEIVED;
#endif
		CPlayerInventory* party_a_inv = localPlayerIsA ? InventoryManager()->GetLocalInventory() : g_tradingSession.GetPartnerInventory();

		// Report party A items.
		for ( int i=0; i<g_tradingSession.GetItemsPartyA().Count(); ++i )
		{
			itemid_t gi = g_tradingSession.GetItemsPartyA()[i];

			CEconItemView *pItemData = party_a_inv->GetInventoryItemByItemID( gi );
			if ( !pItemData )
				continue;

#ifdef TF_CLIENT_DLL
			C_CTF_GameStats.Event_Trading( party_a_event, pItemData, localPlayerIsA, 
				g_tradingSession.GetSteamIDPartyA().ConvertToUint64(),
				g_tradingSession.GetSteamIDPartyB().ConvertToUint64(),
				iTradeRequests, iTradeAttempts );
#endif
		}

#ifdef TF_CLIENT_DLL
		int party_b_event = localPlayerIsA ? IE_TRADING_ITEM_RECEIVED : IE_TRADING_ITEM_GIVEN;
#endif
		CPlayerInventory* party_b_inv = localPlayerIsA ? g_tradingSession.GetPartnerInventory() : InventoryManager()->GetLocalInventory();

		// Report party B items.
		for ( int i=0; i<g_tradingSession.GetItemsPartyB().Count(); ++i )
		{
			itemid_t gi = g_tradingSession.GetItemsPartyB()[i];

			CEconItemView *pItemData = party_b_inv->GetInventoryItemByItemID( gi );
			if ( !pItemData )
				continue;

#ifdef TF_CLIENT_DLL
			C_CTF_GameStats.Event_Trading( party_b_event, pItemData, localPlayerIsA, 
				g_tradingSession.GetSteamIDPartyA().ConvertToUint64(),
				g_tradingSession.GetSteamIDPartyB().ConvertToUint64(),
				iTradeRequests, iTradeAttempts );
#endif
		}
	}
};
GC_REG_JOB( GCSDK::CGCClient, CGCTrading_ReadinessResponse, "CGCTrading_ReadinessResponse", k_EMsgGCTrading_ReadinessResponse, GCSDK::k_EServerTypeGCClient );

// trade session was closed
class CGCTrading_SessionClosed : public GCSDK::CGCClientJob
{
public:
	CGCTrading_SessionClosed( GCSDK::CGCClient *pClient ) : GCSDK::CGCClientJob( pClient ) {}
	virtual bool BYieldingRunGCJob( GCSDK::IMsgNetPacket *pNetPacket )
	{
		bool bSuccess = false;

		GCSDK::CGCMsg<MsgGCTrading_SessionClosed_t> msg( pNetPacket );
		CloseWaitingDialog();
		switch ( msg.Body().m_eReason )
		{
		case k_EGCMsgSessionClosed_ItemsTraded:
			ShowMessageBox( "#TF_Trading_StatusTitle",  "#TF_Trading_TradedText", "#GameUI_OK", &TradeCompleteDialogClosed );
			bSuccess = true;
			break;
		case k_EGCMsgSessionClosed_Canceled:
			ShowMessageBox( "#TF_Trading_StatusTitle",  "#TF_Trading_CanceledText", "#GameUI_OK" );
			break;
		case k_EGCMsgSessionClosed_Error:
			ShowMessageBox( "#TF_Trading_StatusTitle",  "#TF_Trading_ErrorText", "#GameUI_OK" );
			break;
		case k_EGCMsgSessionClosed_DoesNotOwnItems:
			ShowMessageBox( "#TF_Trading_StatusTitle",  "#TF_Trading_StaleInventoryText", "#GameUI_OK" );
			break;
		case k_EGCMsgSessionClosed_UntradableItems:
			ShowMessageBox( "#TF_Trading_StatusTitle",  "#TF_Trading_UntradableText", "#GameUI_OK" );
			break;
		case k_EGCMsgSessionClosed_NoItems:
			ShowMessageBox( "#TF_Trading_StatusTitle",  "#TF_Trading_NoItemsText", "#GameUI_OK" );
			break;
		case k_EGCMsgSessionClosed_Disabled:
			ShowMessageBox( "#TF_Trading_StatusTitle",  "#TF_Trading_DisabledText", "#GameUI_OK" );
			break;
		default:
			ShowMessageBox( "#TF_Trading_StatusTitle",  "#TF_Trading_ErrorText", "#GameUI_OK" );
			break;
		} // switch

		if ( !bSuccess )
		{
#ifdef TF_CLIENT_DLL
			C_CTF_GameStats.Event_Trading( IE_TRADING_TRADE_FAILURE, iTradeRequests, g_ClosedReasons[msg.Body().m_eReason], iTradeAttempts );
#endif

			vgui::surface()->PlaySound( "ui/trade_failure.wav" );
		}
		else
		{
			bool localPlayerIsA = false;
			if ( g_tradingSession.GetSteamIDPartyA() == steamapicontext->SteamUser()->GetSteamID() )
			{
				localPlayerIsA = true;
			}

#ifdef TF_CLIENT_DLL
			C_CTF_GameStats.Event_Trading( IE_TRADING_TRADE_SUCCESS, NULL, localPlayerIsA, 
				g_tradingSession.GetSteamIDPartyA().ConvertToUint64(),
				g_tradingSession.GetSteamIDPartyB().ConvertToUint64(),
				iTradeRequests, iTradeAttempts );
#endif

			vgui::surface()->PlaySound( "ui/trade_success.wav" );
		}

		g_tradingSession.Reset();

		if ( GetTradingPanel() )
		{
			GetTradingPanel()->ShowPanel( false, false );
		}
		
		return true;
	}
};
GC_REG_JOB( GCSDK::CGCClient, CGCTrading_SessionClosed, "CGCTrading_SessionClosed", k_EMsgGCTrading_SessionClosed, GCSDK::k_EServerTypeGCClient );

//-----------------------------------------------------------------------------
// External interface

CTradingSession& Trading_GetLocalSession()
{
	return g_tradingSession;
}

CSteamID Trading_GetLocalPlayerSteamID()
{
	if ( steamapicontext && steamapicontext->SteamUser() )
	{
		return steamapicontext->SteamUser()->GetSteamID();
	}
	return CSteamID();
}

void Trading_RequestTrade( int iPlayerIdx )
{
	CSteamID steamID;
	C_BasePlayer *pPlayer = ToBasePlayer( UTIL_PlayerByIndex( iPlayerIdx ) );
	if ( pPlayer && pPlayer->GetSteamID( &steamID ) )
	{
		Trading_RequestTrade( steamID );
	}
}

void Trading_RequestTrade( const CSteamID &steamID )
{								
	sbTestingSelfTrade = false;
	GCSDK::CGCMsg< MsgGCTrading_InitiateTradeRequest_t > msg( k_EMsgGCTrading_InitiateTradeRequest );
	msg.Body().m_ulOtherSteamID = steamID.ConvertToUint64();
	bool bSent = GCClientSystem()->BSendMessage( msg );
	if ( bSent )
	{
		iTradeRequests++;
#ifdef TF_CLIENT_DLL
		C_CTF_GameStats.Event_Trading( IE_TRADING_REQUEST_SENT, msg.Body().m_ulOtherSteamID, iTradeRequests );
#endif

		const char* pPlayerName = InventoryManager()->PersonaName_Get( steamID.GetAccountID() );
		if ( pPlayerName != NULL && FStrEq( pPlayerName, "" ) == false )
		{
			wchar_t wszPlayerName[MAX_PLAYER_NAME_LENGTH];
			g_pVGuiLocalize->ConvertANSIToUnicode( pPlayerName, wszPlayerName, sizeof(wszPlayerName) );
			CTradingWaitDialog *pDialog = new CTradingWaitDialog( "#TF_Trading_TimeoutPartyB_Named", wszPlayerName );
			ShowWaitingDialog( pDialog, "#TF_Trading_WaitingForPartyB", true, true, 30.0f );
			wchar_t wszConstructedString[1024];
			g_pVGuiLocalize->ConstructString( wszConstructedString, sizeof( wszConstructedString ), g_pVGuiLocalize->Find( "#TF_Trading_WaitingForPartyB_Named" ), 1, wszPlayerName );
			pDialog->SetDialogVariable( "updatetext", wszConstructedString );
		}
		else
		{
			CTradingWaitDialog *pDialog = new CTradingWaitDialog( "#TF_Trading_TimeoutPartyB" );
			ShowWaitingDialog( pDialog, "#TF_Trading_WaitingForPartyB", true, true, 30.0f );
		}
	}
}

void Trading_SetItem( CEconItemView *pItem, uint8 unPosition, bool bShowcase )
{
	if ( g_tradingSession.GetHasStarted() )
	{
		if ( pItem->IsTradable() == false )
			return;

		// Ignore showcases for now, we've disabled them
		if ( bShowcase )
			return;

		GCSDK::CGCMsg< MsgGCTrading_SetItem_t > msg( k_EMsgGCTrading_SetItem );
		msg.Body().m_bShowcase = bShowcase;
		msg.Body().m_unItemID = pItem->GetItemID();
		msg.Body().m_unPosition = unPosition;
		GCClientSystem()->BSendMessage( msg );
		g_tradingSession.SetItem( Trading_GetLocalPlayerSteamID(), pItem->GetItemID(), unPosition, bShowcase );
	}
}

void Trading_RemoveItem( CEconItemView *pItem )
{
	if ( g_tradingSession.GetHasStarted() )
	{
		GCSDK::CGCMsg< MsgGCTrading_RemoveItem_t > msg( k_EMsgGCTrading_RemoveItem );
		msg.Body().m_unItemID = pItem->GetItemID();
		GCClientSystem()->BSendMessage( msg );
		g_tradingSession.RemoveItem( Trading_GetLocalPlayerSteamID(), pItem->GetItemID() );
	}
}

void Trading_ToggleReadiness()
{
	if ( g_tradingSession.GetHasStarted() )
	{
		GCSDK::CGCMsg< MsgGCTrading_SetReadiness_t > msg( k_EMsgGCTrading_SetReadiness );
		// flip it right now so that the UI can update fast locally
		bool bCurrentReadiness = g_tradingSession.IsReadyToTrade( Trading_GetLocalPlayerSteamID() );
		g_tradingSession.SetIsReadyToTrade( Trading_GetLocalPlayerSteamID(), !bCurrentReadiness, g_tradingSession.GetVersion() );
		msg.Body().m_bReady = !bCurrentReadiness;
		msg.Body().m_unSessionVersion = g_tradingSession.GetVersion();
		if ( sbTestingSelfTrade )
		{
			if ( GetTradingPanel() )
			{
				GetTradingPanel()->UpdateTradeInfo();
			}
		}
		else
		{
			GCClientSystem()->BSendMessage( msg );
		}		
	}
}

void Trading_Confirm()
{
	if ( g_tradingSession.GetHasStarted() )
	{
		GCSDK::CGCMsg< MsgGCTrading_ConfirmOffer_t > msg( k_EMsgGCTrading_ConfirmOffer );
		// flip it right now so that the UI can update fast locally
		g_tradingSession.SetTradeConfirmed( Trading_GetLocalPlayerSteamID(), true, g_tradingSession.GetVersion() );
		msg.Body().m_unConfirmedSessionVersion = g_tradingSession.GetVersion();
		if ( sbTestingSelfTrade )
		{
			if ( GetTradingPanel() )
			{
				GetTradingPanel()->UpdateTradeInfo();
			}
		}
		else
		{
			GCClientSystem()->BSendMessage( msg );
		}		
	}
}

void Trading_Cancel()
{
	if ( g_tradingSession.GetHasStarted() )
	{
		GCSDK::CGCMsg< MsgGCTrading_CancelSession_t > msg( k_EMsgGCTrading_CancelSession );
		GCClientSystem()->BSendMessage( msg );
		g_tradingSession.Reset();
		// @note not sure we need to wait for the GC here, but we will just in case...
		ShowWaitingDialog( new CTradingWaitDialog(), "#TF_Trading_WaitingForCancel", true, false, 20.0f );
	}
}

CON_COMMAND( cl_trade, "Trade with a person by player name" )
{
	if ( args.ArgC() < 2 )
		return;

	if ( steamapicontext == NULL || steamapicontext->SteamUtils() == NULL )
		return;

	int iLocalPlayerIndex =  GetLocalPlayerIndex();
	CSteamID steamID;
	for( int iPlayerIndex = 1 ; iPlayerIndex <= MAX_PLAYERS; iPlayerIndex++ )
	{
		if( ( iPlayerIndex != iLocalPlayerIndex ) && ( g_PR->IsConnected( iPlayerIndex ) ) )
		{
			player_info_t pi;
			if ( !engine->GetPlayerInfo( iPlayerIndex, &pi ) )
				continue;
			if ( !pi.friendsID )
				continue;

			if ( FStrEq( pi.name, args[1] ) == false )
				continue;
			
			CSteamID steamID( pi.friendsID, 1, steamapicontext->SteamUtils()->GetConnectedUniverse(), k_EAccountTypeIndividual );
			Trading_RequestTrade( steamID );
			return;
		}
	}
}

CON_COMMAND( cl_trade_steamid, "Trade with a person by steam id" )
{
	if ( args.ArgC() < 2 )
		return;

	if ( steamapicontext == NULL || steamapicontext->SteamUtils() == NULL )
		return;

	const char *pInput = args[1];
	if ( pInput[0] >= '0' && pInput[0] <= '9' )
	{
		CSteamID steamID;
		steamID.SetFromString( pInput, steamapicontext->SteamUtils()->GetConnectedUniverse() );
		if ( steamID.IsValid() )
			Trading_RequestTrade( steamID );
	}
}

#ifdef _DEBUG
CON_COMMAND( cl_trading_test_self_trade, "Test self-trading" )
{
	Trading_RequestTrade( Trading_GetLocalPlayerSteamID() );
	sbTestingSelfTrade = true;
}
#endif
