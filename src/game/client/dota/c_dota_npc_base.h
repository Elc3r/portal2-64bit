//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef C_DOTA_NPC_BASE_H
#define C_DOTA_NPC_BASE_H
#ifdef _WIN32
#pragma once
#endif

#include "hud.h"
#include "hudelement.h"
#include "dota_shareddefs.h"
#include "dota_modifier_manager.h"
#include "dota_unit_inventory.h"
#include "NextBot\C_NextBot.h"
#include "dota_dicts.h"
#include "c_dota_player.h"

class C_DOTABaseAbility;
class C_DOTA_Item;

class C_DOTA_BaseNPC : public C_NextBotCombatCharacter
{
	DECLARE_CLASS( C_DOTA_BaseNPC, C_NextBotCombatCharacter );

public:
	DECLARE_NETWORKCLASS();

	C_DOTA_BaseNPC();
	~C_DOTA_BaseNPC();
	virtual bool			IsNPC( void ) { return true; }
	virtual void			OnDataChanged( DataUpdateType_t type );

	virtual void					PreDataUpdate( DataUpdateType_t updateType );
	virtual void					PostDataUpdate( DataUpdateType_t updateType );

	virtual int						GetHealth() const { return m_iHealth; }
	virtual int						GetMaxHealth() const { return m_iMaxHealth; }
	virtual float					GetHealthThinkRegen() const { return m_flHealthThinkRegen; }

	virtual void					SetQueuedHealth( float fTime, int iHealth);

	virtual float						GetMana( void ) const { return m_flMana; }
	virtual float						GetMaxMana( void ) const { return m_flMaxMana; }
	virtual float						GetManaThinkRegen( void ) const { return m_flManaThinkRegen; }

	float							ManaFraction() const;

	inline bool					IsHero( void ) { return m_bIsHero; }
	inline bool					IsPhantom( void ) { return m_bIsPhantom; }
	virtual bool				IsBuilding( void ) { return false; }

	virtual void			OnSetDormant( bool bDormant );

	virtual bool IsControllableByPlayer( int iIndex );
	virtual bool IsControllableByAnyPlayer( void ) { return m_iIsControllableByPlayer > 0; }

	C_DOTABaseAbility *GetAbility( int i );
	int	GetAbilitySlotIndex( C_DOTABaseAbility *pAbility );

	virtual bool					WantsInterpolatedVars() { return false; }

	virtual bool	TestHitboxes( const Ray_t &ray, unsigned int fContentsMask, trace_t& tr );

	float	GetEffectiveInvisibilityLevel( void );
	float	GetPercentInvisible( void ) { return m_flInvisibilityLevel; }

	const char *GetUnitName( void ) { return m_iszUnitName; }

	bool	IsEnemy( void );

	int		GetDayTimeVisionRange( void ) { return m_iDayTimeVisionRange; }

	int		GetFoWViewerID( ) { return m_FoWViewID; }
	void	SetFoWViewerID( int FoWViewID ) { m_FoWViewID = FoWViewID; }
	
	virtual int GetDamageMin( void ) { return m_iDamageMin; }
	virtual int GetDamageMax( void ) { return m_iDamageMax; }

	virtual int GetDamageBonus( void ) { return m_iDamageBonus; }

	float GetFinalArmorValue( void ) { return m_flFinalArmorValue; }

	void ClientThink( void );

	Vector GetClickMins( void ) { return m_vClickMins; }
	Vector GetClickMaxs( void ) { return m_vClickMaxs; }

	bool InState( int nState );

	//Inventory
	CDOTA_UnitInventory *GetInventory( void );
	virtual bool IsInventoryEnabled( void ) { return false; } //TODO

	const char *GetSoundSet( void );

	//Modifier Manager
	CDOTA_ModifierManager *GetModifierManager( void );

	
	// Add a new buff to the modifier
	CDOTA_Buff *AddNewModifier( const char *pszScriptName, KeyValues *pKV, int iForcedIndex = -1 );

	// Find a specific modifier
	CDOTA_Buff *FindModifierByName( const char *pszModifierName );

	// Receive message
	void ReceiveMessage( int classID, bf_read &msg );

	//Character turn leans
	void PerformMovementLean( void );

	virtual void FireEvent( const Vector& origin, const QAngle& angles, int event, const char *options );

	virtual void	GainedModifier( CDOTA_Buff *pBuff );
	virtual void	LostModifier( CDOTA_Buff *pBuff );

	int		GetTeamVisibilityTag( void ) { return m_iTaggedAsVisibleByTeam; }
	bool	CanBeSeenByTeam( int iTeam );

	virtual bool ShouldDraw( void );
	virtual void UpdatePartitionListEntry( void );

	bool HasItemInInventory( const char *pItemName );

protected:

	// Creation.
	void OnCreate();

	// Dictionary.
	void InitDictionaries();
	virtual bool CreateDictionaries();
	virtual void PopulateDictionaries();

	enum
	{
		DOTA_DICT_ABILITIES = 0,
		DOTA_DICT_TRAITS,
		DOTA_DICT_ITEMS,
		DOTA_DICT_HUD,
		DOTA_DICT_COUNT
	};

	CDotaDict *m_pDicts[DOTA_DICT_COUNT];

private:

	// Dictionary.
	void PopulateAbilitiesDictionary();
	void PopulateItemsDictionary();

private:

	C_DOTA_BaseNPC( const C_DOTA_BaseNPC & ); // not defined, not accessible

	bool m_bIsPhantom;
	bool m_bIsHero;
	float m_flHealthThinkRegen;
	int m_iMaxHealth;
	int m_iIsControllableByPlayer;

	CNetworkVar( float, m_flMana );
	CNetworkVar( float, m_flMaxMana );
	CNetworkVar( float, m_flManaThinkRegen );

	CNetworkArray( EHANDLE, m_hAbilities, DOTA_DEFAULT_MAX_NUMBER_ABILITIES );
	CNetworkVar( float, m_flInvisibilityLevel );

	char m_iszUnitName[MAX_PATH];
	char m_iszSoundSet[MAX_PATH];

	int		m_iDayTimeVisionRange;

	CNetworkVar( int, m_iDamageMin );
	CNetworkVar( int, m_iDamageMax );
	CNetworkVar( int, m_iDamageBonus );
	CNetworkVar( float, m_flFinalArmorValue );

	CNetworkVar( int, m_iTaggedAsVisibleByTeam );

	CNetworkVarEmbedded( CDOTA_ModifierManager, m_ModifierManager );
	CNetworkVarEmbedded( CDOTA_UnitInventory, m_Inventory );
	CNetworkVar( int, m_nUnitState );

	CNetworkVar( float, m_anglediff );
	float m_flLean;

	int  m_FoWViewID;

	int m_iPrevLifeState;

	Vector m_vClickMins;
	Vector m_vClickMaxs;

	float m_fQueuedHealthTime;
	int   m_iQueuedHealth;

public:

	CNewParticleEffect *m_pSelectionEffect;
};

inline C_DOTA_BaseNPC *ToDOTABaseNPC( CBaseEntity *pEntity )
{
	if ( !pEntity )
		return NULL;

	if ( !pEntity->IsNPC() )
		return NULL;

	return static_cast< C_DOTA_BaseNPC* >( pEntity );
}

inline bool IsEnemyOfLocalPlayer( C_BaseEntity *pEntity )
{
	C_DOTAPlayer *pLocalPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();
	if ( !pLocalPlayer )
		return false;

	return  ( pLocalPlayer->GetTeamNumber() == DOTA_TEAM_BADGUYS && pEntity->GetTeamNumber() == DOTA_TEAM_GOODGUYS ) ||
			( pLocalPlayer->GetTeamNumber() == DOTA_TEAM_GOODGUYS && pEntity->GetTeamNumber() == DOTA_TEAM_BADGUYS );
}

inline bool IsFriendOfLocalPlayer( C_BaseEntity *pEntity )
{
	C_DOTAPlayer *pLocalPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();
	if ( !pLocalPlayer )
		return false;

	return ( pLocalPlayer->GetTeamNumber() == pEntity->GetTeamNumber() );
}

inline bool IsUnitSelectedByLocalPlayer( C_BaseEntity *pEntity )
{
	C_DOTAPlayer *pLocalPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();
	if ( !pLocalPlayer )
		return false;

	return pLocalPlayer->IsUnitSelected( pEntity->entindex() );
}

class C_DOTA_BaseNPC_Building : public C_DOTA_BaseNPC
{
	DECLARE_CLASS( C_DOTA_BaseNPC_Building, C_DOTA_BaseNPC );

public:
	DECLARE_NETWORKCLASS();

	bool					IsBuilding( void ) { return true; }

	virtual bool Simulate() 
	{
		UpdateVisibility();
		return true; 
	}

	virtual bool					IsDormant( void ) { return false; }
};


#endif // C_DOTA_NPC_BASE_H
