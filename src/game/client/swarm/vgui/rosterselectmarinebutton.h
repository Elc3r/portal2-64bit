#ifndef _INCLUDED_ROSTERSELECTMARINEBUTTON_H
#define _INCLUDED_ROSTERSELECTMARINEBUTTON_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Button.h>
#include "ImageButton.h"

class CASW_Marine_Profile;

// selects/deselects the current marine on roster screen during briefing

class RosterSelectMarineButton : public ImageButton	 //vgui::Button
{
	DECLARE_CLASS_SIMPLE( RosterSelectMarineButton, ImageButton );
public:
	RosterSelectMarineButton(vgui::Panel *parent, const char *panelName, const char *text);
	RosterSelectMarineButton(vgui::Panel *parent, const char *panelName, const wchar_t *wszText);
	virtual ~RosterSelectMarineButton();
	virtual void OnMouseReleased(vgui::MouseCode code);
	void ApplySchemeSettings(vgui::IScheme *pScheme);
	void SetMarineProfile(CASW_Marine_Profile* pProfile);
	virtual void OnThink();							// called every frame before painting, but only if panel is visible
	void UpdateSelectText();

	CASW_Marine_Profile* m_pMarineProfile;
	int m_iRosterIndex;
};

#endif // _INCLUDED_ROSTERSELECTMARINEBUTTON_H