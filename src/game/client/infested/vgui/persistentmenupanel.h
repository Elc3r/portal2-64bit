#ifndef _INCLUDED_PERSISTENT_MARINE_MENU_PANEL_H
#define _INCLUDED_PERSISTENT_MARINE_MENU_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include "vgui_controls/Frame.h"

namespace vgui
{
	class ImagePanel;
	class Label;
};
class MarineProfileCard;
class ImageButton;

// This panel is shown on the main menu and allows the player to create and select persistent marines before entering into a game

class PersistentMenuPanel : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( PersistentMenuPanel, vgui::Frame );
public:
	PersistentMenuPanel( vgui::Panel *parent, const char *name );
	virtual ~PersistentMenuPanel();

	virtual void OnTick();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnCommand( const char *command );

private:
	MarineProfileCard *m_pProfileCard;
	ImageButton *m_pChangeMarineButton;
};

#endif // _INCLUDED_PERSISTENT_MARINE_MENU_PANEL_H