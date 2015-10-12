#ifndef _INCLUDED_ASW_NINJA_H
#define _INCLUDED_ASW_NINJA_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/EditablePanel.h>

// == MANAGED_CLASS_DECLARATIONS_START: Do not edit by hand ==
class vgui::Label;
class vgui::ImagePanel;
class vgui::TextEntry;
// == MANAGED_CLASS_DECLARATIONS_END ==

class CASW_Ninja : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CASW_Ninja, vgui::EditablePanel );
public:
	CASW_Ninja( vgui::Panel *parent, const char *name );
	virtual ~CASW_Ninja();
	
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout();
	virtual void OnThink();
	
	// == MANAGED_MEMBER_POINTERS_START: Do not edit by hand ==
	vgui::Label	*m_pTitle;
	vgui::Label	*m_pSubTitle;
	vgui::Label	*m_pWord;
	vgui::Label	*m_pStuff;
	vgui::ImagePanel	*m_pIcon;
	vgui::TextEntry	*m_pNameBox;
	vgui::Label	*m_pTest;
	vgui::Label	*m_pTezor;
	vgui::Label	*m_pImportant;
	vgui::ImagePanel	*m_pRoboStyle;
	// == MANAGED_MEMBER_POINTERS_END ==
};

#endif // _INCLUDED_ASW_NINJA_H














