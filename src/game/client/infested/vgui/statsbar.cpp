#include "cbase.h"
#include <vgui_controls/ImagePanel.h>
#include "vgui_controls/AnimationController.h"
#include <vgui_controls/ImagePanel.h>
#include "soundenvelope.h"
#include "BriefingTooltip.h"
#include "StatsBar.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_debug_tooltips;

StatsBar::StatsBar(vgui::Panel *parent, const char *name) :
	vgui::Panel(parent, name)
{
	m_pBar = new vgui::Panel(this, "StatsBarPanel");
	m_pBar->SetVisible(false);

	m_pLabel = new vgui::Label(this, "StatsBarLabel", "");
	m_pLabel->SetContentAlignment(vgui::Label::a_center);
	m_pLabel->SetVisible(false);	

	m_fTarget = 0;
	m_fCurrent = 0;
	m_fIncreaseRate = 100.0f;
	m_fBarMax = 100.0f;
	m_bDisplayInteger = true;
	m_bDisplayPercentage = false;
	m_bDisplayTime = false;
	
	m_bInit = false;
	m_fStartTime = 0;
	m_pLoopingSound = NULL;

	m_TextColor = Color(255,255,255,255);	// white
	m_BarColor = Color(66,142,192,255);	// lightblue
	m_BackgroundColor = Color(65,74,96,255);	// greyblue
}

void StatsBar::SetColors(Color text, Color bar, Color background)
{
	m_TextColor = text;
	m_BarColor = bar;
	m_BackgroundColor = background;

	m_pLabel->SetFgColor(m_TextColor);
	m_pBar->SetBgColor(m_BarColor);
	SetBgColor(m_BackgroundColor);
}

void StatsBar::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	m_pLabel->SetFgColor(m_TextColor);
	m_pLabel->SetFont(pScheme->GetFont("Default"));
	m_pBar->SetPaintBackgroundEnabled(true);
	m_pBar->SetPaintBackgroundType(0);
	m_pBar->SetBgColor(m_BarColor);

	SetPaintBackgroundEnabled(true);
	SetPaintBackgroundType(0);
	SetBgColor(m_BackgroundColor);
}

void StatsBar::PerformLayout()
{
	BaseClass::PerformLayout();
	
	int w, t;
	GetSize(w, t);

	m_pLabel->SetBounds(0, 0, w, t);
}

void StatsBar::OnThink()
{
	BaseClass::OnThink();

	if (m_fStartTime > 0 && gpGlobals->curtime > m_fStartTime && m_bInit)
	{		
		float passed = gpGlobals->curtime - m_fStartTime;
		float increase = passed * m_fIncreaseRate;
		//if (m_bDisplayInteger)
			//increase = int(increase);

		m_fCurrent = MIN(increase, m_fTarget);

		// update bar and label
		float bar_fraction = 0;
		if (m_fBarMax > 0)
			bar_fraction = m_fCurrent / m_fBarMax;
		float fScale = (ScreenWidth() / 1024.0f);
		int w, t, padding;
		GetSize(w, t);
		padding = 2 * fScale;
		m_pBar->SetVisible(true);
		m_pBar->SetBounds(padding, padding, (w - padding * 2) * bar_fraction, (t - padding * 2));

		m_pLabel->SetVisible(true);
		m_pLabel->SetBounds(0, 0, w, t);
		char buffer[64];
		if (m_bDisplayTime)
		{
			int minutes = ((int) m_fCurrent) / 60;
			int remainder = ((int) m_fCurrent) % 60;
			Q_snprintf(buffer, sizeof(buffer), "%.2d:%.2d", minutes, remainder);
		}
		else if (m_bDisplayInteger)
		{
			if (m_bDisplayPercentage)
				Q_snprintf(buffer, sizeof(buffer), "%d%%", (int) m_fCurrent);
			else
				Q_snprintf(buffer, sizeof(buffer), "%d", (int) m_fCurrent);
		}
		else
		{
			if (m_bDisplayPercentage)
				Q_snprintf(buffer, sizeof(buffer), "%f%%", m_fCurrent);
			else
				Q_snprintf(buffer, sizeof(buffer), "%f", m_fCurrent);
		}
		m_pLabel->SetText(buffer);

		bool bFinished = (m_fCurrent == m_fTarget);
		if (m_fTarget > 0 && m_fCurrent > 0)
		{
			if (m_pLoopingSound == NULL && !bFinished)
			{
				CLocalPlayerFilter filter;
				m_pLoopingSound = CSoundEnvelopeController::GetController().SoundCreate( filter, 0, "ASWInterface.AreaBracketsLoop" );
				CSoundEnvelopeController::GetController().Play( m_pLoopingSound, 1.0, 100 );
			}
			else if (m_pLoopingSound && bFinished)
			{			
				CSoundEnvelopeController::GetController().SoundDestroy( m_pLoopingSound );
				m_pLoopingSound = NULL;
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Teletype3" );
			}
		}
	}
}

void StatsBar::Init(float fCurrent, float fTarget, float fIncreaseRate, float fBarMax, bool bDisplayInteger, bool bDisplayPercentage)
{
	m_fCurrent = fCurrent;
	m_fTarget = fTarget;
	m_fIncreaseRate = fIncreaseRate;
	m_fBarMax = fBarMax;
	m_bDisplayInteger = bDisplayInteger;
	m_bDisplayPercentage = bDisplayPercentage;
	m_bInit = true;
	InvalidateLayout(false, true);
	//Msg("StatsBar::Init cur=%f target=%f rate=%f max=%f int=%d perc=%d\n", fCurrent, fTarget, fIncreaseRate, fBarMax, bDisplayInteger, bDisplayPercentage);
}