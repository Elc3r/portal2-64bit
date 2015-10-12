//=========== Copyright © Valve Corporation, All rights reserved. =============//
//
//
//
//=============================================================================//
#ifndef DOTA_HUD_GENERALINFO_H
#define DOTA_HUD_GENERALINFO_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Panel.h>
#include <vgui_controls/Frame.h>
#include <vgui/KeyCode.h>

#define DOTA_HTML_PAGENAME_LENGTH		512

class CDOTAKeyBindPanel;



//=============================================================================
//
// General Info HUD for DOTA
//
class CDOTAHUDGeneralInfo : public vgui::Frame
{

	DECLARE_CLASS_SIMPLE( CDOTAHUDGeneralInfo, vgui::Frame );

public:

	// Constructor/Destructor.
	CDOTAHUDGeneralInfo( Panel *parent );
	~CDOTAHUDGeneralInfo();

	// Init.
	void ApplySchemeSettings( vgui::IScheme *pScheme );

	// Panel.
	void ToggleShow();

	// Input.
	virtual void OnKeyCodeTyped( vgui::KeyCode code );

	// Utility.
	void SetOpen( bool bOpen )		{ m_bOpen = bOpen; }
	bool IsOpen()					{ return m_bOpen; }

	MESSAGE_FUNC_CHARPTR( OnURLChanged, "OnURLChanged", url );

private:

	// Panel.
	void OpenPanel();
	void ClosePanel();
	void ShowPanel( bool bShow );

private:

	bool m_bOpen;
	vgui::HTML *m_pHTMLPanel;
	char m_szHTMLPage[DOTA_HTML_PAGENAME_LENGTH];		
};

bool CheckGeneralInfoPanel( int nDown, ButtonCode_t keynum );

extern CDOTAHUDGeneralInfo *GeneralInfoPanel();

#endif // DOTA_HUD_GENERALINFO_H
