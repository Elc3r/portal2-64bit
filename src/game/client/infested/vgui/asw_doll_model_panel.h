#ifndef ASW_DOLL_MODEL_PANEL_H
#define ASW_DOLL_MODEL_PANEL_H

#ifdef _WIN32
#pragma once
#endif

#include "asw_model_panel.h"

class CASW_Marine_Profile;

class CASW_Pending_Doll_Attachment
{
public:
	const char *m_pszModelName;
	int m_iSkin;
};

//-----------------------------------------------------------------------------
// Model panel for drawing marine portraits
//-----------------------------------------------------------------------------
class CASW_Doll_Model_Panel : public CASW_Model_Panel
{
	DECLARE_CLASS_SIMPLE( CASW_Doll_Model_Panel, CASW_Model_Panel );
public:
	CASW_Doll_Model_Panel( vgui::Panel *parent, const char *name );
	virtual ~CASW_Doll_Model_Panel();

	virtual void Paint();
	virtual void SetupLights();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnThink();
	virtual void ApplySettings( KeyValues *inResourceData );

	virtual void InitFromProfile( CASW_Marine_Profile *pProfile );
	
	void AddActivityModifier( const char *szName );

	char m_szLastProfileName[24];
	int m_iInventoryHash;

	CUtlVector<CASW_Pending_Doll_Attachment*> m_PendingAttachments;

	bool m_bRotatingPanel;
	int m_iRotatingStartX;
	float m_flRotatingStartYaw;
	float m_flDollYaw;
	bool m_bDiscardMousePress;
	matrix3x4_t m_matCameraMatrix;
	bool m_bCameraSet;

	CUtlVector<CUtlSymbol> m_ActivityModifiers;
};


#endif // ASW_MODEL_PANEL_H
