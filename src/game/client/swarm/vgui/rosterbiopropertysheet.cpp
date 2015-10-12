#include "cbase.h"
#include "RosterBioPropertySheet.h"
#include "BriefingStartButton.h"
#include "BriefingTooltip.h"
#include "vgui_controls/Button.h"
#include "RosterTabBackdrop.h"
#include <vgui/ISurface.h>
#include "Keyvalues.h"
#include "controller_focus.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

RosterBioPropertySheet::RosterBioPropertySheet(Panel *parent, const char *name) : PropertySheet(parent, name)
{	
	m_bPlayTabSounds = false;
}

RosterBioPropertySheet::~RosterBioPropertySheet()
{
	if (GetControllerFocus())
	{
		for (int i=0;i<GetNumPages();i++)
		{
			vgui::Panel* b = GetTab(i);
			if (b)
			{
				GetControllerFocus()->RemoveFromFocusList(b);
			}
		}
	}
}

void RosterBioPropertySheet::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetBgColor(Color(30,66,89,164));
	//SetBgColor(Color(30,66,89,0));
}

void RosterBioPropertySheet::PaintBackground()
{ 
	//int tabHeight = ScreenWidth() * 0.02f;
	//DrawTexturedBox( 0, tabHeight, GetWide(), GetTall() - tabHeight, GetBgColor(), 1.0f );
	int top = 0;
	if (GetTab(0))
	{
		int x, y;
		GetTab(0)->GetPos(x,y);
		top = y + GetTab(0)->GetTall();
	}
	vgui::surface()->DrawSetColor(GetBgColor());
	vgui::surface()->DrawFilledRect(0, top, GetWide(), GetTall() - top);
}

void RosterBioPropertySheet::PerformLayout()
{
	BaseClass::PerformLayout();
	SetPos(0, ScreenHeight() * 0.55f);
	SetSize(ScreenWidth() * 0.55f, ScreenHeight() * 0.2f);

	int xtab = 0;
	int tabHeight = ScreenWidth() * 0.02f;
	for (int i = 0; i < GetNumPages() ; i++)
	{
        int width, tall;
		if (GetTab(i))
			GetTab(i)->GetSize(width, tall);
		width = ScreenWidth() * 0.1f;
		// active tab is taller
		GetTab(i)->SetBounds(GetWide() - (xtab + width), 2, width, tabHeight);
		xtab += (width + 1);
	}
}

/*
void RosterBioPropertySheet::BaseAddPage(Panel *page, const char *title, char const *imageName, bool bHasContextMenu )
{
	if (!page)
		return;

	// don't add the page if we already have it
	if ( FindPage( page ) != m_Pages.InvalidIndex() )
		return;

	PageTab *tab = new PageTab(this, "tab", title, imageName, _tabWidth, page, m_bContextButton && bHasContextMenu );
	if ( m_bDraggableTabs )
	{
		tab->SetDragEnabled( true );
	}

	tab->SetFont( m_tabFont );
	if(_showTabs)
	{
		tab->AddActionSignalTarget(this);
	}
	else if (_combo)
	{
		_combo->AddItem(title, NULL);
	}
	m_PageTabs.AddToTail(tab);

	Page_t info;
	info.page = page;
	info.contextMenu = m_bContextButton && bHasContextMenu;
	
	m_Pages.AddToTail( info );

	page->SetParent(this);
	page->AddActionSignalTarget(this);
	PostMessage(page, new KeyValues("ResetData"));

	page->SetVisible(false);
	InvalidateLayout();

	if (!_activePage)
	{
		// first page becomes the active page
		ChangeActiveTab( 0 );
		if ( _activePage )
		{
			_activePage->RequestFocus( 0 );
		}
	}
}*/

void RosterBioPropertySheet::AddPageCustomButton(Panel *page, const char *title, HScheme scheme)
{
	AddPage(page, " ");	// , "swarm/Briefing/BioTab"		// note: deliberately send in a blank title since we echo the button below with one we can actually customise unlike the one hardcoded into propertysheet

	SetActivePage(page);
	Button *b = static_cast<Button*>(GetActiveTab());
	if (b)
	{

		if (GetControllerFocus())
			GetControllerFocus()->AddToFocusList(b);
		
		b->SetFont( vgui::scheme()->GetIScheme( scheme )->GetFont( "DefaultSmall", IsProportional() ) );
		b->SetPaintBackgroundEnabled(true);
		b->SetPaintBackgroundType(1);
		b->SetReleasedSound("swarm/interface/tabclick2.wav");
		// set its texture
		KeyValues *inputData = new KeyValues("m_nTexture1");
		inputData->SetString("Texture1", "swarm/Briefing/BioTab");

		b->DrawFocusBox(false);


		b->SetDefaultColor(Color(68,140,203,255), Color(0,0,0,255));
		// Set armed button colors
		b->SetArmedColor(Color(255,255,255,255), Color(65,74,96,255));
		// Set depressed button colors
		b->SetDepressedColor(Color(255,255,255,255), Color(65,74,96,255));
		b->SetDefaultBorder(vgui::scheme()->GetIScheme(scheme)->GetBorder("ASWBriefingButtonBorder"));
		b->SetDepressedBorder(vgui::scheme()->GetIScheme(scheme)->GetBorder("ASWBriefingButtonBorder"));
		b->SetKeyFocusBorder(vgui::scheme()->GetIScheme(scheme)->GetBorder("ASWBriefingButtonBorder"));

		if (!b->SetInfo(inputData))
		{
			// didn't set properly
		}
		inputData->deleteThis();
		
		//RosterTabBackdrop *pBackdrop = 
			new RosterTabBackdrop(b, "RosterTabBackdrop", title);
	}
}

void RosterBioPropertySheet::ChangeActiveTab( int index )
{
	if (m_bPlayTabSounds)
	{
		if (GetActiveTab() != NULL && GetActiveTab() != GetTab(index) && GetNumPages() >= 3)	
		{
			//Msg("Rosterbio playing sound\n");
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
	BaseClass::ChangeActiveTab(index);
}