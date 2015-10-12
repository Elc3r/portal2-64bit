#include "cbase.h"
#include "c_asw_player.h"
#include "c_asw_item_store.h"
#include "dt_utlvector_recv.h"
#include "c_asw_weapon.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

EXTERN_RECV_TABLE( DT_ScriptCreatedItem );

IMPLEMENT_NETWORKCLASS_ALIASED( ASW_Item_Store, DT_ASW_Item_Store )

BEGIN_NETWORK_TABLE( CASW_Item_Store, DT_ASW_Item_Store )
	RecvPropEHandle( RECVINFO( m_hCommander ) ),
#ifdef ASW_FIXED_ITEM_STORE_ARRAY
#ifdef ASW_ITEM_STORE_USE_ENTITIES
	RecvPropArray3( RECVINFO_ARRAY(m_Items), RecvPropEHandle( RECVINFO( m_Items[0] ) ) ),
#else
	RecvPropDataTable( RECVINFO_DT( m_Items[0] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[1] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[2] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[3] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[4] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[5] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[6] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[7] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[8] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[9] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[10] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[11] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[12] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[13] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[14] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[15] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[16] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[17] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[18] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[19] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	/*
	RecvPropDataTable( RECVINFO_DT( m_Items[20] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[21] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[22] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[23] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[24] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[25] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[26] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[27] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[28] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	RecvPropDataTable( RECVINFO_DT( m_Items[29] ), 0, &REFERENCE_RECV_TABLE( DT_ScriptCreatedItem ) ),
	*/
#endif
#else
	RecvPropUtlVectorDataTable( m_Items, ASW_MAX_STORE_ITEMS, DT_ScriptCreatedItem ),
#endif
END_NETWORK_TABLE()


C_ASW_Item_Store::C_ASW_Item_Store()
{

}

C_ASW_Item_Store::~C_ASW_Item_Store()
{

}

void C_ASW_Item_Store::OnDataChanged( DataUpdateType_t updateType )
{
	if ( updateType == DATA_UPDATE_CREATED )
	{
		//SetNextClientThink( gpGlobals->curtime );
	}
	BaseClass::OnDataChanged( updateType );
}

void C_ASW_Item_Store::ClientThink()
{
	//SetNextClientThink( CLIENT_THINK_ALWAYS );
}

void C_ASW_Item_Store::DebugStoreContents()
{
	Msg( "Store contents:\n");
#ifdef ASW_ITEM_STORE_USE_ENTITIES
	for ( int i = 0; i < ASW_MAX_STORE_ITEMS; i++ )
	{
		C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( m_Items[i].Get() );
		if ( pWeapon )
		{
			CScriptCreatedItem *pItem = pWeapon->GetAttributeContainer()->GetItem();
			if ( !pItem || !pItem->IsValid() )
				continue;

			pItem->UpdateDescription();

			Msg( "%d: %s\n", i, pItem->GetItemNameAscii() );
		}
	}
#else

#ifdef ASW_FIXED_ITEM_STORE_ARRAY
	for ( int i = 0; i < ASW_MAX_STORE_ITEMS; i++ )
#else
	for ( int i = 0; i < m_Items.Count(); i++ )
#endif
	{
		CScriptCreatedItem *pItem = &m_Items[i];
		if ( !pItem || !pItem->IsValid() )
			continue;

		pItem->UpdateDescription();

		Msg( "%d: %s\n", i, pItem->GetItemNameAscii() );
	}
#endif
}

C_ASW_Player* C_ASW_Item_Store::GetCommander()
{
	return m_hCommander.Get();
}

void asw_store_list_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer || !pPlayer->GetItemStore() )
		return;

	pPlayer->GetItemStore()->DebugStoreContents();
}

ConCommand asw_store_list( "asw_store_list", asw_store_list_f, "Lists your persistent items (from the client dll)", 0);

C_ASW_Item_Store *GetLocalItemStore()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer || !pPlayer->GetItemStore() )
		return NULL;

	return pPlayer->GetItemStore();
}