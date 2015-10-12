//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef C_DOTA_ITEM_H
#define C_DOTA_ITEM_H
#ifdef _WIN32
#pragma once
#endif

#include "cbase.h"
#include "hud.h"
#include "hudelement.h"

#include "c_dota_npc_base.h"
#include "c_dota_npc_hero.h"
#include "c_dota_base_ability.h"

class C_DOTA_Item : public C_DOTABaseAbility
{
	DECLARE_CLASS( C_DOTA_Item, C_DOTABaseAbility );

public:
	DECLARE_NETWORKCLASS();

	C_DOTA_Item();
	~C_DOTA_Item();

	int GetCurrentCharges( void ) { return m_iCurrentCharges; }

	virtual bool IsItem() const { return true; }

	virtual void SetButtonTexture( void );
	virtual void PrepareButton( bool bLearnMode, int iIndex );
	virtual void SetTooltipText( void );

private:

	CNetworkVar( int, m_iCurrentCharges );
}; 

class C_DOTA_Item_Physical : public C_BaseAnimating
{
	DECLARE_CLASS( C_DOTA_Item_Physical, C_BaseAnimating );

public:
	DECLARE_NETWORKCLASS();

	C_DOTA_Item_Physical();
};

bool IsDroppedItem( C_BaseEntity *pEntity );

const char *GetItemName( const char *pItemInternalName );
int GetItemCost( const char *pItemInternalName );
const char *GetItemTooltip( const char *pItemInternalName );

#endif // C_DOTA_ITEM_H
