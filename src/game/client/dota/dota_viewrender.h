//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#ifndef DOTA_VIEWRENDER_H
#define DOTA_VIEWRENDER_H
#ifdef _WIN32
#pragma once
#endif


#include "iviewrender.h"
#include "viewrender.h"


//-----------------------------------------------------------------------------
// Purpose: Implements the interview to view rendering for the client .dll
//-----------------------------------------------------------------------------
class CDOTAViewRender : public CViewRender
{
public:
	typedef CViewRender BaseClass;

	CDOTAViewRender();
	~CDOTAViewRender();

	virtual void	Init( void );
	virtual void	Shutdown( void );
	virtual void	RenderPreScene( const CViewSetup &view );
	virtual void	Render2DEffectsPostHUD( const CViewSetup &view );
	virtual void	LevelInit();
	virtual void	PreViewDrawScene( const CViewSetup &view );

	void UpdateFogOfWar( void );

private:
	CMaterialReference	m_FoWSingleColor;
};


#endif //DOTA_VIEWRENDER_H