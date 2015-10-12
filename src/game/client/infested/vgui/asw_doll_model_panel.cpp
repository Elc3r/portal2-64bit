#include "cbase.h"
#include <vgui/IVGui.h>
#include <vgui/IInput.h>
#include "asw_doll_model_panel.h"
#include "renderparm.h"
#include "c_asw_player.h"
#include "asw_marine_profile.h"
#include "asw_persistent_marines.h"
#include "asw_inventory_manager.h"
#include "controller_focus.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "asw_persistent_items.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

ConVar asw_doll_ambient( "asw_doll_ambient" , "35 35 60" , FCVAR_NONE );
ConVar asw_doll_keyLight( "asw_doll_keyLight" , "240 233 219" , FCVAR_NONE );
ConVar asw_doll_keyBoost( "asw_doll_keyBoost", "2", FCVAR_NONE );
ConVar asw_doll_rimLight( "asw_doll_rimLight" , "30 100 255" , FCVAR_NONE );
ConVar asw_doll_rimBoost( "asw_doll_rimBoost", "1", FCVAR_NONE );
ConVar asw_doll_model_yaw( "asw_doll_model_yaw", "0" );
ConVar asw_doll_rotate_speed( "asw_doll_rotate_speed", "1" );
ConVar asw_doll_fov( "asw_doll_fov", "20" );
extern ConVar asw_new_melee_model;
extern ConVar asw_hl_models;

CASW_Doll_Model_Panel::CASW_Doll_Model_Panel( vgui::Panel *parent, const char *name ) : CASW_Model_Panel( parent, name )
{
	m_szLastProfileName[0] = 0;
	m_iInventoryHash = -1;
	m_flDollYaw = asw_doll_model_yaw.GetFloat();
	m_bCameraSet = false;

}

CASW_Doll_Model_Panel::~CASW_Doll_Model_Panel()
{
		
}

void CASW_Doll_Model_Panel::Paint( void )
{

	BaseClass::Paint();


}

void CASW_Doll_Model_Panel::SetupLights()
{
	memset( &m_LightingState, 0, sizeof(MaterialLightingState_t) );
	for ( int i = 0; i < 6; ++i )
	{
		Color ambientColor = asw_doll_ambient.GetColor();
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
	Color keyColor = asw_doll_keyLight.GetColor();
	float f_keyBoost =	 asw_doll_keyBoost.GetFloat();
	m_LightingState.m_pLocalLightDesc[0].m_Color.Init( ( keyColor[0]/255.0f )* f_keyBoost  , ( keyColor[1]/255.0f )* f_keyBoost  , ( keyColor[2]/255.0f ) * f_keyBoost );
	m_LightToWorld[0] = lightMatrix;
	m_LightingState.m_pLocalLightDesc[0].m_Range=0.0;
	m_LightingState.m_pLocalLightDesc[0].m_Attenuation0 = 1.0;
	m_LightingState.m_pLocalLightDesc[0].m_Attenuation1 = 0;
	m_LightingState.m_pLocalLightDesc[0].m_Attenuation2 = 0;
	m_LightingState.m_pLocalLightDesc[0].RecalculateDerivedValues();

	// rim color 147,221,250
	GetAttachment( "attach_light_rim", rimLightMatrix );
	m_LightingState.m_pLocalLightDesc[1].m_Type = MATERIAL_LIGHT_SPOT;
	Color rimColor = asw_doll_rimLight.GetColor();
	float f_rimBoost =	 asw_doll_rimBoost.GetFloat();
	m_LightingState.m_pLocalLightDesc[1].m_Color.Init( ( rimColor[0]/255.0f ) * f_rimBoost , ( rimColor[1]/255.0f ) * f_rimBoost, ( rimColor[2]/255.0f )* f_rimBoost);
	m_LightToWorld[1] = rimLightMatrix;
	m_LightingState.m_pLocalLightDesc[1].m_Range=0.0;
	m_LightingState.m_pLocalLightDesc[1].m_Attenuation0 = .25;
	m_LightingState.m_pLocalLightDesc[1].m_Attenuation1 = 0;
	m_LightingState.m_pLocalLightDesc[1].m_Attenuation2 = 0;
	m_LightingState.m_pLocalLightDesc[1].RecalculateDerivedValues();

}

void CASW_Doll_Model_Panel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	// force update of fov/animations/etc.
	KeyValues *pKV = new KeyValues( "FaceModelPanel" );
	ApplySettings( pKV );
}

void CASW_Doll_Model_Panel::ApplySettings( KeyValues *inResourceData )
{
	// Override FOV and animations here, rather than including this data in every .res file that uses a face model panel
	inResourceData->SetInt( "fov", asw_doll_fov.GetInt() );
	inResourceData->SetBool( "start_framed", true );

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

	for ( int i = 0; i < m_PendingAttachments.Count(); i++ )
	{
		KeyValues *pAttachSubBlock = new KeyValues( "attached_model" );
		pAttachSubBlock->SetString( "modelname", m_PendingAttachments[i]->m_pszModelName );
		pAttachSubBlock->SetInt( "skin", m_PendingAttachments[i]->m_iSkin );
		pModelSubBlock->AddSubKey( pAttachSubBlock );
	}
	m_PendingAttachments.PurgeAndDeleteElements();

	pAnimSubBlock->SetString( "name", "IDLE" );
	pAnimSubBlock->SetString( "activity", "ACT_IDLE" );
	pAnimSubBlock->SetString( "default", "1" );

	BaseClass::ApplySettings( inResourceData );
}

void CASW_Doll_Model_Panel::OnThink()
{

	// set up the camera and model
	QAngle camAngRot = vec3_angle;
	Vector camVecPos = vec3_origin;

	// only get the attachment position once so the camera does not move with the animating model
    if ( !m_bCameraSet )
	{
		m_bCameraSet = GetAttachment( "camera", m_matCameraMatrix );
	}

	MatrixAngles( m_matCameraMatrix, camAngRot, camVecPos );	
	camAngRot[ROLL] -= 90;
	SetCameraPositionAndAngles( camVecPos, camAngRot );

	QAngle vecFacing;
	vecFacing[YAW] = m_flDollYaw;
	// always set these values to 0 
	vecFacing[PITCH] = 0;
	vecFacing[ROLL] = 0;
	SetModelAnglesAndPosition( vecFacing, vec3_origin );

	bool bMouseOverPanel = CControllerFocus::IsPanelReallyVisible( this ) && IsCursorOver();
	if ( vgui::input()->IsMouseDown( MOUSE_LEFT ) )
	{
		if ( !bMouseOverPanel )
		{
			m_bDiscardMousePress = true;
		}
	}
	else
	{
		m_bDiscardMousePress = false;
	}

	bool bMouseDown = ( bMouseOverPanel || m_bRotatingPanel )&& !m_bDiscardMousePress && vgui::input()->IsMouseDown( MOUSE_LEFT );

	if ( bMouseDown && !m_bRotatingPanel )
	{
		// started rotating
		int x, y;
		vgui::input()->GetCursorPos( x, y );
		m_iRotatingStartX = x;
		m_flRotatingStartYaw = m_flDollYaw;
		m_bRotatingPanel = true;
	}
	else if ( bMouseDown && m_bRotatingPanel )
	{
		int x, y;
		vgui::input()->GetCursorPos( x, y );

		int diff = x - m_iRotatingStartX;
		m_flDollYaw = m_flRotatingStartYaw + diff * asw_doll_rotate_speed.GetFloat();
	}
	else if ( !bMouseDown )
	{
		m_bRotatingPanel = false;
	}
}

extern CUtlSymbolTable g_ActivityModifiersTable;

void CASW_Doll_Model_Panel::AddActivityModifier( const char *szName )
{
	CUtlSymbol sym = g_ActivityModifiersTable.Find( szName );
	if ( !sym.IsValid() )
	{
		sym = g_ActivityModifiersTable.AddString( szName );
	}
	m_ActivityModifiers.AddToTail( sym );
}

void CASW_Doll_Model_Panel::InitFromProfile( CASW_Marine_Profile *pProfile )
{
	if ( !pProfile )
		return;

	CASW_Marine_Profile *pLocalProfile = ASWPersistentMarines()->GetCurrentPersistentMarine();
	CASW_MarineInventory *pInv = pLocalProfile ? ASWInventoryManager()->GetMarineInventory( pLocalProfile->GetPersistentMarineID() ) : NULL;
	if ( pLocalProfile && pLocalProfile == pProfile )
	{
		int iInventoryHash = 0;
		if ( pInv )
		{
			for ( int i = GetStartInventorySuitUpgradeSlot(); i <= GetEndInventorySuitUpgradeSlot(); i++ )
			{
				CScriptCreatedItem* pItem = pInv->GetItemBySlot( i );
				if ( pItem )
				{
					iInventoryHash += pItem->GetGlobalIndex();
				}
			}
			for ( int i = GetStartInventoryEquipSlot(); i <= GetStartInventoryEquipSlot(); i++ )
			{
				CScriptCreatedItem* pItem = pInv->GetItemBySlot( i );
				if ( pItem )
				{
					iInventoryHash += pItem->GetGlobalIndex();
				}
			}
		}
		bool bInventoryChanged = ( iInventoryHash != m_iInventoryHash );

		// see if the name has changed
		// TODO: Give each marine profile a globally unique ID number and check that to see if portrait has changed instead

		if ( !Q_stricmp( pProfile->GetShortName(), m_szLastProfileName ) && !bInventoryChanged )
			return;

		m_iInventoryHash = iInventoryHash;
	}
	else
	{
		// showing someone else's marine

		// see if the name has changed
		// TODO: Give each marine profile a globally unique ID number and check that to see if portrait has changed instead
		if ( !Q_stricmp( pProfile->GetShortName(), m_szLastProfileName ) )
			return;
	}
	
	InvalidateLayout( true, true );

	Q_snprintf( m_szLastProfileName, sizeof( m_szLastProfileName ), "%s", pProfile->GetShortName() );

	ClearMergeMDLs();
	// set the paper doll model based on the class
	if ( asw_hl_models.GetBool() )
	{
		switch ( pProfile->GetMarineClass() )
		{
		case MARINE_CLASS_NCO:
			SetMDL( "models/police.mdl"  );
			break;
		case MARINE_CLASS_SPECIAL_WEAPONS:
			SetMDL( "models/Combine_Soldier.mdl"  );
			break;
		case MARINE_CLASS_MEDIC:
			SetMDL( "models/Kleiner.mdl"  );
			break;
		case MARINE_CLASS_TECH:
			SetMDL( "models/alyx.mdl"  );
			break;
		}
	}
	else
	{
		switch ( pProfile->GetMarineClass() )
		{
		case MARINE_CLASS_NCO:
			if  ( asw_new_melee_model.GetInt() == 1 )
				SetMDL( "models/player/melee/melee.mdl"  );
			else
				SetMDL( "models/player/officer/officer.mdl"  );
			break;
		case MARINE_CLASS_SPECIAL_WEAPONS:
			SetMDL( "models/player/special_weapons/special_weapons.mdl"  );
			break;
		case MARINE_CLASS_MEDIC:
			SetMDL( "models/player/bio_weapons/bio_weapons.mdl"  );
			break;
		case MARINE_CLASS_TECH:
			SetMDL( "models/player/tech/tech.mdl"  );
			break;
		}
	}

	m_ActivityModifiers.Purge();
	AddActivityModifier( "Loadout" );
	if ( pInv )
	{
		CScriptCreatedItem* pItem = pInv->GetItemBySlot( GetStartInventoryEquipSlot() );
		if ( pItem )
		{
			CASW_WeaponInfo* pInfo = ASWEquipmentList()->GetWeaponDataFor( pItem->GetStaticData()->m_pszItemClassname );
			if ( pInfo )
			{
				AddActivityModifier( pInfo->szAnimationPrefix );
			}
		}
	}

	studiohdr_t *pStudioHdr = m_RootMDL.m_MDL.GetStudioHdr();
	if ( !pStudioHdr )
		return;

	CStudioHdr studioHdr( pStudioHdr, g_pMDLCache );
	int iSequence = studioHdr.SelectWeightedSequenceFromModifiers( ACT_IDLE, m_ActivityModifiers.Base(), m_ActivityModifiers.Count() );
	if ( iSequence < 0 || iSequence >= studioHdr.GetNumSeq() )
	{
		SetModelAnim( FindAnimByName( "idle" ) );
	}
	else
	{
		mstudioseqdesc_t &seqdesc = studioHdr.pSeqdesc( iSequence );
		SetModelAnim( seqdesc.pszLabel() );
	}

	// enable all bodygroups
	int iBodyGroups = GetNumBodyGroups();
	for ( int i = 0; i < iBodyGroups; i++ )
	{
		SetBodygroup( i, 0 );
	}

	if ( ASWPersistentMarines() )	// this assumes the doll panel is displaying the local marine
	{
		// look at all the attached gear		
		if ( pInv )
		{
			// go through suit slots
			for ( int i = GetStartInventorySuitUpgradeSlot(); i <= GetEndInventorySuitUpgradeSlot(); i++ )
			{
				CASWScriptCreatedItem* pItem = static_cast<CASWScriptCreatedItem*>( pInv->GetItemBySlot( i ) );
				if ( pItem )
				{
					SetMergeMDL( pItem->GetPlayerDisplayModel() );
					/*
					CASW_Pending_Doll_Attachment *pAttach = new CASW_Pending_Doll_Attachment();
					pAttach->m_pszModelName = pItem->GetPlayerDisplayModel();
					pAttach->m_iSkin = 0;//pItem->GetSkin( 0 );
					m_PendingAttachments.AddToTail( pAttach );
					*/

					for ( int k = 0; k < HIDDEN_BODYGROUPS_PER_ITEM; k++ )
					{
						const char *pszHiddenBodyGroup = pItem->GetHiddenBodyGroup( k );
						if ( pszHiddenBodyGroup )
						{
							int index = FindBodygroupByName( pszHiddenBodyGroup );
							if ( index >= 0 )
							{
								SetBodygroup( index, 1 );
							}
						}
					}
				}
			}
			for ( int i = GetStartInventoryEquipSlot(); i <= GetStartInventoryEquipSlot(); i++ )
			{
				CASWScriptCreatedItem* pItem = static_cast<CASWScriptCreatedItem*>( pInv->GetItemBySlot( i ) );
				if ( pItem )
				{
					SetMergeMDL( pItem->GetPlayerDisplayModel() );

					for ( int k = 0; k < HIDDEN_BODYGROUPS_PER_ITEM; k++ )
					{
						const char *pszHiddenBodyGroup = pItem->GetHiddenBodyGroup( k );
						if ( pszHiddenBodyGroup )
						{
							int index = FindBodygroupByName( pszHiddenBodyGroup );
							if ( index >= 0 )
							{
								SetBodygroup( index, 1 );
							}
						}
					}
				}
			}
		}
	}
}