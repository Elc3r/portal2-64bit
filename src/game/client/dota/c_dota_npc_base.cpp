//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "cdll_bounded_cvars.h"
#include "c_dota_npc_base.h"
#include "c_dota_fog_of_war.h"
#include "dota_hud_unit_info.h"
#include "c_dota_player.h"
#include "c_dota_base_ability.h"
#include "dota_animation.h"
#include "coordsize.h"
#include "ProxyEntity.h"
#include "materialsystem/IMaterialProxy.h"
#include "materialsystem/IMaterial.h"
#include "materialsystem/IMaterialVar.h"
#include "eventlist.h"
#include "imaterialproxydict.h"
#include "dota_particle_manager.h"

#include "engine/IVDebugOverlay.h"


#include "death_pose.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

void UpdateMinimapNPC( C_DOTA_BaseNPC *pNPC, bool bRemove );
void DOTA_UnitInfoAdd( C_DOTA_BaseNPC *pUnit );
void DOTA_UnitInfoRemove( C_DOTA_BaseNPC *pUnit );
void DOTA_UnitInfoAddKillInfo( messageinfo_t info );

ConVar dota_unit_lean_enable( "dota_unit_lean_enable", "1" );
ConVar dota_unit_lean_rate( "dota_unit_lean_rate", "3" );
ConVar dota_unit_lean_angle( "dota_unit_lean_angle", "90" );

IMPLEMENT_NETWORKCLASS_ALIASED( DOTA_BaseNPC, DT_DOTA_BaseNPC )

class CDOTA_AnimEvents : public CAutoGameSystem
{
public:
	CDOTA_AnimEvents()
	{

	}

	virtual void LevelInitPreEntity( void );

public:

	int AE_DOTA_PLAY_SOUND_ATTACK;
	int AE_DOTA_PLAY_SOUND_ATTACK_SPECIAL;
};

CDOTA_AnimEvents g_DOTAAnimEvents;

void CDOTA_AnimEvents::LevelInitPreEntity( void )
{
	AE_DOTA_PLAY_SOUND_ATTACK = REGISTER_PRIVATE_ANIMEVENT( AE_DOTA_PLAY_SOUND_ATTACK );
	AE_DOTA_PLAY_SOUND_ATTACK_SPECIAL = REGISTER_PRIVATE_ANIMEVENT( AE_DOTA_PLAY_SOUND_ATTACK_SPECIAL );
}

BEGIN_NETWORK_TABLE( C_DOTA_BaseNPC, DT_DOTA_BaseNPC )
	RecvPropInt( RECVINFO( m_iIsControllableByPlayer ) ),
	RecvPropBool( RECVINFO( m_bIsHero ) ),
	RecvPropBool( RECVINFO( m_bIsPhantom ) ),
	//RecvPropInt		(RECVINFO(m_iHealth)),
	RecvPropInt		(RECVINFO(m_iMaxHealth)),
	RecvPropFloat	(RECVINFO(m_flHealthThinkRegen)),
	RecvPropInt ( RECVINFO( m_iDayTimeVisionRange ) ), 
	RecvPropFloat	(RECVINFO(m_flMana)), 
	RecvPropFloat	(RECVINFO(m_flMaxMana)),
	RecvPropFloat	(RECVINFO(m_flManaThinkRegen)),
	RecvPropArray3( RECVINFO_ARRAY(m_hAbilities), RecvPropEHandle( RECVINFO( m_hAbilities[0] ) ) ),
	RecvPropFloat( RECVINFO( m_flInvisibilityLevel ) ),
	RecvPropString( RECVINFO( m_iszUnitName ) ),
	RecvPropString( RECVINFO( m_iszSoundSet ) ),
	RecvPropInt		(RECVINFO(m_iDamageMin)),
	RecvPropInt		(RECVINFO(m_iDamageMax)),
	RecvPropInt		(RECVINFO(m_iDamageBonus)),
	RecvPropFloat	(RECVINFO(m_flFinalArmorValue)),
	RecvPropInt( RECVINFO( m_lifeState )),
	RecvPropVector( RECVINFO( m_vClickMins ) ),
	RecvPropVector( RECVINFO( m_vClickMaxs ) ),
	RecvPropDataTable( RECVINFO_DT( m_ModifierManager ), 0, &REFERENCE_RECV_TABLE( DT_DOTA_ModifierManager) ),
	RecvPropDataTable( RECVINFO_DT( m_Inventory ), 0, &REFERENCE_RECV_TABLE( DT_DOTA_UnitInventory ) ),
	RecvPropInt( RECVINFO( m_nUnitState ) ), 
	RecvPropInt( RECVINFO( m_iTaggedAsVisibleByTeam ) ), 
	RecvPropFloat( RECVINFO( m_anglediff ) ),
END_RECV_TABLE()

BEGIN_NETWORK_TABLE( C_DOTA_BaseNPC_Building, DT_DOTA_BaseNPC_Building )
END_RECV_TABLE()

IMPLEMENT_NETWORKCLASS_ALIASED( DOTA_BaseNPC_Building, DT_DOTA_BaseNPC_Building )

void MsgFunc_UpdateHealth( bf_read &msg ) 
{
	long nHandle = msg.ReadLong();
	C_BaseEntity *pEntity = UTIL_EntityFromUserMessageEHandle( nHandle );
	
	if ( pEntity )
	{
		((C_DOTA_BaseNPC *)pEntity)->SetQueuedHealth( gpGlobals->curtime /*+ GetClientInterpAmount()*/, msg.ReadShort() );
	}
}

C_DOTA_BaseNPC::C_DOTA_BaseNPC()
{
	m_FoWViewID = -1;
	ForceShadowCastType( true, SHADOWS_RENDER_TO_TEXTURE_DYNAMIC );
	InitDictionaries();

	m_flLean = 0.0f;

	m_flAnimTime = gpGlobals->curtime;
}

C_DOTA_BaseNPC::~C_DOTA_BaseNPC()
{
	DOTA_UnitInfoRemove( this );

	UpdateMinimapNPC( this, true );
	g_DOTAFogOfWarSystem.RemoveNPC( this );

	if ( m_pSelectionEffect )
	{
		ParticleProp()->StopEmissionAndDestroyImmediately( m_pSelectionEffect );
		m_pSelectionEffect = NULL;
	}

	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( pPlayer )
	{
		pPlayer->DeselectUnit( entindex() );
	}
}

void C_DOTA_BaseNPC::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );

	SetNextClientThink( CLIENT_THINK_ALWAYS );

	if ( type == DATA_UPDATE_CREATED )
	{
		OnCreate();
	}
}

void C_DOTA_BaseNPC::PerformMovementLean( void )
{
	if ( dota_unit_lean_enable.GetBool())
	{
		float flLean = SimpleSplineRemapValClamped( m_anglediff, -dota_unit_lean_angle.GetInt(), dota_unit_lean_angle.GetInt(), -1, 1 );
		m_flLean = Approach( flLean, m_flLean, gpGlobals->frametime * dota_unit_lean_rate.GetFloat() );
	}
	else
	{
		m_flLean = 0.0f;
	}

	SetPoseParameter( LookupPoseParameter( "turn" ), -m_flLean) ;
}

void C_DOTA_BaseNPC::ClientThink( void )
{
	if ( ( m_fQueuedHealthTime != 0.0f ) && ( m_fQueuedHealthTime <= gpGlobals->curtime ) )
	{
		m_iHealth = m_iQueuedHealth;

		m_fQueuedHealthTime = 0.f;
		m_iQueuedHealth = 0;
	}

	PerformMovementLean();

	StudioFrameAdvance();

	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( pPlayer )
	{
		if ( pPlayer->IsUnitSelected( entindex() ) && IsAlive() == true && IsDormant() == false )
		{
			if ( m_pSelectionEffect == NULL )
			{
				m_pSelectionEffect = ParticleProp()->Create( "select_hero_active", PATTACH_ABSORIGIN_FOLLOW );

				if ( m_pSelectionEffect )
				{
					if ( pPlayer->GetQueryUnit() != this )
					{
						m_pSelectionEffect->SetControlPoint( 1, Vector( 0, 255, 0 ) );
					}
					else
					{
						m_pSelectionEffect->SetControlPoint( 1, Vector( 234, 225, 79 ) );
					}
					
					//m_pSelectionEffect->SetControlPoint( 2, Vector( CollisionProp()->BoundingRadius2D(), 0, 0 ) );
					m_pSelectionEffect->SetControlPoint( 2, Vector( CollisionProp()->BoundingRadius2D() * 2, 0, 0 ) );
				}
			}
		}
		else
		{
			if ( m_pSelectionEffect )
			{
				ParticleProp()->StopEmissionAndDestroyImmediately( m_pSelectionEffect );
				m_pSelectionEffect = NULL;
			}
		}
	}

	GetModifierManager()->Think();

	BaseClass::ClientThink();
}

bool C_DOTA_BaseNPC::CanBeSeenByTeam( int iTeam )
{
	if ( iTeam == GetTeamNumber() )
		return true;

	if ( iTeam == TEAM_SPECTATOR )
		return true;

	return ( GetTeamVisibilityTag() & ( 1 << iTeam ) ) == ( 1 << iTeam );
}

bool C_DOTA_BaseNPC::ShouldDraw( void )
{
	if ( CanBeSeenByTeam( GetLocalPlayerTeam() ) == false )
	{
		if ( IsBuilding() )
			return true;

		return false;
	}

	return BaseClass::ShouldDraw();
}

void C_DOTA_BaseNPC::UpdatePartitionListEntry( void )
{
	//Don't add it to the list if its not visible
	if ( ShouldDraw() == false )
		return;
	
	BaseClass::UpdatePartitionListEntry();
}

void C_DOTA_BaseNPC::OnSetDormant( bool bDormant )
{
	UpdateMinimapNPC( this, bDormant );
	if ( bDormant )
	{
		g_DOTAFogOfWarSystem.RemoveNPC( this );
		DOTA_UnitInfoRemove( this );
	}
	else
	{
		g_DOTAFogOfWarSystem.AddNPC( this );
		DOTA_UnitInfoAdd( this );

		g_DOTAParticleManagerSystem.m_pDOTAParticleManager->ExecutePendingEventsForHandle( this );
		CollisionProp()->MarkPartitionHandleDirty();
	}
	
	//Going into the fog of war so 
	if ( GetLocalPlayerQueryUnit() == this )
	{
		SetLocalPlayerQueryUnit( NULL );
	}

	//When going dormant remove all buffs.
	if ( bDormant )
	{
		GetModifierManager()->RemoveAllModifiers( DOTA_BUFF_REMOVE_ALL, true );
	}
}

C_DOTABaseAbility *C_DOTA_BaseNPC::GetAbility( int i )
{ 
	return dynamic_cast<C_DOTABaseAbility*>( m_hAbilities[i].Get() ); 
}

int C_DOTA_BaseNPC::GetAbilitySlotIndex( C_DOTABaseAbility *pAbility )
{ 
	for ( int i = 0; m_hAbilities.Count(); i++ )
	{
		if ( m_hAbilities[i] == pAbility )
			return i;
	}
	
	return -1;
}

CDOTA_UnitInventory *C_DOTA_BaseNPC::GetInventory( void )
{
	return &m_Inventory;
}

ConVar dota_debug_click_bounds( "dota_debug_click_bounds", 0, FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );

bool C_DOTA_BaseNPC::TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr )
{
	Vector vecRenderMins = m_vClickMins;
	Vector vecRenderMaxs = m_vClickMaxs;

	int iIdleAnim = SelectWeightedSequence( ACT_DOTA_IDLE );
	if ( iIdleAnim != -1 )
	{
		mstudioseqdesc_t &seqdesc = GetModelPtr()->pSeqdesc( iIdleAnim );
		VectorMin( seqdesc.bbmin, vecRenderMins, vecRenderMins );
		VectorMax( seqdesc.bbmax, vecRenderMaxs, vecRenderMaxs );
	}

	if ( dota_debug_click_bounds.GetBool() )
	{
		debugoverlay->AddBoxOverlay( CollisionProp()->GetCollisionOrigin(), vecRenderMins, vecRenderMaxs, vec3_angle, 255, 255, 0, 0, 0.2 );
	}

	if ( IntersectRayWithBox( ray, CollisionProp()->GetCollisionOrigin() + vecRenderMins, CollisionProp()->GetCollisionOrigin() + vecRenderMaxs, DIST_EPSILON, &tr ) )
	{
		tr.hitbox = 0;
		tr.hitgroup = HITGROUP_HEAD;
		return true;
	}

	return false;
}

//-----------------------------------------------------------------------------
// Purpose: Used for spy invisiblity material
//-----------------------------------------------------------------------------
class CInvisProxy : public CEntityMaterialProxy
{
public:
	CInvisProxy( void );
	virtual				~CInvisProxy( void );
	virtual bool		Init( IMaterial *pMaterial, KeyValues* pKeyValues );
	virtual void		OnBind( C_BaseEntity *pC_BaseEntity );
	virtual IMaterial *	GetMaterial();

private:

	IMaterialVar		*m_pPercentInvisible;
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CInvisProxy::CInvisProxy( void )
{
	m_pPercentInvisible = NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CInvisProxy::~CInvisProxy( void )
{
}

//-----------------------------------------------------------------------------
// Purpose: Get pointer to the color value
// Input  : *pMaterial - 
//-----------------------------------------------------------------------------
bool CInvisProxy::Init( IMaterial *pMaterial, KeyValues* pKeyValues )
{
	Assert( pMaterial );

	// Need to get the material var
	bool bInvis;
	m_pPercentInvisible = pMaterial->FindVar( "$cloakfactor", &bInvis );

	return bInvis;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  :
//-----------------------------------------------------------------------------
void CInvisProxy::OnBind( C_BaseEntity *pEnt )
{
	if( !m_pPercentInvisible )
		return;

	if ( !pEnt )
		return; 

	C_DOTA_BaseNPC *pNPC = ToDOTABaseNPC( pEnt );

	if ( !pNPC )
	{
		m_pPercentInvisible->SetFloatValue( 0.0 );
		return;
	}

	m_pPercentInvisible->SetFloatValue( pNPC->GetEffectiveInvisibilityLevel() );
}

IMaterial *CInvisProxy::GetMaterial()
{
	if ( !m_pPercentInvisible )
		return NULL;

	return m_pPercentInvisible->GetOwningMaterial();
}

//EXPOSE_INTERFACE( CInvisProxy, IMaterialProxy, "invis_proxy" IMATERIAL_PROXY_INTERFACE_VERSION );
EXPOSE_MATERIAL_PROXY( CInvisProxy, invis_proxy );


ConVar dota_teammate_max_invis( "dota_teammate_max_invis", "0.55", FCVAR_CHEAT | FCVAR_DEVELOPMENTONLY );

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool C_DOTA_BaseNPC::IsEnemy( void )
{
	C_DOTAPlayer *pLocalPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();

	if ( !pLocalPlayer )
		return false;

	return pLocalPlayer->GetTeamNumber() != GetTeamNumber();
}

//-----------------------------------------------------------------------------
// Purpose: Consider the viewer and other factors when determining resulting
// invisibility
//-----------------------------------------------------------------------------
float C_DOTA_BaseNPC::GetEffectiveInvisibilityLevel( void )
{
	float flPercentInvisible = GetPercentInvisible();

	if ( !IsEnemy() )
	{
		float flMax = dota_teammate_max_invis.GetFloat();
		if ( flPercentInvisible > flMax )
		{
			flPercentInvisible = flMax;
		}
	}
	
	return flPercentInvisible;
}

//-----------------------------------------------------------------------------
// Sets a time in the future that health should be updated
//-----------------------------------------------------------------------------
void C_DOTA_BaseNPC::SetQueuedHealth( float fTime, int iHealth )
{
	m_fQueuedHealthTime = fTime;
	m_iQueuedHealth = iHealth;
}

//-----------------------------------------------------------------------------
// Returns the health fraction
//-----------------------------------------------------------------------------
float C_DOTA_BaseNPC::ManaFraction() const
{
	if (GetMaxMana() == 0)
		return 1.0f;

	float flFraction = (float)GetMana() / (float)GetMaxMana();
	flFraction = clamp( flFraction, 0.0f, 1.0f ); 
	return flFraction;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
bool C_DOTA_BaseNPC::InState( int nState )
{
	Assert( nState >= 0 && nState < MODIFIER_STATE_LAST );

	return ( ( m_nUnitState & (1<<nState) ) != 0 );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
const char * C_DOTA_BaseNPC::GetSoundSet( void )
{
	return m_iszSoundSet;
}

CDOTA_ModifierManager * C_DOTA_BaseNPC::GetModifierManager( void )
{
	return &m_ModifierManager;
}

CDOTA_Buff *C_DOTA_BaseNPC::AddNewModifier( const char *pszScriptName, KeyValues *pKV, int iForcedIndex )
{
	return GetModifierManager()->AddNewModifier( NULL, NULL, pszScriptName, pKV, iForcedIndex );
}

CDOTA_Buff *C_DOTA_BaseNPC::FindModifierByName( const char *pszModifierName )
{
	return GetModifierManager()->FindModifierByName( pszModifierName );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : classID - 
//			&msg - 
//-----------------------------------------------------------------------------
void C_DOTA_BaseNPC::ReceiveMessage( int classID, bf_read &msg )
{
	// Make sure our IDs match
	if ( classID != GetClientClass()->m_ClassID )
	{
		// Message is for subclass
		BaseClass::ReceiveMessage( classID, msg );
		return;
	}

	int messageType = msg.ReadByte();

	if ( messageType == DOTA_BUFF_MESSAGE_CREATE )
	{
		GetModifierManager()->MessageModifierCreate( msg );
	}
	else if ( messageType == DOTA_BUFF_MESSAGE_REMOVAL )
	{
		GetModifierManager()->MessageModifierRemoval( msg );
	}
	else if ( messageType == DOTA_BUFF_MESSAGE_REFRESH)
	{
		GetModifierManager()->MessageModifierRefresh( msg );
	}
	else if ( messageType == DOTA_NPC_CREATE )
	{
		SetQueuedHealth( gpGlobals->curtime, msg.ReadShort() );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void C_DOTA_BaseNPC::OnCreate()
{
	// Don't start populating dictionaries yet.  This will come later.
	return;

	// Dictionaries.
	CreateDictionaries();
	PopulateDictionaries();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure
//-----------------------------------------------------------------------------
void C_DOTA_BaseNPC::InitDictionaries()
{
	for ( int iDict = 0; iDict < DOTA_DICT_COUNT; ++iDict )
	{
		m_pDicts[iDict] = NULL;
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
bool C_DOTA_BaseNPC::CreateDictionaries()
{
	char szTempName[256];

	// Ability dictionary.
	V_snprintf( szTempName, sizeof( szTempName ), "%s_Abilities", GetUnitName() );
	m_pDicts[DOTA_DICT_ABILITIES] = DotaDictMgr()->CreateDictionary( szTempName );
	if ( !m_pDicts[DOTA_DICT_ABILITIES] )
		return false;

	// Items dictionary.
	V_snprintf( szTempName, sizeof( szTempName ), "%s_Items", GetUnitName() );
	m_pDicts[DOTA_DICT_ITEMS] = DotaDictMgr()->CreateDictionary( szTempName );
	if ( !m_pDicts[DOTA_DICT_ITEMS] )
		return false;

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void C_DOTA_BaseNPC::PopulateDictionaries()
{
	PopulateAbilitiesDictionary();
	PopulateItemsDictionary();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void C_DOTA_BaseNPC::PopulateAbilitiesDictionary()
{
	return;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void C_DOTA_BaseNPC::PopulateItemsDictionary()
{
	return;
}

void C_DOTA_BaseNPC::PreDataUpdate( DataUpdateType_t updateType )
{
	BaseClass::PreDataUpdate( updateType );

	CheckInterpChanges();
		
	m_iPrevLifeState = m_lifeState;
}

void C_DOTA_BaseNPC::PostDataUpdate( DataUpdateType_t updateType )
{
	BaseClass::PostDataUpdate( updateType );

	if ( m_iPrevLifeState == LIFE_ALIVE && m_lifeState != LIFE_ALIVE )
	{
		g_DOTAFogOfWarSystem.RemoveNPC( this );
	}
	else if ( m_iPrevLifeState != LIFE_ALIVE && m_lifeState == LIFE_ALIVE )
	{
		g_DOTAFogOfWarSystem.AddNPC( this );
	}
}

void C_DOTA_BaseNPC::FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options )
{
	//Msg( "%d - %s\n", event, options );

	if( event == g_DOTAAnimEvents.AE_DOTA_PLAY_SOUND_ATTACK )
	{
		CLocalPlayerFilter filter;
		EmitSound( filter, GetSoundSourceIndex(), VarArgs( "%s.Attack", m_iszSoundSet ), &GetAbsOrigin() );
		return;
	}
	else if( event == g_DOTAAnimEvents.AE_DOTA_PLAY_SOUND_ATTACK_SPECIAL )
	{
		CLocalPlayerFilter filter;
		EmitSound( filter, GetSoundSourceIndex(), VarArgs( "%s.AttackSpecial", m_iszSoundSet ), &GetAbsOrigin() );
		return;
	}

	// Fall back
	BaseClass::FireEvent( origin, angles, event, options );
}

bool C_DOTA_BaseNPC::IsControllableByPlayer( int iIndex )
{
	return !!(m_iIsControllableByPlayer & ( 1 << iIndex ) );
}

void DebuffPanel_AddBuff( CDOTA_Buff *pBuff );
void DebuffPanel_RemoveBuff( CDOTA_Buff *pBuff );

void C_DOTA_BaseNPC::GainedModifier( CDOTA_Buff *pBuff )
{
	DebuffPanel_AddBuff( pBuff );
}

void C_DOTA_BaseNPC::LostModifier( CDOTA_Buff *pBuff )
{
	DebuffPanel_RemoveBuff( pBuff );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool C_DOTA_BaseNPC::HasItemInInventory( const char *pItemName )
{
	return ( GetInventory()->FindItemInInventory( pItemName, true, false, false ) != NULL );
}