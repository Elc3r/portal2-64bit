#include "cbase.h"
#include <vgui/IInput.h>
#include "asw_input.h"
#include "input.h"
#include "asw_edit_control_panel.h"
#include "asw_entity_properties_panel.h"
#include "clientmode_asw.h"
#include "engine/IVDebugOverlay.h"
#include "vgui/ivgui.h"
#include <vgui_controls/Button.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

CASW_Edit_Control_Panel::CASW_Edit_Control_Panel( vgui::Panel *parent, const char *name ) : BaseClass( parent, name, false, false )
{
	SetProportional(false);
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile( "tilegen/tilegen_scheme.res", NULL );
	SetScheme(scheme);	

	SetMinimizeButtonVisible( false );
	SetCloseButtonVisible( false );
	SetMenuButtonVisible( false );
	//SetDeleteSelfOnClose(true);	
	SetSizeable( false );
	SetMoveable( false );
	SetTitle(" ", true );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( true );

	RequestFocus();
	SetVisible(true);
	SetEnabled(true);

	vgui::ivgui()->AddTickSignal( GetVPanel() );

	vgui::surface()->CreatePopup( GetVPanel(), false, false, false, false, false );

	m_pPropertiesPanel = new CASW_Entity_Properties_Panel( this, "EntityPropertiesPanel" );
	m_pSaveVMFButton = new vgui::Button( this, "SaveVMF", "Save VMF", this, "SaveVMF" );
	m_pSaveVMFButton->SetMouseInputEnabled( true );
}

CASW_Edit_Control_Panel::~CASW_Edit_Control_Panel()
{

}
void CASW_Edit_Control_Panel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );
}

void CASW_Edit_Control_Panel::PerformLayout()
{
	BaseClass::PerformLayout();

	SetBounds( 0, ScreenHeight() - 350, 400, 350 );

	m_pSaveVMFButton->SetBounds( 5, 325, 80, 20 );
	m_pPropertiesPanel->SetBounds( 0, 3, GetWide(), 300 );
}

void CASW_Edit_Control_Panel::OnTick()
{
	if ( ASWInput()->EditModeActive() && IsCursorOver() )
	{
		vgui::ipanel()->SetMouseInputEnabled( GetVPanel(), true );
		vgui::ipanel()->SetKeyBoardInputEnabled( GetVPanel(), true );
	}
	else
	{
		vgui::ipanel()->SetMouseInputEnabled( GetVPanel(), false );
		vgui::ipanel()->SetKeyBoardInputEnabled( GetVPanel(), false );
	}
}

void CASW_Edit_Control_Panel::OnMousePressed( vgui::MouseCode code )
{
	Msg( "Pressed frame!\n" );
}

void CASW_Edit_Control_Panel::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "SaveVMF" ) )
	{
		engine->ClientCmd( "asw_edit_entities_save" );
	}
}