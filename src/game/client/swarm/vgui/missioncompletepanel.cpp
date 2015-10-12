#include "cbase.h"
#include "vgui_controls/ImagePanel.h"
#include "MissionCompletePanel.h"
#include "MissionCompleteStatsLine.h"
#include "vgui_controls/AnimationController.h"
#include "RestartMissionButton.h"
#include "ReturnCampaignMapButton.h"
#include "c_asw_player.h"
#include "asw_gamerules.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "vgui/isurface.h"
#include "BriefingTooltip.h"
#include "BriefingPropertySheet.h"
#include "MedalCollectionPanel.h"
#include "MissionStatsPanel.h"
#include "c_playerresource.h"
#include "controller_focus.h"
#include "vgui\BriefingStartButton.h"
#include "vgui\DebriefTextPage.h"
#include "vgui\MissionCompleteFrame.h"
#include "experience_report.h"
#include "stats_report.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

extern ConVar asw_unlock_all_weapons;

MissionCompletePanel::MissionCompletePanel(Panel *parent, const char *name, bool bSuccess) : vgui::EditablePanel(parent, name)
{	
	m_pResultImage = NULL;

	m_pFailAdvice = new vgui::Label( this, "FailAdvice", "" );
	m_pFailAdvice->SetMouseInputEnabled( false );

	m_pRestartButton = NULL;
	m_pCampaignMapButton = NULL;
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

	m_pFooter = new vgui::Panel( this, "Footer" );

	m_bSuccess = bSuccess;
	
	bool bUseTabs = true;
	vgui::Panel *pParent = m_pMainElements;
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/SwarmSchemeNew.res", "SwarmSchemeNew");

	if ( bUseTabs )
	{
		m_PropertySheet = new BriefingPropertySheet( m_pMainElements, "MissionCompleteSheet");
		m_PropertySheet->SetPos(0,0);
		m_PropertySheet->SetSize(ScreenWidth(), ScreenHeight());
		m_PropertySheet->SetVisible(true);
		if ( asw_unlock_all_weapons.GetInt() < 2 )
		{
			m_PropertySheet->SetShowTabs( false );
		}
		pParent = m_PropertySheet;		
	}

	// stats
	if ( asw_unlock_all_weapons.GetInt() >= 2 || ASWGameRules()->IsTutorialMap() )
	{
		m_pExperienceReport = NULL;
	}
	else
	{
		m_pExperienceReport = new CExperienceReport( pParent, "ExperienceReport" );
		m_pExperienceReport->Init();	// causes XP to be awarded
	}
	m_pStatsPanel = new StatsReport( pParent, "StatsReport" );
	
	// if we're showing the debrief text tab, we need a property sheet to be the parent of all this stuff
	if (bUseTabs)
	{
		m_PropertySheet->SetTabWidth(ScreenWidth()/5.0f);

		if ( asw_unlock_all_weapons.GetInt() < 2 && !ASWGameRules()->IsTutorialMap() )
		{
			Msg( "Adding experience report\n" );
			m_PropertySheet->AddPageCustomButton( m_pExperienceReport, "#asw_experience_report_tab", scheme );
			if ( GetControllerFocus() )
			{
				GetControllerFocus()->AddToFocusList( m_PropertySheet->GetTab( 0 ), false );
			}
		}

		m_PropertySheet->AddPageCustomButton( m_pStatsPanel, "#asw_stats_tab", scheme );
		if ( GetControllerFocus() )
		{
			GetControllerFocus()->AddToFocusList( m_PropertySheet->GetTab( asw_unlock_all_weapons.GetInt() < 2 && !ASWGameRules()->IsTutorialMap() ? 1 : 0 ), false );
		}

		if ( asw_unlock_all_weapons.GetInt() < 2 && !ASWGameRules()->IsTutorialMap() )
		{
			m_PropertySheet->SetActivePage( m_pExperienceReport );
		}
		else
		{
			m_PropertySheet->SetActivePage( m_pStatsPanel );
		}
	}
	else
	{
		m_pStatsPanel->SetBounds(0, ScreenHeight()*0.04f, ScreenWidth(), ScreenHeight());
	}

	// ready button
	m_pReadyButton = new BriefingStartButton( this, "ReadyButton", "#asw_button_start" );

	if ( asw_unlock_all_weapons.GetInt() < 2 && !ASWGameRules()->IsTutorialMap() )
	{
		m_pReadyButton->SetCustomCommand( "next", "#asw_button_next" );
	}

	m_pRestartButton = new RestartMissionButton( this, "RestartMissionButton", "#asw_button_restart" );		
	m_pRestartButton->SetAlpha(0);

	m_pCampaignMapButton = new ReturnCampaignMapButton( this, "CampaignMapButton", "#asw_button_retcamp" );
	m_pCampaignMapButton->SetAlpha(0);
						
	SetKeyBoardInputEnabled(false);	
	
	m_iStage = MCP_STAGE_INITIAL_DELAY;
	if (bSuccess)
		m_fNextStageTime = gpGlobals->curtime;
	else
		m_fNextStageTime = gpGlobals->curtime + 1.0f;

	if (!g_hBriefingTooltip.Get())
	{
		g_hBriefingTooltip = new BriefingTooltip(m_pMainElements, "BriefingTooltip");
		g_hBriefingTooltip->SetTooltip(this, "INIT", "INIT", 0, 0);	// have to do this, as the tooltip "jumps" for one frame when it's first drawn (this makes the jump happen while the briefing is fading in)
	}	

	m_pReadyButton->MoveToFront();
	m_pRestartButton->MoveToFront();
	m_pCampaignMapButton->MoveToFront();

	m_pTab[ 0 ] = new vgui::Button( this, "XPTab", "#asw_summary", this, "Tab0" );
	m_pTab[ 1 ] = new vgui::Button( this, "StatsTab", "#asw_stats_tab", this, "Tab1" );
	m_pTab[ 2 ] = NULL;

	SetAlpha(0);
}

MissionCompletePanel::~MissionCompletePanel()
{
	if (g_hBriefingTooltip.Get())
	{
		g_hBriefingTooltip->MarkForDeletion();
		g_hBriefingTooltip->SetVisible(false);
		g_hBriefingTooltip = NULL;
	}
}

void MissionCompletePanel::ShowImageAndPlaySound()
{
	// set up result image
	m_pResultImage = new vgui::ImagePanel(this, "MissionCompleteResultImage");
	m_pResultImage->SetShouldScaleImage( true );
	m_pResultImage->SetBounds( 0, 0, ScreenWidth() + 1, ScreenWidth() + 1 );

	if ( m_bSuccess )
	{
		m_pResultImage->SetImage( "swarm/MissionCompleteBackdrop" );
	}
	else
	{
		m_pResultImage->SetImage( "swarm/MissionFailedBackdrop" );
	}

	m_pResultImage->SetMouseInputEnabled( false );

	// set up fail advice
	if ( m_bSuccess )
	{
		m_pFailAdvice->SetText( "" );
	}
	else
	{
		m_pFailAdvice->SetText( ASWGameRules()->GetFailAdviceText() );
	}

	// play sound
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( pPlayer )
	{
		if ( m_bSuccess )
		{
			pPlayer->EmitSound( "Game.MissionWon" ); //"sound\\swarm\\gameeffects\\VictoryThemeNoSlow.wav");
		}
		else
		{
			pPlayer->EmitSound( "Game.MissionLost" );
		}
	}	

	vgui::GetAnimationController()->RunAnimationCommand(this, "alpha", 255, 0, 2.0f, vgui::AnimationController::INTERPOLATOR_LINEAR);	
	MissionCompleteFrame *pFrame = dynamic_cast<MissionCompleteFrame*>(GetParent());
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

	if ( m_pResultImage )
	{
		m_pResultImage->SetPos( 0, 0 );
		m_pResultImage->SetSize( width + 1, width + 1 );
	}

	if ( m_pFailAdvice )
	{
		int nTextPos = ScreenHeight() * ( 3.0f / 4.0f );
		m_pFailAdvice->SetBounds( 0, nTextPos, ScreenWidth(), 40 );
		m_pFailAdvice->SetContentAlignment( vgui::Label::a_center );
		m_pFailAdvice->SetFont( m_LargeFont );
		m_pFailAdvice->SetZPos( 5 );
	}
}

void MissionCompletePanel::Think()
{
	if (m_fNextStageTime!=0 && gpGlobals->curtime > m_fNextStageTime)
	{
		// go to next stage
		switch (m_iStage)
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
				vgui::GetAnimationController()->RunAnimationCommand( m_pResultImage, "alpha", 0, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR );
				vgui::GetAnimationController()->RunAnimationCommand( m_pFailAdvice, "alpha", 0, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR );
				m_fNextStageTime = gpGlobals->curtime + 2.0f;								
				m_pBackDrop->SetAlpha(255);

				// fade in all the main elements
				vgui::GetAnimationController()->RunAnimationCommand(m_pMainElements, "alpha", 255.0f, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);

				// create the restart button and fade it in
				vgui::GetAnimationController()->RunAnimationCommand(m_pRestartButton, "alpha", 255.0f, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);
				C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
				bool bLeader = (pPlayer && ASWGameResource() && (pPlayer == ASWGameResource()->GetLeader()));
				if (ASWGameRules() && ASWGameRules()->IsCampaignGame() && bLeader)
					vgui::GetAnimationController()->RunAnimationCommand(m_pCampaignMapButton, "alpha", 255.0f, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);				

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

	if ( asw_unlock_all_weapons.GetInt() < 2 && !ASWGameRules()->IsTutorialMap() )
	{
		if ( !m_pReadyButton->IsVisible() && m_pExperienceReport->m_bDoneAnimating ) 
		{
			m_pReadyButton->SetVisible( true );
			m_pTab[ 1 ]->SetVisible( true );
		}
	}
}

void MissionCompletePanel::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );

	if ( asw_unlock_all_weapons.GetInt() < 2 )
	{
		LoadControlSettings( "resource/UI/MissionCompletePanel.res" );
	}

	if ( !m_bSetAlpha )
	{
		SetAlpha( 0 );
		m_bSetAlpha = true;
	}

	m_LargeFont = scheme->GetFont( "DefaultLarge", IsProportional() );

	if ( m_pFailAdvice )
	{
		m_pFailAdvice->SetFgColor( scheme->GetColor( "LightBlue", Color( 128, 128, 255, 255 ) ) );
	}

	if ( asw_unlock_all_weapons.GetInt() < 2 && !ASWGameRules()->IsTutorialMap() )
	{
		m_pReadyButton->SetVisible( false );
		m_pTab[ 1 ]->SetVisible( false );
	}
	else
	{
		m_pTab[ 0 ]->SetVisible( false );
		m_pTab[ 1 ]->SetVisible( false );
	}
}

void MissionCompletePanel::OnCommand(const char* command)
{
	if ( !Q_stricmp( command, "Tab0" ) )
	{
		m_PropertySheet->SetActivePage( m_PropertySheet->GetPage( 0 ) );
	}
	else if ( !Q_stricmp( command, "Tab1" ) || !Q_stricmp( command, "next" ) )
	{
		m_PropertySheet->SetActivePage( m_PropertySheet->GetPage( 1 ) );
		m_pReadyButton->SetCustomCommand();	// Ok, now we can Ready
	}

	BaseClass::OnCommand(command);
}