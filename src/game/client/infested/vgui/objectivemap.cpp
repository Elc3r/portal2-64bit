#include "cbase.h"

#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/TextImage.h"
#include "WrappedLabel.h"
#include "c_asw_game_resource.h"
#include "ObjectiveMap.h"
#include "ObjectiveMapMarkPanel.h"
#include "c_asw_player.h"
#include "c_asw_objective.h"
#include "vgui_controls/AnimationController.h"
#include "ObjectiveTitlePanel.h"
#include "ObjectiveDetailsPanel.h"
#include <vgui/ISurface.h>
#include <KeyValues.h>
#include "filesystem.h"
#include "asw_hud_minimap.h"
#include "asw_hud_objective.h"
#include "hud_element_helper.h"
#include "SoftLine.h"
#include <vgui/ISurface.h>
#include "c_asw_marine.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

#define MAP_SIZE 0.66666f
extern ConVar asw_fog_of_war;

ObjectiveMap::ObjectiveMap(Panel *parent, const char *name) : Panel(parent, name)
{	
	m_pDetailsPanel = NULL;
	m_pQueuedObjective = NULL;

	m_pMapImage = new vgui::ImagePanel(this, "ObjectiveMapImage");
	m_pMapImage->SetShouldScaleImage(true);
	m_pMapImage->SetMouseInputEnabled(false);
	m_pMapImage->SetVisible(true);

	m_pNoMapLabel = new vgui::Label(this, "NoMapLabel", "#asw_briefing_no_map");	
	m_pNoMapLabel->SetContentAlignment(vgui::Label::a_center);
	m_pNoMapLabel->SetVisible(false);

	m_bHaveQueuedItem = false;
	m_MapKeyValues = NULL;
	m_iNumMapMarks = 0;

	for (int i=0;i<ASW_NUM_MAP_MARKS;i++)
	{
		m_MapMarkPanels[i] = new ObjectiveMapMarkPanel(this, "ObjectiveMapMarkPanel");
	}

	m_pMapDrawing = new ObjectiveMapDrawingPanel(this, "MapDrawing");
	m_pMapDrawing->SetZPos(200);

	SetMap(engine->GetLevelName());		
}
	
ObjectiveMap::~ObjectiveMap()
{
}

void ObjectiveMap::PerformLayout()
{
	//int width = ScreenWidth();
	int height = ScreenHeight();
		
	int panel_tall = (height * MAP_SIZE) - ((FIXED_DETAILS_HEIGHT - MIN_DETAILS_HEIGHT) * ScreenHeight());

	//SetPos(width * 0.3f,0.01f * ScreenHeight());		
	SetPos(0,0.01f * ScreenHeight());	
	SetSize(height * MAP_SIZE, panel_tall);
	
	if (m_pMapImage)
	{
		int mx, my, mw, mt;
		GetDesiredMapBounds(mx, my, mw, mt);
		m_pMapImage->SetBounds(mx, my, mw, mt);
		m_pNoMapLabel->SetBounds(mx, my, mw, mt);

		m_pMapDrawing->SetBounds(mx, my, mw, mt);		
	}	

	for (int i=0;i<ASW_NUM_MAP_MARKS;i++)
	{
		m_MapMarkPanels[i]->SetBracketScale(GetWide() / 1024.0f);
	}	
}

void ObjectiveMap::OnThink()
{
	BaseClass::OnThink();

	m_pMapImage->SetVisible( false );

	if (m_bHaveQueuedItem)
	{
		if (m_pQueuedObjective != NULL)
		{			
			m_pObjective = m_pQueuedObjective;
			FindMapMarks();
			InvalidateLayout(true);
			m_pQueuedObjective = NULL;
			m_bHaveQueuedItem = false;			
		}
		else
		{
			m_pObjective = NULL;			
			m_bHaveQueuedItem = false;			
		}
	}

	InvalidateLayout(true);
	bool bSetPulsing = false;
	bool bFadeIn = false;
	bool bFadeOut = false;
	if (m_iNumMapMarks > 0)
	{
		//m_MapMarkPanels[0]->m_bDebug = true;
		if (m_MapMarkPanels[0]->GetAlpha() >= 255)
		{
			bSetPulsing = true;
		}
		if (m_MapMarkPanels[0]->m_bPulsing)
		{
			if (m_MapMarkPanels[0]->GetAlpha() <= 128)
			{
				bFadeIn = true;				
			}
			else if (m_MapMarkPanels[0]->GetAlpha() >= 255)
			{
				bFadeOut = true;
			}
		}
	}
	for (int i=0;i<m_iNumMapMarks;i++)
	{
		if (bSetPulsing)
			m_MapMarkPanels[i]->m_bPulsing = true;
		if (bFadeIn)
			vgui::GetAnimationController()->RunAnimationCommand(m_MapMarkPanels[i], "alpha", 255, 0, 0.3f, vgui::AnimationController::INTERPOLATOR_LINEAR);
		if (bFadeOut)
			vgui::GetAnimationController()->RunAnimationCommand(m_MapMarkPanels[i], "alpha", 128, 0, 0.3f, vgui::AnimationController::INTERPOLATOR_LINEAR);
	}
}

void ObjectiveMap::SetObjective(C_ASW_Objective* pObjective)
{
	if (pObjective == m_pObjective)
		return;

	// delete and recreate map markers, cos they vanish for some reason :/
	for (int i=0;i<ASW_NUM_MAP_MARKS;i++)
	{
		if (m_MapMarkPanels[i])
			delete m_MapMarkPanels[i];
	}
	for (int i=0;i<ASW_NUM_MAP_MARKS;i++)
	{
		m_MapMarkPanels[i] = new ObjectiveMapMarkPanel(this, "ObjectiveMapMarkPanel");
		m_MapMarkPanels[i]->SetBracketScale(GetWide() / 1024.0f);
	}

	m_pQueuedObjective = pObjective;
	m_bHaveQueuedItem = true;
}

void ObjectiveMap::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	SetPaintBackgroundEnabled(true);
	SetPaintBackgroundType(0);
	SetBgColor(Color(0,0,0,255));
	SetBorder(pScheme->GetBorder("ASWBriefingButtonBorder"));
	SetPaintBorderEnabled(true);

	m_pNoMapLabel->SetFgColor(Color(128,128,128,255));

	for (int i=0;i<ASW_NUM_MAP_MARKS;i++)
	{
		m_MapMarkPanels[i]->SetAlpha(0);		
	}
}


// loads in the script file for a particular map to set scale/origin
void ObjectiveMap::SetMap(const char * levelname)
{
	if (!m_pMapImage)
	{
		DevMsg(1, "Error, no image panel to load overview into\n");
		return;
	}

	// load new KeyValues
	if ( m_MapKeyValues && Q_strcmp( levelname, m_MapKeyValues->GetName() ) == 0 )
	{
		return;	// map didn't change
	}

	if ( m_MapKeyValues )
		m_MapKeyValues->deleteThis();

	m_MapKeyValues = new KeyValues( levelname );

	// strip off the .bsp
	char mapname[MAX_PATH];
	Q_snprintf(mapname, sizeof(mapname), "%s", levelname);
	if (Q_strlen(mapname) > 5)
		mapname[Q_strlen(mapname)-4] = '\0';
	// strip off everything before the slash
	int slash_pos = -1;
	int len = Q_strlen(mapname);
	for (int i=len-1; i>=0; i--)
	{
		if (mapname[i] =='/' || mapname[i]=='\\')
		{
			slash_pos = i;
			break;
		}
	}
	char justmap[64];
	int k = 0;
	for (int i = slash_pos+1;i<len && k<63;i++)
	{
		justmap[k] = mapname[i];
		k++;
	}
	justmap[k] = '\0';
	// add in the overviews folder
	char tempfile[MAX_PATH];
	Q_snprintf( tempfile, sizeof( tempfile ), "resource/swarm/overviews/%s.txt", justmap );
	
	if ( !m_MapKeyValues->LoadFromFile( filesystem, tempfile, "GAME" ) )
	{
		// try to load it directly from the maps folder
		Q_snprintf( tempfile, sizeof( tempfile ), "maps/%s.txt", justmap );
		if ( !m_MapKeyValues->LoadFromFile( filesystem, tempfile, "GAME" ) )
		{
			DevMsg( 1, "ObjectiveMap::SetMap: couldn't load overview file for map %s.\n", justmap );
			m_pNoMapLabel->SetVisible(true);
			return;
		}
	}

	// strip the vgui/ off the start
	Q_strcpy(mapname, m_MapKeyValues->GetString("briefingmaterial"));
	k = 0; slash_pos = 4;
	len = Q_strlen(mapname);
	for (int i = slash_pos+1;i<len && k<MAX_PATH;i++)
	{
		justmap[k] = mapname[i];
		k++;
	}
	justmap[k] = '\0';
	m_pMapImage->SetImage(justmap);
	int mx, my, mw, mt;
	GetDesiredMapBounds(mx, my, mw, mt);
	m_pMapImage->SetBounds(mx, my, mw, mt);
	m_pNoMapLabel->SetVisible(false);	
	
	m_MapOrigin.x	= m_MapKeyValues->GetInt("pos_x");
	m_MapOrigin.y	= m_MapKeyValues->GetInt("pos_y");
	m_fMapScale		= m_MapKeyValues->GetFloat("scale", 1.0f);
}

// m_MapMarkings

void ObjectiveMap::FindMapMarks()
{
	if (!m_pObjective)
		return;

	m_iNumMapMarks = 0;
	// get the objective's map marking string
	char buffer[256];
	Q_strcpy(buffer, m_pObjective->GetMapMarkings());

	bool bFoundMark = true;
	int pos = 0;
	while (bFoundMark && m_iNumMapMarks < ASW_NUM_MAP_MARKS)
	{
		pos += FindNextToken(&buffer[pos]);
		if (!Q_stricmp(szTokenBuffer, "BRACKETS"))
		{
			m_MapMarks[m_iNumMapMarks].type = MMT_BRACKETS;
			pos += FindNextToken(&buffer[pos]);
			m_MapMarks[m_iNumMapMarks].x = atoi(szTokenBuffer);
			pos += FindNextToken(&buffer[pos]);
			m_MapMarks[m_iNumMapMarks].y = atoi(szTokenBuffer);
			pos += FindNextToken(&buffer[pos]);
			m_MapMarks[m_iNumMapMarks].w = atoi(szTokenBuffer);
			pos += FindNextToken(&buffer[pos]);
			m_MapMarks[m_iNumMapMarks].h = atoi(szTokenBuffer);
			//Msg("added map mark %d x %d y %d w %d h %d\n", m_iNumMapMarks,
				//m_MapMarks[m_iNumMapMarks].x, m_MapMarks[m_iNumMapMarks].y, m_MapMarks[m_iNumMapMarks].w, m_MapMarks[m_iNumMapMarks].h);
			m_iNumMapMarks++;
		}
		else
			bFoundMark = false;
	}

	// hide all markers for now
	for (int i=0;i<ASW_NUM_MAP_MARKS;i++)
	{
		m_MapMarkPanels[i]->SetAlpha(0);
		m_MapMarkPanels[i]->SetVisible(false);
		m_MapMarkPanels[i]->SetPos(0,0);
		m_MapMarkPanels[i]->SetSize(GetWide(), GetTall());		
		m_MapMarkPanels[i]->m_bPulsing = false;
	}

	//Msg("Listing map marks:\n");
	// make the markers start to animate in
	float fDuration = 0.3f;
	for (int i=0;i<m_iNumMapMarks;i++)
	{
		m_MapMarkPanels[i]->SetVisible(true);
		//Msg("type=%d x=%d y=%d w=%d h=%d\n",
			//m_MapMarks[i].type,
			//m_MapMarks[i].x,
			//m_MapMarks[i].y,
			//m_MapMarks[i].w,
			//m_MapMarks[i].h); 
		if (m_MapMarkPanels[i])
		{
			int mx, my, mw, mt;
			GetDesiredMapBounds(mx, my, mw, mt);

			int markx = mx + (m_MapMarks[i].x / 1024.0f) * mw;
			int marky = my + (m_MapMarks[i].y / 1024.0f) * mt;
			int markw = (m_MapMarks[i].w / 1024.0f) * mw;
			int markh = (m_MapMarks[i].h / 1024.0f) * mt;
			vgui::GetAnimationController()->RunAnimationCommand(m_MapMarkPanels[i], "xpos", markx, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);
			vgui::GetAnimationController()->RunAnimationCommand(m_MapMarkPanels[i], "ypos", marky, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);
			vgui::GetAnimationController()->RunAnimationCommand(m_MapMarkPanels[i], "wide", markw, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);
			vgui::GetAnimationController()->RunAnimationCommand(m_MapMarkPanels[i], "tall", markh, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);
			vgui::GetAnimationController()->RunAnimationCommand(m_MapMarkPanels[i], "alpha", 255, 0, fDuration, vgui::AnimationController::INTERPOLATOR_LINEAR);
			m_MapMarkPanels[i]->m_bPulsing = false;	// don't pulse yet
		}
	}
	if (m_iNumMapMarks > 0)
	{
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.AreaBrackets" );
	}
}


// returns the next word from a string
int ObjectiveMap::FindNextToken(const char* pText)
{
	int iTextLength = strlen(pText);
	for (int i=0;i<iTextLength;i++)
	{
		if (pText[i]==' ' || pText[i]=='\0')
		{
			szTokenBuffer[i] = '\0';
			//if (pText[i] != '\0')
				//Msg("FindNextToken: Tokenbuffer = %s (ptext: %s)\n", szTokenBuffer, pText + i+1);
			return i+1;
		}
		szTokenBuffer[i] = pText[i];
	}
	szTokenBuffer[iTextLength] = '\0';
	//Msg("FindNextToken end of string. Tokenbuffer = %s\n", szTokenBuffer);
	return iTextLength+1;
}

void ObjectiveMap::Paint()
{
	BaseClass::Paint();

	CASWHudMinimap *pMinimap = GET_HUDELEMENT( CASWHudObjective )->GetMinimap();		
	if ( !pMinimap )
		return;

	if ( pMinimap->m_nMapTextureID == -1 )
		return;

	// see if we're partially alpha'd out
	vgui::Panel *pPanel = this;
	float fAlpha = 1.0f;
	while ( pPanel )
	{
		fAlpha *= ( pPanel->GetAlpha() / 255.0f );
		pPanel = pPanel->GetParent();
	}

	// draw ingame map and fog
	int mx, my, mw, mt;
	GetDesiredMapBounds( mx, my, mw, mt );

	vgui::surface()->DrawSetColor( Color( 255,255,255,255 ) );
	vgui::surface()->DrawSetTexture( pMinimap->m_nMapTextureID );

	vgui::Vertex_t points[4] = 
	{ 
		vgui::Vertex_t( Vector2D(mx, my),					Vector2D( 0.0f, 0.0f ) ), 
		vgui::Vertex_t( Vector2D(mx+mw, my),					Vector2D( 1.0f, 0.0f ) ), 
		vgui::Vertex_t( Vector2D(mx+mw, my+mt),				Vector2D( 1.0f, 1.0f ) ), 
		vgui::Vertex_t( Vector2D(mx, my+mt),				Vector2D( 0.0f, 1.0f ) ) 
	}; 
	if ( fAlpha >= 1.0f )		// don't draw when we're fading out, else whole map will show
	{
		vgui::surface()->DrawTexturedPolygon( 4, points );
	}

	/*if ( pMinimap->m_nFogOfWarTexture != -1 && asw_fog_of_war.GetBool() )
	{
		vgui::surface()->DrawSetColor( Color( 255, 255, 255, 255 ) );
		vgui::surface()->DrawSetTexture( pMinimap->m_nFogOfWarTexture );
		vgui::surface()->DrawTexturedPolygon( 4, points );
	}*/

	// draw brackets
	/*
	float fScale = m_pMapImage->GetWide() / 1024.0f;
	vgui::surface()->DrawSetColor(255,255,255,255);
	for (int i=0;i<m_iNumMapMarks;i++)
	{
		vgui::surface()->DrawOutlinedRect(m_MapMarks[i].x * fScale,
			m_MapMarks[i].y * fScale,
			(m_MapMarks[i].x + m_MapMarks[i].w) * fScale,
			(m_MapMarks[i].y + m_MapMarks[i].h) * fScale);		
	}
	*/
}

void ObjectiveMap::GetDesiredMapBounds(int &mx, int &my, int &mw, int &mt)
{
	// get the size of our panel
	int w = GetWide();
	int t = GetTall();

	// ideally we'd be square, but if we're shorter on the tall then we have to scale the map down by that much
	float fMapScale = float(t) / float(w);	
	fMapScale *= 0.95f;	// inset it slightly

	// size the map to the calculated scale, then centre it
	mw = mt = w * fMapScale;
	mx = (w * 0.5f) - (mw * 0.5f);
	my = (t * 0.5f) - (mt * 0.5f);
}

ObjectiveMapDrawingPanel::ObjectiveMapDrawingPanel(Panel *parent, const char*name) : Panel(parent, name)
{
	m_bDrawingMapLines = false;
	m_fLastMapLine = 0;
	m_iMouseX = 0;
	m_iMouseY = 0;
}

void ObjectiveMapDrawingPanel::Paint()
{
	CASWHudMinimap *pMinimap = GET_HUDELEMENT( CASWHudObjective )->GetMinimap();		
	if (!pMinimap)
		return;
	// paint a black outline over the lines
	for (int i=0;i<pMinimap->m_MapLines.Count();i++)
	{		
		float x,y;
		if (!pMinimap->m_MapLines[i].bSetBlipCentre)
		{
			Vector vecBlipPos;
			vecBlipPos.x = pMinimap->m_MapLines[i].worldpos.x;
			vecBlipPos.y = pMinimap->m_MapLines[i].worldpos.y;
			vecBlipPos.z = 0;
			//Msg("drawing line with blippos %f, %f\n", vecBlipPos.x, vecBlipPos.y);
			pMinimap->m_MapLines[i].blipcentre = pMinimap->WorldPosToPanel( vecBlipPos );
			//Msg("  which is blipcentre=%f, %f\n", pMinimap->m_MapLines[i].blipcentre.x, pMinimap->m_MapLines[i].blipcentre.y);
			pMinimap->m_MapLines[i].bSetBlipCentre = true;
		}
		Vector2D vecBlipCentre = pMinimap->m_MapLines[i].blipcentre;
		TextureToLinePanel(pMinimap, vecBlipCentre, x, y);
		if (pMinimap->m_MapLines[i].bLink)
		{
			bool bFound = false;
			if (i>1)
			{
				for (int k=i-1; k>0; k--)	// find the previous line from this player, if any
				{
					if (pMinimap->m_MapLines[i].player_index == pMinimap->m_MapLines[k].player_index)
					{
						pMinimap->m_MapLines[i].linkpos = pMinimap->m_MapLines[k].worldpos;
						bFound = true;
						break;
					}
				}				
			}
			if (bFound)
			{				
				float x2,y2;
				if (!pMinimap->m_MapLines[i].bSetLinkBlipCentre)
				{
					Vector vecBlipPos2;
					vecBlipPos2.x = pMinimap->m_MapLines[i].linkpos.x;
					vecBlipPos2.y = pMinimap->m_MapLines[i].linkpos.y;
					vecBlipPos2.z = 0;
					pMinimap->m_MapLines[i].linkblipcentre = pMinimap->WorldPosToPanel(vecBlipPos2);
					pMinimap->m_MapLines[i].bSetLinkBlipCentre = true;
				}
				Vector2D vecBlipCentre2 = pMinimap->m_MapLines[i].linkblipcentre;
				TextureToLinePanel(pMinimap, vecBlipCentre2, x2, y2);
				float t = gpGlobals->curtime - pMinimap->m_MapLines[i].created_time;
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
				//Msg("drawing line from %f,%f to %f,%f\n", x, y, x2, y2);

				vgui::surface()->DrawSetTexture(pMinimap->m_nWhiteTexture);
				vgui::Vertex_t start, end;

				// draw black outline around the line to give it some softness	
				vgui::surface()->DrawSetColor(Color(0,0,0, alpha));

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
	for (int i=0;i<pMinimap->m_MapLines.Count();i++)
	{		
		//pMinimap->PaintWorldBlip(vecBlipPos, 0.5f, Color(0,255,0,255));
		float x,y;
		if (!pMinimap->m_MapLines[i].bSetBlipCentre)
		{
			Vector vecBlipPos;
			vecBlipPos.x = pMinimap->m_MapLines[i].worldpos.x;
			vecBlipPos.y = pMinimap->m_MapLines[i].worldpos.y;
			vecBlipPos.z = 0;
			pMinimap->m_MapLines[i].blipcentre = pMinimap->WorldPosToPanel(vecBlipPos);
			pMinimap->m_MapLines[i].bSetBlipCentre = true;
		}
		Vector2D vecBlipCentre = pMinimap->m_MapLines[i].blipcentre;
		TextureToLinePanel(pMinimap, vecBlipCentre, x, y);
		if (pMinimap->m_MapLines[i].bLink)
		{
			bool bFound = false;
			if (i>1)
			{
				for (int k=i-1; k>0; k--)	// find the previous line from this player, if any
				{
					if (pMinimap->m_MapLines[i].player_index == pMinimap->m_MapLines[k].player_index)
					{
						pMinimap->m_MapLines[i].linkpos = pMinimap->m_MapLines[k].worldpos;
						bFound = true;
						break;
					}
				}				
			}
			if (bFound)
			{
				
				float x2,y2;
				if (!pMinimap->m_MapLines[i].bSetLinkBlipCentre)
				{
					Vector vecBlipPos2;
					vecBlipPos2.x = pMinimap->m_MapLines[i].linkpos.x;
					vecBlipPos2.y = pMinimap->m_MapLines[i].linkpos.y;
					vecBlipPos2.z = 0;
					pMinimap->m_MapLines[i].linkblipcentre = pMinimap->WorldPosToPanel(vecBlipPos2);
					pMinimap->m_MapLines[i].bSetLinkBlipCentre = true;
				}
				Vector2D vecBlipCentre2 = pMinimap->m_MapLines[i].linkblipcentre;
				TextureToLinePanel(pMinimap, vecBlipCentre2, x2, y2);
				float t = gpGlobals->curtime - pMinimap->m_MapLines[i].created_time;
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

				vgui::surface()->DrawSetTexture(pMinimap->m_nWhiteTexture);
				vgui::Vertex_t start, end;		

				// draw main line
				vgui::surface()->DrawSetColor(Color(DRAWING_LINE_R, DRAWING_LINE_G, DRAWING_LINE_B, 0.5f * alpha));

				//vgui::surface()->DrawTexturedRect(x, y, x2, y2);
				//surface()->DrawLine(x,y,x2,y2);
				start.Init(Vector2D(x,y), Vector2D(0,0));
				end.Init(Vector2D(x2,y2), Vector2D(1,1));
				SoftLine::DrawPolygonLine(start, end);
				
				// draw translucent ones around it to give it some softness	
				vgui::surface()->DrawSetColor(Color(DRAWING_LINE_R, DRAWING_LINE_G, DRAWING_LINE_B, 0.5f * alpha));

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
}

// input blip_centre is from 0 to 1023, convert it to width/height of this panel
void ObjectiveMapDrawingPanel::TextureToLinePanel(CASWHudMinimap* pMap, const Vector2D &blip_centre, float &x, float &y)
{		
	x = (blip_centre.x / 1024.0f) * float(GetWide());
	y = (blip_centre.y / 1024.0f) * float(GetTall());

	//int sx, sy;
	//sx = sy = 0;
	//LocalToScreen(sx, sy);
	//x += sx;
	//y += sy;
}

// drawing a map line at point x and y on the panel
void ObjectiveMapDrawingPanel::SendMapLine(int x, int y, bool bInitial)
{
	CASWHudMinimap *pMinimap = GET_HUDELEMENT( CASWHudObjective )->GetMinimap();		
	if (!pMinimap)
		return;

	C_ASW_Player *local = C_ASW_Player::GetLocalASWPlayer();
	if ( local )
	{
		int wide, tall;
		GetSize(wide,tall);
		
		Vector vecMapCentre = pMinimap->m_vMapOrigin;
								
		// pixel difference between where we clicked and the centre of the panel
		/*
		int diff_x = x - (GetWide() * 0.5f);
		int diff_y = (GetTall() * 0.5f - y);

		// find the world position we clicked on
		Vector vecMapLinePos;
		vecMapLinePos.x = vecMapCentre.x + (diff_x * pMinimap->m_fMapScale);
		vecMapLinePos.y = vecMapCentre.y + (diff_y * pMinimap->m_fMapScale);		
		vecMapLinePos.z = local->GetAbsOrigin().z;
		*/

		Vector2D offset;

		// convert from panel to texture
		offset.x = (x * 1024.0f) / float(GetWide());
		offset.y = (y * 1024.0f) / float(GetTall());

		// convert from texture to world
		offset.x += 128;
		offset.y *= -pMinimap->m_fMapScale;
		offset.x *= pMinimap->m_fMapScale;

		Vector vecMapLinePos;
		vecMapLinePos.x = offset.x + pMinimap->m_vMapOrigin.x;
		vecMapLinePos.y = offset.y + pMinimap->m_vMapOrigin.y;
		vecMapLinePos.z = local->GetAbsOrigin().z;

		//Msg("mapcentre.x=%f scale=%f\n", vecMapCentre.x, pMinimap->m_fMapScale);

		// notify the server of this!
		char buffer[64];
		int linetype = bInitial ? 0 : 1;
		Q_snprintf(buffer, sizeof(buffer), "cl_mapline %d %d %d", linetype, (int) vecMapLinePos.x, (int) vecMapLinePos.y);
		engine->ClientCmd(buffer);
		//Msg("%s\n", buffer);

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
			if (gpGlobals->curtime > pMinimap->m_fLastMinimapDrawSound + 5.0f)
			{
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1, "ASWScanner.Drawing" );
				pMinimap->m_fLastMinimapDrawSound = gpGlobals->curtime;
			}
		}
		pMinimap->m_MapLines.AddToTail(line);
	}
}

void ObjectiveMapDrawingPanel::OnMousePressed(vgui::MouseCode code)
{	
	if ( code != MOUSE_LEFT )
		return;

	SendMapLine(m_iMouseX,m_iMouseY,true);
	m_bDrawingMapLines = true;
}

void ObjectiveMapDrawingPanel::OnMouseReleased(vgui::MouseCode code)
{
	if ( code != MOUSE_LEFT )
		return;

	m_bDrawingMapLines = false;
}

void ObjectiveMapDrawingPanel::OnCursorExited()
{
	//Msg("ObjectiveMapDrawingPanel::OnCursorExited\n");
	m_bDrawingMapLines = false;
}

void ObjectiveMapDrawingPanel::OnThink()
{

}

void ObjectiveMapDrawingPanel::OnCursorMoved( int x, int y )
{
	//Msg("ObjectiveMapDrawingPanel::OnCursorMoved %d,%d\n", x, y);
	m_iMouseX = x;
	m_iMouseY = y;
	C_ASW_Player *local = C_ASW_Player::GetLocalASWPlayer();
	if ( local )
	{
		if (m_bDrawingMapLines && gpGlobals->curtime >= m_fLastMapLine + MAP_LINE_INTERVAL)
		{
			SendMapLine(x,y,false);
		}
	}
}