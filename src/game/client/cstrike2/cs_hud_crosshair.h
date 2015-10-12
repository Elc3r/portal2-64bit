//========= Copyright © 1996-2001, Valve LLC, All rights reserved. ============
//
// Purpose: CS2 crosshair
//
// $NoKeywords: $
//=============================================================================

#ifndef CS_HUD_CROSSHAIR_H
#define CS_HUD_CROSSHAIR_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_BasePanel.h"
#include <vgui/Cursor.h>

class IMaterial;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CMouseCrosshair : public CBasePanel
{
	typedef CBasePanel BaseClass;
public:
	CMouseCrosshair( void );
	~CMouseCrosshair();

	static CMouseCrosshair *GetMouseCrosshair( void );

	void			OverrideMouseInput( float *x, float *y );
	void			GetCrosshairPosition( int *x, int *y );
	void			SetCrosshairPosition( int x, int y ) { m_iXPos = x; m_iYPos = y; }

	// vgui::Panel overrides.
	virtual void	Paint( void );

protected:
	int				m_iCrosshairId;		// Crosshair
	int				m_iReticleId;		// Reticle exposing accuracy

	int				m_iXPos;
	int				m_iYPos;

	CHudTexture		*m_icon_reticle;
};

#endif // CS_HUD_CROSSHAIR_H
