#ifndef _INCLUDED_WORLDITEMPANEL_H
#define _INCLUDED_WORLDITEMPANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include "asw_vgui_ingame_panel.h"

namespace vgui
{
	class Label;
};

// This panel is for interacting with items in the world when in Inventory Mode

class WorldItemPanel : public vgui::Panel, public CASW_VGUI_Ingame_Panel
{
	DECLARE_CLASS_SIMPLE( WorldItemPanel, vgui::Panel );
public:
	WorldItemPanel( vgui::Panel *parent, const char *name );

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void Paint();

	void SetWorldItem( C_BaseEntity *pEnt );

	virtual bool MouseClick(int x, int y, bool bRightClick, bool bDown);

	EHANDLE m_hWorldItem;

	vgui::Label *m_pFullAmmoLabel;

	bool m_bDrawBrackets;
};

#endif // _INCLUDED_WORLDITEMPANEL_H