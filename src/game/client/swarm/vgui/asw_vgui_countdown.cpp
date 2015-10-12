#include "cbase.h"
#include "asw_vgui_countdown.h"
#include "vgui/ISurface.h"
#include "vgui_controls/TextImage.h"
#include "vgui_controls/ImagePanel.h"
#include <vgui/IInput.h>
#include "c_asw_marine.h"
#include "c_asw_marine_resource.h"
#include "asw_marine_profile.h"
#include "c_asw_player.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "c_asw_game_resource.h"
#include <vgui_controls/AnimationController.h>
#include <vgui_controls/Label.h>
#include "idebugoverlaypanel.h"
#include "engine/IVDebugOverlay.h"
#include "iasw_client_vehicle.h"
#include "iclientmode.h"
#include "asw_gamerules.h"
#include "iinput.h"
#include "hud.h"
#include "c_asw_objective_countdown.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CASW_VGUI_Countdown_Panel::CASW_VGUI_Countdown_Panel( vgui::Panel *pParent, const char *pElementName, C_ASW_Objective_Countdown *pCountdownObjective )
:	vgui::Panel( pParent, pElementName )
{	
	m_hCountdownObjective = pCountdownObjective;

	m_pCountdownGlowLabel = new vgui::Label(this, "CountdownLabel", "");
	m_pCountdownLabel = new vgui::Label(this, "CountdownLabel", "");	
	m_pCountdownGlowLabel->SetContentAlignment(vgui::Label::a_northwest);
	m_pCountdownLabel->SetContentAlignment(vgui::Label::a_northwest);

	m_iTimeLeft = 0;

	m_bCheckedInitialTime = false;
	m_bPlayed60 = m_bPlayed30 = m_bPlayed10 = false;	
}

CASW_VGUI_Countdown_Panel::~CASW_VGUI_Countdown_Panel()
{
	
}

void CASW_VGUI_Countdown_Panel::PerformLayout()
{
	int x = ScreenWidth() * 0.3f;
	int y = ScreenHeight() * 0.02f;
	int w = ScreenWidth() * 0.5f;
	int h = ScreenHeight() * 0.3f;

	SetBounds(x, y, w, h);
	m_pCountdownLabel->SetBounds(0, 0, w, h);
	m_pCountdownGlowLabel->SetBounds(0, 0, w, h);
}

void CASW_VGUI_Countdown_Panel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetPaintBackgroundType(0);
	SetPaintBackgroundEnabled(false);
	SetBgColor( Color(0,0,0,0) );
	SetAlpha(255);
	SetMouseInputEnabled(false);

	vgui::HFont font = pScheme->GetFont( "Default", IsProportional() );

	m_pCountdownLabel->SetFont(font);
	m_pCountdownLabel->SetFgColor(Color(255,0,0,255));
	m_pCountdownGlowLabel->SetFont(pScheme->GetFont( "DefaultBlur", IsProportional() ) );
	m_pCountdownGlowLabel->SetFgColor(Color(255,0,0,255));	
}

void CASW_VGUI_Countdown_Panel::OnThink()
{
	if (m_hCountdownObjective.Get() && m_hCountdownObjective.Get()->m_fCountdownFinishTime != 0)
	{		
		m_pCountdownLabel->SetVisible(true);
		m_pCountdownGlowLabel->SetVisible(true);
		int iTimeLeft = m_hCountdownObjective.Get()->m_fCountdownFinishTime - gpGlobals->curtime;
		if (!m_bCheckedInitialTime)
		{
			// check if the countdown is starting too late to play some of the speech
			if (iTimeLeft < 60)
				m_bPlayed60 = true;
			if (iTimeLeft < 30)
				m_bPlayed30 = true;
			if (iTimeLeft < 10)
				m_bPlayed10 = true;
			m_bCheckedInitialTime = true;
		}
		if (iTimeLeft != m_iTimeLeft)
		{
			m_iTimeLeft = iTimeLeft;
			if (iTimeLeft >= 0)
			{
				char buffer[8];
				Q_snprintf(buffer, sizeof(buffer), "%d", iTimeLeft);

				wchar_t wnumber[8];
				g_pVGuiLocalize->ConvertANSIToUnicode(buffer, wnumber, sizeof( wnumber ));

				wchar_t wbuffer[255];		
				g_pVGuiLocalize->ConstructString( wbuffer, sizeof(wbuffer),
					g_pVGuiLocalize->Find("#asw_nuclear_detonation"), 1,
						wnumber);

				m_pCountdownLabel->SetText(wbuffer);
				m_pCountdownGlowLabel->SetText(wbuffer);
			}
			else
			{
				m_pCountdownLabel->SetText("#asw_nuclear_detonationi");
				m_pCountdownGlowLabel->SetText("#asw_nuclear_detonationi");				
			}

			// check for playing speech
			if (iTimeLeft <= 63 && !m_bPlayed60)
			{
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWCountdown.Countdown60" );
				m_bPlayed60 = true;
			}
			if (iTimeLeft <= 33 && !m_bPlayed30)
			{
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWCountdown.Countdown30" );
				m_bPlayed30 = true;
			}
			if (iTimeLeft <= 13 && !m_bPlayed10)
			{
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWCountdown.Countdown10" );
				m_bPlayed10 = true;
			}
		}
	}
	else
	{
		m_pCountdownLabel->SetVisible(false);
		m_pCountdownGlowLabel->SetVisible(false);
	}
}

void CASW_VGUI_Countdown_Panel::Paint()
{	
	BaseClass::Paint();	
}

void CASW_VGUI_Countdown_Panel::PaintBackground()
{	
	BaseClass::PaintBackground();
}
