 //========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CTFSharedObjectCache object
//
// $NoKeywords: $
//=============================================================================//

#ifndef TF_SHAREDOBJECTCACHE_H
#define TF_SHAREDOBJECTCACHE_H

#include "econ/econ_sharedobjectcache.h"

#include "tf_player_info.h"

class CEconItem;
namespace GCSDK { class CISubscriberMessageFilter; }

enum ETFSOTypeFlags
{
	k_TF_SOFlag_EquippedItems		= GCSDK::k_SOFlag_LastFlag << 1,
	k_TF_SOFlag_ItemsForTrading		= GCSDK::k_SOFlag_LastFlag << 2,
};

class CTFSharedObjectTypeCache : public GCSDK::CGCSharedObjectTypeCache
{
	DECLARE_CLASS_MEMPOOL( CTFSharedObjectTypeCache );
public:
	typedef GCSDK::CGCSharedObjectTypeCache Base;

	CTFSharedObjectTypeCache( int nTypeID, const GCSDK::CSharedObjectContext & context ) : Base( nTypeID, context ) {}

};


//---------------------------------------------------------------------------------
// Purpose: Version of the CGCSharedObjectCache that provides TF specifci economy features.
//---------------------------------------------------------------------------------
class CTFSharedObjectCache : public CEconSharedObjectCache
{
#ifdef GC_DLL
	DECLARE_CLASS_MEMPOOL( CTFSharedObjectCache );
#endif

public:
	CTFSharedObjectCache( const CSteamID & steamIDOwner );
	virtual ~CTFSharedObjectCache();

	CTFPlayerInfo *GetPlayerInfo() const { return GetSingleton<CTFPlayerInfo>(); }

	// Item sorting.
	virtual void GenerateSortItemComparators( int iSortType, CUtlVector<comparitorFunc_t> *out_pVecComparitors ) const;
	virtual void AddSortItemCommonComparators( CUtlVector<comparitorFunc_t> *out_pVecComparitors ) const;
	virtual bool OrderItemsInBackpack( const CUtlVector<CEconItem *>& vecSortedItemsList );

	virtual uint32 CalcSendFlags( const CSteamID &steamID ) const;
	virtual const GCSDK::CISubscriberMessageFilter &GetSubscriberMessageFilter();

	// @todo remove once we have cross-game trading
	virtual void SetTradingPartner( const CSteamID &steamID );

protected:
	GCSDK::CSharedObjectTypeCache *CreateTypeCache( int nClassID ) const ;

	
};

#endif // TF_SHAREDOBJECTCACHE
