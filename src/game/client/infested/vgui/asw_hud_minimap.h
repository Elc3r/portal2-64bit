#ifndef _INCLUDED_ASW_HUD_MINIMAP_H
#define _INCLUDED_ASW_HUD_MINIMAP_H
#ifdef _WIN32
#pragma once
#endif

#include "asw_hudelement.h"
#include <vgui_controls/Panel.h>
#include <vgui_controls/tgaimagepanel.h>
#include "hud_numericdisplay.h"
#include "asw_gamerules.h"
#include "asw_vgui_ingame_panel.h"

namespace vgui
{
	class IScheme;
	class ImagePanel;
	class Label;
};

class CASWHudMinimapLinePanel;
class CASWHudMinimapFramePanel;
class ScanLinePanel;
class CASWHudMinimap;
class ThreatMapPanel;
class C_ASW_Objective;

#define MAP_LINE_INTERVAL 0.04f
#define MAP_LINE_SOLID_TIME 5.0f
#define MAP_LINE_FADE_TIME 3.0f

#define DRAWING_LINE_R 255
#define DRAWING_LINE_G 255
#define DRAWING_LINE_B 0

// a point for the lines drawn by players on the minimap
class MapLine
{
public:
	MapLine();

	Vector2D worldpos;		// blip in world space
	Vector2D blipcentre;	// blip in map texture space
	int player_index;
	Vector2D linkpos;			// link blip in world space
	Vector2D linkblipcentre;	// link blip in map texture space
	bool bLink;
	bool bSetBlipCentre;	// have we calculated the blip in map texture space yet?
	bool bSetLinkBlipCentre;	// have we calculated the link blip in map texture space yet?
	float created_time;
};


class CASWHudMinimap_Border : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASWHudMinimap_Border, vgui::Panel );

public:
	CASWHudMinimap_Border( vgui::Panel *pParent, const char *pElementName, CASWHudMinimap* pMinimap );	
	virtual void PaintBackground();
	CPanelAnimationVarAliasType( int, m_nBlackBarTexture, "BlackBarTexture", "vgui/swarm/HUD/ASWHUDBlackBar", "textureid" );
	
	CASWHudMinimap* m_pMinimap;
};


struct MiniMapTile_t
{
	char m_szFullMapName[ MAX_PATH ];
	//int m_nTextureID;

	CTGAImagePanel *m_TileTGAImage;
	Vector m_vRoomMins;
	Vector m_vRoomMaxs;
	Vector2D m_vNormalizedPos;
	Vector2D m_vNormalizedSize;

	bool m_bObjective : 1;
	bool m_bPlayerInTile : 1;
	bool m_bUncovered : 1;
	bool m_bVisited : 1;
	bool m_bResupply : 1;

	CUtlVector< int > m_AdjacentTiles;
};


//-----------------------------------------------------------------------------
// Purpose: Shows the minimap in the corner of the screen
//-----------------------------------------------------------------------------
extern ConVar asw_draw_hud;
extern ConVar asw_tutorial;
class CASWHudMinimap : public vgui::Panel, public CASW_VGUI_Ingame_Panel, public CGameEventListener
{
	DECLARE_CLASS_SIMPLE( CASWHudMinimap, vgui::Panel );

public:
	CASWHudMinimap( vgui::Panel *pParent, const char *pElementName );
	virtual ~CASWHudMinimap();
	virtual void Init( void );
	virtual void VidInit( void );
	virtual void Reset( void );
	virtual void OnThink();

	virtual void Paint();
	virtual bool ShouldDraw( void ) { return asw_draw_hud.GetBool() && !(ASWGameRules() && ASWGameRules()->IsTutorialMap()); }
	virtual void CheckBlipSpeech(int iMarine);
	virtual void FireGameEvent(IGameEvent * event);

	void SetMap(const char * levelname);
	void ClearTiles( void );
	void InitTiles( void );

	Vector2D WorldPosToNormalized( const Vector &vWorldPos );
	Vector2D WorldScaleToNormalized( const Vector &vWorldScale );
	Vector2D NormalizedPosToPanel( const Vector2D &vNormalizedPos );
	Vector2D NormalizedScaleToPanel( const Vector2D &vNormalizedPos );
	Vector2D PanelPosToRotated2D( const Vector2D &vPanelPos );
	Vector PanelPosToRotated( const Vector2D &vPanelPos );

	Vector2D WorldPosToPanel( const Vector &vWorldPos );
	Vector2D WorldScaleToPanel( const Vector &vWorldScale );
	float WorldScaleToPanel( float flScale );

	Vector2D PanelPosToWorld( const Vector2D &vPanelPos );

	void DrawRotatedTexturedPolygon( int nTexture, const Vector2D &vPos, const QAngle &angFacing, int nSizeX, int nSizeY, Color color, float flClampBuffer = -1.0f );

	void DrawRotatedRect( Color color, bool bFilled, const Vector2D &vPos1, const Vector2D &vPos2 );

	void PaintTiles( void );

	void GetScaledOffset(int &ox, int &oy);	// returns the top left corner of our map panel (moves to the lower right as the map scales down)
	bool UseDrawCrosshair(float x, float y);
	
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual bool MouseClick(int x, int y, bool bRightClick, bool bDown);	
	bool IsWithinMapBounds(int x, int y);
	void ClipToMapBounds(int &x, int &y);
	void SendMapLine(int x, int y, bool bInitial);

	void SetFullView( bool bFullView );
	bool GetFullView( void ) { return m_bFullView; }
	float GetMapRange( void );
	
	virtual void PerformLayout();
	CASWHudMinimap_Border *m_pBackdrop;

	Vector m_vMapOrigin;	// read from KeyValues files
	float m_flFullRange;	// get from tiles
	float m_fMapScale;	// origin and scale used when screenshot was made
	int m_nMapTextureID;
	int m_iMapTextureWidth;
	int m_iMapTextureHeight;
	int m_nWhiteTexture;
	Vector2D m_MapCentre;			// point on the map texture where the minimap is centred
	Vector2D m_PanelWorldCentre;
	QAngle m_angGlobalView;

	float m_fLastBlipSpeechTime;
	bool m_bDrawingMapLines;
	float m_fLastMapLine;
	bool m_bHasOverview;
	bool m_bFullRoomObjectives;

	bool m_bFullView;

	KeyValues *m_MapKeyValues; // keyvalues describing overview parameters
	CASWHudMinimapLinePanel *m_pLinePanel;
	ScanLinePanel *m_pScanLinePanel;
	vgui::ImagePanel *m_pScannerOverlayPanel;
	vgui::ImagePanel *m_pInterlacePanel;
	vgui::ImagePanel *m_pNoisePanel;
	ThreatMapPanel *m_pThreatMapPanel;
	vgui::Label *m_pFullViewKey;

	CUtlVector<MiniMapTile_t> m_TileTGAImages;

	C_ASW_Objective *m_pActiveObjective;
	int m_iNumObjectives;
	Vector m_vObjectives[ ASW_MAX_OBJECTIVES ];
	float m_flObjectiveRadius[ ASW_MAX_OBJECTIVES ];

	char m_szMissionTitle[64];

	CUtlVector<MapLine> m_MapLines;	
	float m_fLastMinimapDrawSound;

	// store the servername here (used by PlayerListPanel)
	char m_szServerName[128];

	float m_flCurrentZoom;
	float m_flDesiredZoom;

private:

	void UncoverAdjacentTiles( MiniMapTile_t * pMiniMapTile, int nDepth = 1, int nCurrentDepth = 0 );
};


#endif // _INCLUDED_ASW_HUD_MINIMAP_H
