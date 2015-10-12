 //========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CEconSharedObjectCache object
//
// $NoKeywords: $
//=============================================================================//

#ifndef ECON_SHAREDOBJECTCACHE_H
#define ECON_SHAREDOBJECTCACHE_H

#include "gcsdk/gc_sharedobjectcache.h"

#include "econ_game_account.h"
#include "econ_game_account_client.h"

// Used for comparing items for sorting in SO caches.
typedef int (*comparitorFunc_t)( const CEconItem *, const CEconItem * );

//---------------------------------------------------------------------------------
// Purpose: Version of the CGCSharedObjectCache that provides economy features.
//---------------------------------------------------------------------------------
class CEconSharedObjectCache : public GCSDK::CGCSharedObjectCache
{
public:
	CEconSharedObjectCache( const CSteamID & steamIDOwner );
	virtual ~CEconSharedObjectCache();

	// permissions
	bool BHasTemporaryTradeBan() const;
private:
	bool BAllowedToTrade( bool bInitiator, uint32 *out_peTradeDisallowReason ) const;	// are we allowed to trade at all? Guaranteed to write to out_peTradeDisallowReason if returning false.
public:
	// Are we allowed to send a trade request? This is also used to mean "is this SO cache
	// allowed to have outgoing items as part of a trade?". This is guaranteed to call
	// BAllowedToTrade().
	bool BAllowedToInitiateTrade( uint32 *out_peTradeDisallowReason ) const;
	bool BAllowedToRespondToTrade( uint32 *out_peTradeDisallowReason ) const;	// are we allowed to respond to a trade request (will call BAllowedToTrade())

	bool BAllowedToGiftItems() const;
	bool BAllowedToCraft() const;
	bool BAllowedToShop() const;
	bool BAllowedToGainItems_SteamWorkshopContributions() const;
	bool BAllowedToGainItems_Achievements() const;
	bool BAllowedToGainItems_TimedRewards() const;
	bool BAllowedToGainItems_PackageSubscriptions() const;
	bool BAllowedToGainItems_AutoGrants() const;
	bool BAllowedToGainItems_Gifts() const;
	bool BAllowedToDeleteItems() const;
	bool BAllowedToUseTools() const;
	bool BAllowedToPlayOnGameServers( const class CEconGameAccountClient *pGameAccountClient = NULL ) const;
	bool BAllowedToCreateOwnedGameServerAccount() const;
	bool BAllowedToCoach() const;

	// "flags" from which permisions are derived
	void SetIsVACBanned( bool bIsVACBanned ) { m_bIsVACBanned = bIsVACBanned; }
	void SetIsSchoolAccount( bool bIsSchoolAccount ) { m_bIsSchoolAccount = bIsSchoolAccount; }
	void SetIsCafeAccount( bool bIsCafeAccount ) { m_bIsCafeAccount = bIsCafeAccount; }
	bool GetIsFreeAccount() const;
	void SetIsLimited( bool bIsLimited ) { m_bIsLimited = bIsLimited; }
	bool GetIsLimited() const { return m_bIsLimited; }

	// temporary to prevent trading in Steam Trading and inside TF2
	void SetIsLockedForTrading( const bool bLocked ) { m_bIsLockedForTrading = bLocked; }
	bool BIsLockedForTrading() const { return m_bIsLockedForTrading; }

	// Returns the number of backpack slots allowed for this user
	uint32 GetNumBackpackSlots() const;

	// Returns the number of backpack slots allowed for this user, but assumes they are a premium account.
	// This is useful if we are checking for available backpack slots for a user who has a free account, but want
	// to know how many slots will be available once they upgrade and get the additional space.
	uint32 GetNumBackpackSlotsAsPremiumAccount() const;

	// finds an item by ID
	CEconItem *FindItem( uint64 ulItemID );
	CEconItem *FirstFirstItemForOriginalID( uint64 ulOriginalID );

	CEconGameAccount *GetGameAccount() const { return GetSingleton<CEconGameAccount>(); }
	CEconGameAccountClient *GetGameAccountClient() const { return GetSingleton<CEconGameAccountClient>(); }

	// Sort the passed-in list of items in-place and return whether or not the sort was successful.
	// This is not meant to be manipulated by subclasses. To support additional sort orders, etc., see
	// "GenerateSortItemComparators".
	bool SortItems( CUtlVector<CEconItem *>& vecSortedItemsList, int iSortType );

	// Given a sort type, fill the array with a list of prioritized sorters. The sorters will be run in order
	// and only to the extent that they're needed. For example, saying "sort by name", "sort by level" will sort
	// first by name, and will then sort any items with the same name by level. Having duplicate entries is sort
	// of silly but won't cause any problems.
	virtual void GenerateSortItemComparators( int iSortType, CUtlVector<comparitorFunc_t> *out_pVecComparitors ) const;

	// Generate a list of common comparitors that should be used to resolve conflicts on all sorts.
	virtual void AddSortItemCommonComparators( CUtlVector<comparitorFunc_t> *out_pVecComparitors ) const;

	// Each game can have a different in-memory format for each game. This takes in a list of
	// items in order and allows the game-specific code to convert that order into a bit pattern
	// for each item. This returns whether or not any items changed position.
	//
	// The default implementation of this just leaves all the items in their current positions and is
	// almost definitely not what you want. This is meant to be implemented in subclasses but can't be
	// pure-virtual because some parts of the code rely on being able to construct a CEconSharedObjectCache
	// instance.
	virtual bool OrderItemsInBackpack( const CUtlVector<CEconItem *>& vecSortedItemsList );

private:
	uint32 GetNumBackpackSlots( bool bIsFreeAccount ) const;

	bool m_bIsVACBanned:1,
		 m_bIsSchoolAccount:1,
		 m_bIsCafeAccount:1,
	     m_bIsLimited:1,
		 m_bIsLockedForTrading:1;
};

#endif // ECON_SHAREDOBJECTCACHE
