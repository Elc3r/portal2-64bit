//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include <vgui/IVGUI.h>
#include <vgui/isurface.h>
#include <vgui/ILocalize.h>
#include "dota_shareddefs.h"
#include "usermessages.h"
#include "coordsize.h"
#include "clientmode.h"
#include "voice_status.h"
#include "spectatorgui.h"
#include "view.h"
#include "dota_filled_image.h"
#include "vgui_controls/Tooltip.h"
#include "clientmode_dota.h"

using namespace vgui;

DECLARE_BUILD_FACTORY( CDOTAFilledImage );

CDOTAFilledImage::CDOTAFilledImage(vgui::Panel *parent, const char *panelName ) : EditablePanel( parent, panelName )
{
	m_iMaterial = -1;
	m_iBackgroundMaterial = -1;
	m_bHorizontal = false;
	m_bVertical = false;

	m_iTeam = TEAM_ANY;
	
	Reset();
	SetMouseInputEnabled( false );

	m_BackgroundRenderColor = m_RenderColor = Color( 255, 255, 255, 255 );

	m_flProgressBarMin = 0.0f;
	m_flProgressBarMax = 1.0f;
}

void CDOTAFilledImage::Reset( void )
{
	m_flPercent = 1.0;
}

void CDOTAFilledImage::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	Reset();

	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetFgColor( Color( 0, 0, 0, 0 ) );
}

void CDOTAFilledImage::SetTexture( const char *pszTextureName )
{
	if ( pszTextureName == NULL )
		return;

	if ( m_iMaterial == -1 )
	{
		m_iMaterial = surface()->CreateNewTextureID();
	}
	
	surface()->DrawSetTextureFile( m_iMaterial, pszTextureName, true, false);
}

void CDOTAFilledImage::SetBackgroundTexture( const char *pszTextureName )
{
	if ( pszTextureName == NULL )
		return;

	if ( m_iBackgroundMaterial == -1 )
	{
		m_iBackgroundMaterial = surface()->CreateNewTextureID();
	}

	surface()->DrawSetTextureFile( m_iBackgroundMaterial, pszTextureName, true, false);
}

void CDOTAFilledImage::ApplySettings( KeyValues *inResourceData )
{
	BaseClass::ApplySettings( inResourceData );

	const char *pszImage = inResourceData->GetString( "image", NULL );
	const char *pszImageBackground = inResourceData->GetString( "background_image", NULL );

	if ( m_iTeam != TEAM_ANY )
	{
		if ( m_iTeam!= GetLocalPlayerTeam() )
		{
			pszImage = inResourceData->GetString( "image_enemy", pszImage );
			pszImageBackground = inResourceData->GetString( "background_image_enemy", pszImageBackground );
		}
	}
	
	m_RenderColor = inResourceData->GetColor( "color", m_RenderColor );

	SetTexture( pszImage );
	SetBackgroundTexture( pszImageBackground );

	m_flProgressBarMin = inResourceData->GetFloat( "progressbar_min", 0.0f ); 
	m_flProgressBarMax = inResourceData->GetFloat( "progressbar_max", 1.0f ); 

	m_bHorizontal = inResourceData->GetBool( "horizontal", false );
	m_bVertical = inResourceData->GetBool( "vertical", false );
}

void CDOTAFilledImage::SetFraction( float flFraction )
{
	m_flPercent = RemapValClamped( flFraction, 0, 1, m_flProgressBarMin, m_flProgressBarMax );
}

void CDOTAFilledImage::PaintCircular( void )
{
	int wide = GetWide();
	int tall = GetTall();

	int x = 0;
	int y = 0;

	float uv1 = 0.0f, uv2 = 1.0f;
	Vector2D uv11( uv1, uv1 );
	Vector2D uv21( uv2, uv1 );
	Vector2D uv22( uv2, uv2 );
	Vector2D uv12( uv1, uv2 );

	vgui::Vertex_t verts[4];

	// first, just draw the whole thing inactive.
	verts[0].Init( Vector2D( x, y ), uv11 );
	verts[1].Init( Vector2D( wide + x, y ), uv21 );
	verts[2].Init( Vector2D( wide + x, tall + y ), uv22 );
	verts[3].Init( Vector2D( x, tall + y ), uv12 );

	if ( m_iBackgroundMaterial != -1 )
	{
		vgui::surface()->DrawSetTexture( m_iBackgroundMaterial );
		vgui::surface()->DrawSetColor( m_BackgroundRenderColor );
		vgui::surface()->DrawTexturedPolygon( 4, verts );
	}

	//Don't bother painting
	if ( m_flPercent == 0.0f )
		return;
	
	vgui::surface()->DrawSetTexture( m_iMaterial );
	vgui::surface()->DrawSetColor( m_RenderColor );

	if ( m_flPercent == 1.0f )
	{
		vgui::surface()->DrawTexturedPolygon( 4, verts );
		return;
	}

	// we're going to do this using quadrants
	//  -------------------------
	//  |           |           |
	//  |           |           |
	//  |     4     |     1     |
	//  |           |           |
	//  |           |           |
	//  -------------------------
	//  |           |           |
	//  |           |           |
	//  |     3     |     2     |
	//  |           |           |
	//  |           |           |
	//  -------------------------

	float flCompleteCircle = ( 2.0f * M_PI );
	//float flEndAngle = flCompleteCircle * (1.0f - 0.25); // count DOWN (counter-clockwise)
	float flEndAngle = flCompleteCircle * m_flPercent; // count UP (clockwise)

	float flHalfWide = (float)wide / 2.0f;
	float flHalfTall = (float)tall / 2.0f;

	// distort circle into inverse rectangle
	float r = sqrtf( flHalfWide * flHalfWide + flHalfTall * flHalfTall );
	float du = sin( flEndAngle ) * r / flHalfWide;
	float dv = -cos( flEndAngle ) * r / flHalfTall;

	// clip to unit square
	if (fabs( du ) > 1.0f)
	{
		dv = dv / fabs( du );
		du = du < 0.0f ? -1.0f : 1.0f;
	}
	if (fabs( dv ) > 1.0f)
	{
		du = du / fabs( dv );
		dv = dv < 0.0f ? -1.0f : 1.0f;
	}

	if ( du < 0.0f && dv < 0.0f ) // >= 270 degrees
	{
		// draw the first and second quadrants
		uv11.Init( 0.5f, 0.0f );
		uv21.Init( 1.0f, 0.0f );
		uv22.Init( 1.0f, 1.0f );
		uv12.Init( 0.5, 1.0f );

		verts[0].Init( Vector2D( flHalfWide, 0.0f ), uv11 );
		verts[1].Init( Vector2D( wide, 0.0f ), uv21 );
		verts[2].Init( Vector2D( wide, tall ), uv22 );
		verts[3].Init( Vector2D( flHalfWide, tall ), uv12  );

		vgui::surface()->DrawTexturedPolygon( 4, verts );

		// draw the third quadrant
		uv11.Init( 0.0f, 0.5f );
		uv21.Init( 0.5f, 0.5f );
		uv22.Init( 0.5f, 1.0f );
		uv12.Init( 0.0f, 1.0f );

		verts[0].Init( Vector2D( 0.0f, flHalfTall ), uv11 );
		verts[1].Init( Vector2D( flHalfWide, flHalfTall ), uv21 );
		verts[2].Init( Vector2D( flHalfWide, tall ), uv22 );
		verts[3].Init( Vector2D( 0.0f, tall ), uv12  );

		vgui::surface()->DrawTexturedPolygon( 4, verts );

		// draw the partial fourth quadrant
		if ( dv == -1.0f ) // > 315 degrees
		{
			uv11.Init( 0.0f, 0.0f );
			uv21.Init( 0.5f + du * 0.5f, 0.0f );
			uv22.Init( 0.5f, 0.5f );
			uv12.Init( 0.0f, 0.5f );
		}
		else // <= 315 degrees
		{
			uv11.Init( 0.0f, 0.5f );
			uv21.Init( 0.0f, 0.5f + dv * 0.5f );
			uv22.Init( 0.5f, 0.5f );
			uv12.Init( 0.0f, 0.5f );
		}
	}
	else if ( du < 0.0f ) // >= 180 degrees
	{
		// draw the first and second quadrants
		uv11.Init( 0.5f, 0.0f );
		uv21.Init( 1.0f, 0.0f );
		uv22.Init( 1.0f, 1.0f );
		uv12.Init( 0.5, 1.0f );

		verts[0].Init( Vector2D( flHalfWide, 0.0f ), uv11 );
		verts[1].Init( Vector2D( wide, 0.0f ), uv21 );
		verts[2].Init( Vector2D( wide, tall ), uv22 );
		verts[3].Init( Vector2D( flHalfWide, tall ), uv12  );

		vgui::surface()->DrawTexturedPolygon( 4, verts );

		// draw the partial third quadrant
		if ( du == -1.0f ) // > 225 degrees
		{
			uv11.Init( 0.5f, 0.5f );
			uv21.Init( 0.5f, 1.0f );
			uv22.Init( 0.0f, 1.0f );
			uv12.Init( 0.0f, 0.5f + dv * 0.5f );
		}
		else // <= 225 degrees
		{
			uv11.Init( 0.5f, 0.5f );
			uv21.Init( 0.5f, 1.0f );
			uv22.Init( 0.5f + du * 0.5f, 1.0f );
			uv12.Init( 0.5f, 0.5f );
		}
	}
	else if ( dv > 0.0f ) // >= 90 degrees
	{
		// draw the first quadrant
		uv11.Init( 0.5f, 0.0f );
		uv21.Init( 1.0f, 0.0f );
		uv22.Init( 1.0f, 0.5f );
		uv12.Init( 0.5f, 0.5f );

		verts[0].Init( Vector2D( flHalfWide, 0.0f ), uv11 );
		verts[1].Init( Vector2D( wide, 0.0f ), uv21 );
		verts[2].Init( Vector2D( wide, flHalfTall ), uv22 );
		verts[3].Init( Vector2D( flHalfWide, flHalfTall ), uv12  );

		vgui::surface()->DrawTexturedPolygon( 4, verts );

		// draw the partial second quadrant
		if ( dv == 1.0f ) // > 135 degrees
		{
			uv11.Init( 0.5f, 0.5f );
			uv21.Init( 1.0f, 0.5f );
			uv22.Init( 1.0f, 1.0f );
			uv12.Init( 0.5f + du * 0.5f, 1.0f );
		}
		else // <= 135 degrees
		{
			uv11.Init( 0.5f, 0.5f );
			uv21.Init( 1.0f, 0.5f );
			uv22.Init( 1.0f, 0.5f + dv * 0.5f );
			uv12.Init( 0.5f, 0.5f );
		}
	}
	else // > 0 degrees
	{
		if ( du == 1.0f ) // > 45 degrees
		{
			uv11.Init( 0.5f, 0.0f );
			uv21.Init( 1.0f, 0.0f );
			uv22.Init( 1.0f, 0.5f + dv * 0.5f );
			uv12.Init( 0.5f, 0.5f );
		}
		else // <= 45 degrees
		{
			uv11.Init( 0.5f, 0.0f );
			uv21.Init( 0.5 + du * 0.5f, 0.0f );
			uv22.Init( 0.5f, 0.5f );
			uv12.Init( 0.5f, 0.0f );
		}
	}

	verts[0].Init( Vector2D( uv11.x * wide, uv11.y * tall ), uv11 );
	verts[1].Init( Vector2D( uv21.x * wide, uv21.y * tall ), uv21 );
	verts[2].Init( Vector2D( uv22.x * wide, uv22.y * tall ), uv22 );
	verts[3].Init( Vector2D( uv12.x * wide, uv12.y * tall ), uv12 );

	vgui::surface()->DrawTexturedPolygon( 4, verts );
}

void CDOTAFilledImage::PaintHorizontalOrVertical( void )
{
	int wide = GetWide();
	int tall = GetTall();

	int x = 0;
	int y = 0;

	float uv1 = 0.0f, uv2 = 1.0f;
	Vector2D uv11( uv1, uv1 );
	Vector2D uv21( uv2, uv1 );
	Vector2D uv22( uv2, uv2 );
	Vector2D uv12( uv1, uv2 );

	vgui::Vertex_t verts[4];

	if( m_iBackgroundMaterial != -1 )
	{
		verts[0].Init( Vector2D( x, y ), uv11 );
		verts[1].Init( Vector2D( wide + x, y ), uv21 );
		verts[2].Init( Vector2D( wide + x, tall + y ), uv22 );
		verts[3].Init( Vector2D( x, tall + y ), uv12 );

		vgui::surface()->DrawSetTexture( m_iBackgroundMaterial );
		vgui::surface()->DrawSetColor( m_RenderColor );
		vgui::surface()->DrawTexturedPolygon( 4, verts );
	}

	if ( m_bVertical == true )
	{
		uv11.Init( 0, 1.0 - m_flPercent ); // 0, 0
		uv21.Init( 1, 1.0 - m_flPercent ); // 1, 0
		uv22.Init( 1, 1 ); // 1, 1
		uv12.Init( 0, 1 ); // 0, 1

		verts[0].Init( Vector2D( x, ((1.0 - m_flPercent) * tall) + y ), uv11 );
		verts[1].Init( Vector2D( wide + x, ((1.0 - m_flPercent) * tall) + y ), uv21 );
		verts[2].Init( Vector2D( wide + x, tall + y ), uv22 );
		verts[3].Init( Vector2D( x, tall + y ), uv12 );
	}
	else
	{
		uv11.Init( uv1, uv1 );
		uv21.Init( m_flPercent, uv1 );
		uv22.Init( m_flPercent, uv2 );
		uv12.Init( uv1, uv2 );

		verts[0].Init( Vector2D( x, y ), uv11 );
		verts[1].Init( Vector2D( (wide * m_flPercent) + x, y ), uv21 );
		verts[2].Init( Vector2D( (wide * m_flPercent) + x, tall + y ), uv22 );
		verts[3].Init( Vector2D( x, tall + y ), uv12 );
	}
	
	vgui::surface()->DrawSetTexture( m_iMaterial );
	vgui::surface()->DrawSetColor( m_RenderColor );
	vgui::surface()->DrawTexturedPolygon( 4, verts );
}

void CDOTAFilledImage::Paint( void )
{
	if( m_bHorizontal == true || m_bVertical == true )
	{
		PaintHorizontalOrVertical();
	}
	else
	{
		PaintCircular();
	}

	BaseClass::Paint();
}