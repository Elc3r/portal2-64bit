//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=============================================================================//

#include "cbase.h"
#include "c_dota_player.h"
#include "c_basetempentity.h"
#include <vgui_controls/Panel.h>
#include <vgui/IInput.h>
#include <vgui/isurface.h>
#include <vgui/ILocalize.h>
#include <vgui/IScheme.h>
#include "dota_in_main.h"
#include "igamemovement.h"
#include "in_buttons.h"
#include "prediction.h"
#include "clientmode_dota.h"
#include "c_dota_npc_base.h"
#include "c_dota_base_ability.h"
#include "c_dota_tree.h"
#include "dota_minimap.h"
#include "dota_gamerules.h"
#include "ienginevgui.h"
#include "engine/IEngineSound.h"
#include "c_dota_item.h"
#include "dota_camera.h"
#include "iefx.h"
#include "dlight.h"

#if defined( CDOTAPlayer )
	#undef CDOTAPlayer
#endif

extern ConVar cl_sidespeed;
extern CMoveData *g_pMoveData;

using namespace vgui;

ConVar dota_unit_multiple_selection( "dota_unit_multiple_selection", "0" );

vgui::HCursor g_DOTACursor[DOTA_CURSOR_LAST];

void CAM_CenterHero( const CCommand &args );

static void RecvProxy_AssignedHero( const CRecvProxyData *pData, void *pStruct, void *pOut )
{
	// Chain through to the default recieve proxy ...
	RecvProxy_IntToEHandle( pData, pStruct, pOut );

	C_DOTAPlayer *pPlayer = ((C_DOTAPlayer*)pStruct);

	if ( C_DOTAPlayer::GetLocalDOTAPlayer() == pPlayer )
	{
		C_DOTAPlayer::GetLocalDOTAPlayer()->m_bCenterOnHero = true;
	}
}

BEGIN_RECV_TABLE_NOBASE( C_DOTAPlayer, DT_DOTALocalPlayerExclusive )
	RecvPropVector( RECVINFO( m_vecStartingPosition ) ),
	RecvPropEHandle( RECVINFO( m_hAssignedHero ), RecvProxy_AssignedHero ),
	RecvPropInt( RECVINFO( m_iGoldPurse ) ),
END_RECV_TABLE()


IMPLEMENT_CLIENTCLASS_DT( C_DOTAPlayer, DT_DOTAPlayer, CDOTAPlayer )
	RecvPropDataTable( "dotaplayerlocaldata", 0, 0, &REFERENCE_RECV_TABLE(DT_DOTALocalPlayerExclusive) ),
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_DOTAPlayer )
	DEFINE_FIELD( m_iMinimapMove, FIELD_BOOLEAN ),
END_PREDICTION_DATA()

C_DOTAPlayer::C_DOTAPlayer()
{
	m_iMinimapMove = 0;
	m_ActiveClickBehavior = DOTA_CLICK_BEHAVIOR_NONE;
	m_hActiveAbility = NULL;

	m_flCenterTime = gpGlobals->curtime;

	m_nSelectedUnits.RemoveAll();

	m_bCenterOnHero = false;
	m_hAssignedHero = NULL;

	m_iConfirmationIndex = -1;
}

C_DOTAPlayer::~C_DOTAPlayer()
{

}

void MsgFunc_AddUnitToSelection( bf_read &msg ) 
{
	int iUnitIndex = msg.ReadShort();

	if ( C_DOTAPlayer::GetLocalDOTAPlayer() )
	{
		C_DOTAPlayer::GetLocalDOTAPlayer()->SelectUnit( iUnitIndex, true );
	}
}

C_DOTAPlayer* C_DOTAPlayer::GetLocalDOTAPlayer()
{
	return ToDOTAPlayer( C_BasePlayer::GetLocalPlayer() );
}

const QAngle& C_DOTAPlayer::GetRenderAngles()
{
	return vec3_angle;
}


void C_DOTAPlayer::UpdateClientSideAnimation()
{
	BaseClass::UpdateClientSideAnimation();
}


void C_DOTAPlayer::PostDataUpdate( DataUpdateType_t updateType )
{
	// C_BaseEntity assumes we're networking the entity's angles, so pretend that it
	// networked the same value we already have.
	SetNetworkAngles( GetLocalAngles() );

	if ( GetSelectedUnit( 0 ) == NULL )
	{
		if ( GetAssignedHero() )
		{
			SelectUnit( GetAssignedHero()->entindex(), false );
		}
	}
	
	BaseClass::PostDataUpdate( updateType );
}

void C_DOTAPlayer::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );

	if ( type == DATA_UPDATE_CREATED )
	{
		SetNextClientThink( CLIENT_THINK_ALWAYS );
	}

	UpdateVisibility();

	if ( m_bCenterOnHero )
	{
		if ( GetAssignedHero() )
		{
			SelectUnit( GetAssignedHero()->entindex(), false );

			CCommand args;
			args.Tokenize( "hero reset");
			CAM_CenterHero( args );

			m_bCenterOnHero = false;
		}
	}
}


clickbehavior_t g_ClickBehaviors[DOTA_CLICK_BEHAVIOR_LAST] =
{
	{ vgui::dc_blank, MOUSE_RIGHT, },
	{ vgui::dc_blank, MOUSE_LEFT, },
	{ vgui::dc_blank, MOUSE_LEFT, },
};

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
vgui::HCursor C_DOTAPlayer::GetValidCursor( void )
{
	bool bFriendly = false;
	bool bUnit = false;

	if ( DOTAInput()->GetCrosshairEntity() != NULL )
	{
		IClientEntity *pClientEntity = DOTAInput()->GetCrosshairEntity();

		C_BaseEntity *pEntity = pClientEntity ? pClientEntity->GetBaseEntity() : NULL;

		bUnit = true;

		if ( pEntity )
		{
			bFriendly = pEntity->InSameTeam( this );
		}
	}

 	if ( GetClickBehaviors() == DOTA_CLICK_BEHAVIOR_ATTACK )
 	{
		if ( bUnit == false )
		{
			return g_DOTACursor[DOTA_CURSOR_ACTION_ATTACK];
		}
		else
		{
			if ( bFriendly == false )
			{
				return g_DOTACursor[DOTA_CURSOR_ACTION_ATTACK_HOSTILE];
			}
			else
			{
				return g_DOTACursor[DOTA_CURSOR_ACTION_ATTACK_FRIENDLY];
			}

		}
	}
 	else if ( GetClickBehaviors() == DOTA_CLICK_BEHAVIOR_CAST || GetClickBehaviors() == DOTA_CLICK_BEHAVIOR_DROP_ITEM )
	{
		if ( bUnit == false )
		{
			return g_DOTACursor[DOTA_CURSOR_ACTION_CAST];
		}
		else
		{
			if ( bFriendly == false )
			{
				return g_DOTACursor[DOTA_CURSOR_ACTION_CAST_HOSTILE];
			}
			else
			{
				return g_DOTACursor[DOTA_CURSOR_ACTION_CAST_FRIENDLY];
			}

		}
	}
 	else
	{
		if ( bUnit == false )
		{
			return g_DOTACursor[DOTA_CURSOR_IDLE];
		}
		else
		{
			if ( bFriendly == false )
			{
				return g_DOTACursor[DOTA_CURSOR_IDLE_HOSTILE];
			}
			else
			{
				return g_DOTACursor[DOTA_CURSOR_IDLE_FRIENDLY];
			}

		}
	}

	return g_DOTACursor[DOTA_CURSOR_IDLE];
}
	
	

void C_DOTAPlayer::SetClickBehavior( CLICK_BEHAVIORS ClickBehavior )
{
	m_ActiveClickBehavior = ClickBehavior;

	if ( GetClientMode() && GetClientMode()->GetViewport() )
	{
		vgui::input()->SetCursorOveride( GetValidCursor() );
	}

	if ( m_ActiveClickBehavior == DOTA_CLICK_BEHAVIOR_NONE )
	{
		engine->ClientCmd_Unrestricted( "gameui_allowescapetoshow\n" );
	}
	else
	{
		engine->ClientCmd_Unrestricted( "gameui_preventescapetoshow\n" );
	}

	if ( m_ActiveClickBehavior == DOTA_CLICK_BEHAVIOR_ATTACK )
	{
		PlayUISound( "General.SelectAction" );
	}
}

bool CheckClickBehavior( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	if ( keynum == KEY_ESCAPE )
	{
		if ( C_DOTAPlayer::GetLocalDOTAPlayer() && C_DOTAPlayer::GetLocalDOTAPlayer()->GetClickBehaviors() != DOTA_CLICK_BEHAVIOR_NONE )
		{
			C_DOTAPlayer::GetLocalDOTAPlayer()->SetClickBehavior( DOTA_CLICK_BEHAVIOR_NONE );
			C_DOTAPlayer::GetLocalDOTAPlayer()->SetActiveAbility( NULL );

			PlayUISound( "General.Cancel" );
			return true;
		}
	}

	return false;
}

int C_DOTAPlayer::GetNumSelectedUnits()
{
	return m_nSelectedUnits.Count();
}

CBaseEntity *C_DOTAPlayer::GetSelectedUnit( int iPosition )
{
	if ( m_nSelectedUnits.Count() == 0 )
		return NULL;

	return ClientEntityList().GetEnt( m_nSelectedUnits[iPosition] );
}

int C_DOTAPlayer::GetSelectedUnitEntIndex( int iPosition )
{
	if ( m_nSelectedUnits.Count() == 0 )
		return 0;

	return m_nSelectedUnits[iPosition];
}


bool C_DOTAPlayer::IsUnitSelected( int entindex )
{
	return m_nSelectedUnits.Find( entindex ) != m_nSelectedUnits.InvalidIndex();
}

void C_DOTAPlayer::DeselectUnit( int entindex )
{
	m_nSelectedUnits.FindAndRemove( entindex );

	IGameEvent *pEvent = gameeventmanager->CreateEvent( "dota_player_update_selected_unit" );
	if ( pEvent )
	{
		gameeventmanager->FireEventClientSide( pEvent );
	}
}

void C_DOTAPlayer::SelectUnit( int entindex, bool bAddToGroup )
{
	if ( entindex > 0 )
	{
		if ( bAddToGroup == false )
		{
			m_nSelectedUnits.RemoveAll();
			m_nSelectedUnits.AddToTail( entindex );
		}
		else if ( IsUnitSelected( entindex ) == false )
		{
			m_nSelectedUnits.AddToTail( entindex );
		}
	}

	IGameEvent *pEvent = gameeventmanager->CreateEvent( "dota_player_update_selected_unit" );
	if ( pEvent )
	{
		gameeventmanager->FireEventClientSide( pEvent );
	}
}

bool IsSingleUnitOrder( int iOrderType )
{
	return ( iOrderType == DOTA_UNIT_ORDER_CAST_POSITION || 
			iOrderType == DOTA_UNIT_ORDER_CAST_TARGET || 
			iOrderType == DOTA_UNIT_ORDER_CAST_NO_TARGET || 
			iOrderType == DOTA_UNIT_ORDER_TRAIN_ABILITY  || 
			iOrderType == DOTA_UNIT_ORDER_DROP_ITEM ||
			iOrderType == DOTA_UNIT_ORDER_PICKUP_ITEM ||
			iOrderType == DOTA_UNIT_ORDER_SELL_ITEM || 
			iOrderType == DOTA_UNIT_ORDER_MOVE_ITEM );
}


//-----------------------------------------------------------------------------
// Purpose: Packs up an order to be sent via the player's usercmd
//-----------------------------------------------------------------------------
void C_DOTAPlayer::PrepareUnitOrders( int iOrderType, int iOrderTarget, Vector vOrderPosition, int iAbilityIndex, bool bCurrentUnitOnly )
{
	m_unitorders.Reset();

	// Only the first unit in our unit selection list gets to cast an ability
	if ( IsSingleUnitOrder( iOrderType ) || bCurrentUnitOnly )
	{
		m_unitorders.m_nUnits.AddToHead( m_nSelectedUnits[0] );
	}
	else
	{
		m_unitorders.m_nUnits = m_nSelectedUnits;
	}

	PrepareUnitOrdersBase( iOrderType, iOrderTarget, vOrderPosition, iAbilityIndex );
}

static bool g_bInvalidOrderSuccess = false;
void C_DOTAPlayer::PrepareUnitInvalidOrders( int iUnitID, int iOrderType, int iOrderTarget, Vector vOrderPosition, int iAbilityIndex )
{
	g_bInvalidOrderSuccess = true;
	Msg( "Success." );

	m_unitorders.Reset();

	m_unitorders.m_nUnits.AddToHead( iUnitID );

	PrepareUnitOrdersBase( iOrderType, iOrderTarget, vOrderPosition, iAbilityIndex );
}

void C_DOTAPlayer::PrepareUnitOrdersBase( int iOrderType, int iOrderTarget, Vector vOrderPosition, int iAbilityIndex )
{
	m_unitorders.m_nOrderSequenceNumber++;
	m_unitorders.m_nOrderType = iOrderType;
	m_unitorders.m_nTargetIndex = iOrderTarget;
	m_unitorders.m_vPosition = vOrderPosition;
	m_unitorders.m_nAbilityIndex = iAbilityIndex;

	ConfirmOrder();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void C_DOTAPlayer::ConfirmOrder( void )
{
	if ( m_nSelectedUnits.Count() == 0 || !m_nSelectedUnits[0] )
		return;

	if ( enginesound->IsSoundStillPlaying( m_iConfirmationIndex ) == false )
	{
		C_DOTA_BaseNPC *pNPC = ToDOTABaseNPC( ClientEntityList().GetEnt( m_nSelectedUnits[0] ) );

		if ( pNPC )
		{
			const char *pSound = VarArgs( "%s.Confirmation", pNPC->GetSoundSet() );
			PlayUISound( pSound );

			m_iConfirmationIndex = enginesound->GetGuidForLastSoundEmitted();
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Handles behavior when mouse clicks occur when the cast behavior is active.
//-----------------------------------------------------------------------------
bool C_DOTAPlayer::ProcessCastClick( vgui::MouseCode code, bool bMiniMap )
{
	C_DOTA_BaseNPC *pControlledUnit = ToDOTABaseNPC( GetLocalPlayerSelectedUnit() );

	if ( m_hActiveAbility == NULL || code == MOUSE_RIGHT || pControlledUnit == NULL || pControlledUnit->IsControllableByPlayer( entindex() ) == false )
	{
		SetClickBehavior( DOTA_CLICK_BEHAVIOR_NONE );
		return false;
	}

	if ( code == MOUSE_MIDDLE )
		return false;

	C_DOTABaseAbility *pAbility = dynamic_cast<C_DOTABaseAbility*>( GetActiveAbility() ); 

	DOTAInput()->CalculateMouse3DPosition( pAbility->GetUnitTargetType() );

	EHANDLE entity = DOTAInput()->GetCrosshairEntity();

	if ( bMiniMap )
	{
		entity = NULL;
	}

	Vector vVector = Vector( DOTAInput()->GetCrosshairTracePos().x, DOTAInput()->GetCrosshairTracePos().y, DOTAInput()->GetCrosshairTracePos().z );

	if ( bMiniMap )
	{
		vVector =  Vector( DOTAInput()->GetMiniMapMovePos().x, DOTAInput()->GetMiniMapMovePos().y, DOTAInput()->GetMiniMapMovePos().z );
	}


	if ( pAbility )
	{
		if ( pAbility->GetCaster() != pControlledUnit )
		{
			SetClickBehavior( DOTA_CLICK_BEHAVIOR_NONE );
			return false;
		}

		const bool bCanCastOnGround = ( pAbility->GetBehavior() & ( DOTA_ABILITY_BEHAVIOR_POINT | DOTA_ABILITY_BEHAVIOR_AOE ) ) != 0;

		//First check if the cursor has a target
		if ( entity == NULL )
		{
			//BAIL: Don't have a target and this ability requires one.
			if ( pAbility->GetBehavior() & DOTA_ABILITY_BEHAVIOR_UNIT_TARGET && !bCanCastOnGround )
				return true;

			//SUCCESS: Don't have a target but it doesn't matter since ability can be cast on the ground.
			if ( bCanCastOnGround )
			{
				PrepareUnitOrders( DOTA_UNIT_ORDER_CAST_POSITION, 0, vVector, pAbility->entindex() );
				return true;
			}
		}
		//Do have an entity
		else
		{
			//SUCCESS: I need a target to work, so let's do THIS!
			if ( pAbility->GetBehavior() & DOTA_ABILITY_BEHAVIOR_UNIT_TARGET )
			{
				C_DOTA_BaseNPC *pNPC = ToDOTABaseNPC( entity );

				if ( pNPC == NULL )
				{
					C_BaseEntity *pEnt = entity;
					C_DOTA_Tree *pTree = dynamic_cast< C_DOTA_Tree *>( pEnt );
					if ( pTree)
					{
						PrepareUnitOrders( DOTA_UNIT_ORDER_CAST_TARGET, pTree->GetBinaryID(), vec3_origin, pAbility->entindex() );
						return true;
					}
				}
				else
				{
					//BAIL: Unit can't be casted on
					if ( pNPC->InState( MODIFIER_STATE_MAGIC_IMMUNE ) )
						return false;

					PrepareUnitOrders( DOTA_UNIT_ORDER_CAST_TARGET, entity->entindex(), vec3_origin, pAbility->entindex() );

					bool bSameTeam = ( pNPC->GetTeamNumber() == GetTeamNumber() );
					CreateSelectEffect( pNPC, bSameTeam ? Vector( 0, 255, 0 ) : Vector( 255, 0, 0 ) );

					return true;
				}
			}

			//SUCCESS: If I'm not required to have a target but I can click on the ground then just go ahead and do so.
			if ( bCanCastOnGround )
			{
				PrepareUnitOrders( DOTA_UNIT_ORDER_CAST_POSITION, 0, vVector, pAbility->entindex() );
				return true;
			}
		}
	}

	return false;
}

bool C_DOTAPlayer::ProcessItemSell()
{
	PrepareUnitOrders( DOTA_UNIT_ORDER_SELL_ITEM, 0, DOTAInput()->GetCrosshairTracePos(), m_hActiveAbility->entindex() );

	return true;
}

bool C_DOTAPlayer::ProcessItemDrop( vgui::MouseCode code )
{
	C_DOTA_BaseNPC *pControlledUnit = ToDOTABaseNPC( GetLocalPlayerSelectedUnit() );

	if ( m_hActiveAbility == NULL || code == MOUSE_RIGHT || pControlledUnit == NULL || pControlledUnit->IsControllableByPlayer( entindex() ) == false )
	{
		SetClickBehavior( DOTA_CLICK_BEHAVIOR_NONE );
		return false;
	}

	if ( code == MOUSE_MIDDLE )
		return false;

	DOTAInput()->CalculateMouse3DPosition( DOTA_UNIT_TARGET_FRIENDLY );

	PrepareUnitOrders( DOTA_UNIT_ORDER_DROP_ITEM, 0, DOTAInput()->GetCrosshairTracePos(), m_hActiveAbility->entindex() );

	return true;
}


void C_DOTAPlayer::CreateSelectEffect( C_DOTA_BaseNPC *pSelectedNPC, const Vector& vColor )
{
	if ( m_hSelectEffect )
	{
		m_hSelectEffect->StopEmission( false, true, true, true );
	}
	
	m_hSelectEffect = ParticleProp()->Create( "clicked_unit_select", PATTACH_CUSTOMORIGIN, -1 );
	
	ParticleProp()->AddControlPoint( m_hSelectEffect, 0, pSelectedNPC, PATTACH_ABSORIGIN_FOLLOW );
	
	m_hSelectEffect->SetControlPoint( 1, vColor );

	Vector mins, maxs;
	modelinfo->GetModelBounds( pSelectedNPC->GetModel(), mins, maxs );
	const float flRadius = ( maxs.x - mins.x ) * 0.7f;

	m_hSelectEffect->SetControlPoint( 2, Vector( flRadius, 0, 0 ) );
}

void C_DOTAPlayer::CreateClickEffect( const Vector& vPosition, const Vector& vColor )
{
	if ( m_hClickEffect )
	{
		m_hClickEffect->StopEmission( false, false, true, true );
	}

	m_hClickEffect = ParticleProp()->Create( "clicked_basemove", PATTACH_CUSTOMORIGIN, -1 );
	m_hClickEffect->SetControlPoint( 0, vPosition );
	m_hClickEffect->SetControlPoint( 1, vColor );
}


//-----------------------------------------------------------------------------
// Purpose: Handles behavior when mouse clicks occur
// I was going to make this use a more elegant system but there's no point
// There's just so few things that happen whenever a user clicks...
//-----------------------------------------------------------------------------
void C_DOTAPlayer::ProcessMouseClick( vgui::MouseCode code, bool bMiniMap )
{
	C_DOTA_BaseNPC *pControlledUnit = ToDOTABaseNPC( GetLocalPlayerSelectedUnit() );

	if ( pControlledUnit && pControlledUnit->IsControllableByPlayer( entindex() ) == false )
	{
		SetClickBehavior( DOTA_CLICK_BEHAVIOR_NONE );
		return;
	}

	if ( m_ActiveClickBehavior == DOTA_CLICK_BEHAVIOR_CAST )
	{
		if ( ProcessCastClick( code, bMiniMap ) == true )
		{
			SetClickBehavior( DOTA_CLICK_BEHAVIOR_NONE );
			return;
		}
	}

	if ( m_ActiveClickBehavior == DOTA_CLICK_BEHAVIOR_DROP_ITEM )
	{
		if ( ProcessItemDrop( code ) == true )
		{
			SetClickBehavior( DOTA_CLICK_BEHAVIOR_NONE );
			return;
		}
	}

	bool bIsCtrlDown = vgui::input()->IsKeyDown( KEY_LCONTROL ) || vgui::input()->IsKeyDown( KEY_RCONTROL );
	
	//LEFT CLICK BEHAVIORS
	if ( code == MOUSE_LEFT )
	{
		DOTAInput()->CalculateMouse3DPosition();

		EHANDLE entity = DOTAInput()->GetCrosshairEntity();

		if ( bMiniMap )
		{
			entity = NULL;
		}

		Vector vVector = Vector( DOTAInput()->GetCrosshairTracePos().x, DOTAInput()->GetCrosshairTracePos().y, DOTAInput()->GetCrosshairTracePos().z );

		if ( bMiniMap )
		{
			vVector =  Vector( DOTAInput()->GetMiniMapMovePos().x, DOTAInput()->GetMiniMapMovePos().y, DOTAInput()->GetMiniMapMovePos().z );
		}

		//I'm in the attack behavior
		if ( m_ActiveClickBehavior == DOTA_CLICK_BEHAVIOR_ATTACK )
		{
			bool bFoundUnitToAttack = false;

			//I have a target under my crosshair
			if ( entity != NULL )
			{
				C_BaseEntity *pEnt = entity;
				C_DOTA_BaseNPC *pNPC = ToDOTABaseNPC( pEnt );
				if ( pNPC && !pNPC->InState( MODIFIER_STATE_INVULNERABLE ) )
				{
					const bool bDifferentTeam = !pNPC->InSameTeam( this );

					if ( bDifferentTeam || // Attack units on another team
						( !pNPC->IsHero() && pNPC->HealthFraction() <= 0.5f ) ) // Attack same-team non-hero units below half health (for denying)
					{
						//tell my controlled unit to attack my target
						PrepareUnitOrders( DOTA_UNIT_ORDER_ATTACK_TARGET, entity->entindex(), vec3_origin, 0, bIsCtrlDown );

						CreateSelectEffect( pNPC, bDifferentTeam ? Vector( 255, 0, 0 ) : Vector( 255, 255, 0 ) );

						SetClickBehavior( DOTA_CLICK_BEHAVIOR_NONE );

						bFoundUnitToAttack = true;
					}
				}
			}
			
			if ( !bFoundUnitToAttack )
			{
				if ( entity != NULL ) // Click through any unit which has been rejected
				{
					DOTAInput()->CalculateMouse3DPosition( DOTA_UNIT_TARGET_NONE );
					vVector = Vector( DOTAInput()->GetCrosshairTracePos().x, DOTAInput()->GetCrosshairTracePos().y, DOTAInput()->GetCrosshairTracePos().z );
				}

				PrepareUnitOrders( DOTA_UNIT_ORDER_ATTACK_MOVE, 0, vVector, 0, bIsCtrlDown );

				CreateClickEffect( vVector, Vector( 255, 0, 0 ) );

				SetClickBehavior( DOTA_CLICK_BEHAVIOR_NONE );
			}
		}
		else
		{
			DOTAInput()->CalculateMouse3DPosition();

			entity = DOTAInput()->GetCrosshairEntity();

			C_BaseEntity *pEnt = entity;

			if ( pEnt && pEnt->IsNPC() )
			{
				C_DOTA_BaseNPC *pNPC = ToDOTABaseNPC( pEnt );

				if ( pNPC->IsControllableByPlayer( entindex() ) )
				{
					//Figure out if I want to switch selected targets
					SelectUnit( entity->entindex(), bIsCtrlDown );
				}
				else
				{
					//Can't control so then I want to query it.
					SetQueryUnit( pNPC );
				}
			}
			else
			{
				SetQueryUnit( NULL );
			}
		}
	}
	else if ( code == MOUSE_RIGHT ) //RIGHT CLICK BEHAVIORS
	{
		DOTAInput()->CalculateMouse3DPosition( DOTA_UNIT_TARGET_ALL_NOT_CONTROLLED ); 

		EHANDLE entity = DOTAInput()->GetCrosshairEntity();

		if ( bMiniMap )
		{
			entity = NULL;
		}

		Vector vVector = Vector( DOTAInput()->GetCrosshairTracePos().x, DOTAInput()->GetCrosshairTracePos().y, DOTAInput()->GetCrosshairTracePos().z );

		if ( bMiniMap )
		{
			vVector =  Vector( DOTAInput()->GetMiniMapMovePos().x, DOTAInput()->GetMiniMapMovePos().y, DOTAInput()->GetMiniMapMovePos().z );
		}

		//If there's an entity under my cursor
		if ( entity != NULL )
		{
			C_BaseEntity *pEnt = entity;
		
			if ( pEnt->IsNPC() )
			{
				C_DOTA_BaseNPC *pNPC = ToDOTABaseNPC( pEnt );

				//If they're on my team then just tell my unit to move to them
				if ( pNPC->InSameTeam( this ) )
				{
					PrepareUnitOrders( DOTA_UNIT_ORDER_MOVE_TO_TARGET, entity->entindex(), vec3_origin, 0, bIsCtrlDown );
					
					CreateSelectEffect( pNPC, Vector( 0, 255, 0 ) );
				}
				else
				{
					if ( pNPC->InState( MODIFIER_STATE_INVULNERABLE ) == false )
					{
						PrepareUnitOrders( DOTA_UNIT_ORDER_ATTACK_TARGET, entity->entindex(), vec3_origin, 0, bIsCtrlDown );
						
						CreateSelectEffect( pNPC, Vector( 255, 0, 0 ) );
					}
				}
			}
			else if ( IsDroppedItem( pEnt ) )
			{
				PrepareUnitOrders( DOTA_UNIT_ORDER_PICKUP_ITEM, entity->entindex(), vec3_origin, 0, bIsCtrlDown );
			}
		}
		else
		{
			CreateClickEffect( DOTAInput()->GetCrosshairTracePos(), Vector( 0, 255, 0 ) );

			PrepareUnitOrders( DOTA_UNIT_ORDER_MOVE_TO_POSITION, 0, vVector, 0, bIsCtrlDown );
			SetClickBehavior( DOTA_CLICK_BEHAVIOR_NONE );
		}
 	}
}

bool C_DOTAPlayer::ShouldDraw( void )
{
	return false;
}

void C_DOTAPlayer::CheckMouseMove( void )
{
	CDOTAMapOverview *pMiniMap = (CDOTAMapOverview*)GET_HUDELEMENT( CDOTAMapOverview );

	if ( pMiniMap )
	{
		if ( pMiniMap->MoveCameraViaMouse() == true )
			return;
	}
}

dlight_t *g_dlTest = NULL;
ConVar dota_dlight_test_radius( "dota_dlight_test_radius", "256", FCVAR_CHEAT );
ConVar dota_dlight_test_color( "dota_dlight_test_color", "255 0 0", FCVAR_CHEAT );
ConVar dota_dlight_test_color_exponent( "dota_dlight_test_color_exponent", "5", FCVAR_CHEAT );
ConVar dota_dlight_test_decay( "dota_dlight_test_decay", "200", FCVAR_CHEAT );
ConVar dota_dlight_test_z_offset( "dota_dlight_test_z_offset", "64", FCVAR_CHEAT );

void CAM_DLightTest( const CCommand &args )
{
	if ( g_dlTest == NULL )
	{
		g_dlTest = effects->CL_AllocDlight( LIGHT_INDEX_TE_DYNAMIC );
		g_dlTest->die		= gpGlobals->curtime + 99999;
	}
	else
	{
		g_dlTest->die = gpGlobals->curtime;	
		g_dlTest = NULL;
	}
}

void DOTA_RunDlightTest( void )
{
	if ( g_dlTest == NULL )
		return;

	DOTAInput()->CalculateMouse3DPosition( DOTA_UNIT_TARGET_NONE );

	Vector vVector = Vector( DOTAInput()->GetCrosshairTracePos().x, DOTAInput()->GetCrosshairTracePos().y, DOTAInput()->GetCrosshairTracePos().z );
	vVector.z += dota_dlight_test_z_offset.GetInt();

	float flVec[3];
	UTIL_StringToVector( flVec, dota_dlight_test_color.GetString() );

	g_dlTest->origin	= vVector;
	g_dlTest->radius	= dota_dlight_test_radius.GetInt();
	g_dlTest->color.r	= flVec[0];
	g_dlTest->color.g	= flVec[1];
	g_dlTest->color.b	= flVec[2];
	g_dlTest->color.exponent	= dota_dlight_test_color_exponent.GetInt();
	g_dlTest->decay		= dota_dlight_test_decay.GetInt();
}

static ConCommand dota_dlight_test( "dota_dlight_test", CAM_DLightTest );

//-----------------------------------------------------------------------------
// Purpose: Input handling
//-----------------------------------------------------------------------------
bool C_DOTAPlayer::CreateMove( float flInputSampleTime, CUserCmd *pCmd )
{
	int current_posx, current_posy;
	::input->GetFullscreenMousePos(&current_posx, &current_posy);

	if ( IsLocalPlayerInNoClip() == false && engine->IsActiveApp() )
	{
		pCmd->viewangles =  g_DOTACamera.GetCameraAngles();
		//Msg("Cursor pos = %d %d\n", current_posx, current_posy);
		if (current_posx <= 0)
		{
			//Msg("Scrolling left ");
			pCmd->sidemove = -cl_sidespeed.GetFloat();
		}
		else if (current_posx >= ScreenWidth()-1)
		{
			//Msg("Scrolling right ");
			pCmd->sidemove = cl_sidespeed.GetFloat();
		}
		if (current_posy <= 0)
		{
			//Msg("Scrolling up ");
			pCmd->forwardmove = cl_sidespeed.GetFloat();
		}
		else if (current_posy >= ScreenHeight()-1)
		{
			//Msg("Scrolling down ");
			pCmd->forwardmove = -cl_sidespeed.GetFloat();
		}

		g_DOTACamera.SetCameraForwardMove( pCmd->forwardmove );
		g_DOTACamera.SetCameraSideMove( pCmd->sidemove );

		CheckMouseMove();
	}

	DOTA_RunDlightTest();

	int iUnitTargetType = DOTA_UNIT_TARGET_ALL;
	if ( m_ActiveClickBehavior == DOTA_CLICK_BEHAVIOR_CAST )
	{
		C_DOTABaseAbility *pAbility = dynamic_cast<C_DOTABaseAbility*>( GetActiveAbility() ); 
		if ( pAbility )
		{
			iUnitTargetType = pAbility->GetUnitTargetType();
		}
	}
	DOTAInput()->CalculateMouse3DPosition( iUnitTargetType );

	if ( DOTAInput()->GetCrosshairEntity() != NULL )
	{
		pCmd->weaponselect = DOTAInput()->GetCrosshairEntity()->entindex();
	}
	else
	{
		pCmd->weaponselect = 0;
	}

	if ( GetClientMode() && GetClientMode()->GetViewport() )
	{
		vgui::input()->SetCursorOveride( GetValidCursor() );
		//HACK UNTIL WE GET OUR CURSOR STUFF SORTED OUT
		//vgui::surface()->SetCursor( vgui::dc_none );
		//vgui::surface()->SetCursor( GetValidCursor()  );
	}

	pCmd->crosshairtrace = DOTAInput()->GetCrosshairTracePos();
	pCmd->dota_unitorders = m_unitorders;

	return true;
}

const QAngle &C_DOTAPlayer::EyeAngles()
{
	if ( IsLocalPlayerInNoClip() )
		return BaseClass::EyeAngles();

	return g_DOTACamera.GetCameraAngles();
}

Vector C_DOTAPlayer::EyePosition()
{
	if ( IsLocalPlayerInNoClip() )
		return BaseClass::EyePosition();

	return g_DOTACamera.GetCameraPosition();
}

float C_DOTAPlayer::GetFOV( void ) const
{
	return dota_camera_fov.GetFloat();
}

int C_DOTAPlayer::GetDefaultFOV( void ) const
{
	return dota_camera_fov.GetInt();
}

void C_DOTAPlayer::CycleSelectedUnits( void )
{
	if ( m_nSelectedUnits.Count() > 1 )
	{
		int iCurUnit = m_nSelectedUnits[0];
		m_nSelectedUnits.AddToTail( iCurUnit );
		m_nSelectedUnits.Remove( 0 );

		IGameEvent *pEvent = gameeventmanager->CreateEvent( "dota_player_update_selected_unit" );
		if ( pEvent )
		{
			gameeventmanager->FireEventClientSide( pEvent );
		}
	}
}

void C_DOTAPlayer::CycleToUnit( int iPosition )
{
	int iDestUnit = m_nSelectedUnits[ iPosition ];

	while ( m_nSelectedUnits[0] != iDestUnit )
	{
		CycleSelectedUnits();
	}
}


void CycleSelectedUnits( const CCommand &args )
{
	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( pPlayer )
	{
		pPlayer->CycleSelectedUnits();
	}
}

void CAM_CenterHero( const CCommand &args )
{
	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( pPlayer )
	{
		if ( pPlayer->m_flCenterTime >= gpGlobals->curtime || args.ArgC() > 1 )
		{
			if ( pPlayer->GetAssignedHero() )
			{
				Vector vforward;
				AngleVectors( pPlayer->EyeAngles(), &vforward );

				Vector vEnd = pPlayer->GetAssignedHero()->GetAbsOrigin() - vforward * g_DOTACamera.GetCameraHeight();
				vEnd.z = g_DOTACamera.GetCameraHeight();
				pPlayer->m_flCenterTime = 0.0;

				if ( args.ArgC() > 1 )
				{
					pPlayer->SelectUnit( pPlayer->GetAssignedHero()->entindex(), false );
				}

				g_DOTACamera.MoveCameraToPosition( vEnd );
			}
		}
		else
		{
			pPlayer->m_flCenterTime = gpGlobals->curtime + 0.25f;

			if ( pPlayer->GetAssignedHero() )
			{
				pPlayer->SelectUnit( pPlayer->GetAssignedHero()->entindex(), false );
			}
		}
	}
}

bool C_DOTAPlayer::ShouldRegenerateOriginFromCellBits() const
{
	// DOTA uses cells for local players too
	return true;
}

void C_DOTAPlayer::SetQueryUnit( CBaseEntity *pEnt )
{
	m_hQueryUnit = pEnt;

	IGameEvent *pEvent = gameeventmanager->CreateEvent( "dota_player_update_selected_query_unit" );
	if ( pEvent )
	{
		gameeventmanager->FireEventClientSide( pEvent );
	}
}

static ConCommand dota_camera_center( "dota_camera_center", CAM_CenterHero );
static ConCommand dota_cycle_selected( "dota_cycle_selected", CycleSelectedUnits );


C_DOTA_BaseNPC_Hero *C_DOTA_FindMyHero( C_DOTAPlayer* pPlayer )
{
	C_BaseEntityIterator it;
	C_BaseEntity *pEnt;
	while ( ( pEnt = it.Next() ) != NULL )
	{
		C_DOTA_BaseNPC_Hero *hero = dynamic_cast< C_DOTA_BaseNPC_Hero* >( pEnt );
		if ( hero && hero->IsControllableByPlayer( pPlayer->entindex() ) )
			return hero;
	}

	return NULL;
}


void C_DOTA_ExecuteInvalidOrder( const CCommand &args )
{
	g_bInvalidOrderSuccess = false;

	if ( args.ArgC() != 2 )
	{
		Warning( "Need an argument: dota_execute_invalid_order <invalid_order_id>\n" );
		return;
	}

	int nOrderID = atoi( args[1] );
	if ( nOrderID >= DOTA_INVALID_ORDER_COUNT || nOrderID < 0 )
	{
		Warning( "Invalid order ID out of range. Range is 0-%d.\n", DOTA_INVALID_ORDER_COUNT - 1 );
		return;
	}

	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();
	Assert( pPlayer );
	C_DOTA_BaseNPC_Hero *pHero = C_DOTA_FindMyHero( pPlayer );
	if ( !pHero )
	{
		Warning( "Couldn't find a hero for the local player.\n" );
		return;
	}

	C_BaseEntityIterator it;
	C_BaseEntity *pEnt;

	Msg( "Attempting to execute invalid order (%d): %s ", nOrderID, g_DOTAInvalidOrderText[ nOrderID ] );

	switch( nOrderID )
	{
	case DOTA_INVALID_ORDER_NOT_CONTROLLABLE_BY_PLAYER:
		// Find a unit that the player does not control
		while ( ( pEnt = it.Next() ) != NULL )
		{
			C_DOTA_BaseNPC *npc = dynamic_cast< C_DOTA_BaseNPC* >( pEnt );
			if ( npc && !npc->IsControllableByPlayer( pPlayer->entindex() ) )
			{
				pPlayer->PrepareUnitInvalidOrders( npc->entindex(), DOTA_UNIT_ORDER_MOVE_TO_POSITION, 0, vec3_origin );
				break;
			}
		}
		break;
	
	case DOTA_INVALID_ORDER_UNIT_IS_NOT_NPC:
		// Find a non-npc entity
		while ( ( pEnt = it.Next() ) != NULL )
		{
			if ( !pEnt->IsNPC() )
			{
				pPlayer->PrepareUnitInvalidOrders( pEnt->entindex(), DOTA_UNIT_ORDER_MOVE_TO_POSITION, 0, vec3_origin );
				break;
			}
		}
		break;

	case DOTA_INVALID_ORDER_BAD_ABILITY_ENTITY:
		// Find a non-ability entity
		while ( ( pEnt = it.Next() ) != NULL )
		{
			if ( dynamic_cast< C_DOTABaseAbility* >( pEnt ) == NULL && pEnt->entindex() != 0 )
			{
				pPlayer->PrepareUnitInvalidOrders( pHero->entindex(), DOTA_UNIT_ORDER_CAST_POSITION, 0, vec3_origin, pEnt->entindex() );
				break;
			}
		}
		break;

	case DOTA_INVALID_ORDER_UNRECOGNIZED_ORDER:
		pPlayer->PrepareUnitInvalidOrders( pHero->entindex(), ( 1 << 15 ) - 5, 0, vec3_origin );
		break;

	case DOTA_INVALID_ORDER_ABILITY_REQUIRED:
		pPlayer->PrepareUnitInvalidOrders( pHero->entindex(), DOTA_UNIT_ORDER_CAST_POSITION, 0, vec3_origin );
		break;

	case DOTA_INVALID_ORDER_NPC_TARGET_REQUIRED:
		pPlayer->PrepareUnitInvalidOrders( pHero->entindex(), DOTA_UNIT_ORDER_ATTACK_TARGET, 0 );
		break;

	case DOTA_INVALID_ORDER_TARGET_TREE_INDEX_OUT_OF_RANGE:
		while ( ( pEnt = it.Next() ) != NULL )
		{
			C_DOTABaseAbility *pAbility = dynamic_cast< C_DOTABaseAbility* >( pEnt );
			if ( pAbility && pAbility->GetUnitTargetType() == DOTA_UNIT_TARGET_TREE && pAbility->GetOwnerEntity() == pHero )
			{
				pPlayer->PrepareUnitInvalidOrders( pHero->entindex(), DOTA_UNIT_ORDER_CAST_TARGET, ( 1 << 15 ) - 5, vec3_origin, pAbility->entindex() );
				break;
			}
		}
		break;

	case DOTA_INVALID_ORDER_TARGET_ENTITY_INDEX_OUT_OF_RANGE:
		pPlayer->PrepareUnitInvalidOrders( pHero->entindex(), DOTA_UNIT_ORDER_ATTACK_TARGET, ( ( 1 << 15 ) - 5 ) );
		break;

	case DOTA_INVALID_ORDER_ABILITY_NOT_AN_ITEM:
		// Find a non-item ability entity
		while ( ( pEnt = it.Next() ) != NULL )
		{
			if ( dynamic_cast< C_DOTABaseAbility* >( pEnt ) && !dynamic_cast< C_DOTA_Item* >( pEnt ) )
			{
				pPlayer->PrepareUnitInvalidOrders( pHero->entindex(), DOTA_UNIT_ORDER_DROP_ITEM, 0, vec3_origin, pEnt->entindex() );
				break;
			}
		}
		break;

	case DOTA_INVALID_ORDER_PHYSICAL_ITEM_TARGET_REQUIRED:
		pPlayer->PrepareUnitInvalidOrders( pHero->entindex(), DOTA_UNIT_ORDER_PICKUP_ITEM, pHero->entindex() );
		break;

	case DOTA_INVALID_ORDER_ABILITY_NOT_OWNED_BY_UNIT:
		// Find a non-item ability
		while ( ( pEnt = it.Next() ) != NULL )
		{
			C_DOTABaseAbility *pAbility = dynamic_cast< C_DOTABaseAbility* >( pEnt );
			if ( pAbility && pAbility->GetOwnerEntity() == pHero && !dynamic_cast< C_DOTA_Item* >( pEnt ) )
			{
				// Find another NPC I control
				C_BaseEntityIterator it;
				C_BaseEntity *pEnt;
				while ( ( pEnt = it.Next() ) != NULL )
				{
					CDOTA_BaseNPC* pNPC = dynamic_cast< CDOTA_BaseNPC* >( pEnt );
					if ( pNPC && pNPC != pHero && pNPC->IsControllableByPlayer( pPlayer->entindex() ) )
					{
						pPlayer->PrepareUnitInvalidOrders( pNPC->entindex(), DOTA_UNIT_ORDER_TRAIN_ABILITY, 0, vec3_origin, pAbility->entindex() );
						break;
					}
				}
				break;
			}
		}		
		break;

	case DOTA_INVALID_ORDER_ABILITY_CANT_BE_UPGRADED:
		// Find a non-item ability that can't be upgraded
		while ( ( pEnt = it.Next() ) != NULL )
		{
			C_DOTABaseAbility *pAbility = dynamic_cast< C_DOTABaseAbility* >( pEnt );
			if ( pAbility && pAbility->GetOwnerEntity() == pHero && !dynamic_cast< C_DOTA_Item* >( pEnt ) && !pAbility->CanAbilityBeUpgraded() )
			{
				pPlayer->PrepareUnitInvalidOrders( pHero->entindex(), DOTA_UNIT_ORDER_TRAIN_ABILITY, 0, vec3_origin, pAbility->entindex() );
				break;
			}
		}	
		break;

	case DOTA_INVALID_ORDER_NO_POINTS_FOR_ABILITY_UPGRADE:
		if ( pHero->GetAbilityPoints() <= 0 )
		{
			// Find an upgradeable ability
			while ( ( pEnt = it.Next() ) != NULL )
			{
				C_DOTABaseAbility *pAbility = dynamic_cast< C_DOTABaseAbility* >( pEnt );
				if ( pAbility && pAbility->GetOwnerEntity() == pHero && !dynamic_cast< C_DOTA_Item* >( pEnt ) && pAbility->CanAbilityBeUpgraded() )
				{
					pPlayer->PrepareUnitInvalidOrders( pHero->entindex(), DOTA_UNIT_ORDER_TRAIN_ABILITY, 0, vec3_origin, pAbility->entindex() );
					break;
				}
			}
		}
		break;

	case DOTA_INVALID_ORDER_NOT_ENOUGH_MANA:
		// Find an ability to cast that requires too much mana
		while ( ( pEnt = it.Next() ) != NULL )
		{
			C_DOTABaseAbility *pAbility = dynamic_cast< C_DOTABaseAbility* >( pEnt );
			if ( pAbility && pAbility->GetOwnerEntity() == pHero && !pAbility->IsOwnersManaEnough() )
			{
				pPlayer->PrepareUnitInvalidOrders( pHero->entindex(), DOTA_UNIT_ORDER_CAST_POSITION, 0, vec3_origin, pAbility->entindex() );
				break;
			}
		}
		break;

	case DOTA_INVALID_ORDER_COOLDOWN_NOT_EXPIRED:
		// Find an ability still on cooldown, but with enough mana
		while ( ( pEnt = it.Next() ) != NULL )
		{
			C_DOTABaseAbility *pAbility = dynamic_cast< C_DOTABaseAbility* >( pEnt );
			if ( pAbility && pAbility->GetOwnerEntity() == pHero && pAbility->IsOwnersManaEnough() && !pAbility->IsCooldownReady() )
			{
				pPlayer->PrepareUnitInvalidOrders( pHero->entindex(), DOTA_UNIT_ORDER_CAST_POSITION, 0, vec3_origin, pAbility->entindex() );
				break;
			}
		}
		break;

	case DOTA_INVALID_ORDER_ABILITY_NOT_LEARNED:
		// Find a non-item, non-passive ability that is not learned yet
		while ( ( pEnt = it.Next() ) != NULL )
		{
			C_DOTABaseAbility *pAbility = dynamic_cast< C_DOTABaseAbility* >( pEnt );
			if ( pAbility && pAbility->GetOwnerEntity() == pHero && pAbility->GetLevel() == 0 && !pAbility->IsItem() && ( pAbility->GetBehavior() & DOTA_ABILITY_BEHAVIOR_PASSIVE ) == 0 )
			{
				pPlayer->PrepareUnitInvalidOrders( pHero->entindex(), DOTA_UNIT_ORDER_CAST_POSITION, 0, vec3_origin, pAbility->entindex() );
				break;
			}
		}
		break;

	case DOTA_INVALID_ORDER_CANT_CAST_PASSIVE_ABILITY:
		// Find a passive ability
		while ( ( pEnt = it.Next() ) != NULL )
		{
			C_DOTABaseAbility *pAbility = dynamic_cast< C_DOTABaseAbility* >( pEnt );
			if ( pAbility && pAbility->GetOwnerEntity() == pHero && pAbility->GetBehavior() & DOTA_ABILITY_BEHAVIOR_PASSIVE )
			{
				pPlayer->PrepareUnitInvalidOrders( pHero->entindex(), DOTA_UNIT_ORDER_CAST_POSITION, 0, vec3_origin, pAbility->entindex() );
				break;
			}
		}
		break;

	}

	if ( !g_bInvalidOrderSuccess )
	{
		Msg( "Failed." );
	}

	Msg( "\n" );
}

static ConCommand dota_execute_invalid_order( "dota_execute_invalid_order", C_DOTA_ExecuteInvalidOrder, "Executes an invalid order for testing purposes. Requires the ID of the invalid order to execute.", FCVAR_DEVELOPMENTONLY | FCVAR_CHEAT );
