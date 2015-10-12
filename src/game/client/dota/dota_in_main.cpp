//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: DOTA specific input handling
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "kbutton.h"
#include "cliententitylist.h"
#include "dota_in_main.h"
#include "c_dota_player.h"
#include "view.h"
#include "in_buttons.h"
#include "vgui/ISurface.h"
#include "c_dota_npc_base.h"
#include "c_dota_tree.h"
#include "dota_gamerules.h"
#include <vgui_controls/Controls.h>

static CDOTAInput g_Input;

// Expose this interface
IInput *input = ( IInput * )&g_Input;

using namespace vgui;

ConVar dota_input_debug ( "dota_input_debug", 0, FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );
ConVar dota_input_deselect_delay ( "dota_input_deselect_delay", "0.1", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );

CDOTAInput *DOTAInput() 
{ 
	return &g_Input;
}

CDOTAInput::CDOTAInput() : CInput(),
m_MouseOverGlowObject( NULL, Vector( 1.0f, 0.5f, 0.0f ), 0.5f, true, true )
{
	m_vecCrosshairTracePos = vec3_origin;
	m_iCrosshairEntity = 0;
	m_fLastEntitySelectionTime = 0.0f;

	ClientEntityList().AddListenerEntity( this );
}

CDOTAInput::~CDOTAInput()
{
	ClientEntityList().RemoveListenerEntity( this );
}


//-----------------------------------------------------------------------------
// Purpose: make sure cursor isn't reset to 0 by the accumulation
//-----------------------------------------------------------------------------
void CDOTAInput::ActivateMouse (void)
{
	if ( IsLocalPlayerInNoClip() )
	{
		CInput::ActivateMouse();
	}
}

void CDOTAInput::AccumulateMouse( int nSlot )
{
	CInput::AccumulateMouse( nSlot );

	int current_posx, current_posy;
	::input->GetFullscreenMousePos(&current_posx, &current_posy);
}

void CDOTAInput::GetDelta( int nSlot, float inmousex, float inmousey, float *pOutMouseX, float *pOutMouseY )
{
	// Apply filtering?
	// Average over last two samples
	*pOutMouseX = ( inmousex + m_iPreviousMouseXPosition ) * 0.5f;
	*pOutMouseY = ( inmousey + m_iPreviousMouseYPosition ) * 0.5f;


	// Latch previous
	m_iPreviousMouseXPosition = inmousex;
	m_iPreviousMouseYPosition = inmousey;

}

//-----------------------------------------------------------------------------
// traceline methods
//-----------------------------------------------------------------------------
class CTraceMouseFilter : public CTraceFilterSimple
{
public:
	// It does have a base, but we'll never network anything below here..
	DECLARE_CLASS( CTraceMouseFilter, CTraceFilterSimple );

	CTraceMouseFilter( const IHandleEntity *passentity = NULL, int collisionGroup = COLLISION_GROUP_NONE ) : BaseClass( passentity, collisionGroup )
	{

	}

	virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );

		if ( pEntity )
		{
			C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

			if ( pPlayer )
			{
				if ( pPlayer->IsUnitSelected( pEntity->entindex() ) )
					return false;
			}
		}

		return BaseClass::ShouldHitEntity( pHandleEntity, contentsMask );
	}
};

class CTraceUnitFilter : public CTraceFilterSimple
{
public:
	// It does have a base, but we'll never network anything below here..
	DECLARE_CLASS( CTraceUnitFilter, CTraceFilterSimple );

	CTraceUnitFilter( const IHandleEntity *passentity = NULL, int collisionGroup = COLLISION_GROUP_NONE, int iUnitTargetType = DOTA_UNIT_TARGET_NONE ) : BaseClass( passentity, collisionGroup )
	{
		m_iUnitTargetType = iUnitTargetType;
	}

	virtual bool ShouldHitEntity( IHandleEntity *pHandleEntity, int contentsMask )
	{
		if ( m_iUnitTargetType != DOTA_UNIT_TARGET_NONE )
		{
			CBaseEntity *pEntity = EntityFromEntityHandle( pHandleEntity );

			if ( pEntity )
			{
				C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();
				if ( pPlayer )
				{
					bool bEnemy = ( pPlayer->GetTeamNumber() != pEntity->GetTeamNumber() );

					// If it's an enemy and we don't want those, reject
					if ( bEnemy && !( m_iUnitTargetType & _DOTA_UNIT_TARGET_ENEMY ) )
						return false;

					// If it's a friend and we don't want those, reject
					if ( !bEnemy && !( m_iUnitTargetType & _DOTA_UNIT_TARGET_FRIENDLY ) )
						return false;

					C_DOTA_BaseNPC *pDOTAEntity = ToDOTABaseNPC( pEntity );

					// If it's a hero and we don't want those, reject
					if ( pDOTAEntity && pDOTAEntity->IsHero() && !( m_iUnitTargetType & _DOTA_UNIT_TARGET_HERO ) )
						return false;

					// If it's not a hero and we don't want those, reject
					if ( pDOTAEntity && !pDOTAEntity->IsHero() && !( m_iUnitTargetType & _DOTA_UNIT_TARGET_BASIC ) )
						return false;
				}
			}
		}

		return BaseClass::ShouldHitEntity( pHandleEntity, contentsMask );
	}

private:

	int m_iUnitTargetType;
};

//-----------------------------------------------------------------------------

bool UnitFilter( C_DOTA_BaseNPC *pNPC, int iUnitTargetType )
{
	if ( IsFriendOfLocalPlayer( pNPC ) && ( iUnitTargetType & _DOTA_UNIT_TARGET_FRIENDLY ) == 0 )
		return false;

	if ( IsEnemyOfLocalPlayer( pNPC ) && ( iUnitTargetType & _DOTA_UNIT_TARGET_ENEMY ) == 0 )
		return false;

	if ( pNPC->IsHero() && ( iUnitTargetType & _DOTA_UNIT_TARGET_HERO ) == 0 )
		return false;

	if ( !pNPC->IsHero() && ( iUnitTargetType & _DOTA_UNIT_TARGET_BASIC ) == 0 )
		return false;

	if ( IsUnitSelectedByLocalPlayer( pNPC ) && ( iUnitTargetType & _DOTA_UNIT_TARGET_NOT_CONTROLLED ) )
		return false;

	return true;
}

//-----------------------------------------------------------------------------

struct target_list
{
	C_BaseEntity *pEnt;
	float flDistFromCenter;
	float flDistanceFraction;
	Vector vHitLocation;
};

class CEntitySelectionEnum : public IEntityEnumerator
{
public:
	CEntitySelectionEnum( Ray_t *pRay, int iUnitTargetType )
	{
		m_pRay = pRay;
		m_iUnitTargetType = iUnitTargetType;
	}

	// We need to sort the potential entities in order, with the closest target first
	class SelectedTargetLess
	{
	public:
		bool Less( const target_list &src1, const target_list &src2, void *pCtx )
		{
			float fDist1 = src1.flDistanceFraction * 100 + src1.flDistFromCenter;
			float fDist2 = src2.flDistanceFraction * 100 + src2.flDistFromCenter;

			return fDist1 < fDist2;
			//return src1.flDistFromCenter < src2.flDistFromCenter;
			//return src1.flDistanceFraction < src2.flDistanceFraction;
		}
	};

	virtual bool EnumEntity( IHandleEntity *pHandleEntity )
	{
		if ( m_iUnitTargetType == DOTA_UNIT_TARGET_NONE )
			return false;

		CBaseEntity *pEnt = static_cast<CBaseEntity*>(pHandleEntity);
		C_DOTA_BaseNPC *pNPC = ToDOTABaseNPC( pEnt );

		if ( pNPC && !UnitFilter( pNPC, m_iUnitTargetType ) )
		{
			return true;
		}

		trace_t tr;
		enginetrace->ClipRayToEntity( *m_pRay, MASK_SOLID | CONTENTS_HITBOX, pHandleEntity, &tr );

		if (tr.fraction < 1.0f)
		{
			target_list newEntry;
			newEntry.pEnt = pEnt;
			newEntry.flDistanceFraction = tr.fraction;
			newEntry.flDistFromCenter = CalcDistanceToLine( pEnt->WorldSpaceCenter(), m_pRay->m_Start, m_pRay->m_Start + m_pRay->m_Delta ) * ( pNPC && pNPC->IsHero() ? 0.5f : 1.0f );
			newEntry.vHitLocation = tr.endpos;
			m_Targets.Insert( newEntry );
			return true;
		}

		return true;
	}

public:
	Ray_t *m_pRay;
	int m_iUnitTargetType;
	CUtlSortVector<target_list, SelectedTargetLess> m_Targets;
};

bool FindBestSelection( float fScreenX, float fScreenY, Vector *pHitLocation, C_BaseEntity **ppEnt, int iUnitTargetType, int iMask = MASK_SHOT )
{
	pHitLocation->Init(0,0,0);
	*ppEnt = NULL;
	bool bHitAnything = false;

	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();
	if (!pPlayer)
		return false;

	Vector CameraLocation =  MainViewOrigin( GET_ACTIVE_SPLITSCREEN_SLOT() );
	QAngle CameraAngle = MainViewAngles( GET_ACTIVE_SPLITSCREEN_SLOT() );

	float fRatio = float( ScreenHeight() ) / float( ScreenWidth() );

	Vector X, Y, Z;
	AngleVectors(CameraAngle, &X, &Y, &Z);
	float FOVAngle = pPlayer->GetFOV();
	Vector vProjected = X 
		- tanf(FOVAngle*M_PI/180*0.5) * 2 * Y * (fScreenX) * ( 0.75f / fRatio )
		+ tanf(FOVAngle*M_PI/180*0.5) * 2 * Z * (fScreenY) * 0.75f;

	Vector vTraceDirection = vProjected;
	vTraceDirection.NormalizeInPlace();
	Vector vTraceStart = CameraLocation;
	Vector vTraceEnd = vTraceStart + vTraceDirection * 3000;

	Ray_t ray;
	ray.Init( vTraceStart, vTraceEnd );

	// It would be nice if EnumerateEntites included trees so we didn't have to do this (slow) special-casing...
	if ( iUnitTargetType == DOTA_UNIT_TARGET_TREE )
	{
		CUtlSortVector<target_list, CEntitySelectionEnum::SelectedTargetLess> targets;

		C_BaseEntityIterator iterator;
		C_BaseEntity *pEnt;
		while ( ( pEnt = iterator.Next() ) != NULL )
		{
			C_DOTA_Tree *pTree = dynamic_cast< C_DOTA_Tree *> ( pEnt );
			if ( pTree )
			{
				if ( CalcDistanceToLine( pTree->WorldSpaceCenter(), vTraceStart, vTraceEnd ) > pTree->BoundingRadius() ) 
					continue;

				trace_t tr;
				enginetrace->ClipRayToEntity( ray, MASK_SOLID | CONTENTS_HITBOX, pTree, &tr );

				if (tr.fraction < 1.0f)
				{
					target_list newEntry;
					newEntry.pEnt = tr.m_pEnt;
					newEntry.flDistanceFraction = tr.fraction;
					newEntry.flDistFromCenter = CalcDistanceToLine( pEnt->WorldSpaceCenter(), ray.m_Start, ray.m_Start + ray.m_Delta );
					newEntry.vHitLocation = tr.endpos;
					targets.Insert( newEntry );
				}
			}
		}

		if ( targets.Count() > 0 )
		{
			*pHitLocation = targets[0].vHitLocation;
			*ppEnt = targets[0].pEnt;

			bHitAnything = true;
		}
	}

	if ( !bHitAnything )
	{
		CEntitySelectionEnum selectionEnum( &ray, iUnitTargetType );
		enginetrace->EnumerateEntities( ray, false, &selectionEnum );

		if ( selectionEnum.m_Targets.Count() > 0 )
		{
			*pHitLocation = selectionEnum.m_Targets[0].vHitLocation;
			*ppEnt = selectionEnum.m_Targets[0].pEnt;

			bHitAnything = true;
		}
	}

	if ( !bHitAnything )
	{
		// Trace against just the world
		CTraceUnitFilter traceFilter( NULL, COLLISION_GROUP_NONE, iUnitTargetType );
		trace_t trace;
		UTIL_TraceLine( vTraceStart, vTraceEnd, MASK_SOLID_BRUSHONLY, &traceFilter,  &trace );

		if ( trace.fraction < 1.0f )
		{
			*pHitLocation = trace.endpos;
		}

		bHitAnything = true;
	}

	if ( dota_input_debug.GetBool() )
	{
		Msg( "%f %f %f - Hit Ent: %d\n", pHitLocation->x, pHitLocation->y, pHitLocation->z, (*ppEnt)->entindex() );
	}

	return bHitAnything;
}

//-----------------------------------------------------------------------------
// Purpose: ApplyMouse -- applies mouse deltas to CUserCmd
// Input  : viewangles - 
//			*cmd - 
//			mouse_x - 
//			mouse_y - 
//-----------------------------------------------------------------------------
void CDOTAInput::CalculateMouse3DPosition( int iUnitTargetType )
{
	int iMouseX, iMouseY;
	::input->GetFullscreenMousePos(&iMouseX, &iMouseY);

	int x, y;
	engine->GetScreenSize( x, y );
	x = x >> 1;
	y = y >> 1;

	float mx, my;
	mx = iMouseX - x;
	my = iMouseY - y;
	float mx_ratio =((float) mx) / ((float) x);
	float my_ratio =((float) my) / ((float) y);

	C_BaseEntity *pEntity = NULL;
	Vector vVector;

	FindBestSelection( -mx_ratio * 0.5f, -my_ratio * 0.5f, &vVector, &pEntity, iUnitTargetType );
	vVector += Vector( 0, 0, 1 );

	m_iCrosshairEntity = pEntity;

	if ( pEntity != NULL )
	{
		m_fLastEntitySelectionTime = gpGlobals->curtime;

		C_BaseEntity *pCrosshairEntity = pEntity;
		C_BaseEntity *pRedirectedCrosshairEntity = DOTAGameRules()->GetEntitySelectionRedirect( pCrosshairEntity );
		m_iCrosshairEntity = pRedirectedCrosshairEntity;

		// Pass the original crosshair entity into the MouseOverEntity function so it can do its own redirections
		SetMouseOverEntity( pCrosshairEntity );
	}
	else
	{
		if ( gpGlobals->curtime > ( m_fLastEntitySelectionTime + dota_input_deselect_delay.GetFloat() ) )
		{
			SetMouseOverEntity( NULL );
		}
	}
	
	m_vecCrosshairTracePos = vVector;
}

void CDOTAInput::SetMouseOverEntity( C_BaseEntity* pEnt )
{
	C_BaseEntity *pHighlightEntity = DOTAGameRules()->GetEntityHighlightRedirect( pEnt );
	C_BaseEntity *pSelectionEntity = DOTAGameRules()->GetEntitySelectionRedirect( pEnt );

	// highlight the next entity
	m_hMouseOverEntity = pHighlightEntity;

	m_MouseOverGlowObject.SetEntity( pHighlightEntity );

	if ( !pHighlightEntity )
	{
		m_MouseOverGlowObject.SetRenderFlags( false, false );
		return;
	}

	m_MouseOverGlowObject.SetRenderFlags( false, true );
	if ( IsFriendOfLocalPlayer( pSelectionEntity ) )
	{
		m_MouseOverGlowObject.SetColor( Vector( 0.0f, 1.0f, 0.0f ) );
	}
	else if ( IsEnemyOfLocalPlayer( pSelectionEntity ) )
	{
		m_MouseOverGlowObject.SetColor( Vector( 1.0f, 0.0f, 0.0f ) );
	}
	else
	{
		m_MouseOverGlowObject.SetColor( Vector( 1.0f, 1.0f, 1.0f ) );
	}
	m_MouseOverGlowObject.SetAlpha( 0.75f );
}

void CDOTAInput::GetFullscreenMousePos( int *mx, int *my, int *unclampedx /*=NULL*/, int *unclampedy /*=NULL*/ )
{
	Assert( mx );
	Assert( my );

	int x, y;
	GetWindowCenter( x,  y );

	int		current_posx, current_posy;

	GetMousePos(current_posx, current_posy);

	current_posx -= x;
	current_posy -= y;

	// Now need to add back in mid point of viewport
	int w, h;
	engine->GetScreenSize( w, h );
	current_posx += w  / 2;
	current_posy += h / 2;

	if ( unclampedx )
	{
		*unclampedx = current_posx;
	}

	if ( unclampedy )
	{
		*unclampedy = current_posy;
	}

	// Clamp
	current_posx = MAX( 0, current_posx );
	current_posx = MIN( ScreenWidth(), current_posx );

	current_posy = MAX( 0, current_posy );
	current_posy = MIN( ScreenHeight(), current_posy );

	*mx = current_posx;
	*my = current_posy;

	if ( engine->IsActiveApp() )
	{
		//SetFullscreenMousePos( current_posx, current_posy );
		surface()->SurfaceSetCursorPos( current_posx, current_posy );
	}

}

void CDOTAInput::OnEntityDeleted( C_BaseEntity *pEntity )
{
	if ( pEntity )
	{
		if ( pEntity == m_hMouseOverEntity.Get() )
		{
			m_MouseOverGlowObject.SetEntity( NULL );
		}
	}
}
void DOTA_Input_Attack( const CCommand &args )
{
	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( pPlayer )
	{
		pPlayer->SetClickBehavior( DOTA_CLICK_BEHAVIOR_ATTACK );
	}
}

ConCommand startcamout( "mc_attack", DOTA_Input_Attack, "", FCVAR_HIDDEN );

