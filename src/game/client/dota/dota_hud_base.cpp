//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"
#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "ienginevgui.h"
#include "hudelement.h"
#include <vgui/ILocalize.h>
#include <vgui/ISurface.h>
#include <vgui/IVGUI.h>
#include <vgui_controls/EditablePanel.h>
#include "iclientmode.h"
#include "dota_in_main.h"
#include "in_buttons.h"
#include "c_dota_player.h"
#include "clientmode_dota.h"
#include "c_te_legacytempents.h"
#include "tempent.h"
#include "c_dota_fog_of_war.h"
#include "view.h"
#include "vgui_controls/ImagePanel.h"
#include <vgui/IInput.h>
#include "iinput.h"
#include "c_dota_npc_base.h"
#include "c_dota_base_ability.h"
#include "dota_hud_base.h"
#include "viewrender.h"
#include "debugoverlay_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

extern ConVar cl_sidespeed;

bool FindBestSelection( float fScreenX, float fScreenY, Vector *pHitLocation, C_BaseEntity **ppEnt, int iUnitTargetType, int iMask = MASK_SHOT );
void CreateLocationPing( Vector vPosition, int iPlayer, bool bLocalPlayer );

ConVar dota_fog_temp( "dota_fog_temp", "1", FCVAR_NONE, "Crummy fog of war visual representation." );

static CDOTAHUDDataManager s_DOTAHUDDataManager;

CDOTAHUDDataManager *DOTAHUDDataManager()
{
	return &s_DOTAHUDDataManager;
}

//=============================================================================
//
// HUD Data Manager.
//

//-----------------------------------------------------------------------------
// Purpose: Constructor.
//-----------------------------------------------------------------------------
CDOTAHUDDataManager::CDOTAHUDDataManager()
{

}


//-----------------------------------------------------------------------------
// Purpose: Destructor.
//-----------------------------------------------------------------------------
CDOTAHUDDataManager::~CDOTAHUDDataManager()
{
	m_HUDStringPool.FreeAll();
}




//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudDOTABase : public CHudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTABase, vgui::EditablePanel );

public:
	CHudDOTABase( const char *pElementName );

	virtual bool ShouldDraw( void ) { return true; }
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void Paint( void );

	virtual void OnMousePressed( MouseCode code );
	virtual void OnMouseReleased( MouseCode code);
	virtual void OnCursorExited( void );

	Vector	MoveCameraViaMouse( void );

	void DrawCastBehaviorRangeLimit( void );

	MouseCode GetMouseButtonDown( void ) { return m_MouseButtonDown; }
	CUtlReference<CNewParticleEffect> m_pRangeFinderEffect;

private:
	MouseCode m_MouseButtonDown;

	vgui::ImagePanel *m_pBackgroundImage;

	int  m_iDragStart[2];
	Vector m_vDragStartView;
};

DECLARE_HUDELEMENT( CHudDOTABase );


void CHudDOTABase::OnMousePressed(MouseCode code)
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL )
		return;

	int x,y, wide, tall;
	GetBounds( x, y, wide, tall );

	int current_posx, current_posy;
	::input->GetFullscreenMousePos(&current_posx, &current_posy);

	C_DOTAPlayer::GetLocalDOTAPlayer()->ProcessMouseClick( code, false );	

	if ( m_MouseButtonDown == BUTTON_CODE_NONE )
	{
		m_MouseButtonDown = code;

		if ( m_MouseButtonDown == MOUSE_MIDDLE )
		{
			float	mx, my;
			int current_posx, current_posy;

			::input->GetFullscreenMousePos(&current_posx, &current_posy);

			// Filter, etc. the delta values and place into mouse_x and mouse_y
			DOTAInput()->GetDelta( 0, current_posx, current_posy, &mx, &my );
		}
	}

	if ( m_MouseButtonDown == MOUSE_LEFT && (vgui::input()->IsKeyDown( KEY_LALT ) || vgui::input()->IsKeyDown( KEY_RALT ) ) )
	{
		CreateLocationPing( DOTAInput()->GetCrosshairTracePos(), C_DOTAPlayer::GetLocalDOTAPlayer()->entindex(), true );
	}

	if ( m_MouseButtonDown == MOUSE_MIDDLE )
	{
		m_vDragStartView = MainViewOrigin( 0 );
		m_iDragStart[0] = current_posx;
		m_iDragStart[1] = current_posy;
	}
}

void CHudDOTABase::OnMouseReleased(MouseCode code)
{
	if ( m_MouseButtonDown == code )
	{
		m_MouseButtonDown = BUTTON_CODE_NONE;
	}
}

void CHudDOTABase::OnCursorExited( void )
{
	m_MouseButtonDown = BUTTON_CODE_NONE;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHudDOTABase::CHudDOTABase( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudDOTABase" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::SETUP_PANEL( this );

	// fill the screen
	int iWidth, iTall;
	GetHudSize(iWidth, iTall);
	SetSize( iWidth, iTall );
	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	m_pBackgroundImage = new vgui::ImagePanel( this, "Background" );
}

void CHudDOTABase::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings(pScheme);

	LoadControlSettings( "resource/UI/HUD_Base.res" );

	SetBorder( pScheme->GetBorder( "ComboBoxBorder" ) );

	if ( m_pBackgroundImage )
	{
		m_pBackgroundImage->SetMouseInputEnabled( false );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTABase::DrawCastBehaviorRangeLimit( void )
{
	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == NULL || C_DOTAPlayer::GetLocalDOTAPlayer()->GetClickBehaviors() != DOTA_CLICK_BEHAVIOR_CAST )
	{
		if ( m_pRangeFinderEffect )
		{
			m_pRangeFinderEffect->StopEmission( false, true );
			m_pRangeFinderEffect = NULL;
		}
		return;
	}

	if ( C_DOTAPlayer::GetLocalDOTAPlayer()->GetClickBehaviors() == DOTA_CLICK_BEHAVIOR_CAST )
	{
		C_DOTA_BaseNPC *pBaseNPC = ToDOTABaseNPC( GetLocalPlayerSelectedUnit() );

		if ( pBaseNPC == NULL )
			return;

		C_DOTABaseAbility *pAbility = dynamic_cast<C_DOTABaseAbility*>(C_DOTAPlayer::GetLocalDOTAPlayer()->GetActiveAbility() );

		if ( pAbility == NULL )
			return;

		Vector vDirection = DOTAInput()->GetCrosshairTracePos() - pBaseNPC->GetAbsOrigin();
		float flLength = vDirection.Length2D();

		int x_unit, y_unit;
		GetVectorInScreenSpace( pBaseNPC->GetAbsOrigin(), x_unit, y_unit );

		int x_cursor, y_cursor;
		GetVectorInScreenSpace( DOTAInput()->GetCrosshairTracePos(), x_cursor, y_cursor );

		if ( !m_pRangeFinderEffect )
		{
			m_pRangeFinderEffect = pBaseNPC->ParticleProp()->Create( "range_finder", PATTACH_ABSORIGIN_FOLLOW );
		}

		if ( flLength > pAbility->GetCastRange() && pAbility->GetCastRange() != 0 )
		{
			VectorNormalize( vDirection );

			Vector vLimit =  pBaseNPC->GetAbsOrigin() + vDirection * (flLength - pAbility->GetCastRange() ) + Vector ( 0, 0 , 32 );
			
			if ( m_pRangeFinderEffect )
			{
				m_pRangeFinderEffect->SetControlPoint( 1, vLimit );
				m_pRangeFinderEffect->SetControlPoint( 2, DOTAInput()->GetCrosshairTracePos() + Vector ( 0, 0 , 32 ) );
			}		
		}
		else
		{
			if ( m_pRangeFinderEffect )
			{
				m_pRangeFinderEffect->SetControlPoint( 1, pBaseNPC->GetAbsOrigin() + Vector ( 0, 0 , 32 ) );
				m_pRangeFinderEffect->SetControlPoint( 2, DOTAInput()->GetCrosshairTracePos() + Vector ( 0, 0 , 32 ) );
			}	
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTABase::Paint( void )
{
	// fill the screen
	int iWidth, iTall;
	GetHudSize(iWidth, iTall);
	SetSize( iWidth, iTall );

	DrawCastBehaviorRangeLimit();
}


ConVar dota_camera_drag_speed( "dota_camera_drag_speed", "1" );

Vector CHudDOTABase::MoveCameraViaMouse( void )
{
	if ( m_MouseButtonDown != MOUSE_MIDDLE )
		return vec3_origin;

	int current_posx, current_posy;
	::input->GetFullscreenMousePos(&current_posx, &current_posy);
	
	int x, y;
	engine->GetScreenSize( x, y );
	x = x >> 1;
	y = y >> 1;

	float mx, my;
	mx = m_iDragStart[0] - x;
	my = m_iDragStart[1] - y;
	float mx_ratio =((float) mx) / ((float) x);
	float my_ratio =((float) my) / ((float) y);

	C_BaseEntity *pEnt;
	Vector vStart;

	float flLength = (Vector( m_iDragStart[0], m_iDragStart[1], 0 ) - Vector( current_posx, current_posy, 0 )).Length2D() * dota_camera_drag_speed.GetFloat();

	// grab the location of the world directly underneath the crosshair
	FindBestSelection( -mx_ratio * 0.5f, -my_ratio * 0.5f, &vStart, &pEnt, DOTA_UNIT_TARGET_NONE, MASK_SOLID_BRUSHONLY );

	Vector vEnd;

	mx, my;
	mx = current_posx - x;
	my = current_posy - y;
	mx_ratio =((float) mx) / ((float) x);
	my_ratio =((float) my) / ((float) y);

	FindBestSelection( -mx_ratio * 0.5f, -my_ratio * 0.5f, &vEnd, &pEnt, DOTA_UNIT_TARGET_NONE, MASK_SOLID_BRUSHONLY  );

	Vector vDirection = (vStart -vEnd);
	vDirection.z = 0;
	
	if ( vDirection != vec3_origin )
	{
		return m_vDragStartView + vDirection.Normalized() * flLength;
	}

	return vec3_origin;
}


Vector MoveCameraViaMiddleMouse( void )
{
	CHudDOTABase *pCursor = (CHudDOTABase*)GET_HUDELEMENT( CHudDOTABase );

	if ( pCursor )
	{
		return pCursor->MoveCameraViaMouse();
	}

	return vec3_origin;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHUDImageTest : public CHudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHUDImageTest, vgui::EditablePanel );

public:
	CHUDImageTest( const char *pElementName );

	virtual bool ShouldDraw( void ) { return true; }
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void Paint( void );

private:
	int m_iImage;
};

DECLARE_HUDELEMENT( CHUDImageTest );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CHUDImageTest::CHUDImageTest( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "CHUDImageTest" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::SETUP_PANEL( this );

	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );

	// fill the screen
	int iWidth, iTall;
	GetHudSize(iWidth, iTall);
	SetSize( iWidth, iTall );
	SetMouseInputEnabled( false );
	SetKeyBoardInputEnabled( false );
	m_iImage = -1;

}

ConVar dota_test_texturename( "dota_test_texturename", "vgui/dota_test" );
ConVar dota_test_alpha( "dota_test_alpha", "175" );
ConVar dota_test_on( "dota_test_on", "0" );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHUDImageTest::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings(pScheme);

	if ( m_iImage == -1 )
	{
		m_iImage = surface()->CreateNewTextureID();
	}

	surface()->DrawSetTextureFile( m_iImage, dota_test_texturename.GetString(), true, false);
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHUDImageTest::Paint( void )
{
	SetBgColor( Color( 0, 0, 0, 0 ) );
	SetFgColor( Color( 0, 0, 0, 0 ) );

	if ( dota_test_on.GetBool() == false )
		return;

	// fill the screen
	int iWidth, iTall;
	GetHudSize(iWidth, iTall);
	SetSize( iWidth, iTall );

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

	if ( m_iImage != -1 )
	{
		vgui::surface()->DrawSetTexture( m_iImage );
		vgui::surface()->DrawSetColor( Color( 255, 255, 255, dota_test_alpha.GetInt() ) );
		vgui::surface()->DrawTexturedPolygon( 4, verts );
	}

}