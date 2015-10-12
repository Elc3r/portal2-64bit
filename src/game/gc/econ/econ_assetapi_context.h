//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef ECON_ASSETAPI_H
#define ECON_ASSETAPI_H
#ifdef _WIN32
#pragma once
#endif

#include "gcsdk\webapi_response.h"

#include "tier0/memdbgon.h"

using namespace GCSDK;

class CLocalizationProvider;

enum EEconContext
{
	k_EEconContextRoot				= 0, // not really game-defined. This is the root of the other contexts
	k_EEconContextOverview			= 1, // these IDs are saved in the database in Steam. They can't ever change.
	k_EEconContextBackpack			= 2,
	k_EEconContextRecipes			= 3,	
	k_EEconContextMapContribution	= 4,
	k_EEconContextDropCapRollover	= 5,
	k_EEconContextPurchases			= 6,
	k_EEconContextDuels				= 7,
	k_EEconContextTrades			= 8,
	k_EEConContextOwnedGameServers	= 9,
	k_EEconContextReplayContest		= 100,
	k_EEConContextMax				= 1024,
};
extern const char *PchNameFromEEconContext( EEconContext eValue );


enum EEconContextCategories
{
	k_EEconContextCategory_Backpack = (1 << 0),
	k_EEconContextCategory_History  = (1 << 1),
};

//-----------------------------------------------------------------------------
// Purpose: Results that can be returned from CancelCommit or RollbackCommit
//-----------------------------------------------------------------------------
enum ETradeRollbackResult
{
	k_ETradeRollback_Success = 1,				// the uncommit step was successful
	k_ETradeRollback_PermanentFailure = 2,	// the uncommit step failed and will never succeed
	k_ETradeRollback_TemporaryFailure = 3,	// the uncommit step failed, but should be retried
};

extern const char *PchNameFromETradeRollbackResult( int eValue );

struct Command_t
{
	const char *m_pchCommand;
	const char *m_pchArgument;
	uint64 m_ulAssetID;
};

class CEconContext;

typedef CEconContext *(*ContextCreationFunc_t)( void *pvServerParent );

// An asset api context type definition.
struct ContextType_t
{
	const char *m_pchName;					// name of the context
	int m_iID;								// id of the context
	ContextCreationFunc_t m_pContextFactory;// virtual constructor
};

// An asset api context.
class CEconContext
{
public:
	CEconContext( CGCEcon *pGC ) :
	  m_pGCEcon(pGC),
	  m_iCategories(0),
	  m_iTypeID(0),
	  m_bUserFacing(false)
	{}

	// Context factory handler.
	template <typename CONTEXT_TYPE, typename PARAM_TYPE>
	static CONTEXT_TYPE *AllocateContext( PARAM_TYPE *pParam )
	{
		return new CONTEXT_TYPE( pParam );
	}

	// Init.
	static bool OnInit( void );

	// Shutdown.
	static void OnUninit( void );

	// Context registration & tracking.
	static void RegisterContextType( const ContextType_t *pContextType );
	static void CreateContext( const ContextType_t *pContextType );

	// Type accessors.
	const char* GetName( void ) { return m_pContextType->m_pchName; }
	int GetID( void ) { return m_pContextType->m_iID; }

	void SetTypeID( int iTypeID ) { m_iTypeID = iTypeID; }
	void SetCategories( int iCategories ) { m_iCategories = iCategories; }
	void SetUserFacing( bool bUserFacing ) { m_bUserFacing = bUserFacing; }

	// Interface for context meta-data.
	bool IsInCategory( int iCategory ) { return (m_iCategories & iCategory) == iCategory; }
	bool IsUserFacing( void ) { return m_bUserFacing; }
	int  GetTypeID( void ) { return m_iTypeID; }

	// Interface for context queries.
	virtual void GetCommands( CWebAPIValues* pEntry, CEconSharedObjectCache *pSOCache ) {}
	virtual bool HandleCommand( const char* pchCommand, CEconSharedObjectCache *pSOCache, CHTTPRequest *pHTTPRequest, CFmtStr& sError ) { return false; }
	virtual bool GetUserHistory( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, RTime32 rtStart, RTime32 rtEnd ) { return false; }
	virtual bool GetHistoryCommandDetails( const CSteamID & steamIDPlayer, const char *pchCommand, KeyValues *pkvArguments, CWebAPIValues *pRoot ) { pRoot->CreateChildObject( "result" )->SetInt32Value( k_EResultNoMatch ); return true; }
	virtual bool HandleHistoryCommand( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, uint32 unActorAccountID, CUtlVector< Command_t > &vecCommands ) { pRoot->CreateChildObject( "result" )->SetInt32Value( k_EResultNoMatch ); return true; }
	virtual bool YldSupport_GetAssetHistory( uint64 ulItemID, CWebAPIValues *pHistory ) { return false; }
	virtual bool BYieldingGetExportedAssets( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets ) { return false; }
	virtual bool BYieldingGetAssetClass( uint64 ulAssetID, CWebAPIValues *pAsset ) { return false; }
	virtual bool BYldGetContextContents( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets, CLocalizationProvider & localizationProvider, bool bSupport ) { return false; }
	virtual bool BYieldingGetAssetClassInfo( CUtlDict< CUtlConstString > & dictValues, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider ) { return false; }

	// trading interface
	virtual bool YldTrading_SetAssetUnowned( CEconSharedObjectCache *pCache, uint64 ulAssetID, uint64 ulAmount, uint32 unAuditAction, uint64 ulAuditReference, bool bLeaveOriginal, bool bRequestRepeated, uint64 *pulNewAssetID, CUtlString & sError ) { Assert(false); sError = "YldTrading_SetAssetUnowned is Unimplemented"; return false; }
	virtual bool YldTrading_SetAssetOwned( CEconSharedObjectCache *pCache, uint64 ulAssetID, uint64 ulAmount, uint32 unAuditAction, uint64 ulAuditReference, bool bRequestRepeated, uint64 *pulNewAssetID, CUtlString & sError ) { Assert(false); sError = "YldTrading_SetAssetUnowned is Unimplemented"; return false; }

	// CD Key interface
	virtual EResult YldCDKey_GrantAsset( CEconSharedObjectCache *pSOCache, uint64 ulPaymentID, const char *pchDescription, CWebAPIValues *pAssets ) { return k_EResultFail; }
	virtual EResult YldCDKey_RevokeAsset( CEconSharedObjectCache *pSOCache, uint64 ulPaymentID, const char *pchDescription ) { return k_EResultFail; }
	virtual void YldCDKey_GetGrantOptions( CWebAPIValues *pOptions ) { }
	virtual EResult YldCDKey_ProcessTransaction( uint64 ulSteamTxnID ) { return k_EResultFail; }
protected:
	CGCEcon* m_pGCEcon;

private:
	int m_iTypeID;
	int	m_iCategories;
	bool m_bUserFacing;

	// Reference to this context's type.
	struct ContextType_t const *m_pContextType;

	friend void Context_SetContextType( CEconContext &context, const ContextType_t *pContextType );
};

//-----------------------------------------------------------------------------
// Purpose: Context registration helper.
//-----------------------------------------------------------------------------
inline void Context_SetContextType( CEconContext &context, const ContextType_t *pContextType )
{
	context.m_pContextType = pContextType;
}

//-----------------------------------------------------------------------------
// Purpose: Context registration macro.
//-----------------------------------------------------------------------------
#define REG_ECON_CONTEXT( parentclass, contextclass, contextname, contextid ) \
	CEconContext *CreateContext_##contextclass( parentclass *pParent ); \
	static const ContextType_t g_ContextType_##contextclass = { contextname, contextid, (ContextCreationFunc_t)CreateContext_##contextclass }; \
	CEconContext *CreateContext_##contextclass( parentclass *pParent ) \
	{ \
		CEconContext *context = CEconContext::AllocateContext<contextclass>( pParent ); \
		Context_SetContextType( *context, &g_ContextType_##contextclass ); \
		return context; \
	} \
	static class CRegContext_##contextclass \
	{ \
		public: \
		CRegContext_##contextclass() \
		{ \
			CEconContext::RegisterContextType( &g_ContextType_##contextclass ); \
		} \
	} g_RegContext_##contextclass;

#define VERIFY_PARAM_MSG( expr, sMsg ) \
	if( !(expr) ) \
{\
	pRoot->CreateChildObject( "success" )->SetInt32Value( false ); \
	pRoot->CreateChildObject( "error" )->SetStringValue( sMsg ); \
	return false;\
}
#define VERIFY_PARAM( expr ) VERIFY_PARAM_MSG( expr, "Param check failed: " #expr )

// Global contexts accessor.
CUtlVector<CEconContext*> &GEconContexts();

// Utility functions used by asset api jobs and contexts.
void AddAssetDescription( CWebAPIValues *pList, const char *pchName, const char *pchValue, const char *pchColor = NULL );
void AddClassEntry( CWebAPIValues *pClassArray, const char *pchName, const char *pchValue, bool bIsInstanceData = false );
void AddClassEntry( CWebAPIValues *pClassArray, const char *pchName, int64 nValue, bool bIsInstanceData = false );
void AddClassEntry( CWebAPIValues *pClassArray, const char *pchName, uint64 ulValue, bool bIsInstanceData = false );
inline void AddClassEntry( CWebAPIValues *pClassArray, const char *pchName, int32 nValue, bool bIsInstanceData = false ) { AddClassEntry( pClassArray, pchName, (int64)nValue, bIsInstanceData ); }
inline void AddClassEntry( CWebAPIValues *pClassArray, const char *pchName, uint32 unValue, bool bIsInstanceData = false ) { AddClassEntry( pClassArray, pchName, (uint64)unValue, bIsInstanceData ); }
void AddClassEntry( CWebAPIValues *pClassArray, const char *pchName, float fValue, bool bIsInstanceData = false );

#include "tier0/memdbgoff.h"

#endif // ECON_ASSETAPI_H
