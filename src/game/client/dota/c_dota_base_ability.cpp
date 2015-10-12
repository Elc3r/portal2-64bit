//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "c_dota_base_ability.h"

#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "ienginevgui.h"
#include "hudelement.h"
#include "iclientmode.h"
#include "dota_in_main.h"
#include "dota_minimap.h"
#include "c_dota_player.h"
#include "c_dota_npc_base.h"
#include "c_dota_npc_hero.h"
#include "dota_button.h"



#include "engine/IVDebugOverlay.h"


#include "death_pose.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#ifdef CDOTABaseAbility
#undef CDOTABaseAbility
#endif

using namespace vgui;

IMPLEMENT_CLIENTCLASS_DT( C_DOTABaseAbility, DT_DOTABaseAbility, CDOTABaseAbility )
	RecvPropInt( RECVINFO( m_iLevel )  ),
	RecvPropInt( RECVINFO( m_iAbilityBehavior )  ),
	RecvPropInt( RECVINFO( m_iUnitTargetType ) ),
	RecvPropInt( RECVINFO( m_iManaCost )  ),
	RecvPropInt( RECVINFO( m_iCooldownLength )  ),
	RecvPropTime( RECVINFO( m_flCooldown ) ),
	RecvPropString( RECVINFO( m_iszAbilityName ) ),
	RecvPropString( RECVINFO( m_iszSharedCooldownName ) ),
	RecvPropInt( RECVINFO( m_iMaxLevel )  ),
	RecvPropInt( RECVINFO( m_iAbilityType ) ),
	RecvPropInt( RECVINFO( m_iCastRange ) ),
	RecvPropBool( RECVINFO( m_bToggleState ) ),
END_RECV_TABLE()


C_DOTABaseAbility::C_DOTABaseAbility()
{

}

int C_DOTABaseAbility::GetCooldownLength( void )
{
	if ( GetCaster() == NULL )
		return 0;

	if ( IsCooldownReady())
	{
		// If we aren't on cooldown, return our own ability cooldown
		return m_iCooldownLength;
	}
	else
	{
		if ( gpGlobals->curtime < m_flCooldown )
		{
			// If we're using our own ability cooldown, return that cooldown length
			return m_iCooldownLength;
		}
		else 
		{
			// otherwise return the cooldown length from the shared cooldown
			return GetCaster()->GetInventory()->GetSharedCooldownLength( GetSharedCooldownName() );
		}
	}
}

void C_DOTABaseAbility::SetButton( CDOTAButton *pButton )
{
	m_pButton = pButton;
}

void C_DOTABaseAbility::SetButtonTexture( void )
{
	m_pButton->SetTexture( VarArgs( "vgui/hud/spellicons/%s", GetAbilityName() ) );
}

void C_DOTABaseAbility::SetTooltipText( void )
{
	m_pButton->SetTooltipText( VarArgs( "#DOTA_Tooltip_Ability_%s", GetAbilityName() ) );
}

void C_DOTABaseAbility::PrepareButton( bool bLearnMode, int iIndex )
{
	if ( m_pButton == NULL )
		return;

	if ( GetLocalPlayerSelectedUnit() != GetOwnerEntity() )
		return;

	int iExclude = 0;

	if ( bLearnMode )
	{
		iExclude = DOTA_ABILITY_BEHAVIOR_NOT_LEARNABLE;

		if ( GetLevel() == GetMaxLevel() )
		{
			m_pButton->SetVisible( false );
			return;
		}
	}
	else
	{
		if ( GetLevel() == 0 && !IsItem() )
		{
			m_pButton->SetVisible( false );
			return;
		}
	}

	if( !(GetBehavior() & iExclude) )
	{
		if ( m_pButton )
		{
			m_pButton->SetVisible( true );
			m_pButton->SetCommand( VarArgs( "%d", iIndex ) );
			SetTooltipText();

			if ( GetBehavior() & DOTA_ABILITY_BEHAVIOR_PASSIVE && bLearnMode == false )
			{
				m_pButton->SetMouseClickEnabled( MOUSE_LEFT, false );
			}

			m_pButton->SetButtonIsPassive( GetBehavior() & DOTA_ABILITY_BEHAVIOR_PASSIVE && bLearnMode == false && GetAbilityType() != ABILITY_TYPE_ATTRIBUTES );

			if ( bLearnMode == true )
			{
				C_DOTA_BaseNPC_Hero *pHero = dynamic_cast<C_DOTA_BaseNPC_Hero*>( GetLocalPlayerSelectedUnit()  );

				if ( pHero && pHero->GetAbilityPoints() == 0 || CanAbilityBeUpgraded() == false )
				{
					m_pButton->SetMouseClickEnabled( MOUSE_LEFT, false );
					m_pButton->SetArmedColor( Color( 0, 0, 0, 0 ), Color( 0, 0, 0, 175 ) );
					m_pButton->SetDefaultColor( Color( 255, 255, 255, 255 ), Color( 0, 0, 0, 175 ) );
				}
			}

			m_pButton->SetUsesMana( true );
			m_pButton->SetManaState( IsOwnersManaEnough() );
			m_pButton->ManageCooldownTimer();
			m_pButton->SetUsesCooldown( !IsCooldownReady() );

			if ( AbilityReady() == false && bLearnMode == false )
			{
				m_pButton->SetMouseClickEnabled( MOUSE_LEFT, false );

				if ( IsCooldownReady() == false )
				{
					m_pButton->SetCooldownEnd( GetCooldownTime() );
					m_pButton->SetCooldownLength( GetCooldownLength() );
				}
			}
		}
	}

	SetButtonTexture();
}

bool C_DOTABaseAbility::CanBeExecuted( void )
{
	if ( GetLevel() == 0 && !IsItem() )
		return false;

	//Can't be casted.
	if ( GetBehavior() & DOTA_ABILITY_BEHAVIOR_HIDDEN || GetBehavior() & DOTA_ABILITY_BEHAVIOR_PASSIVE )
		return false;

	// Abilities can always be toggled off.
	if ( GetBehavior() & DOTA_ABILITY_BEHAVIOR_TOGGLE )
	{
		if ( m_bToggleState == true )
			return true;
	}

	return AbilityReady();
}