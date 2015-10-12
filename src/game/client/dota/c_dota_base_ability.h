//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef C_DOTA_BASE_ABILITY_H
#define C_DOTA_BASE_ABILITY_H
#ifdef _WIN32
#pragma once
#endif

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"

#include "c_dota_npc_base.h"
#include "c_dota_npc_hero.h"
#include "dota_base_ability_shared.h"


class CDOTAButton;

class C_DOTABaseAbility : public CBaseEntity
{
	DECLARE_CLASS( C_DOTABaseAbility, CBaseEntity );

public:
	DECLARE_CLIENTCLASS();

	C_DOTABaseAbility();
	
	const char *GetAbilityName( void ) { return m_iszAbilityName; }
	const char *GetSharedCooldownName( void ) { return m_iszSharedCooldownName[0] ? m_iszSharedCooldownName : GetAbilityName(); }
	int GetBehavior( void ) { return m_iAbilityBehavior; }
	int GetUnitTargetType( void ) { return m_iUnitTargetType; }
	int GetManaCost( void ) { return m_iManaCost; }
	int GetLevel( void ) { return m_iLevel; }
	int GetMaxLevel( void ) { return m_iMaxLevel; }

	float	GetCooldownTime( void );
	float GetCooldownTimeRemaining( void );

	virtual bool IsItem() const { return false; }

	bool  IsCooldownReady( void );
	bool  IsOwnersManaEnough( void );
	bool  AbilityReady( void ) { return IsCooldownReady() && IsOwnersManaEnough(); }
	bool  CanBeExecuted( void );

	C_DOTA_BaseNPC_Hero *GetHeroOwner( void );

	bool  CanAbilityBeUpgraded( void );
	C_DOTA_BaseNPC *GetCaster( void );

	int GetAbilityType( void ) { return m_iAbilityType; }
	int GetCooldownLength( void );

	void SetButton( CDOTAButton *pButton );
	virtual void PrepareButton( bool bLearnMode, int iIndex );
	virtual void SetButtonTexture( void );
	virtual void SetTooltipText( void );

	int GetCastRange( void ) { return m_iCastRange; }

	//Behavior Functions
	virtual void OnSpellStart( void ) {}
	virtual void OnSpellFinish( void ) {}
	virtual void OnSpellInterrupted( void ) {}
	virtual void OnUpgrade( void ) {}
	virtual void OnOwnerSpawned( void ) {}
	virtual void OnToggle( void ) {}
	virtual void OnOwnerDied( void ) {}
	virtual void OnCombine ( int i ) {}
	virtual float GetBackswingTime( void ) { return 0.0f; }
	virtual bool OnActionPhaseStart( void ) { return true; }
	virtual void OnParentTakeDamage( CDOTA_BaseNPC *pAttacker, int iDamage ) {}
	virtual void OnUnitDiedNearby( CDOTA_BaseNPC *pVictim, CDOTA_BaseNPC *pKiller ){}
	virtual const char *GetIntrinsicModifierName( void ){ return NULL; }

	ScriptVariant_t GetLevelSpecialValueFor( const char *szName, int nLevel = -1 );
	ScriptVariant_t GetSpecialValueFor( const char *szName );
	
	int GetEffectiveLevel();

	virtual int GetAbilityDamage( void )	{ return 0; }

private:

	int m_iLevel;
	float m_flCooldown;
	int m_iAbilityBehavior;
	int m_iUnitTargetType;
	int m_iManaCost;
	int m_iMaxLevel;
	int m_iAbilityType;
	int	m_iCooldownLength;
	bool m_bToggleState;

	int m_iCastRange;

	char m_iszAbilityName[MAX_PATH];
	char m_iszSharedCooldownName[MAX_PATH];

	DOTASpecialAbility_t *GetSpecialAbility( const char *szName );
	// Specials.
	CUtlVector<DOTASpecialAbility_t> m_SpecialAbilities;

protected:

	CDOTAButton *m_pButton;
}; 

#endif // C_DOTA_BASE_ABILITY_H
