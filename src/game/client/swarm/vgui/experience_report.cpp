#include "cbase.h"
#include "experience_report.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/TextImage.h"
#include "vgui_controls/Label.h"
#include "StatsBar.h"
#include "experience_bar.h"
#include "experience_stat_line.h"
#include "c_asw_player.h"
#include "c_playerresource.h"
#include "asw_gamerules.h"
#include "weapon_unlock_panel.h"
#include "SkillAnimPanel.h"
#include "medalarea.h"
#include "c_asw_game_resource.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

CExperienceReport::CExperienceReport( vgui::Panel *parent, const char *name ) : vgui::EditablePanel( parent, name )
{
	for ( int i = 0; i < ASW_EXPERIENCE_REPORT_MAX_PLAYERS; i++ )
	{
		m_pExperienceBar[ i ] = new ExperienceBar( this, VarArgs( "ExperienceBar%d", i ) );
	}
	for ( int i = 0; i < ASW_EXPERIENCE_REPORT_STAT_LINES; i++ )
	{
		m_pStatLine[ i ] = new ExperienceStatLine( this, VarArgs( "ExperienceStatLine%d", i ), (CASW_Earned_XP_t) i );
	}
	
	m_pSkillAnim = new SkillAnimPanel(this, "SkillAnim");

	// == MANAGED_MEMBER_CREATION_START: Do not edit by hand ==
	m_pTitleBar = new vgui::Panel( this, "TitleBar" );
	m_pTitle = new vgui::Label( this, "Title", "#asw_summary" );
	m_pMedalsTitle = new vgui::Label( this, "MedalsTitle", "#asw_medals_title" );
	m_pMedalArea = new MedalArea( this, "MedalArea", 6 );
	m_pWeaponUnlockPanel = new WeaponUnlockPanel( this, "WeaponUnlockPanel" );
	// == MANAGED_MEMBER_CREATION_END ==

	m_iPlayerLevel = 0;
	m_pszWeaponUnlockClass = NULL;
	m_flOldBarMin = -1;

	m_bDoneAnimating = false;
}

CExperienceReport::~CExperienceReport()
{

}

void CExperienceReport::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	LoadControlSettings( "resource/UI/ExperienceReport.res" );

	BaseClass::ApplySchemeSettings(pScheme);
}

void CExperienceReport::PerformLayout()
{
	BaseClass::PerformLayout();

	int x, y, w, h;
	m_pStatLine[ 0 ]->GetBounds( x, y, w, h );

	int padding = YRES( 6 );
	y += h + padding;

	// align stat lines in a vertical list one after the other
	for ( int i = 1; i < ASW_EXPERIENCE_REPORT_STAT_LINES; i++ )
	{
		//m_pStatLine[ i ]->SetPos( x, y );
		//m_pStatLine[ i ]->SetSize( w, h );
		y += h + padding;
	}
}

void CExperienceReport::OnThink()
{
	// monitor local player's experience bar to see when it loops
	float flBarMin = m_pExperienceBar[ 0 ]->m_pExperienceBar->GetBarMin();

	if ( m_flOldBarMin != -1 && m_flOldBarMin != flBarMin )		// bar min has changed - player has levelled up!
	{
		m_iPlayerLevel++;
		m_pWeaponUnlockPanel->SetDetails( m_pszWeaponUnlockClass, m_iPlayerLevel );
	}

	m_flOldBarMin = flBarMin;

	// See if we're still animating
	if ( !m_bDoneAnimating )
	{
		m_bDoneAnimating = true;

		for ( int i = 0; i < ASW_EXPERIENCE_REPORT_MAX_PLAYERS; ++i )
		{
			if ( !m_pExperienceBar[ i ]->m_pExperienceBar->IsDoneAnimating() )
			{
				m_bDoneAnimating = false;
				break;
			}
		}
	}
}

// fills in all the bars and labels with the current players and their XP values
void CExperienceReport::Init()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	// local player
	m_iPlayerLevel = pPlayer->GetLevel();
	m_pszWeaponUnlockClass = pPlayer->GetNextWeaponClassUnlocked();

	pPlayer->AwardExperience();
	m_pExperienceBar[ 0 ]->InitFor( pPlayer );

	for ( int i = 0; i < ASW_EXPERIENCE_REPORT_STAT_LINES; i++ )
	{
		m_pStatLine[ i ]->InitFor( pPlayer );
	}

	int iBar = 1;

	// other players
	for ( int i = 1; i <= gpGlobals->maxClients; i++ )
	{
		if ( !g_PR->IsConnected( i ) )
			continue;

		C_ASW_Player *pOtherPlayer = static_cast<C_ASW_Player*>( UTIL_PlayerByIndex( i ) );
		if ( pOtherPlayer == pPlayer )
			continue;

		pOtherPlayer->AwardExperience();
		m_pExperienceBar[ iBar ]->InitFor( pOtherPlayer );
		iBar++;

		if ( iBar >= ASW_EXPERIENCE_REPORT_MAX_PLAYERS )
			break;
	}

	for ( int i = iBar; i < ASW_EXPERIENCE_REPORT_MAX_PLAYERS; i++ )
	{
		m_pExperienceBar[ i ]->InitFor( NULL );
	}

	if ( !ASWGameRules() || !ASWGameRules()->GetMissionSuccess() )
	{
		m_pTitle->SetText("#asw_mission_failed");
	}

	m_pWeaponUnlockPanel->SetDetails( m_pszWeaponUnlockClass, m_iPlayerLevel );

	// medal area
	C_ASW_Marine_Resource* pMR = ASWGameResource()->GetFirstMarineResourceForPlayer( pPlayer );
	m_pMedalArea->SetMarineResource( pMR );
}