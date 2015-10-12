#ifndef DOTA_MODEL_PANEL_H
#define DOTA_MODEL_PANEL_H

#ifdef _WIN32
#pragma once
#endif

#include "basemodel_panel.h"

//-----------------------------------------------------------------------------
// Base class for all DOTA model panels
//-----------------------------------------------------------------------------
class CDOTA_Model_Panel : public CBaseModelPanel
{
	DECLARE_CLASS_SIMPLE( CDOTA_Model_Panel, CBaseModelPanel );
public:
	CDOTA_Model_Panel( vgui::Panel *parent, const char *name );
	virtual ~CDOTA_Model_Panel();

	virtual void ApplySettings( KeyValues *inResourceData );

	void SetModel( const char *pModel, float distance = 32.0f );
};


#endif // DOTA_MODEL_PANEL_H
