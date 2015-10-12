#include "cbase.h"
#include "asw_hud_xp_bar.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "asw_marine_profile.h"
#include "c_asw_marine_resource.h"
#include "c_asw_game_resource.h"
#include "vguimatsurface/imatsystemsurface.h"
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/Label.h>
#include "asw_hud_marine_portrait.h"
//#include "iasw_client_usable_entity.h"
//#include "c_asw_door.h"
#include "iclientmode.h"
#include "iinput.h"
#include "asw_input.h"
#include "view.h"
#include "vgui/IInput.h"
#include "asw_hud_floating_number.h"
#include "usermessages.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


#define ASW_XP_BAR_HEIGHT 10


extern ConVar asw_hud_alpha;
extern ConVar asw_hud_scale;
extern ConVar asw_marine_health_base;
extern ConVar asw_marine_health_growth;

ConVar asw_xp_drain_period( "asw_xp_drain_period", "10", FCVAR_CHEAT, "Number of seconds between each XP bar drain" );


static void MsgFunc_ASWPlaytestMessage( bf_read &msg )
{
	ASWHudXPBar *pXPBar = GET_HUDELEMENT( ASWHudXPBar );
	if ( !pXPBar )
		return;

	char szMessage[ 256 ];
	msg.ReadString( szMessage, sizeof( szMessage ) );

	vgui::Panel *pParent = pXPBar->GetParent();

	int px = 0;
	int py = 0;

	if( pParent )
	{
		px = pParent->GetWide() / 2;
		py = pParent->GetTall() / 2;
	}

	floating_number_params_t params;
	params.x = px;
	params.y = py;
	params.hFont = pXPBar->GetLargeFont();
	params.rgbColor = Color( 200, 200, 90, 255 );
	params.alignment = vgui::Label::a_center;

	pXPBar->ShowMessage( szMessage, params );
}


DECLARE_HUDELEMENT( ASWHudXPBar );


ASWHudXPBar::ASWHudXPBar( const char *pElementName ) : CASW_HudElement( pElementName ), vgui::Panel( GetClientMode()->GetViewport(), "ASWHudXPBar" )
{
	SetScheme( vgui::scheme()->LoadSchemeFromFile( "resource/swarm/SwarmScheme.res", "SwarmScheme" ) );

	m_pXPBarBackground = new vgui::ImagePanel( this, "XPBarBackground" );
	m_pXPBarCurrent = new vgui::ImagePanel( this, "XPBarCurrent" );
	m_pXPBar = new vgui::ImagePanel( this, "XPBar" );
	m_pXPLabel = new vgui::Label(this, "XPLabel", "");
	m_pXPAddLabel = new vgui::Label(this, "XPAddLabel", "");

	//m_hMarineResource = NULL;

	m_flPreviousXPInterp = 0.0f;
	m_flBarInterp = 0.0f;
	m_nLevelUpValue = INT_MAX;

	usermessages->HookMessage( "ASWPlaytestMessage", MsgFunc_ASWPlaytestMessage );
}

void ASWHudXPBar::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	m_fontLargeFloatingText = pScheme->GetFont( "DefaultExtraLarge" );

	m_pXPBarBackground->SetFillColor( Color( 0, 0, 0, 128 ) );
	m_pXPBarCurrent->SetFillColor( Color( 255, 255, 0, 255 ) );
	m_pXPBar->SetFillColor( Color( 200, 200, 200, 255 ) );

	m_pXPLabel->SetFgColor( Color( 200, 10, 10, 255 ) );
	m_pXPLabel->SetContentAlignment( vgui::Label::a_center );
	m_pXPLabel->SetFont( pScheme->GetFont( "ASW_XP_Numbers" ) );

	m_pXPAddLabel->SetFgColor( Color( 200, 10, 10, 255 ) );
	m_pXPAddLabel->SetContentAlignment( vgui::Label::a_center );
	m_pXPAddLabel->SetFont( pScheme->GetFont( "ASW_XP_Numbers_Add" ) );

	SetPaintBackgroundEnabled(false);
	SetPaintBackgroundType(0);
	SetBgColor(Color(0,0,0,0));
}

void ASWHudXPBar::PerformLayout()
{
	BaseClass::PerformLayout();

	SetBounds( YRES(2), ScreenHeight()-(YRES(ASW_XP_BAR_HEIGHT)*2)-YRES(2), ScreenWidth()-YRES(4), YRES(ASW_XP_BAR_HEIGHT)*2 );
}


void ASWHudXPBar::LayoutXPBars()
{
	int iHeight = YRES(ASW_XP_BAR_HEIGHT);
	// XP
	m_pXPBarBackground->SetBounds( 0, iHeight, GetWide(), iHeight );
	m_pXPBarCurrent->SetBounds( 0, iHeight+YRES(2), m_flBarInterp * GetWide(), iHeight-YRES(4) );
	m_pXPBar->SetBounds( 0, iHeight+YRES(2), m_flPreviousXPInterp * GetWide(), iHeight-YRES(4) );

	m_pXPLabel->SetSize( GetWide(), iHeight );
	m_pXPLabel->SetPos( 0, iHeight );

	m_pXPAddLabel->SetSize( GetWide(), iHeight );
	m_pXPAddLabel->SetPos( 0, 0 );
}

void ASWHudXPBar::ShowMessage( const char *pchMessage, const floating_number_params_t &params )
{
	new CFloatingNumber( pchMessage, params, GetParent() );
}


void ASWHudXPBar::OnThink()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;	

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if (!pMarine)
		return;

	CASW_Marine_Profile *pProfile = pMarine->GetMarineProfile();
	// XP bar
	if ( pProfile )
	{
		int nXP = pProfile->GetXP() - pProfile->GetPrevXPLevel();
		int nNextXPLevel = pProfile->GetNextXPLevel() - pProfile->GetPrevXPLevel();

		m_flBarInterp = static_cast<float>( nXP ) / static_cast<float>( nNextXPLevel );

		if ( nXP < nNextXPLevel && nNextXPLevel > 0 )
		{
			if ( m_flPreviousXPInterp > m_flBarInterp )
			{
				// For now let's assume this happens at level up
				m_flPreviousXPInterp = m_flBarInterp;
			}
			else if ( m_flPreviousXPInterp < m_flBarInterp )
			{
				int iCurrentSecond = gpGlobals->curtime;
				int iMod = iCurrentSecond % asw_xp_drain_period.GetInt();

				if ( iMod == 0 )
				{
					m_flPreviousXPInterp = Approach( m_flBarInterp, m_flPreviousXPInterp, ( gpGlobals->curtime - iCurrentSecond ) * ( m_flBarInterp - m_flPreviousXPInterp ) );
				}
				else if ( iMod == 1 )
				{
					m_flPreviousXPInterp = m_flBarInterp;
				}
			}

			if ( m_nLevelUpValue < nNextXPLevel )
			{
				Panel *pParent = GetParent();

				int px = 0;
				int py = 0;

				if( pParent )
				{
					px = pParent->GetWide() / 2;
					py = pParent->GetTall() / 2;
				}

				floating_number_params_t params;
				params.x = px;
				params.y = py;
				params.hFont = m_fontLargeFloatingText;
				params.rgbColor = Color( 200, 200, 90, 255 );
				params.alignment = vgui::Label::a_center;

				ShowMessage( "#asw_skill_point_earned", params );

				params.flStartDelay = 1.5f;
				ShowMessage( "+1 Skill Point", params );	// TODO: Localize

				params.flStartDelay = 3.0f;
				int iHealthChange = asw_marine_health_base.GetFloat() * asw_marine_health_growth.GetFloat();
				ShowMessage( VarArgs( "+%i Max Health", iHealthChange ), params );	// TODO: Localize
			}

			m_nLevelUpValue = nNextXPLevel;
			LayoutXPBars();
		}

		m_pXPLabel->SetText( VarArgs( "XP %d/%d", nXP, nNextXPLevel ) );		// TODO: Localize

		int iAdd = ( m_flBarInterp - m_flPreviousXPInterp ) * nNextXPLevel;
		if ( iAdd > 0 )
		{
			m_pXPAddLabel->SetText( VarArgs( "+%d", iAdd ) );
		}
		else
		{
			m_pXPAddLabel->SetText( "" );
		}
	}
}


