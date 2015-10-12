//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//

#include "cbase.h"
#include "dota_hud_chat.h"
#include "hud_macros.h"
#include "text_message.h"
#include "vguicenterprint.h"
#include "vgui/ILocalize.h"
#include "engine/IEngineSound.h"
#include "c_playerresource.h"
#include "c_baseplayer.h"
#include "dota_gamerules.h"
#include "ihudlcd.h"
#include "hud.h"
#include <vgui/IScheme.h>
#include "c_dota_player_resource.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

DECLARE_HUDELEMENT_FLAGS( CHudChat, HUDELEMENT_SS_FULLSCREEN_ONLY );
DECLARE_HUD_MESSAGE( CHudChat, SayText );
DECLARE_HUD_MESSAGE( CHudChat, SayText2 );
DECLARE_HUD_MESSAGE( CHudChat, TextMsg );

using namespace vgui;


//=====================
//CHudChatLine
//=====================

void CHudChatLine::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_hFont = pScheme->GetFont( "ChatFont" );
	SetBorder( NULL );
	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetFgColor( Color( 0, 0, 0, 0 ) );

	SetFont( m_hFont );
}

CHudChatLine::CHudChatLine( vgui::Panel *parent, const char *panelName ) : CBaseHudChatLine( parent, panelName )
{
	m_text = NULL;
}


//=====================
//CHudChatInputLine
//=====================

void CHudChatInputLine::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
}



//=====================
//CHudChat
//=====================

CHudChat::CHudChat( const char *pElementName ) : BaseClass( pElementName )
{
#if defined ( _GAMECONSOLE )
	RegisterForRenderGroup( "mid" );
#endif
}

void CHudChat::CreateChatInputLine( void )
{
	m_pChatInput = new CHudChatInputLine( this, "ChatInputLine" );
	m_pChatInput->SetVisible( false );
}

void CHudChat::CreateChatLines( void )
{
	m_ChatLine = new CHudChatLine( this, "ChatLine1" );
	m_ChatLine->SetVisible( false );
}

void CHudChat::Init( void )
{
	BaseClass::Init();

	HOOK_HUD_MESSAGE( CHudChat, SayText );
	HOOK_HUD_MESSAGE( CHudChat, SayText2 );
	HOOK_HUD_MESSAGE( CHudChat, TextMsg );

	ListenForGameEvent( "dota_player_kill" );
	ListenForGameEvent( "dota_tower_kill" );
	ListenForGameEvent( "dota_tower_deny" );
}

//-----------------------------------------------------------------------------
// Purpose: Hides us when our render group is hidden
// move render group to base chat when its safer
//-----------------------------------------------------------------------------
bool CHudChat::ShouldDraw( void )
{
	return CHudElement::ShouldDraw();
}

//-----------------------------------------------------------------------------
// Purpose: Overrides base reset to not cancel chat at round restart
//-----------------------------------------------------------------------------
void CHudChat::Reset( void )
{
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CHudChat::GetChatInputOffset( void )
{
	if ( m_pChatInput->IsVisible() )
	{
		return m_iFontHeight;
	}
	else
	{
		return 0;
	}
}

int CHudChat::GetFilterForString( const char *pString )
{
	return BaseClass::GetFilterForString( pString );
}

//-----------------------------------------------------------------------------
Color CHudChat::GetClientColor( int clientIndex )
{
	return g_pDOTAPlayerResource->GetPlayerColor( UTIL_PlayerByIndex( clientIndex ) );
}
//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudChat::IsVisible( void )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( GetSplitScreenPlayerSlot() );

	return BaseClass::IsVisible();
}

const char *CHudChat::GetDisplayedSubtitlePlayerName( int clientIndex )
{
	return GetDisplayedSubtitlePlayerName( clientIndex );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
Color CHudChat::GetTextColorForClient( TextColor colorNum, int clientIndex )
{
	IScheme *pScheme = scheme()->GetIScheme( GetScheme() );

	if ( pScheme == NULL )
		return Color( 255, 255, 255, 255 );

	Color c;
	switch ( colorNum )
	{
	case COLOR_PLAYERNAME:
		c = GetClientColor( clientIndex );
		break;

	case COLOR_LOCATION:
		c = g_ColorDarkGreen;
		break;

	// VICTIM COLOR
	case COLOR_MOD_CUSTOM:
		{
			vgui::IScheme *pClientScheme = vgui::scheme()->GetIScheme( vgui::scheme()->GetScheme( "ClientScheme" ) );
			c = pClientScheme->GetColor( "DOTA.GoldColor", Color( 255, 255, 255, 255 ) );
		break;
		}
	case COLOR_MOD_CUSTOM2:
		c = GetClientColor( m_iVictimIndex );
		break;
	case COLOR_ACHIEVEMENT:
		{
			IScheme *pSourceScheme = scheme()->GetIScheme( scheme()->GetScheme( "SourceScheme" ) ); 
			if ( pSourceScheme )
			{
				c = pSourceScheme->GetColor( "SteamLightGreen", GetBgColor() );
			}
			else
			{
				c = pScheme->GetColor( "DOTA.ChatTextYellow", GetBgColor() );
			}
		}
		break;

	default:
		c = pScheme->GetColor( "DOTA.ChatTextYellow", GetBgColor() );
	}

	return Color( c[0], c[1], c[2], 255 );
}

int CHudChat::GetFilterFlags( void )
{
	return BaseClass::GetFilterFlags();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudChat::FireGameEvent( IGameEvent *event )
{
	const char *eventname = event->GetName();

	if ( Q_strcmp( "dota_player_kill", eventname ) == 0 )
	{
		int iBounty = event->GetInt("bounty");

		C_BasePlayer *pKiller =  UTIL_PlayerByUserId( event->GetInt("killer_userid") );
		C_BasePlayer *pVictim =  UTIL_PlayerByUserId( event->GetInt("victim_userid") );

		if ( pVictim == NULL || g_pDOTAPlayerResource == NULL )
			return;

		if ( pKiller )
		{
			wchar_t wszKillerName[MAX_PLAYER_NAME_LENGTH];
			g_pVGuiLocalize->ConvertANSIToUnicode( g_pDOTAPlayerResource->GetPlayerName( pKiller->entindex() ), wszKillerName, sizeof( wszKillerName ) );

			wchar_t wszVictimName[MAX_PLAYER_NAME_LENGTH];
			g_pVGuiLocalize->ConvertANSIToUnicode( g_pDOTAPlayerResource->GetPlayerName( pVictim->entindex() ), wszVictimName, sizeof( wszVictimName ) );

			wchar_t wszBounty[64];
			_snwprintf( wszBounty, sizeof( wszBounty ) / sizeof( wchar_t ), L"%d", iBounty );

			wchar_t wszLocalizedString[256];
			g_pVGuiLocalize->ConstructString( wszLocalizedString, sizeof( wszLocalizedString ), g_pVGuiLocalize->Find( "#DOTA_Chat_PlayerKilled" ), 3, wszKillerName, wszVictimName, wszBounty );
			
			char szLocalized[1024];
			g_pVGuiLocalize->ConvertUnicodeToANSI( wszLocalizedString, szLocalized, sizeof( szLocalized ) );

			m_iVictimIndex = pVictim->entindex();

			ChatPrintf( pKiller->entindex(), CHAT_FILTER_SERVERMSG, "%s", szLocalized );
		}
		else
		{
			wchar_t wszVictimName[MAX_PLAYER_NAME_LENGTH];
			g_pVGuiLocalize->ConvertANSIToUnicode( g_pDOTAPlayerResource->GetPlayerName( pVictim->entindex() ), wszVictimName, sizeof( wszVictimName ) );

			wchar_t wszBounty[64];
			_snwprintf( wszBounty, sizeof( wszBounty ) / sizeof( wchar_t ), L"%d", iBounty );

			wchar_t wszLocalizedString[256];
			if ( pVictim->GetTeamNumber() == DOTA_TEAM_GOODGUYS )
			{
				g_pVGuiLocalize->ConstructString( wszLocalizedString, sizeof( wszLocalizedString ), g_pVGuiLocalize->Find( "#DOTA_Chat_PlayerKilledBad" ), 2, wszVictimName, wszBounty );
			}
			else
			{
				g_pVGuiLocalize->ConstructString( wszLocalizedString, sizeof( wszLocalizedString ), g_pVGuiLocalize->Find( "#DOTA_Chat_PlayerKilledGood" ), 2, wszVictimName, wszBounty );
			}

			char szLocalized[1024];
			g_pVGuiLocalize->ConvertUnicodeToANSI( wszLocalizedString, szLocalized, sizeof( szLocalized ) );

			m_iVictimIndex = pVictim->entindex();

			ChatPrintf( 0, CHAT_FILTER_SERVERMSG, "%s", szLocalized );
		}
	}
	else if ( Q_strcmp( "dota_tower_kill", eventname ) == 0 )
	{
		C_BasePlayer *pKiller =  UTIL_PlayerByUserId( event->GetInt( "killer_userid" ) );
		if ( pKiller )
		{
			wchar_t wszKillerName[MAX_PLAYER_NAME_LENGTH];
			g_pVGuiLocalize->ConvertANSIToUnicode( g_pDOTAPlayerResource->GetPlayerName( pKiller->entindex() ), wszKillerName, sizeof( wszKillerName ) );

			wchar_t wszLocalizedString[256];
			g_pVGuiLocalize->ConstructString( wszLocalizedString, sizeof( wszLocalizedString ), g_pVGuiLocalize->Find( "#DOTA_Chat_TowerPlayerKilled" ), 1, wszKillerName );

			char szLocalized[1024];
			g_pVGuiLocalize->ConvertUnicodeToANSI( wszLocalizedString, szLocalized, sizeof( szLocalized ) );

			ChatPrintf( 0, CHAT_FILTER_SERVERMSG, "%s", szLocalized );
		}
		else
		{
			char szLocalized[1024];
			if ( event->GetInt( "teamnumber" ) == DOTA_TEAM_GOODGUYS)
			{
				g_pVGuiLocalize->ConvertUnicodeToANSI( g_pVGuiLocalize->Find( "#DOTA_Chat_TowerKilledBad" ), szLocalized, sizeof( szLocalized ) );
			}
			else
			{
				g_pVGuiLocalize->ConvertUnicodeToANSI( g_pVGuiLocalize->Find( "#DOTA_Chat_TowerKilledGood" ), szLocalized, sizeof( szLocalized ) );
			}

			ChatPrintf( 0, CHAT_FILTER_SERVERMSG, "%s", szLocalized );
		}
	}
	else if ( Q_strcmp( "dota_tower_deny", eventname ) == 0 )
	{
		C_BasePlayer *pKiller =  UTIL_PlayerByUserId( event->GetInt( "killer_userid" ) );
		if ( pKiller )
		{
			wchar_t wszKillerName[MAX_PLAYER_NAME_LENGTH];
			g_pVGuiLocalize->ConvertANSIToUnicode( g_pDOTAPlayerResource->GetPlayerName( pKiller->entindex() ), wszKillerName, sizeof( wszKillerName ) );

			wchar_t wszLocalizedString[256];
			g_pVGuiLocalize->ConstructString( wszLocalizedString, sizeof( wszLocalizedString ), g_pVGuiLocalize->Find( "#DOTA_Chat_TowerDenied" ), 1, wszKillerName );

			char szLocalized[1024];
			g_pVGuiLocalize->ConvertUnicodeToANSI( wszLocalizedString, szLocalized, sizeof( szLocalized ) );

			ChatPrintf( 0, CHAT_FILTER_SERVERMSG, "%s", szLocalized );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *fmt - 
//			... - 
//-----------------------------------------------------------------------------
void CHudChat::ChatPrintf( int iPlayerIndex, int iFilter, const char *fmt, ... )
{
	va_list marker;
	char msg[4096];

	va_start(marker, fmt);
	Q_vsnprintf(msg, sizeof( msg), fmt, marker);
	va_end(marker);

	// Strip any trailing '\n'
	if ( strlen( msg ) > 0 && msg[ strlen( msg )-1 ] == '\n' )
	{
		msg[ strlen( msg ) - 1 ] = 0;
	}

	// Strip leading \n characters ( or notify/color signifiers ) for empty string check
	char *pmsg = msg;
	while ( *pmsg && ( *pmsg == '\n' || ( *pmsg > 0 && *pmsg < COLOR_MAX ) ) )
	{
		pmsg++;
	}

	if ( !*pmsg )
		return;

	// Now strip just newlines, since we want the color info for printing
	pmsg = msg;
	while ( *pmsg && ( *pmsg == '\n' ) )
	{
		pmsg++;
	}

	if ( !*pmsg )
		return;

	CBaseHudChatLine *line = (CBaseHudChatLine *)FindUnusedChatLine();
	if ( !line )
	{
		line = (CBaseHudChatLine *)FindUnusedChatLine();
	}

	if ( !line )
	{
		return;
	}

	if ( iFilter != CHAT_FILTER_NONE )
	{
		if ( !(iFilter & GetFilterFlags() ) )
			return;
	}

	if ( *pmsg < 32 )
	{
		hudlcd->AddChatLine( pmsg + 1 );
	}
	else
	{
		hudlcd->AddChatLine( pmsg );
	}

	line->SetText( "" );

	int iNameStart = 0;
	int iNameLength = 0;

	player_info_t sPlayerInfo;
	if ( iPlayerIndex == 0 )
	{
		Q_memset( &sPlayerInfo, 0, sizeof(player_info_t) );
		Q_strncpy( sPlayerInfo.name, "Console", sizeof(sPlayerInfo.name)  );	
	}
	else
	{
		engine->GetPlayerInfo( iPlayerIndex, &sPlayerInfo );
	}	

	int bufSize = (strlen( pmsg ) + 1 ) * sizeof(wchar_t);
	wchar_t *wbuf = static_cast<wchar_t *>( _alloca( bufSize ) );
	if ( wbuf )
	{
		Color clrNameColor = GetClientColor( iPlayerIndex );

		line->SetExpireTime();

		g_pVGuiLocalize->ConvertANSIToUnicode( pmsg, wbuf, bufSize);

	
		const char *pName = sPlayerInfo.name;

		wchar_t finalbuffer[MAX_PATH];
		_snwprintf( finalbuffer, sizeof( finalbuffer ) / sizeof( wchar_t ), L"%s", wbuf );

		if ( pName )
		{
			if ( finalbuffer[0] == COLOR_USEOLDCOLORS )
			{
				int iCopySize = 0;
				wchar_t finalstring[MAX_PATH];

				const char *pName = g_pDOTAPlayerResource->GetPlayerSelectedHero( iPlayerIndex );

				if ( pName && Q_strlen( pName ) > 0 )
				{
					// find the player's name in the unicode string, in case there is no color markup
					wchar_t wideName[MAX_PLAYER_NAME_LENGTH*2];
					wchar_t heroName[MAX_PLAYER_NAME_LENGTH*2];
					wchar_t extendedName[MAX_PLAYER_NAME_LENGTH*2];
					
				
					wcsncpy( heroName, g_pVGuiLocalize->Find( pName ), sizeof( heroName ) / sizeof( wchar_t ) );

					const wchar_t *separator = wcsstr( finalbuffer, L" : " );

					iCopySize = separator - finalbuffer;

					wcsncpy( wideName, finalbuffer, iCopySize );
					wideName[iCopySize] = 0;

					_snwprintf( extendedName, sizeof( extendedName ) / sizeof( wchar_t ), L"%s (%s)", wideName, heroName );

					const wchar_t *pBuffer = finalbuffer;
					pBuffer += iCopySize;
					_snwprintf( finalstring, sizeof( finalstring ) / sizeof( wchar_t ), L"%s%s", extendedName, pBuffer );

					separator = wcsstr( finalstring, L" : " );

					iCopySize = separator - finalstring;
				}
				else
				{
					const wchar_t *separator = wcsstr( finalbuffer, L" : " );
					wcsncpy( finalstring, finalbuffer, sizeof( finalstring ) / sizeof( wchar_t )  );

					iCopySize = separator - finalbuffer;
				}

				iNameStart = 0;
				iNameLength = iCopySize;

				wcsncpy( finalbuffer, finalstring, MAX_PATH );
			}
		}

		line->SetVisible( false );
		line->SetNameStart( iNameStart );
		line->SetNameLength( iNameLength );
		line->SetNameColor( clrNameColor );

		line->InsertAndColorizeText( finalbuffer, iPlayerIndex );
	}
}