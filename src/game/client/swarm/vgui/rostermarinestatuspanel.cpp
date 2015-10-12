#include "cbase.h"
#include <vgui_controls/ImagePanel.h>
#include "vgui_controls/AnimationController.h"
#include <vgui_controls/ImagePanel.h>
#include "BriefingTooltip.h"
#include "RosterMarineStatusPanel.h"
#include "RosterDetailsPanel.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include "asw_marine_profile.h"
#include "c_asw_campaign_save.h"
#include "controller_focus.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

RosterMarineStatusPanel::RosterMarineStatusPanel(vgui::Panel *parent, const char *name) :
	vgui::Panel(parent, name)
{
	for (int i=0;i<ASW_MAX_STATUSES;i++)
	{
		m_pOutline[i] = new vgui::Panel(this, "Outline");
		m_pIcon[i] = new vgui::ImagePanel(this, "Icon");
		m_pIcon[i]->SetShouldScaleImage(true);
		m_pLabel[i] = new vgui::Label(this, "Label", "");
		m_pLabel[i]->SetContentAlignment(vgui::Label::a_west);
		m_pOutline[i]->SetVisible(false);
		m_Status[i] = ASW_MST_NONE;
	}
}

RosterMarineStatusPanel::~RosterMarineStatusPanel()
{
	}

void RosterMarineStatusPanel::OnThink()
{
	// update statuses and visibility based on the status of the current marine
	RosterDetailsPanel *pRosterDetails = dynamic_cast<RosterDetailsPanel*>(GetParent());
	if (!pRosterDetails)
		return;
	
	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	bool bWounded = false;
	bool bDead = false;
	bool bReserved = false;

	if (pRosterDetails->m_pCurrentProfile)
	{
		int index = pRosterDetails->m_pCurrentProfile->m_ProfileIndex;
		C_ASW_Campaign_Save *pSave = pGameResource->GetCampaignSave();
		if (pSave)			
		{	
			if (pSave->IsMarineAlive(index))
			{
				bWounded = (pSave->IsMarineWounded(index));
			}
			else
			{
				bDead = true;
			}
		}
		bReserved = pGameResource->IsRosterReserved(index);
	}

	int iSlot = 0;
	if (bWounded)
	{
		SetSlotStatus(iSlot, ASW_MST_WOUNDED);
		iSlot++;
	}
	if (bDead)
	{
		SetSlotStatus(iSlot, ASW_MST_DEAD);
		iSlot++;
	}
	if (bReserved)
	{
		SetSlotStatus(iSlot, ASW_MST_RESERVED);
		iSlot++;
	}

	for (int i=iSlot;i<ASW_MAX_STATUSES;i++)
	{
		SetSlotStatus(i, ASW_MST_NONE);
	}

	if (IsFullyVisible() &&
		g_hBriefingTooltip.Get()
		)
	{
		for (int i=0;i<ASW_MAX_STATUSES;i++)		
		{
			if (m_pOutline[i]->IsCursorOver() && g_hBriefingTooltip->GetTooltipPanel()!= m_pOutline[i])
			{
				if (m_Status[i] == ASW_MST_RESERVED)
				{
					SetTooltip(m_pOutline[i], "#asw_reserved", "#asw_reserved_tt");					
				}
				else if (m_Status[i] == ASW_MST_WOUNDED)
				{
					SetTooltip(m_pOutline[i], "#asw_wounded", "#asw_wounded_tt");
				}
				else if (m_Status[i] == ASW_MST_DEAD)
				{
					SetTooltip(m_pOutline[i], "#asw_kia", "#asw_kia_tt");
				}
			}
		}
	}
}

void RosterMarineStatusPanel::SetTooltip(vgui::Panel *pPanel, const char *main, const char *subtext)
{
	if (!pPanel)
		return;

	int tx, ty, w, h;
	tx = ty = 0;
	pPanel->LocalToScreen(tx, ty);
	pPanel->GetSize(w, h);
	tx += w * 0.5f;
	ty -= h * 0.01f;
	if (g_hBriefingTooltip.Get())
		g_hBriefingTooltip->SetTooltip(pPanel, main, subtext,
			tx, ty);
}

void RosterMarineStatusPanel::SetSlotStatus(int i, ASW_MarineStatusType status)
{
	if (i<0 || i>=ASW_MAX_STATUSES)
		return;

	if (m_Status[i] != status)
	{
		m_Status[i] = status;
		if (status == ASW_MST_NONE)
		{
			m_pOutline[i]->SetVisible(false);
			m_pLabel[i]->SetVisible(false);
			m_pIcon[i]->SetVisible(false);
		}
		else
		{
			m_pOutline[i]->SetVisible(true);
			m_pLabel[i]->SetVisible(true);
			m_pIcon[i]->SetVisible(true);
			if (status == ASW_MST_RESERVED)
			{
				m_pLabel[i]->SetText("#asw_reserved");
				m_pIcon[i]->SetImage("swarm/Briefing/marinereserved");
			}
			else if (status == ASW_MST_WOUNDED)
			{
				m_pLabel[i]->SetText("#asw_wounded");
				m_pIcon[i]->SetImage("swarm/Briefing/statdamage");
			}
			else if (status == ASW_MST_DEAD)
			{
				m_pLabel[i]->SetText("#asw_kia");
				m_pIcon[i]->SetImage("swarm/Briefing/deadmarine");
			}
		}
	}
}

void RosterMarineStatusPanel::PerformLayout()
{
	// position them at the bottom
	for (int i=0;i<ASW_MAX_STATUSES;i++)
	{		
		int outline_width = GetWide() * 0.4f;
		int icon_size = ScreenHeight() * 0.025f;
		int inner_padding = outline_width * 0.03f;
		int padding = ScreenWidth() * 0.006f;
		int outline_tall = icon_size + inner_padding * 2;
		int ypos = GetTall() - ((outline_tall + padding) * (i+1));
		m_pOutline[i]->SetBounds(padding, ypos, outline_width, outline_tall);
		m_pIcon[i]->SetBounds(padding + inner_padding, ypos + inner_padding, icon_size, icon_size);
		m_pLabel[i]->SetBounds(padding + inner_padding * 2 + icon_size, ypos + inner_padding, outline_width - (inner_padding * 3 + icon_size), icon_size);
	}
}

void RosterMarineStatusPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	vgui::HFont DefaultFont = pScheme->GetFont( "DefaultVerySmall", IsProportional() );
	for (int i=0;i<ASW_MAX_STATUSES;i++)
	{
		m_pOutline[i]->SetPaintBackgroundEnabled(true);
		m_pOutline[i]->SetPaintBackgroundType(0);
		m_pOutline[i]->SetBgColor(Color(0,0,0,128));		
		m_pLabel[i]->SetFont(DefaultFont);
		m_pLabel[i]->SetFgColor(Color(255,255,255,255));
	}
}