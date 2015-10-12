#include "cbase.h"
#include "hud.h"
#include "hud_macros.h"
#include "view.h"
#include "input.h"
#include "iclientmode.h"
#include <KeyValues.h>
#include <vgui/ISurface.h>
#include <vgui/ISystem.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui/ILocalize.h>
#include <vgui_controls/Label.h>
#include "filesystem.h"
#include <vgui/IInput.h>
#include "bitmap/tgaloader.h"
#include "fx.h"
#include "tier0/vprof.h"

#include "asw_hud_minimap.h"
#include "asw_hud_objective.h"
#include "asw_hud_objective_update.h"
#include "ScanLinePanel.h"
#include "SoftLine.h"

#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "c_asw_marine_resource.h"
#include "c_asw_game_resource.h"
#include "c_asw_scanner_info.h"
#include "c_asw_scanner_noise.h"
#include "c_asw_objective.h"
#include "c_asw_objective_dummy.h"
#include "asw_marine_profile.h"
#include "asw_gamerules.h"
#include "asw_threat_map.h"
#include "asw_input.h"
#include "missionchooser/iasw_mission_chooser.h"
#include "missionchooser/iasw_random_missions.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

extern ConVar asw_draw_hud;
extern ConVar asw_hud_alpha;
extern ConVar asw_hud_scale;
extern ConVar asw_generate_overview;
extern ConVar asw_threat_map_debug;
extern ConVar asw_scanner_range;
ConVar asw_scanner_ring_scale("asw_scanner_ring_scale", "1.0f", FCVAR_CHEAT, "Overdraw in the scanner ring size from the blip boundary");
ConVar asw_scanner_pitch_change("asw_scanner_pitch_change", "0.2f", FCVAR_CHEAT, "Change in pitch (from 0 to 1.0) of scanner blips depending on distance from the tech marine");
ConVar asw_scanner_pitch_base("asw_scanner_pitch_base", "1.2f", FCVAR_CHEAT, "Starting pitch");
ConVar asw_scanner_warning_volume("asw_scanner_warning_volume", "0.3f", FCVAR_CHEAT, "Volume of scanner warning beeps");
ConVar asw_scanner_idle_volume("asw_scanner_idle_volume", "0.4f", FCVAR_CHEAT, "Volume of scanner idle loop");
ConVar asw_scanner_scanline_alpha("asw_scanner_scanline_alpha", "100", 0, "Alpha of scanlines on the scanner");
ConVar asw_scanner_scanline_double("asw_scanner_scanline_double", "0", 0, "Whether scanlines should be single or double pixel");
ConVar asw_scanner_overlay_alpha("asw_scanner_overlay_alpha", "110", 0, "Alpha of scanner overlay rings");
ConVar asw_scanner_interlace_alpha("asw_scanner_interlace_alpha", "50", 0, "Alpha of interlace effect on the scanner");
ConVar asw_scanner_noise_alpha("asw_scanner_noise_alpha", "50", 0, "Alpha of noise effect on the scanner");
ConVar asw_scanner_idle_sound("asw_scanner_idle_sound", "3", 0, "Which scanner idle sound is used (from 1 to 4)");
ConVar asw_scanner_warning_sound("asw_scanner_warning_sound", "1", 0, "Which scanner warning sound is used (from 1 to 3)");
ConVar asw_minimap_clicks("asw_minimap_clicks", "0", FCVAR_ARCHIVE, "Is enabled, clicking on the minimap will draw on it.  If disabled, clicking there will fire your weapon as normal");
ConVar asw_scanner_background("asw_scanner_background", "1", FCVAR_NONE, "Draw black background behind minimap" );
ConVar asw_scanner_background_alpha("asw_scanner_background_alpha", "240", FCVAR_NONE, "Alpha for the minimap background" );
ConVar asw_fog_of_war("asw_fog_of_war", "0", FCVAR_CHEAT, "Fog of war over the map");
ConVar asw_current_tile("asw_current_tile", "<not in tile>", FCVAR_CHEAT, "The tile that the local marine was last in");

// was 0.75f..
#define ASW_SCREENSHOT_SCALE 1.0f

void MsgFunc_ASWMapLine(bf_read &msg) 
{
	int linetype = msg.ReadByte();
	int player_index = msg.ReadByte();	
	int world_x	= msg.ReadLong();
	int world_y	= msg.ReadLong();

	C_ASW_Player *local = C_ASW_Player::GetLocalASWPlayer();
	if ( local )
	{
		// figure out the position of this map line dot
		Vector vecMapLinePos = vec3_origin;
		vecMapLinePos.x = world_x;
		vecMapLinePos.y = world_y;

		CASWHudMinimap *pMiniMap = GET_HUDELEMENT( CASWHudObjective )->GetMinimap();
		if (!pMiniMap)
			return;

		// make the HUD store it
		MapLine line;
		line.player_index = player_index;
		line.worldpos.x = world_x;
		line.worldpos.y = world_y;
		line.created_time = gpGlobals->curtime;
		if (linetype == 1)		// links to a previous
		{
			line.bLink = true;
		}
		else
		{
			if (gpGlobals->curtime > pMiniMap->m_fLastMinimapDrawSound + 5.0f)
			{
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1, "ASWScanner.Drawing" );
				pMiniMap->m_fLastMinimapDrawSound = gpGlobals->curtime;
			}
		}
		pMiniMap->m_MapLines.AddToTail(line);
	}
}


MapLine::MapLine()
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

class CASWHudMinimapLinePanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASWHudMinimapLinePanel, vgui::Panel );
public:
	CASWHudMinimapLinePanel(Panel *parent, const char *panelName, CASWHudMinimap* pMap);
	void LoadBlipTextures();
	virtual void Paint();

	void PaintFollowLine(C_BaseEntity *pMarine, C_BaseEntity *pTarget);
	void PaintFollowLines();
	virtual void PaintScannerRing();
	virtual void PaintBlips();
	virtual void PaintScannerBlips();
	virtual void PaintObjectiveLocators();
	void PaintWorldBlip( const Vector &worldpos, float fBlipStrength, float fBlipScale, Color BlipColor, bool bTriangle = false );
	void PaintWorldFacingArc( const Vector &worldpos, float fFacingYaw, Color FacingColor );
	void PaintOffRadarArrow( const Vector2D &panelPos1, const Vector2D &panelPos2, Color ArrowColor, float flSizeMultiplier = 1.0f );
	void PaintOffRadarArrow( const Vector2D &vPanelCenter, float flPanelSize, Color ArrowColor, float flSizeMultiplier = 1.0f );

	CPanelAnimationVarAliasType( int, m_nScannerRingTexture, "ScannerRingTexture", "vgui/swarm/HUD/ScannerRing", "textureid" );
	CPanelAnimationVarAliasType( int, m_nFacingArcTexture, "FacingArcTexture", "vgui/swarm/HUD/MarineFacing", "textureid" );
	CPanelAnimationVarAliasType( int, m_nMapArrowTexture, "MapArrowTexture", "vgui/hud/map_arrow", "textureid" );
	CPanelAnimationVarAliasType( int, m_nFogOfWarTexture, "FogOfWarTexture", "vgui/swarm/HUD/fogofwar", "textureid" );

	CASWHudMinimap* m_pMap;

	int m_nBlipTexture[7];
	int m_nTriBlipTexture[7];
};


CASWHudMinimapLinePanel::CASWHudMinimapLinePanel(Panel *parent, const char *panelName, CASWHudMinimap* pMap) :
vgui::Panel(parent, panelName),
m_pMap(pMap)
{
	LoadBlipTextures();
}

void CASWHudMinimapLinePanel::LoadBlipTextures()
{
	char buffer[64];
	for (int i=0;i<7;i++)
	{
		m_nBlipTexture[i] = vgui::surface()->CreateNewTextureID();
		Q_snprintf(buffer, sizeof(buffer), "%s%d", "vgui/swarm/HUD/blip", i+1);
		vgui::surface()->DrawSetTextureFile( m_nBlipTexture[i], buffer, true, false);

		m_nTriBlipTexture[i] = vgui::surface()->CreateNewTextureID();
		Q_snprintf(buffer, sizeof(buffer), "%s%d", "vgui/swarm/HUD/triblip", i+1);
		vgui::surface()->DrawSetTextureFile( m_nTriBlipTexture[i], buffer, true, false);
	}
}

void CASWHudMinimapLinePanel::Paint()
{
	if ( !m_pMap )
		return;

	if ( !ASWGameRules() && ASWGameRules()->GetGameState() < ASW_GS_INGAME )
		return;

	// paint a black outline over the lines
	for ( int i = 0; i < m_pMap->m_MapLines.Count(); i++ )
	{		
		if (!m_pMap->m_MapLines[i].bSetBlipCentre)
		{
			Vector vecBlipPos;
			vecBlipPos.x = m_pMap->m_MapLines[i].worldpos.x;
			vecBlipPos.y = m_pMap->m_MapLines[i].worldpos.y;
			vecBlipPos.z = 0;
			m_pMap->m_MapLines[i].blipcentre = m_pMap->WorldPosToPanel( vecBlipPos );
			m_pMap->m_MapLines[i].bSetBlipCentre = true;
		}

		Vector2D vecBlipCentre = m_pMap->m_MapLines[i].blipcentre;

		float x, y;
		x = vecBlipCentre.x;
		y = vecBlipCentre.y;

		if ( m_pMap->m_MapLines[i].bLink )
		{
			bool bFound = false;
			if ( i > 1 )
			{
				for ( int k = i- 1; k > 0; k-- )	// find the previous line from this player, if any
				{
					if (m_pMap->m_MapLines[i].player_index == m_pMap->m_MapLines[k].player_index)
					{
						m_pMap->m_MapLines[i].linkpos = m_pMap->m_MapLines[k].worldpos;
						bFound = true;
						break;
					}
				}				
			}
			if ( bFound )
			{				
				if ( !m_pMap->m_MapLines[i].bSetLinkBlipCentre )
				{
					Vector vecBlipPos2;
					vecBlipPos2.x = m_pMap->m_MapLines[i].linkpos.x;
					vecBlipPos2.y = m_pMap->m_MapLines[i].linkpos.y;
					vecBlipPos2.z = 0;
					m_pMap->m_MapLines[i].linkblipcentre = m_pMap->WorldPosToPanel( vecBlipPos2 );
					m_pMap->m_MapLines[i].bSetLinkBlipCentre = true;
				}
				Vector2D vecBlipCentre2 = m_pMap->m_MapLines[i].linkblipcentre;

				float x2, y2;
				x2 = vecBlipCentre2.x;
				y2 = vecBlipCentre2.y;

				float t = gpGlobals->curtime - m_pMap->m_MapLines[i].created_time;
				int alpha = 255;
				if (t < MAP_LINE_SOLID_TIME)
				{

				}
				else if (t < MAP_LINE_SOLID_TIME + MAP_LINE_FADE_TIME)
				{
					alpha = 255 - ((t - MAP_LINE_SOLID_TIME) / MAP_LINE_FADE_TIME) * 255.0f;
				}
				else
				{
					continue;
				}

				surface()->DrawSetTexture(m_pMap->m_nWhiteTexture);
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
	}

	// paint map line dots	
	for ( int i = 0; i < m_pMap->m_MapLines.Count(); i++ )
	{		
		if ( !m_pMap->m_MapLines[i].bSetBlipCentre )
		{
			Vector vecBlipPos;
			vecBlipPos.x = m_pMap->m_MapLines[i].worldpos.x;
			vecBlipPos.y = m_pMap->m_MapLines[i].worldpos.y;
			vecBlipPos.z = 0;
			m_pMap->m_MapLines[i].blipcentre = m_pMap->WorldPosToPanel( vecBlipPos );
			m_pMap->m_MapLines[i].bSetBlipCentre = true;
		}

		Vector2D vecBlipCentre = m_pMap->m_MapLines[i].blipcentre;

		float x, y;
		x = vecBlipCentre.x;
		y = vecBlipCentre.y;

		if (m_pMap->m_MapLines[i].bLink)
		{
			bool bFound = false;
			if (i>1)
			{
				for (int k=i-1; k>0; k--)	// find the previous line from this player, if any
				{
					if (m_pMap->m_MapLines[i].player_index == m_pMap->m_MapLines[k].player_index)
					{
						m_pMap->m_MapLines[i].linkpos = m_pMap->m_MapLines[k].worldpos;
						bFound = true;
						break;
					}
				}				
			}
			if (bFound)
			{
				if (!m_pMap->m_MapLines[i].bSetLinkBlipCentre)
				{
					Vector vecBlipPos2;
					vecBlipPos2.x = m_pMap->m_MapLines[i].linkpos.x;
					vecBlipPos2.y = m_pMap->m_MapLines[i].linkpos.y;
					vecBlipPos2.z = 0;
					m_pMap->m_MapLines[i].linkblipcentre = m_pMap->WorldPosToPanel( vecBlipPos2 );
					m_pMap->m_MapLines[i].bSetLinkBlipCentre = true;
				}

				Vector2D vecBlipCentre2 = m_pMap->m_MapLines[i].linkblipcentre;

				float x2, y2;
				x2 = vecBlipCentre2.x;
				y2 = vecBlipCentre2.y;

				float t = gpGlobals->curtime - m_pMap->m_MapLines[i].created_time;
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

				surface()->DrawSetTexture(m_pMap->m_nWhiteTexture);
				vgui::Vertex_t start, end;				

				// draw main line
				surface()->DrawSetColor(Color(DRAWING_LINE_R, DRAWING_LINE_G, DRAWING_LINE_B, 0.5f * alpha));
				//surface()->DrawLine(x,y,x2,y2);
				start.Init(Vector2D(x,y), Vector2D(0,0));
				end.Init(Vector2D(x2,y2), Vector2D(1,1));
				SoftLine::DrawPolygonLine(start, end);

				// draw translucent ones around it to give it some softness	
				surface()->DrawSetColor(Color(DRAWING_LINE_R, DRAWING_LINE_G, DRAWING_LINE_B, 0.5f * alpha));

				start.Init(Vector2D(x - 0.50f,y - 0.50f), Vector2D(0,0));
				end.Init(Vector2D(x2 - 0.50f,y2 - 0.50f), Vector2D(1,1));
				SoftLine::DrawPolygonLine(start, end);

				start.Init(Vector2D(x + 0.50f,y - 0.50f), Vector2D(0,0));
				end.Init(Vector2D(x2 + 0.50f,y2 - 0.50f), Vector2D(1,1));
				SoftLine::DrawPolygonLine(start, end);

				start.Init(Vector2D(x - 0.50f,y + 0.50f), Vector2D(0,0));
				end.Init(Vector2D(x2 - 0.50f,y2 + 0.50f), Vector2D(1,1));
				SoftLine::DrawPolygonLine(start, end);

				start.Init(Vector2D(x + 0.50f,y + 0.50f), Vector2D(0,0));
				end.Init(Vector2D(x2 + 0.50f,y2 + 0.50f), Vector2D(1,1));
				SoftLine::DrawPolygonLine(start, end);
			}
		}
	}

	PaintScannerRing();

	if (ASWGameRules() && ASWGameRules()->GetGameState() == ASW_GS_INGAME)
	{
		PaintBlips();
	}
	else
	{
		C_ASW_Game_Resource* pGameResource = ASWGameResource();
		if (!pGameResource)
			return;

		C_ASW_Scanner_Info* pScanner = pGameResource->GetScannerInfo();
		if (!pScanner)
			return;

		// fade blips out
		pScanner->CopyServerBlips();
		pScanner->FadeBlips();
	}

	Vector2D vUpperLeft( 0.0f, 0.0f );
	Vector2D vLowerRight( 1.0f, 1.0f );

	//if ( !m_pMap->m_bFullView )
	//{
	//	vUpperLeft = m_pMap->WorldPosToNormalized( Vector( m_pMap->m_MapCentre.x - m_pMap->GetMapRange(), m_pMap->m_MapCentre.y + m_pMap->GetMapRange(), 0.0f ) );
	//	vLowerRight = m_pMap->WorldPosToNormalized( Vector( m_pMap->m_MapCentre.x + m_pMap->GetMapRange(), m_pMap->m_MapCentre.y - m_pMap->GetMapRange(), 0.0f ) );

	//	vUpperLeft.y *= -1.0f;	// invert the Y
	//	vUpperLeft = ( vUpperLeft + Vector2D( 1.0f, 1.0f ) ) * 0.5f;

	//	vLowerRight.y *= -1.0f;	// invert the Y
	//	vLowerRight = ( vLowerRight + Vector2D( 1.0f, 1.0f ) ) * 0.5f;
	//}

	if ( m_nFogOfWarTexture != -1 && asw_fog_of_war.GetBool() && m_pMap->m_bFullView )
	{
		Vertex_t points[4] = 
		{ 
			Vertex_t( Vector2D(0, 0),					Vector2D(vUpperLeft.x,vUpperLeft.y) ), 
			Vertex_t( Vector2D(GetWide(), 0),			Vector2D(vLowerRight.x,vUpperLeft.y) ), 
			Vertex_t( Vector2D(GetWide(), GetTall()),	Vector2D(vLowerRight.x,vLowerRight.y) ), 
			Vertex_t( Vector2D(0, GetTall()),			Vector2D(vUpperLeft.x,vLowerRight.y) ) 
		}; 

		surface()->DrawSetColor( Color( 255, 255, 255, 255 ) );
		surface()->DrawSetTexture( m_nFogOfWarTexture );
		surface()->DrawTexturedPolygon( 4, points );
	}

	PaintObjectiveLocators();
}

void CASWHudMinimapLinePanel::PaintBlips()
{
	// iterate through the marine resources
	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (pGameResource)
	{
		// paint the blips			
		for (int i=0;i<12;i++)
		{
			C_ASW_Marine_Resource* pMR = pGameResource->GetMarineResource(i);
			if (pMR && pMR->GetMarineEntity())
			{
				C_ASW_Marine* pMarine = pMR->GetMarineEntity();
				if (pMarine && pMarine->GetHealth() > 0)
				{
					PaintWorldBlip( pMarine->GetAbsOrigin(), pMarine->GetBlipStrength(), 1.0f, Color(0,192,0,255) );
					PaintWorldFacingArc( pMarine->GetAbsOrigin(), pMarine->ASWEyeAngles().y, Color(0,192,0,64 - 32.0f * pMarine->GetBlipStrength()) );
				}
			}
		}
	}	

	PaintScannerBlips();
}

void CASWHudMinimapLinePanel::PaintScannerBlips()
{
	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	C_ASW_Scanner_Info* pScanner = pGameResource->GetScannerInfo();
	if (!pScanner)
		return;

	// draw blips blindly from server for now
	pScanner->CopyServerBlips();
	pScanner->FadeBlips();

	Color white(255,255,255,255);
	Color blue(66,142,192,255);
	Color red(200,25,25,255);

	for (int i=0;i<ASW_SCANNER_MAX_BLIPS;i++)	//todo: draw overflow blips
	{
		if (pScanner->m_ClientBlipIndex[i] != 0)
		{
			Vector vecWorldPos(0,0,0);
			C_BaseEntity* pClientEnt = C_BaseEntity::Instance(pScanner->m_ClientBlipIndex[i]);
			if (pClientEnt)
			{
				vecWorldPos.x = pClientEnt->GetAbsOrigin().x;
				vecWorldPos.y = pClientEnt->GetAbsOrigin().y;
			}
			else
			{
				vecWorldPos.x = pScanner->m_fClientBlipX[i];
				vecWorldPos.y = pScanner->m_fClientBlipY[i];
			}
			//float f = abs(0.5f - pScanner->m_fBlipStrength[i]) * 2.0f;	// fade in/out
			float f = 1.0f - pScanner->m_fBlipStrength[i];	// just fade out

			Color *pColor;
			if ( pScanner->m_BlipType[i] == 1 )
			{
				pColor = &blue;
			}
			else if ( pScanner->m_BlipType[i] == 3 )
			{
				pColor = &red;
			}
			else
			{
				pColor = &white;
			}

			PaintWorldBlip(vecWorldPos, f, ( pScanner->m_BlipType[i] == 3 ? 2.0f : 1.0f ), *pColor, ( pScanner->m_BlipType[i] == 1 ) );		// draw the blip in blue triangle if it's a computer/button panel	
		}
	}
}

void CASWHudMinimapLinePanel::PaintObjectiveLocators()
{
	if ( !m_pMap->m_bFullRoomObjectives )
	{
		for ( int nObjective = 0; nObjective < m_pMap->m_iNumObjectives; ++nObjective )
		{
			Vector2D vPanelCenter = m_pMap->WorldPosToPanel( m_pMap->m_vObjectives[ nObjective ] );
			float flPanelSize = m_pMap->WorldScaleToPanel( m_pMap->m_flObjectiveRadius[ nObjective ] );

			float flAlphaPulse = sinf( gpGlobals->curtime * 7.0f ) * 32.0f;

			PaintOffRadarArrow( vPanelCenter, flPanelSize, Color( 255, 192, 0, 223.0f + flAlphaPulse ) );
		}
	}
	else
	{
		// Draw rectangle around the entire target rooms
		for ( int iTile = 0; iTile < m_pMap->m_TileTGAImages.Count(); ++iTile )
		{
			MiniMapTile_t *pMiniMapTile = &(m_pMap->m_TileTGAImages[ iTile ]);

			if ( pMiniMapTile->m_bObjective )
			{
				Vector2D vPanelPos = m_pMap->NormalizedPosToPanel( pMiniMapTile->m_vNormalizedPos );
				Vector2D vPanelSize = m_pMap->NormalizedScaleToPanel( pMiniMapTile->m_vNormalizedSize );
				Vector2D vPanelPos2 = vPanelPos + vPanelSize;

				float flAlphaPulse = sinf( gpGlobals->curtime * 7.0f ) * 32.0f;

				PaintOffRadarArrow( vPanelPos, vPanelPos2, Color( 255, 192, 0, 223.0f + flAlphaPulse ) );
			}
		}
	}
}

// paints the scanner ring and strengthens any blips the ring passes
#define ASW_SCANNER_MAX_SOUND_DIST 1324
extern ConVar asw_skill_scanner_base;
void CASWHudMinimapLinePanel::PaintScannerRing()
{
	// skip scanner ring if we're not ingame
	if (!ASWGameRules() || ASWGameRules()->GetGameState() != ASW_GS_INGAME)
		return;

	if (m_nScannerRingTexture == -1)
		return;

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if ( !pGameResource )
		return;

	C_ASW_Scanner_Info *pScanner = pGameResource->GetScannerInfo();
	if ( !pScanner )
		return;

	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine )
		return;

	C_ASW_Marine_Resource *pMR = pMarine->GetMarineResource();
	if ( !pMR )
		return;

	bool bCheckRing = (pMR->m_fScannerTime <= 1.0f);

	pMR->m_fScannerTime += gpGlobals->frametime * 2.2f;						
	if ( bCheckRing )
	{
		float fScannerRangeWorldUnits =	asw_scanner_range.GetFloat();
		/*if ( pMR->GetMarineEntity() )
		{
			CALL_ATTRIB_HOOK_FLOAT_ON_OTHER( pMR->GetMarineEntity(), fScannerRangeWorldUnits, mod_scanner_radius );
		}*/

		float scanner_range = m_pMap->WorldScaleToPanel( fScannerRangeWorldUnits ) * pMR->m_fScannerTime * asw_scanner_ring_scale.GetFloat();

		Vector2D marine_pos( 0,0 );
		Vector marine_world_pos = pMR->GetMarineEntity()->GetAbsOrigin();

		int nNumBlips = 0;

		// check for refreshing the strength of any blips the ring just passed
		float ring_world_distance = fScannerRangeWorldUnits * MIN(pMR->m_fScannerTime, 1.0f) * asw_scanner_ring_scale.GetFloat();
		float ring_world_distance_sq = ring_world_distance * ring_world_distance; // square it to save doing any square roots below
		for ( int k = 0; k < ASW_SCANNER_MAX_BLIPS; k++ )
		{
			if ( pScanner->m_ClientBlipIndex[k] != 0 )
			{
				++nNumBlips;

				if ( pScanner->m_fBlipStrength[k] != 0 )
				{
					continue;
				}

				float xdiff = pScanner->m_fClientBlipX[k] - marine_world_pos.x;
				float ydiff = pScanner->m_fClientBlipY[k] - marine_world_pos.y;
				float dist = xdiff * xdiff + ydiff * ydiff;
				if ( dist >= ring_world_distance_sq )
				{
					continue;
				}

				// our ring is outside this dot, so refresh it
				pScanner->m_fBlipStrength[k] = 1.0f;

				// check for making the first blip sound
				if ( !pMR->m_bPlayedBlipSound && pScanner->m_BlipType[k] != 1 )	// don't blip on computers/buttons
				{
					pMR->m_bPlayedBlipSound = true;
					CLocalPlayerFilter filter;
					EmitSound_t ep;
					ep.m_nChannel = CHAN_AUTO;
					static char szWarningSound[32];
					Q_snprintf( szWarningSound, sizeof(szWarningSound), "ASWScanner.Warning%d", asw_scanner_warning_sound.GetInt() );
					ep.m_pSoundName = szWarningSound;
					ep.m_flVolume = asw_scanner_warning_volume.GetFloat();
					ep.m_SoundLevel = SNDLVL_NORM;
					ep.m_nFlags |= SND_CHANGE_PITCH;
					ep.m_nFlags |= SND_CHANGE_VOL;
					float max_ring_dist = fScannerRangeWorldUnits * asw_scanner_ring_scale.GetFloat();
					if (max_ring_dist <= 0)
						ep.m_nPitch = 1.0f * 100.0f;
					else
					{									
						float fPitchScale = (asw_scanner_pitch_base.GetFloat() - asw_scanner_pitch_change.GetFloat() * (sqrt(dist)/max_ring_dist));
						ep.m_nPitch = fPitchScale * 100.0f;
					}
					//Msg("Pitch is = %d\n", ep.m_nPitch);
					// adjust volume by distance to tech marine
					if ( pPlayer->GetMarine() )
					{
						float dist_to_tech = pPlayer->GetMarine()->GetAbsOrigin().DistTo(marine_world_pos);
						float fraction = dist_to_tech / ASW_SCANNER_MAX_SOUND_DIST;
						if (fraction > 0.3f)	// give a buffer of MAX volume
							ep.m_flVolume *= (1.0f - ((fraction-0.3f)*0.7f));
					}
					if ( ep.m_flVolume > 0 )
					{
						C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, ep);
						// if the tech is ours, then check for saying something about the incoming aliens
						if ( pPlayer->entindex() == pMR->GetCommanderIndex() && m_pMap && pScanner->m_BlipType[k] == 0)	// only do the speech when it's an alien, not a door
						{
							//Msg("client checking blip speech %d\n", 0);
							m_pMap->CheckBlipSpeech(0);
						}
					}
				}
			}
		}

		if ( pMR->m_fScannerTime <= 1.0f )
		{
			// fade the ring out at the ends
			if ( pMR->m_fScannerTime < 0.5f )
				surface()->DrawSetColor( Color(255,255,255,255) );
			else
			{
				float f = (1.0f - pMR->m_fScannerTime) * 2;
				surface()->DrawSetColor( Color(255,255,255,255.0f * f) );
			}

			// If there's a lot of blips, draw the expanding ring to draw attention
			if ( nNumBlips > 6 )
			{
				surface()->DrawSetTexture( m_nScannerRingTexture );

				marine_pos = m_pMap->WorldPosToPanel( marine_world_pos );
				float ring_center_x = marine_pos.x;
				float ring_center_y = marine_pos.y;

				Vertex_t points[4] = 
				{ 
					Vertex_t( Vector2D(ring_center_x - scanner_range, ring_center_y - scanner_range), Vector2D(0,0) ), 
					Vertex_t( Vector2D(ring_center_x + scanner_range, ring_center_y - scanner_range), Vector2D(1,0) ), 
					Vertex_t( Vector2D(ring_center_x + scanner_range, ring_center_y + scanner_range), Vector2D(1,1) ), 
					Vertex_t( Vector2D(ring_center_x - scanner_range, ring_center_y + scanner_range), Vector2D(0,1) ) 
				}; 
				surface()->DrawTexturedPolygon( 4, points );
			}
		}
	}
	// check for resetting the ring to center again
	if ( pMR->m_fScannerTime > 2.2f )
	{
		// play idle sound
		pMR->m_iScannerSoundSkip++;
		//if ((pMR->m_iScannerSoundSkip % 4) == 0)
		{
			pMR->m_iScannerSoundSkip = 0;
			CLocalPlayerFilter filter;
			EmitSound_t ep;
			ep.m_nChannel = CHAN_AUTO;
			static char szIdleSound[32];
			Q_snprintf(szIdleSound, sizeof(szIdleSound), "ASWScanner.Idle%d", asw_scanner_idle_sound.GetInt());
			ep.m_pSoundName = szIdleSound;

			ep.m_flVolume = asw_scanner_idle_volume.GetFloat();
			ep.m_nFlags |= SND_CHANGE_VOL;
			ep.m_SoundLevel = SNDLVL_NORM;

			// adjust volume by distance to tech marine					
			if ( pPlayer->GetMarine() )
			{
				float dist_to_tech = pPlayer->GetMarine()->GetAbsOrigin().DistTo(pMR->GetMarineEntity()->GetAbsOrigin());
				float fraction = dist_to_tech / ASW_SCANNER_MAX_SOUND_DIST;
				if ( fraction > 0.3f )	// give a buffer of MAX volume
				{
					ep.m_flVolume *= ( 1.0f - ( ( fraction - 0.3f ) * 0.7f ) );
				}
			}
			if ( ep.m_flVolume > 0 )
			{
				//C_BaseEntity::StopSound( -1, ep.m_pSoundName );
				//C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, ep );					
			}
		}

		pMR->m_bPlayedBlipSound = false;		//todo: what effect does this have with multi tech marines?
		pMR->m_fScannerTime = 0;
	}
}

void CASWHudMinimapLinePanel::PaintFollowLines()
{
	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	// paint follow lines
	for (int i=0;i<12;i++)
	{
		C_ASW_Marine_Resource* pMR = pGameResource->GetMarineResource(i);
		if (pMR && pMR->GetMarineEntity())
		{
			C_ASW_Marine* pMarine = pMR->GetMarineEntity();
			if (pMarine && pMarine->m_hMarineFollowTarget)
			{
				PaintFollowLine(pMarine, pMarine->m_hMarineFollowTarget);
			}
		}
	}
}

void CASWHudMinimapLinePanel::PaintWorldBlip(const Vector &worldpos, float fBlipStrength, float fBlipScale, Color BlipColor, bool bTriangle)
{
	int iTextureID = clamp<int>(fBlipStrength * 7, 0, 7);

	if ( iTextureID >= 7 || !m_nBlipTexture[ iTextureID ] )
		return;

	Vector2D blip_centre = m_pMap->WorldPosToPanel( worldpos );	// convert from world coords to the pixel on the 0->1023 map texture

	int iSize = GetWide() * 100.0f * fBlipScale * asw_hud_scale.GetFloat() / m_pMap->GetMapRange();
	int nTexture = bTriangle ? m_nTriBlipTexture[iTextureID] : m_nBlipTexture[iTextureID];

	m_pMap->DrawRotatedTexturedPolygon( nTexture, blip_centre, QAngle( 0.0f, 0.0f, 0.0f ), iSize, iSize, BlipColor );
}

void CASWHudMinimapLinePanel::PaintWorldFacingArc(const Vector &worldpos, float fFacingYaw, Color FacingColor)
{	
	if ( m_nFacingArcTexture == -1 )
		return;

	Vector2D blip_centre = m_pMap->WorldPosToPanel( worldpos );

	// don't draw out of bounds
	if ( blip_centre.x < 0 || blip_centre.y < 0 ||
		 blip_centre.x > GetWide() || blip_centre.y > GetTall() )
	{
		// It's offscreen so draw the arrow instead
		PaintOffRadarArrow( blip_centre, blip_centre, FacingColor, 0.75f );
		return;
	}

	int iFacingSize = GetWide() * 450.0f * asw_hud_scale.GetFloat() / m_pMap->GetMapRange();

	QAngle angFacing(0, -fFacingYaw, 0);
	m_pMap->DrawRotatedTexturedPolygon( m_nFacingArcTexture, blip_centre, angFacing, iFacingSize, iFacingSize, FacingColor );
}

void CASWHudMinimapLinePanel::PaintOffRadarArrow( const Vector2D &vPanelPos1, const Vector2D &vPanelPos2, Color ArrowColor, float flSizeMultiplier )
{
	// It's offscreen, draw an arrow
	if ( m_nMapArrowTexture == -1 )
	{
		return;
	}

	Vector2D vCenterPos = ( vPanelPos1 + vPanelPos2 ) * 0.5f;

	int iArrowSize = GetWide() * flSizeMultiplier * 230.0f * asw_hud_scale.GetFloat() / m_pMap->GetMapRange();

	int iSmallArrowSize = iArrowSize * 0.6f;
	Color rgbaSmallArrowColor = ArrowColor;
	rgbaSmallArrowColor[ 3 ] -= 64;

	if ( vPanelPos1.x < GetWide() * 0.5f && vPanelPos1.y < GetTall() * 0.5f && 
		 vPanelPos2.x > GetWide() * 0.5f && vPanelPos2.y > GetTall() * 0.5f )
	{
		// Player is in the rect
		Vector2D vClippedCenterPos;

		vClippedCenterPos.x = clamp( vPanelPos1.x, 0, GetWide() );
		vClippedCenterPos.y = clamp( vCenterPos.y, 0, GetTall() );
		m_pMap->DrawRotatedTexturedPolygon( m_nMapArrowTexture, vClippedCenterPos, QAngle( 0, 0, 0 ), iSmallArrowSize, iSmallArrowSize, rgbaSmallArrowColor );

		vClippedCenterPos.x = clamp( vCenterPos.x, 0, GetWide() );
		vClippedCenterPos.y = clamp( vPanelPos1.y, 0, GetTall() );
		m_pMap->DrawRotatedTexturedPolygon( m_nMapArrowTexture, vClippedCenterPos, QAngle( 0, 90, 0 ), iSmallArrowSize, iSmallArrowSize, rgbaSmallArrowColor );

		vClippedCenterPos.x = clamp( vPanelPos2.x, 0, GetWide() );
		vClippedCenterPos.y = clamp( vCenterPos.y, 0, GetTall() );
		m_pMap->DrawRotatedTexturedPolygon( m_nMapArrowTexture, vClippedCenterPos, QAngle( 0, 180, 0 ), iSmallArrowSize, iSmallArrowSize, rgbaSmallArrowColor );

		vClippedCenterPos.x = clamp( vCenterPos.x, 0, GetWide() );
		vClippedCenterPos.y = clamp( vPanelPos2.y, 0, GetTall() );
		m_pMap->DrawRotatedTexturedPolygon( m_nMapArrowTexture, vClippedCenterPos, QAngle( 0, 270, 0 ), iSmallArrowSize, iSmallArrowSize, rgbaSmallArrowColor );

		m_pMap->DrawRotatedRect( Color( ArrowColor.r(), ArrowColor.g(), ArrowColor.b(), ArrowColor.a() - 30 ), false, vPanelPos1, vPanelPos2 );
		m_pMap->DrawRotatedRect( Color( ArrowColor.r(), ArrowColor.g(), ArrowColor.b(), ArrowColor.a() - 190 ), true, vPanelPos1, vPanelPos2 );

		return;
	}

	if ( vPanelPos1.x > GetWide() || vPanelPos1.y > GetTall() || 
		 vPanelPos2.x < 0 || vPanelPos2.y < 0 )
	{
		// Rect is offscreen
		Vector2D vClippedCenterPos;
		vClippedCenterPos.x = clamp( vCenterPos.x, iArrowSize, GetWide() - iArrowSize );
		vClippedCenterPos.y = clamp( vCenterPos.y, iArrowSize, GetTall() - iArrowSize );

		Vector vDirection = Vector( vCenterPos.x - vClippedCenterPos.x, vCenterPos.y - vClippedCenterPos.y, 0.0f );
		VectorNormalize( vDirection );

		float flAnimateOffset = sinf( gpGlobals->curtime * 5.0f ) * 30.0f * GetWide() / m_pMap->GetMapRange();
		if ( flAnimateOffset < 0.0f )
		{
			flAnimateOffset = -flAnimateOffset;
		}

		QAngle angFacing( 0, UTIL_VecToYaw( vDirection ), 0 );
		m_pMap->DrawRotatedTexturedPolygon( m_nMapArrowTexture, vCenterPos, angFacing, iArrowSize, iArrowSize, ArrowColor, flAnimateOffset );

		return;
	}

	// Rect is onscreen
	m_pMap->DrawRotatedRect( Color( ArrowColor.r(), ArrowColor.g(), ArrowColor.b(), ArrowColor.a() - 30 ), false, vPanelPos1, vPanelPos2 );
	m_pMap->DrawRotatedRect( Color( ArrowColor.r(), ArrowColor.g(), ArrowColor.b(), ArrowColor.a() - 190 ), true, vPanelPos1, vPanelPos2 );

	bool bCornerDrawn = false;

	if ( vPanelPos1.y - iSmallArrowSize > 0 && vPanelPos1.y + iSmallArrowSize < GetTall() || 
		 vPanelPos2.y - iSmallArrowSize > 0 && vPanelPos2.y + iSmallArrowSize < GetTall() )
	{
		if ( vPanelPos1.x - iSmallArrowSize > 0 && vPanelPos1.x < GetWide() )
		{
			// A Left corner is onscreen
			Vector2D vClippedCenterPos = Vector2D( vPanelPos1.x, vCenterPos.y );
			Vector vDirection = Vector( 1.0f, 0.0f, 0.0f );

			QAngle angFacing( 0, UTIL_VecToYaw( vDirection ), 0 );
			m_pMap->DrawRotatedTexturedPolygon( m_nMapArrowTexture, vClippedCenterPos, angFacing, iSmallArrowSize, iSmallArrowSize, rgbaSmallArrowColor, 0.0f );

			bCornerDrawn = true;
		}

		if ( vPanelPos2.x > 0 && vPanelPos2.x + iSmallArrowSize < GetWide() )
		{
			// A Right corner is onscreen
			Vector2D vClippedCenterPos = Vector2D( vPanelPos2.x, vCenterPos.y );
			Vector vDirection = Vector( -1.0f, 0.0f, 0.0f );

			QAngle angFacing( 0, UTIL_VecToYaw( vDirection ), 0 );
			m_pMap->DrawRotatedTexturedPolygon( m_nMapArrowTexture, vClippedCenterPos, angFacing, iSmallArrowSize, iSmallArrowSize, rgbaSmallArrowColor, 0.0f );

			bCornerDrawn = true;
		}
	}

	if ( vPanelPos1.x - iSmallArrowSize > 0 && vPanelPos1.x + iSmallArrowSize < GetWide() ||
		 vPanelPos2.x - iSmallArrowSize > 0 && vPanelPos2.x + iSmallArrowSize < GetWide() )
	{
		if ( vPanelPos1.y - iSmallArrowSize > 0 && vPanelPos1.y < GetTall() )
		{
			// A Top corner is onscreen
			Vector2D vClippedCenterPos = Vector2D( vCenterPos.x, vPanelPos1.y );
			Vector vDirection = Vector( 0.0f, 1.0f, 0.0f );

			QAngle angFacing( 0, UTIL_VecToYaw( vDirection ), 0 );
			m_pMap->DrawRotatedTexturedPolygon( m_nMapArrowTexture, vClippedCenterPos, angFacing, iSmallArrowSize, iSmallArrowSize, rgbaSmallArrowColor, 0.0f );

			bCornerDrawn = true;
		}

		if ( vPanelPos2.y > 0 && vPanelPos2.y + iSmallArrowSize < GetTall() )
		{
			// A Bottom corner is onscreen
			Vector2D vClippedCenterPos = Vector2D( vCenterPos.x, vPanelPos2.y );
			Vector vDirection = Vector( 0.0f, -1.0f, 0.0f );

			QAngle angFacing( 0, UTIL_VecToYaw( vDirection ), 0 );
			m_pMap->DrawRotatedTexturedPolygon( m_nMapArrowTexture, vClippedCenterPos, angFacing, iSmallArrowSize, iSmallArrowSize, rgbaSmallArrowColor, 0.0f );

			bCornerDrawn = true;
		}
	}

	if ( !bCornerDrawn )
	{
		// Didn't draw any corners, so point one at the center
		Vector2D vClippedCenterPos;
		vClippedCenterPos.x = clamp( vCenterPos.x, iSmallArrowSize, GetWide() - iSmallArrowSize );
		vClippedCenterPos.y = clamp( vCenterPos.y, iSmallArrowSize, GetTall() - iSmallArrowSize );

		Vector vDirection = Vector( vCenterPos.x - vClippedCenterPos.x, vCenterPos.y - vClippedCenterPos.y, 0.0f );
		VectorNormalize( vDirection );

		QAngle angFacing( 0, UTIL_VecToYaw( vDirection ), 0 );
		m_pMap->DrawRotatedTexturedPolygon( m_nMapArrowTexture, vClippedCenterPos, angFacing, iSmallArrowSize, iSmallArrowSize, rgbaSmallArrowColor, 0.0f );
	}
}

void CASWHudMinimapLinePanel::PaintOffRadarArrow( const Vector2D &vPanelCenter, float flPanelSize, Color ArrowColor, float flSizeMultiplier )
{
	Vector2D vCornerOffsets = Vector2D( flPanelSize, flPanelSize );
	PaintOffRadarArrow( vPanelCenter - vCornerOffsets, vPanelCenter + vCornerOffsets, ArrowColor, flSizeMultiplier );
}


///////////////
// MINI MAP
///////////////


CASWHudMinimap::CASWHudMinimap( vgui::Panel *pParent, const char *pElementName ) : vgui::Panel( pParent, pElementName ), CASW_VGUI_Ingame_Panel()
{
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);
	m_pLinePanel = new CASWHudMinimapLinePanel(this, "CASWHudMinimapLinePanel", this);
	
	m_nWhiteTexture = vgui::surface()->CreateNewTextureID();
	vgui::surface()->DrawSetTextureFile( m_nWhiteTexture, "vgui/white" , true, false);

	m_pScannerOverlayPanel = new vgui::ImagePanel(this, "ScannerOverlayPanel");
	m_pScanLinePanel = new ScanLinePanel(this, "ScanlinePanel", false);
	m_pInterlacePanel = new vgui::ImagePanel(this, "InterlacePanel");
	m_pNoisePanel = new vgui::ImagePanel(this, "NoisePanel");
	m_pThreatMapPanel = NULL;

	m_pFullViewKey = new vgui::Label( this, "FullViewKey", "" );

	if ( asw_scanner_background.GetBool() )
	{
		m_pBackdrop = new CASWHudMinimap_Border(GetParent(), "MapBackdrop", this);
	}
	else
	{
		m_pBackdrop = NULL;
	}

	if ( m_pBackdrop )
	{
		m_pBackdrop->SetPaintBackgroundEnabled(true);
		m_pBackdrop->SetPaintBackgroundType(0);
		m_pBackdrop->SetBgColor(Color(0,0,0,asw_hud_alpha.GetInt()));
		MoveToFront();
	}

	m_bHasOverview = false;
	m_bFullRoomObjectives = true;
	m_bFullView = false;
	m_iMapTextureWidth = 1024;
	m_iMapTextureHeight = 1024;
	m_szServerName[0] = '\0';

	m_pActiveObjective = NULL;

	m_flCurrentZoom = 1.0f;
	m_flDesiredZoom = 1.0f;

	Q_snprintf( m_szMissionTitle, sizeof(m_szMissionTitle), "" );

	Init();
}

CASWHudMinimap::~CASWHudMinimap()
{
	if ( m_MapKeyValues )
		m_MapKeyValues->deleteThis();
	if (m_pLinePanel)
		m_pLinePanel->MarkForDeletion();
}

void CASWHudMinimap::PerformLayout()
{
	BaseClass::PerformLayout();
	
	int wide, tall, x, y;
	GetBounds( x, y, wide, tall );

	if ( m_pThreatMapPanel )
	{
		m_pThreatMapPanel->SetBounds( 0, 0, GetWide(), GetTall() );
		m_pThreatMapPanel->SetZPos( 10 );
	}

	int ox, oy;
	GetScaledOffset(ox, oy);

	wide *= asw_hud_scale.GetFloat();
	tall *= asw_hud_scale.GetFloat();
	
	if ( m_pBackdrop )
	{
		m_pBackdrop->SetBounds( 0, 0, GetWide(), GetTall() );
		m_pBackdrop->SetBgColor( Color( 0, 0, 0, asw_hud_alpha.GetInt() ) );
	}

	m_pScannerOverlayPanel->SetBounds( 0, 0, GetWide(), GetTall() );
	m_pScanLinePanel->SetBounds( 0, 0, GetWide(), GetTall() );
	m_pInterlacePanel->SetBounds( 0, 0, GetWide(), GetTall() );
	m_pNoisePanel->SetBounds( 0, 0, GetWide(), GetTall() );	

	m_pFullViewKey->SetContentAlignment( vgui::Label::a_center );
	m_pFullViewKey->SetFgColor( Color( 128, 0, 128, 128 ) );
	m_pFullViewKey->SetBounds( 0, GetTall() - m_pFullViewKey->GetTall(), GetWide(), m_pFullViewKey->GetTall() );
}

void CASWHudMinimap::Init()
{
	gameeventmanager->AddListener(this, "game_newmap", false );	
	gameeventmanager->AddListener(this, "game_newmaplayout", false );	
	gameeventmanager->AddListener(this, "server_spawn", false);

	m_nMapTextureID = -1;
	m_bHasOverview = false;
	m_MapKeyValues = NULL;
	m_bDrawingMapLines = false;

	m_vMapOrigin = Vector( 0.0f, 0.0f, 0.0f );
	m_flFullRange = 1.0f;
	m_fLastMapLine = 0.0f;
	m_fLastBlipSpeechTime = -100.0f;
	m_MapCentre = Vector2D( 0.0f, 0.0f );
	m_PanelWorldCentre = Vector2D( 0.0f, 0.0f );
	Reset();

	usermessages->HookMessage( "ASWMapLine", MsgFunc_ASWMapLine );
}

void CASWHudMinimap::Reset()
{
	m_bDrawingMapLines = false;
	m_fLastMapLine = 0;
	m_fLastMinimapDrawSound = 0;
}

void CASWHudMinimap::VidInit()
{
	Reset();
}

void CASWHudMinimap::OnThink()
{
	VPROF_BUDGET( "CASWHudMinimap::OnThink", VPROF_BUDGETGROUP_ASW_CLIENT );

	IASW_Random_Missions *pRandomMissions = missionchooser->RandomMissions();

	if ( pRandomMissions && pRandomMissions->CheckAndCleanDirtyLayout() )
	{
		// Our layout is dirty! Refresh our tiles
		InitTiles();
	}

	if ( m_pScannerOverlayPanel )
	{
		m_pScannerOverlayPanel->SetAlpha( m_bFullView ? 0 : asw_scanner_overlay_alpha.GetInt() );
	}	
	if ( m_pScanLinePanel )
	{
		m_pScanLinePanel->SetAlpha(asw_scanner_scanline_alpha.GetInt());
		m_pScanLinePanel->m_bDouble = asw_scanner_scanline_double.GetBool();			
	}
	if ( m_pInterlacePanel )
	{
		m_pInterlacePanel->SetAlpha(asw_scanner_interlace_alpha.GetInt());
	}

	// remove any map lines that have faded out
	for (int i=0;i<m_MapLines.Count();i++)
	{
		if (gpGlobals->curtime - m_MapLines[i].created_time > MAP_LINE_SOLID_TIME + MAP_LINE_FADE_TIME)
			m_MapLines.Remove(i);
	}

	Vector2D vMarineCenter = Vector2D( 0.0f, 0.0f );

	C_ASW_Player *local = C_ASW_Player::GetLocalASWPlayer();
	if ( local )
	{
		if (m_bDrawingMapLines && gpGlobals->curtime >= m_fLastMapLine + MAP_LINE_INTERVAL)
		{
			if (IsWithinMapBounds(m_iMouseX,m_iMouseY))
			{
				int ox, oy;
				GetScaledOffset(ox, oy);
				SendMapLine(m_iMouseX + ox,m_iMouseY + oy,false);				
			}
			else
			{
				m_bDrawingMapLines = false;
			}
		}

		C_ASW_Marine *marine = local->GetMarine();
		if ( marine )
		{
			vMarineCenter = marine->GetAbsOrigin().AsVector2D();

			if ( m_bFullView )
			{
				m_MapCentre = m_vMapOrigin.AsVector2D();
			}
			else
			{
				m_MapCentre = vMarineCenter;
			}
			m_PanelWorldCentre = WorldPosToPanel( Vector( m_MapCentre.x, m_MapCentre.y, 0.0f ) );

			if ( m_pNoisePanel )
			{
				float fScannerNoise = g_pScannerNoise ? g_pScannerNoise->GetScannerNoiseAt(marine->GetAbsOrigin()) : 0;
				m_pNoisePanel->SetAlpha(float(asw_scanner_noise_alpha.GetInt()) * fScannerNoise);
			}
		}
		else
		{
			m_pNoisePanel->SetAlpha(0);
		}		
	}

	// Update render angle
	m_angGlobalView = MainViewAngles( 0 );
	m_angGlobalView.x = 0.0f;
	m_angGlobalView.y -= 90.0f;

	// Update objective positions
	m_iNumObjectives = 0;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if ( pGameResource )
	{
		C_ASW_Objective *pActiveObjective = NULL;

		for ( int iObjective = 0; iObjective < ASW_MAX_OBJECTIVES; ++iObjective )
		{
			C_ASW_Objective *pObjective = pGameResource->GetObjective( iObjective );

			if ( pObjective && !pObjective->IsObjectiveDummy() && 
				 !pObjective->IsObjectiveHidden() && !pObjective->IsObjectiveComplete() && !pObjective->IsObjectiveFailed() )
			{
				pActiveObjective = pObjective;
				m_vObjectives[ m_iNumObjectives ] = pObjective->GetAbsOrigin();
				m_flObjectiveRadius[ m_iNumObjectives ] = pObjective->m_flRadius;
				++m_iNumObjectives;
				break;
			}
		}

		if ( pActiveObjective )
		{
			bool bFirstDummy = true;

			// Find the markers
			for ( int iObjective = 0; iObjective < ASW_MAX_OBJECTIVES; ++iObjective )
			{
				C_ASW_Objective *pObjective = pGameResource->GetObjective( iObjective );

				if ( pObjective && pObjective->IsObjectiveDummy() && !pObjective->IsObjectiveHidden() )
				{
					C_ASW_Objective_Dummy *pDummyObjective = static_cast<C_ASW_Objective_Dummy*>( pObjective );
					C_ASW_Objective *pParentObjective = pDummyObjective->GetMaster();

					if ( pParentObjective && pParentObjective == pActiveObjective )
					{
						if ( bFirstDummy )
						{
							// If we have any dummies, we only want to see the dummies
							m_iNumObjectives = 0;
						}

						m_vObjectives[ m_iNumObjectives ] = pObjective->GetAbsOrigin();
						m_flObjectiveRadius[ m_iNumObjectives ] = pObjective->m_flRadius;
						++m_iNumObjectives;

						bFirstDummy = false;
					}
				}
			}
		}

		if ( pActiveObjective && m_pActiveObjective != pActiveObjective )
		{
			m_pActiveObjective = pActiveObjective;

			CASWHudObjectiveUpdate *pHudObjectiveUpdate = GET_HUDELEMENT( CASWHudObjectiveUpdate );
			pHudObjectiveUpdate->CreateObjectiveMessage( MISSION_COMPLETE_SEQUENCE_NEW, pActiveObjective );
		}
	}

	// Update TGA panel positions
	MiniMapTile_t *pPlayerTile = NULL;

	for ( int iTile = 0; iTile < m_TileTGAImages.Count(); ++iTile )
	{
		MiniMapTile_t *pMiniMapTile = &(m_TileTGAImages[ iTile ]);
		CTGAImagePanel *pTGAImage = pMiniMapTile->m_TileTGAImage;

		pMiniMapTile->m_bObjective = false;
		pMiniMapTile->m_bPlayerInTile = false;

		Vector2D vPanelPos = NormalizedPosToPanel( pMiniMapTile->m_vNormalizedPos );
		Vector2D vPanelSize = NormalizedScaleToPanel( pMiniMapTile->m_vNormalizedSize );

		pTGAImage->SetPos( vPanelPos.x, vPanelPos.y );
		pTGAImage->SetSize( vPanelSize.x, vPanelSize.y );

		if ( vMarineCenter.x > pMiniMapTile->m_vRoomMins.x && 
			 vMarineCenter.x < pMiniMapTile->m_vRoomMaxs.x && 
			 vMarineCenter.y > pMiniMapTile->m_vRoomMins.y && 
			 vMarineCenter.y < pMiniMapTile->m_vRoomMaxs.y )
		{
			if ( !pMiniMapTile->m_bVisited )
			{
				pMiniMapTile->m_bVisited = true;
				pMiniMapTile->m_bUncovered = true;

				UncoverAdjacentTiles( pMiniMapTile, 4 );
			}

			pMiniMapTile->m_bPlayerInTile = true;
			pPlayerTile = pMiniMapTile;
		}

		if ( m_bFullRoomObjectives )
		{
			for ( int iObjective = 0; iObjective < m_iNumObjectives; ++iObjective )
			{
				if ( m_vObjectives[ iObjective ].x > pMiniMapTile->m_vRoomMins.x && 
					m_vObjectives[ iObjective ].x < pMiniMapTile->m_vRoomMaxs.x && 
					m_vObjectives[ iObjective ].y > pMiniMapTile->m_vRoomMins.y && 
					m_vObjectives[ iObjective ].y < pMiniMapTile->m_vRoomMaxs.y )
				{
					pMiniMapTile->m_bObjective = true;
				}
			}
		}
	}

	if ( pPlayerTile )
	{
		asw_current_tile.SetValue( pPlayerTile->m_szFullMapName );
	}
	else
	{
		asw_current_tile.SetValue( "<not in tile>" );
	}

	if ( asw_threat_map_debug.GetBool() && !m_pThreatMapPanel )
	{
		m_pThreatMapPanel = new ThreatMapPanel( this, "ThreatMapPanel" );
	}
	else if ( !asw_threat_map_debug.GetBool() && m_pThreatMapPanel )
	{
		m_pThreatMapPanel->MarkForDeletion();
		m_pThreatMapPanel = NULL;
	}

	// Update the zoom
	m_flCurrentZoom = Approach( m_flDesiredZoom, m_flCurrentZoom, gpGlobals->frametime * 2.0f );

	// Set full view hint text
	char szMinimapKeyHint[ 256 ];
	Q_snprintf( szMinimapKeyHint, sizeof( szMinimapKeyHint ), ( m_bFullView ? "(%s) Mini Map" : "(%s) Full Map" ), ASW_FindKeyBoundTo( "ingamebriefing" ) );	// FIXME: Localize!
	m_pFullViewKey->SetText( szMinimapKeyHint );
}

void CASWHudMinimap::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetBgColor( Color(255,255,255,0) );

	m_pScannerOverlayPanel->SetImage("swarm/HUD/scanner");
	m_pScannerOverlayPanel->SetShouldScaleImage(true);

	m_pInterlacePanel->SetImage("swarm/Computer/ComputerCameraBlack");
	m_pInterlacePanel->SetShouldScaleImage(true);
	
	m_pNoisePanel->SetImage("swarm/Computer/TVNoise");
	m_pNoisePanel->SetShouldScaleImage(true);
}

void CASWHudMinimap::Paint()
{
	VPROF_BUDGET( "CASWHudMinimap::Paint", VPROF_BUDGETGROUP_ASW_CLIENT );
	
	BaseClass::Paint();

	m_pLinePanel->SetBounds( 0, 0, GetWide(), GetTall() );

	if ( asw_scanner_background.GetBool() )
	{
		surface()->DrawSetColor(Color(10,10,10,asw_scanner_background_alpha.GetInt()));
		surface()->DrawFilledRect( 0, 0, GetWide(), GetTall() );
	}

	PaintTiles();
}

// converts a world coord into normalized -1.0f to 1.0f where 0.0 is the center of the map
Vector2D CASWHudMinimap::WorldPosToNormalized( const Vector &vWorldPos )
{
	Vector2D offset( vWorldPos.x - m_vMapOrigin.x, vWorldPos.y - m_vMapOrigin.y );

	offset.x /= m_flFullRange;
	offset.y /= m_flFullRange;

	return offset;
}

// converts a world scale into normalized -1.0f to 1.0f where 0.0 is the center of the map
Vector2D CASWHudMinimap::WorldScaleToNormalized( const Vector &vWorldScale )
{
	return vWorldScale.AsVector2D() / m_flFullRange;
}

// converts normalized value into actual position in the map panel
Vector2D CASWHudMinimap::NormalizedPosToPanel( const Vector2D &vNormalizedPos )
{
	Vector2D vPos = vNormalizedPos;
	
	if ( !m_bFullView )
	{
		vPos += ( m_vMapOrigin.AsVector2D() - m_MapCentre ) / m_flFullRange;
		vPos *= ( m_flFullRange / GetMapRange() );
	}

	vPos.y *= -1.0f;	// invert the Y
		
	vPos = ( vPos + Vector2D( 1.0f, 1.0f ) ) * 0.5f;

	vPos.x *= GetWide();
	vPos.y *= GetTall();

	return vPos;
}

// converts normalized value into actual position in the map panel
Vector2D CASWHudMinimap::NormalizedScaleToPanel( const Vector2D &vNormalizedScale )
{
	Vector2D vScale = vNormalizedScale * ( m_flFullRange / GetMapRange() ) * 0.5f;

	vScale.x *= GetWide();
	vScale.y *= GetTall();

	return vScale;
}

// converts panel pos to it's rotated position based on the view
Vector2D CASWHudMinimap::PanelPosToRotated2D( const Vector2D &vPanelPos )
{
	return PanelPosToRotated( vPanelPos ).AsVector2D();
}

// converts panel pos to it's rotated position based on the view
Vector CASWHudMinimap::PanelPosToRotated( const Vector2D &vPanelPos )
{
	Vector vShiftedPos;
	vShiftedPos.x = vPanelPos.x - m_PanelWorldCentre.x;
	vShiftedPos.y = vPanelPos.y - m_PanelWorldCentre.y;
	vShiftedPos.z = 0.0f;

	Vector vRotatedPos;
	VectorRotate( vShiftedPos, m_angGlobalView, vRotatedPos );

	vRotatedPos.x += m_PanelWorldCentre.x;
	vRotatedPos.y += m_PanelWorldCentre.y;

	return vRotatedPos;
}

Vector2D CASWHudMinimap::WorldPosToPanel( const Vector &vWorldPos )
{
	return NormalizedPosToPanel( WorldPosToNormalized( vWorldPos ) );
}

Vector2D CASWHudMinimap::WorldScaleToPanel( const Vector &vWorldScale )
{
	return NormalizedScaleToPanel( WorldScaleToNormalized( vWorldScale ) );
}

float CASWHudMinimap::WorldScaleToPanel( float flScale )
{
	Vector vTemp( flScale, 0.0f, 0.0f );
	Vector2D vTemp2D = NormalizedScaleToPanel( WorldScaleToNormalized( vTemp ) );
	return vTemp2D.x;
}

Vector2D CASWHudMinimap::PanelPosToWorld( const Vector2D &vPanelPos )
{
	Vector2D vNormalizedPos = vPanelPos;
	vNormalizedPos.x /= GetWide();
	vNormalizedPos.y /= GetTall();

	vNormalizedPos *= 2.0f;
	vNormalizedPos -= Vector2D( 1.0f, 1.0f );

	vNormalizedPos.y *= -1.0f;	// invert the Y

	Vector2D vOrigin = ( m_bFullView ? m_vMapOrigin.AsVector2D() : m_MapCentre );

	Vector2D vWorldOffset( vNormalizedPos.x, vNormalizedPos.y );

	vWorldOffset *= GetMapRange();

	return vOrigin + vWorldOffset;
}


// loads in the script file for a particular map to set scale/origin
void CASWHudMinimap::SetMap(const char * levelname)
{
	// load new KeyValues
	if ( m_MapKeyValues )
		m_MapKeyValues->deleteThis();

	m_MapKeyValues = new KeyValues( levelname );

	char tempfile[MAX_PATH];
	Q_snprintf( tempfile, sizeof( tempfile ), "resource/swarm/overviews/%s.txt", levelname );
	
	if ( !m_MapKeyValues->LoadFromFile( filesystem, tempfile, "GAME" ) )
	{
		// try to load it directly from the maps folder
		Q_snprintf( tempfile, sizeof( tempfile ), "maps/%s.txt", levelname );
		if ( !m_MapKeyValues->LoadFromFile( filesystem, tempfile, "GAME" ) )
		{
			InitTiles();
			return;
		}
	}	

	// TODO release old texture ?

	m_nMapTextureID = surface()->CreateNewTextureID();

	//if we have not uploaded yet, lets go ahead and do so	
	surface()->DrawSetTextureFile( m_nMapTextureID, m_MapKeyValues->GetString("material"), true, false);

	m_vMapOrigin.x = m_MapKeyValues->GetInt("pos_x");
	m_vMapOrigin.y = m_MapKeyValues->GetInt("pos_y");
	m_flFullRange = m_MapKeyValues->GetFloat("scale", 1.0f);
	m_iMapTextureWidth = 1024;
	m_iMapTextureHeight = 1024;
	Q_snprintf(m_szMissionTitle, sizeof(m_szMissionTitle),m_MapKeyValues->GetString("missiontitle"));
	m_bHasOverview = true;
}

void CASWHudMinimap::ClearTiles( void )
{
 	for ( int i = 0; i < m_TileTGAImages.Count(); ++i )
	{
		m_TileTGAImages[ i ].m_TileTGAImage->MarkForDeletion();
		//surface()->DestroyTextureID( m_TileTGAImages[ i ].m_nTextureID );
	}

	m_TileTGAImages.RemoveAll();
}

void CASWHudMinimap::InitTiles( void )
{
	if ( missionchooser )
	{
		IASW_Random_Missions *pRandomMissions = missionchooser->RandomMissions();

		if ( pRandomMissions && pRandomMissions->ValidMapLayout() )
		{
			m_nMapTextureID = surface()->CreateNewTextureID();
			surface()->DrawSetTextureFile( m_nMapTextureID, "vgui/swarm/hud/generated_overview", true, false );
			// TODO: calibrate map
			m_vMapOrigin.x = 0;
			m_vMapOrigin.y = 0;
			m_iMapTextureWidth = 1024;		// TODO: measure the size of our overview RT
			m_iMapTextureHeight = 1024;

			KeyValues *pGenerationOptions = pRandomMissions->GetGenerationOptions();
			Color rgbaRoomStartColor;

			if ( pGenerationOptions )
			{
				Q_snprintf( m_szMissionTitle, sizeof( m_szMissionTitle ), pGenerationOptions->GetString( "MissionName" ) );
				m_bFullRoomObjectives = pGenerationOptions->GetBool( "FullRoomObjectives" );
				//rgbaRoomStartColor = m_bFullRoomObjectives ? Color( 255, 0, 0, 128 ) : Color( 255, 255, 255, 255 );
				rgbaRoomStartColor = Color( 200, 25, 25, 255 );
			}
			else
			{
				Q_snprintf( m_szMissionTitle, sizeof( m_szMissionTitle ), "Generated Mission" );
				m_bFullRoomObjectives = true;
				rgbaRoomStartColor = Color( 200, 25, 25, 255 );
			}

			m_bHasOverview = true;
			//asw_generate_overview.SetValue( 1 );

			// Initialize tiles
			ClearTiles();

			// Clear out global bounds
			Vector vecWorldMins, vecWorldMaxs;
			vecWorldMins = Vector( FLT_MAX, FLT_MAX, FLT_MAX );
			vecWorldMaxs = -vecWorldMins;
			//pRandomMissions->GetMapBounds( &vecWorldMins, &vecWorldMaxs );

			int iNumRooms = pRandomMissions->GetNumRooms();

			// Add each room image to the list and set up its properties
			for ( int i = 0; i < iNumRooms; ++i )
			{
				IASW_Room_Details* pRoom = missionchooser->RandomMissions()->GetRoomDetails( i );
				if ( !pRoom )
					continue;

				int nTile = m_TileTGAImages.AddToTail();
				MiniMapTile_t *pMiniMapTile = &(m_TileTGAImages[ nTile ]);

				for ( int j = 0; j < pRoom->GetNumExits(); ++j )
				{
					IASW_Room_Details* pAdjacentRoom = pRoom->GetAdjacentRoom( j );

					int nOtherTile = 0;

					for ( int k = 0; k < i; ++k )
					{
						IASW_Room_Details* pOtherRoom = missionchooser->RandomMissions()->GetRoomDetails( k );
						if ( !pOtherRoom )
							continue;

						if ( pOtherRoom == pAdjacentRoom )
						{
							MiniMapTile_t *pOtherMiniMapTile = &(m_TileTGAImages[ nOtherTile ]);
							pOtherMiniMapTile->m_AdjacentTiles.AddToTail( nTile );
							pMiniMapTile->m_AdjacentTiles.AddToTail( nOtherTile );
						}

						nOtherTile++;
					}
				}

				pMiniMapTile->m_TileTGAImage = new CTGAImagePanel( this, "BonusMapTGAImage" );

				char szThumbnailName[ MAX_PATH ];

				pRoom->GetFullRoomName( pMiniMapTile->m_szFullMapName, sizeof( pMiniMapTile->m_szFullMapName ) );
				pRoom->GetThumbnailName( szThumbnailName, sizeof( szThumbnailName ) );

				Vector vecRoomMins, vecRoomMaxs;
				pRoom->GetWorldBounds( &pMiniMapTile->m_vRoomMins, &pMiniMapTile->m_vRoomMaxs );

				// Non treasure rooms contribute to the global bounds
				if ( !pRoom->HasTag( "Treasure" ) )
				{
					VectorMin( vecWorldMins, pMiniMapTile->m_vRoomMins, vecWorldMins );
					VectorMax( vecWorldMaxs, pMiniMapTile->m_vRoomMaxs, vecWorldMaxs );
				}

				pMiniMapTile->m_TileTGAImage->SetTGAFilename( szThumbnailName );
				pMiniMapTile->m_TileTGAImage->SetShouldScaleImage( true );
				pMiniMapTile->m_TileTGAImage->SetZPos( -1 );
				pMiniMapTile->m_TileTGAImage->SetImageColor( rgbaRoomStartColor );

				pMiniMapTile->m_bVisited = false;
				pMiniMapTile->m_bUncovered = false;
				pMiniMapTile->m_bResupply = pRoom->HasTag( "Resupply" );
			}

			// Make global bounds into a square so we keep aspect ratio
			Vector vecWorldSize = vecWorldMaxs - vecWorldMins;

			if ( vecWorldSize.x < vecWorldSize.y )
			{
				float flGrowth = vecWorldSize.y - vecWorldSize.x;
				vecWorldSize.x = vecWorldSize.y;
				vecWorldMins.x -= flGrowth * 0.5f;
				vecWorldMaxs.x += flGrowth * 0.5f;
			}
			else if ( vecWorldSize.x > vecWorldSize.y )
			{
				float flGrowth = vecWorldSize.x - vecWorldSize.y;
				vecWorldSize.y = vecWorldSize.x;
				vecWorldMins.y -= flGrowth * 0.5f;
				vecWorldMaxs.y += flGrowth * 0.5f;
			}

			// Set global origin and scale from bounds
			m_vMapOrigin = ( vecWorldMins + vecWorldMaxs ) * 0.5f;
			m_flFullRange = MAX( vecWorldMaxs.x - vecWorldMins.x, vecWorldMaxs.y - vecWorldMins.y ) * 0.5f;

			// Set tile positions relative to global scale
			for ( int iTile = 0; iTile < m_TileTGAImages.Count(); ++iTile )
			{
				MiniMapTile_t *pMiniMapTile = &(m_TileTGAImages[ iTile ]);

				// get my position in the texture
				pMiniMapTile->m_vNormalizedPos = WorldPosToNormalized( pMiniMapTile->m_vRoomMins );
				pMiniMapTile->m_vNormalizedSize = WorldScaleToNormalized( pMiniMapTile->m_vRoomMaxs - pMiniMapTile->m_vRoomMins );
				pMiniMapTile->m_vNormalizedPos.y += pMiniMapTile->m_vNormalizedSize.y;	// Use bottom edge instead of top edge
			}

			return;
		}
	}

	m_nMapTextureID = surface()->CreateNewTextureID();
	surface()->DrawSetTextureFile( m_nMapTextureID, "vgui/swarm/hud/scanner", true, false );

	// put in some default numbers so the scanner works
	m_vMapOrigin.x = 0;
	m_vMapOrigin.y = 0;
	m_flFullRange = 25.0f;
	Q_snprintf( m_szMissionTitle, sizeof( m_szMissionTitle ), "Unnamed Mission" );
	m_bHasOverview = false;
}

void CASWHudMinimap::FireGameEvent( IGameEvent * event )
{
	const char * type = event->GetName();
	//Msg("Minimap firegameevent %s\n", type);
	if ( Q_strcmp(type, "game_newmap") == 0 )
	{
		SetMap( event->GetString("mapname") );
		m_MapLines.RemoveAll();
		m_fLastBlipSpeechTime = -100.0f;
	}
	else if ( Q_strcmp(type, "game_newmaplayout") == 0 )
	{
		SetMap( event->GetString("mapname") );
		m_MapLines.RemoveAll();
		m_fLastBlipSpeechTime = -100.0f;
	}
	else if ( Q_strcmp(type, "server_spawn") == 0 )
	{
		const char *hostname = event->GetString( "hostname" );
		Q_snprintf(m_szServerName, sizeof(m_szServerName), "%s", hostname);
	}
}

bool CASWHudMinimap::MouseClick( int x, int y, bool bRightClick, bool bDown )
{
	if (!ShouldDraw() || !asw_minimap_clicks.GetBool())
		return false;

	if (!bDown)
	{
		m_bDrawingMapLines = false;
		return false;
	}

	if (bRightClick)
		return false;

	if (!IsWithinMapBounds(x,y))
		return false;

	int ox, oy;
	GetScaledOffset(ox, oy);

	SendMapLine(x+ox,y+oy,true);
	m_bDrawingMapLines = true;

	return true;
}

bool CASWHudMinimap::IsWithinMapBounds(int x, int y)
{
	int posx, posy;
	if ( m_nMapTextureID == -1 )
		return false;

	GetPos( posx, posy );
	x -= posx;
	y -= posy;

	return (x >= 0 && y >= 0 && x <= GetWide() && y <= GetTall() );	
}

void CASWHudMinimap::ClipToMapBounds(int &x, int &y)
{
	int wide, tall;
	int posx, posy;
	GetPos( posx, posy );
	int ox, oy;
	GetScaledOffset( ox, oy );
	posx += ox;
	posy += oy;
	GetSize( wide, tall );	
	wide *= asw_hud_scale.GetFloat();
	tall *= asw_hud_scale.GetFloat();
	if ( x > posx + wide )
		x = posx + wide;
	if ( x < posx )
		x = posx;
	if ( y > posy + tall )
		y = posy + tall;
	if ( y < posy )
		y = posy;	
}

// drawing a map line at point x and y on the hud element
void CASWHudMinimap::SendMapLine( int x, int y, bool bInitial )
{
	C_ASW_Player *local = C_ASW_Player::GetLocalASWPlayer();
	if ( local )
	{
		C_ASW_Marine *marine = local->GetMarine();
		if ( marine )
		{
			int wide, tall, posx, posy;
			GetSize( wide, tall );
			wide *= asw_hud_scale.GetFloat();
			tall *= asw_hud_scale.GetFloat();
			GetPos( posx, posy);
			int ox, oy;
			GetScaledOffset( ox, oy );
			posx += ox;
			posy += oy;
			x -= posx;
			y -= posy;

			// find the world position we clicked on
			Vector2D vecMapLinePos = PanelPosToWorld( Vector2D( x, y ) );
			
			// notify the server of this!
			char buffer[64];
			int linetype = bInitial ? 0 : 1;
			Q_snprintf( buffer, sizeof(buffer), "cl_mapline %d %d %d", linetype, (int) vecMapLinePos.x, (int) vecMapLinePos.y );
			engine->ClientCmd(buffer);

			m_fLastMapLine = gpGlobals->curtime;

			// short circuit add it to your own list
			MapLine line;
			line.player_index = local->entindex();
			line.worldpos.x = (int) vecMapLinePos.x;
			line.worldpos.y = (int) vecMapLinePos.y;
			line.created_time = gpGlobals->curtime;
			if (linetype == 1)		// links to a previous
			{
				line.bLink = true;
			}
			else
			{
				if (gpGlobals->curtime > m_fLastMinimapDrawSound + 5.0f)
				{
					CLocalPlayerFilter filter;
					C_BaseEntity::EmitSound( filter, -1, "ASWScanner.Drawing" );
					m_fLastMinimapDrawSound = gpGlobals->curtime;
				}
			}
			m_MapLines.AddToTail(line);
		}
	}
}

void CASWHudMinimap::SetFullView( bool bFullView )
{
	if ( m_bFullView == bFullView )
	{
		return;
	}

	m_bFullView = bFullView;
	InvalidateLayout();
}

float CASWHudMinimap::GetMapRange( void )
{
	return ( m_bFullView ? m_flFullRange : asw_scanner_range.GetFloat() * m_flCurrentZoom );
}

void CASWHudMinimap::DrawRotatedTexturedPolygon( int nTexture, const Vector2D &vPos, const QAngle &angFacing, int nSizeX, int nSizeY, Color color, float flClampBuffer )
{
	int iHalfSizeY = nSizeY * 0.5f;

	// set up a square to the right
	int xoffset = -2;
	int yoffset = 1;
	Vector vecCornerTL( xoffset, nSizeY * -0.5f + yoffset, 0 );
	Vector vecCornerTR( nSizeX + xoffset, -iHalfSizeY + yoffset, 0 );
	Vector vecCornerBR( nSizeX + xoffset, iHalfSizeY + yoffset, 0 );
	Vector vecCornerBL( xoffset, nSizeY * 0.5f+ yoffset, 0);
	Vector vecCornerTL_rotated, vecCornerTR_rotated, vecCornerBL_rotated, vecCornerBR_rotated;

	// rotate it by our facing yaw
	if ( angFacing.x == 0.0f && angFacing.y == 0.0f && angFacing.z == 0.0f )
	{
		vecCornerTL_rotated = vecCornerTL;
		vecCornerTR_rotated = vecCornerTR;
		vecCornerBR_rotated = vecCornerBR;
		vecCornerBL_rotated = vecCornerBL;
	}
	else
	{
		VectorRotate( vecCornerTL, angFacing, vecCornerTL_rotated );
		VectorRotate( vecCornerTR, angFacing, vecCornerTR_rotated );
		VectorRotate( vecCornerBR, angFacing, vecCornerBR_rotated );
		VectorRotate( vecCornerBL, angFacing, vecCornerBL_rotated );
	}

	// Position of the corners rotated in place
	Vector2D vLocalCornerTL = vPos + vecCornerTL_rotated.AsVector2D();
	Vector2D vLocalCornerTR = vPos + vecCornerTR_rotated.AsVector2D();
	Vector2D vLocalCornerBR = vPos + vecCornerBR_rotated.AsVector2D();
	Vector2D vLocalCornerBL = vPos + vecCornerBL_rotated.AsVector2D();

	// Rotate around the global center by the global rotation
	Vector2D vGlobalCornerTL, vGlobalCornerTR, vGlobalCornerBR, vGlobalCornerBL;

	if ( m_angGlobalView.x == 0.0f && m_angGlobalView.y == 0.0f && m_angGlobalView.z == 0.0f )
	{
		vGlobalCornerTL = vLocalCornerTL;
		vGlobalCornerTR = vLocalCornerTR;
		vGlobalCornerBR = vLocalCornerBR;
		vGlobalCornerBL = vLocalCornerBL;
	}
	else
	{
		vGlobalCornerTL = PanelPosToRotated2D( vLocalCornerTL );
		vGlobalCornerTR = PanelPosToRotated2D( vLocalCornerTR );
		vGlobalCornerBR = PanelPosToRotated2D( vLocalCornerBR );
		vGlobalCornerBL = PanelPosToRotated2D( vLocalCornerBL );
	}

	if ( flClampBuffer < 0.0f )
	{
		// Skip rendering if it's out of bounds
		if ( vGlobalCornerTL.x < 0.0f && vGlobalCornerTR.x < 0.0f && vGlobalCornerBR.x < 0.0f && vGlobalCornerBL.x < 0.0f )
			return;

		if ( vGlobalCornerTL.x >= GetWide() && vGlobalCornerTR.x >= GetWide() && vGlobalCornerBR.x >= GetWide() && vGlobalCornerBL.x >= GetWide() )
			return;

		if ( vGlobalCornerTL.y < 0.0f && vGlobalCornerTR.y < 0.0f && vGlobalCornerBR.y < 0.0f && vGlobalCornerBL.y < 0.0f )
			return;

		if ( vGlobalCornerTL.y >= GetTall() && vGlobalCornerTR.y >= GetTall() && vGlobalCornerBR.y >= GetTall() && vGlobalCornerBL.y >= GetTall() )
			return;
	}
	else
	{
		// Force it inside the bounds
		if ( vGlobalCornerTL.x < flClampBuffer || vGlobalCornerTR.x < flClampBuffer || vGlobalCornerBR.x < flClampBuffer || vGlobalCornerBL.x < flClampBuffer )
		{
			float flShift = flClampBuffer - MIN( vGlobalCornerTL.x, MIN( vGlobalCornerTR.x, MIN( vGlobalCornerBR.x, vGlobalCornerBL.x ) ) );
			vGlobalCornerTL.x += flShift;
			vGlobalCornerTR.x += flShift;
			vGlobalCornerBR.x += flShift;
			vGlobalCornerBL.x += flShift;
		}

		if ( vGlobalCornerTL.y < flClampBuffer || vGlobalCornerTR.y < flClampBuffer || vGlobalCornerBR.y < flClampBuffer || vGlobalCornerBL.y < flClampBuffer )
		{
			float flShift = flClampBuffer - MIN( vGlobalCornerTL.y, MIN( vGlobalCornerTR.y, MIN( vGlobalCornerBR.y, vGlobalCornerBL.y ) ) );
			vGlobalCornerTL.y += flShift;
			vGlobalCornerTR.y += flShift;
			vGlobalCornerBR.y += flShift;
			vGlobalCornerBL.y += flShift;
		}

		float flRightEdge = ( GetWide() - flClampBuffer );

		if ( vGlobalCornerTL.x > flRightEdge || vGlobalCornerTR.x > flRightEdge || vGlobalCornerBR.x > flRightEdge || vGlobalCornerBL.x > flRightEdge )
		{
			float flShift = flRightEdge - MAX( vGlobalCornerTL.x, MAX( vGlobalCornerTR.x, MAX( vGlobalCornerBR.x, vGlobalCornerBL.x ) ) );
			vGlobalCornerTL.x += flShift;
			vGlobalCornerTR.x += flShift;
			vGlobalCornerBR.x += flShift;
			vGlobalCornerBL.x += flShift;
		}

		float flBottomEdge = ( GetTall() - flClampBuffer );

		if ( vGlobalCornerTL.y > flBottomEdge || vGlobalCornerTR.y > flBottomEdge || vGlobalCornerBR.y > flBottomEdge || vGlobalCornerBL.y > flBottomEdge )
		{
			float flShift = flBottomEdge - MAX( vGlobalCornerTL.y, MAX( vGlobalCornerTR.y, MAX( vGlobalCornerBR.y, vGlobalCornerBL.y ) ) );
			vGlobalCornerTL.y += flShift;
			vGlobalCornerTR.y += flShift;
			vGlobalCornerBR.y += flShift;
			vGlobalCornerBL.y += flShift;
		}
	}

	surface()->DrawSetColor( color );
	surface()->DrawSetTexture( nTexture );
	Vertex_t points[4] = 
	{ 
		Vertex_t( vGlobalCornerTL, Vector2D( 0, 0 ) ), 
		Vertex_t( vGlobalCornerTR, Vector2D( 1, 0 ) ), 
		Vertex_t( vGlobalCornerBR, Vector2D( 1, 1 ) ), 
		Vertex_t( vGlobalCornerBL, Vector2D( 0, 1 ) ) 
	}; 
	surface()->DrawTexturedPolygon( 4, points );
}

void CASWHudMinimap::DrawRotatedRect( Color color, bool bFilled, const Vector2D &vPos1, const Vector2D &vPos2 )
{
	Vector2D vecCornerTL( vPos1.x, vPos1.y );
	Vector2D vecCornerTR( vPos2.x, vPos1.y );
	Vector2D vecCornerBR( vPos2.x, vPos2.y );
	Vector2D vecCornerBL( vPos1.x, vPos2.y );

	// Rotate around the global center by the global rotation
	Vector vGlobalCornerTL, vGlobalCornerTR, vGlobalCornerBR, vGlobalCornerBL;

	if ( m_angGlobalView.x == 0.0f && m_angGlobalView.y == 0.0f && m_angGlobalView.z == 0.0f )
	{
		vGlobalCornerTL = Vector( vecCornerTL.x, vecCornerTL.y, 0.0f );
		vGlobalCornerTR = Vector( vecCornerTR.x, vecCornerTR.y, 0.0f );
		vGlobalCornerBR = Vector( vecCornerBR.x, vecCornerBR.y, 0.0f );
		vGlobalCornerBL = Vector( vecCornerBL.x, vecCornerBL.y, 0.0f );
	}
	else
	{
		vGlobalCornerTL = PanelPosToRotated( vecCornerTL );
		vGlobalCornerTR = PanelPosToRotated( vecCornerTR );
		vGlobalCornerBR = PanelPosToRotated( vecCornerBR );
		vGlobalCornerBL = PanelPosToRotated( vecCornerBL );
	}

	Vector vMinExtents = vGlobalCornerTL;
	VectorMin( vMinExtents, vGlobalCornerTR, vMinExtents );
	VectorMin( vMinExtents, vGlobalCornerBL, vMinExtents );
	VectorMin( vMinExtents, vGlobalCornerBR, vMinExtents );

	Vector vMaxExtents = vGlobalCornerBR;
	VectorMax( vMaxExtents, vGlobalCornerTL, vMaxExtents );
	VectorMax( vMaxExtents, vGlobalCornerTR, vMaxExtents );
	VectorMax( vMaxExtents, vGlobalCornerBL, vMaxExtents );

	surface()->DrawSetColor( color );

	if ( bFilled )
	{
		surface()->DrawFilledRect( vMinExtents.x, vMinExtents.y, vMaxExtents.x, vMaxExtents.y );
	}
	else
	{
		surface()->DrawOutlinedRect( vMinExtents.x, vMinExtents.y, vMaxExtents.x, vMaxExtents.y );
	}
}

void CASWHudMinimap::PaintTiles( void )
{
	QAngle angNoRotation = QAngle( 0.0f, 0.0f, 0.0f );

	Color colorWhite = Color( 255, 255, 255, 255 );
	Color colorRed = Color( 200, 25, 25, 255 );
	Color colorBlue = Color( 25, 25, 200, 255 );

	for ( int iTile = 0; iTile < m_TileTGAImages.Count(); ++iTile )
	{
		MiniMapTile_t *pMiniMapTile = &(m_TileTGAImages[ iTile ]);

		int nTextureID = pMiniMapTile->m_TileTGAImage->GetTextureID();

		if ( nTextureID == -1 )
			continue;

		pMiniMapTile->m_TileTGAImage->SetVisible( false );

		// Don't draw tiles that haven't been uncovered
		// HACK HACK: Need to do this inside the loop for now to work with our cheap way of getting texture IDs from the TGA image panel
		if ( !m_bFullView || !pMiniMapTile->m_bUncovered )
			continue;

		Vector2D vPanelPos = NormalizedPosToPanel( pMiniMapTile->m_vNormalizedPos );
		Vector2D vPanelSize = NormalizedScaleToPanel( pMiniMapTile->m_vNormalizedSize );

		Vector2D vPanelCenter = vPanelPos;
		vPanelCenter.y += vPanelSize.y / 2;

		Color *pColor = NULL;
		if ( pMiniMapTile->m_bResupply )
		{
			pColor = &colorBlue;
		}
		else if ( pMiniMapTile->m_bVisited )
		{
			pColor = &colorWhite;
		}
		else
		{
			pColor = &colorRed;
		}

		DrawRotatedTexturedPolygon( nTextureID, vPanelCenter, angNoRotation, vPanelSize.x + 1.0f, vPanelSize.y + 1.0f, *pColor );
	}
}

void CASWHudMinimap::GetScaledOffset(int &ox, int &oy)
{
	int wide, tall;
	GetSize(wide,tall);
	int scaled_wide = wide * asw_hud_scale.GetFloat();
	int scaled_tall = tall * asw_hud_scale.GetFloat();

	ox = wide - scaled_wide;
	oy = tall - scaled_tall;
}

bool CASWHudMinimap::UseDrawCrosshair(float x, float y)
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (!pPlayer || !pPlayer->GetMarine() || !asw_minimap_clicks.GetBool())
		return false;
	return IsWithinMapBounds(x,y);
}

void CASWHudMinimap::CheckBlipSpeech(int iMarine)
{
	// check if it's been a while since we had any movement
	if (gpGlobals->curtime - m_fLastBlipSpeechTime > ASW_BLIP_SPEECH_INTERVAL)
	{		
		C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
		pPlayer->SendBlipSpeech(iMarine);
	}
	m_fLastBlipSpeechTime = gpGlobals->curtime;		// bump the time to current even if we didn't say anything, so we don't continually say movement when there are blips all the time
}

void CASWHudMinimap::UncoverAdjacentTiles( MiniMapTile_t *pMiniMapTile, int nDepth, int nCurrentDepth )
{
	++nCurrentDepth;

	for ( int nAdjacentTile = 0; nAdjacentTile < pMiniMapTile->m_AdjacentTiles.Count(); ++nAdjacentTile )
	{
		MiniMapTile_t *pAdjacentMiniMapTile = &(m_TileTGAImages[ pMiniMapTile->m_AdjacentTiles[ nAdjacentTile ] ]);
		pAdjacentMiniMapTile->m_bUncovered = true;

		if ( nCurrentDepth < nDepth )
		{
			UncoverAdjacentTiles( pAdjacentMiniMapTile, nDepth, nCurrentDepth );
		}
	}
}

void CASWHudMinimapLinePanel::PaintFollowLine(C_BaseEntity *pMarine, C_BaseEntity *pTarget)
{
	if ( !pMarine || !pTarget )
		return;

	surface()->DrawSetTexture(m_pMap->m_nWhiteTexture);
	vgui::Vertex_t start, end;

	Vector2D startTexturePos = m_pMap->WorldPosToPanel(pMarine->GetAbsOrigin());
	Vector2D endTexturePos = m_pMap->WorldPosToPanel(pTarget->GetAbsOrigin());
	Vector2D start2D, end2D;
	start2D = startTexturePos;
	end2D = endTexturePos;
	
	float x, y, x2,y2;
	x = start2D.x;
	y = start2D.y;
	x2 = end2D.x;
	y2 = end2D.y;
	float alpha = 255;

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

	// draw main line
	surface()->DrawSetColor(Color(255,0,0, 0.5f * alpha));
	start.Init(Vector2D(x,y), Vector2D(0,0));
	end.Init(Vector2D(x2,y2), Vector2D(1,1));
	SoftLine::DrawPolygonLine(start, end);
	
	// draw translucent ones around it to give it some softness	
	surface()->DrawSetColor(Color(255,0,0, 0.5f * alpha));

	start.Init(Vector2D(x - 0.50f,y - 0.50f), Vector2D(0,0));
	end.Init(Vector2D(x2 - 0.50f,y2 - 0.50f), Vector2D(1,1));
	SoftLine::DrawPolygonLine(start, end);

	start.Init(Vector2D(x + 0.50f,y - 0.50f), Vector2D(0,0));
	end.Init(Vector2D(x2 + 0.50f,y2 - 0.50f), Vector2D(1,1));
	SoftLine::DrawPolygonLine(start, end);

	start.Init(Vector2D(x - 0.50f,y + 0.50f), Vector2D(0,0));
	end.Init(Vector2D(x2 - 0.50f,y2 + 0.50f), Vector2D(1,1));
	SoftLine::DrawPolygonLine(start, end);

	start.Init(Vector2D(x + 0.50f,y + 0.50f), Vector2D(0,0));
	end.Init(Vector2D(x2 + 0.50f,y2 + 0.50f), Vector2D(1,1));
	SoftLine::DrawPolygonLine(start, end);
}

CASWHudMinimap_Border::CASWHudMinimap_Border(vgui::Panel *pParent, const char *pElementName, CASWHudMinimap *pMinimap) :
	vgui::Panel(pParent, pElementName)
{
	m_pMinimap = pMinimap;
}

void CASWHudMinimap_Border::PaintBackground()
{
	if (ASWGameRules())
	{
		if (ASWGameRules()->IsIntroMap() || ASWGameRules()->IsOutroMap())
			return;
	}
	if (m_pMinimap && !m_pMinimap->ShouldDraw())
		return;

	if (!asw_draw_hud.GetBool() || m_nBlackBarTexture == -1 || (ASWGameRules() && ASWGameRules()->IsTutorialMap()))
	{
		return;
	}
	if ( !asw_scanner_background.GetBool() )
		return;
	
	vgui::surface()->DrawSetColor(Color(255,255,255,asw_scanner_background_alpha.GetInt() * (asw_hud_alpha.GetInt()/255)));
	vgui::surface()->DrawSetTexture(m_nBlackBarTexture);
	vgui::Vertex_t points[4] = 
	{ 
	vgui::Vertex_t( Vector2D(0, 0),										Vector2D(0,0) ), 
	vgui::Vertex_t( Vector2D(GetWide(), 0),									Vector2D(1,0) ), 
	vgui::Vertex_t( Vector2D(GetWide(), GetTall()),		Vector2D(1,1) ),
	vgui::Vertex_t( Vector2D(0, GetTall()),		Vector2D(0,1) )
	};
	vgui::surface()->DrawTexturedPolygon( 4, points );	
}

CON_COMMAND_F( asw_get_tile_name, "Dumps the name of the tile that the marine is currently in to the console", FCVAR_CHEAT )
{
	CASWHudMinimap *pMinimap = GET_HUDELEMENT( CASWHudObjective )->GetMinimap();

	if ( !pMinimap )
	{
		DevMsg( "Mini map does not exist.\n" );
		return;
	}

	DevMsg( "Local marine in tile named %s\n", asw_current_tile.GetString() );
}

CON_COMMAND_F( asw_map_toggle_full, "Toggles between full and minimap.", FCVAR_NONE )
{
	CASWHudMinimap *pMinimap = GET_HUDELEMENT( CASWHudObjective )->GetMinimap();

	if ( !pMinimap )
	{
		DevMsg( "Mini map does not exist.\n" );
		return;
	}

	pMinimap->SetFullView( !pMinimap->GetFullView() );
}