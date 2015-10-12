#include "cbase.h"
#include "c_asw_edit_entities.h"
#include "clientmode_asw.h"
#include "asw_edit_entities_panel.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_NETWORKCLASS_ALIASED( ASW_Edit_Entities, DT_ASW_Edit_Entities )

BEGIN_NETWORK_TABLE( C_ASW_Edit_Entities, DT_ASW_Edit_Entities )
	RecvPropArray( RecvPropString( RECVINFO( m_iszKeyNames[0]) ), m_iszKeyNames ),
	RecvPropArray( RecvPropString( RECVINFO( m_iszHumanNames[0]) ), m_iszHumanNames ),
	RecvPropArray( RecvPropString( RECVINFO( m_iszValues[0]) ), m_iszValues ),
	RecvPropEHandle( RECVINFO ( m_hSelectedEntity ) ),
END_NETWORK_TABLE()

C_ASW_Edit_Entities *g_pEditEntities = NULL;

C_ASW_Edit_Entities* EditEntities()
{
	return g_pEditEntities;
}

C_ASW_Edit_Entities::C_ASW_Edit_Entities()
{
	g_pEditEntities = this;
}

C_ASW_Edit_Entities::~C_ASW_Edit_Entities()
{
	if ( g_pEditEntities == this )
	{
		g_pEditEntities = NULL;
	}
}

const char* C_ASW_Edit_Entities::GetKeyName( int iIndex, bool bHumanReadable )
{
	if ( iIndex < 0 || iIndex >= ASW_MAX_EDIT_PROPERTIES )
		return "N/A";

	if ( bHumanReadable )
	{
		return m_iszHumanNames[ iIndex ];
	}
	return m_iszKeyNames[ iIndex ];
}

const char* C_ASW_Edit_Entities::GetValue( int iIndex )
{
	if ( iIndex < 0 || iIndex >= ASW_MAX_EDIT_PROPERTIES )
		return "N/A";

	return m_iszValues[ iIndex ];
}

void C_ASW_Edit_Entities::OnDataChanged( DataUpdateType_t updateType )
{
	BaseClass::OnDataChanged( updateType );

	if ( updateType == DATA_UPDATE_CREATED )
	{
		HACK_GETLOCALPLAYER_GUARD( "C_ASW_Edit_Entities::OnDataChanged" );
		new CASW_Edit_Entities_Panel( GetClientMode()->GetViewport(), "CASW_Edit_Entities_Panel" );
	}	
}