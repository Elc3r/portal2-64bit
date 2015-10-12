//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Draws achievement progress bars on the HUD
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "hudelement.h"
#include <game_controls/baseviewport.h>
#include <vgui_controls/panel.h>
#include <vgui_controls/ImagePanel.h>
#include "asw_hud_animated_pickup_icon.h"
#include "iclientmode.h"
#include "cdll_int.h"
#include <vgui/ISurface.h>
#include <vgui_controls/AnimationController.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

#define ASW_HUD_ANIMATED_ICON_PAUSETIME 0.35f

//-----------------------------------------------------------------------------
// Purpose: Floating numbers showing how much achievement progress bars have gone up
//-----------------------------------------------------------------------------

CASWAnimatedPickupIcon::CASWAnimatedPickupIcon( animated_pickup_params_t &params, vgui::Panel* pParent )
: BaseClass( pParent, "AnimatedPickupIcon" )
{
	m_params = params;
	m_bAnimating = false;

	Initialize();
}

CASWAnimatedPickupIcon::~CASWAnimatedPickupIcon()
{
	delete m_pIconImage;
}

void CASWAnimatedPickupIcon::Initialize()
{
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	

	m_fStartTime = gpGlobals->curtime;

	m_pAmountLabel = new vgui::Label( this, "AmountLabel", "" );
	m_pAmountLabel->SetMouseInputEnabled( false );

	m_pIconImage = new vgui::ImagePanel( this, "AnimatedIconImage" );
	m_pIconImage->SetMouseInputEnabled( false );
	m_pIconImage->SetShouldScaleImage( true );

	SetMouseInputEnabled( false );
}

void CASWAnimatedPickupIcon::ApplySchemeSettings( vgui::IScheme *scheme )
{
	BaseClass::ApplySchemeSettings( scheme );

	SetPaintBackgroundEnabled( false );

	m_pAmountLabel->SetPaintBackgroundEnabled( true );
	m_pAmountLabel->SetPaintBackgroundType( 2 );
	m_pAmountLabel->SetBgColor( Color( 0, 0, 0, 160 ) );
	m_pAmountLabel->SetFont( scheme->GetFont("AnimatedItemPickupFont", true) );
	m_pAmountLabel->SetContentAlignment( vgui::Label::a_northeast );
	m_pAmountLabel->SetFgColor(Color(255,255,255,255));

	//LoadControlSettings( "resource/UI/HudAnimatedPickupIcon.res" );
}

void CASWAnimatedPickupIcon::PerformLayout()
{
	BaseClass::PerformLayout();

	int iTextBuffer = 0;
	if ( m_params.bShowAmount == true && m_params.iAmount > 0 )
	{
		iTextBuffer = YRES(4);
		m_pIconImage->SetPos( 0, iTextBuffer/2 );
		m_pAmountLabel->SetText( VarArgs( "x%d", m_params.iAmount ) );
	}
	else
	{
		m_pIconImage->SetPos( 0, 0 );
		m_pAmountLabel->SetText( "" );
	}

	m_pIconImage->SetImage( m_params.pszIconImage );
	m_pIconImage->SetSize( m_params.iWide, m_params.iTall );
	m_pIconImage->SetDrawColor( Color( m_params.rgbColor.r(), m_params.rgbColor.g(), m_params.rgbColor.b(), m_params.rgbColor.a() ) );
	
	m_pAmountLabel->SetSize( m_params.iWide, m_params.iTall );
	m_pAmountLabel->SetVisible( true );
	m_pAmountLabel->SetBgColor( Color( m_params.rgbBgColor.r(), m_params.rgbBgColor.g(), m_params.rgbBgColor.b(), m_params.rgbBgColor.a() ) );

	SetSize( m_params.iWide, m_params.iTall+iTextBuffer );
	SetPos( m_params.iStartX, m_params.iStartY );

	m_pIconImage->SetAlpha( m_params.rgbColor.a() - 1 );

	//m_pIconImage->SetAlpha( 0 );
	//GetAnimationController()->RunAnimationCommand( m_pIconImage, "alpha", 255, 0, 0.05, vgui::AnimationController::INTERPOLATOR_LINEAR );
}

//-----------------------------------------------------------------------------
// Purpose: Delete panel when floating number has faded out
//-----------------------------------------------------------------------------
void CASWAnimatedPickupIcon::OnThink()
{
	float flPause = ASW_HUD_ANIMATED_ICON_PAUSETIME;
	if ( m_params.bShowAmount == false )
		flPause = 0.01;

	if ( gpGlobals->curtime > m_fStartTime + flPause && !m_bAnimating )
	{
		m_bAnimating = true;

		GetAnimationController()->RunAnimationCommand( this, "xpos", m_params.iEndX, 0, m_params.flDuration, vgui::AnimationController::INTERPOLATOR_ACCEL );
		GetAnimationController()->RunAnimationCommand( this, "ypos", m_params.iEndY, 0, m_params.flDuration, vgui::AnimationController::INTERPOLATOR_ACCEL );

		GetAnimationController()->RunAnimationCommand( m_pIconImage, "alpha", 0, m_params.flDuration*0.6, m_params.flDuration*0.4, vgui::AnimationController::INTERPOLATOR_LINEAR );
		GetAnimationController()->RunAnimationCommand( m_pAmountLabel, "alpha", 0, m_params.flDuration*0.6, m_params.flDuration*0.4, vgui::AnimationController::INTERPOLATOR_LINEAR );
	}

	if ( m_bAnimating && gpGlobals->curtime > m_fStartTime + m_params.flDuration + flPause )
	{
		//if ( m_pIconImage->GetAlpha() >=  255 )
		//{
		//	m_pIconImage->SetAlpha( 254 );
		//	GetAnimationController()->RunAnimationCommand( m_pIconImage, "alpha", 0, 0.0, 0.5f, vgui::AnimationController::INTERPOLATOR_LINEAR );
		//}
		
		if ( m_pIconImage->GetAlpha() <= 0 || gpGlobals->curtime > m_fStartTime + m_params.flDuration + 0.5f )
		{
			MarkForDeletion();
			SetVisible( false );
		}
	}
}