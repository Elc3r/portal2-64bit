#include "cbase.h"
#include "RosterSkillTreePanel.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include <vgui_controls/Label.h>
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls\Label.h"
#include "vgui_controls\PanelListPanel.h"
#include "vgui_controls\PropertySheet.h"
#include "vgui_controls\TextImage.h"
#include "asw_marine_profile.h"
#include "RosterSkillButton.h"
#include "ImageButton.h"
#include "asw_gamerules.h"
#include "BriefingTooltip.h"
#include "c_asw_marine_resource.h"
#include "vgui/ILocalize.h"
#include <vgui/ISurface.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

RosterSkillTreePanel::RosterSkillTreePanel(vgui::Panel *parent, const char *name) : vgui::EditablePanel(parent, name)
{
	m_pPointsLabel = new vgui::Label( this, "PointsLabel", "" );
	m_pXPLabel = new vgui::Label( this, "XPLabel", "" );	
	m_pPropertySheet = new vgui::PropertySheet( this, "PropertySheet" );

	for ( int i = 0; i < ASW_SKILL_TREES_PER_CLASS; i++ )
	{
		m_pSkillPages[i] = new SkillTreePage( this, "SkillTreePage", i );
		m_pPropertySheet->AddPage( m_pSkillPages[i], "Tree" );
	}

	m_pMarineProfile = NULL;
}

void RosterSkillTreePanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
			
	LoadControlSettings( "resource/UI/RosterSkillTreePanel.res" );
}

RosterSkillTreePanel::~RosterSkillTreePanel()
{

}

void RosterSkillTreePanel::UpdateSkills(CASW_Marine_Profile* pProfile)
{
	m_pMarineProfile = pProfile;

	if ( !pProfile || !ASWGameResource() )
	{
		return;	
	}
	
	// set our points from the savegame for this marine
	UpdateSparePointsLabel();
	UpdateXPLabel();

	// update our skills array
	for ( int i = 0; i < ASW_SKILL_TREES_PER_CLASS; i++ )
	{
		// update tab name
		vgui::Label *pTab = dynamic_cast<vgui::Label*>( m_pPropertySheet->GetTab( i ) );
		wchar_t wszText[ 256 ];
		pTab->GetText( wszText, 256 );

		const wchar_t *pDesiredText = g_pVGuiLocalize->FindSafe( MarineSkills()->GetTreeName( pProfile->GetMarineClass(), i ) );
		if ( Q_wcscmp( wszText, pDesiredText ) )
		{
			pTab->SetText( pDesiredText );
			pTab->GetTextImage()->ResizeImageToContent();
			pTab->SizeToContents();
			pTab->InvalidateLayout( true );
			m_pPropertySheet->InvalidateLayout( true );
		}

		if ( m_pSkillPages[i] )
			m_pSkillPages[i]->UpdateSkills( pProfile );
	}
}

void RosterSkillTreePanel::OnThink()
{
	BaseClass::OnThink();

	UpdateSparePointsLabel();
}

void RosterSkillTreePanel::UpdateSparePointsLabel()
{
	if ( !ASWGameRules() || !ASWGameResource() || !m_pMarineProfile )
		return;

	int iSpare = m_pMarineProfile->GetSpareSkillPoints();

	char buffer[128];
	Q_snprintf( buffer, sizeof( buffer ), "Skill points: %d", iSpare );
	m_pPointsLabel->SetText( buffer );
}


void RosterSkillTreePanel::UpdateXPLabel()
{
	if ( !ASWGameRules() || !ASWGameResource() || !m_pMarineProfile )
		return;

	int nXP = -1;
	int nPrevXPLevel = -1;
	int nNextXPLevel = -1;

	if ( m_pMarineProfile->GetPersistentMarineID() != -1 )
	{
		nXP = m_pMarineProfile->GetXP();
		nPrevXPLevel = m_pMarineProfile->GetPrevXPLevel();
		nNextXPLevel = m_pMarineProfile->GetNextXPLevel();
	}
	
	if ( nXP < 0 || nNextXPLevel < 0 )
	{
		m_pXPLabel->SetText( "" );
	}
	else
	{
		m_pXPLabel->SetText( VarArgs( "XP: %d/%d", nXP - nPrevXPLevel, nNextXPLevel - nPrevXPLevel ) );	// TODO: Localize
	}
}


void RosterSkillTreePanel::PerformLayout()
{
	BaseClass::PerformLayout();

	for ( int i = 0; i < ASW_SKILL_TREES_PER_CLASS; i++ )
	{
		m_pSkillPages[i]->SetSize( GetWide(), GetTall() );
	}
}

void RosterSkillTreePanel::OnCommand(char const* command)
{
	BaseClass::OnCommand(command);
}

// ====================================================
//  Skill tree page - an individual tree
// ====================================================

SkillTreePage::SkillTreePage( vgui::Panel *parent, const char *name, int iTree ) : vgui::Panel( parent, name )
{
	m_iTree = iTree;
	for ( int i = 0; i < ASW_MAX_SKILLS_PER_TREE; i++ )
	{
		m_pSkillButtons[i] = new RosterSkillButton(this, "RosterSkillButton");
		m_pSkillButtons[i]->SetSkillIndex( ( iTree * ASW_MAX_SKILLS_PER_TREE ) + i );
		m_pSkillButtons[i]->m_bPositionSelf = true;
	}

	m_pMarineProfile = NULL;
}

void SkillTreePage::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
}

SkillTreePage::~SkillTreePage()
{

}

void SkillTreePage::UpdateSkills( CASW_Marine_Profile* pProfile )
{
	m_pMarineProfile = pProfile;
	
	// update our skills array
	for ( int i = 0; i < ASW_MAX_SKILLS_PER_TREE; i++ )
	{
		if ( m_pSkillButtons[i] )
		{
			m_pSkillButtons[i]->SetMarineProfile( pProfile );

			// check for hiding skill buttons
			CASW_Skill_Details* pDetails = MarineSkills()->GetSkillDetails( pProfile->GetMarineClass(), m_pSkillButtons[i]->GetSkillIndex() );
			if ( pDetails )
			{
				m_pSkillButtons[i]->SetVisible( !pDetails->m_bHidden );
			}
		}
	}
}

void SkillTreePage::OnThink()
{
	BaseClass::OnThink();
}


void SkillTreePage::PerformLayout()
{	
	BaseClass::PerformLayout();

}

void SkillTreePage::OnCommand(char const* command)
{
	BaseClass::OnCommand(command);
}

void SkillTreePage::Paint()
{
	BaseClass::Paint();

	if ( !m_pMarineProfile || m_nSkillPointerTexture == -1 )
		return;

	// draw dependency arrows
	for ( int i = 0; i < ASW_MAX_SKILLS_PER_TREE; i++ )
	{
		CASW_Skill_Details *pDetails = MarineSkills()->GetSkillDetails( m_pMarineProfile->GetMarineClass(), m_iTree * ASW_MAX_SKILLS_PER_TREE + i );
		if ( !pDetails )
			continue;

		if ( pDetails->m_PreReqSkills.Count() <= 0 )
			continue;

		int iButtonIndex = pDetails->m_iSkillIndex - m_iTree * ASW_MAX_SKILLS_PER_TREE;
		RosterSkillButton *pButton = m_pSkillButtons[ iButtonIndex ];
		if ( !pButton )
			continue;

		int bx, by;
		int w, t;
		pButton->GetPos( bx, by );
		pButton->GetSize( w, t );

		for ( int r = 0; r < pDetails->m_PreReqSkills.Count(); r++ )
		{
			CASW_Skill_Details *pOtherSkill = pDetails->m_PreReqSkills[r].m_pSkill;
			if ( !pOtherSkill )
				continue;

			RosterSkillButton *pOtherButton = m_pSkillButtons[ pOtherSkill->m_iSkillIndex - m_iTree * ASW_MAX_SKILLS_PER_TREE ];
			if ( !pOtherButton )
				continue;

			int ox, oy;
			pOtherButton->GetPos( ox, oy );

			// draw an arrow from the bottom of the other skill, to the top of this skill (assumes skill dependencies flow downwards)
			surface()->DrawSetColor( Color( 255, 255, 255, 255 ) );
			surface()->DrawSetTexture( m_nSkillPointerTexture );

			Vertex_t points[4] = 
			{ 
				Vertex_t( Vector2D( ox + w, oy + t ), 
					Vector2D(0,0) ), 
				Vertex_t( Vector2D( bx + w, by ), 
					Vector2D(1,0) ), 
				Vertex_t( Vector2D( bx, by ), 
					Vector2D(1,1) ), 
				Vertex_t( Vector2D( ox, oy + t ), 
					Vector2D(0,1) ) 
			}; 
			surface()->DrawTexturedPolygon( 4, points );
		}
	}
}
