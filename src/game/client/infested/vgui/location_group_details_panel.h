#ifndef _INCLUDED_LOCATION_GROUP_DETAILS_PANEL_H
#define _INCLUDED_LOCATION_GROUP_DETAILS_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/EditablePanel.h>
#include "missionchooser/iasw_mission_chooser.h"

namespace vgui
{
	class Label;
};

// shows details about a particular mission on the grid
class LocationGroupDetailsPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( LocationGroupDetailsPanel, vgui::EditablePanel );
public:
	LocationGroupDetailsPanel( Panel *parent, const char *name );
	virtual ~LocationGroupDetailsPanel();

	virtual void SetGroup( IASW_Location_Group *pGroup );
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );

private:
	vgui::Label *m_pGroupNameLabel;
	vgui::Label *m_pGroupDescriptionLabel;

	IASW_Location_Group *m_pGroup;
};

#endif // _INCLUDED_LOCATION_GROUP_DETAILS_PANEL_H