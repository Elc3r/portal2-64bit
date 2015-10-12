//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef ECON_JOBS_CONSUMABLES_H
#define ECON_JOBS_CONSUMABLES_H
#ifdef _WIN32
#pragma once
#endif

//-----------------------------------------------------------------------------
// Used to implement item-type specific behaviors.
//-----------------------------------------------------------------------------
class CGCEconConsumableBehavior
{
public:
	virtual ~CGCEconConsumableBehavior() { m_vecAddedItems.PurgeAndDeleteElements(); }

	virtual bool RequiresConfirmation( const CSteamID &steamIDOwner, GCSDK::CProtoBufMsg<CMsgUseItem>& msg, CEconItem *pItem, const CEconItemDefinition *pItemDef ) { return false; }
	virtual bool YieldingUseItem( const CSteamID &steamIDOwner, GCSDK::CSharedObjectTransaction &transaction, GCSDK::CProtoBufMsg<CMsgUseItem>& msg, CEconItem *pItem ) { return true; }
	virtual void SendResponseMessage( const CSteamID &steamIDOwner, EGCMsgUseItemResponse eResponse );
	virtual void YieldingOnTransactionSuccess( const CSteamID &steamIDOwner ) { /* do nothing by default */ }

	int		   GetAddedItemCount()		{ return m_vecAddedItems.Count(); }
	CEconItem* GetAddedItem( int i )	{ return m_vecAddedItems[i]; }
	void	   ClearAddedItems( void )	{ m_vecAddedItems.Purge(); }

	int		   GetRemovedItemCount()		{ return m_vecRemovedItems.Count(); }
	CEconItem* GetRemovedItem( int i )		{ return m_vecRemovedItems[i]; }
	void	   ClearRemovedItems( void )	{ m_vecRemovedItems.Purge(); }

protected:
	void	   TrackRemovedItem( CEconItem *pItem ) { m_vecRemovedItems.AddToTail( pItem ); }

protected:
	CUtlVector< CEconItem *> m_vecAddedItems;

private:
	CUtlVector< CEconItem *> m_vecRemovedItems;
};

#endif // ECON_JOBS_CONSUMABLES_H