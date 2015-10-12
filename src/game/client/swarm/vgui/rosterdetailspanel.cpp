#include "cbase.h"
#include "RosterDetailsPanel.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include <vgui/vgui.h>
#include <vgui_controls/Controls.h>
#include "vgui_controls/frame.h"
#include "iclientmode.h"
#include "vgui_controls\Label.h"
#include "vgui_controls\PanelListPanel.h"
#include "vgui_controls\ImagePanel.h"
#include <vgui/ILocalize.h>
#include "RosterEntry.h"
#include "asw_marine_profile.h"
#include "RosterSkillTreePanel.h"
#include "RosterSelectMarineButton.h"
#include "RosterBioPropertySheet.h"
#include "RosterBioPage.h"
#include "RosterHistoryPage.h"
#include "RosterMedalsPage.h"
#include "c_asw_campaign_save.h"
#include <vgui_controls/ImagePanel.h>
#include "RosterMarineStatusPanel.h"
#include "asw_gamerules.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

RosterDetailsPanel::RosterDetailsPanel(vgui::Panel *parent, const char *name) : vgui::Panel(parent, name)
{	
	m_pCurrentProfile = NULL;
	m_pQueuedProfile = NULL;

	// the skills panel (to show health, accuracy, etc)
	m_pSkillsPanel = new RosterSkillTreePanel(this, "rosterskillspanel");

	// big pic of the marine
	m_MarineBigPic = new vgui::ImagePanel(this, "rosterdetailsbigpic");
	m_MarineBigPic->SetShouldScaleImage(true);
	m_MarineBigPic->SetMouseInputEnabled(false);
	
	m_bShowingWounded = false;

	m_pMarineStatus = new RosterMarineStatusPanel(this, "MarineStatus");

	// rank + name
	wchar_t *text = L"                                                  ";
	m_MarineRankLabel = new vgui::Label(this, "rosterdetailsranklabel", text);
	m_MarineRankLabel->SetContentAlignment(vgui::Label::a_west);
	m_MarineRankLabel->SetMouseInputEnabled(false);
	m_MarineNameLabel = new vgui::Label(this, "rosterdetailsranklabel", text);
	m_MarineNameLabel->SetContentAlignment(vgui::Label::a_west);
	m_MarineNameLabel->SetMouseInputEnabled(false);

	// select marine button
	m_pSelectMarineButton = new RosterSelectMarineButton( this, "RosterSelectMarineButton", "Select Marine");
	m_pSelectMarineButton->SetContentAlignment(vgui::Label::a_center);
	//m_pSelectMarineButton->SetButtonBorderEnabled(true);	

	// bio section
	m_pBioPropertySheet = new RosterBioPropertySheet(this, "RosterBioPropertySheet");
	// add buttons and pages	
	m_pRosterBioPage = new RosterBioPage(this, "RosterBioPage");
	if (ASWGameRules() && ASWGameRules()->IsCampaignGame())
	{
		m_pRosterMedalsPage = new RosterMedalsPage(this, "RosterMedalsPage");
	}
	else
		m_pRosterMedalsPage = NULL;
	//m_pRosterHistoryPage = new RosterHistoryPage(this, "RosterHistoryPage");

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/SwarmScheme.res", "SwarmScheme");
	m_pBioPropertySheet->AddPageCustomButton(m_pRosterBioPage, "BIO", scheme);
	if (m_pRosterMedalsPage)
		m_pBioPropertySheet->AddPageCustomButton(m_pRosterMedalsPage, "MEDALS", scheme);
	//m_pBioPropertySheet->AddPageCustomButton(m_pRosterHistoryPage, "MISSIONS", scheme);
	m_pBioPropertySheet->SetActivePage(m_pRosterBioPage);

	m_pBioPropertySheet->EnableTabSounds();
}

void RosterDetailsPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	m_MarineRankLabel->SetFont( pScheme->GetFont( "DefaultLarge", IsProportional() ) );
	m_MarineRankLabel->SetFgColor(pScheme->GetColor("White", Color(255,255,255,255)));
	m_MarineNameLabel->SetFont( pScheme->GetFont( "DefaultLarge", IsProportional() ) );
	m_MarineNameLabel->SetFgColor(pScheme->GetColor("White", Color(255,255,255,255)));		
}

RosterDetailsPanel::~RosterDetailsPanel()
{

}

void RosterDetailsPanel::OnThink()
{
	BaseClass::OnThink();

	if (MarineProfileList() == NULL)
		return;
	
	if (m_pCurrentProfile != m_pQueuedProfile)
	{
		m_pCurrentProfile = m_pQueuedProfile;
		// update labels, pic, etc		
		char buffer[255];
		Q_snprintf(buffer, sizeof(buffer), "swarm/PortraitsBig/Big%s", m_pCurrentProfile->m_PortraitName);
		m_MarineBigPic->SetImage(buffer);
		m_MarineRankLabel->SetText(m_pCurrentProfile->m_RankName);
		if (m_pCurrentProfile->m_bNickname)
		{
			Q_snprintf(buffer, sizeof(buffer), "%s '%s' %s", m_pCurrentProfile->m_FirstName,
								m_pCurrentProfile->m_ShortName,
								m_pCurrentProfile->m_LastName);
		}
		else
		{
			Q_snprintf(buffer, sizeof(buffer), "%s %s", m_pCurrentProfile->m_FirstName,
								m_pCurrentProfile->m_LastName);
		}
		m_MarineNameLabel->SetText(buffer);
		m_pSkillsPanel->UpdateSkills(m_pCurrentProfile);
		m_pSelectMarineButton->SetMarineProfile(m_pCurrentProfile);

		m_pRosterBioPage->SetMarineProfile(m_pCurrentProfile);
		if (m_pRosterMedalsPage)
			m_pRosterMedalsPage->SetMarineProfile(m_pCurrentProfile);
		//m_pRosterHistoryPage->SetMarineProfile(m_pCurrentProfile);
	}	

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	bool bDead = false;

	if (m_pCurrentProfile)
	{
		int index = m_pCurrentProfile->m_ProfileIndex;
		C_ASW_Campaign_Save *pSave = pGameResource->GetCampaignSave();
		if (pSave)			
		{	
			if (!pSave->IsMarineAlive(index))
				bDead = true;
		}		
	}

	if (bDead)
	{
		m_MarineBigPic->SetDrawColor(Color(100,100,100,255));
	}
	else
	{
		m_MarineBigPic->SetDrawColor(Color(255,255,255,255));
	}
}

// this is the page for showing the roster, a column on the left
void RosterDetailsPanel::PerformLayout()
{
	int width = ScreenWidth();
	int height = ScreenHeight();
	SetPos(width * 0.22, height *0.02);
	SetSize(width*0.6, height * 0.9);
	
	m_pSkillsPanel->InvalidateLayout(true);
	
	int bigpic_size = 0.375f * height;
	m_MarineBigPic->SetPos(0, height * 0.13f);
	m_MarineBigPic->SetSize(bigpic_size, bigpic_size);

	//int padding = width * 0.02f;	
	
	m_pMarineStatus->SetPos(0, height * 0.13f);
	m_pMarineStatus->SetSize(bigpic_size, bigpic_size);
	
	m_MarineNameLabel->SetSize(width*0.5, height*0.11);
	m_MarineNameLabel->SetPos(0,height*0.04);
	m_MarineRankLabel->SetPos(0,0);
	m_MarineRankLabel->SetSize(width*0.5, height*0.11);
	m_pSelectMarineButton->SetPos(0.31*width, height*0.03);	
	m_pSelectMarineButton->SetSize(0.22*width, height*0.06);


	m_pBioPropertySheet->InvalidateLayout(true);
	if (m_pRosterMedalsPage)
		m_pRosterMedalsPage->InvalidateLayout(true);
}