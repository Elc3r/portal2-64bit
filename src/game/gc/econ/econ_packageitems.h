//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Contains code for the TF2 promo system
//
//=============================================================================

#ifndef ECON_PACKAGEITEMS_H
#define ECON_PACKAGEITEMS_H
#ifdef _WIN32
#pragma once
#endif

#include "gcsdk/gcbase.h"
#include "econ/econ_user_session.h"

class CEconItemFactory;
class CEconItemSchema;
class CEconItemDefinition;

class CEconPackageItem
{
public:
	CEconPackageItem();
	~CEconPackageItem();

	bool BParseKeyValues( KeyValues *pkvConfig, CEconItemSchema &pschema, CUtlVector< CUtlString > & vecErrors );

	uint32 GetID() const { return m_unID; }
	const char *GetName() const { return m_sName; }

	void GrantOrRevokeItems( CEconItemFactory *pFactory, CEconUserSession *pSession, const CUtlVector< GCSDK::PackageLicense_t > & vecLicenses, GCSDK::CSQLAccess & sqlAccess, CUtlVector< CEconItem *> & vecItemsToAdd, CUtlVector< CEconItem *> & vecItemsToRemove );
	EResult GrantItemsForCDKey( CEconItemFactory *pFactory, const CSteamID & steamID, uint64 ulPaymentID, GCSDK::CSQLAccess & sqlAccess, CUtlVector< CEconItem * > & vecItemsToAdd );

private:
	void FindUnmatchedGrants( CEconUserSession *pSession, CUtlVector< const CEconUserSession::SessionItemAudit_t * > & vecAudit );
	void GrantItems( CEconItemFactory *pFactory, CEconUserSession *pSession, GCSDK::CSQLAccess & sqlAccess, CUtlVector< CEconItem *> & vecItemsToAdd );
	void RevokeItems( CEconUserSession *pSession, GCSDK::CSQLAccess & sqlAccess, CUtlVector< CEconItem *> & vecItemsToRemove );

	uint32 m_unID;
	CUtlVector< CEconItem *> m_vecTemplateItems;

	struct PackageDateRange_t
	{
		uint32 m_unPackageID;
		uint32 m_unCategory;
		RTime32 m_rtimeActive;
		RTime32 m_rtimeStart;
		RTime32 m_rtimeEnd;
	};

	CUtlVector< PackageDateRange_t > m_vecPackages;
	const CEconItemDefinition *m_pItemDefinition;
	CUtlString m_sName;

	// number of non-zero categories that are present in the package list
	uint32 m_unCategoryCount;  
};


class CEconPackageItemManager
{
public:
	CEconPackageItemManager();
	~CEconPackageItemManager();

	bool BYieldingInit( CEconItemFactory *pFactory );
	void OnUninit( );
	const char *GetPackageName( uint32 unID ) const;
	uint32 GetPackageCount() const { return m_vecPackages.Count(); }
	const char *GetPackageNameByIndex( uint unIndex ) { return m_vecPackages[ unIndex ]->GetName(); }

	void YieldingGrantItems( CEconUserSession *pSession );
	EResult YldGrantPackageForCDKey( CEconSharedObjectCache *pSOCache, uint64 ulPaymentID, const char *pchDescription, CUtlVector< uint64 > & vecAssetIDs );
	EResult YldRevokePackageForCDKey( CEconSharedObjectCache *pSOCache, uint64 ulPaymentID, const char *pchDescription );

private:
	CEconPackageItem *FindPackageByName( const char *pchPackageName );

	CEconItemFactory *m_pFactory;
	CUtlVector< CEconPackageItem * > m_vecPackages;
};

#endif
