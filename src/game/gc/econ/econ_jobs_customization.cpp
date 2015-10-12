//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with customization tools
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "econ_jobs.h"
#include "econ_item_tools.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//-----------------------------------------------------------------------------
// Purpose: Processes a NameItem message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCNameItem : public CGCToolJob
{
public:
	CGCNameItem( CGCEcon *pGC ) : CGCToolJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
	EGCMsgResponse PerformNameItem( CGCMsg< MsgGCNameItem_t > *msg );
};

bool CGCNameItem::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg< MsgGCNameItem_t > msg( pNetPacket );

	PerformNameItem( &msg );

	return true;
}

EGCMsgResponse CGCNameItem::PerformNameItem( CGCMsg< MsgGCNameItem_t > *msg )
{
	if ( !InitToolJob( msg->Hdr().m_ulSteamID ) )
		return k_EGCMsgResponseNoMatch;

	// Validate that we own the Tool
	CEconItem *pTool = GetValidatedOwnedItem( msg->Body().m_unToolItemID );
	if ( pTool == NULL )
		return k_EGCMsgResponseNoMatch;

	// Validate that we own the subject Item
	CEconItem *pItem = GetValidatedOwnedItem( msg->Body().m_unSubjectItemID );
	if ( pTool == NULL )
		return k_EGCMsgResponseNoMatch;

	// Validate that the tool can be used to name the subject item
	const GameItemDefinition_t *pToolDef = pTool->GetItemDefinition();
	if ( !CEconSharedToolSupport::ToolCanApplyTo( pTool, pItem ) )
	{
		EmitError( SPEW_GC, "Name item request for %s, but tool %llu is not allowed to name item %llu.\n", m_ownerID.Render(), msg->Body().m_unToolItemID, msg->Body().m_unSubjectItemID );
		return k_EGCMsgResponseNoMatch;
	}

	// @todo Tom Bui: we should change this strcmp to an enum check...
	bool bDescription = !Q_strncmp( pToolDef->GetEconTool()->GetTypeName(), "desc", ARRAYSIZE( "desc" ) );
	const char* transactionName = "NameItem";
	if ( bDescription )
		transactionName = "DescItem";

	// Read out the name. It's UTF8, so we read the amount we're prepared to store, not the UI limit.
	char utf8Name[ MAX_ITEM_CUSTOM_NAME_DATABASE_SIZE ];
	char utf8Desc[ MAX_ITEM_CUSTOM_DESC_DATABASE_SIZE ];

	bool bReadStr = false;
	if ( bDescription )
	{
		bReadStr = msg->BReadStr( utf8Desc, ARRAYSIZE( utf8Desc ) );
		if( bReadStr )
		{
			GEconManager()->BCleanupUserProvidedString( utf8Desc,  MAX_ITEM_CUSTOM_DESC_DATABASE_SIZE);
		}
	}
	else
	{
		bReadStr = msg->BReadStr( utf8Name, ARRAYSIZE( utf8Name ) );
		if( bReadStr )
		{
			GEconManager()->BCleanupUserProvidedString( utf8Name,  MAX_ITEM_CUSTOM_NAME_DATABASE_SIZE );
		}
	}
	if ( !bReadStr )
	{
		EmitError( SPEW_GC, "Modify Item Request for %s, using Tool %llu and item %llu. Name specified was of invalid length.\n", m_ownerID.Render(), msg->Body().m_unToolItemID, msg->Body().m_unSubjectItemID );
		return k_EGCMsgResponseDenied;
	}

	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( transactionName );

	// create a new item and copy from the old item
	CEconItem *pNewItem = new CEconItem();
	*pNewItem = *pItem;
	// It needs a new ID
	pNewItem->SetItemID( GEconManager()->GetItemFactory().GetNextID() );

	// set the name
	if ( bDescription )
	{
		pNewItem->SetCustomDesc( utf8Desc );
	}
	else
	{
		pNewItem->SetCustomName( utf8Name );
	}

	// "delete" Naming Tool, the original item, and add the new item to the transaction
	if ( !m_pSession->BYieldingAddRemoveItemToTransaction( &sqlAccess, pTool, k_EItemActionNameChanged_Remove, 0 ) ||
		 !m_pSession->BYieldingAddRemoveItemToTransaction( &sqlAccess, pItem, k_EItemActionNameChanged_Remove, 0 ) || 
		 !m_pSession->BYieldingAddItemToTransaction( &sqlAccess, pNewItem, k_EItemActionNameChanged_Add, 0 ) )
	{
		delete pNewItem;
		return k_EGCMsgResponseNoMatch;
	}

	// commit to database
	if ( sqlAccess.BCommitTransaction() )
	{
		CEconEquipInstance::TransferEquippedState( m_ownerID.GetAccountID(), m_pSession, pItem, pNewItem );

		m_pSession->GetSOCache()->SendAllNetworkUpdates();
		m_pSession->GetSOCache()->BDestroyObject( *pTool, false );
		m_pSession->GetSOCache()->BDestroyObject( *pItem, false );
		ADDOBJECT( m_pSession->GetSOCache(), pNewItem );

		// tell everyone on the server
		if ( pNewItem )
		{
			const CSteamID gameServerID = m_pSession->GetSteamIDGS();
			CGCGSSession *pGameSession = m_pGCGameBase->FindGSSession( gameServerID );
			const CEconItemDefinition *pEconItemDefinition = pNewItem->GetItemDefinition();
			if ( pGameSession && pEconItemDefinition )
			{
				CProtoBufMsg<CMsgGCNameItemNotification> msgBroadcast( k_EMsgGCNameItemNotification );
				msgBroadcast.Body().set_player_steamid( m_ownerID.ConvertToUint64() );
				msgBroadcast.Body().set_item_def_index( pNewItem->GetDefinitionIndex() );
				msgBroadcast.Body().set_item_name_custom( pNewItem->GetCustomName() );
				for ( int i = 0; i < pGameSession->GetUserCount(); ++i )
				{
					const CSteamID &steamID = pGameSession->GetUserID( i );
					GGCEcon()->BSendGCMsgToClient( steamID, msgBroadcast );
				}
			}
		}
	}
	else
	{
		EmitError( SPEW_GC, "Modify Item Request for %s, using Tool %llu on item %llu. Database commit failure.\n", 
			m_ownerID.Render(), msg->Body().m_unToolItemID, msg->Body().m_unSubjectItemID );
		delete pNewItem;
		return k_EGCMsgResponseInvalid;
	}

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCNameItem, "CGCNameItem", k_EMsgGCNameItem, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Processes a NameItem message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCNameBaseItem : public CGCToolJob
{
public:
	CGCNameBaseItem( CGCEcon *pGC ) : CGCToolJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
	EGCMsgResponse PerformNameBaseItem( CGCMsg< MsgGCNameBaseItem_t > *msg );
};

bool CGCNameBaseItem::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg< MsgGCNameBaseItem_t > msg( pNetPacket );

	EGCMsgResponse response = PerformNameBaseItem( &msg );

	// Send the response to the crafter
	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCNameBaseItemResponse );
	msg_response.Body().m_nResponseIndex = 0;
	msg_response.Body().m_eResponse = response;
	GGCEcon()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msg_response );

	return true;
}

EGCMsgResponse CGCNameBaseItem::PerformNameBaseItem( CGCMsg< MsgGCNameBaseItem_t > *msg )
{
	if ( !InitToolJob( msg->Hdr().m_ulSteamID ) )
		return k_EGCMsgResponseNoMatch;

	// Make sure we own this tool...
	CEconItem *pTool = GetValidatedOwnedItem( msg->Body().m_unToolItemID );
	if ( pTool == NULL )
		return k_EGCMsgResponseNoMatch;

	const GameItemDefinition_t *pToolDef = pTool->GetItemDefinition();
	Assert( pToolDef );

	// ...and that we can find the base upgradeable type for this item.
	const GameItemDefinition_t *pItemDef = dynamic_cast<const GameItemDefinition_t *>( GetItemSchema()->GetItemDefinition( msg->Body().m_unBaseItemDefinitionID ) );
	if ( !pItemDef )
	{
		EmitError( SPEW_GC, "Name Base Item Request for %s, UNKNOWN base item %u.\n", m_ownerID.Render(), msg->Body().m_unBaseItemDefinitionID );
		return k_EGCMsgResponseNoMatch;
	}

	if ( !pItemDef->IsBaseItem() || pItemDef->IsHidden() )
	{
		EmitError( SPEW_GC, "Name Base Item Request for %s, non-base item \"%s\".\n", m_ownerID.Render(), pItemDef->GetDefinitionName() );
		return k_EGCMsgResponseNoMatch;
	}

	// We only know how to handle base items that are of the "normal" item quality.
	if ( pItemDef->GetQuality() != AE_NORMAL )
	{
		EmitError( SPEW_GC, "Name Base Item Request for %s, non-normal-quality item \"%s\".\n", m_ownerID.Render(), pItemDef->GetDefinitionName() );
		return k_EGCMsgResponseNoMatch;
	}

	if ( !CEconSharedToolSupport::ToolCanApplyToDefinition( pToolDef, pItemDef ) )
	{
		EmitError( SPEW_GC, "Name item request for %s, but tool %llu is not allowed to name base item %llu (\"%s\").\n", m_ownerID.Render(), msg->Body().m_unToolItemID, msg->Body().m_unBaseItemDefinitionID, pItemDef->GetDefinitionName() );
		return k_EGCMsgResponseNoMatch;
	}	

	// @todo Tom Bui: we should change this strcmp to an enum check...
	bool bDescription = !Q_strncmp( pToolDef->GetEconTool()->GetTypeName(), "desc", ARRAYSIZE( "desc" ) );
	const char* transactionName = "NameBaseItem";
	if ( bDescription )
	{
		transactionName = "DescBaseItem";
	}

	// Read out the name. It's UTF8, so we read the amount we're prepared to store, not the UI limit.
	char utf8Name[ MAX_ITEM_CUSTOM_NAME_DATABASE_SIZE ];
	char utf8Desc[ MAX_ITEM_CUSTOM_DESC_DATABASE_SIZE ];

	bool bReadStr = false;
	if ( bDescription )
	{
		bReadStr = msg->BReadStr( utf8Desc, ARRAYSIZE( utf8Desc ) );
	}
	else
	{
		bReadStr = msg->BReadStr( utf8Name, ARRAYSIZE( utf8Name ) );
	}
	if ( !bReadStr )
	{
		EmitError( SPEW_GC, "Name Base Item Request for %s, using Tool %llu. Name specified was of invalid length.\n", m_ownerID.Render(), msg->Body().m_unToolItemID );
		return k_EGCMsgResponseDenied;
	}

	CEconItem *pNewItem = GEconManager()->GetItemFactory().CreateSpecificItem( m_pSession->GetSOCache(), pItemDef->GetDefinitionIndex() );
	if ( !pNewItem )
	{
		EmitError( SPEW_GC, "Could not create upgraded base item item %hu for user %s", pItemDef->GetDefinitionIndex(), m_ownerID.Render() );
		return k_EGCMsgResponseNoMatch;
	}

	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( transactionName );

	if ( bDescription )
	{
		pNewItem->SetCustomDesc( utf8Desc );
	}
	else
	{
		pNewItem->SetCustomName( utf8Name );
	}

	// Force the item to be unique quality now that it has a custom name/description.
	pNewItem->SetQuality( AE_UNIQUE );

	// Add the new item and delete the tool
	if ( !m_pSession->BYieldingAddItemToTransaction( &sqlAccess, pNewItem, k_EItemActionNameChanged_Add, 0 ) ||
		 !m_pSession->BYieldingAddRemoveItemToTransaction( &sqlAccess, pTool, k_EItemActionNameChanged_Remove, 0 ) )
	{
		delete pNewItem;
		return k_EGCMsgResponseNoMatch;
	}

	// Commit this to the db.
	if ( sqlAccess.BCommitTransaction() )
	{
		m_pSession->GetSOCache()->SendAllNetworkUpdates();
		m_pSession->GetSOCache()->BDestroyObject( *pTool, false );
		ADDOBJECT( m_pSession->GetSOCache(), pNewItem );
	}
	else
	{
		EmitError( SPEW_GC, 
			"Modify Item Request for %s, using Tool %llu on item definition %llu. Database commit failure.\n", 
			m_ownerID.Render(), msg->Body().m_unToolItemID, msg->Body().m_unBaseItemDefinitionID );
		delete pNewItem;
		return k_EGCMsgResponseInvalid;
	}

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCNameBaseItem, "CGCNameBaseItem", k_EMsgGCNameBaseItem, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Remove item name job.
//-----------------------------------------------------------------------------
class CGCRemoveItemName : public CGCToolJob
{
public:
	CGCRemoveItemName( CGCEcon *pGC ) : CGCToolJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CGCMsg< MsgGCRemoveItemName_t > msg( pNetPacket );

		if ( !InitToolJob(  msg.Hdr().m_ulSteamID ) )
			return true;

		CEconItem* pItem = GetValidatedOwnedItem( msg.Body().m_unItemID );
		if ( pItem == NULL )
			return true;

		bool bDescription = msg.Body().m_bDescription;

		if ( pItem->GetCustomName() == NULL && !bDescription )
		{
			EmitError( SPEW_GC, "Item Remove Name request for %s, but item %llu has no custom name.\n", m_ownerID.Render(), msg.Body().m_unItemID );
			return true;
		}
		if ( pItem->GetCustomDesc() == NULL && bDescription )
		{
			EmitError( SPEW_GC, "Item Remove Desc request for %s, but item %llu has no custom description.\n", m_ownerID.Render(), msg.Body().m_unItemID );
			return true;
		}

		CSQLAccess sqlAccess;

		if ( bDescription )
		{
			sqlAccess.BBeginTransaction( "RemoveItemDesc" );
		}
		else
		{
			sqlAccess.BBeginTransaction( "RemoveItemName" );
		}

		CEconItem *pNewItem = new CEconItem();
		*pNewItem = *pItem;
		pNewItem->SetItemID( GEconManager()->GetItemFactory().GetNextID() );
		if ( bDescription )
		{
			pNewItem->SetCustomDesc( NULL );
		}
		else
		{
			pNewItem->SetCustomName( NULL );
		}
		if ( !m_pSession->BYieldingAddRemoveItemToTransaction( &sqlAccess, pItem, k_EItemActionRemoveItemName_Remove, 0 ) ||
			 !m_pSession->BYieldingAddItemToTransaction( &sqlAccess, pNewItem, k_EItemActionRemoveItemName_Add, 0 ) ||
			 !sqlAccess.BCommitTransaction() )
		{
			delete pNewItem;
			return true;
		}

		CEconEquipInstance::TransferEquippedState( m_ownerID.GetAccountID(), m_pSession, pItem, pNewItem );

		// destroy first, so that the old item is removed on the client first
		m_pSession->GetSOCache()->BDestroyObject( *pItem, false );
		ADDOBJECT( m_pSession->GetSOCache(), pNewItem );
		m_pSession->GetSOCache()->SendAllNetworkUpdates();

		return true;
	}
};
GC_REG_JOB( CGCEcon, CGCRemoveItemName, "CGCRemoveItemName", k_EMsgGCRemoveItemName, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Apply paint tool job.
//-----------------------------------------------------------------------------
class CGCPaintItem : public CGCToolJob
{
public:
	CGCPaintItem( CGCEcon *pGC ) : CGCToolJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
	EGCMsgResponse PerformPaintItem( GCSDK::CGCMsg< MsgGCPaintItem_t > *msg );

	int GetRGBForAttribute( const CEconItem* pTool, attrib_definition_index_t iAttribDefIndex );
};

int CGCPaintItem::GetRGBForAttribute( const CEconItem* pTool, attrib_definition_index_t iAttribDefIndex )
{
	Assert( pTool );
	Assert( pTool->GetItemDefinition() );

	int iRGB = 0;
	bool bFound = false;
	for ( int i = 0; i < pTool->CustomAttributes().Count(); i++ )
	{
		if ( pTool->CustomAttributes()[i].m_unDefinitionIndex == iAttribDefIndex )
		{
			bFound = true;
			iRGB = pTool->CustomAttributes()[i].m_value.asFloat;
			break;
		}
	}
	// check static
	if ( !bFound )
	{
		const CUtlVector<static_attrib_t> &vecStaticAttribs = pTool->GetItemDefinition()->GetStaticAttributes();
		FOR_EACH_VEC( vecStaticAttribs, i )
		{
			const static_attrib_t &attrib = vecStaticAttribs[i];
			if ( attrib.iDefIndex == iAttribDefIndex )
			{
				bFound = true;
				iRGB = attrib.flValue;
				break;
			}
		}
	}

	if ( !bFound )
	{
		return -1;
	}

	return iRGB;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CGCPaintItem::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg< MsgGCPaintItem_t > msg( pNetPacket );

	EGCMsgResponse response = k_EGCMsgResponseInvalid;
	if( InitToolJob( msg.Hdr().m_ulSteamID ) )
	{
		response = PerformPaintItem( &msg );
	}

	// Send the response to the crafter
	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCPaintItemResponse );
	msg_response.Body().m_nResponseIndex = 0;
	msg_response.Body().m_eResponse = response;
	GGCEcon()->BSendGCMsgToClient( msg.Hdr().m_ulSteamID, msg_response );

	return true;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
EGCMsgResponse CGCPaintItem::PerformPaintItem( CGCMsg< MsgGCPaintItem_t > *msg )
{
	// Validate that we own the Tool
	CEconItem* pTool = GetValidatedOwnedItem( msg->Body().m_unToolItemID );
	if ( !pTool )
		return k_EGCMsgResponseNoMatch;

	// Validate that we own the subject Item
	CEconItem* pItem = GetValidatedOwnedItem( msg->Body().m_unSubjectItemID );
	if ( !pItem )
		return k_EGCMsgResponseNoMatch;

	// We need an item def for the item.
	Assert( pItem->GetItemDefinition() );

	// Validate that the item can be painted with this tool
	if ( !CEconSharedToolSupport::ToolCanApplyTo( pTool, pItem ) )
	{
		EmitError( SPEW_GC, "Paint item request for %s, but tool %llu is not allowed to paint to %llu.\n", m_ownerID.Render(), msg->Body().m_unToolItemID, msg->Body().m_unSubjectItemID );
		return k_EGCMsgResponseNoMatch;
	}

	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "PaintItem" );

	// First, find the definition of the RGB setting attribute
	static CSchemaAttributeDefHandle pAttr_PaintRGB( "set item tint RGB" );
	if ( !pAttr_PaintRGB )
	{
		EmitError( SPEW_GC, "Paint item request for %s, but we can't find the '%s' attribute in our schema.\n", m_ownerID.Render(), pAttr_PaintRGB.GetName() );
		return k_EGCMsgResponseNoMatch;
	}

	// The paint can needs to have an instance of that attribute on it.
	int iRGB = GetRGBForAttribute( pTool, pAttr_PaintRGB->GetDefinitionIndex() );
	if ( iRGB == -1 )
	{
		EmitError( SPEW_GC, "Paint item request for %s, but item %llu has no '%s' attribute.\n", m_ownerID.Render(), msg->Body().m_unSubjectItemID, pAttr_PaintRGB.GetName() );
		return k_EGCMsgResponseNoMatch;
	}

	// Team paints may have an optional second color set.
	static CSchemaAttributeDefHandle pAttr_PaintAltRGB( "set item tint RGB 2" );

	int iRGB2 = 0;
	if ( pAttr_PaintAltRGB )
	{
		// The paint can needs to have an instance of that attribute on it.
		iRGB2 = GetRGBForAttribute( pTool, pAttr_PaintAltRGB->GetDefinitionIndex() );
	}

	// Make a new item that's a copy of the original item, with an added RGB attribute
	CEconItem *pNewItem = new CEconItem();
	*pNewItem = *pItem;

	// It needs a new ID
	pNewItem->SetItemID( GEconManager()->GetItemFactory().GetNextID() );

	pNewItem->AddOrSetCustomAttribute( pAttr_PaintRGB->GetDefinitionIndex(), iRGB );
	if ( iRGB2 > 0 )
	{
		// Set color 2 to match the other team color for team paint.
		pNewItem->AddOrSetCustomAttribute( pAttr_PaintAltRGB->GetDefinitionIndex(), iRGB2 );
	}
	else
	{
		// Set color 2 to match color 1 if this isn't a team paint.
		pNewItem->AddOrSetCustomAttribute( pAttr_PaintAltRGB->GetDefinitionIndex(), iRGB );
	}

	// Now add the new item to the transaction, delete the old item and the paint can
	if ( !m_pSession->BYieldingAddItemToTransaction( &sqlAccess, pNewItem, k_EItemActionPaintItem_Add, 0 ) ||
		 !m_pSession->BYieldingAddRemoveItemToTransaction( &sqlAccess, pItem, k_EItemActionPaintItem_Remove, 0 ) ||
		 !m_pSession->BYieldingAddRemoveItemToTransaction( &sqlAccess, pTool, k_EItemActionPaintItem_Remove, 0 ) )
	{
		delete pNewItem;
		return k_EGCMsgResponseNoMatch;
	}

	// Commit this to the db.
	if ( sqlAccess.BCommitTransaction() )
	{
		CEconEquipInstance::TransferEquippedState( m_ownerID.GetAccountID(), m_pSession, pItem, pNewItem );

		m_pSession->GetSOCache()->SendAllNetworkUpdates();
		// destroy first, so that the old item is removed on the client first
		m_pSession->GetSOCache()->BDestroyObject( *pItem, false );
		m_pSession->GetSOCache()->BDestroyObject( *pTool, false );
		ADDOBJECT( m_pSession->GetSOCache(), pNewItem );
	}
	else
	{
		EmitError( SPEW_GC, "Unable to commit paint item request for %s to the db.\n", m_ownerID.Render() );
		delete pNewItem;
		return k_EGCMsgResponseNoMatch;
	}

	return k_EGCMsgResponseOK;
}

GC_REG_JOB( CGCEcon, CGCPaintItem, "CGCPaintItem", k_EMsgGCPaintItem, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Set item style job.
//-----------------------------------------------------------------------------
class CGCSetItemStyle : public CGCToolJob
{
public:
	CGCSetItemStyle( CGCEcon *pGC ) : CGCToolJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
	EGCMsgResponse PerformPaintItem( GCSDK::CGCMsg< MsgGCSetItemStyle_t > *msg );
};

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CGCSetItemStyle::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg< MsgGCSetItemStyle_t > msg( pNetPacket );

	if ( !InitToolJob( msg.Hdr().m_ulSteamID ) )
		return true;

	// Validate that we own the Item
	CEconItem* pItem = GetValidatedOwnedItem( msg.Body().m_unItemID );
	if ( !pItem )
		return true;

	pItem->SetStyle( msg.Body().m_iStyle );
	m_pSession->GetSOCache()->DirtyObjectField( pItem, CSOEconItem::kStyleFieldNumber );
	m_pSession->GetSOCache()->SendAllNetworkUpdates();
	m_pGCEcon->AddCacheToWritebackQueue( m_pSession->GetSOCache() );

	return true;
}

GC_REG_JOB( CGCEcon, CGCSetItemStyle, "CGCSetItemStyle", k_EMsgGCSetItemStyle, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Common base class for jobs that will just remove a specific attribute from an item.
//-----------------------------------------------------------------------------
template < typename tGCMsgType >
class CGCRemoveItemAttribute : public CGCToolJob
{
public:
	CGCRemoveItemAttribute( CGCEcon *pGC, const char *szTransactionDesc, EItemAction eAddAction, EItemAction eRemoveAction )
		: CGCToolJob( pGC )
		, m_szTransactionDesc( szTransactionDesc )
		, m_eAddAction( eAddAction )
		, m_eRemoveAction( eRemoveAction )
	{
	}

	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CGCMsg< tGCMsgType > msg( pNetPacket );

		if ( !InitToolJob( msg.Hdr().m_ulSteamID ) )
		{
			return true;
		}

		CEconItem* pItem = GetValidatedOwnedItem( msg.Body().m_unItemID );
		if ( pItem == NULL )
		{
			EmitError( SPEW_GC, "Item remove attribute '%s' request for %s, but item %llu was not found.\n", m_szTransactionDesc, m_ownerID.Render(), msg.Body().m_unItemID );
			return true;
		}

		// What attributes are we trying to remove?
		CUtlVector<const char *> vecAttrNames;
		EnumerateAttributesToRemove( vecAttrNames );

		CUtlVector<uint16> vecAttrIds;

		// Make sure the item we're trying to remove this attribute from has an instance of the attribute on it.
		for ( int i = 0; i < vecAttrNames.Count(); i++ )
		{
			bool bAdd = true;
			const CEconItemAttributeDefinition *pAttribDef = GetItemSchema()->GetAttributeDefinitionByName( vecAttrNames[i] );
			if ( !pAttribDef )
			{
				EmitError( SPEW_GC, "Item remove attribute '%s' request for %s, but we can't find the attribute '%s' in our schema.\n", m_szTransactionDesc, m_ownerID.Render(), vecAttrNames[i] );
				bAdd = false;
			}

			attrib_definition_index_t iAttribDefIndex = pAttribDef->GetDefinitionIndex();
			if ( !pItem->HasCustomAttribute( iAttribDefIndex ) )
			{
				// EmitError( SPEW_GC, "Item remove attribute '%s' request for %s, but item %llu is missing attribute '%s'.\n", m_szTransactionDesc, m_ownerID.Render(), msg.Body().m_unItemID, vecAttrNames[i] );
				bAdd = false;
			}

			if ( bAdd )
			{
				vecAttrIds.AddToTail( iAttribDefIndex );
			}
		}

		if ( vecAttrIds.Count() == 0 )
			return true;

		CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( m_szTransactionDesc );

		CEconItem *pNewItem = new CEconItem();
		*pNewItem = *pItem;
		pNewItem->SetItemID( GEconManager()->GetItemFactory().GetNextID() );

		FOR_EACH_VEC( vecAttrIds, i )
		{
			pNewItem->RemoveCustomAttribute( vecAttrIds[i] );
		}

		if ( !m_pSession->BYieldingAddRemoveItemToTransaction( &sqlAccess, pItem, m_eRemoveAction, 0 ) ||
			 !m_pSession->BYieldingAddItemToTransaction( &sqlAccess, pNewItem, m_eAddAction, 0 ) ||
			 !sqlAccess.BCommitTransaction() )
		{
			delete pNewItem;
			return true;
		}

		// Destroy first, so that the old item is removed on the client first.
		m_pSession->GetSOCache()->BDestroyObject( *pItem, false );
		ADDOBJECT( m_pSession->GetSOCache(), pNewItem );
		m_pSession->GetSOCache()->SendAllNetworkUpdates();

		return true;
	}

protected:
	virtual void EnumerateAttributesToRemove( CUtlVector<const char *>& out_vecAttrNames ) const = 0;

private:
	const char *m_szTransactionDesc;
	EItemAction m_eAddAction;
	EItemAction m_eRemoveAction;
};

//-----------------------------------------------------------------------------
// Remove item paint job.
//-----------------------------------------------------------------------------
class CGCRemoveItemPaint : public CGCRemoveItemAttribute<MsgGCRemoveItemName_t>
{
public:
	CGCRemoveItemPaint( CGCEcon *pGC )
		: CGCRemoveItemAttribute( pGC, "RemoveItemPaint", k_EItemActionRemoveItemPaint_Add, k_EItemActionRemoveItemPaint_Remove )
	{
	}

protected:
	virtual void EnumerateAttributesToRemove( CUtlVector<const char *>& out_vecAttrNames ) const
	{
		out_vecAttrNames.AddToTail( "set item tint RGB" );
		out_vecAttrNames.AddToTail( "set item tint RGB 2" );
	}
};
GC_REG_JOB( CGCEcon, CGCRemoveItemPaint, "CGCRemoveItemPaint", k_EMsgGCRemoveItemPaint, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Remove custom texture.
//-----------------------------------------------------------------------------
class CGCRemoveItemCustomTexture : public CGCRemoveItemAttribute<MsgGCRemoveItemCustomTexture_t>
{
public:
	CGCRemoveItemCustomTexture( CGCEcon *pGC )
		: CGCRemoveItemAttribute( pGC, "RemoveCustomTexture", k_EItemActionCustomizeItemTexture_Add, k_EItemActionCustomizeItemTexture_Remove )
	{
	}

protected:
	virtual void EnumerateAttributesToRemove( CUtlVector<const char *>& out_vecAttrNames ) const
	{
		out_vecAttrNames.AddToTail( "custom texture lo" );
		out_vecAttrNames.AddToTail( "custom texture hi" );
	}
};
GC_REG_JOB( CGCEcon, CGCRemoveItemCustomTexture, "CGCRemoveItemCustomTexture", k_EMsgGCRemoveCustomTexture, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Remove maker's mark.
//-----------------------------------------------------------------------------
class CGCRemoveItemMakersMark : public CGCRemoveItemAttribute<MsgGCRemoveItemMakersMark_t>
{
public:
	CGCRemoveItemMakersMark( CGCEcon *pGC )
		: CGCRemoveItemAttribute( pGC, "RemoveItemMakersMark", k_EItemActionRemoveItemMakersMark_Add, k_EItemActionRemoveItemMakersMark_Remove )
	{
	}

protected:
	virtual void EnumerateAttributesToRemove( CUtlVector<const char *>& out_vecAttrNames ) const
	{
		out_vecAttrNames.AddToTail( "makers mark id" );
	}
};
GC_REG_JOB( CGCEcon, CGCRemoveItemMakersMark, "CGCRemoveItemMakersMark", k_EMsgGCRemoveMakersMark, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Remove craft index.
//-----------------------------------------------------------------------------
class CGCRemoveItemCraftIndex : public CGCRemoveItemAttribute<MsgGCRemoveItemUniqueCraftIndex_t>
{
public:
	CGCRemoveItemCraftIndex( CGCEcon *pGC )
		: CGCRemoveItemAttribute( pGC, "RemoveItemCraftIndex", k_EItemActionRemoveItemCraftIndex_Add, k_EItemActionRemoveItemCraftIndex_Remove )
	{
	}

protected:
	virtual void EnumerateAttributesToRemove( CUtlVector<const char *>& out_vecAttrNames ) const
	{
		out_vecAttrNames.AddToTail( "unique craft index" );
	}
};
GC_REG_JOB( CGCEcon, CGCRemoveItemCraftIndex, "CGCRemoveItemCraftIndex", k_EMsgGCRemoveUniqueCraftIndex, k_EServerTypeGC );