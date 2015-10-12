//========= Copyright © 1996-2001, Valve LLC, All rights reserved. ============
//
// Purpose: Marisol crosshair
//
// $NoKeywords: $
//=============================================================================
#include "cbase.h"
#include "hud.h"
#include "cdll_int.h"
#include "cdll_util.h"
#include "c_baseplayer.h"
#include "iclientmode.h"
#include "clientmode.h"
#include "materialsystem/IMaterial.h"
#include "materialsystem/IMesh.h"
#include "cs_hud_crosshair.h"
#include "model_types.h"
#include "view_scene.h"
#include "view.h"
#include "fx.h"
#include "fx_sparks.h"
#include "ieffects.h"
#include "c_cs_player.h"
#include "input.h"

// Reticle sizing
#define	MIN_RET_SIZE		XRES(8)

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
CMouseCrosshair *CMouseCrosshair::GetMouseCrosshair( void )
{
	static CMouseCrosshair s_CrosshairPanel;
	return &s_CrosshairPanel; 
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CMouseCrosshair::CMouseCrosshair( void ) : 
	BaseClass( NULL, "CMouseCrosshair" )
{
	SetPaintBackgroundEnabled( false );
	SetAutoDelete( false );

	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );
	SetSize( XRES(640),YRES(480) );

	m_iXPos = ScreenWidth() / 2;
	m_iYPos = ScreenHeight() / 2;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CMouseCrosshair::~CMouseCrosshair()
{
	SetParent( (vgui::Panel *)NULL );
}

extern ConVar cs_mouseaiming;
extern ConVar cam_idealyaw;
ConVar cs_mouseaiming_factor( "cs_mouseaiming_factor", "0.1" );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CMouseCrosshair::OverrideMouseInput( float *x, float *y )
{
	if ( !cs_mouseaiming.GetBool() )
		return;

	float flFactor = cs_mouseaiming_factor.GetFloat();

	int iNewXPos = m_iXPos + ((float)*x) * flFactor;
	int iNewYPos = m_iYPos + ((float)*y) * flFactor;

	Vector2D vecCenter;
	vecCenter.x = ScreenWidth()/2;
	vecCenter.y = ScreenHeight()/2;

	Vector2D vecMouseInput;
	vecMouseInput.x = iNewXPos;
	vecMouseInput.y = iNewYPos;

	float flDistSq = vecMouseInput.DistToSqr( vecCenter );

	int iRadius	= vecCenter.x/6;
	int iWidth	= vecCenter.x/9;

	float flOuterRadiusSq = iRadius * iRadius;
	float flInnerRadiusSq = iRadius - iWidth;
	flInnerRadiusSq *= flInnerRadiusSq;

	// Only slow us down if we're inside the constraint ring
	if ( flDistSq <= flInnerRadiusSq ) 
	{
		m_iXPos += ((float)*x) * flFactor;
		m_iYPos += ((float)*y) * flFactor;

		*x = 0;
		*y = 0;

		return;
	}
	// if we are outside the ring, leave the cursor where it was last frame, but let the mouse input work
	if ( flDistSq >= flOuterRadiusSq )
	{
		return;
	}

	float flFrac = (sqrt(flDistSq) - (iRadius - iWidth)) / iWidth;

	float flSpeedFactor = Lerp( flFrac, flFactor, 1.0f ); 
	if ( flSpeedFactor <= 0.0f )
		flSpeedFactor = 0.0f;

	m_iXPos += ((float)*x) * flFactor;
	m_iYPos += ((float)*y) * flFactor;
	//m_iXPos = iNewXPos;
	//m_iYPos = iNewYPos;

	// Clip it to the edges of the screen just in case
	if ( m_iXPos < 0 )
		m_iXPos = 0;
	if ( m_iXPos > ScreenWidth() )
		m_iXPos = ScreenWidth();

	if ( m_iYPos < 0 )
		m_iYPos = 0;

	if ( m_iYPos > ScreenHeight() )
		m_iYPos = ScreenHeight();

	*x *= flSpeedFactor;
	*y *= flSpeedFactor;
}

//-----------------------------------------------------------------------------
// Purpose: Return the world position of the current crosshair position
//-----------------------------------------------------------------------------
void CMouseCrosshair::GetCrosshairPosition( int *x, int *y )
{
	*x = m_iXPos;
	*y = m_iYPos;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CMouseCrosshair::Paint()
{
	if ( !cs_mouseaiming.GetBool() )
		return;

	m_icon_reticle = HudIcons().GetIcon( "plus_sign" );

	int		scalar = 1;

	if ( !m_icon_reticle )
		return;
	// Load our textures if we haven't already
	/*if ( !m_iCrosshairId || !m_iReticleId || !m_iPickUpIconId )
	{
		m_iCrosshairId = vgui::surface()->CreateNewTextureID();
		vgui::surface()->DrawSetTextureFile( m_iCrosshairId, "sprites/hud/v_crosshair2", true, false );
		m_iReticleId = vgui::surface()->CreateNewTextureID();
		vgui::surface()->DrawSetTextureFile( m_iReticleId, "sprites/reticle", true, false );
		m_iPickUpIconId = vgui::surface()->CreateNewTextureID();
		vgui::surface()->DrawSetTextureFile( m_iPickUpIconId, "sprites/hud/pickup_icon", true, false );
		if ( !m_iCrosshairId || !m_iReticleId || !m_iPickUpIconId )
			return;
	}*/

	// Resize ourself to represent accuracy
	//float flRetSize = MAX( 14, GetAccuracy() * MIN_RET_SIZE );
	float flRetSize = 40;

	// Set our position
	//SetPos( m_iXPos - (GetWide() / 2), m_iYPos - (GetTall() / 2) );

	//int iX = ( GetWide() / 2 ) - ( flRetSize / 2 );
	//int iY = ( GetTall() / 2 ) - ( flRetSize / 2 );
	int iX = m_iXPos - (flRetSize / 2);
	int iY = m_iYPos - (flRetSize / 2);

	//vgui::surface()->DrawSetColor( 255, 255, 255, 255 );


	Color clrNormal = GetHud().m_clrNormal;
	clrNormal[3] = 255 * scalar;


	//vgui::surface()->DrawSetColor( clrNormal );
	m_icon_reticle->DrawSelf( iX, iY, flRetSize, flRetSize, clrNormal );
}

CON_COMMAND( cs_cursor_reset, "Resets the cursor to the center of the screen" )
{
	int iCenterX = ScreenWidth()/2;
	int iCenterY = ScreenHeight()/2;

	CMouseCrosshair::GetMouseCrosshair()->SetCrosshairPosition( iCenterX, iCenterY );
}