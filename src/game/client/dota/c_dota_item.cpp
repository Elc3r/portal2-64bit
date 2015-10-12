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
#include "c_dota_item.h"
#include "dota_button.h"
#include "dota_gamerules.h"

#include <vgui/ILocalize.h>

#include "engine/IVDebugOverlay.h"


#include "death_pose.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

BEGIN_NETWORK_TABLE( C_DOTA_Item, DT_DOTA_Item )
	RecvPropInt( RECVINFO( m_iCurrentCharges )  ),
END_RECV_TABLE()

IMPLEMENT_NETWORKCLASS_ALIASED( DOTA_Item, DT_DOTA_Item )

//-----------------------------------------------------------------------------

bool IsDroppedItem( C_BaseEntity *pEntity )
{
	return !!dynamic_cast<C_DOTA_Item_Physical*>( pEntity );
}

//-----------------------------------------------------------------------------

const char *GetItemName( const char *pItemInternalName )
{
	static char buffer[1024];

	const char *pRecipeStr =  V_stristr( pItemInternalName, "_recipe_" );
	if ( pRecipeStr )
	{
		wchar_t *pLocalizedText = g_pVGuiLocalize->Find( VarArgs( "#DOTA_ItemName_item_%s", pRecipeStr + 8 ) );
		if ( pLocalizedText == NULL )
		{
			return pItemInternalName;
		}

		char localizeBuffer[1024];
		g_pVGuiLocalize->ConvertUnicodeToANSI( pLocalizedText, localizeBuffer, 1024 );

		V_snprintf( buffer, 1024, "Recipe: %s", localizeBuffer );
	}
	else
	{
		wchar_t *pLocalizedText = g_pVGuiLocalize->Find( VarArgs( "#DOTA_ItemName_%s", pItemInternalName ) );
		if ( pLocalizedText == NULL )
		{
			return pItemInternalName;
		}

		g_pVGuiLocalize->ConvertUnicodeToANSI( pLocalizedText, buffer, 1024 );
	}

	return buffer;
}

//-----------------------------------------------------------------------------

int GetItemCost( const char *pItemInternalName )
{
	KeyValues *pKV = DOTAGameRules()->GetAbilitiesKeyValues();
	if ( !pKV )
		return 0;

	KeyValues *pKVItem = pKV->FindKey( pItemInternalName );
	if ( !pKVItem )
		return 0;

	return pKVItem->GetInt( "ItemCost", 0 );
}

//-----------------------------------------------------------------------------

const char *GetItemTooltip( const char *pItemInternalName )
{
	static char buffer[1024];

	V_strncpy( buffer, GetItemName( pItemInternalName ), 1024 );
	V_strncat( buffer, VarArgs( "\nCost: %d\n", GetItemCost( pItemInternalName ) ), 1024 );
	V_strncat( buffer, "-------------------------\n", 1024 );

	const char *pRecipeStr =  V_stristr( pItemInternalName, "_recipe_" );
	if ( pRecipeStr )
	{
		wchar_t *pLocalizedText = g_pVGuiLocalize->Find( VarArgs( "#DOTA_Tooltip_item_%s", pRecipeStr + 8 ) );
		if ( pLocalizedText != NULL )
		{
			char localizeBuffer[1024];
			g_pVGuiLocalize->ConvertUnicodeToANSI( pLocalizedText, localizeBuffer, 1024 );

			V_strncat( buffer, localizeBuffer, 1024 );
		}
	}
	else
	{
		wchar_t *pLocalizedText = g_pVGuiLocalize->Find( VarArgs( "#DOTA_Tooltip_%s", pItemInternalName ) );
		if ( pLocalizedText != NULL )
		{
			char localizeBuffer[1024];
			g_pVGuiLocalize->ConvertUnicodeToANSI( pLocalizedText, localizeBuffer, 1024 );

			V_strncat( buffer, localizeBuffer, 1024 ); 
		}
	}

	return buffer;
}

//-----------------------------------------------------------------------------

C_DOTA_Item::C_DOTA_Item()
{

}

C_DOTA_Item::~C_DOTA_Item()
{
	if ( m_pButton )
	{
		m_pButton->Reset();
	}
}

void C_DOTA_Item::SetButtonTexture( void )
{
	if ( m_pButton == NULL )
		return;

	m_pButton->SetTexture( VarArgs( "vgui/hud/itemicons/%s", GetAbilityName() ) );
}

void C_DOTA_Item::SetTooltipText( void )
{
	m_pButton->SetTooltipText( GetItemTooltip( GetAbilityName() ) );
}

void C_DOTA_Item::PrepareButton( bool bLearnMode, int iIndex )
{
	if ( m_pButton == NULL )
		return;

	BaseClass::PrepareButton( bLearnMode, iIndex );

	if( IsCooldownReady() )
	{
		if ( GetCurrentCharges() > 0 )
		{
			m_pButton->SetText( VarArgs( "%d", GetCurrentCharges() ) );
		}
		else
		{
			m_pButton->SetText( "" );
		}
	}
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------

BEGIN_NETWORK_TABLE( C_DOTA_Item_Physical, DT_DOTA_Item_Physical )
END_RECV_TABLE()

IMPLEMENT_NETWORKCLASS_ALIASED( DOTA_Item_Physical, DT_DOTA_Item_Physical )

C_DOTA_Item_Physical::C_DOTA_Item_Physical()
{

}