#include "cbase.h"
#include "experience_stat_line.h"
#include "vgui_controls/AnimationController.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui/isurface.h"
#include "StatsBar.h"
#include "asw_gamerules.h"
#include "c_asw_player.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

ExperienceStatLine::ExperienceStatLine( Panel *parent, const char *name, CASW_Earned_XP_t XPType ) : vgui::EditablePanel( parent, name )
{
	m_XPType = XPType;
	m_pTitle = new vgui::Label( this, "Title", "" );
	m_pCounter = new vgui::Label( this, "Counter", "" );
	m_pIcon = new vgui::ImagePanel( this, "Icon" );
	m_pIcon->SetShouldScaleImage( true );
	m_pStatsBar = new StatsBar( this, "StatsBar" );
	m_pStatsBar->UseExternalCounter( m_pCounter );
	m_pStatsBar->SetShowMaxOnCounter( true );
	m_pStatsBar->m_flBorder = 0.0f;
	
	switch( XPType )
	{
		case ASW_XP_MISSION: m_pTitle->SetText( "#asw_xp_mission" ); break;
		case ASW_XP_KILLS: m_pTitle->SetText( "#asw_xp_kills" ); break;
		case ASW_XP_TIME: m_pTitle->SetText( "#asw_xp_time" ); break;
		case ASW_XP_FRIENDLY_FIRE: m_pTitle->SetText( "#asw_xp_friendly_fire" ); break;
		case ASW_XP_DAMAGE_TAKEN: m_pTitle->SetText( "#asw_xp_damage_taken" ); break;
		case ASW_XP_HEALING: m_pTitle->SetText( "#asw_xp_healing" ); break;
		case ASW_XP_HACKING: m_pTitle->SetText( "#asw_xp_hacking" ); break;
	}
}

ExperienceStatLine::~ExperienceStatLine()
{

}

void ExperienceStatLine::PerformLayout()
{
	BaseClass::PerformLayout();
}

void ExperienceStatLine::OnThink()
{	
}


void ExperienceStatLine::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/ExperienceStatLine.res" );

	switch( m_XPType )
	{
		case ASW_XP_MISSION: m_pIcon->SetImage( "swarm/Briefing/statshots" ); break;
		case ASW_XP_KILLS: m_pIcon->SetImage( "swarm/Briefing/statkilled" ); break;
		case ASW_XP_TIME: m_pIcon->SetImage( "swarm/Briefing/stattime" ); break;
		case ASW_XP_FRIENDLY_FIRE: m_pIcon->SetImage( "swarm/Briefing/statfriendly" ); break;
		case ASW_XP_DAMAGE_TAKEN: m_pIcon->SetImage( "swarm/Briefing/statdamage" ); break;
		case ASW_XP_HEALING: m_pIcon->SetImage( "swarm/Briefing/statheal" ); break;
		case ASW_XP_HACKING: m_pIcon->SetImage( "swarm/Briefing/stathack" ); break;
	}
}

void ExperienceStatLine::InitFor( C_ASW_Player *pPlayer )
{
	m_hPlayer = pPlayer;
	if ( !pPlayer )
		return;

	float flRate = 100.0f / 2.0f;
	float flMissionRate = 1000.0f / 2.0f;
	switch( m_XPType )
	{
	case ASW_XP_MISSION:
		{
			m_pStatsBar->Init( 0, pPlayer->GetEarnedXP( ASW_XP_MISSION ), flMissionRate, true, false );
			m_pStatsBar->AddMinMax( 0, 1000 );
			break;
		}
	case ASW_XP_KILLS:
		{
			m_pStatsBar->Init( 0, pPlayer->GetEarnedXP( ASW_XP_KILLS ), flRate, true, false );
			m_pStatsBar->AddMinMax( 0, 50 );
			break;
		}
	case ASW_XP_TIME:
		{
			m_pStatsBar->Init( 0, pPlayer->GetEarnedXP( ASW_XP_TIME ), flRate, true, false );
			m_pStatsBar->AddMinMax( 0, 100 );
			break;
		}
	case ASW_XP_FRIENDLY_FIRE:
		{
			m_pStatsBar->Init( 0, pPlayer->GetEarnedXP( ASW_XP_FRIENDLY_FIRE ), flRate, true, false );
			m_pStatsBar->AddMinMax( 0, 100 );
			break;
		}
	case ASW_XP_DAMAGE_TAKEN:
		{
			m_pStatsBar->Init( 0, pPlayer->GetEarnedXP( ASW_XP_DAMAGE_TAKEN ), flRate, true, false );
			m_pStatsBar->AddMinMax( 0, 100 );
			break;
		}
	case ASW_XP_HEALING:
		{
			m_pStatsBar->Init( 0, pPlayer->GetEarnedXP( ASW_XP_HEALING ), flRate, true, false );
			m_pStatsBar->AddMinMax( 0, 50 );
			break;
		}
	case ASW_XP_HACKING:
		{
			m_pStatsBar->Init( 0, pPlayer->GetEarnedXP( ASW_XP_HACKING ), flRate, true, false );
			m_pStatsBar->AddMinMax( 0, 50 );
			break;
		}
	}

	m_pStatsBar->SetStartCountingTime( gpGlobals->curtime + 7.0f + 0.5f * (int) m_XPType );
}