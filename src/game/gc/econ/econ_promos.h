//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Contains code for the TF2 promo system
//
//=============================================================================

#ifndef ECON_PROMOS_H
#define ECON_PROMOS_H
#ifdef _WIN32
#pragma once
#endif

class CEconItemFactory;
class CEconItemSchema;
class CEconItemDefinition;

class CEconPromo
{
public:
	CEconPromo();
	~CEconPromo();

	bool BParseKeyValues( KeyValues *pkvConfig, CEconItemSchema &pschema );

	void SetItemsCreated( uint32 unItemsCreated ) { Assert( m_unItemsCreated == 0 ); m_unItemsCreated = unItemsCreated; }

	uint32 GetMaxItems() const { return m_unMaxItems; }
	uint32 GetKeyID() const { return m_unKeyID; }
	uint32 GetPromoID() const { return m_unPromoID; }
	uint32 GetPromoIDToReplace() const { return m_unPromoIDToReplace; }
	bool IsReplacementRequired() const { return m_bReplacementRequired; }
	bool ShouldGrantPremium() const { return m_bGrantPremium; }
	uint32 GetItemsCreated() const { return m_unItemsCreated; }
	const CEconItem *GetItem() const { return m_pItem; }
	const char *GetName() const { return m_sName; }
	bool BYieldingGetLock();
	void IncrementItemsCreated();

private:
	uint32 m_unMaxItems;
	uint32 m_unItemsCreated;
	uint32 m_unKeyID;
	uint32 m_unPromoID;
	uint32 m_unPromoIDToReplace;
	bool m_bReplacementRequired;
	bool m_bGrantPremium;
	CEconItem *m_pItem;
	CUtlString m_sName;
	GCSDK::CLock m_lock;
};


class CEconPromoManager
{
public:
	CEconPromoManager();
	~CEconPromoManager();

	bool BYieldingInit( CEconItemFactory *pFactory );
	CEconPromo *FindPromo( uint32 unPromoID );

	CUtlMap< uint32, CEconPromo * > & GetPromos() { return m_mapPromos; }
private:
	CEconItemFactory *m_pFactory;
	CUtlMap< uint32, CEconPromo * > m_mapPromos;
};

#endif
