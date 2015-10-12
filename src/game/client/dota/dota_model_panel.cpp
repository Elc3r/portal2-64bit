#include "cbase.h"
#include "dota_model_panel.h"
#include "renderparm.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

DECLARE_BUILD_FACTORY( CDOTA_Model_Panel );

CDOTA_Model_Panel::CDOTA_Model_Panel( vgui::Panel *parent, const char *name ) : CBaseModelPanel( parent, name )
{

}

CDOTA_Model_Panel::~CDOTA_Model_Panel()
{

}


void CDOTA_Model_Panel::ApplySettings( KeyValues *inResourceData )
{
	BaseClass::ApplySettings( inResourceData );

	for ( KeyValues *pData = inResourceData->GetFirstSubKey() ; pData != NULL ; pData = pData->GetNextKey() )
	{
		if ( !Q_stricmp( pData->GetName(), "model" ) )
		{
			SetMDL( ReadAndAllocStringValue( pData, "modelname" ) );
		}
	}
}

void CDOTA_Model_Panel::SetModel( const char *pModel, float distance )
{
	SetMDL( pModel );

	// Expand this later
	SetModelAnglesAndPosition( QAngle( 0, 65, 0 ), Vector( 0, 0, 0 ) );
	//LookAt( Vector( 0, 0, 120 ), 50 );

	Vector vCenter;
	float flRadius;
	GetBoundingSphere( vCenter, flRadius );

	LookAt( Vector( 0, 0, flRadius * 0.70 ), distance );
}
