#include "cbase.h"
#include "RosterPanel.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include <vgui/vgui.h>
#include <vgui_controls/Controls.h>
#include <vgui_controls/Label.h>
#include "vgui_controls/frame.h"
#include "iclientmode.h"
#include "vgui_controls\Label.h"
#include "vgui_controls\PanelListPanel.h"
#include "vgui_controls\ImagePanel.h"
#include <vgui/ILocalize.h>
#include "RosterEntry.h"
#include "asw_marine_profile.h"
#include "SelectedMarineListPanel.h"
#include "RosterDetailsPanel.h"
#include <vgui/ISurface.h>
#include "SkillAnimPanel.h"
#include "experience_bar.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

RosterPanel::RosterPanel(vgui::Panel *parent, const char *name) : vgui::Panel(parent, name)
{	
	aswplayer = NULL;	
	// roster list
	m_ListPanel = new vgui::PanelListPanel( this, "listpanel_roster" );
	m_ListPanel->SetShowScrollBar(false);
	m_ListHeader = new vgui::Label(this, "ListHeaderLabel", "#asw_roster_avail");
	m_ListHeader->SetContentAlignment(vgui::Label::a_north);
	
	m_RosterDetailsPanel = new RosterDetailsPanel(this, "rosterdetailspanel");
	m_MarineListPanel = new SelectedMarineListPanel(this, "marinelistpanel");
	m_MarineListPanel->SetRosterPanel(this);
	m_bSelectedInitial = false;

	m_pSkillAnim = new SkillAnimPanel(this, "SkillAnimPanel");

	m_iClassHeader = 0;

	m_pClassLabel[0] = new vgui::Label(this, "Officers", "#marine_class_officer_label");
	m_pClassLabel[1] = new vgui::Label(this, "Weapon Specialists", "#marine_class_sw_label");
	m_pClassLabel[2] = new vgui::Label(this, "Medics", "#marine_class_medic_label");
	m_pClassLabel[3] = new vgui::Label(this, "Technical Engineers", "#marine_class_tech_label");

	m_pExperienceBar = new ExperienceBar( this, VarArgs( "ExperienceBar%d", 0 ) );

	HACK_GETLOCALPLAYER_GUARD( "Roster experience bar only for first player" );
	m_pExperienceBar->InitFor( C_ASW_Player::GetLocalASWPlayer() );
}

void RosterPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	m_ListHeader->SetFont( pScheme->GetFont( "Default", IsProportional() ) );
	m_ListHeader->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));

	for (int i=0;i<4;i++)
	{
		m_pClassLabel[i]->SetFont( pScheme->GetFont( "Default", IsProportional() ) );
		m_pClassLabel[i]->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));
	}
}

RosterPanel::~RosterPanel()
{

}

void RosterPanel::OnThink()
{
	BaseClass::OnThink();	

	if (aswplayer == NULL || MarineProfileList() == NULL)
		return;
	
	// go through the marine profile list, creating panels for each
	for (int i=0; i<MarineProfileList()->m_NumProfiles; i++)
	{
		CASW_Marine_Profile *profile = MarineProfileList()->m_Profiles[i];
		if (profile != NULL)
		{
			// add class headers at appropriate spots.  NOTE:  This relies on marine profiles being listed in class order (NCO, SW, Medic, Tech)
			switch ( m_iClassHeader )
			{
			case 0:	
				m_ListPanel->AddItem(NULL, m_pClassLabel[m_iClassHeader]);
				m_iClassHeader++;
				break;

			case 1:		
				if ( profile->GetMarineClass() != MARINE_CLASS_NCO )
				{
					m_ListPanel->AddItem(NULL, m_pClassLabel[m_iClassHeader]);
					m_iClassHeader++;
				}
				break;
			case 2:		
				if ( profile->GetMarineClass() != MARINE_CLASS_SPECIAL_WEAPONS )
				{
					m_ListPanel->AddItem(NULL, m_pClassLabel[m_iClassHeader]);
					m_iClassHeader++;
				}
				break;
			case 3:		
				if ( profile->GetMarineClass() != MARINE_CLASS_MEDIC )
				{
					m_ListPanel->AddItem(NULL, m_pClassLabel[m_iClassHeader]);
					m_iClassHeader++;
				}
				break;
			}

			if (m_ListPanel->GetItemCount() < i + 1 + m_iClassHeader )
			{
				// list has too few items in, need to make a new one
				RosterEntryPanel *entry = new RosterEntryPanel(this, "RosterEntryPanel");
				entry->SetRosterDetailsPanel(m_RosterDetailsPanel);
				entry->InitFor(profile);
				entry->InvalidateLayout(true);
				//entry->SetZPos(110);
				m_ListPanel->AddItem(NULL, entry);
				entry->m_fSlideIn = -i * 0.1f;
				entry->m_Index = i;
				entry->m_RosterPanel = this;
				if (i >= 9)
				{
					m_ListPanel->SetShowScrollBar(true);
				}
			}
			if (!m_bSelectedInitial)
			{
				if (m_RosterDetailsPanel)
				{
					m_RosterDetailsPanel->ShowMarineProfile(profile);
					m_bSelectedInitial = true;
				}
			}
		}
	}
}

void RosterPanel::SetASWPlayer(C_ASW_Player* p)
{
	aswplayer = p;
}

// this is the page for showing the roster, a column on the left
void RosterPanel::PerformLayout()
{
	int width = ScreenWidth();
	int height = ScreenHeight();
	SetSize(width, height * 0.95f);
	SetPos(width * 0.02f, height * 0.04f);

	int list_top = height * 0.04;	// was 0.07

	m_ListPanel->SetFirstColumnWidth(0);
	m_ListPanel->SetSize(width * 0.20, height - (list_top + height * 0.04));
	m_ListPanel->SetPos(0, list_top + height * 0.04f);
	
	m_ListHeader->SetPos(0, list_top);
	m_ListHeader->SetSize(width * 0.20, height * 0.05);	

	// should call resize for on all child panels
	int num_panels = m_ListPanel->GetItemCount();
	for (int i=0; i<num_panels; i++)
	{		
		RosterEntryPanel *rosterentry = static_cast<RosterEntryPanel*>(m_ListPanel->GetItemPanel(i));
		if (rosterentry != NULL)
			rosterentry->InvalidateLayout(true);
	}

	m_pSkillAnim->SetBounds(0, 0, GetWide(), GetTall());

	m_pExperienceBar->SetPos( ScreenWidth() * 0.22, YRES( 380 ) );
	m_pExperienceBar->SetSize( YRES( 250 ), YRES( 62 ) );
}