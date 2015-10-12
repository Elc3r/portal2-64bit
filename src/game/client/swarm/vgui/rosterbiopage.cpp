#include "cbase.h"

#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/TextImage.h"
#include "WrappedLabel.h"
#include "c_asw_game_resource.h"
#include "RosterBioPage.h"
#include "c_asw_player.h"
#include "c_asw_objective.h"
#include "vgui_controls/AnimationController.h"
#include "asw_marine_profile.h"
#include <vgui/ISurface.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

#define ASW_BIO_PADDING (7.0f * (ScreenHeight() / 768.0f))

RosterBioPage::RosterBioPage(Panel *parent, const char *name) : Panel(parent, name)
{	
	// create labels for the info
	m_pBioLabel = new vgui::WrappedLabel(this, "RosterBioLabel", " ");		
	m_pBioLabel->SetContentAlignment(vgui::Label::a_northwest);
}
	
RosterBioPage::~RosterBioPage()
{

}

// a single panel showing a marine
void RosterBioPage::PerformLayout()
{
	SetPos(0, ScreenHeight() * 0.033f);
	SetSize(ScreenWidth() * 0.55f, ScreenHeight() * 0.2f);
	m_pBioLabel->SetPos(ASW_BIO_PADDING,ASW_BIO_PADDING);
	m_pBioLabel->SetSize(ScreenWidth() * 0.55f - ASW_BIO_PADDING * 2, ScreenHeight() * 0.2f - ASW_BIO_PADDING * 2);
}

void RosterBioPage::OnThink()
{
	BaseClass::OnThink();

}

void RosterBioPage::SetMarineProfile(CASW_Marine_Profile *pProfile)
{
	// update our labels with the new profile's info
	if (m_pBioLabel)
	{		
		if (pProfile)
			m_pBioLabel->SetText(pProfile->m_Bio);
		else
			m_pBioLabel->SetText(" ");
	}	
}


void RosterBioPage::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	if (m_pBioLabel)
	{
		m_pBioLabel->SetFgColor(Color(128,128,128,255));
		//m_pBioLabel->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));
		if (ScreenHeight() <= 600)
			m_pBioLabel->SetFont( pScheme->GetFont( "VerdanaSmall", IsProportional() ) );
		else
			m_pBioLabel->SetFont( pScheme->GetFont( "DefaultSmall", IsProportional() ) );		
	}
}
