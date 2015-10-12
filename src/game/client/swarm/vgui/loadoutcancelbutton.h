#ifndef _INCLUDED_LOADOUTCANCELBUTTON_H
#define _INCLUDED_LOADOUTCANCELBUTTON_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Button.h>

class CASW_Marine_Profile;
class LoadoutPanel;

// cancel button to hide the loadout selection panel that appears during briefing

class LoadoutCancelButton : public vgui::Button
{
	DECLARE_CLASS_SIMPLE( LoadoutCancelButton, vgui::Button );
public:
	LoadoutCancelButton(vgui::Panel *parent, const char *panelName, const char *text, LoadoutPanel* pLoadoutPanel);
	LoadoutCancelButton(vgui::Panel *parent, const char *panelName, const wchar_t *wszText, LoadoutPanel* pLoadoutPanel);
	virtual ~LoadoutCancelButton();
	virtual void OnMouseReleased(vgui::MouseCode code);
	void ApplySchemeSettings(vgui::IScheme *pScheme);
	void SetMarineProfile(CASW_Marine_Profile* pProfile);
	virtual void OnThink();							// called every frame before painting, but only if panel is visible

	LoadoutPanel* m_pLoadoutPanel;
};

#endif // _INCLUDED_LOADOUTCANCELBUTTON_H