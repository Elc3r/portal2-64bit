#include "cbase.h"
#include "asw_portrait_model_panel.h"
#include "renderparm.h"
#include "c_asw_player.h"
#include "asw_marine_profile.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

ConVar asw_portrait_ambient( "asw_portrait_ambient" , "35 35 60" , FCVAR_NONE );
ConVar asw_portrait_keyLight( "asw_portrait_keyLight" , "240 233 219" , FCVAR_NONE );
ConVar asw_portrait_keyBoost( "asw_portrait_keyBoost", "2", FCVAR_NONE );
ConVar asw_portrait_rimLight( "asw_portrait_rimLight" ,  "30 100 255"  , FCVAR_NONE );
ConVar asw_portrait_rimBoost( "asw_portrait_rimBoost", "1", FCVAR_NONE );


extern ConVar asw_portrait_3D_face;

CASW_Portrait_Model_Panel::CASW_Portrait_Model_Panel( vgui::Panel *parent, const char *name ) : CASW_Model_Panel( parent, name )
{
	m_szLastProfileName[0] = 0;
}

CASW_Portrait_Model_Panel::~CASW_Portrait_Model_Panel()
{

}

void CASW_Portrait_Model_Panel::Paint( void )
{
	if ( asw_portrait_3D_face.GetBool() )
	{
		BaseClass::Paint();
	}
}

void CASW_Portrait_Model_Panel::SetupLights()
{
	memset( &m_LightingState, 0, sizeof(MaterialLightingState_t) );
	for ( int i = 0; i < 6; ++i )
	{
		Color ambientColor = asw_portrait_ambient.GetColor();
		m_LightingState.m_vecAmbientCube[i].Init( ambientColor[0]/255.0f  , ambientColor[1]/255.0f , ambientColor[2]/255.0f );
	}

	// set up the lighting
	// main light color 230, 223, 194
	QAngle angDir = vec3_angle;
	Vector vecPos = vec3_origin;
	matrix3x4_t lightMatrix;
	matrix3x4_t rimLightMatrix;

	GetAttachment( "attach_light", lightMatrix );
	m_LightingState.m_nLocalLightCount = 2;
	m_LightingState.m_pLocalLightDesc[0].m_Type = MATERIAL_LIGHT_SPOT;
	Color keyColor = asw_portrait_keyLight.GetColor();
	float f_keyBoost =	 asw_portrait_keyBoost.GetFloat();
	m_LightingState.m_pLocalLightDesc[0].m_Color.Init( ( keyColor[0]/255.0f )* f_keyBoost  , ( keyColor[1]/255.0f )* f_keyBoost  , ( keyColor[2]/255.0f ) * f_keyBoost );
	m_LightToWorld[0] = lightMatrix;
	m_LightingState.m_pLocalLightDesc[0].m_Attenuation0 = 1.0;
	m_LightingState.m_pLocalLightDesc[0].m_Attenuation1 = 0;
	m_LightingState.m_pLocalLightDesc[0].m_Attenuation2 = 0;
	m_LightingState.m_pLocalLightDesc[0].RecalculateDerivedValues();

	// rim color 147,221,250
	GetAttachment( "attach_light_rim", rimLightMatrix );
	m_LightingState.m_pLocalLightDesc[1].m_Type = MATERIAL_LIGHT_SPOT;
	Color rimColor = asw_portrait_rimLight.GetColor();
	float f_rimBoost =	 asw_portrait_rimBoost.GetFloat();
	m_LightingState.m_pLocalLightDesc[1].m_Color.Init( ( rimColor[0]/255.0f ) * f_rimBoost , ( rimColor[1]/255.0f ) * f_rimBoost, ( rimColor[2]/255.0f )* f_rimBoost);
	m_LightToWorld[1] = rimLightMatrix;
	m_LightingState.m_pLocalLightDesc[1].m_Attenuation0 = .25;
	m_LightingState.m_pLocalLightDesc[1].m_Attenuation1 = 0;
	m_LightingState.m_pLocalLightDesc[1].m_Attenuation2 = 0;
	m_LightingState.m_pLocalLightDesc[1].RecalculateDerivedValues();
}

void CASW_Portrait_Model_Panel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	// force update of fov/animations/etc.
	KeyValues *pKV = new KeyValues( "FaceModelPanel" );
	ApplySettings( pKV );
}

void CASW_Portrait_Model_Panel::ApplySettings( KeyValues *inResourceData )
{
	// Override FOV and animations here, rather than including this data in every .res file that uses a face model panel
	inResourceData->SetInt( "fov", 10 );

	KeyValues *pModelSubBlock = inResourceData->FindKey( "model" );
	if ( !pModelSubBlock )
	{
		pModelSubBlock = new KeyValues( "model" );
		inResourceData->AddSubKey( pModelSubBlock );
	}

	KeyValues *pAnimSubBlock = inResourceData->FindKey( "animation" );
	if ( !pAnimSubBlock )
	{
		pAnimSubBlock = new KeyValues( "animation" );
		pModelSubBlock->AddSubKey( pAnimSubBlock );
	}

	pAnimSubBlock->SetString( "name", "IDLE" );
	pAnimSubBlock->SetString( "activity", "ACT_IDLE" );
	pAnimSubBlock->SetString( "default", "1" );

	BaseClass::ApplySettings( inResourceData );
}

void CASW_Portrait_Model_Panel::OnThink()
{
	QAngle angRot = vec3_angle;
	Vector vecPos = vec3_origin;
	matrix3x4_t cameraMatrix;

	GetAttachment( "camera_portrait", cameraMatrix );

	MatrixAngles( cameraMatrix, angRot, vecPos );		
	angRot[ROLL] -= 90;
	SetCameraPositionAndAngles( vecPos, angRot );
	SetModelAnglesAndPosition( vec3_angle, vec3_origin );


};

void CASW_Portrait_Model_Panel::InitFromProfile( CASW_Marine_Profile *pProfile )
{
	if ( !pProfile )
		return;

	// see if the name has changed
	// TODO: Give each marine profile a globally unique ID number and check that to see if portrait has changed instead
	if ( !Q_stricmp( pProfile->GetShortName(), m_szLastProfileName ) )
		return;

	InvalidateLayout( true, true );

	Q_snprintf( m_szLastProfileName, sizeof( m_szLastProfileName ), "%s", pProfile->GetShortName() );

	SetMDL( pProfile->GetHeadModel() );

	// select an ACT_IDLE animation, if it isn't there use "idle"
	studiohdr_t *pStudioHdr = m_RootMDL.m_MDL.GetStudioHdr();
	if ( !pStudioHdr )
		return;
	CStudioHdr studioHdr( pStudioHdr, g_pMDLCache );
	int iSequence = studioHdr.SelectWeightedSequence( ACT_IDLE, 0 );
	if ( iSequence < 0 || iSequence >= studioHdr.GetNumSeq() )
	{
		SetModelAnim( FindAnimByName( "idle" ) );
	}
	else
	{
		mstudioseqdesc_t &seqdesc = studioHdr.pSeqdesc( iSequence );
		SetModelAnim( seqdesc.pszLabel() );
	}

}