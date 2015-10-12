//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#ifndef DOTA_HUD_UNIT_STATUS_H
#define DOTA_HUD_UNIT_STATUS_H
#pragma once


#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "ienginevgui.h"
#include "hudelement.h"
#include <vgui/ILocalize.h>
#include <vgui/ISurface.h>
#include <vgui/IVGUI.h>
#include <vgui_controls/EditablePanel.h>
#include "dota_model_panel.h"
#include "dota_filled_image.h"

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudDOTAUnitStatus : public CHudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAUnitStatus, vgui::EditablePanel );

public:
	CHudDOTAUnitStatus( const char *pElementName );

	virtual bool ShouldDraw( void );
	//	virtual void FireGameEvent( IGameEvent * event );
	virtual void Paint( void );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void FireGameEvent( IGameEvent * event );
	//virtual void OnTick( void );

	void UpdatePortrait( void );

	virtual const char *GetControlFileName( void ) { return "resource/UI/HUD_UnitStatus.res"; }

	virtual CBaseEntity *GetUnit( void );

protected:
	
	void CreateBonusOrPenaltyString( int nValue, wchar_t *pszText, size_t nLength );

	CDOTA_Model_Panel *m_pUnitPortrait;

	CDOTAFilledImage *m_pHealthBar;
	CDOTAFilledImage *m_pHealthBarGlow;
	CDOTAFilledImage *m_pHealthBarGlowCapLeft;
	CDOTAFilledImage *m_pHealthBarGlowCapRight;
	CDOTAFilledImage *m_pManaBar;
	CDOTAFilledImage *m_pManaBarGlow;
	CDOTAFilledImage *m_pManaBarGlowCapLeft;
	CDOTAFilledImage *m_pManaBarGlowCapRight;
	CDOTAFilledImage *m_pXPBar;
	CDOTAFilledImage *m_pXPBarGlow;
	CDOTAFilledImage *m_pXPBarGlowCap;

	vgui::Label *m_pHealthRegenLabel;
	vgui::Label *m_pManaRegenLabel;

	Color m_HealthRegenColor;
	Color m_ManaRegenColor;

	int m_HealthBarWidth;
	int m_ManaBarWidth;

	vgui::ImagePanel *m_pBackground;
};

#endif