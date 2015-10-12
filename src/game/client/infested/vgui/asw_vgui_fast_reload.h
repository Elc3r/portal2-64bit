#ifndef _INCLUDED_ASW_VGUI_FAST_RELOAD_H
#define _INCLUDED_ASW_VGUI_FAST_RELOAD_H

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>

namespace vgui
{
	class Label;
	class ImagePanel;
};
class C_ASW_Weapon;

// panel to show fast reload timing (this was just a test, fast reloading is currently disabled)

class CASW_VGUI_Fast_Reload : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASW_VGUI_Fast_Reload, vgui::Panel );

	CASW_VGUI_Fast_Reload( vgui::Panel *pParent, const char *pElementName );
	virtual ~CASW_VGUI_Fast_Reload();
	
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnThink();
	virtual void PerformLayout();
	virtual void PositionBars(C_ASW_Weapon *pWeapon);
	
	vgui::Panel *m_pBar;
	vgui::Panel *m_pFastSection;
	vgui::Panel *m_pProgress;
};

#endif /* _INCLUDED_ASW_VGUI_FAST_RELOAD_H */