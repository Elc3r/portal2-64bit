//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//


#include "cbase.h"
#include "trading_panel.h"
#include "vgui/isurface.h"
#include "vgui/isystem.h"
#include "c_baseplayer.h"
#include "gamestringpool.h"
#include "iclientmode.h"
#include "econ_item_inventory.h"
#include "ienginevgui.h"
#include <vgui/ILocalize.h>
#include "vgui_controls/TextImage.h"
#include "vgui_controls/CheckButton.h"
#include "vgui_controls/ComboBox.h"
#include <vgui_controls/TextEntry.h>
#include "vgui/IInput.h"
#include "gcsdk/gcclient.h"
#include "gcsdk/gcclientjob.h"
#include "econ_item_system.h"
#include "econ_item_constants.h"
#include "econ_trading_session.h"
#include "econ_trading.h"
#include "gc_clientsystem.h"

#ifdef TF_CLIENT_DLL
#include "tf_hud_notification_panel.h"
#include "tf_hud_chat.h"
#include "c_tf_freeaccount.h"
#include "c_tf_gamestats.h"
#include "character_info_panel.h"
#include "charinfo_loadout_subpanel.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

ConVar tf_explanations_tradingpanel( "tf_explanations_tradingpanel", "0", FCVAR_ARCHIVE, "Whether the user has seen explanations for this panel." );

const char *g_pszTradeTips[] =
{
	"#TF_TradeWindow_Tip_1",
	"#TF_TradeWindow_Tip_2",
	"#TF_TradeWindow_Tip_3",
};


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CTradingPanel::CTradingPanel( vgui::Panel *parent ) : CBackpackPanel( parent, "trading_panel" )
{
	// Parented to the game UI panel
	vgui::VPANEL gameuiPanel = enginevgui->GetPanel( PANEL_GAMEUIDLL );
	SetParent( gameuiPanel );

	MakePopup(false);

	// We don't want the gameui to delete us, or things get messy
	SetAutoDelete( false );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFileEx( enginevgui->GetPanel( PANEL_CLIENTDLL ), "resource/ClientScheme.res", "ClientScheme");
	SetScheme(scheme);
	SetProportional( true );

	SetKeyBoardInputEnabled( true );

	// Create our chat panels
	m_pChatHistory = new CHudChatHistory( this, "HudChatHistory" );
	m_pChatInput = new CBaseHudChatInputLine( this, "ChatInputLine" );
	m_pChatInput->SetVisible( false );
	m_pChatInput->SetPaintBorderEnabled( true );
	m_pChatInput->SetMouseInputEnabled( true );
	m_pChatInput->GetInputPanel()->AddActionSignalTarget( this );
	m_pPartnerIsTypingLabel = new vgui::Label( this, "PartnerIsTypingLabel", "" );
	m_bTyping = false;

	m_bEventLogging = false;
	m_iTickCount = 0;

	const wchar_t *pPrompt = g_pVGuiLocalize->Find( "#TF_TradeWindow_ChatPrompt" );
	if ( pPrompt )
	{
		m_pChatInput->SetPrompt( pPrompt );
	}

	if ( m_pChatHistory )
	{
		m_pChatHistory->SetMaximumCharCount( 127 * 100 );
		m_pChatHistory->SetVisible( true );
	}

#ifdef TF_CLIENT_DLL
	m_pArmoryPanel = new CArmoryPanel( this, "armory_panel" );
#endif

	m_pTradingPartnerAvatarContainerPanel = NULL;
	m_pTradingPartnerAvatar = NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CTradingPanel::~CTradingPanel( void )
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_pChatInput->SetPaintBorderEnabled( true );
	m_pChatInput->SetMouseInputEnabled( true );
	m_pChatInput->SetKeyBoardInputEnabled( true );

	m_pChatInput->GetInputPanel()->SetFgColor( m_MyChatColor );

	m_pReadyImages[0] = dynamic_cast<vgui::ImagePanel*>( FindChildByName("MyReadyImage") );
	m_pReadyImages[1] = dynamic_cast<vgui::ImagePanel*>( FindChildByName("TheirReadyImage") );
	m_pReadyLabels[0] = dynamic_cast<CExLabel*>( FindChildByName("MyReadyLabel") );
	m_pReadyLabels[1] = dynamic_cast<CExLabel*>( FindChildByName("TheirReadyLabel") );
	m_pConfirmDisabledLabel = dynamic_cast<CExLabel*>( FindChildByName("ConfirmDisabledLabel") );
	m_pConfirmButton = dynamic_cast<CExButton*>( FindChildByName("ConfirmButton") );
	m_pReadyButton = dynamic_cast<CExButton*>( FindChildByName("ReadyButton") );

	m_pTradingPartnerAvatarContainerPanel = FindChildByName( "AvatarPanel" );
	if ( m_pTradingPartnerAvatarContainerPanel )
	{
		m_pTradingPartnerAvatar = dynamic_cast< CAvatarImagePanel* >( m_pTradingPartnerAvatarContainerPanel->FindChildByName( "AvatarImage" ) );
		if ( m_pTradingPartnerAvatar )
		{
			m_pTradingPartnerAvatar->SetClickable( true );
			m_pTradingPartnerAvatar->AddActionSignalTarget( this );
		}
	}			

	vgui::EditablePanel *pPanel = dynamic_cast<EditablePanel*>( FindChildByName("MyReadyImageBGCenter") );
	if ( pPanel )
	{
		pPanel->SetMouseInputEnabled( false );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::ApplySettings( KeyValues *inResourceData )
{
	BaseClass::ApplySettings( inResourceData );

	vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( GetScheme() );
	m_MyChatColor = pScheme->GetColor( inResourceData->GetString( "my_chat_color", "Default" ), Color( 0, 0, 0, 255 ) );
	m_TheirChatColor = pScheme->GetColor( inResourceData->GetString( "their_chat_color", "Default" ), Color( 0, 0, 0, 255 ) );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::PerformLayout( void ) 
{
	BaseClass::PerformLayout();

	bool bPartnerIsFreeTrialAccount = false;

	if ( m_pTradingPartnerAvatarContainerPanel && steamapicontext && steamapicontext->SteamUser())
	{
		CExLabel* pTitleLabel = dynamic_cast< CExLabel* >( FindChildByName( "TitleLabel" ) );
		if ( pTitleLabel )
		{			
			int iPosX, iPosY;
			pTitleLabel->GetPos( iPosX, iPosY );
			int iContentWidth, iContentHeight;
			pTitleLabel->GetContentSize( iContentWidth, iContentHeight );
			int iAvatarPosX, iAvatarPosY;
			m_pTradingPartnerAvatarContainerPanel->GetPos( iAvatarPosX, iAvatarPosY );
			iAvatarPosX = iPosX + iContentWidth + 20;
			if ( m_pTradingPartnerAvatarContainerPanel->GetParent()->GetWide() < iAvatarPosX + m_pTradingPartnerAvatarContainerPanel->GetWide() )
			{
				iAvatarPosX = m_pTradingPartnerAvatarContainerPanel->GetParent()->GetWide() - m_pTradingPartnerAvatarContainerPanel->GetWide();
			}
			m_pTradingPartnerAvatarContainerPanel->SetPos( iAvatarPosX, iAvatarPosY );
		}
		if ( m_pTradingPartnerAvatar )
		{
			m_pTradingPartnerAvatar->SetVisible( true );
			m_pTradingPartnerAvatar->SetShouldDrawFriendIcon( false );

			const CTradingSession &trade = Trading_GetLocalSession();
			if ( trade.GetHasStarted() )
			{
				CSteamID steamID = ( trade.GetSteamIDPartyA() == steamapicontext->SteamUser()->GetSteamID() ) ? trade.GetSteamIDPartyB() : trade.GetSteamIDPartyA();
				m_pTradingPartnerAvatar->SetPlayer( steamID, k_EAvatarSize64x64 );
#ifdef TF_CLIENT_DLL
				bPartnerIsFreeTrialAccount = IsFreeTrialAccount( steamID );				
#endif
			}
		}

		// this player is a free trial account
		bool bIsFreeTrialAccount = false;
#ifdef TF_CLIENT_DLL
		bIsFreeTrialAccount = IsFreeTrialAccount();
#endif
		SetChildPanelVisible( this, "Label2Explanation", !bIsFreeTrialAccount );
		SetChildPanelVisible( this, "Label2ExplanationFreeTrial", bIsFreeTrialAccount );

		// is the other player using a trial account?
		SetChildPanelVisible( this, "Label3Explanation", !bPartnerIsFreeTrialAccount );
		SetChildPanelVisible( this, "Label3ExplanationFreeTrial", bPartnerIsFreeTrialAccount );
	}	
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::OnChatEntrySend( void )
{
	if ( !steamapicontext || !steamapicontext->SteamFriends() )
		return;

	wchar_t szTextbuf[128];
	m_pChatInput->GetMessageText( szTextbuf, sizeof( szTextbuf ) );

	char ansi[128];
	g_pVGuiLocalize->ConvertUnicodeToANSI( szTextbuf, ansi, sizeof( ansi ) );

	int len = Q_strlen(ansi);
	
	// remove the \n
	if ( len > 0 &&	ansi[ len - 1 ] == '\n' )
	{
		ansi[ len - 1 ] = '\0';
	}

	if ( len > 0 )
	{
		char szbuf[256];
		Q_snprintf( szbuf, sizeof(szbuf), "%s: %s\n", steamapicontext->SteamFriends()->GetPersonaName(), ansi );

		m_pChatHistory->InsertColorChange( m_MyChatColor );
		m_pChatHistory->InsertString( szbuf );

		// Send it to the GC, who'll send it to our trade partner
		m_bTyping = false;
		GCSDK::CGCMsg< MsgGCTrading_TradeChatMsg_t > msg( k_EMsgGCTrading_TradeChatMsg );
		msg.AddStrData( ansi );
		GCClientSystem()->BSendMessage( msg );
	}

	m_pChatInput->ClearEntry();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::ChatMsgReceived( const char *pszMsg )
{
	if ( !steamapicontext || !steamapicontext->SteamFriends() )
		return;

	const CTradingSession &trade = Trading_GetLocalSession();
	if ( !trade.GetHasStarted() )
		return;

	char szbuf[256];
	Q_snprintf( szbuf, sizeof(szbuf), "%s: %s\n", (m_bLocalPlayerIsPartyA ? trade.GetNamePartyB() : trade.GetNamePartyA()), pszMsg );
	m_pChatHistory->InsertColorChange( m_TheirChatColor );
	m_pChatHistory->InsertString( szbuf );
	m_pPartnerIsTypingLabel->SetVisible( false );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::PartnerIsTyping()
{
	const CTradingSession &trade = Trading_GetLocalSession();
	if ( !trade.GetHasStarted() )
		return;

	wchar_t wszPlayerName[MAX_PLAYER_NAME_LENGTH];
	g_pVGuiLocalize->ConvertANSIToUnicode( (m_bLocalPlayerIsPartyA ? trade.GetNamePartyB() : trade.GetNamePartyA()), wszPlayerName, sizeof(wszPlayerName) );
	wchar_t wszText[1024]=L"";
	g_pVGuiLocalize->ConstructString( wszText, sizeof(wszText), g_pVGuiLocalize->Find( "#TF_TradeWindow_PartnerIsTyping" ), 1, wszPlayerName );
	m_pPartnerIsTypingLabel->SetVisible( true );
	m_pPartnerIsTypingLabel->SetText( wszText );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::OnChatEntryStopMessageMode( void )
{
	m_pChatInput->ClearEntry();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::OnArmoryClosed( void )
{
#ifdef TF_CLIENT_DLL
	PostMessage( m_pArmoryPanel, new KeyValues("Closing") );
	m_pArmoryPanel->SetVisible( false );
#endif
	UpdateModelPanels();

	m_bEventLogging = true;

#ifdef TF_CLIENT_DLL
	const CTradingSession &trade = Trading_GetLocalSession();
	C_CTF_GameStats.Event_Trading( IE_TRADING_RETURNED_FROM_ARMORY, NULL, m_bLocalPlayerIsPartyA, 
		trade.GetSteamIDPartyA().ConvertToUint64(),	trade.GetSteamIDPartyB().ConvertToUint64() );
#endif
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::OnShowPanel( bool bVisible, bool bReturningFromArmory )
{
	if ( !steamapicontext || !steamapicontext->SteamUser() )
		return;

	const CTradingSession &trade = Trading_GetLocalSession();
	if ( !trade.GetHasStarted() )
	{
		// Don't open if we don't have an active trade.
		bVisible = false;
	}

	if ( bVisible )
	{
#ifdef TF_CLIENT_DLL
		m_pArmoryPanel->SetVisible( false );
#endif

		if ( !bReturningFromArmory )
		{
			if ( trade.GetSteamIDPartyA() == steamapicontext->SteamUser()->GetSteamID() )
			{
				m_bLocalPlayerIsPartyA = true;
			}
			else if ( trade.GetSteamIDPartyB() == steamapicontext->SteamUser()->GetSteamID() )
			{
				m_bLocalPlayerIsPartyA = false;
			}
			else
			{
				// Shouldn't happen
				bVisible = false;
			}

			m_PartnerItemCache.Purge();

			m_pChatInput->ClearEntry();
			m_pChatInput->RequestFocus();
			m_pChatHistory->SetText("");
			vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( GetScheme() );
			m_pChatHistory->SetFont( pScheme->GetFont( "ChatMiniFont" ) );

			wchar_t *pWarnPasswordText = g_pVGuiLocalize->Find( "#TF_TradeWindow_WarnPassword" );
			if ( pWarnPasswordText )
			{
				m_pChatHistory->InsertColorChange( Color( 255, 255, 255, 255 ) );
				m_pChatHistory->InsertString( pWarnPasswordText );
				m_pChatHistory->InsertString( "\n" );
			}

			int iTipToShow = RandomInt( 0, ARRAYSIZE(g_pszTradeTips)-1 );
			wchar_t *pWarnProfile = g_pVGuiLocalize->Find( g_pszTradeTips[iTipToShow] );
			if ( pWarnProfile )
			{
				m_pChatHistory->InsertColorChange( Color( 255, 255, 255, 255 ) );
				m_pChatHistory->InsertString( pWarnProfile );
				m_pChatHistory->InsertString( "\n" );
			}

			if ( !m_bEventLogging )
			{
				m_bEventLogging = true;
#ifdef TF_CLIENT_DLL
				C_CTF_GameStats.Event_Trading( IE_TRADING_ENTERED, NULL, m_bLocalPlayerIsPartyA, 
					trade.GetSteamIDPartyA().ConvertToUint64(),	trade.GetSteamIDPartyB().ConvertToUint64() );
#endif
			}
		}

		MoveToFront();

		vgui::ivgui()->AddTickSignal( GetVPanel() );
		m_iTickCount = 0;
	}
	else
	{
		if ( m_bEventLogging )
		{
#ifdef TF_CLIENT_DLL
			C_CTF_GameStats.Event_Trading( IE_TRADING_EXITED, NULL, m_bLocalPlayerIsPartyA, 
				trade.GetSteamIDPartyA().ConvertToUint64(),	trade.GetSteamIDPartyB().ConvertToUint64() );
#endif
			m_bEventLogging = false;
		}

		Trading_Cancel();

		vgui::ivgui()->RemoveTickSignal( GetVPanel() );
	}

	BaseClass::OnShowPanel( bVisible, bReturningFromArmory );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CTradingPanel::GetNumPages( void )
{
	int iMaxSlots = InventoryManager()->GetLocalInventory()->GetMaxItemCount();
	return (int)(ceil((float)iMaxSlots / (float)TRADING_BACKPACK_SLOTS_PER_PAGE));
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const char *CTradingPanel::GetGreyOutItemPanelReason( CItemModelPanel *pItemPanel )
{
	const int iPanelPos = GetBackpackPositionForPanel(pItemPanel);
	const bool bIsTheirPanel = ( IsTheirShowCase(iPanelPos) || IsTheirOffering(iPanelPos) );

#ifdef TF_CLIENT_DLL
	if ( IsFreeTrialAccount() )
	{
		return bIsTheirPanel ? "" : NULL;
	}
	
	if ( bIsTheirPanel )
	{
		const CTradingSession &trade = Trading_GetLocalSession();
		if ( trade.GetHasStarted() )
		{
			CSteamID steamID = ( trade.GetSteamIDPartyA() == steamapicontext->SteamUser()->GetSteamID() ) ? trade.GetSteamIDPartyB() : trade.GetSteamIDPartyA();
			if ( IsFreeTrialAccount( steamID ) )
			{
				return "";
			}
		}
	}
#endif // TF_CLIENT_DLL

	// Grey out their panels when we're dragging
	if ( m_bDragging )
	{
		if ( bIsTheirPanel )
			return "";
	}

	// Grey out all non-tradeable items
	if ( !pItemPanel->GetItem() )
		return NULL;

	if ( !pItemPanel->GetItem()->IsTradable() )
		return "#Econ_GreyOutReason_ItemNotTradable";

	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::UpdateTradeInfo( void )
{
	UpdateModelPanels();

	CTradingSession &trade = Trading_GetLocalSession();
	if ( !trade.GetHasStarted() )
		return;

	tTradeItemsVector vecAdded;

	// Detect partner changes, print warnings in the chat.
	const tTradeItemsVector &vecTheirOfferings = (m_bLocalPlayerIsPartyA ? trade.GetItemsPartyB() : trade.GetItemsPartyA() );
	PrintDeltaToChat( m_PartnerItemCache, vecTheirOfferings, NULL, "#TF_TradeWindow_Change_Removed", Color( 255, 0, 0, 255 ) );
	PrintDeltaToChat( vecTheirOfferings, m_PartnerItemCache, &vecAdded, "#TF_TradeWindow_Change_Added", Color( 255, 255, 255, 255 ) );

	// Then identify and known scams, and print warnings about them.
	// Full trade window? - Might be a multiple trade scam.
	int iTheirItems = 0;
	FOR_EACH_VEC( vecTheirOfferings, iOff )
	{
		if ( vecTheirOfferings[iOff] != 0 )
		{
			iTheirItems++;
		}
	}
	int iCacheItems = 0;
	FOR_EACH_VEC( m_PartnerItemCache, iOff )
	{
		if ( m_PartnerItemCache[iOff] != 0 )
		{
			iCacheItems++;
		}
	}
	if ( iTheirItems >= MAX_ITEMS_PER_TRADE && iCacheItems < MAX_ITEMS_PER_TRADE )
	{
		wchar_t *pWarnScamText = g_pVGuiLocalize->Find( "#TF_TradeWindow_Scam_MaxTrade" );
		if ( pWarnScamText )
		{
			m_pChatHistory->InsertColorChange( Color( 255, 0, 0, 255 ) );
			m_pChatHistory->InsertString( pWarnScamText );
		}
	}

	FOR_EACH_VEC( vecAdded, iOff )
	{
		CEconItemView *pEconItemView = trade.GetPartnerInventory()->GetInventoryItemByItemID( vecAdded[iOff] );
		if ( pEconItemView )
		{
			CEconItem *pSOCData = pEconItemView->GetSOCData();

			// Items in the trade with renamed strings containing qualities?
			bool bHasCustomName = pSOCData && pSOCData->GetCustomName() != NULL;
			if ( bHasCustomName )
			{
				// See if it contains any of the item qualities
				for ( int i = 0; i < AE_MAX_TYPES; i++ )
				{
					wchar_t *pLoc = g_pVGuiLocalize->Find( EconQuality_GetLocalizationString( (EEconItemQuality)i ) );
					if ( !pLoc )
						continue;

					if ( wcsstr( pEconItemView->GetItemName(), pLoc ) )
					{
						wchar_t *pWarnScamText = g_pVGuiLocalize->Find( "#TF_TradeWindow_Scam_Renamed" );
						if ( pWarnScamText )
						{
							m_pChatHistory->InsertColorChange( Color( 255, 0, 0, 255 ) );
							m_pChatHistory->InsertString( pWarnScamText );
						}
						break;
					}
				}
			}

			// Is this a kill-eater weapon? If so, inform the user that the kill count will be reset
			// upon completion of the trade.
			static CSchemaFieldHandle<CEconItemAttributeDefinition> pAttrib_KillEater( "kill eater" );

			int iKillCount = 0;
			if ( pAttrib_KillEater != NULL &&
				 pEconItemView->FindAttribute( pAttrib_KillEater, (float *)&iKillCount ) &&
				 iKillCount > 0 )
			{
				wchar_t *wcsKillEaterWarnText = g_pVGuiLocalize->Find( "#TF_TradeWindow_Warning_KillEater" );
				if ( wcsKillEaterWarnText )
				{
					m_pChatHistory->InsertColorChange( Color( 255, 0, 0, 255 ) );
					m_pChatHistory->InsertString( wcsKillEaterWarnText );
				}
			}
		}
	}

	m_PartnerItemCache = vecTheirOfferings;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::PrintDeltaToChat( const tTradeItemsVector &from, const tTradeItemsVector &to, tTradeItemsVector *vecChanged, const char *pszMsg, Color chatCol )
{
	CTradingSession &trade = Trading_GetLocalSession();
	if ( !trade.GetHasStarted() )
		return;

	// Detect removals
	FOR_EACH_VEC( from, cache )
	{
		bool bFoundInCache = false;
		FOR_EACH_VEC( to, theirs )
		{
			if ( from[cache] == to[theirs] )
			{
				bFoundInCache = true;
				break;
			}
		}

		if ( !bFoundInCache )
		{
			CEconItemView *pItemData = trade.GetPartnerInventory()->GetInventoryItemByItemID( from[cache] );
			if ( pItemData )
			{
				wchar_t wszPlayerName[MAX_PLAYER_NAME_LENGTH];
				wchar_t wszText[1024]=L"";
				g_pVGuiLocalize->ConvertANSIToUnicode( (m_bLocalPlayerIsPartyA ? trade.GetNamePartyB() : trade.GetNamePartyA()), wszPlayerName, sizeof(wszPlayerName) );

				// Show custom named items with an explicit callout
				CEconItem *pSOCData = pItemData->GetSOCData();
				bool bHasCustomName = pSOCData && pSOCData->GetCustomName() != NULL;
				if ( bHasCustomName )
				{
					wchar_t wszName[1024]=L"";
					wchar_t wszItemName[MAX_ITEM_NAME_LENGTH]=L"";
					g_pVGuiLocalize->ConstructString( wszName, sizeof(wszName), g_pVGuiLocalize->Find( "#TF_TradeWindow_Change_Name" ), 2, pItemData->GetItemName(), wszItemName );
					g_pVGuiLocalize->ConstructString( wszText, sizeof(wszText), g_pVGuiLocalize->Find( pszMsg ), 2, wszPlayerName, wszName );
				}
				else
				{
					g_pVGuiLocalize->ConstructString( wszText, sizeof(wszText), g_pVGuiLocalize->Find( pszMsg ), 2, wszPlayerName, pItemData->GetItemName() );
				}

				m_pChatHistory->InsertColorChange( chatCol );
				m_pChatHistory->InsertString( wszText );

				if ( vecChanged )
				{
					vecChanged->AddToTail( from[cache] );
				}
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::AssignItemToPanel( CItemModelPanel *pPanel, int iIndex )
{
	CTradingSession &trade = Trading_GetLocalSession();

	CEconItemView *pItemToSet = NULL;

	// If it's a Trading slot, position it differently
	if ( IsTradingSlot(iIndex) )
	{
		if ( !trade.GetHasStarted() )
		{
			pItemToSet = NULL;
		}
		else
		{
			CEconItemView *pItemData = NULL;
			if ( IsMyShowCase(iIndex) )
			{
				const tTradeItemsVector &vecMyShowCase = (m_bLocalPlayerIsPartyA ? trade.GetShowcaseItemsPartyA() : trade.GetShowcaseItemsPartyB() );
				if ( vecMyShowCase.Count() > 0 )
				{
					pItemData = InventoryManager()->GetLocalInventory()->GetInventoryItemByItemID( vecMyShowCase[0] );
				}
			}
			else if ( IsTheirShowCase(iIndex) )
			{
				const tTradeItemsVector &vecTheirShowCase = (m_bLocalPlayerIsPartyA ? trade.GetShowcaseItemsPartyB() : trade.GetShowcaseItemsPartyA() );
				if ( vecTheirShowCase.Count() > 0 )
				{
					pItemData = trade.GetPartnerInventory()->GetInventoryItemByItemID( vecTheirShowCase[0] );
				}
			}
			else if ( IsMyOffering(iIndex) )
			{
				const tTradeItemsVector &vecMyOfferings = (m_bLocalPlayerIsPartyA ? trade.GetItemsPartyA() : trade.GetItemsPartyB() );
				int iOffIndex = iIndex - TRADING_BACKPACK_SLOTS_PER_PAGE;
				if ( vecMyOfferings.Count() >= iOffIndex )
				{
					pItemData = InventoryManager()->GetLocalInventory()->GetInventoryItemByItemID( vecMyOfferings[iOffIndex] );
				}
			}
			else if ( IsTheirOffering(iIndex) )
			{
				const tTradeItemsVector &vecTheirOfferings = (m_bLocalPlayerIsPartyA ? trade.GetItemsPartyB() : trade.GetItemsPartyA() );
				int iOffIndex = iIndex - (TRADING_BACKPACK_SLOTS_PER_PAGE + TRADING_SLOTS_OFFERING_COUNT);
				if ( vecTheirOfferings.Count() >= iOffIndex )
				{
					pItemData = trade.GetPartnerInventory()->GetInventoryItemByItemID( vecTheirOfferings[iOffIndex] );
				}
			}

			pItemToSet = pItemData;
		}
	}
	else
	{
		int iBackpackPos = GetBackpackPosForPanelIndex(iIndex);
		CEconItemView *pItemData = InventoryManager()->GetItemByBackpackPosition(iBackpackPos);

		pItemToSet = pItemData;

		if ( pItemData )
		{
			// If the item is in our Trading list, don't show it.
			itemid_t iGIndex = pItemData->GetItemID();
			const tTradeItemsVector &vecMyShowCase = (m_bLocalPlayerIsPartyA ? trade.GetShowcaseItemsPartyA() : trade.GetShowcaseItemsPartyB() );
			const tTradeItemsVector &vecMyOfferings = (m_bLocalPlayerIsPartyA ? trade.GetItemsPartyA() : trade.GetItemsPartyB() );

			if ( (vecMyShowCase.Find(iGIndex) != vecMyShowCase.InvalidIndex()) || (vecMyOfferings.Find(iGIndex) != vecMyOfferings.InvalidIndex()) )
			{
				pItemToSet = NULL;
			}
		}
	}

	pPanel->SetItem( pItemToSet );
	pPanel->SetShowQuantity( true );
	if ( pPanel->GetItem() )
	{
		pPanel->GetItem()->SetIsTradeItem( true );
	}
	if ( !pItemToSet )
	{
		pPanel->SetSelected( false );
		SetBorderForItem( pPanel, false );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
int CTradingPanel::GetBackpackPosForPanelIndex( int iPanelIndex )
{
	return (iPanelIndex+1) + (m_iCurrentBackpackPage * GetNumSlotsPerPage());
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CTradingPanel::PositionItemPanel( CItemModelPanel *pPanel, int iIndex )
{
	if ( !IsTradingSlot(iIndex) )
	{
		BaseClass::PositionItemPanel( pPanel, iIndex );
		return;
	}

	int iCenter = GetWide() * 0.5;

	if ( IsMyShowCase(iIndex) )
	{
		m_pItemModelPanels[iIndex]->SetPos( iCenter + m_iMyShowcaseOffcenterX, m_iMyShowcaseY );
		return;
	}
	if ( IsTheirShowCase(iIndex) )
	{
		m_pItemModelPanels[iIndex]->SetPos( iCenter + m_iTheirShowcaseOffcenterX, m_iTheirShowcaseY );
		return;
	}

	int iTradIndex = iIndex - TRADING_BACKPACK_SLOTS_PER_PAGE; 
	int iButtonX = (iTradIndex % TRADING_SLOTS_COLUMNS);
	int iButtonY = IsMyOffering(iIndex) ? (iTradIndex / TRADING_SLOTS_COLUMNS) : ((iTradIndex - TRADING_SLOTS_OFFERING_COUNT) / TRADING_SLOTS_COLUMNS);
	int iXPos = (iCenter + m_iItemTradingOffcenterX) + (iButtonX * m_pItemModelPanels[iIndex]->GetWide()) + (m_iItemBackpackXDelta * iButtonX);

	int iYBase = IsMyOffering(iIndex) ? m_iItemMyOfferingsYPos : m_iItemTheirOfferingsYPos;
	int iYPos = iYBase + (iButtonY * m_pItemModelPanels[iIndex]->GetTall() ) + (m_iItemBackpackYDelta * iButtonY);

	m_pItemModelPanels[iIndex]->SetPos( iXPos, iYPos );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CTradingPanel::StartDrag( int x, int y )
{
	BaseClass::StartDrag( x, y );

	// Recalc the borders on their item panels
	for ( int i = TRADING_BACKPACK_SLOTS_PER_PAGE + TRADING_SLOTS_OFFERING_COUNT; i < m_pItemModelPanels.Count(); i++ )
	{
		SetBorderForItem( m_pItemModelPanels[i], false );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CTradingPanel::StopDrag( bool bSucceeded )
{
	BaseClass::StopDrag( bSucceeded );

	// Recalc the borders on their item panels
	for ( int i = TRADING_BACKPACK_SLOTS_PER_PAGE + TRADING_SLOTS_OFFERING_COUNT; i < m_pItemModelPanels.Count(); i++ )
	{
		SetBorderForItem( m_pItemModelPanels[i], false );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool CTradingPanel::CanDragTo( CItemModelPanel *pItemPanel, int iPanelIndex )
{
	return (!IsTheirOffering(iPanelIndex) && !IsTheirShowCase(iPanelIndex));
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CTradingPanel::HandleDragTo( CItemModelPanel *pItemPanel, int iPanelIndex )
{
	// If we dragged from a Trading panel, clear the array entry
	int iDraggedFromPos = GetBackpackPositionForPanel(m_pItemDraggedFromPanel);
	if ( IsTradingSlot(iDraggedFromPos) )
	{
		CEconItemView *pMovedItem = m_pMouseDragItemPanel->GetItem();

		// If we're moving it out of the trading space, just remove the item from the trade
		if ( !IsTradingSlot( iPanelIndex ) )
		{
			Trading_RemoveItem( pMovedItem );
		}
		else 
		{
			// If there's an item in the slot we're dragging onto, move it to where we are
			CEconItemView *pItemInSlot = pItemPanel->GetItem();
			if ( pItemInSlot )
			{
				if ( IsMyShowCase( iDraggedFromPos ) )
				{
					Trading_SetItem( pItemInSlot, 0, true );
				}
				else if ( IsMyOffering(iDraggedFromPos) )
				{
					int iOffIndex = iDraggedFromPos - TRADING_BACKPACK_SLOTS_PER_PAGE;
					Trading_SetItem( pItemInSlot, iOffIndex, false );
				}
			}			
		}
	}

	// If we're dragging to a Trading panel, we store it in our Trading array
	if ( IsTradingSlot( iPanelIndex ) )
	{
		CEconItemView *pMovedItem = m_pMouseDragItemPanel->GetItem();

		if ( IsMyShowCase(iPanelIndex) )
		{
			Trading_SetItem( pMovedItem, 0, true );
		}
		else if ( IsMyOffering(iPanelIndex) )
		{
			int iOffIndex = iPanelIndex - TRADING_BACKPACK_SLOTS_PER_PAGE;
			Trading_SetItem( pMovedItem, iOffIndex, false );
		}
	}
	else
	{
		BaseClass::HandleDragTo( pItemPanel, iPanelIndex );
	}

	UpdateModelPanels();
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CTradingPanel::UpdateModelPanels( void )
{
	// Trading panel always shows wrapped items
	for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
	{
		m_pItemModelPanels[i]->SetShouldShowOthersGiftWrappedItems( true );
	}

	BaseClass::UpdateModelPanels();

	const CTradingSession &trade = Trading_GetLocalSession();
	SetDialogVariable( "recipient", m_bLocalPlayerIsPartyA ? trade.GetNamePartyB() : trade.GetNamePartyA() ); 

	if ( !steamapicontext || !steamapicontext->SteamUser() )
		return;

	bool bIAmReady = trade.IsReadyToTrade(steamapicontext->SteamUser()->GetSteamID());
	bool bTheyAreReady = trade.IsReadyToTrade( m_bLocalPlayerIsPartyA ? trade.GetSteamIDPartyB() : trade.GetSteamIDPartyA());

	if ( m_pReadyImages[0] && m_pReadyLabels[0] )
	{
		m_pReadyImages[0]->SetMouseInputEnabled( false );
		if ( bIAmReady ) 
		{
			if ( !m_pReadyImages[0]->IsVisible() )
			{
				// just became ready
				vgui::surface()->PlaySound( "ui/trade_ready.wav" );
			}

			m_pReadyImages[0]->SetVisible( true ); 
			m_pReadyLabels[0]->SetText( g_pVGuiLocalize->Find( "#TF_TradeWindow_Ready" ) );
		}
		else
		{
			if ( m_pReadyImages[0]->IsVisible() )
			{
				// just became unready
				vgui::surface()->PlaySound( "ui/trade_changed.wav" );
			}

			m_pReadyImages[0]->SetVisible( false ); 
			m_pReadyLabels[0]->SetText( g_pVGuiLocalize->Find( "#TF_TradeWindow_MyNOTReady" ) );
		}
	}

	if ( m_pReadyImages[1] && m_pReadyLabels[1] )
	{
		if ( bTheyAreReady )
		{
			if ( !m_pReadyImages[1]->IsVisible() )
			{
				// just became ready
				vgui::surface()->PlaySound( "ui/trade_ready.wav" );
			}

			m_pReadyImages[1]->SetVisible( true ); 
			m_pReadyLabels[1]->SetText( g_pVGuiLocalize->Find( "#TF_TradeWindow_Ready" ) );
		}
		else
		{
			if ( m_pReadyImages[1]->IsVisible() )
			{
				// just became unready
				vgui::surface()->PlaySound( "ui/trade_changed.wav" );
			}

			m_pReadyImages[1]->SetVisible( false ); 
			m_pReadyLabels[1]->SetText( g_pVGuiLocalize->Find( "#TF_TradeWindow_NotReady" ) );
		}
	}

	bool bIHaveConfirmed = trade.GetTradeConfirmation(steamapicontext->SteamUser()->GetSteamID());
	if ( m_pConfirmButton )
	{
		vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( GetScheme() );
		if ( bIHaveConfirmed )
		{
			m_pConfirmButton->SetText( "#TF_TradeWindow_Trading" );
			m_pConfirmButton->SetFont( pScheme->GetFont( "HudFontSmallBold", true ) );
			
		}
		else if ( bIAmReady && bTheyAreReady )
		{
			m_pConfirmButton->SetText( "#TF_TradeWindow_TradeNow" );
			m_pConfirmButton->SetFont( pScheme->GetFont( "HudFontSmallBold", true ) ); 
		}
		else
		{
			m_pConfirmButton->SetText( "#TF_TradeWindow_WaitingForTrade" );
			m_pConfirmButton->SetFont( pScheme->GetFont( "HudFontSmallestBold", true ) ); 
		}
	}
	vgui::Panel *pEllipsisPanel = FindChildByName( "ConfirmEllipsis" );
	if ( pEllipsisPanel )
	{
		pEllipsisPanel->SetVisible( bIHaveConfirmed );
		if ( m_pConfirmButton && bIHaveConfirmed )
		{
			m_pConfirmButton->InvalidateLayout( true, false );
			int iPosX, iPosY;
			m_pConfirmButton->GetPos( iPosX, iPosY );
			int iContentWidth, iContentHeight;
			m_pConfirmButton->GetContentSize( iContentWidth, iContentHeight );
			// we can do this because we know it is centered and there is no good way to get at the freaking value
			int iInsetX = ( m_pConfirmButton->GetWide() - iContentWidth ) / 2;
			pEllipsisPanel->SetPos( iPosX + iInsetX + iContentWidth, iPosY );
			pEllipsisPanel->SetZPos( m_pConfirmButton->GetZPos() + 1 );
		}
	}

	if ( m_pReadyButton )
	{
		m_pReadyButton->SetEnabled( !bIHaveConfirmed );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CTradingPanel::AllowSelection( void )
{
	// Don't allow selection once I've confirmed a trade.
	if ( !steamapicontext || !steamapicontext->SteamUser() )
		return true;
	const CTradingSession &trade = Trading_GetLocalSession();
	return !trade.GetTradeConfirmation(steamapicontext->SteamUser()->GetSteamID());
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CTradingPanel::AllowDragging( CItemModelPanel *panel )
{
	// Don't allow dragging once I've confirmed a trade.
	if ( !steamapicontext || !steamapicontext->SteamUser() )
		return true;

	// We can never drag Their Offerings
	int iDraggedFromPos = GetBackpackPositionForPanel(panel);
	if ( IsTheirOffering(iDraggedFromPos) )
		return false;

	const CTradingSession &trade = Trading_GetLocalSession();
	return !trade.GetTradeConfirmation(steamapicontext->SteamUser()->GetSteamID());
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "cancel" ) )
	{
		ShowPanel( false, false );
		return;
	}
	else if ( !Q_stricmp( command, "ready" ) )
	{
		InvalidateLayout( false, true );

		Trading_ToggleReadiness();
		UpdateModelPanels();
		return;
	}
	else if ( !Q_stricmp( command, "confirm_trade" ) )
	{
		Trading_Confirm();
		return;
	}
	else if ( !Q_stricmp( command, "showdetails" ) )
	{
		for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
		{
			if ( m_pItemModelPanels[i]->IsSelected() && m_pItemModelPanels[i]->HasItem() )
			{
#ifdef TF_CLIENT_DLL
				const CTradingSession &trade = Trading_GetLocalSession();
				C_CTF_GameStats.Event_Trading( IE_TRADING_WENT_TO_ARMORY, 
					m_pItemModelPanels[i]->GetItem(), m_bLocalPlayerIsPartyA, 
					trade.GetSteamIDPartyA().ConvertToUint64(), trade.GetSteamIDPartyB().ConvertToUint64() );
#endif
				m_bEventLogging = false;

#ifdef TF_CLIENT_DLL
				m_pArmoryPanel->ShowPanel( m_pItemModelPanels[i]->GetItem()->GetItemIndex() );
#endif
				break;
			}
		}
		return;
	}

	BaseClass::OnCommand( command );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::OnItemPanelMouseDoublePressed( vgui::Panel *panel )
{
	if ( !AllowSelection() )
		return;

	CItemModelPanel *pItemPanel = dynamic_cast < CItemModelPanel * > ( panel );

	if ( pItemPanel && IsVisible() && pItemPanel->HasItem() )
	{
		int iPos = GetBackpackPositionForPanel(pItemPanel);
		if ( IsTradingSlot(iPos) )
		{
			if ( IsMyOffering(iPos) )
			{
				// Double clicked on an item in the Trading area. Remove it.
				Trading_RemoveItem( pItemPanel->GetItem() );

				pItemPanel->SetSelected( false );
				SetBorderForItem( pItemPanel, false );
			}
		}
		else
		{
			// Double clicked on an item in the backpack. Move it to the Trading area.
			// Find the first empty Trading spot.
			const CTradingSession &trade = Trading_GetLocalSession();
			const tTradeItemsVector &vecMyOfferings = (m_bLocalPlayerIsPartyA ? trade.GetItemsPartyA() : trade.GetItemsPartyB() );
			for ( int i = 0; i < MAX_ITEMS_PER_TRADE; i++ )
			{
				if ( vecMyOfferings[i] == 0 )
				{
					Trading_SetItem( pItemPanel->GetItem(), i, false );

					pItemPanel->SetSelected( false );
					SetBorderForItem( pItemPanel, false );
					break;
				}
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::OnAvatarMousePressed( vgui::Panel *panel )
{
	if ( steamapicontext && steamapicontext->SteamFriends() )
	{
		const CTradingSession &trade = Trading_GetLocalSession();
		if ( trade.GetHasStarted() )
		{
			CSteamID steamID = ( trade.GetSteamIDPartyA() == steamapicontext->SteamUser()->GetSteamID() ) ? trade.GetSteamIDPartyB() : trade.GetSteamIDPartyA();
			steamapicontext->SteamFriends()->ActivateGameOverlayToUser( "steamid", steamID );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::OnTextChanged( KeyValues *data )
{
	const CTradingSession &trade = Trading_GetLocalSession();
	if ( !trade.GetHasStarted() )
		return;
	
	// notify other party that we are typing
	if ( m_bTyping == false )
	{
		m_bTyping = true;
		GCSDK::CGCMsg< MsgGCTrading_TradeTypingChatMsg_t > msg( k_EMsgGCTrading_TradeTypingChatMsg );
		GCClientSystem()->BSendMessage( msg );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CTradingPanel::OnTick( void )
{
	BaseClass::OnTick();

	if ( steamapicontext == NULL || steamapicontext->SteamUser() == NULL )
		return;

	if ( IsVisible() )
	{
		const CTradingSession &trade = Trading_GetLocalSession();
		bool bAllowConfirm = trade.AllowTradeAccepts() && 
							 trade.IsReadyToTrade( trade.GetSteamIDPartyA() ) && 
							 trade.IsReadyToTrade( trade.GetSteamIDPartyB() ) &&
							 !trade.GetTradeConfirmation( steamapicontext->SteamUser()->GetSteamID() );

		if ( m_pConfirmButton && m_pConfirmButton->IsEnabled() != bAllowConfirm )
		{
			m_pConfirmButton->SetEnabled( bAllowConfirm );
			if ( !bAllowConfirm )
			{
				m_pConfirmButton->SetArmed( false );
			}
		}

		++m_iTickCount;
		bool bIHaveConfirmed = trade.GetTradeConfirmation(steamapicontext->SteamUser()->GetSteamID());
		if ( bIHaveConfirmed )
		{
			int iTextChoice = ( m_iTickCount / 100 ) % 4;
			switch ( iTextChoice )
			{
				case 0:
					SetDialogVariable( "confirm_button_ellipsis", g_pVGuiLocalize->Find( "#TF_TradeWindow_Ellipsis1" ) );
					break;
				case 1:
					SetDialogVariable( "confirm_button_ellipsis", g_pVGuiLocalize->Find( "#TF_TradeWindow_Ellipsis2" ) );
					break;
				case 2:
					SetDialogVariable( "confirm_button_ellipsis", g_pVGuiLocalize->Find( "#TF_TradeWindow_Ellipsis3" ) );
					break;
				case 3:
					SetDialogVariable( "confirm_button_ellipsis", g_pVGuiLocalize->Find( "#TF_TradeWindow_Ellipsis4" ) );
					break;
			} // switch
		}

		bool bPreventChanges = !trade.AllowTradeAccepts();
		if ( m_pConfirmDisabledLabel && m_pConfirmDisabledLabel->IsVisible() != bPreventChanges )
		{
			m_pConfirmDisabledLabel->SetVisible( bPreventChanges );
		}

		if ( m_pReadyButton )
		{
			m_pReadyButton->SetPaintBackgroundType( 0 );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
ConVar *CTradingPanel::GetExplanationConVar( void )
{
	return &tf_explanations_tradingpanel;
}


static vgui::DHANDLE<CTradingPanel> g_TradingPanel;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CTradingPanel *OpenTradingPanel( void )
{
	if (!g_TradingPanel.Get())
	{
		g_TradingPanel = vgui::SETUP_PANEL( new CTradingPanel( NULL ) );
		g_TradingPanel->InvalidateLayout( false, true );
	}

	// DONT SHIP THIS
	//g_TradingPanel->InvalidateLayout( false, true );

	engine->ClientCmd_Unrestricted( "gameui_activate" );
	g_TradingPanel->ShowPanel( true, false );

	return g_TradingPanel;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CTradingPanel *GetTradingPanel( void )
{
	return g_TradingPanel.Get();
}


//-----------------------------------------------------------------------------
// Purpose: GC Msg handler to receive the trade chat message 
//-----------------------------------------------------------------------------
class CGCMsgGCTrading_TradeChatMsg : public GCSDK::CGCClientJob
{
public:
	CGCMsgGCTrading_TradeChatMsg( GCSDK::CGCClient *pClient ) : GCSDK::CGCClientJob( pClient ) {}

	virtual bool BYieldingRunGCJob( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CGCMsg<MsgGCTrading_TradeChatMsg_t> msg( pNetPacket );
		CUtlString chatmsg;
		msg.BReadStr( &chatmsg );

		if ( GetTradingPanel() )
		{
			GetTradingPanel()->ChatMsgReceived( chatmsg );
		}

		return true;
	}

};
GC_REG_JOB( GCSDK::CGCClient, CGCMsgGCTrading_TradeChatMsg, "CGCMsgGCTrading_TradeChatMsg", k_EMsgGCTrading_TradeChatMsg, GCSDK::k_EServerTypeGCClient );


//-----------------------------------------------------------------------------
// Purpose: GC Msg handler to receive the trade chat message 
//-----------------------------------------------------------------------------
class CGCMsgGCTrading_TradeTypingChatMsg : public GCSDK::CGCClientJob
{
public:
	CGCMsgGCTrading_TradeTypingChatMsg( GCSDK::CGCClient *pClient ) : GCSDK::CGCClientJob( pClient ) {}

	virtual bool BYieldingRunGCJob( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CGCMsg<MsgGCTrading_TradeTypingChatMsg_t> msg( pNetPacket );

		if ( GetTradingPanel() )
		{
			GetTradingPanel()->PartnerIsTyping();
		}

		return true;
	}
};
GC_REG_JOB( GCSDK::CGCClient, CGCMsgGCTrading_TradeTypingChatMsg, "CGCMsgGCTrading_TradeTypingChatMsg", k_EMsgGCTrading_TradeTypingChatMsg, GCSDK::k_EServerTypeGCClient );
