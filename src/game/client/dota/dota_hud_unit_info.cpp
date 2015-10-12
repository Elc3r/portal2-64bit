//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"
#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "ienginevgui.h"
#include "hudelement.h"
#include <vgui/ILocalize.h>
#include <vgui/ISurface.h>
#include <vgui/IVGUI.h>
#include <vgui_controls/EditablePanel.h>
#include "iclientmode.h"
#include "dota_in_main.h"
#include "in_buttons.h"
#include "c_dota_player.h"
#include "clientmode_dota.h"
#include "c_dota_npc_base.h"
#include "c_dota_npc_hero.h"
#include "dota_hud_unit_info.h"
#include "filesystem.h"
#include "coordsize.h"
#include "c_dota_player_resource.h"
#include "viewrender.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

ConVar dota_unit_use_player_color( "dota_unit_use_player_color", "0" );

CHudUnitInfo *g_pUnitInfo = NULL;

messagetemplate_t g_MessageType[MESSAGE_TYPE_LAST] =
{
	{ Color( 198, 164, 4, 255 ), 3.25, "#DOTA_PLUS", "#DOTA_GOLD" }, // MESSAGE_TYPE_GOLD
	{ Color( 0, 255, 0, 255 ), 2, "DOTA_EXCLAMATION", "" }, // MESSAGE_TYPE_DENY 
	{ Color( 255, 0, 0, 255 ), 2.5, "", "" }, // MESSAGE_TYPE_CRITICAL
	{ Color( 0, 255, 255, 255 ), 1, "#DOTA_PLUS", "#DOTA_XP" }, // MESSAGE_TYPE_XP
	{ Color( 163, 38, 228, 255 ), 1.5, "#DOTA_PLUS", "#DOTA_DAMAGE" }, // MESSAGE_TYPE_BONUS_SPELL_DAMAGE
};

void DOTA_UnitInfoAdd( C_DOTA_BaseNPC *pUnit )
{
	if ( g_pUnitInfo == NULL )
		return;

	if ( pUnit->IsPhantom() )
		return;

	g_pUnitInfo->AddUnit( pUnit );
}

void DOTA_UnitInfoRemove( C_DOTA_BaseNPC *pUnit )
{
	if ( g_pUnitInfo == NULL )
		return;

	if ( pUnit->IsPhantom() )
		return;

	g_pUnitInfo->RemoveUnit( pUnit );
}

void DOTA_UnitInfoAddKillInfo( messageinfo_t info )
{
	if ( g_pUnitInfo == NULL )
		return;

	if ( g_pUnitInfo )
	{
		g_pUnitInfo->AddKillInfo( info );
	}
}

void __MsgFunc_OverheadEvent(bf_read &msg) 
{
	int iMessageType = msg.ReadShort();
	int x = msg.ReadSBitLong( COORD_INTEGER_BITS-1 ) * 4;
	int y = msg.ReadSBitLong( COORD_INTEGER_BITS-1 ) * 4;
	int z = msg.ReadSBitLong( COORD_INTEGER_BITS-1 ) * 4;
	int iValue = msg.ReadShort();
	int iKillerUserID = msg.ReadShort();
	int iVictimUserID  = msg.ReadShort();

	messageinfo_t info;

	info.iMessageType = iMessageType;
	info.vPosition = Vector( x, y, z );
	info.iValue = iValue;
	info.flStartTime = gpGlobals->curtime;	
	info.color = g_MessageType[iMessageType].color;

	wchar_t *pPrefix = g_pVGuiLocalize->Find(g_MessageType[iMessageType].prefix);
	wchar_t *pPostfix = g_pVGuiLocalize->Find(g_MessageType[iMessageType].postfix);

	_snwprintf( info.text, sizeof( info.text ) / sizeof( wchar_t ), L"%s%d %s",pPrefix == NULL ? L"\0" : pPrefix,info.iValue, pPostfix == NULL ? L"\0" : pPostfix );

	switch ( iMessageType )
	{
		case MESSAGE_TYPE_GOLD:
		{
			if ( iKillerUserID )
			{
				DispatchParticleEffect( "lasthit_coins", info.vPosition, vec3_angle );
				C_DOTAPlayer::GetLocalDOTAPlayer()->EmitSound( "General.Coins" );

				DOTA_UnitInfoAddKillInfo( info );
			}

			if ( iVictimUserID > 0 )
			{
				IGameEvent *event = gameeventmanager->CreateEvent( "dota_player_kill" );
				if ( event )
				{
					event->SetInt( "killer_userid", iKillerUserID );
					event->SetInt( "victim_userid", iVictimUserID );
					event->SetInt( "bounty", info.iValue );

					gameeventmanager->FireEventClientSide( event );
				}	
			}

			break;
		}

		case MESSAGE_TYPE_DENY:
		{
			DOTA_UnitInfoAddKillInfo( info );


			break;
		}

		case MESSAGE_TYPE_TOWERKILL:
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "dota_tower_kill" );
			if ( event )
			{
				event->SetInt( "killer_userid", iKillerUserID );
				event->SetInt( "teamnumber", info.iValue );

				gameeventmanager->FireEventClientSide( event );
			}	

			break;
		}

		case MESSAGE_TYPE_TOWERDENY:
		{
			IGameEvent *event = gameeventmanager->CreateEvent( "dota_tower_deny" );
			if ( event )
			{
				event->SetInt( "killer_userid", iKillerUserID );

				gameeventmanager->FireEventClientSide( event );
			}	

			break;
		}

		case MESSAGE_TYPE_CRITICAL:
		{

			break;
		}

		case MESSAGE_TYPE_XP:
		{

			break;
		}

		case MESSAGE_TYPE_BONUS_SPELL_DAMAGE:
		{

			break;
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudUnitInfo::CHudUnitInfo( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudUnitInfo" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::SETUP_PANEL( this );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );

	// fill the screen
	int iWidth, iTall;
	GetHudSize(iWidth, iTall);
	SetSize( iWidth, iTall );

	usermessages->HookMessage( "OverheadEvent", __MsgFunc_OverheadEvent );

	g_pUnitInfo = this;
}

DECLARE_HUDELEMENT( CHudUnitInfo );

void CHudUnitInfo::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_hFont = pScheme->GetFont("DefaultOverHeadInfo", true);

	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetFgColor( Color( 0, 0, 0, 0 ) );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CHudUnitInfo::ShouldDraw( void )
{
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDOTAUnitInfoElement *CHudUnitInfo::GetElementInList( CBaseEntity *pEntity )
{
	for ( int i = 0; i < m_Elements.Count(); i++ )
	{
		CHudDOTAUnitInfoElement *pElement = m_Elements[i];

		if ( pElement && pElement->GetUnit() == pEntity )
			return pElement;
	}

	return NULL;
}

int CHudUnitInfo::GetYOffSet( messageinfo_t *newinfo )
{
	int iOffset = 0;

	for ( int i = m_Kills.Count()-1; i >= 0; --i )
	{
		messageinfo_t *info = &m_Kills[i];

		if ( newinfo )
		{
			if ( newinfo == info)
				break;

			int x,y,w,h;
			int newx, newy, neww, newh;

			info->pPanel->GetBounds( x, y, w, h );
			newinfo->pPanel->GetBounds( newx, newy, neww, newh );
	
			if ( QuickBoxIntersectTest( Vector( x, y, 0 ), Vector( x + w, y + h, 1 ), Vector( newx, newy, 0 ), Vector( newx + w, newy + newh, 1 ) ) )
			{
				iOffset++;
			}
		}
	}

	return iOffset;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudUnitInfo::Paint( void )
{
	// fill the screen
	int iWidth, iTall;
	GetHudSize(iWidth, iTall);
	SetSize( iWidth, iTall );

	//Draw the NPCs health.
	for ( int i = 0; i < m_NPCs.Count(); i++ )
	{
		CBaseEntity *pEntity = m_NPCs[i];

		if ( pEntity && pEntity->IsAlive() && pEntity->IsDormant() == false && pEntity->GetMaxHealth() > 0 )
		{
			C_DOTA_BaseNPC *pNPC = ToDOTABaseNPC( pEntity );

			if ( pNPC->IsPhantom() )
				continue;

			// Are we in the view frustum?
			Vector vecMin, vecMax;
			pNPC->CollisionProp()->WorldSpaceAABB( &vecMin, &vecMax );
			bool bInFrustum = !FrustumCache()->m_Frustums[0].CullBox( vecMin, vecMax );

			CHudDOTAUnitInfoElement *pElement = GetElementInList( pNPC );

			if ( bInFrustum == true && pNPC->IsAlive() && pNPC->ShouldDraw() )
			{
				if ( pElement == NULL )
				{
					pElement = new CHudDOTAUnitInfoElement( this, "CHudDOTAUnitInfoElement" );

					if ( pElement )
					{
						pElement->SetUnit( pNPC, pNPC->IsHero() );
						pElement->InvalidateLayout( true, true );
						m_Elements.AddToTail( pElement );
					}
				}
			}
			else
			{
				if ( pElement )
				{
					m_Elements.FindAndRemove( pElement );
					delete pElement;
				}
			}

			if ( dota_unit_use_player_color.GetBool() )
			{
				Color color = g_pDOTAPlayerResource->GetPlayerColor( pNPC->GetOwnerEntity() );
				pNPC->SetRenderColor( color.r(), color.g(), color.b() );
			}
			else
			{
				pNPC->SetRenderColor( 255, 255, 255 );
			}
			
		}
		else
		{
			CHudDOTAUnitInfoElement *pElement = GetElementInList( ToDOTABaseNPC( pEntity ) );

			if ( pElement )
			{
				m_Elements.FindAndRemove( pElement );
				delete pElement;
			}
		}

	}

	//Now draw any kill info (bounty, denies, etc)
	for ( int i = m_Kills.Count()-1; i >= 0; --i )
	{
		messageinfo_t *info = &m_Kills[i];

		if ( info )
		{
			int x, y;
			int iMessageType=info->iMessageType;

			GetVectorInScreenSpace( info->vPosition, x, y );
			Color color = info->color;

			surface()->DrawSetTextFont( m_hFont );

			int iWidth = UTIL_ComputeStringWidth( m_hFont, info->text );
			y = y - (surface()->GetFontTall( m_hFont ) * 4);

			float flPercentage = RemapValClamped( gpGlobals->curtime - info->flStartTime, 0, g_MessageType[iMessageType].flDisplayTime, 1.0, 0.0 );
			float flNewY = Lerp( 1.0 - flPercentage, y, y - 25 );


			surface()->DrawSetTextColor( 0, 0, 0, 255 * flPercentage );
			surface()->DrawSetTextPos( x - ( iWidth/2 ) + 1, flNewY + 1 );
			surface()->DrawPrintText( info->text, wcslen( info->text) );

			surface()->DrawSetTextColor( color.r(), color.g(), color.b(), color.a() * flPercentage );
			surface()->DrawSetTextPos( x - ( iWidth/2 ), flNewY );
			surface()->DrawPrintText( info->text, wcslen( info->text) );

			if ( flPercentage <= 0.0f )
			{
				m_Kills.FastRemove(i);
			}
		}
	}

	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetFgColor( Color( 0, 0, 0, 0 ) );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDOTAUnitInfoElement::CHudDOTAUnitInfoElement( Panel *parent, const char *panelName ) : BaseClass( g_pUnitInfo, "HudDOTAUnitInfoElement" )
{
	SetParent( g_pUnitInfo );

	vgui::SETUP_PANEL( this );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );

	SetMouseInputEnabled( false );
	SetKeyBoardInputEnabled( false );

	m_pHealthBar = new CDOTAFilledImage( this, "UnitHealthBar" );
	m_pManaBar = new CDOTAFilledImage( this, "UnitManaBar" );
	m_pBackgroundImage = new CDOTAFilledImage( this, "UnitHealthBarBackground" );
	m_pBackgroundEmptyImage = new CDOTAFilledImage( this, "UnitHealthBarEmptyBackground" );
	m_pHeroLabel = new vgui::Label( this, "HeroName", "HeroName" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAUnitInfoElement::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	if ( m_bHero )
	{
		LoadControlSettings( "resource/UI/UnitHealthBar_Hero.res" );
	}
	else
	{
		LoadControlSettings( "resource/UI/UnitHealthBar_Regular.res" );
	}
	
	PrepareSettings();
}

void CHudDOTAUnitInfoElement::SetUnit( CBaseEntity *pUnit, bool bHero )
{
	m_hUnit = pUnit;
	m_bHero = bHero;

	PrepareSettings();
}

void CHudDOTAUnitInfoElement::PrepareSettings( void )
{
	if ( m_hUnit == NULL )
		return;

	if ( m_pHealthBar )
	{
		m_pHealthBar->SetTeam( m_hUnit->GetTeamNumber() );
	}

	if ( m_pManaBar )
	{
		m_pManaBar->SetTeam( m_hUnit->GetTeamNumber() );
	}

	if ( m_pBackgroundEmptyImage )
	{
		m_pBackgroundEmptyImage->SetTeam( m_hUnit->GetTeamNumber() );
	}

	if ( m_pBackgroundImage )
	{
		m_pBackgroundImage->SetTeam( m_hUnit->GetTeamNumber() );

		if ( m_bHero && m_hUnit->GetOwnerEntity() )
		{
			m_pBackgroundImage->SetColor( g_pDOTAPlayerResource->GetPlayerColor( UTIL_PlayerByIndex( m_hUnit->GetOwnerEntity()->entindex() ) ) );
		}
	}

	if ( m_pHeroLabel )
	{
		if ( m_bHero && m_hUnit->GetOwnerEntity() ) 
		{
			m_pHeroLabel->SetFgColor( g_pDOTAPlayerResource->GetPlayerColor( UTIL_PlayerByIndex( m_hUnit->GetOwnerEntity()->entindex() ) ) );
			m_pHeroLabel->SetText( g_pVGuiLocalize->Find( g_pDOTAPlayerResource->GetPlayerSelectedHero( m_hUnit->GetOwnerEntity()->entindex() ) ) );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDOTAUnitInfoElement::~CHudDOTAUnitInfoElement()
{
}

ConVar dota_unit_draw_health_bar( "dota_unit_draw_health_bar", "1" );

bool CHudDOTAUnitInfoElement::IsVisible()
{
	return dota_unit_draw_health_bar.GetBool();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAUnitInfoElement::Paint( void )
{
	BaseClass::Paint();

	if ( m_hUnit == NULL )
		return;

	C_DOTA_BaseNPC *pUnit = ToDOTABaseNPC( m_hUnit );

	if ( pUnit == NULL )
		return;

	if ( pUnit->ShouldDraw() == false )
		return;


	int x, y;

	float flOffset = 0.6;

	if ( m_bHero )
	{
		flOffset = 0.7;
	}

	Vector vOffset = Vector( 0, 0, pUnit->GetClickMaxs().z * flOffset );

	if ( GetVectorInScreenSpace( m_hUnit->WorldSpaceCenter(), x, y, &vOffset ) )
	{
		int iWide, iTall;
		GetSize( iWide, iTall );

		x = MAX( x - ( iWide / 2), -(iWide - 1) );
		y = MAX( y - iTall, -(iTall - 1) );
		
		x = MIN( x, ScreenWidth() - 1 );
		y = MIN( y, ScreenHeight() - 1 );

		SetPos( x, y );
	}
	else
	{
		SetPos( 0, 0 );
	}

	if ( m_pHealthBar )
	{
		float flPercent = m_hUnit->HealthFraction();

		m_pHealthBar->SetFraction( flPercent );
	}

	if ( m_pManaBar )
	{
		C_DOTA_BaseNPC *pNPC = ToDOTABaseNPC( m_hUnit );

		if ( pNPC )
		{
			float flPercent = pNPC->ManaFraction();
			m_pManaBar->SetFraction( flPercent );
		}
	}
}

CHudDOTAOverHeadPanel::CHudDOTAOverHeadPanel( Panel *parent, const char *panelName) : BaseClass( parent, panelName )
{
	SetParent( parent );

	vgui::SETUP_PANEL( this );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );
	SetMouseInputEnabled( false );
	SetKeyBoardInputEnabled( false );
}

void CHudDOTAOverHeadPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/HUD_UnitInfo.res" );
}