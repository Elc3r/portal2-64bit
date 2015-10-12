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
#include "dota_button.h"
#include "vgui_controls/Tooltip.h"
#include "clientmode_dota.h"
#include "dota_model_panel.h"

using namespace vgui;

DECLARE_BUILD_FACTORY( CDOTAButton );

CDOTAButton::CDOTAButton(vgui::Panel *parent, const char *panelName ) : Button( parent, panelName, "")
{
	m_nMaterial = -1;
	
	Reset();

	m_nWhiteMaterial = surface()->CreateNewTextureID();
	vgui::surface()->DrawSetTextureFile( m_nWhiteMaterial, "vgui/white" , true, false );

	m_nPassiveMaterial = surface()->CreateNewTextureID();
	vgui::surface()->DrawSetTextureFile( m_nPassiveMaterial, "vgui/hud/spellicons/button_passive", true, false );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 500 );

	m_pModelPanel = NULL;
}

void CDOTAButton::Reset( void )
{
	m_bUsesMana = false;
	m_bIsPassive = false;
	m_bUsesCooldown = false;
	m_bHasEnoughMana = true;
	m_bModelImage = false;

	m_flCooldownEnd = 0.0f;
	m_flCooldownLength = 0.0f;
}

void CDOTAButton::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	Reset();

	SetDefaultColor( Color( 255, 255, 255, 255 ), Color( 0, 0, 0, 0 ) );
	SetArmedColor( Color( 255, 255, 255, 255 ), Color( 0, 0, 0, 0 ) );
	SetDepressedColor( Color( 0, 0, 0, 0 ), Color( 0, 0, 0, 0 ) );
}

void CDOTAButton::SetModelImage( const char *pszModel, float fDistance )
{
	m_bModelImage = true;
	m_nMaterial = -1;

	if ( m_pModelPanel == NULL )
	{
		m_pModelPanel = new CDOTA_Model_Panel( this, "CDOTAButtonModelImage");
	}
	
	if ( m_pModelPanel )
	{
		int x, y, wide, tall;
		GetBounds( x, y, wide, tall );

		m_pModelPanel->SetBounds( 0, 0, wide, tall );
		
		m_pModelPanel->SetModel( pszModel, fDistance );
		m_pModelPanel->SetMouseInputEnabled( false );
		m_pModelPanel->SetVisible( true );
	}
}

void CDOTAButton::SetModelAnim( const char *pszName )
{
	if ( m_pModelPanel )
	{
		m_pModelPanel->SetModelAnim( pszName );
	}
}

void CDOTAButton::SetTexture( const char *pszTextureName )
{
	if ( m_nMaterial == -1 )
	{
		m_nMaterial = surface()->CreateNewTextureID();
	}

	if ( m_pModelPanel )
	{
		m_bModelImage = false;
		m_pModelPanel->SetVisible( false );
	}
	
	surface()->DrawSetTextureFile( m_nMaterial, pszTextureName, true, false);
}

void CDOTAButton::DoClick( void )
{
	BaseClass::DoClick();

	PlayUISound( "General.SelectAction" );
}

void CDOTAButton::ManageCooldownTimer( void )
{
	if( m_bUsesCooldown == false )
		return;

	if( IsCooldownReady() )
	{
		SetText( "" );
		return;
	}

	char szStatStatus[512];
	wchar_t szStatus[512];
	szStatus[0] = '\0';

	int iSeconds = ceil( m_flCooldownEnd - gpGlobals->curtime );
	Q_snprintf( szStatStatus, sizeof( szStatStatus ), "%d", iSeconds );

	g_pVGuiLocalize->ConvertANSIToUnicode( szStatStatus, szStatus, sizeof( szStatus ) );

	SetText( szStatus );
}

void CDOTAButton::SetCooldownLength( float flLength ) 
{ 
	m_flCooldownLength = flLength;

	ManageCooldownTimer();
}

void CDOTAButton::OnTick( void )
{
	ManageCooldownTimer();
}

void CDOTAButton::ApplySettings( KeyValues *inResourceData )
{
	BaseClass::ApplySettings( inResourceData );

	const char *image =	inResourceData->GetString( "image", NULL );

	if ( image )
	{
		SetTexture( image );
	}
}

void CDOTAButton::SetTooltipText( const char *pText )
{
	GetTooltip()->SetTooltipDelay(100);
	GetTooltip()->SetText( pText );
}

void CDOTAButton::Paint( void )
{
	if ( m_nMaterial == -1 )
	{
		BaseClass::Paint();
		return;
	}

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

	Vector vColor = Vector( 255, 255, 255 );
	float flLerp = 1.0f;

	if ( IsDepressed() || m_bHasEnoughMana == false )
	{
		flLerp = 0.5f;
	}
	else if ( IsArmed() )
	{
		flLerp = 0.75f;
	}

	if ( IsMouseClickEnabled( MOUSE_LEFT ) == false && m_bIsPassive == false && IsCooldownReady() == true && m_bHasEnoughMana == true )
	{
		flLerp = 0.55f;
	}

	vColor = Lerp( flLerp, Vector( 0, 0, 0 ), vColor );

	Color color = Color( vColor.x, vColor.y, vColor.z, 255 );

	if ( IsCooldownReady() == true )
	{
		verts[0].Init( Vector2D( x, y ), uv11 );
		verts[1].Init( Vector2D( wide + x, y ), uv21 );
		verts[2].Init( Vector2D( wide + x, tall + y ), uv22 );
		verts[3].Init( Vector2D( x, tall + y ), uv12 );

		vgui::surface()->DrawSetTexture( m_nMaterial );
		vgui::surface()->DrawSetColor( color );
		vgui::surface()->DrawTexturedPolygon( 4, verts );
	}
	else
	{
		float flSeconds = MAX( 0, m_flCooldownEnd - gpGlobals->curtime );
		float flLength = MAX( 1, m_flCooldownLength );

		float flPercent = MAX( 0, (flSeconds / flLength ) );

		// first, just draw the whole thing inactive.
		verts[0].Init( Vector2D( x, y ), uv11 );
		verts[1].Init( Vector2D( wide + x, y ), uv21 );
		verts[2].Init( Vector2D( wide + x, tall + y ), uv22 );
		verts[3].Init( Vector2D( x, tall + y ), uv12 );

		vgui::surface()->DrawSetTexture( m_nMaterial );
		vgui::surface()->DrawSetColor( Color( 255, 255, 255, 255 ) );
		vgui::surface()->DrawTexturedPolygon( 4, verts );

		//Now draw cool down.
		vgui::surface()->DrawSetTexture( m_nMaterial );
		vgui::surface()->DrawSetColor( Color( 55, 55, 55, 255 ) );
		vgui::surface()->DrawTexturedPolygon( 4, verts );

		vgui::surface()->DrawSetTexture( m_nMaterial );
		vgui::surface()->DrawSetColor( color );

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
		float flEndAngle = flCompleteCircle * (1.0f - flPercent); // count DOWN (counter-clockwise)
		//	float flEndAngle = flCompleteCircle * flPercent; // count UP (clockwise)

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

	if ( m_bIsPassive )
	{
		verts[0].Init( Vector2D( x, y ), Vector2D( 0, 0 ) );
		verts[1].Init( Vector2D( wide + x, y ),  Vector2D( 1, 0 ) );
		verts[2].Init( Vector2D( wide + x, tall + y ),  Vector2D( 1, 1 ) );
		verts[3].Init( Vector2D( x, tall + y ),  Vector2D( 0, 1 ) );

		vgui::surface()->DrawSetTexture( m_nPassiveMaterial );
		vgui::surface()->DrawSetColor( Color( 200, 200, 200, 255 ) );
		vgui::surface()->DrawTexturedPolygon( 4, verts );
	}

	BaseClass::Paint();

}
