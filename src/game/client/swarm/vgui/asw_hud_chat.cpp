//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose:  ASW version of hud_chat.cpp (exclude hud_chat.cpp from build)
//
//=============================================================================//

#include "cbase.h"
#include "asw_hud_chat.h"
#include "hud_macros.h"
#include "text_message.h"
#include "vguicenterprint.h"
#include "hud_basechat.h"
#include <vgui/ILocalize.h>
#include "asw_shareddefs.h"
#include "c_playerresource.h"
#include "asw_gamerules.h"

DECLARE_HUDELEMENT_FLAGS( CHudChat, HUDELEMENT_SS_FULLSCREEN_ONLY );

DECLARE_HUD_MESSAGE( CHudChat, SayText );
DECLARE_HUD_MESSAGE( CHudChat, SayText2 );
DECLARE_HUD_MESSAGE( CHudChat, TextMsg );

//Color g_ASWColorGrey( 66, 142, 192, 255 );
Color g_ASWColorGrey( 255, 255, 0, 255 );
Color g_ASWColorWhite( 255, 255, 255, 255 );
extern ConVar asw_hud_alpha;

ConVar asw_hijack_chat( "asw_hijack_chat", "0" );

//=====================
//CHudChat
//=====================

CHudChat::CHudChat( const char *pElementName ) : BaseClass( pElementName )
{
	SetProportional( false );
}

void CHudChat::Init( void )
{
	BaseClass::Init();

	HOOK_HUD_MESSAGE( CHudChat, SayText );
	HOOK_HUD_MESSAGE( CHudChat, SayText2 );
	HOOK_HUD_MESSAGE( CHudChat, TextMsg );
}

#ifdef INFESTED_DLL
void CHudChat::UpdateBackground()
{
	if ( ASWGameRules() && ASWGameRules()->GetGameState() == ASW_GS_INGAME )
	{
		SetPaintBackgroundEnabled( true );
		if ( GetChatHistory() )
		{
			GetChatHistory()->SetPaintBackgroundEnabled( true );
		}
	}
	else
	{
		SetPaintBackgroundEnabled( false );
		if ( GetChatHistory() )
		{
			GetChatHistory()->SetPaintBackgroundEnabled( false );
		}
	}
}

void CHudChat::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	// if someone is borrowing our history panel, we need to grab it back for the scheme apply else it'll end up the wrong size on a res change
	vgui::Panel *pHijacker=NULL;
	if (m_hHijacker.Get())
	{
		pHijacker = m_hHijacker.Get();
		ReturnChat(pHijacker);
	}
	BaseClass::ApplySchemeSettings( pScheme );
	if (pHijacker)
	{
		if (GetChatHistory())
			GetChatHistory()->InvalidateLayout(true, true);
		HijackChat(pHijacker);
	}

	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetFgColor( Color( 0, 0, 0, 0 ) );

	UpdateBackground();

	if (m_pFiltersButton)
	{
		m_pFiltersButton->SetFont( pScheme->GetFont( "DefaultSmall", IsProportional() ) );
		m_pFiltersButton->SetVisible( false );
	}
}

void CHudChat::CreateChatInputLine( void )
{
	m_pChatInput = new CASWChatInputLine( this, "ChatInputLine" );
	m_pChatInput->SetVisible( false );

	if ( GetChatHistory() )
	{
		GetChatHistory()->SetMaximumCharCount( 127 * 100 );
		GetChatHistory()->SetVisible( true );
	}
}

void CHudChat::CreateChatLines( void )
{
	m_ChatLine = new CASWChatLine( this, "ChatLine1" );
	m_ChatLine->SetVisible( false );		
}
#endif

//-----------------------------------------------------------------------------
// Purpose: Reads in a player's Chat text from the server
//-----------------------------------------------------------------------------
void CHudChat::MsgFunc_SayText2( bf_read &msg )
{
	int client = msg.ReadByte();
	bool bWantsToChat = msg.ReadByte() ? true : false;

	wchar_t szBuf[6][256];
	char untranslated_msg_text[256];
	wchar_t *msg_text = ReadLocalizedString( msg, szBuf[0], sizeof( szBuf[0] ), false, untranslated_msg_text, sizeof( untranslated_msg_text ) );

	// keep reading strings and using C format strings for subsituting the strings into the localised text string
	ReadChatTextString ( msg, szBuf[1], sizeof( szBuf[1] ) );		// player name
	ReadChatTextString ( msg, szBuf[2], sizeof( szBuf[2] ) );		// chat text
	ReadLocalizedString( msg, szBuf[3], sizeof( szBuf[3] ), true );
	ReadLocalizedString( msg, szBuf[4], sizeof( szBuf[4] ), true );

	g_pVGuiLocalize->ConstructString( szBuf[5], sizeof( szBuf[5] ), msg_text, 4, szBuf[1], szBuf[2], szBuf[3], szBuf[4] );

	char ansiString[512];
	g_pVGuiLocalize->ConvertUnicodeToANSI( ConvertCRtoNL( szBuf[5] ), ansiString, sizeof( ansiString ) );

	if ( bWantsToChat )
	{
		int iFilter = CHAT_FILTER_NONE;

		if ( client > 0 && g_PR && (g_PR->GetTeam( client ) != g_PR->GetTeam( GetLocalPlayerIndex() )) )
		{
			iFilter = CHAT_FILTER_PUBLICCHAT;
		}

		// print raw chat text
		ChatPrintf( client, iFilter, "%s", ansiString );

		Msg( "%s\n", RemoveColorMarkup(ansiString) );

		CLocalPlayerFilter filter;
		//C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "HudChat.Message" );
	}
	else
	{
		// print raw chat text
		ChatPrintf( client, GetFilterForString( untranslated_msg_text), "%s", ansiString );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pszName - 
//			iSize - 
//			*pbuf - 
//-----------------------------------------------------------------------------
void CHudChat::MsgFunc_SayText( bf_read &msg )
{
	char szString[256];

	int iPlayerID = msg.ReadByte(); // client ID
	msg.ReadString( szString, sizeof(szString) );
	//Printf( CHAT_FILTER_NONE, "%s", szString );
	ChatPrintf( iPlayerID, CHAT_FILTER_PUBLICCHAT, "%s", szString );
}


// Message handler for text messages
// displays a string, looking them up from the titles.txt file, which can be localised
// parameters:
//   byte:   message direction  ( HUD_PRINTCONSOLE, HUD_PRINTNOTIFY, HUD_PRINTCENTER, HUD_PRINTTALK )
//   string: message 
// optional parameters:
//   string: message parameter 1
//   string: message parameter 2
//   string: message parameter 3
//   string: message parameter 4
// any string that starts with the character '#' is a message name, and is used to look up the real message in titles.txt
// the next (optional) one to four strings are parameters for that string (which can also be message names if they begin with '#')

void CHudChat::MsgFunc_TextMsg( bf_read &msg )
{
	char szString[2048];
	int msg_dest = msg.ReadByte();

	wchar_t szBuf[5][128];
	wchar_t outputBuf[256];

	for ( int i=0; i<5; ++i )
	{
		msg.ReadString( szString, sizeof(szString) );
		char *tmpStr = hudtextmessage->LookupString( szString, &msg_dest );
		const wchar_t *pBuf = g_pVGuiLocalize->Find( tmpStr );
		if ( pBuf )
		{
			// Copy pBuf into szBuf[i].
			int nMaxChars = sizeof( szBuf[i] ) / sizeof( wchar_t );
			wcsncpy( szBuf[i], pBuf, nMaxChars );
			szBuf[i][nMaxChars-1] = 0;
		}
		else
		{
			if ( i )
			{
				StripEndNewlineFromString( tmpStr );  // these strings are meant for subsitution into the main strings, so cull the automatic end newlines
			}
			g_pVGuiLocalize->ConvertANSIToUnicode( tmpStr, szBuf[i], sizeof(szBuf[i]) );
		}
	}

	if ( !cl_showtextmsg.GetInt() )
		return;

	int len;
	switch ( msg_dest )
	{
	case HUD_PRINTCENTER:
		g_pVGuiLocalize->ConstructString( outputBuf, sizeof(outputBuf), szBuf[0], 4, szBuf[1], szBuf[2], szBuf[3], szBuf[4] );
		GetCenterPrint()->Print( ConvertCRtoNL( outputBuf ) );
		break;

	case HUD_PRINTNOTIFY:
		szString[0] = 1;  // mark this message to go into the notify buffer
		g_pVGuiLocalize->ConstructString( outputBuf, sizeof(outputBuf), szBuf[0], 4, szBuf[1], szBuf[2], szBuf[3], szBuf[4] );
		g_pVGuiLocalize->ConvertUnicodeToANSI( outputBuf, szString+1, sizeof(szString)-1 );
		len = strlen( szString );
		if ( len && szString[len-1] != '\n' && szString[len-1] != '\r' )
		{
			Q_strncat( szString, "\n", sizeof(szString), 1 );
		}
		Msg( "%s", ConvertCRtoNL( szString ) );
		break;

	case HUD_PRINTTALK:
		g_pVGuiLocalize->ConstructString( outputBuf, sizeof(outputBuf), szBuf[0], 4, szBuf[1], szBuf[2], szBuf[3], szBuf[4] );
		g_pVGuiLocalize->ConvertUnicodeToANSI( outputBuf, szString, sizeof(szString) );
		len = strlen( szString );
		if ( len && szString[len-1] != '\n' && szString[len-1] != '\r' )
		{
			Q_strncat( szString, "\n", sizeof(szString), 1 );
		}
		ChatPrintf( 0, CHAT_FILTER_SERVERMSG, "%s", ConvertCRtoNL( szString ) );
		break;

	case HUD_PRINTCONSOLE:
		g_pVGuiLocalize->ConstructString( outputBuf, sizeof(outputBuf), szBuf[0], 4, szBuf[1], szBuf[2], szBuf[3], szBuf[4] );
		g_pVGuiLocalize->ConvertUnicodeToANSI( outputBuf, szString, sizeof(szString) );
		len = strlen( szString );
		if ( len && szString[len-1] != '\n' && szString[len-1] != '\r' )
		{
			Q_strncat( szString, "\n", sizeof(szString), 1 );
		}
		Msg( "%s", ConvertCRtoNL( szString ) );
		break;
	case ASW_HUD_PRINTTALKANDCONSOLE:
		g_pVGuiLocalize->ConstructString( outputBuf, sizeof(outputBuf), szBuf[0], 4, szBuf[1], szBuf[2], szBuf[3], szBuf[4] );
		g_pVGuiLocalize->ConvertUnicodeToANSI( outputBuf, szString, sizeof(szString) );
		len = strlen( szString );
		if ( len && szString[len-1] != '\n' && szString[len-1] != '\r' )
		{
			Q_strncat( szString, "\n", sizeof(szString), 1 );
		}
		Msg( "%s", ConvertCRtoNL( szString ) );
		ChatPrintf( 0, CHAT_FILTER_SERVERMSG, "%s", ConvertCRtoNL( szString ) );
		break;
	}
	/*
	char szString[2048];
	int msg_dest = msg.ReadByte();
	static char szBuf[6][128];

	msg.ReadString( szString, sizeof(szString) );
	char *msg_text = hudtextmessage->LookupString( szString, &msg_dest );
	Q_strncpy( szBuf[0], msg_text, sizeof( szBuf[0] ) );
	msg_text = szBuf[0];

	// keep reading strings and using C format strings for subsituting the strings into the localised text string
	msg.ReadString( szString, sizeof(szString) );
	char *sstr1 = hudtextmessage->LookupString( szString );
	Q_strncpy( szBuf[1], sstr1, sizeof( szBuf[1] ) );
	sstr1 = szBuf[1];

	StripEndNewlineFromString( sstr1 );  // these strings are meant for subsitution into the main strings, so cull the automatic end newlines
	msg.ReadString( szString, sizeof(szString) );
	char *sstr2 = hudtextmessage->LookupString( szString );
	Q_strncpy( szBuf[2], sstr2, sizeof( szBuf[2] ) );
	sstr2 = szBuf[2];

	StripEndNewlineFromString( sstr2 );
	msg.ReadString( szString, sizeof(szString) );
	char *sstr3 = hudtextmessage->LookupString( szString );
	Q_strncpy( szBuf[3], sstr3, sizeof( szBuf[3] ) );
	sstr3 = szBuf[3];

	StripEndNewlineFromString( sstr3 );
	msg.ReadString( szString, sizeof(szString) );
	char *sstr4 = hudtextmessage->LookupString( szString );
	Q_strncpy( szBuf[4], sstr4, sizeof( szBuf[4] ) );
	sstr4 = szBuf[4];

	StripEndNewlineFromString( sstr4 );
	char *psz = szBuf[5];

	if ( !cl_showtextmsg.GetInt() )
	return;

	switch ( msg_dest )
	{
	case HUD_PRINTCENTER:
	Q_snprintf( psz, sizeof( szBuf[5] ), msg_text, sstr1, sstr2, sstr3, sstr4 );
	internalCenterPrint->Print( ConvertCRtoNL( psz ) );
	break;

	case HUD_PRINTNOTIFY:
	psz[0] = 1;  // mark this message to go into the notify buffer
	Q_snprintf( psz+1, sizeof( szBuf[5] ) - 1, msg_text, sstr1, sstr2, sstr3, sstr4 );
	Msg( "%s", ConvertCRtoNL( psz ) );
	break;

	case HUD_PRINTTALK:
	Q_snprintf( psz, sizeof( szBuf[5] ), msg_text, sstr1, sstr2, sstr3, sstr4 );
	Printf( CHAT_FILTER_NONE, "%s", ConvertCRtoNL( psz ) );
	break;

	case HUD_PRINTCONSOLE:
	Q_snprintf( psz, sizeof( szBuf[5] ), msg_text, sstr1, sstr2, sstr3, sstr4 );
	Msg( "%s", ConvertCRtoNL( psz ) );
	break;
	// asw added
	#ifdef INFESTED_DLL
	case ASW_HUD_PRINTTALKANDCONSOLE:		
	Q_snprintf( psz, sizeof( szBuf[5] ), msg_text, sstr1, sstr2, sstr3, sstr4 );
	// talk
	Printf( CHAT_FILTER_NONE, "%s", ConvertCRtoNL( psz ) );
	// console		
	Msg( "%s", ConvertCRtoNL( psz ) );
	break;
	#endif
	}
	*/
}


int CHudChat::GetChatInputOffset( void )
{
	if ( m_pChatInput->IsVisible() )
	{
		return m_iFontHeight;
	}
	else
		return 0;
}

void CHudChat::InsertBlankPage()
{
	for (int i=0;i<7;i++)
	{
		ChatPrintf(0, CHAT_FILTER_NONE, " ");
	}
}

#ifdef INFESTED_DLL // customising the chat and input lines

//=====================
//CHudChatLine
//=====================

CASWChatLine::CASWChatLine( vgui::Panel *parent, const char *panelName ) : CBaseHudChatLine( parent, panelName )
{
	vgui::HScheme SwarmScheme = vgui::scheme()->LoadSchemeFromFile("resource/SwarmSchemeNew.res", "SwarmSchemeNew");
	SetScheme(SwarmScheme);
}	

void CASWChatLine::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetBorder( NULL );
	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetFgColor( Color( 0, 0, 0, 0 ) );

	m_hFont = pScheme->GetFont( "Default", IsProportional() );
	SetFont( m_hFont );
}

void CASWChatLine::PerformFadeout( void )
{
	BaseClass::PerformLayout();
}



//=====================
//CHudChatInputLine
//=====================

void CASWChatInputLine::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	vgui::HFont hFont = pScheme->GetFont( "Default", IsProportional() );

	m_pPrompt->SetFont( hFont );
	m_pInput->SetFont( hFont );

	m_pInput->SetFgColor( pScheme->GetColor( "Chat.TypingText", pScheme->GetColor( "Panel.FgColor", Color( 255, 255, 255, 255 ) ) ) );
}
#endif

Color CHudChat::GetTextColorForClient( TextColor colorNum, int clientIndex )
{
	Color c;
	switch ( colorNum )
	{
	case COLOR_PLAYERNAME:
		c = GetClientColor( clientIndex );
		break;

	case COLOR_LOCATION:
		c = g_ASWColorGrey;
		break;

	default:
		c = GetClientColor( clientIndex );
		//c = g_ASWColorWhite;
	}

	return Color( c[0], c[1], c[2], 255 );
}

//-----------------------------------------------------------------------------
Color CHudChat::GetClientColor( int clientIndex )
{
	if ( clientIndex == 0 ) // console msg
	{
		return g_ASWColorGrey;
	}
	else if( g_PR )
	{
		return g_ASWColorWhite;
	}

	return g_ASWColorWhite;
}

// these give the chat elements to another panel temporarily
//  used so our briefing/debrief frames etc can have chat
void CHudChat::HijackChat( vgui::Panel *pNewParent )
{
	if ( !asw_hijack_chat.GetBool() )
		return;

	if (!pNewParent)
		return;

	m_hHijacker = pNewParent;
	if (GetChatHistory())
	{
		GetChatHistory()->SetParent(pNewParent);
		// ASWTODO - put back in or remove if we have a better way of showing chat during frames
		//GetChatHistory()->m_hHijacker = pNewParent;

		GetChatHistory()->SetMouseInputEnabled( true );
		GetChatHistory()->SetKeyBoardInputEnabled( false );
		GetChatHistory()->SetVerticalScrollbar( true );
		GetChatHistory()->ResetAllFades( true );
		GetChatHistory()->SetPaintBorderEnabled( true );
		GetChatHistory()->SetVisible( true );
		GetChatHistory()->GotoTextEnd();
	}
}

void CHudChat::ReturnChat( vgui::Panel *pOldParent )
{
	// if no-one else has claimed the chat, then let's grab it back
	if (m_hHijacker.Get() == pOldParent)
	{
		if (GetChatHistory())
		{
			GetChatHistory()->SetParent(this);
			// ASWTODO - put back in or remove if we have a better way of showing chat during frames
			//GetChatHistory()->m_hHijacker = NULL;

			if ( !IsKeyBoardInputEnabled() )
			{
				GetChatHistory()->SetPaintBorderEnabled( false );
				GetChatHistory()->GotoTextEnd();
				GetChatHistory()->SetMouseInputEnabled( false );
				GetChatHistory()->SetVerticalScrollbar( false );
				//GetChatHistory()->ResetAllFades( false, true, CHAT_HISTORY_FADE_TIME );
				GetChatHistory()->SelectNoText();
				GetChatHistory()->SetBgColor( Color(0, 0, 0, 0 ) );
			}
			FadeChatHistory();
		}
		m_hHijacker = NULL;
	}
}

void CHudChat::OnTick()
{
	BaseClass::OnTick();

	// show 4 lines when hijacked
	if (m_hHijacker.Get())
	{
		int iLines = 4;
		if (ScreenHeight() <= 480)
			iLines = 3;
		GetChatHistory()->SetBounds(0,0, ScreenWidth() * 0.625f, m_iFontHeight * iLines);
		GetChatHistory()->SetBgColor( Color( 0, 0, 0, asw_hud_alpha.GetInt() ) );
	}
	else
	{
		float fScale = ScreenHeight() / 480.0f;
		GetChatHistory()->SetBounds(10*fScale, 17*fScale, 300*fScale, GetChatHistory()->GetTall());
	}

	// hack to fix visibility of the scrollbar
	GetChatHistory()->SetVerticalScrollbar( IsKeyBoardInputEnabled() || m_hHijacker.Get() );   	// scroll bar always visible if we're hijacked into the debrief
}

void CHudChat::StartMessageMode( int iMessageModeType )
{
	BaseClass::StartMessageMode( iMessageModeType );
	UpdateBackground();
}

void CHudChat::StopMessageMode( bool bFade )
{
	BaseClass::StopMessageMode( bFade );
	UpdateBackground();
}
