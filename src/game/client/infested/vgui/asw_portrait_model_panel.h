#ifndef ASW_PORTRAIT_MODEL_PANEL_H
#define ASW_PORTRAIT_MODEL_PANEL_H

#ifdef _WIN32
#pragma once
#endif

#include "asw_model_panel.h"

class CASW_Marine_Profile;

//-----------------------------------------------------------------------------
// Model panel for drawing marine portraits
//-----------------------------------------------------------------------------
class CASW_Portrait_Model_Panel : public CASW_Model_Panel
{
	DECLARE_CLASS_SIMPLE( CASW_Portrait_Model_Panel, CASW_Model_Panel );
public:
	CASW_Portrait_Model_Panel( vgui::Panel *parent, const char *name );
	virtual ~CASW_Portrait_Model_Panel();

	virtual void Paint();
	virtual void SetupLights();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnThink();
	virtual void ApplySettings( KeyValues *inResourceData );

	virtual void InitFromProfile( CASW_Marine_Profile *pProfile );

	char m_szLastProfileName[24];
};


#endif // ASW_MODEL_PANEL_H
