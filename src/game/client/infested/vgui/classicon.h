#ifndef _INCLUDED_CLASSICON_H
#define _INCLUDED_CLASSICON_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include "asw_marine_profile.h"

namespace vgui
{
	class ImagePanel;
};

// this shows the class icon for a particualr marine

class ClassIcon : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( ClassIcon, vgui::Panel );
public:
	ClassIcon( vgui::Panel *parent, const char *name );
	
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	void SetClass( ASW_Marine_Class marineClass );

private:
	void UpdateClassImage();

	ASW_Marine_Class m_MarineClass;

	vgui::ImagePanel *m_pClassImage;
};

#endif // _INCLUDED_CLASSICON_H