#include "cbase.h"
#include "BriefingFrame.h"
#include "vgui\BriefingImagePanel.h"
#include "vgui\BriefingPropertySheet.h"
#include "vgui\MissionPanel.h"
#include "vgui\RosterPanel.h"
#include "vgui\BriefingStartButton.h"
#include "vgui\BriefingOptionsPanel.h"
#include "vgui\LoadoutPanel.h"
#include "c_asw_player.h"
#include "controller_focus.h"
#include <vgui_controls/Button.h>
#include "asw_hud_chat.h"
#include "FadeInPanel.h"
#include "iclientmode.h"
#include "vgui_controls/AnimationController.h"
#include "c_user_message_register.h"
#include "clientmode_asw.h"
#include "nb_main_panel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#ifdef _GAMECONSOLE
ConVar asw_new_briefing( "asw_new_briefing", "0", FCVAR_NONE, "Set to enable new briefing UI" );
#else
ConVar asw_new_briefing( "asw_new_briefing", "1", FCVAR_NONE, "Set to enable new briefing UI" );
#endif

BriefingFrame::BriefingFrame(Panel *parent, const char *panelName, bool showTaskbarIcon) :
	vgui::Frame(parent, panelName, showTaskbarIcon)
{
	vgui::HScheme scheme;
	if ( !asw_new_briefing.GetBool() )
	{
		scheme = vgui::scheme()->LoadSchemeFromFile("resource/SwarmScheme.res", "SwarmScheme");
	}
	else
	{
		scheme = vgui::scheme()->LoadSchemeFromFile("resource/SwarmSchemeNew.res", "SwarmSchemeNew");
	}
	SetScheme( scheme );
	
	SetSize( ScreenWidth() + 1, ScreenHeight() + 1 );
	SetTitle("Briefing", true );
	SetPos(0,0);
	SetMoveable(false);
	SetSizeable(false);
	SetMenuButtonVisible(false);
	SetMaximizeButtonVisible(false);
	SetMinimizeToSysTrayButtonVisible(false);
	SetCloseButtonVisible(false);
	SetTitleBarVisible(false);
	SetAlpha(0.3f);
	SetPaintBackgroundEnabled(false);

	// our backdrop image panel
	m_pBackdrop = new BriefingImagePanel( this, "BriefingBackdrop" );
	m_pBackdrop->SetVisible( true );	

	if ( asw_new_briefing.GetBool() )
	{
		m_pMainPanel = new CNB_Main_Panel( this, "MainPanel" );
		// make sure old elements are NULL
		m_pBriefingPropertySheet = NULL;
		m_pMissionPanel = NULL;
		m_pRosterPanel = NULL;
		m_pLoadoutPanel = NULL;
		m_pBriefingPropertySheet = NULL;
		m_pStartButton = NULL;
	}
	else
	{
		// our tabbed sheet
		m_pBriefingPropertySheet = new BriefingPropertySheet( m_pBackdrop, "BriefingSheet");
		m_pBriefingPropertySheet->SetPos(0,0);
		m_pBriefingPropertySheet->SetSize(ScreenWidth(), ScreenHeight());
		m_pBriefingPropertySheet->SetVisible(true);
			
		// create our mission panel
		m_pMissionPanel = new MissionPanel(m_pBriefingPropertySheet, "MissionPanel");

		// create roster panel
		m_pRosterPanel = new RosterPanel(m_pBriefingPropertySheet, "RosterPanel");
		m_pRosterPanel->SetASWPlayer(C_ASW_Player::GetLocalASWPlayer());
		
		// equip panel
		m_pLoadoutPanel = new LoadoutPanel(m_pBriefingPropertySheet, "LoadoutPanel");

		m_pOptionsPanel = new BriefingOptionsPanel(m_pBriefingPropertySheet, "OptionsPanel");

		m_pBriefingPropertySheet->SetTabWidth(ScreenWidth()/6.0f);
		m_pBriefingPropertySheet->AddPageCustomButton(m_pMissionPanel, "MISSION", scheme);
		m_pBriefingPropertySheet->AddPageCustomButton(m_pRosterPanel, "ROSTER", scheme);
		m_pBriefingPropertySheet->AddPageCustomButton(m_pLoadoutPanel, "EQUIP", scheme);
		//m_pBriefingPropertySheet->AddPageCustomButton(collection, "MEDALS", scheme);
		m_pBriefingPropertySheet->AddPageCustomButton(m_pOptionsPanel, "OPTIONS", scheme);	
		m_pBriefingPropertySheet->SetActivePage(m_pMissionPanel);

		if (GetControllerFocus())
			GetControllerFocus()->SetFocusPanel(m_pBriefingPropertySheet->GetTab(0), false);

		//start ready button
		m_pStartButton = new BriefingStartButton( m_pBackdrop, "BriefingStartButton", "#asw_button_start");

		m_pBriefingPropertySheet->EnableTabSounds();
	}

	RequestFocus();
	SetVisible(true);
	SetEnabled(true);
	// ASWTODO: this causes an assert, but without it, F1 doesn't work
	SetKeyBoardInputEnabled(false);
	SetZPos(200);
	SetAlpha(0);

	// clear the currently visible part of the chat
	CHudChat *pChat = GET_HUDELEMENT( CHudChat );
	if (pChat)
	{
		pChat->InsertBlankPage();
	}

	if (GetClientModeASW() && GetClientModeASW()->m_bSpectator)
	{
		Msg("BriefingFrame constructor calling cl_spectating\n");
		engine->ServerCmd("cl_spectating");
	}
}

BriefingFrame::~BriefingFrame()
{
	FadeInPanel *pFadeIn = dynamic_cast<FadeInPanel*>(GetClientMode()->GetViewport()->FindChildByName("FadeIn", true));
	if (pFadeIn)
	{
		pFadeIn->AllowFastRemove();
	}
}

void BriefingFrame::OnClose()
{
	BaseClass::OnClose();

	// make the fade out slower
	vgui::GetAnimationController()->RunAnimationCommand(this, "alpha", 0.0f, 0.0f, 1.0f, vgui::AnimationController::INTERPOLATOR_LINEAR);
}

void BriefingFrame::PerformLayout()
{
	SetSize( ScreenWidth() + 1, ScreenHeight() + 1 );
	SetPos(0,0);

	if ( m_pBriefingPropertySheet )
	{
		m_pBriefingPropertySheet->SetPos(0,0);
		m_pBriefingPropertySheet->SetSize(ScreenWidth(), ScreenHeight());

		m_pBriefingPropertySheet->SetTabWidth(ScreenWidth()/6.0f);
		m_pBriefingPropertySheet->InvalidateLayout(true);
		m_pBackdrop->InvalidateLayout(true);
		m_pMissionPanel->InvalidateLayout(true);
		m_pLoadoutPanel->InvalidateLayout(true);
		m_pRosterPanel->InvalidateLayout(true);
		m_pOptionsPanel->InvalidateLayout(true);

		m_pStartButton->MoveToFront();
		m_pStartButton->SetPos(ScreenWidth()*0.84, 0.01f*ScreenHeight());
		m_pStartButton->SetSize(ScreenWidth()*0.12, ScreenHeight()*0.04);
	}
}

BriefingPreLaunchPanel::BriefingPreLaunchPanel(Panel *parent, const char *panelName) : vgui::Panel(parent, panelName)
{
	m_fFadeAlpha = 0;
	SetBgColor(Color(0,0,0,m_fFadeAlpha));
}

void BriefingPreLaunchPanel::PerformLayout()
{
	BaseClass::PerformLayout();
	SetBounds(0, 0, ScreenWidth() + 1, ScreenHeight() + 1);
}

void BriefingPreLaunchPanel::OnThink()
{
	m_fFadeAlpha += (gpGlobals->frametime * 255.0f);	// 1 second fade out
	if (m_fFadeAlpha > 255.0f)
		m_fFadeAlpha = 255.0f;
	SetBgColor(Color(0,0,0,m_fFadeAlpha));
}

void BriefingPreLaunchPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetPaintBackgroundEnabled(true);
	SetPaintBackgroundType(0);
	SetBgColor(Color(0,0,0,m_fFadeAlpha));
}

extern vgui::DHANDLE<vgui::Frame> g_hBriefingFrame;