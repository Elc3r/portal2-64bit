#ifndef _INCLUDED_ROSTERBIOPROPERTYSHEET_H
#define _INCLUDED_ROSTERBIOPROPERTYSHEET_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/PropertySheet.h>

// small property sheet used on roster during briefing, holds bio, medals, history, etc.

class RosterBioPropertySheet : public vgui::PropertySheet
{
	DECLARE_CLASS_SIMPLE( RosterBioPropertySheet, vgui::PropertySheet );
public:
	RosterBioPropertySheet(vgui::Panel *parent, const char *name);
	~RosterBioPropertySheet();
	//virtual void BaseAddPage(Panel *page, const char *title, char const *imageName = NULL, bool showContextMenu = false );
	virtual void AddPageCustomButton(Panel *page, const char *title, vgui::HScheme scheme);
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void PerformLayout();
	virtual void PaintBackground();
	virtual void ChangeActiveTab( int index );

	void EnableTabSounds() { m_bPlayTabSounds = true; }

	bool m_bPlayTabSounds;
};

#endif // _INCLUDED_ROSTERBIOPROPERTYSHEET_H