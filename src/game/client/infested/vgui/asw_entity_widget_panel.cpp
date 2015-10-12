#include "cbase.h"
#include <vgui/IInput.h>
#include "asw_entity_widget_panel.h"
#include "asw_edit_entities_panel.h"
#include "vguimatsurface/imatsystemsurface.h"
#include <vgui/ISurface.h>
#include "asw_input.h"
#include "vgui/ivgui.h"
#include "input.h"
#include "engine/IVDebugOverlay.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

CASW_Entity_Widget_Panel::CASW_Entity_Widget_Panel( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	m_pEditable = NULL;
	m_WidgetType = EWT_SELECT;
	m_vecScreenControlPos = vec3_origin;
	m_vecScreenAxis = vec3_origin;
	m_iControlSize = 5;
	m_bClickingThis = false;

	vgui::ivgui()->AddTickSignal( GetVPanel() );
}

CASW_Entity_Widget_Panel::~CASW_Entity_Widget_Panel()
{

}

void CASW_Entity_Widget_Panel::SetEditableEntry( CASW_Editable_Entry *pEntry )
{
	m_pEditable = pEntry;
	InvalidateLayout();
}

void CASW_Entity_Widget_Panel::SetWidgetType( ASW_Entity_Widget_t widgetType )
{
	m_WidgetType = widgetType;
	InvalidateLayout();
}

void CASW_Entity_Widget_Panel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetPaintBackgroundEnabled( true );
	SetBgColor( GetWidgetColor() );
}

void CASW_Entity_Widget_Panel::PerformLayout()
{
	BaseClass::PerformLayout();
	
	SetBounds( m_vecScreenControlPos[0] - m_iControlSize * 0.5f,  m_vecScreenControlPos[1] - m_iControlSize * 0.5f,
				m_iControlSize, m_iControlSize );
}

void CASW_Entity_Widget_Panel::OnTick()
{
	bool bMouseDown = vgui::input()->IsMouseDown( MOUSE_LEFT );
	bool bCursorOver = IsCursorOver();	
	if ( bMouseDown && bCursorOver )
	{
		if ( !EditEntitiesPanel() )
			return;

		if ( m_WidgetType >= EWT_TRANSLATE_X && m_WidgetType <= EWT_TRANSLATE_Z )
		{
			EditEntitiesPanel()->StartedDraggingWidget( this );
		}
		if ( m_WidgetType >= EWT_ROTATE_PITCH && m_WidgetType <= EWT_ROTATE_ROLL )
		{
			EditEntitiesPanel()->StartedDraggingWidget( this );
		}
		else if ( m_WidgetType == EWT_SELECT )
		{
			m_bClickingThis = true;
		}
	}
	if ( !bMouseDown && bCursorOver && m_bClickingThis )
	{
		EditEntitiesPanel()->ClickedWidget( this );		
	}
	if ( !bMouseDown )
	{
		m_bClickingThis = false;
	}
}

bool CASW_Entity_Widget_Panel::IsOnScreen( const Vector &screenPos )
{
	return !( screenPos[0] < 0 || screenPos[1] < 0 || screenPos[0] >= ScreenWidth() || screenPos[1] >= ScreenHeight() );
}

// called by our fullscreen parent, so we can draw our widget in the 3D world
void CASW_Entity_Widget_Panel::FullscreenPaint()
{
	C_BaseEntity *pEntity = GetEntity();
	if ( !pEntity )
	{
		Warning( "CASW_Entity_Widget_Panel with no entity!\n" );
		return;
	}

	Vector vecPos = pEntity->GetAbsOrigin();
	debugoverlay->ScreenPosition( vecPos, m_vecScreenControlPos );
	m_vecEntityScreenPos = m_vecScreenControlPos;
	m_bEntityOnScreen = IsOnScreen( m_vecScreenControlPos );
	if ( !m_bEntityOnScreen )
	{
		SetVisible( false );
		return;
	}

	switch( m_WidgetType )
	{
	case EWT_SELECT:
		// draw a box at the entity's origin
		m_iControlSize = 10;
		InvalidateLayout( true );
		break;
	case EWT_TRANSLATE_X:
	case EWT_TRANSLATE_Y:
	case EWT_TRANSLATE_Z:
		{
			Vector axis = GetTranslationAxis();
			float flWidgetLength = ASW_WIDGET_LENGTH;	// TODO: Length should be based on distance of vecPos from the camera?
			Vector vecScreenEndPosition;
			debugoverlay->ScreenPosition( vecPos + axis * flWidgetLength, vecScreenEndPosition );
			if ( !IsOnScreen( vecScreenEndPosition ) )
			{
				SetVisible( false );
				return;
			}
			m_iControlSize = 10;
			
			vgui::surface()->DrawSetColor( GetWidgetColor() );
			vgui::surface()->DrawLine( m_vecScreenControlPos[0], m_vecScreenControlPos[1], vecScreenEndPosition[0], vecScreenEndPosition[1] );
			
			m_vecScreenAxis = ( vecScreenEndPosition - m_vecScreenControlPos );// / flWidgetLength;
			m_vecScreenControlPos = vecScreenEndPosition;
			InvalidateLayout( true );
		}

		//vgui::surface()->DrawSetTextFont( m_hLabelFont );
		//vgui::surface()->DrawSetTextColor( 255, 255, 255, 255 );
		//vgui::surface()->DrawSetTextPos( screenEndPos[0] + 1, screenEndPos[1] + 1 );
		//vgui::surface()->DrawPrintText( GetWidgetText(), Q_wcslen( GetWidgetText() ) );
		break;
	case EWT_ROTATE_PITCH:
	case EWT_ROTATE_YAW:
	case EWT_ROTATE_ROLL:
		{
			int iSegments = 36;			
			Color col = GetWidgetColor();
			Vector vecLastPoint = pEntity->GetAbsOrigin();
			Vector vecDest = vec3_origin;
			for ( int i = 0; i <= 360; i += ( 360 / iSegments ) )
			{
				Vector fwdRotated = GetSegmentVector( pEntity, i );
				vecDest = pEntity->GetAbsOrigin() + fwdRotated * ASW_WIDGET_LENGTH;
				debugoverlay->AddLineOverlay( vecLastPoint, vecDest, col.r(), col.g(), col.b(), true, gpGlobals->frametime * 2.0f );

				if ( i == 0 )
				{
					debugoverlay->ScreenPosition( vecDest, m_vecScreenControlPos );
					if ( !IsOnScreen( m_vecScreenControlPos ) )
					{
						SetVisible( false );
						return;
					}
					else
					{
						// draw a box at the end of this axis' facing arrow
						m_iControlSize = 10;
						InvalidateLayout( true );
					}
				}
				vecLastPoint = vecDest;
			}
		}
		break;
	}
	SetVisible( true );
}

Vector CASW_Entity_Widget_Panel::GetSegmentVector( C_BaseEntity *pEntity, int iSegmentDegrees )
{
	QAngle angEnt = pEntity->GetAbsAngles();
	Vector fwd;
	if ( m_WidgetType == EWT_ROTATE_YAW )
	{
		fwd.x = cos( DEG2RAD( iSegmentDegrees ) );
		fwd.y = sin( DEG2RAD( iSegmentDegrees ) );
		fwd.z = 0;
	}
	else if ( m_WidgetType == EWT_ROTATE_PITCH )
	{
		fwd.x = sin( DEG2RAD( iSegmentDegrees ) );
		fwd.y = 0;
		fwd.z = cos( DEG2RAD( iSegmentDegrees ) );
	}
	else if ( m_WidgetType == EWT_ROTATE_ROLL )
	{
		fwd.x = 0;
		fwd.y = cos( DEG2RAD( iSegmentDegrees ) );
		fwd.z = sin( DEG2RAD( iSegmentDegrees ) );
	}
	Vector fwdRotated;
	VectorRotate( fwd, angEnt, fwdRotated );

	return fwdRotated;
}

C_BaseEntity* CASW_Entity_Widget_Panel::GetEntity()
{
	if ( !m_pEditable )
		return NULL;

	return m_pEditable->m_hEntity.Get();
}

const Vector& CASW_Entity_Widget_Panel::GetTranslationAxis()
{
	static Vector s_xAxis = Vector( 1, 0, 0 );
	static Vector s_yAxis = Vector( 0, 1, 0 );
	static Vector s_zAxis = Vector( 0, 0, 1 );

	switch ( m_WidgetType )
	{
	case EWT_TRANSLATE_X: return s_xAxis;
	case EWT_TRANSLATE_Y: return s_yAxis;
	case EWT_TRANSLATE_Z: return s_zAxis;
	}
	return vec3_origin;
}

const Color& CASW_Entity_Widget_Panel::GetWidgetColor()
{
	static Color s_xColor = Color( 255, 0, 0, 128 );
	static Color s_yColor = Color( 0, 255, 0, 128 );
	static Color s_zColor = Color( 0, 0, 255, 128 );
	static Color s_sColor = Color( 255, 255, 255, 128 );

	switch ( m_WidgetType )
	{
	case EWT_TRANSLATE_X: return s_xColor;
	case EWT_TRANSLATE_Y: return s_yColor;
	case EWT_TRANSLATE_Z: return s_zColor;
	case EWT_ROTATE_PITCH: return s_xColor;
	case EWT_ROTATE_YAW: return s_yColor;
	case EWT_ROTATE_ROLL: return s_zColor;
	}
	return s_sColor;
}

const wchar_t* CASW_Entity_Widget_Panel::GetWidgetText()
{
	switch ( m_WidgetType )
	{
	case EWT_TRANSLATE_X: return L"x";
	case EWT_TRANSLATE_Y: return L"y";
	case EWT_TRANSLATE_Z: return L"z";
	case EWT_ROTATE_PITCH: return L"Pitch";
	case EWT_ROTATE_YAW: return L"Yaw";
	case EWT_ROTATE_ROLL: return L"Roll";
	}
	return L"";
}

float CASW_Entity_Widget_Panel::CalcAngleFromEntity()
{
	if ( !m_bEntityOnScreen )
		return 0;

	int x, y;
	GetPos( x, y );
	x += GetWide() * 0.5f;
	y += GetTall() * 0.5f;

	Vector diff;
	diff.x = x - m_vecEntityScreenPos.x;
	diff.y = y - m_vecEntityScreenPos.y;
	QAngle ang;
	VectorAngles( diff, ang );

	return ang[ YAW ];
}