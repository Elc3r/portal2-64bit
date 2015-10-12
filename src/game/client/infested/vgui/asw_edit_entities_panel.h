#ifndef _INCLUDED_ASW_EDIT_ENTITIES_PANEL_H
#define _INCLUDED_ASW_EDIT_ENTITIES_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Panel.h>

class CASW_Entity_Widget_Panel;
class CASW_Edit_Control_Panel;

enum Editable_Entry_Mode_t
{
	EEM_TRANSLATE = 0,
	EEM_ROTATE
};

class CASW_Editable_Entry
{
public:
	CASW_Editable_Entry();

	virtual void FullscreenPaint();
	virtual void OnSelected();
	virtual void OnLostSelection();

	EHANDLE m_hEntity;
	int m_iEntIndex;
	char m_szEntityClass[256];
	CASW_Entity_Widget_Panel* m_pSelectWidget;
	CASW_Entity_Widget_Panel* m_pTranslateWidget[3];
	CASW_Entity_Widget_Panel* m_pRotateWidget[3];
	Editable_Entry_Mode_t m_Mode;
};

// this panel allows the player to manipulate entities in the world
class CASW_Edit_Entities_Panel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASW_Edit_Entities_Panel, vgui::Panel );
public:
	CASW_Edit_Entities_Panel( vgui::Panel *parent, const char *name );
	virtual ~CASW_Edit_Entities_Panel();

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	virtual void Paint();

	void InitEditableEntities();
	void AddEditableEntity( C_BaseEntity *pEntity );
	void UpdateEditableEntities();
	void PaintEditableEntityWidgets();
	void ClickedWidget( CASW_Entity_Widget_Panel *pWidget );

	void StartedDraggingWidget( CASW_Entity_Widget_Panel *pWidget );
	void FinishedDraggingWidget();
	void UpdateDraggingWidget();
	CASW_Entity_Widget_Panel *m_pDraggingWidget;
	int m_iStartCursorPos[2];

	// translating
	Vector m_vecStartPos;
	Vector m_vecStartScreenAxis;

	// rotating
	float m_flInitialAngleFromEntity;		// angle on screen plane
	QAngle m_angInitialFacing;

	CASW_Editable_Entry* GetSelectedEntry() { return m_pSelectedEditable; }

protected:
	CUtlVector< CASW_Editable_Entry* > m_Editables;

	CASW_Editable_Entry *m_pSelectedEditable;
	float m_flNextUpdateTime;

	CASW_Edit_Control_Panel* m_pControlPanel;
};

CASW_Edit_Entities_Panel* EditEntitiesPanel();

#endif // _INCLUDED_ASW_EDIT_ENTITIES_PANEL_H