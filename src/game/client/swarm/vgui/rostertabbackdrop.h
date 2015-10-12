#ifndef _INCLUDED_ROSTER_TAB_BACKDROP_H
#define _INCLUDED_ROSTER_TAB_BACKDROP_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui/IImage.h>

namespace vgui
{	
	class ImagePanel;
	class Panel;
}

class RosterTabBackdrop : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( RosterTabBackdrop, vgui::Panel );
public:
	RosterTabBackdrop(vgui::Panel *parent, const char *name, const char *text);
	virtual ~RosterTabBackdrop();

	virtual void OnScreenSizeChanged(int iOldWide, int iOldTall);	
	virtual void OnThink();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	vgui::ImagePanel *m_pBackdropImage;
	vgui::Label *m_pLabel;
};


#endif // _INCLUDED_ROSTER_TAB_BACKDROP_H
