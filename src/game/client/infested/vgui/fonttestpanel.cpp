#include "cbase.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/TextImage.h>
#include "FontTestPanel.h"
#include "iclientmode.h"
#include "vgui/ISurface.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


FontTestPanel::FontTestPanel(vgui::Panel *parent, const char *name) :
	vgui::Panel(parent, name)
{	
	for (int i=0;i<ASW_FONT_TEST_LABELS;i++)
	{
		m_pLabel[i] = new vgui::Label(this, "FontLabel", "Alien Swarm: 12345 MEOW");
		m_pLabel[i]->SetContentAlignment(vgui::Label::a_northwest);
	}
	SetMouseInputEnabled(true);
	m_iPage = 0;
}

FontTestPanel::~FontTestPanel()
{

}

void FontTestPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetPaintBackgroundEnabled(true);
	SetPaintBackgroundType(0);
	SetBgColor(Color(0,0,0,255));

	for (int i=0;i<ASW_FONT_TEST_LABELS;i++)
	{
		m_pLabel[i]->SetFgColor(pScheme->GetColor("White", Color(255,255,255,255)));
	}
	int k=0;
	SetLabelFont(pScheme, k++, "Default", "Default not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "Default", "Default Scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "DefaultUnderline", "DefaultUnderline not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "DefaultUnderline", "DefaultUnderline scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "DefaultSmall", "DefaultSmall not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "DefaultSmall", "DefaultSmall scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "DefaultMedium", "DefaultMedium not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "DefaultMedium", "DefaultMedium scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "DefaultVerySmall", "DefaultVerySmall not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "DefaultVerySmall", "DefaultVerySmall scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "DefaultLarge", "DefaultLarge not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "DefaultLarge", "DefaultLarge scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "DefaultExtraLarge", "DefaultExtraLarge not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "DefaultExtraLarge", "DefaultExtraLarge scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "DefaultLarge", "DefaultLarge not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "DefaultLarge", "DefaultLarge scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "Sansman8", "Sansman8 not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "Sansman8", "Sansman8 scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "Sansman10", "Sansman10 not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "Sansman10", "Sansman10 scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "Sansman12", "Sansman12 not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "Sansman12", "Sansman12 scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "Sansman14", "Sansman14 not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "Sansman14", "Sansman14 scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "Sansman16", "Sansman16 not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "Sansman16", "Sansman16 scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "Sansman18", "Sansman18 not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "Sansman18", "Sansman18 scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "Sansman20", "Sansman20 not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "Sansman20", "Sansman20 scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "CleanHUD", "CleanHUD not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "CleanHUD", "CleanHUD scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "Courier", "Courier not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "Courier", "Courier scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "SmallCourier", "SmallCourier not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "SmallCourier", "SmallCourier scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "Verdana", "Verdana not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "Verdana", "Verdana scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "VerdanaSmall", "VerdanaSmall not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "VerdanaSmall", "VerdanaSmall scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "CampaignTitle", "CampaignTitle not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "CampaignTitle", "CampaignTitle scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "MainMenu", "MainMenu not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "MainMenu", "MainMenu scaled 123456 YES", true);
	SetLabelFont(pScheme, k++, "MissionChooserFont", "MissionChooserFont not scaled 123456 NO", false);
	SetLabelFont(pScheme, k++, "MissionChooserFont", "MissionChooserFont scaled 123456 YES", true);
}

void FontTestPanel::SetLabelFont(vgui::IScheme *pScheme, int i, const char* font, const char* text, bool bScale)
{
	char buffer[256];
	Q_snprintf(buffer, sizeof(buffer), "%s %s %dx%d", font, bScale ? "Scaled" : "", ScreenWidth(), ScreenHeight());
	m_pLabel[i]->SetText(buffer);
	m_pLabel[i]->SetFont(pScheme->GetFont(font, bScale));
}

void FontTestPanel::OnMouseReleased(vgui::MouseCode code)
{
	if (code == MOUSE_LEFT)
	{
		m_iPage = 1 - m_iPage;
	}
	else
	{
		MarkForDeletion();
		SetVisible(false);
	}
}

void FontTestPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	int iStart = 0;
	if (m_iPage == 1)
	{
		iStart = ASW_FONT_TEST_LABELS * 0.5f;
		for (int i=0;i<ASW_FONT_TEST_LABELS;i++)
		{
			m_pLabel[i]->SetVisible(i >= iStart);
		}
	}
	else
	{
		for (int i=0;i<ASW_FONT_TEST_LABELS;i++)
		{
			m_pLabel[i]->SetVisible(true);
		}
	}
	
	SetBounds(0, 0, ScreenWidth(), ScreenHeight());
	int ypos = 0;
	int padding = 4;
	for (int i=iStart;i<ASW_FONT_TEST_LABELS;i+=2)
	{
		int x, y;
		m_pLabel[i]->GetTextImage()->SetDrawWidth(ScreenWidth() * 0.5f);
		m_pLabel[i]->InvalidateLayout(true);
		m_pLabel[i]->GetTextImage()->GetContentSize(x, y);
		m_pLabel[i]->SetBounds(0, ypos, ScreenWidth() * 0.5f, y);

		m_pLabel[i+1]->GetTextImage()->SetDrawWidth(ScreenWidth() * 0.5f);
		m_pLabel[i+1]->InvalidateLayout(true);
		m_pLabel[i+1]->GetTextImage()->GetContentSize(x, y);
		m_pLabel[i+1]->SetBounds(ScreenWidth() * 0.5f, ypos, ScreenWidth() * 0.5f, y);

		ypos += y + padding;
	}
}

void FontTestPanel::OnThink()
{
	BaseClass::OnThink();
	InvalidateLayout();
}

void ShowFontTest()
{
	vgui::Panel *pPanel = GetClientMode()->GetViewport()->FindChildByName("FontTest", true);
	if (pPanel)
	{
		pPanel->MarkForDeletion();
		pPanel->SetVisible(false);
		return;
	}

	FontTestPanel* pFontTest = new FontTestPanel(GetClientMode()->GetViewport(), "FontTest");
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	pFontTest->SetScheme(scheme);
}
static ConCommand asw_fonts("asw_fonts", ShowFontTest, "Shows all AS:I fonts", FCVAR_CHEAT);