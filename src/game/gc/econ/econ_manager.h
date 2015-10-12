//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: A big ole singleton to hold all sorts of economy data on the GC
//
//=============================================================================

#ifndef ECON_MANAGER_H
#define ECON_MANAGER_H
#ifdef _WIN32
#pragma once
#endif

#include "utlhashtable.h"
#include "econ_item_constants.h"
#include "econ_trading_session.h"
#include "econ_item_factory.h"
#include "econ_store.h"
#include "econ/econ_promos.h"
#include "econ/econ_packageitems.h"
#include "econ/econ_autogrants.h"
#include "econ/game_item_schema.h"

void StartStoreSettlementJob();

class CTradingSession;
class CEconSharedObjectCache;
class CEconUserSession;

struct GCTradeRequestsContainer
{
	GCTradeRequestsContainer(){}
	GCTradeRequestsContainer( const GCTradeRequestsContainer& rhs)
	{
		m_vecTradeRequests = rhs.m_vecTradeRequests;
	}
	CUtlVector< uint32 > m_vecTradeRequests;
};


class CEconManager
{
public:
	typedef CUtlMap< uint32, CTradingSession*, int > tTradingSessionsByUserAccountID;
	typedef CUtlVector< CTradingSession* > tTradingSessions;
	typedef CUtlMap< uint32, TradeRequest_t, int > tTradeRequestsMapByID;
	typedef CUtlVector< uint32 > tTradeRequestVector;
	typedef CUtlMap< uint32, GCTradeRequestsContainer, int > tTradeRequestForUserMap;
	typedef CUtlHashtable< uint32, CUtlVector< item_definition_index_t > > tSteamWorkshopItemsByContributor;

	CEconManager( );
	virtual ~CEconManager( );

	bool OnInit();
	void OnUninit();
	bool OnMainLoopOncePerFrame( CLimitTimer &limitTimer );
	bool BYieldingFinishStartup();
	bool BYieldingLoadIndividualSOCache( CEconSharedObjectCache *pSOCache );
	void CleanupUserSession( CEconUserSession *pUserSession );
	void Dump() const;

	GameItemSchema_t * GetItemSchema() { return &m_factory.GetSchema(); }
	CEconItemFactory & GetItemFactory() { return m_factory; }
	CEconPromoManager & GetPromoManager() { return m_promos; }
	CEconPackageItemManager & GetPackageItemManager() { return m_packageItems; }
	CEconAutogrants & GetAutogrants() { return m_autogrants; }

	const CEconStorePriceSheet *GetPriceSheet() const { return &m_PriceSheet; }
	const CUtlBuffer *GetSerializedPriceSheet() const { return &m_bufSerializedPriceSheet; }
	const RTime32 GetPriceSheetLastModified() const { return m_rtPriceSheetLastModified; }
	uint64 GetNextOrderID() { return ++m_ulNextOrderID; }

	const CUtlBuffer *GetSerializedItemsGame() const { return &m_bufSerializedItemsGame; }
	const uint32 GetItemsGameVersion() const { return m_unItemsGameVersion; }
	const RTime32 GetItemsGameLastModified() const { return m_rtItemsGameLastModified; }
	const char *GetItemsGameURL() const { return m_szItemsGameURL; }
	
	void YieldingGrantMissingItems( const CSteamID &steamID );
	void YieldingGrantMissingAchievementItems( CEconUserSession *pSession );
	void YieldingGrantSteamWorkshopContributionItems( CEconUserSession *pSession );
	void YieldingAwardAchievementItems( CEconUserSession *pSession, CGCGameBase::AchievementEarned_t *rAchievementEarned, uint32 cAchievementEarned );	


	// trading
	CTradingSession *GetTradingSessionByUser( const CSteamID &steamID );
	CTradingSession *CreateTradingSession( const CSteamID &steamIDPartyA, const CSteamID &steamIDPartyB );
	void DeleteTradingSession( CTradingSession *pTradingSession );
	bool BCancelTradingSession( CTradingSession *pTradingSession );

	bool HasTradeRequest( uint32 unTradeRequestID );
	TradeRequest_t *GetTradeRequest( uint32 unTradeRequestID );
	uint32 CreateTradeRequest( const CSteamID &steamIDPartyA, const CSteamID &steamIDPartyB );
	void DeleteTradeRequest( uint32 unTradeRequestID );
	tTradeRequestVector *GetTradeRequestsForUser( const CSteamID &steamID );
	void RemoveTradeRequestForUser( const CSteamID &steamID, uint32 unTradeRequestID );
	void DeleteAllTradeRequestsForUser( const CSteamID &steamID );

	void YieldingLoadForeignItems( CEconSharedObjectCache *pSOCache, bool bVerbose = false );

	bool BCleanupUserProvidedString( wchar_t *wchUserProvidedString );
	bool BCleanupUserProvidedString( char *pchUserProvidedString, uint32 cubBuffer );

	void AddSteamWorkshopContributor( uint32 unAccountID, item_definition_index_t nItemDefIdx );
	void GetSteamWorkshopContributions( uint32 unAccountID, CUtlVector<item_definition_index_t> &vecItemDefIDs );

private:
	bool BYieldingFinishStartup_Experiments();
	bool BYieldingFinishStartup_SteamWorkshop();
	bool BYieldingFinishStartup_ExportPaymentRules();
	void ExpireTradingSessions();
	void YieldingConvertPackageItemGrants( CEconUserSession *pSession );
	bool BYieldingConvertPackageItem( GCSDK::CSQLAccess & sqlAccess, CEconUserSession *pSession, const CUtlVector< uint64 > & vecItemIDs, uint32 unData );
	void YieldingLoadForeignItemsForApp( AppId_t unAppID, const CUtlVector< CSchForeignItem > & vecForeignItems, CEconSharedObjectCache *pSOCache, bool bVerbose );

	CTFEconItemFactory m_factory;
	CEconPromoManager m_promos;
	CEconPackageItemManager m_packageItems;
	CEconAutogrants m_autogrants;

	CEconStorePriceSheet m_PriceSheet;
	CUtlBuffer m_bufSerializedPriceSheet;
	RTime32 m_rtPriceSheetLastModified;

	CUtlBuffer m_bufSerializedItemsGame;
	uint32 m_unItemsGameVersion;
	RTime32 m_rtItemsGameLastModified;
	char m_szItemsGameURL[512];

	RTime32 m_rtLastSyncMicrotransactions;
	JobID_t m_jobIDSyncMicrotransactions;

	uint64	m_ulNextOrderID;

	RTime32 m_rtLastCheckTradingSessions;
	tTradingSessionsByUserAccountID m_mapTradingSessionsByUserAccountID;
	tTradingSessions m_vecTradingSessions;
	uint32 m_unTradeRequestCounter;
	tTradeRequestsMapByID m_mapTradeRequestsByID;
	tTradeRequestForUserMap m_mapTradeRequestsForUser;

	tSteamWorkshopItemsByContributor m_hashTableItemsByContributors;

	RTime32 m_rtLastSettlement;


};

extern CEconManager *GEconManager();

//-----------------------------------------------------------------------------
// We are having issues where items are getting added to the CGCSharedObjectCache of 
// other users.
//-----------------------------------------------------------------------------
void AddObject_Validated( CGCSharedObjectCache *pSOCache, CEconItem *pItem, const char* pFile, int iLine );
void DestroyObject_Validated( CGCSharedObjectCache *pSOCache, CEconItem *pItem, const char* pFile, int iLine );

#define ADDOBJECT( pSOCache, pItem ) AddObject_Validated( pSOCache, pItem, __FILE__, __LINE__ )
#define DESTROYOBJECT( pSOCache, pItem ) DestroyObject_Validated( pSOCache, pItem, __FILE__, __LINE__ )


//-----------------------------------------------------------------------------
// Purpose: Runs grant missing achievement items on a user with a random delay.
//	Used to do it at session login and to spread out the load at login surge.
//-----------------------------------------------------------------------------
class CGCJobDelayedGrantMissingItems : public CGCGameBaseJob
{
public:
	CGCJobDelayedGrantMissingItems( const CSteamID & steamID ) : CGCGameBaseJob( GGCGameBase() ), m_steamID( steamID ) { }
	bool BYieldingRunGCJob()
	{
		MEM_ALLOC_CREDIT_("StartPlaying - GrantMissingItems" );

		GEconManager()->YieldingGrantMissingItems( m_steamID );
		return true;
	}
private:
	CSteamID m_steamID;
};




#endif // ECON_MANAGER_H
