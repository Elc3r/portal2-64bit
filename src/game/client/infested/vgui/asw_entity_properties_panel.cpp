#include "cbase.h"
#include <vgui/IInput.h>
#include "asw_entity_properties_panel.h"
#include "asw_edit_entities_panel.h"
#include "vguimatsurface/imatsystemsurface.h"
#include <vgui/ISurface.h>
#include "asw_input.h"
#include "vgui/ivgui.h"
#include "input.h"
#include "engine/IVDebugOverlay.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/TextEntry.h>
#include <vgui_controls/PanelListPanel.h>
#include "c_asw_edit_entities.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

//==========================================================================================================================

CASW_Property_Edit::CASW_Property_Edit( vgui::Panel *parent, const char *name, int iIndex ) : BaseClass( parent, name )
{
	m_pLabel = new vgui::Label( this, "KeyLabel", "" );
	m_pTextEntry = new vgui::TextEntry( this, "TextEntry" );
	m_pTextEntry->AddActionSignalTarget( this );

	m_bValidValue = false;
	m_iPropertyListIndex = iIndex;
	m_szLastValue[0] = 0;
}

CASW_Property_Edit::~CASW_Property_Edit()
{

}

void CASW_Property_Edit::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );
}

void CASW_Property_Edit::PerformLayout()
{
	BaseClass::PerformLayout();

	int iParentWide = GetParent()->GetWide();
	SetSize( iParentWide, 18 );
	m_pLabel->SetBounds( 0, 0, 150, 18 );
	m_pTextEntry->SetBounds( 150, 0, iParentWide - 158, 18 );
}

void CASW_Property_Edit::OnThink()
{
	UpdateLabels();
}

// pulls values from our entity and puts them into the text entry
void CASW_Property_Edit::UpdateLabels()
{
	if ( !EditEntities() )
		return;

	const char *szKey = EditEntities()->GetKeyName( m_iPropertyListIndex, true );
	m_pLabel->SetText( szKey );

	const char *szValue = EditEntities()->GetValue( m_iPropertyListIndex );
	if ( Q_stricmp( szValue, m_szLastValue ) )
	{
		m_pTextEntry->SetText( szValue );	
		m_bValidValue = Q_stricmp( EditEntities()->GetValue( m_iPropertyListIndex ), "N/A" ) != 0 ? true : false;
		Q_strncpy( m_szLastValue, szValue, ASW_MAX_EDIT_PROPERTY_LENGTH );

		// make sure our panel list repositions things (this is needed to fix bad layout when the panel is first shown - bug in PanelListPanel?)
		GetParent()->GetParent()->InvalidateLayout();
	}	

	bool bShow = ( Q_strlen( szKey ) > 0 );
	m_pLabel->SetVisible( bShow );
	m_pTextEntry->SetVisible( bShow );
	m_pTextEntry->SetEditable( bShow );
}

// when we change text, apply the value to our entity
void CASW_Property_Edit::TextEntryChanged(vgui::Panel* pTextEntry)
{
	if ( !m_bValidValue )
		return;

	C_BaseEntity *pEnt = EditEntities() ? EditEntities()->GetSelectedEntity() : NULL;

	if ( pEnt && pTextEntry == m_pTextEntry )
	{
		static char buffer[1024];
		m_pTextEntry->GetText( buffer, sizeof( buffer ) );
		if ( !Q_stricmp( buffer, "N/A" ) )
		{
			return;
		}
		engine->ClientCmd( VarArgs( "cl_editent %d %d \"%s\"\n", pEnt->entindex(), m_iPropertyListIndex, buffer ) );
	}
}

//==========================================================================================================================

CASW_Entity_Properties_Panel::CASW_Entity_Properties_Panel( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( true );

	m_pTitle = new vgui::Label( this, "PropertiesTitle", "Properties" );
	m_pPropertyList = new vgui::PanelListPanel( this, "PanelListPanel" );

	m_pPropertyList->SetMouseInputEnabled( true );
	m_pPropertyList->SetKeyBoardInputEnabled( true );

	for ( int i = 0; i < ASW_MAX_EDIT_PROPERTIES; i++ )
	{
		CASW_Property_Edit *pEdit = new CASW_Property_Edit( this, "PropertyEdit", i );
		pEdit->SetMouseInputEnabled( true );
		pEdit->SetKeyBoardInputEnabled( true );
		m_pPropertyList->AddItem( NULL, pEdit );
	}
}

CASW_Entity_Properties_Panel::~CASW_Entity_Properties_Panel()
{

}

void CASW_Entity_Properties_Panel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );
}

void CASW_Entity_Properties_Panel::PerformLayout()
{
	BaseClass::PerformLayout();

	m_pPropertyList->SetFirstColumnWidth( 0 );
	m_pPropertyList->SetVerticalBufferPixels( 0 );

	int title_high = 18;
	int iBorder = 3;
	m_pTitle->SetBounds( iBorder, 0, GetWide() - iBorder * 2, title_high );
	m_pPropertyList->SetBounds( iBorder, title_high, GetWide() - iBorder * 2, GetTall() - title_high );
}

C_BaseEntity* CASW_Entity_Properties_Panel::GetEntity()
{
	if ( !EditEntities() )
		return NULL;

	return EditEntities()->GetSelectedEntity();
}

void CASW_Entity_Properties_Panel::OnThink()
{
	if ( GetEntity() )
	{
		m_pTitle->SetText( VarArgs( "Properties: %s", GetEntity()->GetClassname() ) );
	}	
}