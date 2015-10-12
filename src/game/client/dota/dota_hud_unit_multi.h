//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#ifndef DOTA_HUD_UNIT_MULTI_H
#define DOTA_HUD_UNIT_MULTI_H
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
#include "dota_button.h"

class CHudDOTAUnitMultiElem;
class CDOTASelectedButton;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudDOTAUnitMulti : public CHudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAUnitMulti, vgui::EditablePanel );

public:
	CHudDOTAUnitMulti( const char *pElementName );

	virtual bool ShouldDraw( void );
	virtual void Paint( void );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void FireGameEvent( IGameEvent * event );
	virtual void OnTick( void );

	void UpdatePortraits( void );

	virtual const char *GetControlFileName( void ) { return "resource/UI/HUD_UnitMulti.res"; }

private:

	CUtlVector< CHudDOTAUnitMultiElem * > m_Minions;
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CHudDOTAUnitMultiElem : public CHudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAUnitMultiElem, vgui::EditablePanel );

public:
	CHudDOTAUnitMultiElem( const char *pElementName, vgui::Panel *pPanel );

	virtual bool ShouldDraw( void );
	virtual void Paint( void );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	virtual const char *GetControlFileName( void ) { return "resource/UI/HUD_UnitMultiElem.res"; }

	void UpdatePortrait( int iUnitIndex );

	virtual CBaseEntity *GetUnit( int iUnitIndex );

protected:

	CDOTASelectedButton *m_pUnitPortrait;
	CDOTAFilledImage *m_pHealthBar;

};

#endif // DOTA_HUD_UNIT_MULTI_H