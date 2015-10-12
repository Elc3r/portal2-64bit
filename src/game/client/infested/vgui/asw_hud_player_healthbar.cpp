#include "cbase.h"
#include "asw_hud_player_healthbar.h"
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

extern ConVar asw_health_recharge_delay;

DECLARE_HUDELEMENT( CASWPlayerHealthBar );

CASWPlayerHealthBar::CASWPlayerHealthBar( const char *pElementName ) : CASW_HudElement( pElementName ), vgui::Panel( GetClientMode()->GetViewport(), "ASWPlayerHealthBar" )
{
	SetScheme( vgui::scheme()->LoadSchemeFromFile( "resource/swarm/SwarmScheme.res", "SwarmScheme" ) );

	/*
	m_pCurHealthLabel = new vgui::Label( this, "CurHealthLabel", "" );
	m_pCurHealthLabel->SetMouseInputEnabled( false );
	m_pMaxHealthLabel = new vgui::Label( this, "MaxHealthLabel", "" );
	m_pMaxHealthLabel->SetMouseInputEnabled( false );
	*/

	m_flCurHealthPercent = 1.0f;
	m_flPrevHealthPercent = 1.0f;
	m_flLastHealthChangeTime = 0.0f;
	m_bFading = false;

	m_pChargeSound = NULL;
}

void CASWPlayerHealthBar::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	/*
	m_pCurHealthLabel->SetFgColor(Color(255,255,255,255));
	m_pCurHealthLabel->SetFont( pScheme->GetFont("ASW_HealthHudFont_Current", IsProportional()) );
	m_pCurHealthLabel->SetContentAlignment( vgui::Label::a_east );

	m_pMaxHealthLabel->SetFgColor(Color(190,190,190,255));
	m_pMaxHealthLabel->SetFont( pScheme->GetFont("ASW_HealthHudFont_Max", IsProportional()) );
	m_pMaxHealthLabel->SetContentAlignment( vgui::Label::a_southwest );
	*/

	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType(0);
	SetBgColor( Color(32,16,16,240) );
}

void CASWPlayerHealthBar::PerformLayout()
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

	/*
	m_pCurHealthLabel->SetBounds( YRES(4), 0, YRES(50), YRES(18) );
	//m_pCurHealthLabel->SizeToContents();
	m_pCurHealthLabel->InvalidateLayout(true);
	m_pMaxHealthLabel->SetBounds( m_pCurHealthLabel->GetWide() + YRES(4), YRES(1), YRES(60), YRES(18) );
	//m_pMaxHealthLabel->SizeToContents();
	m_pMaxHealthLabel->InvalidateLayout(true);
	*/

	SetBounds( ScreenWidth()/2 + iHeight/2, ScreenHeight()-iHeight-YRES(12), iWidth, iHeight );
}

void CASWPlayerHealthBar::Paint()
{
	float flTimeToFade = 2.0f;

	//if (m_hMarineResource->GetHealthPercent() <= 0)
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;	

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if (!pMarine)
		return;

	/*
	m_pCurHealthLabel->SetText( VarArgs( "%d", pMarine->GetHealth() ) );
	m_pCurHealthLabel->SizeToContents();
	m_pCurHealthLabel->InvalidateLayout(true);
	m_pMaxHealthLabel->SetText( VarArgs( "/%d", pMarine->GetMaxHealth() ) );
	//m_pCurHealthLabel->SetBounds( YRES(4), 0, YRES(50), YRES(18) );
	m_pMaxHealthLabel->SetPos( m_pCurHealthLabel->GetWide() + YRES(4), YRES(1) );
	*/

	C_ASW_Marine_Resource* pMR = pMarine->GetMarineResource();
	if ( pMR )
	{
		float flHealthPercent = pMR->GetHealthPercent();
		float flMainProgress = 0.0f;
		float flDelayProgress = 0.0f;

		float flCharging = MIN( (gpGlobals->curtime - pMarine->GetHealthRechargeStart()) / asw_health_recharge_delay.GetFloat(), 1 );

		float flAlphaDelay = 225.0f;

		Color colorMain =	Color( 160, 0, 0, 255 );
		Color colorBG =		Color( 64, 32, 32, 210 );
		Color colorCharge =	Color( 200, 200, 215, 20 );
		Color colorDelay =	Color( 255, 255, 255, 255 );

		// INFESTED
		if ( pMR->IsInfested() )
		{
			flDelayProgress = pMR->GetInfestedPercent();
			flMainProgress = flHealthPercent;

			colorDelay = Color( 64, 180, 0, 120 );
			colorMain = Color( 0, 200, 0, 255 );

			colorBG = Color(0,32,0,210);
		}

		// the Delay bar is fading or animating
		if ( (m_flLastHealthChangeTime + flTimeToFade) >= gpGlobals->curtime && m_bFading )
		{
			if ( m_flCurHealthPercent < m_flPrevHealthPercent )
			{	
				float flAlpha = 225.0f;
				flAlpha *= clamp( ((m_flLastHealthChangeTime+flTimeToFade) - gpGlobals->curtime)/flTimeToFade, 0.0f, 225.0f );
				flAlphaDelay = flAlpha;
				flMainProgress = flHealthPercent;
				flDelayProgress = m_flPrevHealthPercent;
			}
			else
			{
				float flCurProg = m_flPrevHealthPercent;
				flCurProg = Approach( m_flCurHealthPercent, flCurProg, (gpGlobals->curtime - m_flLastHealthChangeTime) * (m_flCurHealthPercent - m_flPrevHealthPercent) / 20.0f );
				flMainProgress = flCurProg;
				m_flPrevHealthPercent = flCurProg;
				flDelayProgress = m_flCurHealthPercent;

				flAlphaDelay *= clamp( ((m_flLastHealthChangeTime+flTimeToFade) - gpGlobals->curtime)/flTimeToFade, 0.0f, 225.0f );

				if ( !m_pChargeSound )
				{
					CLocalPlayerFilter filter;
					m_pChargeSound = CSoundEnvelopeController::GetController().SoundCreate( filter, 0, "ASWHud.HealthRecharge" );
					CSoundEnvelopeController::GetController().Play( m_pChargeSound, 1.0, 100 );
					CSoundEnvelopeController::GetController().SoundChangePitch( m_pChargeSound, 100, 0.2f );
				}

				if ( m_pChargeSound )
				{
					CSoundEnvelopeController::GetController().SoundChangePitch( m_pChargeSound, 100 + ((flCurProg*1.1)*100), 0.5f );
				}

				if ( flCurProg >= flDelayProgress - 0.01f )
					m_bFading = false;
			}					
		}
		else
		{
			m_bFading = false;
			m_flPrevHealthPercent = m_flCurHealthPercent;
			flAlphaDelay = 0;
			flMainProgress = flHealthPercent;

			if ( m_pChargeSound )
			{
				if ( flMainProgress >= 1.0f )
				{
					CLocalPlayerFilter filter;
					C_BaseEntity::EmitSound( filter, -1, "ASWHud.HealthRechargeEnd" );
				}

				CSoundEnvelopeController::GetController().SoundDestroy( m_pChargeSound );
				m_pChargeSound = NULL;
			}
		}

		if ( flHealthPercent < m_flCurHealthPercent )
		{	
			m_flPrevHealthPercent = m_flCurHealthPercent;
			m_flCurHealthPercent = flHealthPercent;
			m_flLastHealthChangeTime = gpGlobals->curtime;

			flDelayProgress = m_flPrevHealthPercent;
			flMainProgress = m_flCurHealthPercent;

			m_bFading = true;
		}
		else if ( flHealthPercent > m_flCurHealthPercent )
		{
			m_flPrevHealthPercent = m_flCurHealthPercent;
			m_flCurHealthPercent = flHealthPercent;
			m_flLastHealthChangeTime = gpGlobals->curtime;

			flDelayProgress = m_flCurHealthPercent;
			flMainProgress = m_flPrevHealthPercent;		

			m_bFading = true;
		}

		if ( m_bFading && m_flCurHealthPercent > m_flPrevHealthPercent )
			colorDelay = Color( 255, 240, 240, flAlphaDelay );
		else if( m_bFading && m_flCurHealthPercent < m_flPrevHealthPercent )
			colorDelay = Color( 255, 160, 32, flAlphaDelay );

		if ( flHealthPercent > 0.7 )
		{
			colorMain = Color( 175, 64, 64, 245 );
			//SetBgColor( Color(32,16,16,240) );
		}
		else if ( flHealthPercent > 0.33 )
		{
			colorMain = Color( 230, 64, 64, 245 );
			//SetBgColor( Color(32,16,16,240) );

			/*
			if ((int(gpGlobals->curtime*8) % 2) == 0)
				colorBG = Color( 84, 0, 0, 220);
			else
				colorBG = Color( 32, 0, 0, 220);
				*/
		}
		else
		{
			colorMain = Color( 230, 90, 90, 245 );

			/*
			Color colorBorder = Color(32,16,16,240);
			// if marine is injured pulse the border red	
			float diffr = ( 160.0f - colorBorder.r() ) * pMarine->m_fRedNamePulse;
			float diffg = (   0.0f - colorBorder.g() ) * pMarine->m_fRedNamePulse;
			float diffb = (   0.0f - colorBorder.b() ) * pMarine->m_fRedNamePulse;
			colorBorder[0] += diffr;
			colorBorder[1] += diffg;
			colorBorder[2] += diffb;

			SetBgColor( colorBorder );
			*/

			if ((int(gpGlobals->curtime*10) % 2) == 0)
				colorBG = Color( 140, 0, 0, 235);
			else
				colorBG = Color( 44, 0, 0, 235);
		}

		if ( m_nHealthbarFG == -1 || m_nHealthbarBG == -1 || m_nHealthbarMG == -1 )
			return;

		int w = GetWide();
		int t = GetTall();
		int iGap = YRES(1);
		int iGap2 = YRES(1);

		// draw the BG first
		vgui::surface()->DrawSetColor(colorBG);
		vgui::surface()->DrawSetTexture(m_nHealthbarBG);
		vgui::Vertex_t bgpoints[4] = 
		{ 
			vgui::Vertex_t( Vector2D(iGap,		iGap),									Vector2D(0, 0) ), 
			vgui::Vertex_t( Vector2D(w-iGap,	iGap),									Vector2D(1, 0) ),
			vgui::Vertex_t( Vector2D(w-iGap,	t*(1.0f-flMainProgress)+iGap),			Vector2D(1, 1.0f-flMainProgress) ), 
			vgui::Vertex_t( Vector2D(iGap,		t*(1.0f-flMainProgress)+iGap),			Vector2D(0, 1.0f-flMainProgress) )
		}; 
		vgui::surface()->DrawTexturedPolygon( 4, bgpoints );

		// then the charging bar
		vgui::surface()->DrawSetColor(colorCharge);
		vgui::surface()->DrawSetTexture(m_nHealthbarCB);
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
		vgui::surface()->DrawSetTexture(m_nHealthbarMG);
		vgui::Vertex_t delaypoints[4] = 
		{ 
			vgui::Vertex_t( Vector2D(iGap2,		t*(1.0f-flDelayProgress)),		Vector2D(0, 1.0f-flDelayProgress) ), 
			vgui::Vertex_t( Vector2D(w-iGap2,	t*(1.0f-flDelayProgress)),		Vector2D(1, 1.0f-flDelayProgress) ), 
			vgui::Vertex_t( Vector2D(w-iGap2,	t*(1.0f-flMainProgress)),			Vector2D(1, 1.0f-flMainProgress) ), 
			vgui::Vertex_t( Vector2D(iGap2,		t*(1.0f-flMainProgress)),		Vector2D(0, 1.0f-flMainProgress) )
		}; 
		vgui::surface()->DrawTexturedPolygon( 4, delaypoints );

		// then the healthbar
		vgui::surface()->DrawSetColor(colorMain);
		vgui::surface()->DrawSetTexture(m_nHealthbarFG);
		vgui::Vertex_t fullpoints[4] = 
		{ 
			vgui::Vertex_t( Vector2D(iGap2,		t*(1.0f-flMainProgress)+iGap2),			Vector2D(0, 1.0f-flMainProgress) ), 
			vgui::Vertex_t( Vector2D(w-iGap2,	t*(1.0f-flMainProgress)+iGap2),			Vector2D(1, 1.0f-flMainProgress) ), 
			vgui::Vertex_t( Vector2D(w-iGap2,	t-iGap),								Vector2D(1, 1) ), 
			vgui::Vertex_t( Vector2D(iGap2,		t-iGap),								Vector2D(0, 1) )
		}; 
		vgui::surface()->DrawTexturedPolygon( 4, fullpoints );
	}
}

void CASWPlayerHealthBar::OnThink()
{
	BaseClass::OnThink();
}
