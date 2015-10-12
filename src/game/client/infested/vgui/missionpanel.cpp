#include "cbase.h"
#include "MissionPanel.h"
#include "c_asw_player.h"
#include "c_asw_game_resource.h"
#include "c_asw_objective.h"
#include <vgui/vgui.h>
#include <vgui_controls/Controls.h>
#include "vgui_controls/frame.h"
#include "iclientmode.h"
#include "vgui_controls\Label.h"
#include "vgui_controls\PanelListPanel.h"
#include "vgui_controls\ImagePanel.h"
#include <vgui/ILocalize.h>
#include "ObjectivePanel.h"
#include "ObjectiveListBox.h"
#include "ObjectiveDetailsPanel.h"
#include "ObjectiveMap.h"
#include "ObjectiveIcons.h"
#include "asw_hud_minimap.h"
#include "asw_hud_objective.h"
#include "asw_hud_portraits.h"
#include "asw_gamerules.h"
#include <vgui/ISurface.h>
#include "vgui_controls/AnimationController.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;


ConVar asw_map_size( "asw_map_size", "0.9f" );


MissionPanel::MissionPanel(Panel *parent, const char *name) : Panel(parent, name)
{
	m_pObjectiveList = new ObjectiveListBox(this, "objectivelistbox");
	m_pObjectiveDetails = new ObjectiveDetailsPanel(this, "objectivedetails");
	m_pObjectiveDetails->SetVisible( false );

	m_pMiniMap = GET_HUDELEMENT( CASWHudObjective )->GetMinimap();
	if ( m_pMiniMap )
	{
		m_pMiniMapPreviousParent = m_pMiniMap->GetParent();
		m_pMiniMap->GetPos( m_nMiniMapPrevXPos, m_nMiniMapPrevYPos );
		m_nMiniMapPrevWide = m_pMiniMap->GetWide();
		m_nMiniMapPrevTall = m_pMiniMap->GetTall();

		int width = ScreenWidth();
		int height = ScreenHeight();

		m_pMiniMap->SetParent( this );
		m_pMiniMap->SetPos( width * 0.3f, 0.01f * height );

		//int panel_tall = ( height * asw_map_size.GetFloat() ) - ( ( FIXED_DETAILS_HEIGHT - MIN_DETAILS_HEIGHT ) * height );
		int panel_tall = height * asw_map_size.GetFloat();
		m_pMiniMap->SetSize( panel_tall, panel_tall );

		m_pMiniMap->SetFullView( true );
	}

	m_pPortraits = GET_HUDELEMENT( CASWHudPortraits );
	if ( m_pPortraits )
	{
		m_pPortraitsPreviousParent = m_pPortraits->GetParent();
		m_pPortraits->GetPos( m_nPortraitsPrevXPos, m_nPortraitsPrevYPos );

		int width = ScreenWidth();
		int height = ScreenHeight();

		m_pPortraits->SetParent( this );
		m_pPortraits->SetPos( width * 0.02f, 0.15f * height );
	}

	m_pObjectiveIcons = new ObjectiveIcons(this, "ObjectiveIcons");

	m_pObjectiveList->SetDetailsPanel(m_pObjectiveDetails);

	/*if ( asw_map_old_overview.GetBool() )
	{
		m_pObjectiveList->SetMapPanel(m_pObjectiveMap);
	}*/

	m_pObjectiveList->SetIcons(m_pObjectiveIcons);
	
	m_pMissionTitle = new vgui::Label(this, "MissionTitle", "Mission Name");
	m_pMissionTitle->SetContentAlignment(vgui::Label::a_northwest);
	m_pRetriesLabel = new vgui::Label(this, "RetriesLabel", "Retries");
	m_pRetriesLabel->SetContentAlignment(vgui::Label::a_northwest);
	
	m_ListHeader = new vgui::Label(this, "ListHeaderLabel", "#asw_objectives_list");
	m_ListHeader->SetContentAlignment(vgui::Label::a_north);

	m_hTitleFont = vgui::INVALID_FONT;
	m_hObjectivesHeaderFont = vgui::INVALID_FONT;

	m_bSelectedFirstObjective = false;
}
	
MissionPanel::~MissionPanel()
{
	if ( m_pMiniMap )
	{
		m_pMiniMap->SetParent( m_pMiniMapPreviousParent );
		m_pMiniMap->SetPos( m_nMiniMapPrevXPos, m_nMiniMapPrevYPos );
		m_pMiniMap->SetWide( m_nMiniMapPrevWide );
		m_pMiniMap->SetTall( m_nMiniMapPrevTall );
		m_pMiniMap->SetFullView( false );
	}

	if ( m_pPortraits )
	{
		m_pPortraits->SetParent( m_pPortraitsPreviousParent );
		m_pPortraits->SetPos( m_nPortraitsPrevXPos, m_nPortraitsPrevYPos );
	}
}

void MissionPanel::OnThink()
{
	BaseClass::OnThink();

	if (!m_bSelectedFirstObjective && GetAlpha()>=255)
	{
		m_bSelectedFirstObjective = true;
		m_pObjectiveList->ClickFirstTitle();
	}

	if ( m_pMiniMap )
	{
		m_pMissionTitle->SetText( m_pMiniMap->m_szMissionTitle );
	}
	m_pRetriesLabel->SetVisible(false);
}


// this is the page for showing the mission, it should take up most of the screen, but leave room for the tabs at the top
void MissionPanel::PerformLayout()
{
	int width = ScreenWidth();
	int height = ScreenHeight();

	SetSize(width, height * 0.9);

	int iTitleTall = vgui::surface()->GetFontTall(m_hTitleFont);
	int iPadding = 7.0f * (ScreenHeight() / 768.0f);
	int iDefaultTall = vgui::surface()->GetFontTall(m_hObjectivesHeaderFont);		
	
	int iHeaderY = height *0.02f + iTitleTall + iDefaultTall + iPadding * 2;
	if (m_ListHeader)
	{
		m_ListHeader->SetPos(0.02f*width, iHeaderY);
		m_ListHeader->SetSize(width * 0.25f, iDefaultTall);
	}
	
	m_pMissionTitle->SetBounds(0.02f*width, height *0.02f, width * 0.25f, iTitleTall);
	m_pRetriesLabel->SetBounds(0.02f*width, height *0.02f + iTitleTall + iPadding, width * 0.25f, height * 0.05f);

	if (m_pObjectiveList)
	{
		m_pObjectiveList->SetPos(0.01f * width, iHeaderY + iDefaultTall + iPadding);
	}
}

void MissionPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	m_hTitleFont = pScheme->GetFont("DefaultLarge");
	m_hObjectivesHeaderFont = pScheme->GetFont("Default");

	m_ListHeader->SetFont(m_hObjectivesHeaderFont);
	m_ListHeader->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));
	
	m_pMissionTitle->SetFont(m_hTitleFont);
	m_pMissionTitle->SetFgColor(pScheme->GetColor("White", Color(255,255,255,255)));

	m_pRetriesLabel->SetFont(pScheme->GetFont("Default"));
	m_pRetriesLabel->SetFgColor(pScheme->GetColor("LightBlue", Color(255,255,255,255)));

	SetPaintBackgroundEnabled( true );
	SetBgColor( Color(0,0,0,220) );
}


// ================================== Frame container ==================================================

InGameMissionPanelFrame::InGameMissionPanelFrame(Panel *parent, const char *panelName, bool showTaskbarIcon) :
vgui::Frame(parent, panelName, showTaskbarIcon)
{
	SetMoveable(false);
	SetSizeable(false);
	SetMenuButtonVisible(false);
	SetMaximizeButtonVisible(false);
	SetMinimizeToSysTrayButtonVisible(false);
	SetCloseButtonVisible(true);
	SetTitleBarVisible(false);
	m_iAnimated = 0;
}

InGameMissionPanelFrame::~InGameMissionPanelFrame()
{
}

void InGameMissionPanelFrame::PerformLayout()
{
	BaseClass::PerformLayout();

	int x = 16 * (ScreenHeight() / 768.0f);
	int y = 16 * (ScreenHeight() / 768.0f);
	int w = ScreenWidth() - x * 2;
	int h = ScreenHeight() - y * 2;

	/*
	if ( m_iAnimated < 1 )
	{
		Msg("Starting animation m_iAnimated=%d\n", m_iAnimated);
		int cx, cy, cw, ct;
		vgui::Panel *pContainer = GetClientMode()->GetViewport()->FindChildByName("MapBackdrop", true);
		pContainer->GetBounds( cx, cy, cw, ct);
		SetBounds( cx, cy, cw, ct );

		float fDuration = 0.5f;
		GetAnimationController()->RunAnimationCommand(this, "xpos", x, 0, fDuration, AnimationController::INTERPOLATOR_LINEAR);
		GetAnimationController()->RunAnimationCommand(this, "ypos", y, 0, fDuration, AnimationController::INTERPOLATOR_LINEAR);
		GetAnimationController()->RunAnimationCommand(this, "wide", w, 0, fDuration, AnimationController::INTERPOLATOR_LINEAR);
		GetAnimationController()->RunAnimationCommand(this, "tall", h, 0, fDuration, AnimationController::INTERPOLATOR_LINEAR);
		m_iAnimated++;
	}
	*/
	
	SetBounds( x, y, w, h );
}

void InGameMissionPanelFrame::ApplySchemeSettings(vgui::IScheme *scheme)
{
	BaseClass::ApplySchemeSettings(scheme);

	SetPaintBackgroundEnabled(true);
	SetBgColor(Color(0,0,0,64));
}