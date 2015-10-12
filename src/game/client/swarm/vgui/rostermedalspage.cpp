#include "cbase.h"

#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/TextImage.h"
#include "WrappedLabel.h"
#include "c_asw_game_resource.h"
#include "RosterMedalsPage.h"
#include "c_asw_player.h"
#include "c_asw_objective.h"
#include "vgui_controls/AnimationController.h"
#include <vgui/ISurface.h>
#include "MedalArea.h"
#include "asw_marine_profile.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


RosterMedalsPage::RosterMedalsPage(Panel *parent, const char *name) : Panel(parent, name)
{
	m_pMedalArea = new MedalAreaCampaign(this, "MedalArea", 16);	// hm, need 4 rows to show all ~61 medals (can minus the player only/hero medal ones though)
}
	
RosterMedalsPage::~RosterMedalsPage()
{

}

void RosterMedalsPage::PerformLayout()
{
	BaseClass::PerformLayout();
	if (m_pMedalArea)
		m_pMedalArea->SetPos(ScreenWidth() * 0.01f,ScreenWidth() * 0.01f);
}

void RosterMedalsPage::OnThink()
{
	BaseClass::OnThink();

}

void RosterMedalsPage::SetMarineProfile(CASW_Marine_Profile *pProfile)
{
	// update our labels with the new profile's info	
	if (pProfile && m_pMedalArea)
	{
		m_pMedalArea->SetProfileIndex(pProfile->m_ProfileIndex);
	}
}


void RosterMedalsPage::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);	
}
