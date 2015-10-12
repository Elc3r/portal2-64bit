//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CEconUserSession object
//
// $NoKeywords: $
//=============================================================================//

#ifndef ECON_USER_SESSION_H
#define ECON_USER_SESSION_H
#ifdef _WIN32
#pragma once
#endif

#include "gcsdk/gcsession.h"
//#include "tf/tf_gcmessages.h"

class CEconItem;
class CEconCraftingRecipeDefinition;
class CEconGameAccount;
class CEconSharedObjectCache;
class CSchItemAudit;

//---------------------------------------------------------------------------------
// Purpose: Adds useful tf-specific functionality to the generic user session class
//---------------------------------------------------------------------------------
class CEconUserSession : public CGCUserSession
{
	typedef CGCUserSession BaseClass;

public:
	CEconUserSession( const CSteamID & steamID, GCSDK::CGCSharedObjectCache *pCache );
	virtual ~CEconUserSession();
	virtual bool BInit();

	// Overrides of base functions
	virtual void Run();
	virtual void MarkAccess();
	virtual bool BSetServer( const CSteamID &steamIDGS );
	virtual bool BLeaveServer();
	virtual void YieldingSOCacheReloaded();

	CEconGameAccount *GetEconGameAccount( void ) { return m_pGameAccount; }

	// Utility functions
	bool			BYieldingAddItemToUser( CEconItem *pItem, EItemAction eAction, uint32 unData );
	bool			BYieldingAddRemoveItemToTransaction( GCSDK::CSQLAccess *pSQLAccess, CEconItem *pItem, EItemAction eAction, uint32 unData );
	CEconItem *BYieldingAddCreateRandomItemToTransaction( GCSDK::CSQLAccess *pSQLAccess, CItemSelectionCriteria &criteria, EItemAction eAction, uint32 unData, eEconItemOrigin eOrigin, uint32 unInventoryToken, uint32 unFlags );
	CEconItem *BCreateRandomItem( CItemSelectionCriteria &criteria, uint32 unData, eEconItemOrigin eOrigin, uint32 unInventoryToken, uint32 unFlags );
	bool			BYieldingAddItemToTransaction( GCSDK::CSQLAccess *pSQLAccess, CEconItem *pItem, EItemAction eAction, uint32 unData );

	// Actions
	bool			BYieldingDeleteItem( CEconItem *pItem, EItemAction eAction, uint32 unData );
	CEconItem *YieldingCreateSpecificItem( uint16 usDefIndex, EItemAction eAction, uint32 unData );
	CEconItem *YieldingCreateRandomItem( CItemSelectionCriteria &criteria, EItemAction eAction, uint32 unData );
	bool			YieldingAttemptToCraft( const CEconCraftingRecipeDefinition *pRecipe, CUtlVector<CEconItem*> *vecCraftingItems, CUtlVector<CEconItem*> *vecItemsCrafted );


	void SetLastTimedRewardUpdate( RTime32 rtimeUpdated );
	void RecordRewardPoints( CGCGSSession *pGSSession );
	void YieldingDiscardExtraItems();
	void YieldingRolloverPointCap();
	void YieldingHandleExperiments();

	void SetCurrentTradeRequestID( uint32 unTradeRequestID ) { m_unCurrentTradeRequestID = unTradeRequestID; }
	uint32 GetCurrentTradeRequestID() const { return m_unCurrentTradeRequestID; }
	void OnTradeRequestInitiated();
	RTime32 GetTradeRequestLastTimeInitiated() const { return m_rtLastTradeRequest_Initiated; }
	uint32 GetNumTradeRequestsAccepted() const { return m_unNumTradeRequestsAccepted; }
	uint32 GetNumTradeRequestsDeclined() const { return m_unNumTradeRequestsDeclined; }
	void IncrementNumTradeRequestsAccepted() { ++m_unNumTradeRequestsAccepted; }
	void IncrementNumTradeRequestsDeclined() { ++m_unNumTradeRequestsDeclined; }

	uint32 GetNumBackpackSlots();

	CEconSharedObjectCache *GetEconSOCache() const { return (CEconSharedObjectCache*)GetSOCache(); }

	virtual void Dump( bool bFull = true ) const;

	struct SessionItemAudit_t
	{
		EItemAction m_eAction;
		uint32 m_unData;
		uint64 m_ulItemID;
	};

	bool BHasItemAudit( EItemAction eAction, uint32 unData );
	const CUtlVector< SessionItemAudit_t > & GetItemAudits() const { return m_vecItemAudit; }
	bool BYieldingLoadAuditHistory();
	void RecordAuditRecord( const CSchItemAudit & schAudit );
	bool BIsCachedAuditAction( EItemAction eAction );
	bool BReadAuditRecords() const { return m_bAuditRecordsRead; }

	void YieldingExpireItems();
	void YieldingExpirePreview();
	virtual void YieldingCheckItemDeletion( CEconItem &item ) {}
	virtual void YieldingModifyCraftedItemResult( GCSDK::CSQLAccess *pSQLAccess, CEconItem *pItem ) {}
	virtual bool YieldingProcessCraftParamsForResult( CItemSelectionCriteria *pItemSelectionCriteria, /*const*/ KeyValues& kvCraftParams ) { return true; }

	virtual void OnEquippedStateChange( CEconItem *pItem, bool bIsNowEquipped ) { }
	virtual bool ValidateEquippedStateChange( CEconItem *pItem, uint16 unNewClass, uint16 unNewSlot ) const { return true; }

	virtual void NotifyGiftsDistributed( int iNumGiftsDistributed ) { }

protected:
	virtual void CheckPlayOnGameServerEligibility();

private:

	// timed reward point tracking
	uint32 CalculateRewardPoints( uint32 unUserCount ) const;
	uint32 CalculateRewardPoints( ) const;
	bool BWeekShouldRollover( RTime32 unStartTime, RTime32 unEndTime );

	void RunTimedRewards();
	CEconItem* DropItem( const CTimedItemRewardDefinition *pTimedReward );

	void CheckForMessagesToBroadcast();

	// The last time this session was accessed
	RTime32 m_rTime32LastAccess;

	// tracking timed reward points
	RTime32 m_unLastTimedRewardUpdate;
	uint32 m_unLastTimedRewardProcessed;
	GCSDK::CJob *m_pPointRolloverJob;
	JobID_t m_jobIDReward;

	// Track game account 
	CEconGameAccount *m_pGameAccount;

	uint64 m_ulLastBroadcastedMessageCounter;

	// trading
	uint32 m_unCurrentTradeRequestID;
	RTime32 m_rtLastTradeRequest_Initiated;
	uint32 m_unNumTradeRequestsAccepted;
	uint32 m_unNumTradeRequestsDeclined;

	// the user's ItemAudit information for certain action types (see BYieldingLoadAuditHistory)
	CUtlVector<SessionItemAudit_t> m_vecItemAudit;
	bool m_bAuditRecordsRead;

	// item expirations
	JobID_t m_jobIDExpireItems;
	RTime32 m_rtFirstItemExpiration;
};

#endif // ECON_USER_SESSION_H
