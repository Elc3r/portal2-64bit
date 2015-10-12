#include "cbase.h"
#include "BriefingPropertySheet.h"
#include "BriefingTooltip.h"
#include "vgui_controls/Button.h"
#include "asw_gamerules.h"
#include "vprof.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

BriefingPropertySheet::BriefingPropertySheet(vgui::Panel *parent, const char *name) : vgui::PropertySheet(parent, name)
{	
	VPROF("BriefingPropertySheet ctor");

	m_bPlayTabSounds = false;
	m_bFinishedAddingPages = false;

	if (!g_hBriefingTooltip.Get())
	{
		g_hBriefingTooltip = new BriefingTooltip(this, "BriefingTooltip");
		g_hBriefingTooltip->SetTooltip(this, "INIT", "INIT", 0, 0);	// have to do this, as the tooltip "jumps" for one frame when it's first drawn (this makes the jump happen while the briefing is fading in)
	}

	if (!g_hBriefingAbilityTooltip.Get())
	{
		g_hBriefingAbilityTooltip = new CAbilityDescriptionPanel(this, "BriefingAbilityTooltip");
		g_hBriefingAbilityTooltip->SetBriefingTooltip(this, MARINE_CLASS_UNDEFINED, -1, 0, 0);	// have to do this, as the tooltip "jumps" for one frame when it's first drawn (this makes the jump happen while the briefing is fading in)
	}
}

BriefingPropertySheet::~BriefingPropertySheet()
{
	if (g_hBriefingTooltip.Get())
	{
		g_hBriefingTooltip->MarkForDeletion();
		g_hBriefingTooltip->SetVisible(false);
		g_hBriefingTooltip = NULL;
	}

	if (g_hBriefingAbilityTooltip.Get())
	{
		g_hBriefingAbilityTooltip->MarkForDeletion();
		g_hBriefingAbilityTooltip->SetVisible(false);
		g_hBriefingAbilityTooltip = NULL;
	}
}

// this is our tabbed display, we let it take up the entire screen
void BriefingPropertySheet::PerformLayout()
{
	BaseClass::PerformLayout();

	int w = ScreenWidth();
	int h = ScreenHeight();
	SetSize(w, h);
	if (g_hBriefingTooltip.Get())
		g_hBriefingTooltip->InvalidateLayout(true);
}

void BriefingPropertySheet::AddPageCustomButton(Panel *page, const char *title, HScheme scheme)
{
	AddPage(page, title);

	SetActivePage(page);
	Button *b = static_cast<Button*>(GetActiveTab());
	if (b)
	{
		b->SetFont(vgui::scheme()->GetIScheme(scheme)->GetFont("DefaultLarge"));
		//b->SetReleasedSound("swarm/interface/tabclick2.wav");
	}
}

extern ConVar asw_last_ingame_briefing_panel;

void BriefingPropertySheet::ChangeActiveTab( int index )
{
	if (m_bPlayTabSounds)
	{
		if (GetActiveTab() != NULL && GetActiveTab() != GetTab(index) && GetNumPages() > 3)
		{
			//Msg("briefingpropertysheet playing sound\n");
			//for (int i=0;i<GetNumPages();i++)
			//{
				//if (GetActiveTab() == GetTab(i))
					//Msg("Current tab is %d (%d)\n", i, GetActiveTab());
			//}
			//Msg("Changing to tab %d (%d)\n", index, GetTab(index));
			CLocalPlayerFilter filter;
			C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.TabClick2" );
		}
	}
	if ( ASWGameRules() && ASWGameRules()->GetGameState() == ASW_GS_INGAME && m_bFinishedAddingPages )
	{
		asw_last_ingame_briefing_panel.SetValue( index );
	}
	BaseClass::ChangeActiveTab(index);
}