#include "cbase.h"
#include "RosterTabBackdrop.h"
#include "vgui_controls/Panel.h"
#include <vgui_controls/ImagePanel.h>
#include "vgui_controls/PropertySheet.h"
#include "WrappedLabel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

RosterTabBackdrop::RosterTabBackdrop(Panel *parent, const char *name, const char *text) : Panel(parent, name)
{		
	m_pBackdropImage = new vgui::ImagePanel(this, "RosterTabImage");
	m_pBackdropImage->SetShouldScaleImage(true);
	m_pBackdropImage->SetImage("swarm/Briefing/BioTab");

	m_pLabel = new vgui::Label(this, "RosterTabLabel", text);
	m_pLabel->SetContentAlignment(vgui::Label::a_west);

	SetMouseInputEnabled(false);
	m_pLabel->SetMouseInputEnabled(false);
	m_pBackdropImage->SetMouseInputEnabled(false);
}
	
RosterTabBackdrop::~RosterTabBackdrop()
{

}

void RosterTabBackdrop::OnThink()
{
	if (!GetParent())
		return;
	// resize to our parent
	SetPos(0,0);
	int w = GetParent()->GetWide();
	int t = GetParent()->GetTall();
	
	// todo: if tab is active, light up the label
	vgui::PropertySheet * pSheet = dynamic_cast<vgui::PropertySheet*>(GetParent()->GetParent());
	if (pSheet && pSheet->GetActiveTab() == GetParent())
	{
		m_pLabel->SetFgColor(Color(255,255,255,255));
		m_pBackdropImage->SetDrawColor(Color(42,80,109,164));
	}
	else
	{
		m_pLabel->SetFgColor(Color(128,128,128,255));
		m_pBackdropImage->SetDrawColor(Color(30,66,89,164));
		w--;
		t--;
	}

	SetSize(w, t);
	m_pLabel->SetBounds(ScreenWidth() * 0.01f,0, w, t);
	m_pBackdropImage->SetBounds(0,0, w, t);
}

void RosterTabBackdrop::OnScreenSizeChanged(int iOldWide, int iOldTall)
{
	if (!GetParent())
		return;
	// resize to our parent
	SetPos(0,0);
	SetSize(GetParent()->GetWide(), GetParent()->GetTall());
}

void RosterTabBackdrop::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	
	m_pLabel->SetFont( pScheme->GetFont( "DefaultSmall" ) );	
}