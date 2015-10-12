#include "cbase.h"
#include "DebriefTextPage.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/TextImage.h"
#include "ImageButton.h"
#include "asw_gamerules.h"
#include "WrappedLabel.h"
#include "c_asw_debrief_stats.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

DebriefTextPage::DebriefTextPage(vgui::Panel *parent, const char *name) : vgui::Panel(parent, name)
{	
	for (int i=0;i<ASW_NUM_DEBRIEF_PARAS;i++)
	{
		m_pPara[i] = new vgui::WrappedLabel(this, "DebriefLabel", "");
	}
	m_pTitle = new vgui::Label(this, "DebriefTitleLabel", "#asw_debrief_complete");
	m_hDebriefStats = NULL;
	m_fNextStringUpdateTime = 0;
}

void DebriefTextPage::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetBgColor(pScheme->GetColor("DarkBlueTrans", Color(0,0,0,64)));
	SetPaintBackgroundEnabled(true);
	SetPaintBackgroundType(0);

	m_pTitle->SetContentAlignment(vgui::Label::a_north);
	m_pTitle->SetFont(pScheme->GetFont("DefaultLarge"));
	m_pTitle->SetFgColor(pScheme->GetColor("White", Color(255,255,255,255)));	

	for (int i=0;i<ASW_NUM_DEBRIEF_PARAS;i++)
	{
		m_pPara[i]->SetContentAlignment(vgui::Label::a_northwest);
		m_pPara[i]->SetFont(pScheme->GetFont("Default"));
		m_pPara[i]->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));	
	}
}

void DebriefTextPage::PerformLayout()
{
	BaseClass::PerformLayout();

	int padding = ScreenWidth() * 0.05f;
	SetSize(ScreenWidth() - padding * 2, ScreenHeight() * 0.9f - padding);
	SetPos(padding, ScreenHeight() * 0.1f);

	LayoutStrings();	
}

void DebriefTextPage::OnThink()
{
	if (!m_hDebriefStats.Get())
	{
		unsigned int c = ClientEntityList().GetHighestEntityIndex();
		C_ASW_Debrief_Stats *pTemp = NULL;
		for ( unsigned int i = 0; i <= c; i++ )
		{
			C_BaseEntity *e = ClientEntityList().GetBaseEntity( i );
			if ( !e )
				continue;
			
			pTemp = dynamic_cast<C_ASW_Debrief_Stats*>(e);
			if (pTemp)
			{				
				break;
			}
		}
		if (pTemp)
		{
			m_hDebriefStats = pTemp;
			m_fNextStringUpdateTime = 0;
		}
	}
	else if (gpGlobals->curtime > m_fNextStringUpdateTime)
	{
		UpdateStrings();
		m_fNextStringUpdateTime = gpGlobals->curtime + 1.0f;
	}
}

void DebriefTextPage::UpdateStrings()
{
	if (!m_hDebriefStats.Get())
		return;

	if (Q_strlen(m_hDebriefStats->m_DebriefText1.Get()) <= 0)	// just show some default debrief text if the mapper didn't specify any
	{
		m_pPara[0]->SetText("#asw_default_debrief");
		m_pPara[1]->SetText("");
		m_pPara[2]->SetText("");
	}
	else
	{
		m_pPara[0]->SetText(m_hDebriefStats->m_DebriefText1.Get());
		m_pPara[1]->SetText(m_hDebriefStats->m_DebriefText2.Get());
		m_pPara[2]->SetText(m_hDebriefStats->m_DebriefText3.Get());
	}

	InvalidateLayout(true);
}

void DebriefTextPage::LayoutStrings()
{
	int padding = 0.02f * ScreenHeight();
	int left_edge = padding;
	int ypos = padding;
	int text_wide = GetWide() - padding * 2;

	m_pTitle->SetBounds(left_edge, ypos, text_wide, ScreenHeight());
	m_pTitle->InvalidateLayout(true);
	int w, t;
	m_pTitle->GetTextImage()->GetContentSize(w, t);
	ypos += t + ScreenHeight() * 0.03f;

	for (int i=0;i<ASW_NUM_DEBRIEF_PARAS;i++)
	{
		m_pPara[i]->SetBounds(left_edge, ypos, text_wide, ScreenHeight());
		m_pPara[i]->InvalidateLayout(true);
		m_pPara[i]->GetTextImage()->GetContentSize(w, t);

		ypos += t + ScreenHeight() * 0.02f;
	}
	SetTall(ypos);
}