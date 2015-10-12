#include "cbase.h"
#include "BriefingFrame.h"
#include "vgui\BriefingImagePanel.h"
#include "vgui\BriefingPropertySheet.h"
#include "vgui\MissionPanel.h"
#include "vgui\BriefingStartButton.h"
#include "vgui\BriefingOptionsPanel.h"
#include "MarineAttributesPanel.h"
#include "PersistentLoadoutPanel.h"
#include "SelectSuitPanel.h"
#include "c_asw_player.h"
#include "controller_focus.h"
#include <vgui_controls/Button.h>
#include "asw_hud_chat.h"
#include "FadeInPanel.h"
#include "iclientmode.h"
#include "vgui_controls/AnimationController.h"
#include "c_user_message_register.h"
#include "clientmode_asw.h"
#include "steam_connection_warning_panel.h"
#include "SkillAnimPanel.h"
#include "asw_persistent_marines.h"
#include "asw_vgui_force_ready_timer.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_persistent_marines;
ConVar asw_briefing_style( "asw_briefing_style", "0", FCVAR_NONE, "0 = regular, 1 = concept art style" );

BriefingFrame::BriefingFrame(Panel *parent, const char *panelName, bool showTaskbarIcon) :
	vgui::Frame(parent, panelName, showTaskbarIcon)
{
	vgui::HScheme scheme = ( asw_briefing_style.GetInt() == 1 ) ? vgui::scheme()->LoadSchemeFromFile( "resource/swarm/ConceptScheme.res", "SwarmScheme" )
															  : vgui::scheme()->LoadSchemeFromFile( "resource/swarm/SwarmScheme.res", "SwarmScheme" );
	SetScheme(scheme);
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

	// our tabbed sheet
	m_pBriefingPropertySheet = new BriefingPropertySheet( m_pBackdrop, "BriefingSheet" );
	m_pBriefingPropertySheet->SetShowTabs( false );
	m_pBriefingPropertySheet->SetPos(0,0);
	m_pBriefingPropertySheet->SetSize(ScreenWidth(), ScreenHeight());
	m_pBriefingPropertySheet->SetVisible(true);
		
	// create our mission panel
	//m_pMissionPanel = new MissionPanel(m_pBriefingPropertySheet, "MissionPanel");
	m_pMissionPanel = NULL;

	// create roster panel
	//
	m_pSelectSuitPanel = NULL;
	
	// equip panel
	if ( asw_persistent_marines.GetBool() )
	{
		//m_pSelectSuitPanel = new SelectSuitPanel( m_pBriefingPropertySheet, "SelectSuitPanel" );
		m_pAttributesPanel = new MarineAttributesPanel( m_pBriefingPropertySheet, "MarineAttributesPanel" );
		m_pPersistentLoadoutPanel = new PersistentLoadoutPanel( m_pBriefingPropertySheet, "PersistentLoadoutPanel" );
	}
	else
	{
		m_pPersistentLoadoutPanel = NULL;
		m_pSelectSuitPanel = NULL;
		m_pAttributesPanel = NULL;
	}

	//m_pOptionsPanel = new BriefingOptionsPanel( m_pBriefingPropertySheet, "OptionsPanel" );
	m_pOptionsPanel = NULL;

	m_pBriefingPropertySheet->SetTabWidth( ScreenWidth()/6.0f );
	//m_pBriefingPropertySheet->AddPageCustomButton( m_pMissionPanel, "MISSION", scheme );
	if ( m_pSelectSuitPanel )
	{
		m_pBriefingPropertySheet->AddPageCustomButton( m_pSelectSuitPanel, "SUIT", scheme );
	}
	if ( m_pAttributesPanel )
	{
		m_pBriefingPropertySheet->AddPageCustomButton( m_pAttributesPanel, "ATTRIBUTES", scheme );
	}
	if ( m_pPersistentLoadoutPanel )
	{
		m_pBriefingPropertySheet->AddPageCustomButton( m_pPersistentLoadoutPanel, "EQUIP", scheme);
	}
	if ( m_pOptionsPanel )
	{
		m_pBriefingPropertySheet->AddPageCustomButton(m_pOptionsPanel, "OPTIONS", scheme);	
	}
	m_pBriefingPropertySheet->m_bFinishedAddingPages = true;
	if ( m_pSelectSuitPanel )
	{
		m_pBriefingPropertySheet->SetActivePage( m_pSelectSuitPanel );
	}
	else if ( m_pAttributesPanel )
	{
		m_pBriefingPropertySheet->SetActivePage( m_pAttributesPanel );
	}

	new CSteam_Connection_Warning_Panel( this );

	if (GetControllerFocus())
	{
		if ( m_pSelectSuitPanel )
		{
			GetControllerFocus()->SetFocusPanel( m_pSelectSuitPanel, false);
		}
		else if ( m_pAttributesPanel )
		{
			GetControllerFocus()->SetFocusPanel( m_pAttributesPanel, false);
		}
	}

	m_pSkillAnimPanel = new SkillAnimPanel( this, "SkillAnimPanel" );
	m_pSkillAnimPanel->SetZPos( 200 );
	m_pSkillAnimPanel->SetMouseInputEnabled( false );

	//start ready button
	//m_pStartButton = new BriefingStartButton( m_pBackdrop, "BriefingStartButton", "#asw_button_start");
	m_pStartButton = NULL;

	m_pForceReadyTimer = new CASW_VGUI_Force_Ready_Timer( this, "ForceReadyTimer" );
	m_pForceReadyTimer->SetZPos( 180 );
	//m_pForceReadyTimer->SetMouseInputEnabled( false );

	RequestFocus();
	SetVisible( true );
	SetEnabled( true );
	// ASWTODO: this causes an assert, but without it, F1 doesn't work
	SetKeyBoardInputEnabled( false );
	SetZPos( 200 );
	SetAlpha( 0 );
	m_pBriefingPropertySheet->EnableTabSounds();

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

	// move any loot we found last mission into our backpack
	// TODO: Run this regularly
	CASW_Marine_Profile *pProfile = ASWPersistentMarines()->GetCurrentPersistentMarine();
	if ( !pProfile )
		return;

	CASW_PlayerInventory *pPlayerInventory = static_cast<CASW_PlayerInventory*>(ASWInventoryManager()->GetLocalInventory());
	if ( !pPlayerInventory )
		return;

	pPlayerInventory->MoveItemsToBackpack( MTB_LOOT );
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

	m_pBriefingPropertySheet->SetPos(0,0);
	m_pBriefingPropertySheet->SetSize(ScreenWidth(), ScreenHeight());

	m_pBriefingPropertySheet->SetTabWidth(ScreenWidth()/6.0f);
	m_pBriefingPropertySheet->InvalidateLayout(true);
	m_pBackdrop->InvalidateLayout(true);
	if ( m_pMissionPanel )
	{
		m_pMissionPanel->InvalidateLayout(true);
	}
	if ( m_pPersistentLoadoutPanel )
	{
		m_pPersistentLoadoutPanel->InvalidateLayout(true);
	}
	if ( m_pOptionsPanel )
	{
		m_pOptionsPanel->InvalidateLayout(true);
	}
	if ( m_pStartButton )
	{
		m_pStartButton->MoveToFront();
	}
}

BriefingPreLaunchPanel::BriefingPreLaunchPanel(Panel *parent, const char *panelName) : vgui::Panel(parent, panelName)
{
	m_fFadeAlpha = 0;
	SetBgColor( Color( 0,0,0,m_fFadeAlpha ) );
}

void BriefingPreLaunchPanel::PerformLayout()
{
	BaseClass::PerformLayout();
	SetBounds( 0, 0, ScreenWidth() + 1, ScreenHeight() + 1 );
}

void BriefingPreLaunchPanel::OnThink()
{
	m_fFadeAlpha += ( gpGlobals->frametime * 255.0f );	// 1 second fade out
	if ( m_fFadeAlpha > 255.0f )
		m_fFadeAlpha = 255.0f;
	SetBgColor( Color( 0,0,0,m_fFadeAlpha ) );
}

void BriefingPreLaunchPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );
	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 0 );
	SetBgColor( Color( 0,0,0,m_fFadeAlpha ) );
}

extern vgui::DHANDLE<vgui::Frame> g_hBriefingFrame;