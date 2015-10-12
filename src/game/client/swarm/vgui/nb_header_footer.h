#ifndef _INCLUDED_NB_HEADER_FOOTER_H
#define _INCLUDED_NB_HEADER_FOOTER_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/EditablePanel.h>

// == MANAGED_CLASS_DECLARATIONS_START: Do not edit by hand ==
class vgui::Label;
// == MANAGED_CLASS_DECLARATIONS_END ==

class CNB_Header_Footer : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CNB_Header_Footer, vgui::EditablePanel );
public:
	CNB_Header_Footer( vgui::Panel *parent, const char *name );
	virtual ~CNB_Header_Footer();
	
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout();
	virtual void OnThink();

	void SetTitle( const char *pszTitle );
	void SetTitle( wchar_t *pwszTitle );
	void SetHeaderEnabled( bool bEnabled );
	void SetFooterEnabled( bool bEnabled );
	
	// == MANAGED_MEMBER_POINTERS_START: Do not edit by hand ==
	vgui::Panel	*m_pBackground;
	vgui::Label	*m_pTitle;
	vgui::Panel	*m_pTopBar;
	vgui::Panel	*m_pTopBarLine;
	vgui::Panel	*m_pBottomBar;
	vgui::Panel	*m_pBottomBarLine;
	// == MANAGED_MEMBER_POINTERS_END ==
};

#endif // _INCLUDED_NB_HEADER_FOOTER_H
