#include "cbase.h"
#include "BriefingTooltip.h"
#include "controller_focus.h"
#include "vprof.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

vgui::DHANDLE<BriefingTooltip> g_hBriefingTooltip;

BriefingTooltip::BriefingTooltip(Panel *parent, const char *panelName) :
	Panel(parent, panelName)
{
	VPROF("BriefingTooltip ctor");

	//m_pAbilityDescriptionPanel = new CAbilityDescriptionPanel( this, "AbilityDescriptionPanel" );
	m_hTooltipPanel = NULL;
	m_pMainLabel = new Label(this, "BriefingTooltipMainLabel", " ");
	m_pMainLabel->SetContentAlignment(vgui::Label::a_center);	
	m_pMainLabel = new Label(this, "BriefingTooltipMainLabel", " ");
	m_pMainLabel->SetContentAlignment(vgui::Label::a_center);
	m_pSubLabel = new Label(this, "BriefingTooltipSubLabel", " ");
	m_pSubLabel->SetContentAlignment(vgui::Label::a_center);
	m_iTooltipX = m_iTooltipY = 0;
	m_bTooltipsEnabled = true;
	m_bAlignTopLeft = false;
	m_bUsingDescriptionPanel = false;
}

BriefingTooltip::~BriefingTooltip()
{
	if (g_hBriefingTooltip.Get() == this)
		g_hBriefingTooltip = NULL;
}

void BriefingTooltip::OnThink()
{
	BaseClass::OnThink();

	if ( m_hTooltipPanel.Get() )
	{

		if ( !m_hTooltipPanel->IsCursorOver() || !m_bTooltipsEnabled || !m_hTooltipPanel->IsFullyVisible() )
		{
			SetPaintBorderEnabled( true );
			SetBgColor( Color(0,0,0,255) );
			SetVisible(false);
			m_hTooltipPanel = NULL;
			m_bUsingDescriptionPanel = false;
		}
		else
		{			
			PerformLayout();
		}
	}
}


void BriefingTooltip::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	
	SetZPos(200);
	m_MainFont = pScheme->GetFont("Default");	
	if (ScreenHeight() <= 600)
		m_SubFont = pScheme->GetFont("VerdanaSmall");
	else
		m_SubFont = pScheme->GetFont("DefaultSmall");
	SetBgColor(pScheme->GetColor("Black", Color(0,0,0,255)));
	SetBorder(pScheme->GetBorder("ASWBriefingButtonBorder"));
	SetPaintBorderEnabled(true);
	SetPaintBackgroundType(2);

	m_pMainLabel->SetFgColor(pScheme->GetColor("White", Color(255,255,255,255)));
	m_pMainLabel->SetContentAlignment(vgui::Label::a_center);
	m_pMainLabel->SetZPos(201);
	m_pMainLabel->SetFont(m_MainFont);	
	m_pMainLabel->SetMouseInputEnabled(false);
	m_pSubLabel->SetFgColor(pScheme->GetColor("LightBlue", Color(128,128,128,255)));
	m_pSubLabel->SetContentAlignment(vgui::Label::a_center);
	m_pSubLabel->SetZPos(201);
	m_pSubLabel->SetFont(m_SubFont);
	m_pSubLabel->SetMouseInputEnabled(false);
	SetMouseInputEnabled(false);

}

void BriefingTooltip::SetTooltip(vgui::Panel* pPanel, const char* szMainText, const char* szSubText,
								 int iTooltipX, int iTooltipY, bool bAlignTopLeft)
{
	if (!pPanel || !m_bTooltipsEnabled)
		return;

	if ( m_hTooltipPanel.Get() != pPanel )
	{
		//CLocalPlayerFilter filter;
		//C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.TooltipBox" );
	}

	MoveToFront();
	m_hTooltipPanel = pPanel;
	m_pMainLabel->SetText(szMainText);	
	m_pSubLabel->SetText(szSubText);
	m_pMainLabel->InvalidateLayout(true);
	m_pSubLabel->InvalidateLayout(true);
	m_iTooltipX = iTooltipX;
	m_iTooltipY = iTooltipY;
	m_bAlignTopLeft = bAlignTopLeft;
	//LayoutTooltip();	
	SetVisible(true);
	InvalidateLayout(true);
}

void BriefingTooltip::ClearTooltip()
{
	SetPaintBorderEnabled( true );
	SetBgColor( Color(0,0,0,255) );
	m_hTooltipPanel = NULL;
	SetVisible(false);
}

void BriefingTooltip::SetTooltip(vgui::Panel* pPanel, const wchar_t* szMainText, const wchar_t* szSubText,
								 int iTooltipX, int iTooltipY, bool bAlignTopLeft)
{
	if (!pPanel || !m_bTooltipsEnabled)
		return;

	if ( m_hTooltipPanel.Get() != pPanel )
	{
		//CLocalPlayerFilter filter;
		//C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.TooltipBox" );
	}

	MoveToFront();
	m_hTooltipPanel = pPanel;
	m_pMainLabel->SetText(szMainText);	
	m_pSubLabel->SetText(szSubText);
	m_pMainLabel->InvalidateLayout(true);
	m_pSubLabel->InvalidateLayout(true);
	m_iTooltipX = iTooltipX;
	m_iTooltipY = iTooltipY;
	m_bAlignTopLeft = bAlignTopLeft;
	//LayoutTooltip();	
	SetVisible(true);
	InvalidateLayout(true);
}

void BriefingTooltip::SetTooltip( vgui::Panel* pPanel, ASW_Marine_Class iMarineClass, int iSkillIndex, 
				int iTooltipX, int iTooltipY, bool bShowNextLevel, bool bGrowUp )
{
	if (!pPanel || !m_bTooltipsEnabled)
		return;

	MoveToFront();
	m_hTooltipPanel = pPanel;
	m_pMainLabel->SetText("");	
	m_pSubLabel->SetText("");
	m_iTooltipX = 0;
	m_iTooltipY = 0;
	SetPaintBorderEnabled( false );
	SetBgColor( Color( 0, 0, 0, 0 ) );

	m_bUsingDescriptionPanel = true;

	SetSize( ScreenWidth(), ScreenHeight() );
	SetVisible(true);
	InvalidateLayout(true);
}


void BriefingTooltip::PerformLayout()
{
	BaseClass::PerformLayout();
	m_pMainLabel->SetContentAlignment(vgui::Label::a_center);
	m_pSubLabel->SetContentAlignment(vgui::Label::a_center);
	m_pMainLabel->SizeToContents();
	m_pSubLabel->SizeToContents();
	int mainwide, maintall, subwide, subtall;
	int border = ScreenWidth() * 0.01;
	m_pMainLabel->GetContentSize(mainwide, maintall);
	m_pSubLabel->GetContentSize(subwide, subtall);
	m_pMainLabel->SetPos(border, border);
	m_pSubLabel->SetPos(border, maintall + border);
	int wide = (mainwide > subwide) ? mainwide : subwide;
	int tall = maintall+subtall+(border*2);
	wide += border * 2;
	
	if ( m_bUsingDescriptionPanel )
		SetSize( ScreenWidth(), ScreenHeight() );
	else
		SetSize(wide, tall);

	int x = m_iTooltipX - wide * 0.5f;	
	int y = m_iTooltipY - tall;
	if (m_bAlignTopLeft)
	{
		x = m_iTooltipX;
		y = m_iTooltipY;
	}
	if (x < border)
		x = border;
	if (y < border)
		y = border;
	if (x + wide > ScreenWidth() - border)
		x = ScreenWidth() - wide - border;
	
	if ( m_bUsingDescriptionPanel )
		SetPos( 0, 0 );
	else
		SetPos(x, y);
}
