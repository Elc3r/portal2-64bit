#include "cbase.h"
#include "asw_hud_player_powerbar.h"
#include "asw_shareddefs.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/ProgressBar.h>
#include "iclientmode.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "c_asw_marine_resource.h"
#include "asw_persistent_marines.h"
#include "asw_marine_profile.h"
#include "soundenvelope.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

DECLARE_HUDELEMENT( CASWPlayerPowerBar );

CASWPlayerPowerBar::CASWPlayerPowerBar( const char *pElementName ) : CASW_HudElement( pElementName ), vgui::Panel( GetClientMode()->GetViewport(), "ASWPlayerPowerBar" )
{
	SetScheme( vgui::scheme()->LoadSchemeFromFile( "resource/swarm/SwarmScheme.res", "SwarmScheme" ) );

	m_flCurPowerPercent = 1.0f;
	m_flPrevPowerPercent = 1.0f;
	m_flLastPowerChangeTime = 0.0f;
	m_bFading = false;
}

void CASWPlayerPowerBar::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType(0);
	SetBgColor( Color(32,16,16,240) );
}

void CASWPlayerPowerBar::PerformLayout()
{
	BaseClass::PerformLayout();
	int iMapH, iMapW;

	int iWidth = YRES(ASW_HEALTHBAR_WIDTH);
	int iHeight = 175;

	CASWHudMinimap* pMap = GET_HUDELEMENT( CASWHudObjective )->GetMinimap();
	if ( pMap )
	{
		pMap->GetSize( iMapW, iMapH );
		iHeight = iMapH;
	}

	SetBounds( ScreenWidth()/2 - iHeight/2 - iWidth, ScreenHeight()-iHeight-iWidth, iWidth, iHeight );
}

void CASWPlayerPowerBar::Paint()
{
	float flTimeToFade = 2.0f;

	//if (m_hMarineResource->GetPowerPercent() <= 0)
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;	

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if (!pMarine)
		return;

	C_ASW_Marine_Resource* pMR = pMarine->GetMarineResource();
	if ( pMR )
	{
		float flMaxPower = float(pMarine->m_iMaxSuitPower);
		float flPower = float(pMarine->GetSuitPower());

		float flCharging = MIN( (gpGlobals->curtime - pMarine->GetSuitPowerRechargeStart()) / ASW_SUITPOWER_RECHARGE_DELAY, 1 );

		// get the progress of the bar for drawing (adjust by a small amount
		// to handle rounding error, e.g. values like 0.6999999)
		//const float flProgressEpsilon = 0.001f;

		float flPowerPercent = flPower / flMaxPower;// + flProgressEpsilon;
		float flMainProgress = 0.0f;
		float flDelayProgress = 0.0f;

		float flAlphaDelay = 225.0f;

		Color colorMain =	Color( 255, 255, 255, 225 );
		Color colorBG =		Color( 64, 64, 64, 210 );
		Color colorCharge =	Color( 255, 255, 255, 100 );
		Color colorDelay =	Color( 255, 255, 255, 255 );

		// the Delay bar is fading or animating
		if ( (m_flLastPowerChangeTime + flTimeToFade) >= gpGlobals->curtime && m_bFading )
		{
			if ( m_flCurPowerPercent < m_flPrevPowerPercent )
			{	
				float flAlpha = 225.0f;
				flAlpha *= clamp( ((m_flLastPowerChangeTime+flTimeToFade) - gpGlobals->curtime)/flTimeToFade, 0.0f, 225.0f );
				flAlphaDelay = flAlpha;
				flMainProgress = flPowerPercent;
				flDelayProgress = m_flPrevPowerPercent;
			}
			else
			{
				float flCurProg = m_flPrevPowerPercent;
				flCurProg = Approach( m_flCurPowerPercent, flCurProg, (gpGlobals->curtime - m_flLastPowerChangeTime) * (m_flCurPowerPercent - m_flPrevPowerPercent) / 10.0f );
				flMainProgress = flCurProg;
				m_flPrevPowerPercent = flCurProg;
				flDelayProgress = m_flCurPowerPercent;

				flAlphaDelay *= clamp( ((m_flLastPowerChangeTime+flTimeToFade) - gpGlobals->curtime)/flTimeToFade, 0.0f, 225.0f );

				if ( !m_pChargeSound )
				{
					CLocalPlayerFilter filter;
					m_pChargeSound = CSoundEnvelopeController::GetController().SoundCreate( filter, 0, "ASWHud.PowerRecharge" );
					CSoundEnvelopeController::GetController().Play( m_pChargeSound, 0.5, 100 );
					//CSoundEnvelopeController::GetController().SoundChangePitch( m_pChargeSound, 80, 0.1f );
				}

				if ( m_pChargeSound )
				{
					CSoundEnvelopeController::GetController().SoundChangePitch( m_pChargeSound, 100 + ((flCurProg*1.1)*100), 1.0f );
					//Msg( "flCurProg = %f, flDelayProgress = %f\n", flCurProg, flDelayProgress );
				}

				if ( flCurProg >= flDelayProgress - 0.01f )
					m_bFading = false;
			}					
		}
		else
		{
			m_bFading = false;
			m_flPrevPowerPercent = m_flCurPowerPercent;
			flAlphaDelay = 0;
			flMainProgress = flPowerPercent;

			if ( m_pChargeSound )
			{
				if ( flMainProgress >= 1.0f )
				{
					CLocalPlayerFilter filter;
					C_BaseEntity::EmitSound( filter, -1, "ASWHud.PowerRechargeEnd" );
				}

				CSoundEnvelopeController::GetController().SoundDestroy( m_pChargeSound );
				m_pChargeSound = NULL;
			}
		}

		if ( flPowerPercent < m_flCurPowerPercent )
		{	
			m_flPrevPowerPercent = m_flCurPowerPercent;
			m_flCurPowerPercent = flPowerPercent;
			m_flLastPowerChangeTime = gpGlobals->curtime;

			flDelayProgress = m_flPrevPowerPercent;
			flMainProgress = m_flCurPowerPercent;

			m_bFading = true;
		}
		else if ( flPowerPercent > m_flCurPowerPercent )
		{
			m_flPrevPowerPercent = m_flCurPowerPercent;
			m_flCurPowerPercent = flPowerPercent;
			m_flLastPowerChangeTime = gpGlobals->curtime;

			flDelayProgress = m_flCurPowerPercent;
			flMainProgress = m_flPrevPowerPercent;		

			m_bFading = true;
		}

		if ( m_bFading && m_flCurPowerPercent > m_flPrevPowerPercent )
			colorDelay = Color( 255, 205, 60, flAlphaDelay );
		else if( m_bFading && m_flCurPowerPercent < m_flPrevPowerPercent )
			colorDelay = Color( 245, 240, 32, flAlphaDelay );

		if ( flPowerPercent < 0.2 )
		{
			if ((int(gpGlobals->curtime*10) % 2) == 0)
				colorBG = Color( 100, 16, 0, 210);
			else
				colorBG = Color( 64, 32, 0, 210);
		}

		if ( m_nPowerBarFG == -1 || m_nPowerBarBG == -1 || m_nPowerBarGG == -1 || m_nPowerBarMG == -1 )
			return;

		int w = GetWide();
		int t = GetTall();
		int iGap = YRES(1);

		// draw the BG first
		vgui::surface()->DrawSetColor(colorBG);
		vgui::surface()->DrawSetTexture(m_nPowerBarBG);
		vgui::Vertex_t bgpoints[4] = 
		{ 
			vgui::Vertex_t( Vector2D(iGap,		iGap),						Vector2D(0, 0) ), 
			vgui::Vertex_t( Vector2D(w-iGap,	iGap),						Vector2D(1, 0) ),
			vgui::Vertex_t( Vector2D(w-iGap,	t-iGap),					Vector2D(1, 1) ), 
			vgui::Vertex_t( Vector2D(iGap,		t-iGap),					Vector2D(0, 1) )
		}; 
		vgui::surface()->DrawTexturedPolygon( 4, bgpoints );
		
		// then the charging bar
		vgui::surface()->DrawSetColor(colorCharge);
		vgui::surface()->DrawSetTexture(m_nPowerBarGG);
		vgui::Vertex_t chargepoints[4] = 
		{ 
			vgui::Vertex_t( Vector2D(iGap,		t*(1.0f-flCharging)+iGap),				Vector2D(0, 1.0f-flCharging) ), 
			vgui::Vertex_t( Vector2D(w-iGap,	t*(1.0f-flCharging)+iGap),				Vector2D(1, 1.0f-flCharging) ), 
			vgui::Vertex_t( Vector2D(w-iGap,	t-iGap),								Vector2D(1, 1) ), 
			vgui::Vertex_t( Vector2D(iGap,		t-iGap),								Vector2D(0, 1) )
		}; 
		vgui::surface()->DrawTexturedPolygon( 4, chargepoints );

		// now the delay bar
		vgui::surface()->DrawSetColor(colorDelay);
		vgui::surface()->DrawSetTexture(m_nPowerBarMG);
		vgui::Vertex_t delaypoints[4] = 
		{ 
			vgui::Vertex_t( Vector2D(iGap,		t*(1.0f-flDelayProgress)+iGap),			Vector2D(0, 1.0f-flDelayProgress) ), 
			vgui::Vertex_t( Vector2D(w-iGap,	t*(1.0f-flDelayProgress)+iGap),			Vector2D(1, 1.0f-flDelayProgress) ), 
			vgui::Vertex_t( Vector2D(w-iGap,	t*(1.0f-flMainProgress)),			Vector2D(1, 1.0f-flMainProgress) ), 
			vgui::Vertex_t( Vector2D(iGap,		t*(1.0f-flMainProgress)),			Vector2D(0, 1.0f-flMainProgress) )
		}; 
		vgui::surface()->DrawTexturedPolygon( 4, delaypoints );

		// then the PowerBar
		vgui::surface()->DrawSetColor(colorMain);
		vgui::surface()->DrawSetTexture(m_nPowerBarFG);
		vgui::Vertex_t fullpoints[4] = 
		{ 
			vgui::Vertex_t( Vector2D(iGap,		t*(1.0f-flMainProgress)+iGap),			Vector2D(0, 1.0f-flMainProgress) ), 
			vgui::Vertex_t( Vector2D(w-iGap,	t*(1.0f-flMainProgress)+iGap),			Vector2D(1, 1.0f-flMainProgress) ), 
			vgui::Vertex_t( Vector2D(w-iGap,	t-iGap),								Vector2D(1, 1) ), 
			vgui::Vertex_t( Vector2D(iGap,		t-iGap),								Vector2D(0, 1) )
		}; 
		vgui::surface()->DrawTexturedPolygon( 4, fullpoints );
	}
}

void CASWPlayerPowerBar::OnThink()
{
	BaseClass::OnThink();
}
