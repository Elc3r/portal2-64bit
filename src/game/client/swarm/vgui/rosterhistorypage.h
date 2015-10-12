#ifndef _INCLUDED_ROSTER_HISTORY_PAGE_H
#define _INCLUDED_ROSTER_HISTORY_PAGE_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui/IImage.h>

class CASW_Marine_Profile;

// this class lists missions that this marine has taken part in
// (currently unimplemented and unused)

class RosterHistoryPage : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( RosterHistoryPage, vgui::Panel );
public:
	RosterHistoryPage(Panel *parent, const char *name);
	virtual ~RosterHistoryPage();

	void SetMarineProfile(CASW_Marine_Profile *pProfile);
	virtual void OnThink();	
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
};

#endif // _INCLUDED_ROSTER_HISTORY_PAGE_H
