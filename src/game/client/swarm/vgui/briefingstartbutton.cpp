#include "cbase.h"
#include <KeyValues.h>
#include "BriefingStartButton.h"
#include "C_ASW_Player.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "asw_marine_profile.h"
#include "controller_focus.h"
#include "asw_gamerules.h"
#include "ForceReadyPanel.h"
#include "FullSquadDialog.h"
#include "BriefingDialog.h"
#include "clientmode_asw.h"
#define CASW_Equip_Req C_ASW_Equip_Req
#include "asw_equip_req.h"
#include <vgui_controls/ImagePanel.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

// This panel is the button in the top right corner of the briefing and debrief.
//  It has a bunch of different functionality depending on if you're in the briefing/debrief, single mission/campaign,
//  leader/not leader, tutorial/not tutorial.  It gets pretty confusing and should probably be split up.

using namespace vgui;

ConVar asw_full_squad_warning("asw_full_squad_warning", "1", FCVAR_ARCHIVE, "Warn player if he tries to start a mission without a full squad of marines.");
ConVar asw_skill_points_warning("asw_skill_points_warning", "1", FCVAR_ARCHIVE, "Warn player if he tries to start the game with skill points.");


BriefingStartButton::BriefingStartButton(Panel *parent, const char *panelName, const char *text) :
	ImageButton(parent, panelName, text)
{
	m_pReadyCheckBox = new ReadyCheckBox( this, "ReadyCheckBox" );
	m_bCanStart = false;
	m_bSkipFullSquadWarning = false;
	m_bSkipSkillPointsWarning = false;
	m_iTextNum = ST_START;
	SetButtonTexture("swarm/Briefing/ShadedButton");
	SetButtonOverTexture("swarm/Briefing/ShadedButton_over");	
	SetContentAlignment(vgui::Label::a_center);
	if (GetControllerFocus())
		GetControllerFocus()->AddToFocusList(this);

	m_szCustomCommand[ 0 ] = '\0';
}

BriefingStartButton::BriefingStartButton(Panel *parent, const char *panelName, const wchar_t *wszText) :
	ImageButton(parent, panelName, wszText)
{
	m_bCanStart = false;
	m_bSkipFullSquadWarning = false;
	m_bSkipSkillPointsWarning = false;
	m_iTextNum = ST_START;
	SetButtonTexture("swarm/Briefing/ShadedButton");
	SetButtonOverTexture("swarm/Briefing/ShadedButton_over");	
	SetContentAlignment(vgui::Label::a_center);
	if (GetControllerFocus())
		GetControllerFocus()->AddToFocusList(this);

	m_szCustomCommand[ 0 ] = '\0';
}


BriefingStartButton::~BriefingStartButton()
{
	if (GetControllerFocus())
		GetControllerFocus()->RemoveFromFocusList(this);
}

// ready/start button goes in the top right of the screen
void BriefingStartButton::PerformLayout()
{
	BaseClass::PerformLayout();
}

void BriefingStartButton::OnScreenSizeChanged(int iOldWide, int iOldTall)
{
	InvalidateLayout(true);
}

void BriefingStartButton::OnMouseReleased(MouseCode code)
{
	// why is this button get OnMouseReleased when the mouse isn't over it?
	if (!IsCursorOver() && !ASWInput()->ControllerModeActive())
		return;
	
	if (!IsFullyVisible())
		return;

	if ( code == MOUSE_LEFT )
	{
		ButtonClicked();
	}
}

void BriefingStartButton::ButtonClicked()
{
	if ( m_szCustomCommand[ 0 ] != '\0' )
	{
		if ( GetParent() )
		{
			GetParent()->OnCommand( m_szCustomCommand );
		}

		return;
	}

	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player || !ASWGameResource())
		return;

	// in the tutorial debrief, this button can always be clicked and will return the player to the main menu, with difficulty reset to normal
	if (ASWGameRules() && ASWGameRules()->GetGameState() >= ASW_GS_DEBRIEF && ASWGameRules()->IsTutorialMap() && ASWGameRules()->GetMissionSuccess())
	{
		engine->ClientCmd("skill 2; progress_enable; map_background swarmselectionscreen\n");
		return;
	}

	C_ASW_Game_Resource *pGameResource = ASWGameResource();

	// see if any of my marines have skill points to spend
	bool bHasSkillPoints = false;
	for ( int i=0; i<pGameResource->GetMaxMarineResources(); i++ )
	{
		C_ASW_Marine_Resource *pMR = pGameResource->GetMarineResource(i);
		if ( pMR && pMR->GetCommander() == player && pMR->GetProfile() && pGameResource->GetCampaignSave() )
		{
			if ( pGameResource->GetMarineSkill( pMR->GetProfile()->m_ProfileIndex, ASW_NUM_MARINE_SKILLS-1 ) > 0 )
			{
				bHasSkillPoints = true;
				break;
			}
		}
	}
	Msg("has=%d skip=%d warning=%d\n", bHasSkillPoints, m_bSkipSkillPointsWarning, asw_skill_points_warning.GetBool());
	if ( bHasSkillPoints && !m_bSkipSkillPointsWarning && asw_skill_points_warning.GetBool() && DoSkillPointsWarning() )
		return;

	// check for a tech
	if (ASWGameResource() && ASWGameResource()->GetLeader() == player)
	{
		if (ASWGameRules() && ASWGameRules()->GetGameState() < ASW_GS_DEBRIEF)
		{	
			if (ASWGameRules()->m_bMissionRequiresTech)	// in briefing
			{
				bool bTech = false;
				for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
				{
					C_ASW_Marine_Resource *pMR = pGameResource->GetMarineResource(i);
					if (pMR && pMR->GetProfile() && pMR->GetProfile()->CanHack())
						bTech = true;
				}
				if (!bTech)
				{
					// have the server print a message about needing a tech, so all can see
					engine->ClientCmd("cl_needtech");
					return;
				}
			}
			C_ASW_Equip_Req* pReq = C_ASW_Equip_Req::FindEquipReq();
			if (pReq)
			{
				if (pReq && !pReq->AreRequirementsMet())
				{
					// have the server print a message about needing equip, so all can see
					engine->ClientCmd("cl_needequip");
					return;
				}
			}
		}	
	}
	
	if (m_bCanStart)
	{
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );
		
		if (ASWGameRules() && ASWGameRules()->GetGameState() < ASW_GS_DEBRIEF)	// in briefing
		{
			if (ASWGameResource() && ASWGameResource()->GetLeader() == player)
			{
				if (!m_bSkipFullSquadWarning && asw_full_squad_warning.GetBool() && DoFullSquadWarning())
					return;
			}
			if (m_iTextNum == -1 && GetClientModeASW())	// spectating?
			{
				Msg("Briefing start button setting spectating flag\n");
				GetClientModeASW()->m_bSpectator = true;
			}
			player->StartReady();
		}
		else	// in debrief
		{
			if (ASWGameResource() && ASWGameResource()->GetLeader() == player)
			{
				if (ASWGameRules() && ASWGameRules()->IsCampaignGame() && ASWGameRules()->GetMissionSuccess())   // completed a campaign map
				{
					player->CampaignSaveAndShow();
				}
				else
				{
					player->RequestMissionRestart();
				}
				// request
			}
			else
			{
				// just make us ready
				player->StartReady();
			}				
		}		
	}
	else
	{
		// check for force ready
		if (ASWGameRules() && ASWGameRules()->GetGameState() < ASW_GS_DEBRIEF)	// in briefing
		{
			if (pGameResource->AtLeastOneMarine())
			{
				if (ASWGameResource() && ASWGameResource()->GetLeader() == player)
				{
					if (!m_bSkipFullSquadWarning && asw_full_squad_warning.GetBool() && DoFullSquadWarning())
						return;
				}
				// ForceReadyPanel* pForceReady = 
				engine->ClientCmd("cl_wants_start"); // notify other players that we're waiting on them
				new ForceReadyPanel(GetParent(), "ForceReady", "#asw_force_startm", ASW_FR_BRIEFING);
			}
		}	
		else	// debrief hitting the continue/restart button
		{
			if (ASWGameRules()->GetMissionSuccess() && ASWGameRules()->IsCampaignGame())
			{
				// ForceReadyPanel* pForceReady = 
				engine->ClientCmd("cl_wants_continue");	// notify other players that we're waiting on them
				new ForceReadyPanel(GetParent(), "ForceReady", "#asw_force_continuem", ASW_FR_CONTINUE);
			}
			else
			{
				// ForceReadyPanel* pForceReady = 
				engine->ClientCmd("cl_wants_restart"); // notify other players that we're waiting on them
				new ForceReadyPanel(GetParent(), "ForceReady", "#asw_force_restartm", ASW_FR_RESTART);
			}
		}		
		return;
	}
}

void BriefingStartButton::OnThink()
{
	BaseClass::OnThink();

	if ( m_szCustomCommand[ 0 ] != '\0' )
	{
		return;
	}

	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player)
		return;

	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	// in the tutorial debrief, this button can always be clicked and will return the player to the main menu
	if (ASWGameRules() && ASWGameRules()->GetGameState() >= ASW_GS_DEBRIEF && ASWGameRules()->IsTutorialMap() && ASWGameRules()->GetMissionSuccess())
	{
		SetButtonEnabled(true);
		MoveToFront();
		SetTextNum( ST_FINISH );
		return;
	}

	bool bLeader = (player == pGameResource->GetLeader());	
	bool bAtLeastOneMarine = (ASWGameRules() && ASWGameRules()->GetGameState() >= ASW_GS_DEBRIEF	// skip 1 marine req if we're in debrief
									|| pGameResource->AtLeastOneMarine());
		
	if (bLeader)		// if I'm the leader, highlight the button as soon as one marine is selected
	{
		m_bCanStart = bAtLeastOneMarine && pGameResource->AreAllOtherPlayersReady(player->entindex());
		// check for tech req.
		if (ASWGameRules() && ASWGameRules()->GetGameState() < ASW_GS_DEBRIEF)			
		{	
			if (ASWGameRules()->m_bMissionRequiresTech)
			{
				bool bTech = false;
				for (int i=0;i<pGameResource->GetMaxMarineResources();i++)
				{
					C_ASW_Marine_Resource *pMR = pGameResource->GetMarineResource(i);
					if (pMR && pMR->GetProfile() && pMR->GetProfile()->CanHack())
						bTech = true;
				}
				if (!bTech)
				{
					m_bCanStart = false;
				}
			}

			C_ASW_Equip_Req* pReq = C_ASW_Equip_Req::FindEquipReq();
			if (pReq)
			{
				if (pReq && !pReq->AreRequirementsMet())
				{
					m_bCanStart = false;
				}
			}
		}

		if (m_bCanStart)
		{
			SetButtonEnabled(true);
		}
		else
		{
			SetButtonEnabled(false);
		}		
		if (ASWGameRules() && ASWGameRules()->GetGameState() < ASW_GS_DEBRIEF)
			SetTextNum( ST_START );
		else
		{
			if (ASWGameRules() && ASWGameRules()->IsCampaignGame() && ASWGameRules()->GetMissionSuccess())
				SetTextNum( ST_CONTINUE ); 
			else
				SetTextNum( ST_RESTART );
		}
	}
	else
	{
		if (pGameResource->IsPlayerReady(player))
		{
			SetCurrentTextColor(Color(255,255,255,255));
		}
		else
		{
			SetCurrentTextColor(Color(128,128,128,255));
		}
		// can always set ourselves ready if we need to
		m_bCanStart = true;
		SetButtonEnabled(true);
		if (pGameResource->GetNumMarines(player) <= 0 && ASWGameRules() && ASWGameRules()->GetGameState() <= ASW_GS_BRIEFING)
		{
			SetTextNum( ST_SPECTATE );
		}
		else
		{
			SetTextNum( ST_READY );
		}
	}
}

void BriefingStartButton::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
}

void BriefingStartButton::SetTextNum( StartButtonText_t text )
{
	if ( m_iTextNum != text )
	{
		m_iTextNum = text ;
		switch ( m_iTextNum )
		{
			case ST_SPECTATE: SetText("#asw_button_spectate"); break;
			case ST_READY: SetText("#asw_button_ready"); break;
			case ST_START: SetText("#asw_button_start"); break;
			case ST_CONTINUE: SetText("#asw_button_continue"); break;
			case ST_RESTART: SetText("#asw_button_restart"); break;
			case ST_FINISH: SetText("#asw_button_finish"); break;
			default: break;
		}
	}
}

bool BriefingStartButton::DoFullSquadWarning()
{
	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player)
		return false;

	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if (!pGameResource)
		return false;

	bool bLeader = (player == pGameResource->GetLeader());
	if (!bLeader)
		return false;

	if (pGameResource->GetNumMarineResources() >= 4)
		return false;

	new FullSquadDialog(GetParent(), this, "FullSquadDialog", "#asw_squad_not_full",
		"#asw_start_anyway", "#asw_cancel");

	return true;
}

bool BriefingStartButton::DoSkillPointsWarning()
{
	Msg("DoSkillPointsWarning\n" );
	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player)
		return false;

	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if (!pGameResource)
		return false;

	BriefingDialog* pSkillWarning = new BriefingDialog(GetParent(), "SkillToSpendDialog", "#asw_skill_to_spend",
		"#asw_start_anyway", "#asw_button_cancel", NULL );
	pSkillWarning->AddActionSignalTarget( this );
	return true;
}

// respond to messages from the skill warning BriefingDialog
void BriefingStartButton::OnCommand(char const* command)
{
	Msg("BriefingStartButton got command: %s\n", command);
	if (!strcmp(command, "CancelButton"))
	{
		return;
	}
	else if (!strcmp(command, "OkayButton"))
	{
		// player doesn't care about not having enough marines, turn this warning off and click the start button for him
		m_bSkipSkillPointsWarning = true;
		ButtonClicked();
		return;
	}
	BaseClass::OnCommand(command);
}

void BriefingStartButton::SetCustomCommand( const char *pchCommand, const char *pchText )
{
	if ( !pchCommand || pchCommand[ 0 ] == '\0' )
	{
		m_szCustomCommand[ 0 ] = '\0';
		return;
	}

	Q_strncpy( m_szCustomCommand, pchCommand, sizeof( m_szCustomCommand ) );

	if ( pchText && pchText[ 0 ] != '\0' )
	{
		SetText( pchText );
	}
}

// A checkbox placed to side to better communicate ready stats

ReadyCheckBox::ReadyCheckBox( vgui::Panel *parent, const char *szPanelName ) : vgui::Panel( parent, szPanelName )
{
	SetMouseInputEnabled( false );
	m_pCheckImage = new vgui::ImagePanel( this, "ReadyCheckImage" );
	m_pCheckImage->SetShouldScaleImage( true );

	m_bReady = false;
}

ReadyCheckBox::~ReadyCheckBox()
{

}

void ReadyCheckBox::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	if ( m_bReady )
	{
		m_pCheckImage->SetImage( "swarm/HUD/TickBoxTicked" );
	}
	else
	{
		m_pCheckImage->SetImage( "swarm/HUD/TickBoxEmpty" );
	}
}

void ReadyCheckBox::OnThink()
{
	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if ( player && ASWGameResource() && ASWGameResource()->GetLeader() != player)
	{
		C_ASW_Game_Resource *pGameResource = ASWGameResource();
		m_pCheckImage->SetVisible( true );

		bool bReady = pGameResource->IsPlayerReady(player);
		if ( bReady != m_bReady )
		{
			m_bReady = bReady;
			if ( m_bReady )
			{
				m_pCheckImage->SetImage( "swarm/HUD/TickBoxTicked" );
			}
			else
			{
				m_pCheckImage->SetImage( "swarm/HUD/TickBoxEmpty" );
			}
		}
		return;
	}
	m_pCheckImage->SetVisible( false );
}

void ReadyCheckBox::PerformLayout()
{
	BaseClass::PerformLayout();

	int tick_size = 16.0f * (ScreenHeight() / 768.0f);

	SetPos( tick_size * 0.2f, tick_size * 0.2f );
	SetSize( tick_size, tick_size );
	m_pCheckImage->SetBounds( 0, 0, tick_size, tick_size );
}