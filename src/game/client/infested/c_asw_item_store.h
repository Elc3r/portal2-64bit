#ifndef _INCLUDED_C_ASW_ITEM_STORE_H
#define _INCLUDED_C_ASW_ITEM_STORE_H
#ifdef _WIN32
#pragma once
#endif

#include "asw_item_store_shared.h"

class C_ASW_Player;
class C_ASW_Weapon;

// This class holds a set of CScriptCreatedItems that the player can buy
// Each player has their own store entity

class C_ASW_Item_Store : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_ASW_Item_Store, C_BaseEntity );
	DECLARE_CLIENTCLASS();

					C_ASW_Item_Store();
	virtual			~C_ASW_Item_Store();

	C_ASW_Player* GetCommander();

	void OnDataChanged(DataUpdateType_t updateType);
	void ClientThink();

	void DebugStoreContents();

	CScriptCreatedItem* GetScriptItem( int index );
	C_ASW_Weapon*		GetWeapon( int index );

	CNetworkHandle( C_ASW_Player, m_hCommander );

#ifdef ASW_FIXED_ITEM_STORE_ARRAY
#ifdef ASW_ITEM_STORE_USE_ENTITIES
	EHANDLE		m_Items[ASW_MAX_STORE_ITEMS];
#else
	CScriptCreatedItem		m_Items[ ASW_MAX_STORE_ITEMS ];
#endif
#else
	CUtlVector<CScriptCreatedItem> m_Items;
#endif

private:
	C_ASW_Item_Store( const C_ASW_Item_Store & ); // not defined, not accessible
};

C_ASW_Item_Store *GetLocalItemStore();

#endif /* _INCLUDED_C_ASW_ITEM_STORE_H */