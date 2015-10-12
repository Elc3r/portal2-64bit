#ifndef _INCLUDED_OBJECTIVE_MAP_H
#define _INCLUDED_OBJECTIVE_MAP_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui/IImage.h>
#include "igameevents.h"

class C_ASW_Objective;
class ObjectiveDetailsPanel;
class ObjectiveMapMarkPanel;
class ObjectiveMapDrawingPanel;
class CASWHudMinimap;
class KeyValues;

// responsible for managing all the ObjectiveTitlePanels

enum MapMarkType
{
	MMT_BRACKETS,
	MMT_CROSS
};

struct ObjectiveMapMark
{
	MapMarkType type;
	int x, y, w, h;
};

#define ASW_NUM_MAP_MARKS 6

// this panel shows the map on the mission tab of the briefing

class ObjectiveMap : public vgui::Panel//, public IGameEventListener2
{
	DECLARE_CLASS_SIMPLE( ObjectiveMap, vgui::Panel );
public:
	ObjectiveMap(Panel *parent, const char *name);
	virtual ~ObjectiveMap();

	virtual void PerformLayout();
	virtual void OnThink();
	virtual void Paint();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	void UpdateMap();
	void SetObjective(C_ASW_Objective* pObjective);
	void SetDetailsPanel(ObjectiveDetailsPanel* pPanel) { m_pDetailsPanel = pPanel; }

	vgui::ImagePanel* m_pMapImage;
	C_ASW_Objective* m_pObjective;
	C_ASW_Objective* m_pQueuedObjective;
	ObjectiveDetailsPanel* m_pDetailsPanel;
	vgui::Label* m_pNoMapLabel;

	bool m_bHaveQueuedItem;	
	Vector	m_MapOrigin;	// read from KeyValues files
	float	m_fMapScale;	// origin and scale used when screenshot was made
		
	void SetMap(const char * levelname);
	KeyValues * m_MapKeyValues; // keyvalues describing overview parameters
	char szTokenBuffer[255];

	void GetDesiredMapBounds(int &mx, int &my, int &mw, int &mt);

	ObjectiveMapDrawingPanel* m_pMapDrawing;

	// support up to 6 markings
	int FindNextToken(const char* pText);
	void FindMapMarks();
	ObjectiveMapMark m_MapMarks[ASW_NUM_MAP_MARKS];
	ObjectiveMapMarkPanel* m_MapMarkPanels[ASW_NUM_MAP_MARKS];
	int m_iNumMapMarks;

	vgui::Panel *m_pThreatMapPanel;
};

// this panel handles drawing on the map during the briefing

class ObjectiveMapDrawingPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( ObjectiveMapDrawingPanel, vgui::Panel );
public:
	ObjectiveMapDrawingPanel(Panel *parent, const char *name);
	void TextureToLinePanel(CASWHudMinimap* pMap, const Vector2D &blip_centre, float &x, float &y);
	void SendMapLine(int x, int y, bool bInitial);
	virtual void OnMouseReleased(vgui::MouseCode code);
	virtual void OnMousePressed(vgui::MouseCode code);
	virtual void OnCursorExited();
	virtual void OnCursorMoved(int x, int y);
	virtual void Paint();
	virtual void OnThink();
	bool m_bDrawingMapLines;
	float m_fLastMapLine;
	int m_iMouseX, m_iMouseY;

	CPanelAnimationVarAliasType( int, m_nTopLeftBracketTexture, "TopLeftBracketTexture", "vgui/swarm/Briefing/TopLeftBracket", "textureid" );
};



#endif // _INCLUDED_OBJECTIVE_MAP_H

