//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef DOTA_MINIMAP_H
#define DOTA_MINIMAP_H

#include <mapoverview.h>
#include "dota_shareddefs.h"
#include <vgui/MouseCode.h>

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include "vgui/isurface.h"


class CMiniMapPositions
{
public:

	bool operator==( const CMiniMapPositions &other ) const
	{
		return (m_iIndex == other.m_iIndex) ? true : false;
	}

	int m_iIndex;
	bool m_bIsHero;
	int m_iTeam;
	Vector m_vPosition;
};

#define MAP_LINE_INTERVAL 0.04f
#define MAP_LINE_SOLID_TIME 5.0f
#define MAP_LINE_FADE_TIME 3.0f

#define DRAWING_LINE_R 255
#define DRAWING_LINE_G 255
#define DRAWING_LINE_B 0

class DOTAMapLine
{
public:
	DOTAMapLine();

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

class SoftLine : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( SoftLine, vgui::Panel );
public:
	SoftLine(vgui::Panel *parent, const char *panelName, Color col);
	virtual void Paint();
	void DrawSoftLine(float x, float y, float x2, float y2, Color c);
	void SetCornerType(int i) { m_iCornerType = i; }

	Color m_Color;
	int m_iCornerType;

	static int s_nWhiteTexture;

	// draws a line between two points using polygon rather than line drawing functions (since line doesn't work sometimes)
	static void DrawPolygonLine(float x, float y, float x2, float y2, float width=1.0f);
	static void DrawPolygonLine(vgui::Vertex_t start, vgui::Vertex_t end, float width=1.0f);
};

class CDOTAMapOverview : public CMapOverview
{
	DECLARE_CLASS_SIMPLE( CDOTAMapOverview, CMapOverview );

	CDOTAMapOverview( const char *pElementName );

	void	UpdateEntityPosition( int iEntIndex, Vector vOrigin, bool bAlive, bool bHero, int iTeam );

	virtual void VidInit( void );

	virtual void OnMousePressed( vgui::MouseCode code);
	virtual void OnMouseReleased( vgui::MouseCode code);
	virtual void OnCursorExited( void );

	void	Calculate3DMinimapPosition( float &flX, float &flY, int iMouseX = -1, int iMouseY = -1);
	bool	MoveCameraViaMouse( void );

	void	DrawPings( void );
	void	DrawFoW( );

	void	ApplySchemeSettings(vgui::IScheme *scheme);
	void	UpdateSizeAndPosition( void );
	virtual void UpdateObjects();

	void	OnThink( void );
	void	SendMapLine( int x, int y, int iPlayerIndex, bool bLocalPlayer, bool bInitial );
	void	DrawMapLines( void );
	bool IsCursorInPanel(Vector2D &pos);


	CUtlVector<DOTAMapLine> m_MapLines;	

protected:	
	virtual void SetMode(int mode);
	virtual void InitTeamColorsAndIcons();
	virtual void FireGameEvent( IGameEvent *event );
	virtual void DrawCamera();
	
	virtual void Update();

	virtual void Paint( void );

	// rules that define if you can see a player on the overview or not
	virtual bool CanPlayerBeSeen(MapPlayer_t *player);

	void DrawVoiceIconForPlayer( int playerIndex );

protected:

private:
	int m_iLastMode;

	vgui::MouseCode m_MouseButtonDown;

	CUtlVector < CMiniMapPositions > m_positions;

	CPanelAnimationVarAliasType( int, m_nMouseCursorGood, "cursor_good", "vgui/cursor/cursor_good", "textureid" );
	CPanelAnimationVarAliasType( int, m_nMouseCursorGood_Attack, "cursor_good_attack", "vgui/cursor/cursor_good_attack", "textureid" );

	CPanelAnimationVarAliasType( int, m_nMouseCursorBad, "cursor_bad", "vgui/cursor/cursor_bad", "textureid" );
	CPanelAnimationVarAliasType( int, m_nMouseCursorBad_Attack, "cursor_bad_attack", "vgui/cursor/cursor_bad_attack", "textureid" );
	CPanelAnimationVarAliasType( int, m_nMouseCursorSpellCast, "cursor_spellcast", "vgui/cursor/cursor_spellcast", "textureid" );


	bool m_bDrawingMapLines;
	float m_fLastMapLine;
	int m_nWhiteTexture;
};

extern CDOTAMapOverview *GetDOTAOverview( void );

#endif // DODOVERVIEW_H
