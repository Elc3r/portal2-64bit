#include "cbase.h"
#include "nb_spend_skill_points.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/Button.h"
#include "vgui_controls/ImagePanel.h"
#include "nb_select_marine_entry.h"
#include "asw_marine_profile.h"
#include "nb_skill_panel.h"
#include "asw_briefing.h"
#include "nb_header_footer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CNB_Spend_Skill_Points::CNB_Spend_Skill_Points( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	// == MANAGED_MEMBER_CREATION_START: Do not edit by hand ==
	m_pHeaderFooter = new CNB_Header_Footer( this, "HeaderFooter" );
	m_pMarineNameLabel = new vgui::Label( this, "MarineNameLabel", "" );
	m_pBioTitle = new vgui::Label( this, "BioTitle", "" );
	m_pBioLabel = new vgui::Label( this, "BioLabel", "" );
	m_pSkillTitle = new vgui::Label( this, "SkillTitle", "" );
	m_pSkillDescription = new vgui::Label( this, "SkillDescription", "" );		
	m_pAcceptButton = new vgui::Button( this, "AcceptButton", "", this, "AcceptButton" );
	m_pBackButton = new vgui::Button( this, "BackButton", "", this, "BackButton" );
	m_pSelectedMarine = new vgui::ImagePanel( this, "SelectedMarine" );
	// == MANAGED_MEMBER_CREATION_END ==

	m_pHeaderFooter->SetTitle( "#nb_spend_skill_points" );

	m_pSkillPanel[ 0 ] = new CNB_Skill_Panel( this, "SkillPanel0" );
	m_pSkillPanel[ 1 ] = new CNB_Skill_Panel( this, "SkillPanel1" );
	m_pSkillPanel[ 2 ] = new CNB_Skill_Panel( this, "SkillPanel2" );
	m_pSkillPanel[ 3 ] = new CNB_Skill_Panel( this, "SkillPanel3" );
	m_pSkillPanel[ 4 ] = new CNB_Skill_Panel( this, "SkillPanel4" );

	m_nProfileIndex = -1;
}

CNB_Spend_Skill_Points::~CNB_Spend_Skill_Points()
{

}

void CNB_Spend_Skill_Points::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	
	LoadControlSettings( "resource/ui/nb_spend_skill_points.res" );
}

void CNB_Spend_Skill_Points::PerformLayout()
{
	BaseClass::PerformLayout();
}

void CNB_Spend_Skill_Points::Init()
{
	
}

void CNB_Spend_Skill_Points::OnThink()
{
	BaseClass::OnThink();

	CASW_Marine_Profile *pProfile = Briefing()->GetMarineProfileByProfileIndex( m_nProfileIndex );
	if ( pProfile )
	{
		char imagename[255];
		Q_snprintf( imagename, sizeof(imagename), "briefing/face_%s", pProfile->m_PortraitName );
		m_pSelectedMarine->SetImage( imagename );

		m_pMarineNameLabel->SetText( pProfile->GetShortName() );
		m_pBioLabel->SetText( pProfile->m_Bio );
		int nMouseOverSkill = -1;
		for ( int i = 0; i < NUM_SKILL_PANELS; i++ )
		{
			m_pSkillPanel[ i ]->SetSkillDetails( pProfile->GetMarineClass(), i, Briefing()->GetProfileSkillPoints( m_nProfileIndex, i ) );
			m_pSkillPanel[ i ]->m_nProfileIndex = m_nProfileIndex;
			m_pSkillPanel[ i ]->m_bSpendPointsMode = true;
			if ( m_pSkillPanel[ i ]->IsCursorOver() )
			{
				nMouseOverSkill = i;
			}
		}	
		if ( nMouseOverSkill != -1 )
		{
			m_pSkillTitle->SetText( GetSkillTitle( pProfile->GetMarineClass(), nMouseOverSkill ) );
			m_pSkillDescription->SetText( GetSkillDescription( pProfile->GetMarineClass(), nMouseOverSkill ) );
		}
	}
}

const char * CNB_Spend_Skill_Points::GetSkillTitle( ASW_Marine_Class nMarineClass, int nSkillIndex )
{	
	if (nSkillIndex < 3)
	{
		// class specific
		if ( nMarineClass == MARINE_CLASS_NCO)
		{
			if (nSkillIndex == 0) return "#asw_leadership";
			else if (nSkillIndex == 1) return "#asw_vindicator";
			else if (nSkillIndex == 2) return "#asw_incendiarym";
		}
		else if ( nMarineClass == MARINE_CLASS_SPECIAL_WEAPONS)
		{
			if (nSkillIndex == 0) return "#asw_autogunsk";
			else if (nSkillIndex == 1) return "#asw_stopping";
			else if (nSkillIndex == 2) return "#asw_piercingbullets";
		}
		else if ( nMarineClass == MARINE_CLASS_MEDIC)
		{
			if (nSkillIndex == 0) return "#asw_healing";
			else if (nSkillIndex == 1) return "#asw_xenowound";
			else if (nSkillIndex == 2) return "#asw_combatdrugs";
		}
		else if ( nMarineClass == MARINE_CLASS_TECH)
		{
			if (nSkillIndex == 0) return "#asw_hacking";
			else if (nSkillIndex == 1) return "#asw_scanner";
			else if (nSkillIndex == 2) return "#asw_engineering";
		}
	}
	else
	{
		// fixed:
		switch (nSkillIndex)
		{
		case 3: return "#asw_accuracy"; break;
		case 4: return "#asw_grenades"; break;
		case 5: return "#asw_health"; break;
		case 6: return "#asw_melee"; break;
		case 7: return "#asw_reloading"; break;
		case 8: return "#asw_agility"; break;
		case 9: return "#asw_points"; break;
		default: return " "; break;
		}
	}
	return " ";
}

const char * CNB_Spend_Skill_Points::GetSkillDescription( ASW_Marine_Class nMarineClass, int nSkillIndex )
{
	if (nSkillIndex < 3)
	{
		// class specific
		if (nMarineClass == MARINE_CLASS_NCO)
		{
			if (nSkillIndex == 0) return "#asw_leadership_desc";
			else if (nSkillIndex == 1) return "#asw_vindicator_desc";
			else if (nSkillIndex == 2) return "#asw_incendiarym_desc";
		}
		else if (nMarineClass == MARINE_CLASS_SPECIAL_WEAPONS)
		{
			if (nSkillIndex == 0) return "#asw_autogun_desc";
			else if (nSkillIndex == 1) return "#asw_stopping_desc";
			else if (nSkillIndex == 2) return "#asw_piercingbullets_desc";
		}
		else if (nMarineClass == MARINE_CLASS_MEDIC)
		{
			if (nSkillIndex == 0) return "#asw_healing_desc";
			else if (nSkillIndex == 1) return "#asw_xenowound_desc";
			else if (nSkillIndex == 2) return "#asw_combatdrugs_desc";
		}
		else if (nMarineClass == MARINE_CLASS_TECH)
		{
			if (nSkillIndex == 0) return "#asw_hacking_desc";
			else if (nSkillIndex == 1) return "#asw_scanner_desc";
			else if (nSkillIndex == 2) return "#asw_engineering_desc";
		}
	}
	else
	{
		// fixed:
		switch (nSkillIndex)
		{
		case 3: return "#asw_accuracy_desc"; break;
		case 4: return "#asw_grenades_desc"; break;
		case 5: return "#asw_health_desc"; break;
		case 6: return "#asw_melee_desc"; break;
		case 7: return "#asw_reloading_desc"; break;
		case 8: return "#asw_agility_desc"; break;
		case 9: return "#asw_points_desc"; break;
		default: return " "; break;
		}
	}
	return " ";
}

void CNB_Spend_Skill_Points::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "BackButton" ) )
	{
		MarkForDeletion();
		return;
	}
	BaseClass::OnCommand( command );
}