//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#ifndef HUD_INFORING_H
#define HUD_INFORING_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Panel.h>
#include <vgui_controls/Label.h>
#include <vgui/IScheme.h>
//#include "hl2_vehicle_inforing.h"
#include "C_VGUIScreen.h"

/*
class CInfoRingContact
{
public:
	Vector	m_vecOrigin;
	int		m_iType;
	float	m_flTimeToRemove;
};
*/
class CHudInfoRing : public CVGuiScreenPanel
{
public:
	DECLARE_CLASS_SIMPLE( CHudInfoRing, CVGuiScreenPanel );

	
	CHudInfoRing( vgui::Panel *parent, const char *panelName );
	~CHudInfoRing();

	//virtual void Paint();
	virtual void OnTick();
	virtual bool Init( KeyValues* pKeyValues, VGuiScreenInitData_t* pInitData );
	virtual void SetVisible(bool state);
	virtual void OnThink();

	virtual void PerformLayout();
	//virtual bool ShouldDraw( void ) { return asw_draw_hud.GetBool() && CASW_HudElement::ShouldDraw(); }
//	virtual void ApplySchemeSettings(IScheme *pScheme);

	void SetMarine( C_BaseEntity *pMarine )	{ m_pMarine = pMarine; }

	/*
	void MsgFunc_UpdateInfoRing(bf_read &msg );
	void SetVehicle( C_BaseEntity *pVehicle )	{ m_pVehicle = pVehicle; }

	void AddInfoRingContact( const Vector &vecOrigin, int iType, float flTimeToLive );
	int FindInfoRingContact( const Vector &vecOrigin );
	void MaintainInfoRingContacts();
	*/


	//void ClearAllInfoRingContacts()	{ m_iNumInfoRingContacts = 0; }

public:
	bool			m_bUseFastUpdate;
	int				m_ghostAlpha;			// How intense the alpha channel is for CRT ghosts
	float			m_flTimeStopGhosting;	
	float			m_flTimeStartGhosting;

private:

	vgui::ImagePanel *m_pTestImagePanel;

	//bool WorldToInfoRing( const Vector location, const Vector origin, const QAngle angles, float &x, float &y, float &z_delta, float &scale );

	//void DrawPositionOnInfoRing( Vector vecPos, C_BasePlayer *pLocalPlayer, int type, int flags, int r, int g, int b, int a );
	//void DrawIconOnInfoRing( Vector vecPos, C_BasePlayer *pLocalPlayer, int type, int flags, int r, int g, int b, int a );

	//void FillRect( int x, int y, int w, int h );
	//void DrawInfoRingDot( int x, int y, float z_diff, int iBaseDotSize, int flags, int r, int g, int b, int a );

	//CInfoRingContact	m_inforingContacts[INFORING_MAX_CONTACTS];
	//int				m_iNumInfoRingContacts;
	C_BaseEntity	*m_pMarine;
	/*
	int				m_iImageID;
	int				m_textureID_IconLambda;
	int				m_textureID_IconBuster;
	int				m_textureID_IconStrider;
	int				m_textureID_IconDog;
	int				m_textureID_IconBase;
	*/
};

extern CHudInfoRing *GetHudInfoRing();
#endif // HUD_INFORING_H
