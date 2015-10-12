#ifndef _INCLUDED_ROSTER_MEDALS_PAGE_H
#define _INCLUDED_ROSTER_MEDALS_PAGE_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui/IImage.h>

class CASW_Marine_Profile;
class MedalArea;

// shows medals awarded to the current marine during this campaign

class RosterMedalsPage : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( RosterMedalsPage, vgui::Panel );
public:
	RosterMedalsPage(Panel *parent, const char *name);
	virtual ~RosterMedalsPage();
	
	virtual void PerformLayout();

	void SetMarineProfile(CASW_Marine_Profile *pProfile);
	virtual void OnThink();	
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	MedalArea *m_pMedalArea;
};

#endif // _INCLUDED_ROSTER_MEDALS_PAGE_H
