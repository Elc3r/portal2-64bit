#include "cbase.h"
#include "MissionCompletePanel.h"
#include "vgui_controls/AnimationController.h"
#include "c_asw_player.h"
#include "asw_gamerules.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "vgui/isurface.h"
#include "vgui\ChatEchoPanel.h"
#include "BriefingTooltip.h"
#include "BriefingPropertySheet.h"
#include "MedalCollectionPanel.h"
#include "loot_stats_panel.h"
#include "c_playerresource.h"
#include "controller_focus.h"
#include "vprof.h"
#include "vgui\DebriefTextPage.h"
#include "vgui\MissionCompleteFrame.h"
#include "vgui\MissionGridPanel.h"
#include "experience_report.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>


using namespace vgui;


extern ConVar asw_persistent_marines;


MissionCompletePanel *g_pMissionCompletePanel = NULL;


MissionCompletePanel::MissionCompletePanel(Panel *parent, const char *name, bool bSuccess) : vgui::Panel(parent, name)
{
	VPROF("MissionCompletePanel ctor");

	g_pMissionCompletePanel = this;

	m_pResultImage = NULL;
	m_PropertySheet = NULL;
	m_bSetAlpha = false;

	m_pMainElements = new vgui::Panel(this, "MainElements");

	m_pBackDrop = new vgui::ImagePanel(m_pMainElements, "MissionCompleteBackdropImage");
	int i = random->RandomInt(0, 1);
	switch (i)
	{
		case 0:	m_pBackDrop->SetImage("swarm/BriefingPlant"); break;
		default:
		case 1:	m_pBackDrop->SetImage("swarm/BriefingReactor"); break;
	}
	m_pBackDrop->SetShouldScaleImage(true);
	m_pBackDrop->SetAlpha(0);
	m_pBackDrop->SetKeyBoardInputEnabled(false);
	m_pBackDrop->SetMouseInputEnabled(false);

	m_bSuccess = bSuccess;

	vgui::Panel *pParent = m_pMainElements;
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");

	m_PropertySheet = new BriefingPropertySheet( m_pMainElements, "MissionCompleteSheet");
	m_PropertySheet->SetShowTabs( false );
	m_PropertySheet->SetPos(0,0);
	m_PropertySheet->SetSize(ScreenWidth(), ScreenHeight());
	m_PropertySheet->SetVisible(true);
	pParent = m_PropertySheet;

	m_pExperienceReport = new ExperienceReport( pParent, "ExperienceReport" );

	// stats
	m_pStatsPanel = new LootStatsPanel(pParent, "MissionStatsPanel");
	
	// if we're showing the debrief text tab, we need a property sheet to be the parent of all this stuff
	m_PropertySheet->SetTabWidth(ScreenWidth()/5.0f);
	m_pExperienceReport->AddPageCustomButton( m_pExperienceReport, "#asw_experience_report_tab", scheme );
	m_PropertySheet->AddPageCustomButton( m_pStatsPanel, "#asw_stats_tab", scheme );	

	if ( asw_persistent_marines.GetBool() )
	{
		MissionGridPanel *missiongrid = new MissionGridPanel( m_PropertySheet, "MissionGridPanel" );

		if ( missiongrid )
		{
			missiongrid->ShowPrevButton( false );
			m_PropertySheet->AddPageCustomButton( missiongrid, "#asw_mission_grid", scheme);
		}
	}

	m_PropertySheet->SetActivePage( m_pStatsPanel );

	if (GetControllerFocus())
	{
		GetControllerFocus()->AddToFocusList(m_PropertySheet->GetTab(0), false);
		GetControllerFocus()->AddToFocusList(m_PropertySheet->GetTab(1), false);
	}
					
	SetKeyBoardInputEnabled(false);

	m_pChatEcho = new ChatEchoPanel(m_pMainElements, "ChatEchoPanel");	
	
	m_iStage = MCP_STAGE_INITIAL_DELAY;
	m_fNextStageTime = gpGlobals->curtime;

	if (!g_hBriefingTooltip.Get())
	{
		g_hBriefingTooltip = new BriefingTooltip(m_pMainElements, "BriefingTooltip");
		g_hBriefingTooltip->SetTooltip(this, "INIT", "INIT", 0, 0);	// have to do this, as the tooltip "jumps" for one frame when it's first drawn (this makes the jump happen while the briefing is fading in)
	}	
	
	SetAlpha(0);
}

MissionCompletePanel::~MissionCompletePanel()
{
	g_pMissionCompletePanel = NULL;

	if (g_hBriefingTooltip.Get())
	{
		g_hBriefingTooltip->MarkForDeletion();
		g_hBriefingTooltip->SetVisible(false);
		g_hBriefingTooltip = NULL;
	}
}

void MissionCompletePanel::ShowImageAndPlaySound()
{			
	m_pResultImage = new vgui::ImagePanel( this, "MissionCompleteResultImage" );
	m_pResultImage->SetShouldScaleImage( true );
	m_pResultImage->SetBounds( 0, 0, ScreenWidth() + 1, ScreenWidth() + 1 );

	if ( m_bSuccess )
		m_pResultImage->SetImage( "swarm/MissionCompleteBackdrop" );
	else
		m_pResultImage->SetImage( "swarm/MissionFailedBackdrop" );

	m_pResultImage->SetMouseInputEnabled( false );
	// play sound
	
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( pPlayer )
	{
		if ( m_bSuccess )
			pPlayer->EmitSound( "Game.MissionWon" ); //"sound\\swarm\\gameeffects\\VictoryThemeNoSlow.wav");
		else
			pPlayer->EmitSound( "Game.MissionLost" );
	}	

	vgui::GetAnimationController()->RunAnimationCommand(this, "alpha", 255, 0, 2.0f, vgui::AnimationController::INTERPOLATOR_LINEAR);	
	MissionCompleteFrame *pFrame = dynamic_cast<MissionCompleteFrame*>( GetParent() );
	if ( pFrame )
	{
		pFrame->m_bFadeInBackground = true;
	}
	m_pMainElements->SetAlpha(0);	// hide everything else for now

	InvalidateLayout();

	m_iStage = MCP_STAGE_FAILSUCCESS;
	m_fNextStageTime = gpGlobals->curtime + 6.0f;
}

void MissionCompletePanel::PerformLayout()
{
	int width = ScreenWidth();
	int height = ScreenHeight();
	SetPos(0,0);	
	SetSize(width + 1, height + 1);
	//Msg("mcp %d,%d\n", width+1, height+1);

	m_pBackDrop->SetBounds(0,0, ScreenWidth()+1, ScreenWidth()+1);
	m_pMainElements->SetBounds(0, 0, GetWide(), GetTall());

	if (m_pResultImage)
	{
		m_pResultImage->SetPos(0,0);
		m_pResultImage->SetSize(width + 1, width + 1);
		//Msg("m_pResultImage %d\n", width+1);
	}

	if (m_pChatEcho)
	{
		m_pChatEcho->SetPos(width * 0.22f, height * 0.87f);
		m_pChatEcho->InvalidateLayout(true);
	}	
}

void MissionCompletePanel::Think()
{
	if ( m_fNextStageTime != 0 && gpGlobals->curtime > m_fNextStageTime )
	{
		// go to next stage
		switch ( m_iStage )
		{
			case MCP_STAGE_INITIAL_DELAY:
			{
				ShowImageAndPlaySound();
				m_iStage = MCP_STAGE_FAILSUCCESS;
				break;
			}
			case MCP_STAGE_FAILSUCCESS:
			{ 
				// fade out the fail or success image
				m_iStage = MCP_STAGE_FAILSUCCESS_FADE;
				float fDuration = 1.0f;
				vgui::GetAnimationController()->RunAnimationCommand(m_pResultImage, "alpha", 0, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);
				m_fNextStageTime = gpGlobals->curtime + 2.0f;								
				m_pBackDrop->SetAlpha(255);

				// fade in all the main elements
				vgui::GetAnimationController()->RunAnimationCommand(m_pMainElements, "alpha", 255.0f, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);

				//m_pStatsPanel->ShowStats(m_bSuccess);				
				if (ASWGameRules() && ASWGameRules()->GetMissionSuccess())	// show debrief?
					vgui::GetAnimationController()->RunAnimationCommand(m_PropertySheet, "alpha", 255.0f, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);
				
				break;
			}
			case MCP_STAGE_FAILSUCCESS_FADE:
			{
				m_iStage = MCP_STAGE_STATS;
				m_fNextStageTime = 0;
				break;
			}
		};
	}
}

void MissionCompletePanel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );

	if (!m_bSetAlpha)
	{
		SetAlpha(0);
		m_bSetAlpha = true;
	}
	m_LargeFont = scheme->GetFont("DefaultLarge", false);
}

CON_COMMAND_F( asw_reset_loot_stats, "Run the loot stats screen again for itereative testing!", FCVAR_CHEAT )
{
	if ( !g_pMissionCompletePanel )
		return;

	if ( !g_pMissionCompletePanel->m_pStatsPanel )
		return;

	g_pMissionCompletePanel->m_PropertySheet->DeletePage( g_pMissionCompletePanel->m_pStatsPanel );
	g_pMissionCompletePanel->m_pStatsPanel->MarkForDeletion();

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	g_pMissionCompletePanel->m_pStatsPanel = new LootStatsPanel(g_pMissionCompletePanel->m_PropertySheet, "MissionStatsPanel");
	g_pMissionCompletePanel->m_PropertySheet->AddPageCustomButton( g_pMissionCompletePanel->m_pStatsPanel, "#asw_stats_tab", scheme );
	g_pMissionCompletePanel->m_PropertySheet->SetActivePage( g_pMissionCompletePanel->m_pStatsPanel );

	g_pMissionCompletePanel->m_iStage = MissionCompletePanel::MCP_STAGE_INITIAL_DELAY;
	g_pMissionCompletePanel->m_fNextStageTime = gpGlobals->curtime;
}