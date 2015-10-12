//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef ASW_VIEW_SCENE_H
#define ASW_VIEW_SCENE_H
#ifdef _WIN32
#pragma once
#endif

#include "viewrender.h"
#include "asw_overview_generator.h"

//-----------------------------------------------------------------------------
// Purpose: Implements the interview to view rendering for the client .dll
//-----------------------------------------------------------------------------
class CASWViewRender : public CViewRender
{
	typedef CViewRender BaseClass;
public:
	CASWViewRender();

	virtual void LevelInit();
	virtual void Render2DEffectsPreHUD( const CViewSetup &view );

	void ApplyAmbientOcclusion( float fNoiseOffset, CViewSetup view, float fGamma );

private:
	void DoMotionBlur( const CViewSetup &view );
	void UpdateFogOfWar();

	Vector2D m_LastMarinePos;
	CASW_Overview_Generator m_OverviewGenerator;
};

#endif //ASW_VIEW_SCENE_H