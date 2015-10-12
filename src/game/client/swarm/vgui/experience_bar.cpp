#include "cbase.h"
#include <vgui_controls/Label.h>
#include "vgui_controls/AnimationController.h"
#include <vgui_controls/ImagePanel.h>
#include "statsbar.h"
#include "experience_bar.h"
#include "c_asw_player.h"
#include <vgui/ILocalize.h>
#include "skillanimpanel.h"
#include "clientmode_asw.h"
#include "asw_gamerules.h"
#include <vgui/IVGui.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

ConVar asw_xp_screen_debug( "asw_xp_screen_debug", "0", FCVAR_CHEAT, "If enabled, XP screen will show dummy player slots" );
extern ConVar asw_debug_tooltips;

ExperienceBar::ExperienceBar(vgui::Panel *parent, const char *name) :
	vgui::EditablePanel( parent, name )
{
	m_flOldBarMin = -1.0f;
	m_iPlayerLevel = 0;
	m_nOldPlayerXP = -1;

	m_pPlayerNameLabel = new vgui::Label( this, "PlayerNameLabel", "" );
	m_pPlayerLevelLabel = new vgui::Label( this, "PlayerLevelLabel", "" );
	m_pExperienceCounter = new vgui::Label( this, "ExperienceCounter", "" );
	m_pLevelUpLabel = new vgui::Label( this, "LevelUpLabel", "#asw_level_up" );

	m_pLevelIcon = new vgui::ImagePanel( this, "LevelIcon" );
	m_pLevelIcon->SetShouldScaleImage( true );

	m_pExperienceBar = new StatsBar( this, "ExperienceBar" );
	m_pExperienceBar->UseExternalCounter( m_pExperienceCounter );
	m_pExperienceBar->SetShowMaxOnCounter( true );
	m_pExperienceBar->SetColors( Color( 255, 255, 255, 255 ), Color(66,142,192,255), Color( 255, 255, 255, 255), Color(65,74,96,255) );
	//m_pExperienceBar->m_bShowCumulativeTotal = true;
	for ( int i = 0; i < ASW_NUM_EXPERIENCE_LEVELS - 1; i++ )
	{
		m_pExperienceBar->AddMinMax( g_iLevelExperience[ i ], g_iLevelExperience[ i + 1 ] );
	}

	m_pExperienceBar->m_flBorder = 2.0f;

	vgui::ivgui()->AddTickSignal( GetVPanel() );
}

void ExperienceBar::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/ExperienceBar.res" );
	
	m_pLevelUpLabel->SetVisible( false );
}

void ExperienceBar::PerformLayout()
{
	BaseClass::PerformLayout();
	
}

void ExperienceBar::OnTick()
{
	BaseClass::OnTick();

	SetVisible( m_hPlayer.Get() || asw_xp_screen_debug.GetBool() );

	if ( ASWGameRules()->GetGameState() <= ASW_GS_BRIEFING )
	{
		if ( m_hPlayer.Get() )
		{
			int nXP = m_hPlayer->GetExperience();
			if ( nXP != m_nOldPlayerXP )
			{
				m_pExperienceBar->Init( nXP, nXP, 1.0, true, false );
				Msg( "Experience bar in briefing set xp to %d\n", nXP );
				m_nOldPlayerXP = nXP;

				m_iPlayerLevel = m_hPlayer->GetLevel();
				UpdateLevelLabel();
			}

			m_pPlayerNameLabel->SetText( m_hPlayer->GetPlayerName() );
		}
	}
	else
	{
		float flBarMin = m_pExperienceBar->GetBarMin();

		if ( m_flOldBarMin != -1 && m_flOldBarMin != flBarMin )		// bar min has changed - player has levelled up!
		{
			m_iPlayerLevel++;
			UpdateLevelLabel();

			m_pLevelUpLabel->SetVisible( true );
			SkillAnimPanel *pSkillAnim = dynamic_cast<SkillAnimPanel*>(GetClientMode()->GetViewport()->FindChildByName("SkillAnimPanel", true));
			if ( pSkillAnim )
			{
				pSkillAnim->AddParticlesAroundPanel( m_pPlayerLevelLabel );
			}
		}
		
		m_flOldBarMin = flBarMin;
	}
}

void ExperienceBar::InitFor( C_ASW_Player *pPlayer )
{
	m_hPlayer = pPlayer;
	if ( !pPlayer )
	{
		if ( !asw_xp_screen_debug.GetBool() )
		{
			SetVisible( false );
		}
		else
		{
			m_pPlayerNameLabel->SetText( "Player" );
			m_pPlayerLevelLabel->SetText( "Level 5" );
			m_pLevelIcon->SetImage( "swarm/SkillButtons/Leadership" );
			m_pExperienceBar->Init( 1200, 1500, 1500.0f / 4.0f, true, false );
			for ( int i = 0; i < ASW_NUM_EXPERIENCE_LEVELS - 1; i++ )
			{
				m_pExperienceBar->AddMinMax( g_iLevelExperience[ i ], g_iLevelExperience[ i + 1 ] );
			}
			m_pExperienceBar->SetStartCountingTime( gpGlobals->curtime + 15.0f );
		}
		return;
	}

	SetVisible( true );
	
	m_pPlayerNameLabel->SetText( pPlayer->GetPlayerName() );

	if ( ASWGameRules()->GetGameState() <= ASW_GS_BRIEFING )
	{
		m_iPlayerLevel = pPlayer->GetLevel();
		UpdateLevelLabel();	

		m_pExperienceBar->Init( pPlayer->GetExperience(), pPlayer->GetExperience(), 1.0f, true, false );
		Msg( "init xp bar to %d / %d.  pPlayer->GetLevel() = %d\n", pPlayer->GetExperience(), pPlayer->GetExperience(), pPlayer->GetLevel() );
	}
	else
	{
		m_iPlayerLevel = pPlayer->GetLevelBeforeDebrief();
		UpdateLevelLabel();
		

		int iEarnedXP = pPlayer->GetEarnedXP( ASW_XP_TOTAL );
		float flRate = (float) iEarnedXP / 3.0f;	// take 4 seconds to increase XP.  TODO: speed should depend on your current level, so earning more xp takes longer
		m_pExperienceBar->Init( pPlayer->GetExperienceBeforeDebrief(), pPlayer->GetExperienceBeforeDebrief() + iEarnedXP, flRate, true, false );
		Msg( "init xp bar to %d / %d.  pPlayer->GetLevelBeforeDebrief() = %d\n", pPlayer->GetExperienceBeforeDebrief(), pPlayer->GetExperienceBeforeDebrief() + iEarnedXP, pPlayer->GetLevelBeforeDebrief() );
		
		m_pExperienceBar->SetStartCountingTime( gpGlobals->curtime + 11.0f );
	}
}

void ExperienceBar::UpdateLevelLabel()
{
	wchar_t szLevelNum[16]=L"";
	_snwprintf( szLevelNum, ARRAYSIZE( szLevelNum ), L"%i", m_iPlayerLevel + 1 );  // levels start at 0 in code, but show from 1 in the UI

	wchar_t wzLevelLabel[64];
	g_pVGuiLocalize->ConstructString( wzLevelLabel, sizeof( wzLevelLabel ), g_pVGuiLocalize->Find( "#asw_experience_level" ), 1, szLevelNum );
	m_pPlayerLevelLabel->SetText( wzLevelLabel );

	m_pLevelIcon->SetImage( "swarm/SkillButtons/Leadership" );
}

// Small version ======================

ExperienceBarSmall::ExperienceBarSmall(vgui::Panel *parent, const char *name) :
	BaseClass( parent, name )
{
	m_pExperienceBar->m_flBorder = 0.0f;
}

void ExperienceBarSmall::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/ExperienceBarSmall.res" );

	m_pLevelUpLabel->SetVisible( false );
}