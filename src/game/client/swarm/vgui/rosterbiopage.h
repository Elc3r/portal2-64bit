#ifndef _INCLUDED_ROSTER_BIO_PAGE_H
#define _INCLUDED_ROSTER_BIO_PAGE_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui/IImage.h>

class CASW_Marine_Profile;
namespace vgui
{
	class Label;
};

// shows a short description of the current marine

class RosterBioPage : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( RosterBioPage, vgui::Panel );
public:
	RosterBioPage(Panel *parent, const char *name);
	virtual ~RosterBioPage();

	virtual void PerformLayout();

	void SetMarineProfile(CASW_Marine_Profile *pProfile);
	virtual void OnThink();	
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	vgui::Label *m_pBioLabel;
};

#endif // _INCLUDED_ROSTER_BIO_PAGE_H
