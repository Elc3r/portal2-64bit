#ifndef _INCLUDED_ASW_ENTITY_PROPERTIES_PANEL_H
#define _INCLUDED_ASW_ENTITY_PROPERTIES_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Panel.h>

class CASW_Editable_Entry;
class GDinputvariable;

// a panel that displays and edits an individual property on an entity
class CASW_Property_Edit : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASW_Property_Edit, vgui::Panel );
public:
	CASW_Property_Edit( vgui::Panel *parent, const char *name, int iPropertyIndex );
	virtual ~CASW_Property_Edit();

	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnThink();
	virtual void UpdateLabels();

	MESSAGE_FUNC_PTR( TextEntryChanged, "TextChanged", panel );

	vgui::Label *m_pLabel;
	vgui::TextEntry *m_pTextEntry;
	bool m_bValidValue;
	int m_iPropertyListIndex;
	char m_szLastValue[ASW_MAX_EDIT_PROPERTY_LENGTH];
};

// this panel shows editable properties for the currently selected entity
class CASW_Entity_Properties_Panel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASW_Entity_Properties_Panel, vgui::Panel );
public:
	CASW_Entity_Properties_Panel( vgui::Panel *parent, const char *name );
	virtual ~CASW_Entity_Properties_Panel();

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	C_BaseEntity* GetEntity();

protected:	
	void InitPropertyList();

	vgui::Label *m_pTitle;
	vgui::PanelListPanel *m_pPropertyList;

	CPanelAnimationVar( vgui::HFont, m_hLabelFont, "LabelFont", "VerdanaSmall" );
};

#endif // _INCLUDED_ASW_ENTITY_PROPERTIES_PANEL_H