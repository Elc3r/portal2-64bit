#ifndef _INCLUDED_ASW_EDIT_CONTROL_PANEL_H
#define _INCLUDED_ASW_EDIT_CONTROL_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Frame.h>

class CASW_Entity_Properties_Panel;
namespace vgui
{
	class Button;
};

// this panel allows the player to manipulate entities in the world
class CASW_Edit_Control_Panel : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( CASW_Edit_Control_Panel, vgui::Frame );
public:
	CASW_Edit_Control_Panel( vgui::Panel *parent, const char *name );
	virtual ~CASW_Edit_Control_Panel();

	virtual void OnTick();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void OnCommand( const char *command );

	CASW_Entity_Properties_Panel *m_pPropertiesPanel;
	vgui::Button *m_pSaveVMFButton;
};

#endif // _INCLUDED_ASW_EDIT_CONTROL_PANEL_H