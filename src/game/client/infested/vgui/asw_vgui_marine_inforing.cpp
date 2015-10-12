//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include <vgui/isurface.h>
#include "hudelement.h"
#include "iclientmode.h"
#include "ienginevgui.h"
//#include <coordsize.h>
//#include "hud_macros.h"
#include "vgui/ivgui.h"
#include "vgui/ilocalize.h"
#include <vgui_controls/ImagePanel.h>
//#include "mapoverview.h"
#include "asw_vgui_marine_inforing.h"
//#include "iclientvehicle.h"

#define INFORING_DOT_NORMAL		0
#define INFORING_IGNORE_Z			(1<<6)	//always draw this item as if it was at the same Z as the player
#define INFORING_MAX_GHOST_ALPHA	25

DECLARE_VGUI_SCREEN_FACTORY( CHudInfoRing, "marine_inforing_panel" );

//#define INFORING_PANEL_MATERIAL			"vgui/screens/inforing"
#define INFORING_PANEL_MATERIAL			"vgui/screens/vgui_bg"
//#define INFORING_CONTACT_LAMBDA_MATERIAL	"vgui/icons/icon_lambda"	// Lambda cache
//#define INFORING_CONTACT_BUSTER_MATERIAL	"vgui/icons/icon_buster"	// Striderbuster
//#define INFORING_CONTACT_STRIDER_MATERIAL	"vgui/icons/icon_strider"	// Strider
//#define INFORING_CONTACT_DOG_MATERIAL		"vgui/icons/icon_dog"		// Dog
//#define INFORING_CONTACT_BASE_MATERIAL		"vgui/icons/icon_base"		// Ally base

static CHudInfoRing *s_InfoRing = NULL;

CHudInfoRing *GetHudInfoRing()
{
	return s_InfoRing;
}

//---------------------------------------------------------
//---------------------------------------------------------
CHudInfoRing::CHudInfoRing( vgui::Panel *parent, const char *panelName )
	: BaseClass( parent, panelName, vgui::scheme()->LoadSchemeFromFileEx( enginevgui->GetPanel( PANEL_CLIENTDLL ), "resource/SwarmScheme.res", "BaseSettings" ) ) 
{
	m_pMarine = NULL;

	m_pTestImagePanel = new vgui::ImagePanel( this, "WeaponImagePanel" );
	m_pTestImagePanel->SetShouldScaleImage( true );

	/*
	m_iImageID = -1;
	m_textureID_IconLambda = -1;
	m_textureID_IconBuster = -1;
	m_textureID_IconStrider = -1;
	m_textureID_IconDog = -1;
	m_textureID_IconBase = -1;
	*/
}

//---------------------------------------------------------
//---------------------------------------------------------
CHudInfoRing::~CHudInfoRing()
{
	s_InfoRing = NULL;
}

//DECLARE_HUDELEMENT( CHudInfoRing );

//---------------------------------------------------------
//---------------------------------------------------------
bool CHudInfoRing::Init( KeyValues* pKeyValues, VGuiScreenInitData_t* pInitData )
{
	// Make sure we get ticked...
	vgui::ivgui()->AddTickSignal( GetVPanel() );

	bool result = BaseClass::Init( pKeyValues, pInitData );

	//ClearAllInfoRingContacts();
	s_InfoRing = this;

	m_ghostAlpha = 0;
	m_flTimeStartGhosting = gpGlobals->curtime + 1.0f;

	SetPaintBackgroundEnabled(true);
	SetBgColor(Color(0,0,255,255));
	SetFgColor(Color(255,255,255,255));

	// do a single think so we hide any panels that shouldn't be showing
	OnThink();

	return result;
}

//-----------------------------------------------------------------------------
// Frame-based update
//-----------------------------------------------------------------------------
void CHudInfoRing::OnTick()
{
	BaseClass::OnTick();

	SetVisible( true );
}

void CHudInfoRing::OnThink()
{
	// do the health update here
	m_pTestImagePanel->SetVisible( true );
	m_pTestImagePanel->SetImage( "class_icons/medic" );
}

//void CHudInfoRing::ApplySchemeSettings(IScheme *pScheme)
//{
//	BaseClass::ApplySchemeSettings(pScheme);	
//
//}

void CHudInfoRing::PerformLayout()
{
	BaseClass::PerformLayout();	

	int x, y, w, h;
	GetBounds( x, y, w, h );

	m_pTestImagePanel->SetBounds( x, y, w, h );
}

/*
//---------------------------------------------------------
//---------------------------------------------------------
void CHudInfoRing::MsgFunc_UpdateInfoRing(bf_read &msg )
{
}

//---------------------------------------------------------
// Purpose: Register a inforing contact in the list of contacts
//---------------------------------------------------------
void CHudInfoRing::AddInfoRingContact( const Vector &vecOrigin, int iType, float flTimeToLive )
{
	if( m_iNumInfoRingContacts == INFORING_MAX_CONTACTS )
		return;

	Vector v = vecOrigin;
	int iExistingContact = FindInfoRingContact( vecOrigin );

	if( iExistingContact > -1 )
	{
		// Just update this contact.
		m_inforingContacts[iExistingContact].m_flTimeToRemove = gpGlobals->curtime + flTimeToLive;
		return;
	}

	m_inforingContacts[m_iNumInfoRingContacts].m_vecOrigin = vecOrigin;
	m_inforingContacts[m_iNumInfoRingContacts].m_iType = iType;
	m_inforingContacts[m_iNumInfoRingContacts].m_flTimeToRemove = gpGlobals->curtime + flTimeToLive;
	m_iNumInfoRingContacts++;
}

//---------------------------------------------------------
// Purpose: Search the contact list for a specific contact
//---------------------------------------------------------
int CHudInfoRing::FindInfoRingContact( const Vector &vecOrigin )
{
	for( int i = 0 ; i < m_iNumInfoRingContacts ; i++ )
	{
		if( m_inforingContacts[ i ].m_vecOrigin == vecOrigin )
			return i;
	}

	return -1;
}

//---------------------------------------------------------
// Purpose: Go through all inforing targets and see if any
//			have expired. If yes, remove them from the
//			list.
//---------------------------------------------------------
void CHudInfoRing::MaintainInfoRingContacts()
{
	bool bKeepWorking = true;
	while( bKeepWorking )
	{
		bKeepWorking = false;
		for( int i = 0 ; i < m_iNumInfoRingContacts ; i++ )
		{
			CInfoRingContact *pContact = &m_inforingContacts[ i ];
			if( gpGlobals->curtime >= pContact->m_flTimeToRemove )
			{
				// Time for this guy to go. Easiest thing is just to copy the last element 
				// into this element's spot and then decrement the count of entities.
				bKeepWorking = true;

				m_inforingContacts[ i ] = m_inforingContacts[ m_iNumInfoRingContacts - 1 ];
				m_iNumInfoRingContacts--;
				break;
			}
		}
	} 
}
*/
//---------------------------------------------------------
//---------------------------------------------------------
void CHudInfoRing::SetVisible(bool state)
{
	BaseClass::SetVisible(state);

	//if( GetMapOverView()  &&  GetMapOverView()->GetMode() == CMapOverview::MAP_MODE_INFORING )
	//{
		// We are the hud element still, but he is in charge of the new style now.
	//	GetMapOverView()->SetVisible( state );		
	//}
}

//#define INFORING_BLIP_FADE_TIME 1.0f
//#define INFORING_USE_ICONS			1
//---------------------------------------------------------
// Purpose: Draw the inforing panel.
//			We're probably doing too much other work in here
//---------------------------------------------------------
//void CHudInfoRing::Paint()
//{
//	BaseClass:Paint();
//}
/*
ConVar inforing_range("inforing_range", "3000" ); // 180 feet
//---------------------------------------------------------
// Scale maps the distance of the target from the inforing 
// source. 
//
//		1.0 = target at or beyond inforing range.
//		0.5 = target at (inforing_range * 0.5) units distance
//		0.25 = target at (inforing_range * 0.25) units distance
//		-etc-
//---------------------------------------------------------
bool CHudInfoRing::WorldToInfoRing( const Vector location, const Vector origin, const QAngle angles, float &x, float &y, float &z_delta, float &scale )
{
	bool bInRange = true;

	float x_diff = location.x - origin.x;
	float y_diff = location.y - origin.y;

	// Supply epsilon values to avoid divide-by-zero
	if(x_diff == 0)
		x_diff = 0.00001f;

	if(y_diff == 0)
		y_diff = 0.00001f;

	int iInfoRingRadius = GetWide();									//width of the panel
	float fRange = inforing_range.GetFloat();

	// This magic /2.15 makes the inforing scale seem smaller than the VGUI panel so the icons clamp
	// to the outer ring in the inforing graphic, not the very edge of the panel itself.
	float fScale = (iInfoRingRadius/2.15f) / fRange;					

	float flOffset = atan(y_diff/x_diff);
	flOffset *= 180;
	flOffset /= M_PI;

	if ((x_diff < 0) && (y_diff >= 0))
		flOffset = 180 + flOffset;
	else if ((x_diff < 0) && (y_diff < 0))
		flOffset = 180 + flOffset;
	else if ((x_diff >= 0) && (y_diff < 0))
		flOffset = 360 + flOffset;

	y_diff = -1*(sqrt((x_diff)*(x_diff) + (y_diff)*(y_diff)));
	x_diff = 0;

	flOffset = angles.y - flOffset;

	flOffset *= M_PI;
	flOffset /= 180;		// now theta is in radians

	// Transform relative to inforing source
	float xnew_diff = x_diff * cos(flOffset) - y_diff * sin(flOffset);
	float ynew_diff = x_diff * sin(flOffset) + y_diff * cos(flOffset);

	if ( (-1 * y_diff) > fRange )
	{
		float flScale;

		flScale = ( -1 * y_diff) / fRange;

		xnew_diff /= (flScale);
		ynew_diff /= (flScale);

		bInRange = false;

		scale = 1.0f;
	}
	else
	{
		// scale
		float flDist = sqrt( ((xnew_diff)*(xnew_diff) + (ynew_diff)*(ynew_diff)) );
		scale = flDist / fRange;
	}


	// Scale the dot's position to match inforing scale
	xnew_diff *= fScale;
	ynew_diff *= fScale;

	// Translate to screen coordinates
	x = (iInfoRingRadius/2) + (int)xnew_diff;
	y = (iInfoRingRadius/2) + (int)ynew_diff;
	z_delta = 0.0f;

	return bInRange;
}

void CHudInfoRing::DrawPositionOnInfoRing( Vector vecPos, C_BasePlayer *pLocalPlayer, int type, int flags, int r, int g, int b, int a )
{
	float x, y, z_delta;
	int iBaseDotSize = 3;

	QAngle viewAngle = pLocalPlayer->EyeAngles();

	if( m_pMarine != NULL )
	{
		viewAngle = m_pMarine->GetAbsAngles();
		viewAngle.y += 90.0f;
	}

	float flScale;

	WorldToInfoRing( vecPos, pLocalPlayer->GetAbsOrigin(), viewAngle, x, y, z_delta, flScale );

	if( flags & INFORING_IGNORE_Z )
		z_delta = 0;

	switch( type )
	{
	case INFORING_CONTACT_GENERIC:
		r =	255;	g = 170;	b = 0;
		iBaseDotSize *= 2;
		break;
	case INFORING_CONTACT_MAGNUSSEN_RDU:
		r =	0;		g = 200;	b = 255;
		iBaseDotSize *= 2;
		break;
	case INFORING_CONTACT_ENEMY:
		r = 255;	g = 0;	b = 0;
		iBaseDotSize *= 2;
		break;
	case INFORING_CONTACT_LARGE_ENEMY:
		r = 255;	g = 0;	b = 0;
		iBaseDotSize *= 3;
		break;
	}

	DrawInfoRingDot( x, y, z_delta, iBaseDotSize, flags, r, g, b, a );
}

//---------------------------------------------------------
// Purpose: Compute the proper position on the inforing screen
//			for this object's position relative to the player.
//			Then draw the icon in the proper location on the
//			inforing screen.
//---------------------------------------------------------
#define INFORING_ICON_MIN_SCALE	0.75f
#define INFORING_ICON_MAX_SCALE	1.0f
void CHudInfoRing::DrawIconOnInfoRing( Vector vecPos, C_BasePlayer *pLocalPlayer, int type, int flags, int r, int g, int b, int a )
{
	float x, y, z_delta;
	int wide, tall;

	// for 'ghosting' CRT effects:
	int xmod;
	int ymod;
	int xoffset;
	int yoffset;

	// Assume we're going to use the player's location and orientation
	QAngle viewAngle = pLocalPlayer->EyeAngles();
	Vector viewOrigin = pLocalPlayer->GetAbsOrigin();

	// However, happily use those of the vehicle if available!
	if( m_pMarine != NULL )
	{
		viewAngle = m_pMarine->GetAbsAngles();
		viewAngle.y += 90.0f;
		viewOrigin = m_pMarine->WorldSpaceCenter();
	}

	float flScale;

	WorldToInfoRing( vecPos, viewOrigin, viewAngle, x, y, z_delta, flScale );

	flScale = RemapVal( flScale, 1.0f, 0.0f, INFORING_ICON_MIN_SCALE, INFORING_ICON_MAX_SCALE );

	// Get the correct icon for this type of contact
	int iTextureID_Icon = -1;

	switch( type )
	{
	case INFORING_CONTACT_GENERIC:
		iTextureID_Icon = m_textureID_IconLambda;
		break;
	case INFORING_CONTACT_MAGNUSSEN_RDU:
		iTextureID_Icon = m_textureID_IconBuster;
		break;
	case INFORING_CONTACT_LARGE_ENEMY:
	case INFORING_CONTACT_ENEMY:
		iTextureID_Icon = m_textureID_IconStrider;
		break;
	case INFORING_CONTACT_DOG:
		iTextureID_Icon = m_textureID_IconDog;
		break;
	case INFORING_CONTACT_ALLY_INSTALLATION:
		iTextureID_Icon = m_textureID_IconBase;
		break;
	default:
		return;
		break;
	}

	vgui::surface()->DrawSetColor( r, g, b, a );
	vgui::surface()->DrawSetTexture( iTextureID_Icon );
	vgui::surface()->DrawGetTextureSize( iTextureID_Icon, wide, tall );

	wide = ( int((float)wide * flScale) );
	tall = ( int((float)tall * flScale) );

	if( type == INFORING_CONTACT_LARGE_ENEMY )
	{
		wide *= 2;
		tall *= 2;
	}

	// Center the icon around its position.
	x -= (wide >> 1);
	y -= (tall >> 1);

	vgui::surface()->DrawTexturedRect(x, y, x+wide, y+tall);

	// Draw the crt 'ghost' if the icon is not pegged to the outer rim
	if( flScale > INFORING_ICON_MIN_SCALE && m_ghostAlpha > 0 )
	{
		vgui::surface()->DrawSetColor( r, g, b, m_ghostAlpha );
		xmod = RandomInt( 1, 4 );
		ymod = RandomInt( 1, 4 );
		xoffset = RandomInt( -1, 1 );
		yoffset = RandomInt( -1, 1 );
		x -= (xmod - xoffset);
		y -= (ymod - yoffset);
		wide += (xmod + xoffset);
		tall += (ymod + yoffset);
		vgui::surface()->DrawTexturedRect(x, y, x+wide, y+tall);
	}
}

void CHudInfoRing::FillRect( int x, int y, int w, int h )
{
	int panel_x, panel_y, panel_w, panel_h;
	GetBounds( panel_x, panel_y, panel_w, panel_h );
	vgui::surface()->DrawFilledRect( x, y, x+w, y+h );
}

void CHudInfoRing::DrawInfoRingDot( int x, int y, float z_diff, int iBaseDotSize, int flags, int r, int g, int b, int a )
{
	vgui::surface()->DrawSetColor( r, g, b, a );

	if ( z_diff < -128 ) // below the player
	{
		z_diff *= -1;

		if ( z_diff > 3096 )
		{
			z_diff = 3096;
		}

		int iBar = (int)( z_diff / 400 ) + 2;

		// Draw an upside-down T shape to symbolize the dot is below the player.

		iBaseDotSize /= 2;

		//horiz
		FillRect( x-(2*iBaseDotSize), y, 5*iBaseDotSize, iBaseDotSize );

		//vert
		FillRect( x, y - iBar*iBaseDotSize, iBaseDotSize, iBar*iBaseDotSize );
	}
	else if ( z_diff > 128 ) // above the player
	{
		if ( z_diff > 3096 )
		{
			z_diff = 3096;
		}

		int iBar = (int)( z_diff / 400 ) + 2;

		iBaseDotSize /= 2;
		
		// Draw a T shape to symbolize the dot is above the player.

		//horiz
		FillRect( x-(2*iBaseDotSize), y, 5*iBaseDotSize, iBaseDotSize );

		//vert
		FillRect( x, y, iBaseDotSize, iBar*iBaseDotSize );
	}
	else 
	{
		FillRect( x, y, iBaseDotSize, iBaseDotSize );
	}
}
*/