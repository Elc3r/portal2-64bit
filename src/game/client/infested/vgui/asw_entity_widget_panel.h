#ifndef _INCLUDED_ASW_ENTITY_WIDGET_PANEL_H
#define _INCLUDED_ASW_ENTITY_WIDGET_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Panel.h>

class CASW_Editable_Entry;

// which type of entity control this panel represents
enum ASW_Entity_Widget_t
{
	EWT_SELECT,
	EWT_TRANSLATE_X,
	EWT_TRANSLATE_Y,
	EWT_TRANSLATE_Z,
	EWT_ROTATE_PITCH,
	EWT_ROTATE_YAW,
	EWT_ROTATE_ROLL
};

#define ASW_WIDGET_LENGTH 30.0f

// this panel is used to select or manipulate some aspect of an entity in the world
class CASW_Entity_Widget_Panel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASW_Entity_Widget_Panel, vgui::Panel );
public:
	CASW_Entity_Widget_Panel( vgui::Panel *parent, const char *name );
	virtual ~CASW_Entity_Widget_Panel();

	virtual void OnTick();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	virtual void FullscreenPaint();

	CASW_Editable_Entry* GetEditableEntry() { return m_pEditable; }
	void SetEditableEntry( CASW_Editable_Entry *pEntry );

	ASW_Entity_Widget_t GetWidgetType() { return m_WidgetType; }
	void SetWidgetType( ASW_Entity_Widget_t widgetType );

	C_BaseEntity* GetEntity();

	bool IsOnScreen( const Vector &screenPos );

	Vector m_vecScreenAxis;

	const Vector& GetTranslationAxis();

	// for rotation
	Vector GetSegmentVector( C_BaseEntity *pEntity, int iSegmentDegrees );
	float CalcAngleFromEntity();		// returns angle on the screen plane from our entity to the center of this panel
	Vector m_vecEntityScreenPos;
	bool m_bEntityOnScreen;

protected:	
	const Color& GetWidgetColor();
	const wchar_t* GetWidgetText();

	CASW_Editable_Entry *m_pEditable;
	ASW_Entity_Widget_t m_WidgetType;	

	Vector m_vecScreenControlPos;
	int m_iControlSize;
	bool m_bClickingThis;	

	CPanelAnimationVar( vgui::HFont, m_hLabelFont, "LabelFont", "VerdanaSmall" );
};

#endif // _INCLUDED_ASW_ENTITY_WIDGET_PANEL_H