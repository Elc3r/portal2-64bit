//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#include "cbase.h"
#include <vgui/isurface.h>
#include <vgui/ILocalize.h>
#include "dota_shareddefs.h"
#include "dota_minimap.h"
#include "c_playerresource.h"	
#include "usermessages.h"
#include "coordsize.h"
#include "clientmode.h"
#include <vgui_controls/AnimationController.h>
#include "voice_status.h"
#include "spectatorgui.h"
#include "view.h"
#include "c_dota_npc_base.h"
#include "dota_in_main.h"
#include "c_dota_player.h"
#include "c_dota_npc_base.h"
#include "c_dota_fog_of_war.h"
#include "c_dota_player_resource.h"
#include "clientmode_dota.h"
#include <vgui/IInput.h>
#include "iinput.h"
#include "dota_camera.h"

using namespace vgui;

#define DOTA_MINIMAP_CAMERA_OFFSET_Y 30

CDOTAMapOverview *GetDOTAOverview( void )
{
	return dynamic_cast<CDOTAMapOverview *>(GetMapOverView());
}

extern ConVar _overview_mode;
ConVar _cl_minimapzoom( "_cl_minimapzoom", "1", FCVAR_ARCHIVE );
ConVar _overview_mode( "_overview_mode", "1", FCVAR_ARCHIVE, "Overview mode - 0=off, 1=inset, 2=full\n", true, 0, true, 2 );

ConVar dota_minimap_ping_duration( "dota_minimap_ping_duration", "2", FCVAR_ARCHIVE );


void CreateLocationPing( Vector vPosition, int iPlayer, bool bLocalPlayer );

void UpdateMinimapNPC( C_DOTA_BaseNPC *pNPC, bool bRemove )
{
	CDOTAMapOverview *pOverview = (CDOTAMapOverview *)GET_HUDELEMENT( CDOTAMapOverview );

	if ( g_pDOTAPlayerResource == NULL )
		return;

	Color color;
	float flSize = 220;

	const char *pszMapIcon = "vgui/hud/minimap_herocircle";

	if ( IsFriendOfLocalPlayer( pNPC ) )
	{
		color = Color( 0, 255, 0, 255 );
	}
	else if ( IsEnemyOfLocalPlayer( pNPC ) )
	{
		color = Color( 255, 0, 0, 255 );

		if ( pNPC->IsHero() )
		{
			pszMapIcon = "vgui/hud/minimap_enemyicon";
		}
	}
	else
	{
		return;
	}

	if ( pNPC->IsHero() )
	{
		flSize = 375;

		if ( pNPC->GetOwnerEntity() )
		{
			color = g_pDOTAPlayerResource->GetPlayerColor( pNPC->GetOwnerEntity() );
		}
	}

	if ( !pNPC->IsAlive() )
	{
		flSize = 0;
	}

	if ( pOverview )
	{
		if ( bRemove )
		{
			pOverview->RemoveObjectByIndex( pNPC->entindex() );
		}
		else
		{
			 int iObjectID = pOverview->AddObject( pszMapIcon, pNPC->entindex(), -1 );

			 pOverview->SetObjectText( iObjectID, 0, color );
			 pOverview->SetObjectIconColor( iObjectID, color );
			 pOverview->SetObjectIcon( iObjectID, pszMapIcon, flSize );
		}
	}
}


void MsgFunc_LocationPing( bf_read &msg ) 
{
	int iPingPlayer = msg.ReadShort();
	
	int x = msg.ReadSBitLong( COORD_INTEGER_BITS-1 ) * 4;
	int y = msg.ReadSBitLong( COORD_INTEGER_BITS-1 ) * 4;

	CreateLocationPing( Vector( x, y, 0 ), iPingPlayer, false );
}


void MsgFunc_MapLine( bf_read &msg ) 
{
	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( pPlayer == NULL )
		return;

	int player_index = msg.ReadShort();	
	int world_x	= msg.ReadSBitLong( COORD_INTEGER_BITS-1 ) * 4;
	int world_y	= msg.ReadSBitLong( COORD_INTEGER_BITS-1 ) * 4;
	bool link = !!msg.ReadOneBit();

	CDOTAMapOverview *pMiniMap = (CDOTAMapOverview*)GET_HUDELEMENT( CDOTAMapOverview );

	if ( pMiniMap )
	{
		// make the HUD store it
		DOTAMapLine line;
		line.player_index = player_index;
		line.worldpos.x = world_x;
		line.worldpos.y = world_y;
		line.created_time = gpGlobals->curtime;
		line.bLink = !link;
		
		pMiniMap->m_MapLines.AddToTail(line);
	}
}

//--------------------------------
// map border ?
// icon minimum zoom
// flag swipes
// grenades
// chatting icon
// voice com icon
//---------------------------------

DECLARE_HUDELEMENT( CDOTAMapOverview );

CDOTAMapOverview::CDOTAMapOverview( const char *pElementName ) : BaseClass( pElementName )
{
	InitTeamColorsAndIcons();
	m_flIconSize = 96.0f;
	m_iLastMode = MAP_MODE_INSET;
	
	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	usermessages->HookMessage( "LocationPing", MsgFunc_LocationPing );
	usermessages->HookMessage( "MapLine", MsgFunc_MapLine );

	m_nWhiteTexture = vgui::surface()->CreateNewTextureID();
	vgui::surface()->DrawSetTextureFile( m_nWhiteTexture, "vgui/white" , true, false);
}

void CDOTAMapOverview::VidInit( void )
{
	BaseClass::VidInit();
	m_positions.RemoveAll();

	m_fLastMapLine = gpGlobals->curtime;
	m_bDrawingMapLines = false;
}

void CDOTAMapOverview::ApplySchemeSettings(vgui::IScheme *scheme)
{
	BaseClass::ApplySchemeSettings( scheme );

	UpdateSizeAndPosition();
}

void CDOTAMapOverview::UpdateEntityPosition( int iEntIndex, Vector vOrigin, bool bAlive, bool bHero, int iTeam )
{
	CMiniMapPositions newposition;
	newposition.m_iIndex = iEntIndex;
	newposition.m_vPosition = vOrigin;
	newposition.m_bIsHero = bHero;
	newposition.m_iTeam = iTeam;

	int i = m_positions.Find( newposition );

	if ( m_positions.IsValidIndex( i ) )
	{
		if ( bAlive == true )
		{
			CMiniMapPositions *updatingposition = &m_positions[i];
			updatingposition->m_vPosition = vOrigin;
		}
		else
		{
			m_positions.Remove( i );
		}
	}
	else
	{
		if ( bAlive == true )
		{
			m_positions.AddToTail( newposition );
		}
	}
}

void CDOTAMapOverview::InitTeamColorsAndIcons()
{
	BaseClass::InitTeamColorsAndIcons();
}

void CDOTAMapOverview::DrawCamera()
{
	surface()->DrawSetColor( 175, 175, 175, 255 );

	Vector2D center = WorldToMap( CurrentViewOrigin() );
	Vector2D drawpos = MapToPanel( center );

	surface()->DrawLine( drawpos.x - 15, drawpos.y - 10, drawpos.x + 15, drawpos.y - 10 );
	surface()->DrawLine( drawpos.x - 15, drawpos.y - 25, drawpos.x + 15, drawpos.y  - 25 );

	surface()->DrawLine( drawpos.x - 15, drawpos.y - 25, drawpos.x - 15, drawpos.y - 10 );
	surface()->DrawLine( drawpos.x + 15, drawpos.y - 10, drawpos.x + 15, drawpos.y - 25 );
}

void CDOTAMapOverview::Paint( void )
{
	BaseClass::Paint();
	
	DrawFoW();

	//Draw minimap pings
	DrawPings();

	DrawMapLines();

	SetZPos( -5 );
}

void CDOTAMapOverview::UpdateObjects()
{
	for ( int i = 0; i < m_Objects.Count(); i++ )
	{
		MapObject_t *obj = &m_Objects[i];

		if ( obj->endtime > 0 && obj->endtime < gpGlobals->curtime )
		{
			m_Objects.Remove( i );
			i--;
			continue;
		}

		if ( obj->index <= 0 )
			continue;

		C_BaseEntity *entity = ClientEntityList().GetEnt( obj->index );

		if ( !entity )
			continue;

		C_DOTA_BaseNPC *pNPC = ToDOTABaseNPC( entity );
		if ( pNPC && pNPC->IsHero() )
		{
			UpdateMinimapNPC( pNPC, false );
		}

		obj->position = entity->GetAbsOrigin();
		obj->angle = vec3_angle;
	}
}

void CDOTAMapOverview::DrawPings( )
{
	surface()->DrawSetTextFont( m_hIconFont );

	for (int i=0; i<m_Objects.Count(); i++)
	{
		MapObject_t *obj = &m_Objects[i];

		if ( !(obj->flags & MAP_OBJECT_DONT_DRAW) )
			continue;

		const char *text = NULL;

		if ( Q_strlen(obj->name) > 0 )
			text = obj->name;

		MapObject_t tempObj = *obj;
		tempObj.text = text;
		tempObj.statusColor = obj->color;

		float flAlpha = RemapValClamped( tempObj.endtime - gpGlobals->curtime, dota_minimap_ping_duration.GetFloat(), 0, 255, 0 );
		//float flSize = RemapValClamped( tempObj.endtime - gpGlobals->curtime, dota_minimap_ping_duration.GetFloat(), dota_minimap_ping_duration.GetFloat() * 0.5f, 500, 1500 );
		float flSize = sin( gpGlobals->curtime * 4 ) * 1500;
		flSize = fabs( flSize );

		tempObj.iconColor[3] = flAlpha;
		tempObj.size = flSize;

		// draw icon
		if ( !DrawIcon( &tempObj ) )
			continue;
	}
}

#if 0

#define DOTA_MAP_FOG_RED	0
#define DOTA_MAP_FOG_GREEN	255
#define DOTA_MAP_FOG_BLUE	255

#else

#define DOTA_MAP_FOG_RED	0
#define DOTA_MAP_FOG_GREEN	0
#define DOTA_MAP_FOG_BLUE	0

#endif

// WARNING!!!!!!!
// this is most horrible and inefficient code.  do not use in release!!!!
// ideal solution would probably be to create a texture and set its bits and draw it with 2 tris
void CDOTAMapOverview::DrawFoW( )
{
	if ( GetMapScale() == 1.0f )
		return;

	CFoW	*pFoW = g_DOTAFogOfWarSystem.GetFoW();

	Vector	vWorldMins, vWorldMaxs;

	pFoW->GetSize( vWorldMins, vWorldMaxs );

	Vector2D vLowerLeft = MapToPanel( WorldToMap( vWorldMins ) );
	Vector2D vUpperRight = MapToPanel( WorldToMap( vWorldMaxs ) );

	int		nWidth = vUpperRight.x - vLowerLeft.x;
	int		nHeight = vLowerLeft.y - vUpperRight.y;

	float	flAdjustX = ( vWorldMaxs.x - vWorldMins.x ) / ( float )nWidth;
	float	flAdjustY = ( vWorldMaxs.y - vWorldMins.y ) / ( float )nHeight;

	Vector2D vStartPos = vLowerLeft;

	const int nSize = 4;

	for( int x = 0; x < nWidth; x += nSize )
	{
		for( int y = 0; y < nHeight; y += nSize )
		{
			Vector2D	vDrawPos = vStartPos;

			vDrawPos.x += x;
			vDrawPos.y -= y;

			Vector	WorldPos = vWorldMins;
			WorldPos.x += x * flAdjustX;
			WorldPos.y += y * flAdjustY;

			uint8	nInfo = pFoW->GetLocationInfo( 0, WorldPos );
			float	flDegree = pFoW->GetLocationVisibilityDegree( 0, WorldPos );

			if ( ( nInfo & FOW_VG_IS_VISIBLE ) && flDegree > 0.99f )
			{
				continue;
			}
			else if ( ( nInfo & ( FOW_VG_IS_VISIBLE | FOW_VG_WAS_VISIBLE ) ) )
			{
				surface()->DrawSetColor( DOTA_MAP_FOG_RED, DOTA_MAP_FOG_GREEN, DOTA_MAP_FOG_BLUE, 195 - ( 195 * flDegree ) );
			}
			else
			{
				surface()->DrawSetColor( DOTA_MAP_FOG_RED, DOTA_MAP_FOG_GREEN, DOTA_MAP_FOG_BLUE, 225 );
			}
			surface()->DrawFilledRect( vDrawPos.x, vDrawPos.y, vDrawPos.x + nSize, vDrawPos.y + nSize );
		}
	}
}

void CDOTAMapOverview::FireGameEvent( IGameEvent *event )
{
	const char * type = event->GetName();

	if ( Q_strcmp(type, "game_newmap") == 0 )
	{
		SetMode( MAP_MODE_INSET );
	}

	BaseClass::FireGameEvent( event	);
}

// rules that define if you can see a player on the overview or not
bool CDOTAMapOverview::CanPlayerBeSeen(MapPlayer_t *player)
{
	return false;
}

void CDOTAMapOverview::Update()
{
	SetFollowEntity( 0 );

	m_flIconSize = 256;
}

void CDOTAMapOverview::SetMode(int mode)
{
	m_flChangeSpeed = 0; // change size instantly
	mode = MAP_MODE_INSET;

	//GetClientMode()->GetViewportAnimationController()->StartAnimationSequence( "MapZoomLevel1" );
	m_fZoom = 1.0;

	SetFollowEntity( 0 );

	ShowPanel( true );
	
	// finally set mode
	m_nMode = mode;

	UpdateSizeAndPosition();
}

void CDOTAMapOverview::UpdateSizeAndPosition( void )
{
	SetBounds( XRES( 5 ), YRES( 361 ), XRES( 100 ), YRES( 112 ) );
}


void CDOTAMapOverview::Calculate3DMinimapPosition( float &flX, float &flY, int iMouseX, int iMouseY )
{
	int x,y, wide, tall;
	GetBounds( x, y, wide, tall );

	if ( iMouseX == -1 || iMouseY == -1 )
	{
		::input->GetFullscreenMousePos(&iMouseX, &iMouseY);
	}

	float flXNormalized = RemapValClamped( iMouseX, x, x+wide, 0.0f, 1.0f ) * OVERVIEW_MAP_SIZE;
	float flYNormalized = RemapValClamped( iMouseY, y, y+tall, 0.0f, 1.0f ) * OVERVIEW_MAP_SIZE;

	flX = RemapValClamped( flXNormalized, 0, OVERVIEW_MAP_SIZE, m_MapOrigin.x / m_fFullZoom, -m_MapOrigin.x / m_fFullZoom );
	flY = RemapValClamped( flYNormalized, 0, OVERVIEW_MAP_SIZE, m_MapOrigin.y / m_fFullZoom, -m_MapOrigin.y / m_fFullZoom );
}

void CDOTAMapOverview::OnMouseReleased( MouseCode code)
{
	float flX, flY;
	Calculate3DMinimapPosition( flX, flY );

	//Msg( "X: %f - Y: %f -- X2: %f - Y2: %f\n", flX, flY, flX2, flY2 );

	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( pPlayer == NULL )
		return;
	
	if ( code == MOUSE_LEFT && (pPlayer->GetClickBehaviors() == DOTA_CLICK_BEHAVIOR_ATTACK || pPlayer->GetClickBehaviors() == DOTA_CLICK_BEHAVIOR_CAST) || code == MOUSE_RIGHT )
	{
		trace_t tr;
		UTIL_TraceLine( Vector( flX, flY, pPlayer->GetAbsOrigin().z ), Vector( flX, flY, -5000 ), MASK_SOLID_BRUSHONLY, NULL, COLLISION_GROUP_NONE, &tr);

		DOTAInput()->SetMiniMapMovePos( tr.endpos );
		pPlayer->ProcessMouseClick( code, true );
	}

	if ( m_MouseButtonDown == code )
	{
		m_MouseButtonDown = BUTTON_CODE_NONE;
	}

	m_bDrawingMapLines = false;
}

void CDOTAMapOverview::OnMousePressed(MouseCode code)
{
	if ( m_MouseButtonDown == BUTTON_CODE_NONE )
	{
		m_MouseButtonDown = code;
	}

	if ( m_MouseButtonDown == MOUSE_LEFT && (vgui::input()->IsKeyDown( KEY_LALT ) || vgui::input()->IsKeyDown( KEY_RALT ) ) )
	{
		float flX, flY;
		Calculate3DMinimapPosition( flX, flY );
		CreateLocationPing( Vector( flX, flY, 0 ), C_DOTAPlayer::GetLocalDOTAPlayer()->entindex(), true );
		m_MouseButtonDown = BUTTON_CODE_NONE;
	}
	else if ( m_MouseButtonDown == MOUSE_LEFT && (vgui::input()->IsKeyDown( KEY_LCONTROL ) || vgui::input()->IsKeyDown( KEY_RCONTROL ) ) )
	{
		m_bDrawingMapLines = true;
		float flX, flY;
		Calculate3DMinimapPosition( flX, flY );
		
		SendMapLine( flX, flY, C_DOTAPlayer::GetLocalDOTAPlayer()->entindex(), true, true );
	} 
	else
	{
		MoveCameraViaMouse();
	}
}

void CDOTAMapOverview::OnCursorExited( void )
{
	m_MouseButtonDown = BUTTON_CODE_NONE;
}

//-----------------------------------------------------------------------------
// Moves the camera via the mouse
//-----------------------------------------------------------------------------
bool CDOTAMapOverview::MoveCameraViaMouse( void )
{
	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( pPlayer == NULL )
		return false;

	if ( m_MouseButtonDown == MOUSE_LEFT && pPlayer->GetClickBehaviors() == DOTA_CLICK_BEHAVIOR_NONE && m_bDrawingMapLines == false )
	{
		float flX, flY;
		Calculate3DMinimapPosition( flX, flY );

		Vector vforward;
		AngleVectors( pPlayer->EyeAngles(), &vforward );

		trace_t tr;
		UTIL_TraceLine( Vector( flX, flY, pPlayer->GetAbsOrigin().z ), Vector( flX, flY, -5000 ), MASK_SOLID_BRUSHONLY, NULL, COLLISION_GROUP_NONE, &tr);

		Vector vEnd = tr.endpos - vforward * pPlayer->GetAbsOrigin().z;
		vEnd.z = pPlayer->GetAbsOrigin().z;
		
		g_DOTACamera.MoveCameraToPosition( vEnd );

		return true;
	}

	return false;
}

bool CDOTAMapOverview::IsCursorInPanel(Vector2D &pos)
{
	int x,y,w,t;

	GetBounds( x,y,w,t );

	return ( pos.x >= 0 && pos.x < x + w && pos.y >= 0 && pos.y < y + t );
}

void CDOTAMapOverview::OnThink( void )
{
	//VPROF_BUDGET( "CDOTAMapOverview::OnThink" );

	// remove any map lines that have faded out
	for ( int i = 0; i < m_MapLines.Count(); i++ )
	{
		if ( gpGlobals->curtime - m_MapLines[i].created_time > MAP_LINE_SOLID_TIME + MAP_LINE_FADE_TIME )
		{
			m_MapLines.Remove(i);
		}
	}

	C_DOTAPlayer *local = C_DOTAPlayer::GetLocalDOTAPlayer();
	if ( local )
	{
		if ( m_bDrawingMapLines && gpGlobals->curtime >= m_fLastMapLine + MAP_LINE_INTERVAL )
		{
			int iMouseX, iMouseY;
			::input->GetFullscreenMousePos(&iMouseX, &iMouseY);

			if ( IsCursorInPanel( Vector2D ( iMouseX, iMouseY ) ) )
			{
				float flX, flY;
				Calculate3DMinimapPosition( flX, flY );
			
				SendMapLine( flX, flY, C_DOTAPlayer::GetLocalDOTAPlayer()->entindex(), true, false );
			}
			else
			{
				m_bDrawingMapLines = false;
			}
		}
	}
}

void CDOTAMapOverview::SendMapLine( int x, int y, int iPlayerIndex, bool bLocalPlayer, bool bInitial )
{
	// notify the server of this!
	KeyValues *kv = new KeyValues( "MapLine" );
	kv->SetInt( "x", (int) (x / 4) );
	kv->SetInt( "y", (int) (y / 4));
	kv->SetBool( "initial", bInitial );

	engine->ServerCmdKeyValues( kv );

	m_fLastMapLine = gpGlobals->curtime;

	// short circuit add it to your own list
	DOTAMapLine line;
	line.player_index = iPlayerIndex;
	line.worldpos.x = (int)x;
	line.worldpos.y = (int)y;
	line.created_time = gpGlobals->curtime;
	line.bLink = !bInitial;

	m_MapLines.AddToTail( line );
}


void CDOTAMapOverview::DrawMapLines( void )
{
	//CRAZY PERF HIT
/*	for ( int i = 0 ;i < m_MapLines.Count(); i++ )
	{		
		if ( m_MapLines[i].bLink )
		{
			float x, y;
			Vector2D pos = WorldToMap( Vector( m_MapLines[i].worldpos.x, m_MapLines[i].worldpos.y, 0 ) );
			Vector2D pospanel = MapToPanel( pos );
			x = pospanel.x;
			y = pospanel.y;

			bool bFound = false;
			if ( i > 1 )
			{
				for ( int k = i-1; k > 0; k-- )	// find the previous line from this player, if any
				{
					if ( m_MapLines[i].player_index == m_MapLines[k].player_index)
					{
						m_MapLines[i].linkpos = m_MapLines[k].worldpos;
						bFound = true;
						break;
					}
				}				
			}
			if ( bFound )
			{				
				float x2, y2;
				Vector2D pos = WorldToMap( Vector( m_MapLines[i].linkpos.x, m_MapLines[i].linkpos.y, 0 ) );
				Vector2D pospanel = MapToPanel( pos );
				x2 = pospanel.x;
				y2 = pospanel.y;
	
				float t = gpGlobals->curtime - m_MapLines[i].created_time;
				int alpha = 255;

				if ( t < MAP_LINE_SOLID_TIME )
				{

				}
				else if ( t < MAP_LINE_SOLID_TIME + MAP_LINE_FADE_TIME )
				{
					alpha = 255 - ((t - MAP_LINE_SOLID_TIME) / MAP_LINE_FADE_TIME) * 255.0f;
				}
				else
				{
					continue;
				}

				surface()->DrawSetTexture( m_nWhiteTexture );
				vgui::Vertex_t start, end;

				// draw black outline around the line to give it some softness	
				surface()->DrawSetColor(Color(0,0,0, alpha));

				start.Init(Vector2D(x - 1.50f,y - 1.50f), Vector2D(0,0));
				end.Init(Vector2D(x2 - 1.50f,y2 - 1.50f), Vector2D(1,1));
				SoftLine::DrawPolygonLine(start, end);

				start.Init(Vector2D(x + 1.50f,y - 1.50f), Vector2D(0,0));
				end.Init(Vector2D(x2 + 1.50f,y2 - 1.50f), Vector2D(1,1));
				SoftLine::DrawPolygonLine(start, end);

				start.Init(Vector2D(x - 1.50f,y + 1.50f), Vector2D(0,0));
				end.Init(Vector2D(x2 - 1.50f,y2 + 1.50f), Vector2D(1,1));
				SoftLine::DrawPolygonLine(start, end);

				start.Init(Vector2D(x + 1.50f,y + 1.50f), Vector2D(0,0));
				end.Init(Vector2D(x2 + 1.50f,y2 + 1.50f), Vector2D(1,1));
				SoftLine::DrawPolygonLine(start, end);
			}
		}
	}*/

	// paint map line dots	
	for ( int i = 0; i < m_MapLines.Count(); i++ )
	{		
		//m_pMap->PaintWorldBlip(vecBlipPos, 0.5f, Color(0,255,0,255));
		float x, y;
		Vector2D pos = WorldToMap( Vector( m_MapLines[i].worldpos.x, m_MapLines[i].worldpos.y, 0 ) );
		Vector2D pospanel = MapToPanel( pos );
		x = pospanel.x;
		y = pospanel.y;

		if ( m_MapLines[i].bLink )
		{
			bool bFound = false;

			if ( i > 1 )
			{
				for (int k = i-1; k > 0; k-- )	// find the previous line from this player, if any
				{
					if ( m_MapLines[i].player_index == m_MapLines[k].player_index)
					{
						m_MapLines[i].linkpos = m_MapLines[k].worldpos;
						bFound = true;
						break;
					}
				}				
			}

			if ( bFound )
			{
				float x2, y2;
				Vector2D pos = WorldToMap( Vector( m_MapLines[i].linkpos.x, m_MapLines[i].linkpos.y, 0 ) );
				Vector2D pospanel = MapToPanel( pos );
				x2 = pospanel.x;
				y2 = pospanel.y;

				float t = gpGlobals->curtime - m_MapLines[i].created_time;
				int alpha = 255;
				if (t < MAP_LINE_SOLID_TIME)
				{
					//surface()->DrawSetColor(Color(255,255,255,255));
					//surface()->DrawLine(x,y,x2,y2);
				}
				else if (t < MAP_LINE_SOLID_TIME + MAP_LINE_FADE_TIME)
				{
					alpha = 255 - ((t - MAP_LINE_SOLID_TIME) / MAP_LINE_FADE_TIME) * 255.0f;
				}
				else
				{
					continue;
				}

				surface()->DrawSetTexture( m_nWhiteTexture );
				vgui::Vertex_t start, end;				

				Color color = g_pDOTAPlayerResource->GetPlayerColor( UTIL_PlayerByIndex( m_MapLines[i].player_index ) );
				color[3] = 0.5f * alpha;

				// draw main line
				surface()->DrawSetColor( color);
				//surface()->DrawLine(x,y,x2,y2);
				start.Init(Vector2D(x,y), Vector2D(0,0));
				end.Init(Vector2D(x2,y2), Vector2D(1,1));
				SoftLine::DrawPolygonLine(start, end);

				start.Init(Vector2D(x - 0.50f,y - 0.50f), Vector2D(0,0));
				end.Init(Vector2D(x2 - 0.50f,y2 - 0.50f), Vector2D(1,1));
				SoftLine::DrawPolygonLine(start, end);
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Creates a ping particle effect and minimap object 
//-----------------------------------------------------------------------------
void CreateLocationPing( Vector vPosition, int iPlayer, bool bLocalPlayer )
{
	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( pPlayer == NULL )
		return;

	Color color = g_pDOTAPlayerResource->GetPlayerColor( UTIL_PlayerByIndex( iPlayer ) );

	CDOTAMapOverview *pMiniMap = (CDOTAMapOverview*)GET_HUDELEMENT( CDOTAMapOverview );

	if ( pMiniMap )
	{
		//Find a spot in the 3D space to put a particle effect
		trace_t tr;
		UTIL_TraceLine( Vector( vPosition.x, vPosition.y, pPlayer->GetAbsOrigin().z ), Vector( vPosition.x, vPosition.y, -5000 ), MASK_SOLID_BRUSHONLY, NULL, COLLISION_GROUP_NONE, &tr );

		//Create a particle effect at that spot.
		CParticleSystemDefinition *pDef = g_pParticleSystemMgr->FindPrecachedParticleSystem( GetParticleSystemIndex( "ping_world" ) );
		if ( pDef )
		{
			CUtlReference<CNewParticleEffect> pEffect = CNewParticleEffect::CreateOrAggregate( NULL, pDef, tr.endpos, NULL, -1 );
			if ( pEffect.IsValid() && pEffect->IsValid() )
			{
				pEffect->SetSortOrigin( tr.endpos );
				pEffect->SetControlPoint( 0, tr.endpos );
				
				//Particle should be the color of the player
				pEffect->SetControlPoint( 1, Vector( color.r() / 255, color.g() / 255, color.b() / 255 ) );

				Vector vecForward, vecRight, vecUp;
				AngleVectors( vec3_angle, &vecForward, &vecRight, &vecUp );
				pEffect->SetControlPointOrientation( 0, vecForward, vecRight, vecUp );
			}
		}

		//Now translate the 3D position into 2D.
		Vector2D center = pMiniMap->WorldToMap( tr.endpos );
		Vector2D drawpos = pMiniMap->MapToPanel( center );

		int iObjectID = pMiniMap->AddObject( "vgui/hud/ping_minimap", -iPlayer, 0 );

		MapObject_t *pObject = pMiniMap->FindObjectByIndex( -iPlayer );

		if ( pObject )
		{
			pMiniMap->SetObjectFlags( iObjectID, MAP_OBJECT_DONT_DRAW );
			pMiniMap->SetObjectText( iObjectID, 0, color );
			pMiniMap->SetObjectIconColor( iObjectID, color );
			pMiniMap->SetObjectPosition( iObjectID, vPosition, vec3_angle );
			pObject->endtime = gpGlobals->curtime + dota_minimap_ping_duration.GetFloat();
		}

		//Ping!
		PlayUISound( "General.Ping" );
	}

	//And if I'm the one pinging then send it to the server.
	if ( bLocalPlayer == true )
	{
		//Send to server
		KeyValues *kv = new KeyValues( "MapPing" );
		kv->SetInt( "x", (int)vPosition.x/4 );
		kv->SetInt( "y", (int)vPosition.y/4 );
		
		engine->ServerCmdKeyValues( kv );
	}
}

DOTAMapLine::DOTAMapLine()
{
	worldpos.Init(0,0);
	player_index = 0;
	linkpos.Init(0,0);
	created_time = 0;
	bSetLinkBlipCentre = false;
	bSetBlipCentre = false;
	blipcentre.Init(0,0);
	linkblipcentre.Init(0,0);
	bLink = false;	
}


SoftLine::SoftLine(vgui::Panel *parent, const char *panelName, Color col) :
vgui::Panel(parent, panelName)
{
	m_Color = col;
	m_iCornerType = 0;
}

void SoftLine::Paint()
{
	if (m_iCornerType == 1)
		DrawSoftLine(1,GetTall() - 2, GetWide() - 2, 1, m_Color);
	else
		DrawSoftLine(1,1, GetWide() - 2, GetTall() - 2, m_Color);
}

int SoftLine::s_nWhiteTexture = -1;

void SoftLine::DrawSoftLine(float x, float y, float x2, float y2, Color c)
{
	vgui::Vertex_t start, end;				

	if (s_nWhiteTexture == -1)
	{
		s_nWhiteTexture = vgui::surface()->CreateNewTextureID();
		vgui::surface()->DrawSetTextureFile( s_nWhiteTexture, "vgui/white" , true, false);
		if (s_nWhiteTexture == -1)
			return;
		return;
	}

	// draw main line
	vgui::surface()->DrawSetTexture(s_nWhiteTexture);
	vgui::surface()->DrawSetColor(c);

	//vgui::surface()->DrawLine(x,y,x2,y2);
	start.Init(Vector2D(x,y), Vector2D(0,0));
	end.Init(Vector2D(x2,y2), Vector2D(1,1));
	DrawPolygonLine(start, end);

	// draw translucent ones around it to give it some softness	
	vgui::surface()->DrawSetColor(c);

	start.Init(Vector2D(x - 0.50f,y - 0.50f), Vector2D(0,0));
	end.Init(Vector2D(x2 - 0.50f,y2 - 0.50f), Vector2D(1,1));
	DrawPolygonLine(start, end);

	start.Init(Vector2D(x + 0.50f,y - 0.50f), Vector2D(0,0));
	end.Init(Vector2D(x2 + 0.50f,y2 - 0.50f), Vector2D(1,1));
	DrawPolygonLine(start, end);

	start.Init(Vector2D(x - 0.50f,y + 0.50f), Vector2D(0,0));
	end.Init(Vector2D(x2 - 0.50f,y2 + 0.50f), Vector2D(1,1));
	DrawPolygonLine(start, end);

	start.Init(Vector2D(x + 0.50f,y + 0.50f), Vector2D(0,0));
	end.Init(Vector2D(x2 + 0.50f,y2 + 0.50f), Vector2D(1,1));
	DrawPolygonLine(start, end);
}

// draws a line using polygon calls
void SoftLine::DrawPolygonLine(vgui::Vertex_t start, vgui::Vertex_t end, float width)
{
	DrawPolygonLine(start.m_Position.x, start.m_Position.y, end.m_Position.x, end.m_Position.y, width);
}

void SoftLine::DrawPolygonLine(float x, float y, float x2, float y2, float width)
{
	// find long edge
	Vector2D start(x, y);
	Vector2D end(x2, y2);
	Vector2D long_edge = end - start;
	// normalize and rotate 90 degrees to get our short edge
	Vector2D short_edge = long_edge;
	short_edge.NormalizeInPlace();
	float newx = cos(1.5708f) * short_edge.x - sin(1.5708f) * short_edge.y;
	float newy = sin(1.5708f) * short_edge.x - cos(1.5708f) * short_edge.y;
	short_edge.x = newx;
	short_edge.y = newy;
	short_edge *= width;
	vgui::Vertex_t points[4] = 
	{ 
		vgui::Vertex_t( Vector2D(x, y) - short_edge * 0.5f, Vector2D(0,0) ), 
		vgui::Vertex_t( Vector2D(x, y) - short_edge * 0.5f + long_edge, Vector2D(1,0) ), 
		vgui::Vertex_t( Vector2D(x, y) + short_edge * 0.5f + long_edge, Vector2D(1,1) ), 
		vgui::Vertex_t( Vector2D(x, y) + short_edge * 0.5f, Vector2D(0,1) ) 
	}; 
	vgui::surface()->DrawTexturedPolygon(4, points);
}