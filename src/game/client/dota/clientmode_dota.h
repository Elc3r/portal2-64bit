//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $Workfile:     $
// $Date:         $
// $NoKeywords: $
//=============================================================================//
#if !defined( CLIENTMODE_DOTANORMAL_H )
#define CLIENTMODE_DOTANORMAL_H
#ifdef _WIN32
#pragma once
#endif

#include "clientmode_shared.h"
#include <vgui_controls/EditablePanel.h>
#include <vgui/Cursor.h>

class CHudViewport;

namespace vgui
{
	typedef unsigned long HScheme;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class ClientModeDOTANormal : public ClientModeShared
{
public:
	DECLARE_CLASS( ClientModeDOTANormal, ClientModeShared );

	ClientModeDOTANormal();
	~ClientModeDOTANormal();

	virtual void	Init();
	virtual void	Shutdown();
	virtual bool	ShouldDrawCrosshair( void );

	virtual void    InitViewport();

	virtual int		HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding );

	virtual void StartMessageMode( int iMessageModeType );

	virtual float	GetColorCorrectionScale( void ) const { return 1.0f; }

	virtual void	OverrideView( CViewSetup *pSetup );
	virtual void	DoPostScreenSpaceEffects( const CViewSetup *pSetup );

	float			DOTA_GetCameraDist( float flDesiredDist );

private:

};

extern IClientMode *GetClientModeNormal();
extern vgui::HScheme g_hVGuiCombineScheme;

void PlayUISound( const char *pSoundName );

#endif // CLIENTMODE_DOTANORMAL_H
