#include "cbase.h"

#include "nb_main_panel.h"
#include "vgui_controls/Label.h"
#include "vgui_controls/Button.h"
#include "vgui_controls/Panel.h"
#include "vgui_controls/ImagePanel.h"
#include "nb_lobby_tooltip.h"
#include "nb_lobby_row.h"
#include "nb_lobby_row_small.h"
#include "nb_select_marine_panel.h"
#include "nb_select_weapon_panel.h"
#include "asw_briefing.h"
#include <vgui/ILocalize.h>
#include "asw_marine_profile.h"
#include "ForceReadyPanel.h"
#include "asw_gamerules.h"
#include "KeyValues.h"
#include "nb_mission_summary.h"
#include "nb_mission_panel.h"
#include "nb_mission_options.h"
#include "nb_spend_skill_points.h"
// test
#include "nb_select_mission_panel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CNB_Main_Panel::CNB_Main_Panel( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	// == MANAGED_MEMBER_CREATION_START: Do not edit by hand ==
	m_pTitle = new vgui::Label( this, "Title", "" );
	m_pLeaderLabel = new vgui::Label( this, "LeaderLabel", "" );
	m_pTopBar = new vgui::Panel( this, "TopBar" );
	m_pTopBarLine = new vgui::Panel( this, "TopBarLine" );
	m_pBottomBar = new vgui::Panel( this, "BottomBar" );
	m_pBottomBarLine = new vgui::Panel( this, "BottomBarLine" );
	m_pReadyButton = new vgui::Button( this, "ReadyButton", "", this, "ReadyButton" );
	m_pOptionsButton = new vgui::Button( this, "OptionsButton", "", this, "OptionsButton" );
	m_pReadyCheckImage = new vgui::ImagePanel( this, "ReadyCheckImage" );
	m_pLobbyRow0 = new CNB_Lobby_Row( this, "LobbyRow0" );
	m_pLobbyRow1 = new CNB_Lobby_Row_Small( this, "LobbyRow1" );
	m_pLobbyRow2 = new CNB_Lobby_Row_Small( this, "LobbyRow2" );
	m_pLobbyRow3 = new CNB_Lobby_Row_Small( this, "LobbyRow3" );
	m_pLobbyTooltip = new CNB_Lobby_Tooltip( this, "LobbyTooltip" );
	m_pMissionSummary = new CNB_Mission_Summary( this, "MissionSummary" );
	// == MANAGED_MEMBER_CREATION_END ==

	m_pLobbyRow1->m_nLobbySlot = 1;
	m_pLobbyRow2->m_nLobbySlot = 2;
	m_pLobbyRow3->m_nLobbySlot = 3;
	m_bLocalLeader = false;
}

CNB_Main_Panel::~CNB_Main_Panel()
{

}

void CNB_Main_Panel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	
	LoadControlSettings( "resource/ui/nb_main_panel.res" );
}

void CNB_Main_Panel::PerformLayout()
{
	BaseClass::PerformLayout();
}

void CNB_Main_Panel::OnThink()
{
	BaseClass::OnThink();

	const char *pszLeaderName = Briefing()->GetLeaderName();
	if ( pszLeaderName )
	{
		m_pLeaderLabel->SetVisible( true );

		wchar_t wszPlayerName[32];
		g_pVGuiLocalize->ConvertANSIToUnicode( pszLeaderName, wszPlayerName, sizeof(wszPlayerName));

		wchar_t wszBuffer[128];
		g_pVGuiLocalize->ConstructString( wszBuffer, sizeof(wszBuffer), g_pVGuiLocalize->Find( "#nb_leader" ), 1, wszPlayerName );

		m_pLeaderLabel->SetText( wszBuffer );
	}
	else
	{
		m_pLeaderLabel->SetVisible( false );
	}

	if ( !m_hSubScreen.Get() )
	{
		m_pLobbyRow0->CheckTooltip( m_pLobbyTooltip );
		m_pLobbyRow1->CheckTooltip( m_pLobbyTooltip );
		m_pLobbyRow2->CheckTooltip( m_pLobbyTooltip );
		m_pLobbyRow3->CheckTooltip( m_pLobbyTooltip );	
	}

	bool bLocalLeader = Briefing()->IsLocalPlayerLeader();
	if ( bLocalLeader != m_bLocalLeader )
	{
		if ( bLocalLeader )
		{
			m_pReadyButton->SetText( "#nb_start_mission" );
			m_pReadyCheckImage->SetVisible( false );
		}
		else
		{
			m_pReadyButton->SetText( "#nb_ready" );
			m_pReadyCheckImage->SetVisible( true );
		}
		m_bLocalLeader = bLocalLeader;
	}

	if ( !m_bLocalLeader )
	{
		if ( Briefing()->GetCommanderReady( 0 ) )
		{
			m_pReadyCheckImage->SetImage( "swarm/HUD/TickBoxTicked" );
		}
		else
		{
			m_pReadyCheckImage->SetImage( "swarm/HUD/TickBoxEmpty" );
		}
	}
}

void CNB_Main_Panel::ChangeMarine( int nLobbySlot )
{
	if ( !Briefing()->IsLobbySlotLocal( nLobbySlot ) )
		return;

	if ( m_hSubScreen.Get() )
	{
		m_hSubScreen->MarkForDeletion();
	}

	CNB_Select_Marine_Panel *pMarinePanel = new CNB_Select_Marine_Panel( this, "Select_Marine_Panel" );
	CASW_Marine_Profile *pProfile = Briefing()->GetMarineProfile( nLobbySlot );
	pMarinePanel->m_nInitialProfileIndex = pProfile ? pProfile->m_ProfileIndex : -1;
	pMarinePanel->InitMarineList();
	pMarinePanel->MoveToFront();
	if ( Briefing()->GetMaxPlayers() == 1 )
	{
		pMarinePanel->m_nPreferredLobbySlot = nLobbySlot;
	}

	m_hSubScreen = pMarinePanel;
}

void CNB_Main_Panel::ChangeWeapon( int nLobbySlot, int nInventorySlot )
{
	if ( !Briefing()->IsLobbySlotLocal( nLobbySlot ) )
		return;

	if ( m_hSubScreen.Get() )
	{
		m_hSubScreen->MarkForDeletion();
	}

	CASW_Marine_Profile *pProfile = Briefing()->GetMarineProfile( nLobbySlot );
	if ( !pProfile )
		return;

	int nProfileIndex = pProfile->m_ProfileIndex;
	if ( nProfileIndex == -1 )
		return;
	
	//CNB_Select_Mission_Panel *pWeaponPanel = new CNB_Select_Mission_Panel( this, "Select_Mission_Panel" );
	CNB_Select_Weapon_Panel *pWeaponPanel = new CNB_Select_Weapon_Panel( this, "Select_Weapon_Panel" );	
	pWeaponPanel->SelectWeapon( nProfileIndex, nInventorySlot );
	pWeaponPanel->InitWeaponList();
	pWeaponPanel->MoveToFront();

	m_hSubScreen = pWeaponPanel;
}

void CNB_Main_Panel::SpendSkillPointsOnMarine( int nProfileIndex )
{
	if ( m_hSubScreen.Get() )
	{
		m_hSubScreen->MarkForDeletion();
	}

	CNB_Spend_Skill_Points *pPanel = new CNB_Spend_Skill_Points( this, "Spend_Skill_Points" );
	pPanel->m_nProfileIndex = nProfileIndex;
	pPanel->Init();
	pPanel->MoveToFront();

	m_hSubScreen = pPanel;
}

void CNB_Main_Panel::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "ReadyButton" ) )
	{
		if ( m_bLocalLeader )
		{
			if ( Briefing()->CheckMissionRequirements() )
			{
				if ( Briefing()->AreOtherPlayersReady() )
				{
					Briefing()->StartMission();
				}
				else
				{
					// force other players to be ready?
					engine->ClientCmd("cl_wants_start"); // notify other players that we're waiting on them
					new ForceReadyPanel( GetParent(), "ForceReady", "#asw_force_startm", ASW_FR_BRIEFING );		// TODO: this breaks the IBriefing abstraction, fix it if we need that
				}
			}
		}
		else
		{
			Briefing()->ToggleLocalPlayerReady();
		}
	}
	else if ( !Q_stricmp( command, "OptionsButton" ) )
	{
		ShowMissionOptions();
	}
	BaseClass::OnCommand( command );
}



void CNB_Main_Panel::ShowMissionDetails()
{
	if ( m_hSubScreen.Get() )
	{
		m_hSubScreen->MarkForDeletion();
	}

	CNB_Mission_Panel *pPanel = new CNB_Mission_Panel( this, "MissionPanel" );
	pPanel->MoveToFront();

	m_hSubScreen = pPanel;
}

void CNB_Main_Panel::ShowMissionOptions()
{
	if ( m_hSubScreen.Get() )
	{
		m_hSubScreen->MarkForDeletion();
	}

	CNB_Mission_Options *pPanel = new CNB_Mission_Options( this, "MissionOptions" );
	pPanel->MoveToFront();

	m_hSubScreen = pPanel;
}