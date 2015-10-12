#include "cbase.h"
#include <vgui/IInput.h>
#include "asw_input.h"
#include "input.h"
#include "asw_edit_entities_panel.h"
#include "asw_entity_widget_panel.h"
#include "asw_edit_control_panel.h"
#include "clientmode_asw.h"
#include "c_asw_edit_entities.h"
#include "c_asw_player.h"

#include "engine/IVDebugOverlay.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

CASW_Edit_Entities_Panel *g_pEditEntitiesPanel = NULL;
CASW_Edit_Entities_Panel *EditEntitiesPanel() { return g_pEditEntitiesPanel; }

CASW_Editable_Entry::CASW_Editable_Entry()
{
	m_hEntity = NULL;
	m_pSelectWidget = NULL;
	m_pTranslateWidget[0] = NULL;
	m_pTranslateWidget[1] = NULL;
	m_pTranslateWidget[2] = NULL;
	m_pRotateWidget[0] = NULL;
	m_pRotateWidget[1] = NULL;
	m_pRotateWidget[2] = NULL;
	m_Mode = EEM_TRANSLATE;
}

void CASW_Editable_Entry::FullscreenPaint()
{
	if ( !EditEntities() )
		return;

	m_pSelectWidget->FullscreenPaint();
	if ( EditEntities()->GetSelectedEntity() != m_hEntity.Get() )
	{
		m_pTranslateWidget[0]->SetVisible( false );
		m_pTranslateWidget[1]->SetVisible( false );
		m_pTranslateWidget[2]->SetVisible( false );
		m_pRotateWidget[0]->SetVisible( false );
		m_pRotateWidget[1]->SetVisible( false );
		m_pRotateWidget[2]->SetVisible( false );
		return;
	}

	if ( ASWInput()->EditModeActive() )
	{
		if ( m_Mode == EEM_TRANSLATE )
		{
			m_pTranslateWidget[0]->FullscreenPaint();
			m_pTranslateWidget[1]->FullscreenPaint();
			m_pTranslateWidget[2]->FullscreenPaint();

			m_pRotateWidget[0]->SetVisible( false );
			m_pRotateWidget[1]->SetVisible( false );
			m_pRotateWidget[2]->SetVisible( false );
		}
		else if ( m_Mode == EEM_ROTATE )
		{
			m_pRotateWidget[0]->FullscreenPaint();
			m_pRotateWidget[1]->FullscreenPaint();
			m_pRotateWidget[2]->FullscreenPaint();

			m_pTranslateWidget[0]->SetVisible( false );
			m_pTranslateWidget[1]->SetVisible( false );
			m_pTranslateWidget[2]->SetVisible( false );
		}
	}
	else
	{
		m_pTranslateWidget[0]->SetVisible( false );
		m_pTranslateWidget[1]->SetVisible( false );
		m_pTranslateWidget[2]->SetVisible( false );
		m_pRotateWidget[0]->SetVisible( false );
		m_pRotateWidget[1]->SetVisible( false );
		m_pRotateWidget[2]->SetVisible( false );
	}
}

void CASW_Editable_Entry::OnSelected()
{

}

void CASW_Editable_Entry::OnLostSelection()
{

}

CASW_Edit_Entities_Panel::CASW_Edit_Entities_Panel( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	m_pSelectedEditable = NULL;
	m_pDraggingWidget = NULL;
	m_flNextUpdateTime = 0;
	
	// remove old panel if there's one up already
	if ( g_pEditEntitiesPanel )
	{		
		g_pEditEntitiesPanel->SetVisible( false );
		g_pEditEntitiesPanel->MarkForDeletion();
	}

	g_pEditEntitiesPanel = this;

	InitEditableEntities();

	m_pControlPanel = new CASW_Edit_Control_Panel( this, "EditControlPanel" );
}

CASW_Edit_Entities_Panel::~CASW_Edit_Entities_Panel()
{
	m_Editables.PurgeAndDeleteElements();
	g_pEditEntitiesPanel = NULL;
}
void CASW_Edit_Entities_Panel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	SetPaintBackgroundEnabled( false );
}

void CASW_Edit_Entities_Panel::PerformLayout()
{
	BaseClass::PerformLayout();

	SetBounds( 0, 0, ScreenWidth(), ScreenHeight() );
}

void CASW_Edit_Entities_Panel::OnThink()
{
	UpdateEditableEntities();
	UpdateDraggingWidget();
}

void CASW_Edit_Entities_Panel::Paint()
{
	// paint all our widgets
	PaintEditableEntityWidgets();
}

static char const *s_EditableEntityClasses[]={
	"class C_EnvProjectedTexture",
	"class C_Sprite",
	"env_sprite",
	"env_sprite_oriented",
	"env_glow"
};

void CASW_Edit_Entities_Panel::InitEditableEntities()
{
	// go through all entities in the map, if any are editable, then create widgets for them
	for ( C_BaseEntity *pEntity = ClientEntityList().FirstBaseEntity(); pEntity; pEntity = ClientEntityList().NextBaseEntity(pEntity) )
	{
		for ( int i = 0; i < NELEMS( s_EditableEntityClasses ); i++ )
		{			
			if ( !Q_stricmp( pEntity->GetClassname(), s_EditableEntityClasses[i] ) )
			{
				AddEditableEntity( pEntity );
			}
		}
	}
}

void CASW_Edit_Entities_Panel::AddEditableEntity( C_BaseEntity *pEntity )
{
	CASW_Editable_Entry *pEditable = new CASW_Editable_Entry;
	pEditable->m_hEntity = pEntity;
	pEditable->m_pSelectWidget = new CASW_Entity_Widget_Panel( this, "SelectWidget" );
	pEditable->m_pSelectWidget->SetWidgetType( EWT_SELECT );	
	pEditable->m_iEntIndex = pEntity->entindex();
	Q_snprintf( pEditable->m_szEntityClass, 256, "%s", pEntity->GetClassname() );
	pEditable->m_pTranslateWidget[0] = new CASW_Entity_Widget_Panel( this, "TranslateXWidget" );
	pEditable->m_pTranslateWidget[0]->SetWidgetType( EWT_TRANSLATE_X );
	pEditable->m_pTranslateWidget[1] = new CASW_Entity_Widget_Panel( this, "TranslateYWidget" );
	pEditable->m_pTranslateWidget[1]->SetWidgetType( EWT_TRANSLATE_Y );
	pEditable->m_pTranslateWidget[2] = new CASW_Entity_Widget_Panel( this, "TranslateZWidget" );
	pEditable->m_pTranslateWidget[2]->SetWidgetType( EWT_TRANSLATE_Z );
	pEditable->m_pRotateWidget[0] = new CASW_Entity_Widget_Panel( this, "EWT_ROTATE_PITCH" );
	pEditable->m_pRotateWidget[0]->SetWidgetType( EWT_ROTATE_PITCH );
	pEditable->m_pRotateWidget[1] = new CASW_Entity_Widget_Panel( this, "EWT_ROTATE_YAW" );
	pEditable->m_pRotateWidget[1]->SetWidgetType( EWT_ROTATE_YAW );
	pEditable->m_pRotateWidget[2] = new CASW_Entity_Widget_Panel( this, "EWT_ROTATE_ROLL" );
	pEditable->m_pRotateWidget[2]->SetWidgetType( EWT_ROTATE_ROLL );

	pEditable->m_pSelectWidget->SetEditableEntry( pEditable );
	pEditable->m_pTranslateWidget[0]->SetEditableEntry( pEditable );
	pEditable->m_pTranslateWidget[1]->SetEditableEntry( pEditable );
	pEditable->m_pTranslateWidget[2]->SetEditableEntry( pEditable );
	pEditable->m_pRotateWidget[0]->SetEditableEntry( pEditable );
	pEditable->m_pRotateWidget[1]->SetEditableEntry( pEditable );
	pEditable->m_pRotateWidget[2]->SetEditableEntry( pEditable );

	m_Editables.AddToTail( pEditable );
}

void CASW_Edit_Entities_Panel::UpdateEditableEntities()
{
	// needed?  they have tick signals of their own
}

void CASW_Edit_Entities_Panel::PaintEditableEntityWidgets()
{
	for ( int i = 0; i < m_Editables.Count(); i++ )
	{
		m_Editables[i]->FullscreenPaint();
	}
}

void CASW_Edit_Entities_Panel::StartedDraggingWidget( CASW_Entity_Widget_Panel *pWidget )
{
	if ( m_pDraggingWidget || !ASWInput()->EditModeActive() )
		return;

	m_pDraggingWidget = pWidget;
	vgui::input()->GetCursorPos( m_iStartCursorPos[0], m_iStartCursorPos[1] );
	m_vecStartPos = pWidget->GetEntity()->GetAbsOrigin();
	m_vecStartScreenAxis = pWidget->m_vecScreenAxis;
	m_flInitialAngleFromEntity = pWidget->CalcAngleFromEntity();
	m_angInitialFacing = pWidget->GetEntity()->GetAbsAngles();
}

void CASW_Edit_Entities_Panel::FinishedDraggingWidget()
{
	m_pDraggingWidget = NULL;
}

void CASW_Edit_Entities_Panel::UpdateDraggingWidget()
{
	bool bReleased = !vgui::input()->IsMouseDown( MOUSE_LEFT ) || !ASWInput()->EditModeActive();
	if ( !bReleased && gpGlobals->curtime < m_flNextUpdateTime )
		return;
	
	if ( !m_pDraggingWidget )
		return;

	if ( m_pDraggingWidget->GetEditableEntry()->m_Mode == EEM_TRANSLATE )
	{
		int x, y;
		vgui::input()->GetCursorPos( x, y );

		Vector vecDiff = vec3_origin;
		vecDiff.x = x - m_iStartCursorPos[0];
		vecDiff.y = y - m_iStartCursorPos[1];
		
		Vector vecClosest;
		CalcClosestPointOnLine( vecDiff, vec3_origin, m_vecStartScreenAxis, vecClosest );

		C_BaseEntity *pEnt = m_pDraggingWidget->GetEntity();
		
		float flPixelsMoved = vecClosest.Length();
		if ( vecClosest.Dot( m_vecStartScreenAxis ) < 0 )
		{
			flPixelsMoved = -flPixelsMoved;
		}
		float flControlLengthMoved = flPixelsMoved / m_vecStartScreenAxis.Length();
		Vector vecMoved = m_pDraggingWidget->GetTranslationAxis() * flControlLengthMoved * ASW_WIDGET_LENGTH;
		
		//Msg( "vecdiff %f %f : %f %f closest %f %f %f clm = %f sal = %f moved %f %f %f", vecDiff.x, vecDiff.y, m_vecStartScreenAxis.x,m_vecStartScreenAxis.y,
			//vecClosest.x, vecClosest.y, vecClosest.z,
			//flControlLengthMoved, m_vecScreenAxis.Length(),
			//VectorExpand( vecMoved ) );

		vecMoved += m_vecStartPos;
		engine->ClientCmd( VarArgs( "cl_moveent %d %f %f %f\n", pEnt->entindex(), vecMoved.x, vecMoved.y, vecMoved.z ) );

		m_flNextUpdateTime = gpGlobals->curtime + 0.04f;
	}
	else if ( m_pDraggingWidget->GetEditableEntry()->m_Mode == EEM_ROTATE )
	{
		int x, y;
		vgui::input()->GetCursorPos( x, y );

		Vector vecDiff = vec3_origin;
		vecDiff.x = x - m_iStartCursorPos[0];
		vecDiff.y = y - m_iStartCursorPos[1];

		float flAngleDiff = vecDiff.x + vecDiff.y;

		/*

		// calc new angle
		Vector diff;
		diff.x = x - m_pDraggingWidget->m_vecEntityScreenPos.x;
		diff.y = y - m_pDraggingWidget->m_vecEntityScreenPos.y;
		QAngle ang;
		VectorAngles( diff, ang );

		float flAngleDiff = ang[ YAW ] - m_flInitialAngleFromEntity;

		// figure out which side we're on
		Vector forward, side, up;
		AngleVectors( m_pDraggingWidget->GetEntity()->GetAbsAngles(), &forward, &side, &up );
		VPlane plane;
		if ( m_pDraggingWidget->GetWidgetType() == EWT_ROTATE_PITCH )
		{
			plane.Init( side, 0 );
		}
		else if ( m_pDraggingWidget->GetWidgetType() == EWT_ROTATE_YAW )
		{
			plane.Init( up, 0 );
		}
		else if ( m_pDraggingWidget->GetWidgetType() == EWT_ROTATE_ROLL )
		{
			plane.Init( forward, 0 );
		}
		C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
		Vector vecCameraDiff = m_pDraggingWidget->GetEntity()->GetAbsOrigin() - pPlayer->GetAbsOrigin();
		if ( plane.GetPointSideExact( vecCameraDiff ) == SIDE_BACK )
		{
			flAngleDiff = -flAngleDiff;
		}*/

		QAngle ang;
		ang[ PITCH ] = m_pDraggingWidget->GetWidgetType() == EWT_ROTATE_PITCH ? m_angInitialFacing[ PITCH ] + flAngleDiff : m_angInitialFacing[ PITCH ];
		ang[ YAW ] = m_pDraggingWidget->GetWidgetType() == EWT_ROTATE_YAW ? m_angInitialFacing[ YAW ] + flAngleDiff : m_angInitialFacing[ YAW ];
		ang[ ROLL ] = m_pDraggingWidget->GetWidgetType() == EWT_ROTATE_ROLL ? m_angInitialFacing[ ROLL ] + flAngleDiff : m_angInitialFacing[ ROLL ];
		engine->ClientCmd( VarArgs( "cl_rotateent %d %f %f %f\n", m_pDraggingWidget->GetEntity()->entindex(), ang.x, ang.y, ang.z ) );

		m_flNextUpdateTime = gpGlobals->curtime + 0.04f;
	}

	if ( bReleased )
	{
		FinishedDraggingWidget();
		return;
	}
}

void CASW_Edit_Entities_Panel::ClickedWidget( CASW_Entity_Widget_Panel *pWidget )
{
	if ( !pWidget || pWidget->GetWidgetType() != EWT_SELECT )
		return;

	CASW_Editable_Entry *pEntry = pWidget->GetEditableEntry();
	if ( m_pSelectedEditable == pEntry )
	{
		// switch mode
		pEntry->m_Mode = (Editable_Entry_Mode_t) ( EEM_ROTATE - pEntry->m_Mode );
		return;
	}

	if ( !pEntry->m_hEntity.Get() )
		return;

	if ( m_pSelectedEditable )
	{
		m_pSelectedEditable->OnLostSelection();
	}

	m_pSelectedEditable = pEntry;
	Msg( "Selected entity %d %s\n", pEntry->m_hEntity->entindex(), pEntry->m_hEntity->GetClassname() );

	m_pSelectedEditable->OnSelected();

	// tell the server we're editing this entity
	engine->ClientCmd( VarArgs( "cl_selectent %d\n", pEntry->m_hEntity->entindex() ) );
}