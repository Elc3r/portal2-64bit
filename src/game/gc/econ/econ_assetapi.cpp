//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with the asset api.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "econ_assetapi_context.h"
#include "localization_provider.h"
#include "gcsdk/accountdetails.h"
#include "econ_jobs_store.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern const char *k_AssetColorRed;
extern const char *k_AssetColorGreen;
extern const char *k_AssetColorWhite;

//-----------------------------------------------------------------------------
// Utility Macros & Functions
//-----------------------------------------------------------------------------

uint32 GetItemOwnerAccountID( uint64 ulItemID )
{
	CSQLAccess sqlAccess;
	uint32 unOwner;
	sqlAccess.AddBindParam( ulItemID );
	if( !sqlAccess.BYieldingExecuteScalarUint32( "get item owner", "SELECT AccountID FROM Item WHERE ID=?", &unOwner ) )
	{
		return 0xFFFFFFFF;
	}

	return unOwner;
}

//-----------------------------------------------------------------------------
// Purpose: Helper function to safely get a backpack context from an index that might be invalid.
//-----------------------------------------------------------------------------
inline CEconContext *GetEconContext( EEconContext eContext )
{
	if( GEconContexts().Count() > eContext && eContext >= 0 )
		return GEconContexts()[ eContext ];
	else
		return NULL;
}

//-----------------------------------------------------------------------------
// All APIs for item access & related jobs.
//-----------------------------------------------------------------------------

BEGIN_GCWEB_INTERFACE_BLOCK( IEconAssets )

	DECLARE_GCWEBAPI_METHOD( "GetContexts", 1, k_EHTTPMethodGET, "CEconJobGetContexts", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "steamid", k_EWebApiParamTypeUInt64, "The Steam ID to fetch items for" );
		REQUIRED_GCWEBAPI_PARAM( "parent", k_EWebApiParamTypeUInt64, "The parent context to fetch children for" );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "ContextCommand", 1, k_EHTTPMethodPOST, "CEconJobContextCommand", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "steamid", k_EWebApiParamTypeUInt64, "The steam ID to operate on" );
		REQUIRED_GCWEBAPI_PARAM( "command", k_EWebApiParamTypeString, "The command to run on that asset" );
		REQUIRED_GCWEBAPI_PARAM( "contextid", k_EWebApiParamTypeUInt64, "The context to fetch history for" );
		REQUIRED_GCWEBAPI_PARAM( "actorid", k_EWebApiParamTypeUInt32, "A unique 32 bit ID for the support person executing the command" );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "GetContextContents", 1, k_EHTTPMethodGET, "CEconJobGetContextContents", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "steamid", k_EWebApiParamTypeUInt64, "The Steam ID to fetch assets for" );
		REQUIRED_GCWEBAPI_PARAM( "contextid", k_EWebApiParamTypeUInt64, "The context to fetch assets for");
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "GetExportedAssets", 1, k_EHTTPMethodGET, "CEconJobGetExportedAssets", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "steamid", k_EWebApiParamTypeUInt64, "The Steam ID to fetch assets for" );
		REQUIRED_GCWEBAPI_PARAM( "contextid", k_EWebApiParamTypeUInt64, "The context ID to fetch assets for" );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "GetUserHistory", 1, k_EHTTPMethodGET, "CEconJobGetUserHistory", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "steamid", k_EWebApiParamTypeUInt64, "The Steam ID to fetch history for" );
		REQUIRED_GCWEBAPI_PARAM( "contextid", k_EWebApiParamTypeUInt64, "The context to fetch history for" );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "AssetCommand", 1, k_EHTTPMethodPOST, "CEconJobAssetCommand", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "assetid", k_EWebApiParamTypeUInt64, "The asset ID to operate on" );
		REQUIRED_GCWEBAPI_PARAM( "command", k_EWebApiParamTypeString, "The command to run on that asset" );
		REQUIRED_GCWEBAPI_PARAM( "contextid", k_EWebApiParamTypeUInt64, "The context to fetch history for" );
		REQUIRED_GCWEBAPI_PARAM( "actorid", k_EWebApiParamTypeUInt32, "A unique 32 bit ID for the support person executing the command" );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "GetHistoryCommandDetails", 1, k_EHTTPMethodGET, "CEconJobGetHistoryCommandDetails", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "steamid", k_EWebApiParamTypeUInt64, "The steam ID of the account to operate on" );
		REQUIRED_GCWEBAPI_PARAM( "command", k_EWebApiParamTypeString, "The command to run on that asset" );
		REQUIRED_GCWEBAPI_PARAM( "contextid", k_EWebApiParamTypeUInt64, "The context to fetch history for" );
		REQUIRED_GCWEBAPI_PARAM( "arguments", k_EWebApiParamTypeString, "The arguments that were provided with the command in the first place" );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "HistoryExecuteCommands", 1, k_EHTTPMethodPOST, "CEconJobHistoryExecuteCommands", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "steamid", k_EWebApiParamTypeUInt64, "The asset ID to operate on" );
		REQUIRED_GCWEBAPI_PARAM( "contextid", k_EWebApiParamTypeUInt64, "The context to fetch history for" );
		REQUIRED_GCWEBAPI_PARAM( "actorid", k_EWebApiParamTypeUInt32, "A unique 32 bit ID for the support person executing the command" );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "SupportGetAssetHistory", 1, k_EHTTPMethodGET, "CEconJobSupportGetAssetHistory", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "assetid", k_EWebApiParamTypeUInt64, "The asset ID to operate on" );
		REQUIRED_GCWEBAPI_PARAM( "contextid", k_EWebApiParamTypeUInt64, "The context to fetch history for" );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "GetAssetClass", 1, k_EHTTPMethodGET, "CEconJob_GetAssetClass", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "contextid", k_EWebApiParamTypeUInt64, "The context to fetch inventory for" );
		REQUIRED_GCWEBAPI_PARAM( "asset_count", k_EWebApiParamTypeUInt32, "Number of assets requested." );
		REQUIRED_GCWEBAPI_PARAM( "asset0", k_EWebApiParamTypeUInt64, "Asset ID of the Nth asset. There will always be at least one." );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "GetAssetClassInfo", 1, k_EHTTPMethodGET, "CEconJob_GetAssetClassInfo", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "class_count", k_EWebApiParamTypeUInt32, "Number of asset classes to parse. There will always be at least one." );
		REQUIRED_GCWEBAPI_PARAM( "class_name0", k_EWebApiParamTypeString, "Name of the Nth asset class. There will always be at least one." );
		REQUIRED_GCWEBAPI_PARAM( "class_value0", k_EWebApiParamTypeString, "Value of the Nth asset class. There will always be at least one." );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "TradeSetUnowned", 1, k_EHTTPMethodPOST, "CEconJob_TradeSetUnowned", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "owner", k_EWebApiParamTypeUInt64, "The steam ID of the current owner of the asset" );
		OPTIONAL_GCWEBAPI_PARAM( "assetid", k_EWebApiParamTypeUInt64, "The ID of the asset to make unowned" );
		OPTIONAL_GCWEBAPI_PARAM( "currencyid", k_EWebApiParamTypeUInt32, "The ID of the currency type to make unowned" );
		REQUIRED_GCWEBAPI_PARAM( "contextid", k_EWebApiParamTypeUInt64, "The ID of the context that asset or currency is in" );
		OPTIONAL_GCWEBAPI_PARAM( "amount", k_EWebApiParamTypeUInt64, "The number of assets from this stack or amount of currency to set to unowned" );
		REQUIRED_GCWEBAPI_PARAM( "audit_action", k_EWebApiParamTypeUInt32, "A 32-bit number representing the reason this asset is being set to unowned" );
		REQUIRED_GCWEBAPI_PARAM( "audit_reference", k_EWebApiParamTypeUInt64, "A 64-bit reference number for the event that's causing this asset to be unowned" );
		OPTIONAL_GCWEBAPI_PARAM( "leave_original", k_EWebApiParamTypeBool, "True if the asset server is being asked to leave the original asset in place as part of a one-sided rollback" );
		OPTIONAL_GCWEBAPI_PARAM( "request_repeated", k_EWebApiParamTypeBool, "True if the econ server believes it has made this request already. If the call is in fact a duplicate the asset server should return exactly what it did the first time." );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "TradeSetOwned", 1, k_EHTTPMethodPOST, "CEconJob_TradeSetOwned", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "owner", k_EWebApiParamTypeUInt64, "The steam ID of the new owner of the asset" );
		OPTIONAL_GCWEBAPI_PARAM( "assetid", k_EWebApiParamTypeUInt64, "The ID of the asset to make owned" );
		OPTIONAL_GCWEBAPI_PARAM( "currencyid", k_EWebApiParamTypeUInt32, "The ID of the currency type to make owned" );
		REQUIRED_GCWEBAPI_PARAM( "contextid", k_EWebApiParamTypeUInt64, "The ID of the context that asset is in" );
		OPTIONAL_GCWEBAPI_PARAM( "amount", k_EWebApiParamTypeUInt64, "The number of assets from this stack to set to owned" );
		REQUIRED_GCWEBAPI_PARAM( "audit_action", k_EWebApiParamTypeUInt32, "A 32-bit number representing the reason this asset is being set to owned" );
		REQUIRED_GCWEBAPI_PARAM( "audit_reference", k_EWebApiParamTypeUInt64, "A 64-bit reference number for the event that's causing this asset to be owned" );
		OPTIONAL_GCWEBAPI_PARAM( "request_repeated", k_EWebApiParamTypeBool, "True if the econ server believes it has made this request already. If the call is in fact a duplicate the asset server should return exactly what it did the first time." );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "CDKeyProcessTransaction", 1, k_EHTTPMethodPOST, "CEconJob_CDKeyProcessTransaction", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "transid", k_EWebApiParamTypeUInt64, "The transaction ID of the transaction to process immediately" );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "StartWebAssetTransaction", 1, k_EHTTPMethodPOST, "CEconJob_StartWebAssetTransaction", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "steamid", k_EWebApiParamTypeUInt64, "The user's steam ID" );
		REQUIRED_GCWEBAPI_PARAM( "currency", k_EWebApiParamTypeString, "The currency for the transaction as a string" );
		REQUIRED_GCWEBAPI_PARAM( "language", k_EWebApiParamTypeString, "The user's local language" );
		OPTIONAL_GCWEBAPI_PARAM( "referrer", k_EWebApiParamTypeString, "The referring URL, if any" );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "FinalizeWebAssetTransaction", 1, k_EHTTPMethodPOST, "CEconJob_FinalizeWebAssetTransaction", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "steamid", k_EWebApiParamTypeUInt64, "The user's steam ID" );
		REQUIRED_GCWEBAPI_PARAM( "txnid", k_EWebApiParamTypeString, "The transaction ID" );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "GetAssetPrices", 1, k_EHTTPMethodGET, "CEconJob_GetAssetPrices", k_EWebApiPriv_PublisherKeyOwnsApp )
		OPTIONAL_GCWEBAPI_PARAM( "currency", k_EWebApiParamTypeString, "The currency to filter for" );
		OPTIONAL_GCWEBAPI_PARAM( "language", k_EWebApiParamTypeString, "The user's local language" );
	END_GCWEBAPI_METHOD()

END_GCWEB_INTERFACE_BLOCK( IEconAssets )


//-----------------------------------------------------------------------------
// Purpose: WebAPI GetContexts handler class
//-----------------------------------------------------------------------------
class CEconJobGetContexts : public CWebAPIJob
{
public:
	CEconJobGetContexts( CGCEcon *pGC ) : CWebAPIJob( pGC ) {}
	virtual ~CEconJobGetContexts() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "GetContexts" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGetContextsV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetContextsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );
};
REG_WEBAPI_JOB( CGCEcon, CEconJobGetContexts, "CEconJobGetContexts", k_EServerTypeGC ) 

//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GetContexts
//-----------------------------------------------------------------------------
bool CEconJobGetContexts::BYieldingHandleGetContextsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	uint64 unParentContext = pHTTPRequest->GetGETParamUInt64( "parent", 0  );
	VERIFY_PARAM( unParentContext == k_EEconContextRoot );

	const char *pchCategory = pHTTPRequest->GetGETParamString( "category", NULL );
	VERIFY_PARAM( pchCategory );

	CSteamID steamIDPlayer = pHTTPRequest->GetGETParamUInt64( "SteamID", 0 );

	VERIFY_PARAM( steamIDPlayer.IsValid() );
	VERIFY_PARAM( steamIDPlayer.BIndividualAccount() );
	
	CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache *)m_pGC->YieldingFindOrLoadSOCache( steamIDPlayer );
	VERIFY_PARAM_MSG( pSOCache, CFmtStr( "Unable to load items for %s", steamIDPlayer.Render() ) );

	ELanguage eLang = k_Lang_English;
	const char *pchLanguage = pHTTPRequest->GetGETParamString( "language", "" );
	if( *pchLanguage )
	{
		eLang = PchLanguageICUCodeToELanguage( pchLanguage );
	}

	// Select the category enum based on supplied arguments.
	int iContextCategory = k_EEconContextCategory_Backpack;
	if( !Q_stricmp( pchCategory, "history" ) )
	{
		iContextCategory = k_EEconContextCategory_History;
	}
	bool bGetCommands = pHTTPRequest->GetGETParamBool( "commands", true );

	pRoot->SetChildBoolValue( "success", true );
	CWebAPIValues *pContexts = pRoot->CreateChildArray( "contexts", "context" );

	// Iterate through the registered contexts and add them to the result set.
	for ( int i=0; i<GEconContexts().Count(); i++ )
	{
		CEconContext *pContext = GEconContexts()[i];

		if ( !pContext )
			continue;

		// Only display contexts relevant to the request category.
		if ( !pContext->IsInCategory( iContextCategory ) )
			continue;

		CWebAPIValues *pContextEntry = pContexts->AddChildObjectToArray();
		pContextEntry->CreateChildObject( "id" )->SetUInt64Value( pContext->GetID() );
		pContextEntry->CreateChildObject( "name" )->SetStringValue( pContext->GetName() );
		pContextEntry->CreateChildObject( "nested" )->SetBoolValue( false );

		if ( bGetCommands )
		{
			pContext->GetCommands( pContextEntry, pSOCache );
		}

		CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( pContext->GetTypeID() );
		pContextEntry->CreateChildObject( "asset_count" )->SetUInt32Value( pTypeCache ? pTypeCache->GetCount() : 0 );
		pContextEntry->CreateChildObject( "user_facing" )->SetBoolValue( pContext->IsUserFacing() );

	}

	// include global trading privileges
	if( !Q_stricmp( pchCategory, "trading" ) )
	{
		uint32 eTradeRestrictionReason;
		if( !pSOCache->BAllowedToRespondToTrade( &eTradeRestrictionReason ) )
		{
			pRoot->SetChildStringValue( "trade_permissions", "NONE" );
		}
		else if( !pSOCache->BAllowedToInitiateTrade( &eTradeRestrictionReason ) )
		{
			pRoot->SetChildStringValue( "trade_permissions", "RECEIVEONLY" );
		}
		else
		{
			pRoot->SetChildStringValue( "trade_permissions", "FULL" );
			eTradeRestrictionReason = k_EGCMsgInitiateTradeResponse_Accepted;
		}
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: WebAPI ContextCommand handler class
//-----------------------------------------------------------------------------
class CEconJobContextCommand : public CWebAPIJob
{
public:
	CEconJobContextCommand( CGCEcon *pGC ) : CWebAPIJob( pGC ) {}
	virtual ~CEconJobContextCommand() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "ContextCommand" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleContextCommandV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleContextCommandV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );
};
REG_WEBAPI_JOB( CGCEcon, CEconJobContextCommand, "CEconJobContextCommand", k_EServerTypeGC ) 


//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of ContextCommand
//-----------------------------------------------------------------------------
bool CEconJobContextCommand::BYieldingHandleContextCommandV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	CSteamID steamID( pHTTPRequest->GetPOSTParamUInt64( "steamid", 0 ) );
	const char *pchCommand = pHTTPRequest->GetPOSTParamString( "command", "UNKNOWN" );

	CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache*)m_pGC->YieldingGetLockedSOCache( steamID );
	if( !pSOCache )
	{
		pRoot->SetChildBoolValue( "success", false );
		pRoot->CreateChildObject( "error" )->SetStringValue( CFmtStr( "Unable to get SO cache for %s", steamID.Render() ) );
		return false;
	}

	EEconContext eContext = (EEconContext) pHTTPRequest->GetPOSTParamUInt64( "contextid", 0 );
	CEconContext *pContext = GetEconContext( eContext );
	if ( !pContext )
	{
		pRoot->SetChildBoolValue( "success", false );
		pRoot->CreateChildObject( "error" )->SetStringValue( CFmtStr( "No context available %i", eContext ) );
		return false;
	}

	CFmtStr sError;
	bool bSuccess = pContext->HandleCommand( pchCommand, pSOCache, pHTTPRequest, sError );
	if ( bSuccess )
	{
		pRoot->SetChildBoolValue( "success", true );
	}
	else
	{
		pRoot->SetChildBoolValue( "success", false );
		pRoot->CreateChildObject( "error" )->SetStringValue( sError );
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: WebAPI GetPlayerItems handler class
//-----------------------------------------------------------------------------
class CEconJobGetExportedAssets : public CWebAPIJob
{
public:
	CEconJobGetExportedAssets( CGCEcon *pGC ) : CWebAPIJob( pGC ) {}
	virtual ~CEconJobGetExportedAssets() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "GetExportedAssets" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGetExportedAssetsV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

		bool BYieldingHandleGetExportedAssetsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

};


REG_WEBAPI_JOB( CGCEcon, CEconJobGetExportedAssets, "CEconJobGetExportedAssets", k_EServerTypeGC ) 


//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GetPlayerItems
//-----------------------------------------------------------------------------
bool CEconJobGetExportedAssets::BYieldingHandleGetExportedAssetsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	CSteamID steamIDPlayer = pHTTPRequest->GetGETParamUInt64( "SteamID", 0 );

	VERIFY_PARAM( steamIDPlayer.IsValid() );
	VERIFY_PARAM( steamIDPlayer.BIndividualAccount() );
	VERIFY_PARAM( steamIDPlayer.BIndividualAccount() );

	CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache *)m_pGC->YieldingFindOrLoadSOCache( steamIDPlayer );
	VERIFY_PARAM_MSG( pSOCache, CFmtStr( "Unable to load items for %s", steamIDPlayer.Render() ) );

	bool bSuccess = false;
	EEconContext eContext = (EEconContext) pHTTPRequest->GetGETParamUInt64( "contextid", k_EEconContextRoot );
	CEconContext *pContext = GetEconContext( eContext );
	if ( !pContext )
	{
		pRoot->SetChildBoolValue( "success", false );
		pRoot->CreateChildObject( "error" )->SetStringValue( CFmtStr( "No context available %i", eContext ) );
		return false;
	}

	CWebAPIValues *pAssets = pRoot->CreateChildArray( "assets", "asset" );
	bSuccess = pContext->BYieldingGetExportedAssets( pSOCache, pAssets );

	if ( bSuccess )
	{
		pRoot->SetChildBoolValue( "success", true );
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: WebAPI GetPlayerItems handler class
//-----------------------------------------------------------------------------
class CEconJobGetUserHistory : public CWebAPIJob
{
public:
	CEconJobGetUserHistory( CGCEcon *pGC ) : CWebAPIJob( pGC ) {}
	virtual ~CEconJobGetUserHistory() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "GetUserHistory" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGetUserHistoryV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetUserHistoryV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );
};
REG_WEBAPI_JOB( CGCEcon, CEconJobGetUserHistory, "CEconJobGetUserHistory", k_EServerTypeGC ) 

//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GetPlayerItems
//-----------------------------------------------------------------------------
bool CEconJobGetUserHistory::BYieldingHandleGetUserHistoryV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	CSteamID steamIDPlayer = pHTTPRequest->GetGETParamUInt64( "SteamID", 0 );

	VERIFY_PARAM( steamIDPlayer.IsValid() );
	VERIFY_PARAM( steamIDPlayer.BIndividualAccount() );

	bool bSuccess = false;
	EEconContext eContext = (EEconContext) pHTTPRequest->GetGETParamUInt64( "contextid", 0 );
	if ( eContext == k_EEconContextRoot )
	{
		pRoot->CreateChildArray( "assets", "asset" );
		bSuccess = true;
	}
	else
	{
		CEconContext *pContext = GetEconContext( eContext );
		if ( !pContext )
		{
			pRoot->SetChildBoolValue( "success", false );
			pRoot->CreateChildObject( "error" )->SetStringValue( CFmtStr( "No context available %i", eContext ) );
			return false;
		}

		RTime32 rtStart = pHTTPRequest->GetGETParamUInt32( "starttime", 0 );
		VERIFY_PARAM( rtStart );
		RTime32 rtEnd = pHTTPRequest->GetGETParamUInt32( "endtime", 0 );
		VERIFY_PARAM( rtStart );
		VERIFY_PARAM( rtEnd > rtStart );

		bSuccess = pContext->GetUserHistory( steamIDPlayer, pRoot, rtStart, rtEnd );
	}

	if ( bSuccess )
	{
		pRoot->SetChildBoolValue( "success", true );
	}

	return bSuccess;
}


//-----------------------------------------------------------------------------
// Purpose: WebAPI GetPlayerItems handler class
//-----------------------------------------------------------------------------
class CEconJobGetHistoryCommandDetails : public CWebAPIJob
{
public:
	CEconJobGetHistoryCommandDetails( CGCEcon *pGC ) : CWebAPIJob( pGC ) {}
	virtual ~CEconJobGetHistoryCommandDetails() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "GetHistoryCommandDetails" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGetHistoryCommandDetailsV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetHistoryCommandDetailsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );
};
REG_WEBAPI_JOB( CGCEcon, CEconJobGetHistoryCommandDetails, "CEconJobGetHistoryCommandDetails", k_EServerTypeGC ) 

//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GetPlayerItems
//-----------------------------------------------------------------------------
bool CEconJobGetHistoryCommandDetails::BYieldingHandleGetHistoryCommandDetailsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	CSteamID steamIDPlayer = pHTTPRequest->GetGETParamUInt64( "SteamID", 0 );

	VERIFY_PARAM( steamIDPlayer.IsValid() );
	VERIFY_PARAM( steamIDPlayer.BIndividualAccount() );

	const char *pchCommand = pHTTPRequest->GetGETParamString( "command", NULL );
	VERIFY_PARAM( pchCommand );

	const char *pchArguments = pHTTPRequest->GetGETParamString( "arguments", NULL );
	VERIFY_PARAM( pchArguments );

	uint32 cArgLen =  Q_strlen( pchArguments );
	uint8 *pubArgBuffer = (uint8 *)stackalloc( cArgLen );
	uint32 cParsed = Base64Decode( (const uint8 *)pchArguments, cArgLen, pubArgBuffer, cArgLen );
	KeyValuesAD pkvArguments( "arguments" );
	if( cParsed )
	{
		CUtlBuffer bufArguments( pubArgBuffer, cArgLen, CUtlBuffer::READ_ONLY );
		VERIFY_PARAM( pkvArguments->ReadAsBinary( bufArguments ) );
	}

	EEconContext eContext = (EEconContext) pHTTPRequest->GetGETParamUInt64( "contextid", 0 );
	CEconContext *pContext = GetEconContext( eContext );
	if ( !pContext )
	{
		pRoot->SetChildBoolValue( "success", false );
		pRoot->CreateChildObject( "error" )->SetStringValue( CFmtStr( "No context available %i", eContext ) );
		return false;
	}

	bool bSuccess = pContext->GetHistoryCommandDetails( steamIDPlayer, pchCommand, pkvArguments, pRoot );
	if ( bSuccess )
	{
		pRoot->SetChildBoolValue( "success", true );
	}

	return bSuccess;
}


//-----------------------------------------------------------------------------
// Purpose: WebAPI HistoryExecuteCommands handler class
//-----------------------------------------------------------------------------
class CEconJobHistoryExecuteCommands : public CWebAPIJob
{
public:
	CEconJobHistoryExecuteCommands( CGCEcon *pGC ) : CWebAPIJob( pGC ) {}
	virtual ~CEconJobHistoryExecuteCommands() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "HistoryExecuteCommands" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleHistoryExecuteCommandV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleHistoryExecuteCommandV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );
};
REG_WEBAPI_JOB( CGCEcon, CEconJobHistoryExecuteCommands, "CEconJobHistoryExecuteCommands", k_EServerTypeGC ) 

//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of HistoryExecuteCommands
//-----------------------------------------------------------------------------
bool CEconJobHistoryExecuteCommands::BYieldingHandleHistoryExecuteCommandV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	CSteamID steamIDPlayer = pHTTPRequest->GetPOSTParamUInt64( "SteamID", 0 );

	VERIFY_PARAM( steamIDPlayer.IsValid() );
	VERIFY_PARAM( steamIDPlayer.BIndividualAccount() );

	uint32 unActorAccountID = pHTTPRequest->GetPOSTParamUInt32( "actorid", 0 );
	VERIFY_PARAM( unActorAccountID );

	CUtlVector< Command_t > vecCommands;

	int nCommand = 0;
	while( pHTTPRequest->GetPOSTParam( CFmtStr( "command%d", nCommand ) ) )
	{
		Command_t cmd;
		cmd.m_pchCommand = pHTTPRequest->GetPOSTParamString( CFmtStr( "command%d", nCommand ), "UNKNOWN" );
		cmd.m_pchArgument = pHTTPRequest->GetPOSTParamString( CFmtStr( "argument%d", nCommand ), "" );
		cmd.m_ulAssetID = pHTTPRequest->GetPOSTParamUInt64( CFmtStr( "id%d", nCommand ), 0 );
		vecCommands.AddToTail( cmd );
		nCommand++;
	}

	EEconContext eContext = (EEconContext) pHTTPRequest->GetPOSTParamUInt64( "contextid", 0 );
	CEconContext *pContext = GetEconContext( eContext );
	if ( !pContext )
	{
		pRoot->SetChildBoolValue( "success", false );
		pRoot->CreateChildObject( "error" )->SetStringValue( CFmtStr( "No context available %i", eContext ) );
		return false;
	}

	bool bSuccess = pContext->HandleHistoryCommand( steamIDPlayer, pRoot, unActorAccountID, vecCommands );
	if ( bSuccess )
	{
		pRoot->SetChildBoolValue( "success", true );
	}

	return bSuccess;
}


//-----------------------------------------------------------------------------
// Purpose: WebAPI GetAssetDetails handler class
//-----------------------------------------------------------------------------
class CEconJobSupportGetAssetHistory : public CWebAPIJob
{
public:
	CEconJobSupportGetAssetHistory( CGCBase *pGC ) : CWebAPIJob( pGC ) {}
	virtual ~CEconJobSupportGetAssetHistory() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "SupportGetAssetHistory" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );
};
REG_WEBAPI_JOB( CGCBase, CEconJobSupportGetAssetHistory, "CEconJobSupportGetAssetHistory", k_EServerTypeGC )

//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GetAssetDetails
//-----------------------------------------------------------------------------
bool CEconJobSupportGetAssetHistory::BYieldingHandleV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	uint64 ulAssetID = pHTTPRequest->GetGETParamUInt64( "assetid", 0 );
	EEconContext eContext = (EEconContext) pHTTPRequest->GetGETParamUInt64( "contextid", 0 );

	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );

	VERIFY_PARAM( ulAssetID != 0 );

	CEconContext *pContext = GetEconContext( eContext );
	if ( !pContext )
	{
		pRoot->SetChildBoolValue( "success", false );
		pRoot->CreateChildObject( "error" )->SetStringValue( CFmtStr( "No context available %i", eContext ) );
		return false;
	}

	CWebAPIValues *pHistory = pRoot->CreateChildArray( "history", "event" );
	bool bSuccess = pContext->YldSupport_GetAssetHistory( ulAssetID, pHistory );
	if( bSuccess )
	{
		pRoot->SetChildBoolValue( "success", true );
	}

	return bSuccess;
}


//-----------------------------------------------------------------------------
// Purpose: WebAPI GetContextContents handler class
//-----------------------------------------------------------------------------
class CEconJobGetContextContents : public CWebAPIJob
{
public:
	CEconJobGetContextContents( CGCBase *pGC ) : CWebAPIJob( pGC ) {}
	virtual ~CEconJobGetContextContents() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "GetContextContents" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGetContextContentsV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetContextContentsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );
};
REG_WEBAPI_JOB( CGCBase, CEconJobGetContextContents, "CEconJobGetContextContents", k_EServerTypeGC ) 

//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GetUserInventory
//-----------------------------------------------------------------------------
bool CEconJobGetContextContents::BYieldingHandleGetContextContentsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	CSteamID steamIDPlayer = pHTTPRequest->GetGETParamUInt64( "SteamID", 0 );
	bool bSupport = pHTTPRequest->GetGETParamBool( "support", false );

	VERIFY_PARAM( steamIDPlayer.IsValid() );
	VERIFY_PARAM( steamIDPlayer.BIndividualAccount() );

	CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache *)m_pGC->YieldingFindOrLoadSOCache( steamIDPlayer );
	VERIFY_PARAM_MSG( pSOCache, CFmtStr( "Unable to load items for %s", steamIDPlayer.Render() ) );

	ELanguage eLang = k_Lang_English;
	const char *pchLanguage = pHTTPRequest->GetGETParamString( "language", "" );
	if( *pchLanguage )
	{
		eLang = PchLanguageICUCodeToELanguage( pchLanguage );
	}
	CGCLocalizationProvider LocalizationProvider( GGCGameBase(), eLang );

	EEconContext eContext = (EEconContext)pHTTPRequest->GetGETParamUInt64( "contextid", 0 );
	CEconContext *pContext = GetEconContext( eContext );
	VERIFY_PARAM( pContext );

	VERIFY_PARAM( pContext->IsUserFacing() || bSupport );

	CWebAPIValues *pItemArray = pRoot->CreateChildArray( "assets", "asset" );
	bool bSuccess = pContext->BYldGetContextContents( pSOCache, pItemArray, LocalizationProvider, bSupport );

	if ( bSuccess )
	{
		pRoot->SetChildBoolValue( "success", true );
	}

	return bSuccess;
}


//-----------------------------------------------------------------------------
// Purpose: ISteamAssets API - TradeSetUnowned
//			Changes an asset or chunk of currency to an Unowned state
//-----------------------------------------------------------------------------
class CEconJob_TradeSetUnowned : public CWebAPIJob
{
public:
	CEconJob_TradeSetUnowned( CGCBase *pGC ) : CWebAPIJob( pGC ) {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "TradeSetUnowned" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleWebAPIRequestV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleWebAPIRequestV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
	{
		CSteamID steamIDOwner( pHTTPRequest->GetPOSTParamUInt64( "owner", 0 ) );
		uint64 ulAssetID = pHTTPRequest->GetPOSTParamUInt64( "assetid", 0 );
		EEconContext  eContext = (EEconContext )pHTTPRequest->GetPOSTParamUInt64( "contextid", 0 );
		uint64 ulAmount = pHTTPRequest->GetPOSTParamUInt64( "amount", 1 );
		uint32 unAuditAction = pHTTPRequest->GetPOSTParamUInt32( "audit_action", 0 );
		uint64 ulAuditReference = pHTTPRequest->GetPOSTParamUInt64( "audit_reference", 0 );
		bool bLeaveOriginal = pHTTPRequest->GetPOSTParamBool( "leave_original", false );
		bool bRequestRepeated = pHTTPRequest->GetPOSTParamBool( "request_repeated", false );
		uint32 unCurrencyType = pHTTPRequest->GetPOSTParamUInt32( "currencyid", 0 );

		CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );

		CEconContext *pContext = GetEconContext( eContext );
		if ( !pContext )
		{
			pRoot->SetChildBoolValue( "success", false );
			pRoot->SetChildStringValue( "error", CFmtStr( "No context available %i", eContext ) );
			return true;
		}
		if ( !pContext->IsUserFacing() )
		{
			pRoot->SetChildBoolValue( "success", false );
			pRoot->SetChildStringValue( "error", CFmtStr( "Non-user-facing context %s", PchNameFromEEconContext( eContext ) ) );
			return true;
		}

		CEconSharedObjectCache *pSOCache = GGCEcon()->YieldingGetLockedEconSOCache( steamIDOwner );
		if( !pSOCache )
		{
			pRoot->SetChildBoolValue( "success", false );
			pRoot->SetChildStringValue( "error", CFmtStr( "Unable to load SO cache for %s", steamIDOwner.Render() ) );
			return true;
		}

		CUtlString sError;
		bool bSuccess;
		if( ulAssetID > 0 )
		{
			uint64 ulNewAssetID = ulAssetID;
			bSuccess = pContext->YldTrading_SetAssetUnowned( pSOCache, ulAssetID, ulAmount, unAuditAction, ulAuditReference, bLeaveOriginal, bRequestRepeated, &ulNewAssetID, sError );
			if( bSuccess )
			{
				pRoot->SetChildUInt64Value( "new_assetid", ulNewAssetID );
				pRoot->SetChildUInt64Value( "new_contextid", eContext );
			}
		}
		else if( unCurrencyType != 0 )
		{
			bSuccess = false;
			sError = "The GC doesn't support currency";
		}
		else
		{
			bSuccess = false;
			sError = "Neither currencyID or assetID were set";
		}

		pRoot->SetChildBoolValue( "success", bSuccess );
		if( !bSuccess )
		{
			pRoot->SetChildStringValue( "error", sError );
		}

		return true;
	}
};

REG_WEBAPI_JOB( CGCBase, CEconJob_TradeSetUnowned, "CEconJob_TradeSetUnowned", k_EServerTypeGC ) 


//-----------------------------------------------------------------------------
// Purpose: ISteamAssets API - TradeSetOwned
//			Changes an asset or chunk of currency to an Owned state from Unowned
//-----------------------------------------------------------------------------
class CEconJob_TradeSetOwned : public CWebAPIJob
{
public:
	CEconJob_TradeSetOwned( CGCBase *pGC ) : CWebAPIJob( pGC ) {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "TradeSetOwned" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleWebAPIRequestV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleWebAPIRequestV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
	{
		CSteamID steamIDOwner( pHTTPRequest->GetPOSTParamUInt64( "owner", 0 ) );
		uint64 ulAssetID = pHTTPRequest->GetPOSTParamUInt64( "assetid", 0 );
		EEconContext eContext = (EEconContext )pHTTPRequest->GetPOSTParamUInt64( "contextid", 0 );
		uint64 ulAmount = pHTTPRequest->GetPOSTParamUInt64( "amount", 1 );
		uint32 unAuditAction = pHTTPRequest->GetPOSTParamUInt32( "audit_action", 0 );
		uint64 ulAuditReference = pHTTPRequest->GetPOSTParamUInt64( "audit_reference", 0 );
		bool bRequestRepeated = pHTTPRequest->GetPOSTParamBool( "request_repeated", false );
		uint32 unCurrencyType = pHTTPRequest->GetPOSTParamUInt32( "currencyid", 0 );

		CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );

		CEconContext *pContext = GetEconContext( eContext );
		if ( !pContext )
		{
			pRoot->SetChildBoolValue( "success", false );
			pRoot->SetChildStringValue( "error", CFmtStr( "No context available %i", eContext ) );
			return true;
		}
		if ( !pContext->IsUserFacing() )
		{
			pRoot->SetChildBoolValue( "success", false );
			pRoot->SetChildStringValue( "error", CFmtStr( "Non-user-facing context %s", PchNameFromEEconContext( eContext ) ) );
			return true;
		}

		CEconSharedObjectCache *pSOCache = GGCEcon()->YieldingGetLockedEconSOCache( steamIDOwner );
		if( !pSOCache )
		{
			pRoot->SetChildBoolValue( "success", false );
			pRoot->SetChildStringValue( "error", CFmtStr( "Unable to load SO cache for %s", steamIDOwner.Render() ) );
			return true;
		}
		CUtlString sError;
		bool bSuccess;
		if( ulAssetID > 0 )
		{
			uint64 ulNewAssetID = ulAssetID;
			bSuccess = pContext->YldTrading_SetAssetOwned( pSOCache, ulAssetID, ulAmount, unAuditAction, ulAuditReference, bRequestRepeated, &ulNewAssetID, sError );
			if( bSuccess )
			{
				pRoot->SetChildUInt64Value( "new_assetid", ulNewAssetID );
				pRoot->SetChildUInt64Value( "new_contextid", eContext );
			}
		}
		else if( unCurrencyType != 0 )
		{
			bSuccess = false;
			sError = "The GC doesn't support currency";
		}
		else
		{
			bSuccess = false;
			sError = "Neither currencyID or assetID were set";
		}

		pRoot->SetChildBoolValue( "success", bSuccess );
		if( !bSuccess )
		{
			pRoot->SetChildStringValue( "error", sError );
		}

		return true;
	}
};

REG_WEBAPI_JOB( CGCBase, CEconJob_TradeSetOwned, "CEconJob_TradeSetOwned", k_EServerTypeGC ) 


//-----------------------------------------------------------------------------
// Purpose: ISteamAssets API - GetAssetInfo
//			returns items for trading - all the data needed for display to users
//-----------------------------------------------------------------------------
class CEconJob_GetAssetClass : public CWebAPIJob
{
public:
	CEconJob_GetAssetClass( CGCBase *pGC ) : CWebAPIJob( pGC ) {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "GetAssetClass" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleWebAPIRequestV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleWebAPIRequestV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
		CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

		EEconContext eContext = (EEconContext)pHTTPRequest->GetGETParamUInt64( "contextid", 0 );
		CEconContext *pContext = GetEconContext( eContext );
		if ( !pContext )
		{
			pRoot->SetChildBoolValue( "success", true );
			pRoot->CreateChildObject( "error" )->SetStringValue( CFmtStr( "No context available %i", eContext ) );
			return false;
		}

		// parse out the request
		CWebAPIValues *pAssets = pRoot->CreateChildArray( "assets", "asset" );
		int items = pHTTPRequest->GetGETParamInt32( "asset_count", 0 );
		bool bSuccess = true;
		for ( int i = 0; i < items; i++ )
		{
			uint64 ulAssetID = pHTTPRequest->GetGETParamUInt64( CFmtStr( "asset%d", i ), 0 );

			CWebAPIValues *pAsset = pAssets->AddChildObjectToArray();

			if( !pContext->BYieldingGetAssetClass( ulAssetID, pAsset ) )
			{
				pAsset->SetChildUInt32Value( "result", k_EResultFail );
				bSuccess = false;
			}
		}

		pRoot->SetChildBoolValue( "success", bSuccess );

		return true;
	}
};

REG_WEBAPI_JOB( CGCBase, CEconJob_GetAssetClass, "CEconJob_GetAssetClass", k_EServerTypeGC ) 


//-----------------------------------------------------------------------------
// Purpose: ISteamAssets API - GetAssetInfo
//			returns items for trading - all the data needed for display to users
//-----------------------------------------------------------------------------
class CEconJob_GetAssetClassInfo : public CWebAPIJob
{
public:
	CEconJob_GetAssetClassInfo( CGCBase *pGC ) : CWebAPIJob( pGC ) {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "GetAssetClassInfo" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleWebAPIRequestV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleWebAPIRequestV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
		CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );


		ELanguage eLang = k_Lang_English;
		const char *pchLanguage = pHTTPRequest->GetGETParamString( "language", "" );
		if( *pchLanguage )
		{
			eLang = PchLanguageICUCodeToELanguage( pchLanguage );
		}
		CGCLocalizationProvider LocalizationProvider( GGCGameBase(), eLang );

		CUtlDict< CUtlConstString > dictValues;

		// parse out the request
		CWebAPIValues *pAsset = pRoot->CreateChildObject( "asset" );
		int items = pHTTPRequest->GetGETParamInt32( "class_count", 0 );
		for ( int i = 0; i < items; i++ )
		{
			dictValues.Insert( pHTTPRequest->GetGETParamString( CFmtStr( "class_name%d", i ), "UNKNOWN_NAME" ), 
				CUtlConstString( pHTTPRequest->GetGETParamString( CFmtStr( "class_value%d", i ), "UNKNOWN_VALUE" ) ) );
		}

		// Try each context in turn until we find one that matches
		bool bSuccess = false;
		FOR_EACH_VEC( GEconContexts(), nContext )
		{
			if( !GEconContexts()[nContext] )
				continue;

			bSuccess = GEconContexts()[ nContext ]->BYieldingGetAssetClassInfo( dictValues, pAsset, LocalizationProvider );
			if( bSuccess )
				break;
		}

		pRoot->SetChildBoolValue( "success", bSuccess );
		if( !bSuccess )
		{
			pRoot->CreateChildObject( "error" )->SetStringValue( "No context available was able to decode class" );
		}

		return true;
	}
};

REG_WEBAPI_JOB( CGCBase, CEconJob_GetAssetClassInfo, "CEconJob_GetAssetClassInfo", k_EServerTypeGC ) 


//-----------------------------------------------------------------------------
// Purpose: ISteamAssets API - CDKeyGrantAsset
//			Grants one or more assets to a user from a CD Key
//-----------------------------------------------------------------------------
class CEconJob_CDKeyProcessTransaction : public CWebAPIJob
{
public:
	CEconJob_CDKeyProcessTransaction( CGCBase *pGC ) : CWebAPIJob( pGC ) {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "CDKeyProcessTransaction" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleWebAPIRequestV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleWebAPIRequestV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
		CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

		uint64 ulSteamTxnID = pHTTPRequest->GetPOSTParamUInt64( "transid", 0 );
		VERIFY_PARAM( ulSteamTxnID );

		EEconContext eContext = k_EEconContextBackpack; // this is backpack only for now
		CEconContext *pContext = GEconContexts()[eContext];
		if ( !pContext )
		{
			pRoot->SetChildBoolValue( "success", false );
			pRoot->CreateChildObject( "error" )->SetStringValue( CFmtStr( "No context available %i", eContext ) );
			return false;
		}

		EResult eResult = pContext->YldCDKey_ProcessTransaction( ulSteamTxnID );

		pRoot->SetChildBoolValue( "success", eResult == k_EResultOK );
		if( eResult != k_EResultOK )
		{
			pRoot->SetChildStringValue( "error", CFmtStr( "Failed with errorcode %d", eResult ) );
		}

		return true;
	}
};

REG_WEBAPI_JOB( CGCBase, CEconJob_CDKeyProcessTransaction, "CEconJob_CDKeyProcessTransaction", k_EServerTypeGC ) 


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CEconJob_StartWebAssetTransaction : public CWebAPIJob
{
public:
	CEconJob_StartWebAssetTransaction( CGCBase *pGC ) : CWebAPIJob( pGC ) {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "StartWebAssetTransaction" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleWebAPIRequestV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleWebAPIRequestV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
		CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

		CUtlVector< CGCEconStoreJobHandler::ItemInfo_t > vecItems;
		for ( uint32 i = 0; ; ++i )
		{
			const char *pCurItem = pHTTPRequest->GetPOSTParamString( CFmtStr( "asset[%d]", i ).Access(), NULL );
			uint32 curItemQuantity = pHTTPRequest->GetPOSTParamUInt32( CFmtStr( "quantity[%d]", i ).Access(), 1 );
			if ( !pCurItem )
			{
				if ( i == 0 )
				{
					pAPIResponse->SetStatusCode( k_EHTTPStatusCode500InternalServerError );
					return true;
				}
				else
				{
					// no more items, just break
					break;
				}
			}

			CGCEconStoreJobHandler::ItemInfo_t curItemInfo;
			curItemInfo.m_unDefIndex = (item_definition_index_t)atoi( pCurItem );
			curItemInfo.m_unPrice = 0;
			curItemInfo.m_unQuantity = (item_transaction_quantity_t)curItemQuantity;

			vecItems.AddToTail( curItemInfo );
		}

		CSteamID SteamID = pHTTPRequest->GetPOSTParamUInt64( "SteamID", 0 );
		if ( !SteamID.IsValid() || !SteamID.BIndividualAccount() )
		{
			pAPIResponse->SetStatusCode( k_EHTTPStatusCode500InternalServerError );
			return true;
		}

		ECurrency eCurrency = ECurrencyFromName( pHTTPRequest->GetPOSTParamString( "currency", "usd" ) );
		if ( eCurrency == k_ECurrencyInvalid )
		{
			pAPIResponse->SetStatusCode( k_EHTTPStatusCode500InternalServerError );
			return true;
		}

		// Get the language. Try PchLanguageToELanguage since it has to match exactly unlike PchLanguageICUCodeToELanguage.
		// TODO: Remove PchLanguageToELanguage attempt after Steam prop on 12/20/2011
		ELanguage eLanguage = k_Lang_English;
		const char *pLanguage = pHTTPRequest->GetPOSTParamString( "language", "" );
		if ( *pLanguage )
		{
			ELanguage eLanguage1 = PchLanguageToELanguage( pLanguage, k_Lang_None );
			eLanguage = ( eLanguage1 != k_Lang_None ) ? eLanguage1 : PchLanguageICUCodeToELanguage( pLanguage );
		}

		// Check that we got a valid language
		if ( eLanguage == k_Lang_None || eLanguage >= k_Lang_MAX )
		{
			pAPIResponse->SetStatusCode( k_EHTTPStatusCode500InternalServerError );
			return true;
		}

		CEconSharedObjectCache *pEconSOCache = static_cast< CEconSharedObjectCache* >( GGCGameBase()->YieldingGetLockedSOCache( SteamID ) );
		if ( !pEconSOCache )
		{
			pAPIResponse->SetStatusCode( k_EHTTPStatusCode500InternalServerError );
			return true;
		}

		const char *pIPAddress = pHTTPRequest->GetPOSTParamString( "ipaddress", NULL );
		if ( !pIPAddress )
		{
			pAPIResponse->SetStatusCode( k_EHTTPStatusCode500InternalServerError );
			return true;
		}

		// Can be NULL, since referring URL ($_SERVER['HTTP_REFERER'] in PHP) may not always be set
		const char *pReferringURL = pHTTPRequest->GetPOSTParamString( "referrer", NULL );

		CGCEconStoreJobHandler::InitItemTransactionResult_t Result;
		GGCEcon()->GetStoreJobHandler()->YieldingInitItemTransaction(
			true,
			vecItems,
			SteamID,
			eCurrency,
			eLanguage,
			pEconSOCache,
			GGCEcon()->GetStoreJobHandler()->EndingTrialAccount_GetUpgradeItem(),
			pIPAddress,
			pReferringURL,
			Result
		);

		pRoot->SetChildBoolValue( "success", Result.m_ePurchaseResult == k_EPurchaseResultOK );

		// Localize user-facing message if necessary
		if ( Result.m_ePurchaseResult != k_EPurchaseResultOK && Result.m_pUserMsgToken )
		{
			const char *pDisplayText = GGCGameBase()->LocalizeToken( Result.m_pUserMsgToken, eLanguage );
			pRoot->SetChildStringValue( "displaytext", pDisplayText );
		}

		if( Result.m_ePurchaseResult == k_EPurchaseResultOK )
		{
			pRoot->SetChildStringValue( "url", Result.m_fmtURL.Access() );
			pRoot->SetChildStringValue( "txnid", CFmtStr( "%llu", Result.m_ulTxnID ).Access() );
		}
		else
		{
			pRoot->SetChildStringValue( "error", CFmtStr( "Failed with errorcode %d", (int)Result.m_ePurchaseResult ) );
		}

		return true;
	}
};

REG_WEBAPI_JOB( CGCBase, CEconJob_StartWebAssetTransaction, "CEconJob_StartWebAssetTransaction", k_EServerTypeGC ) 

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CEconJob_FinalizeWebAssetTransaction : public CWebAPIJob
{
public:
	CEconJob_FinalizeWebAssetTransaction( CGCBase *pGC ) : CWebAPIJob( pGC ) {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "FinalizeWebAssetTransaction" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleWebAPIRequestV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleWebAPIRequestV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
		CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

		CSteamID SteamID = pHTTPRequest->GetPOSTParamUInt64( "SteamID", 0 );
		if ( !SteamID.IsValid() || !SteamID.BIndividualAccount() )
		{
			pAPIResponse->SetStatusCode( k_EHTTPStatusCode500InternalServerError );
			return true;
		}

		// Get the language. Try PchLanguageToELanguage since it has to match exactly unlike PchLanguageICUCodeToELanguage.
		// TODO: Remove PchLanguageToELanguage attempt after Steam prop on 12/20/2011
		ELanguage eLanguage = k_Lang_English;
		const char *pLanguage = pHTTPRequest->GetPOSTParamString( "language", "" );
		if ( *pLanguage )
		{
			ELanguage eLanguage1 = PchLanguageToELanguage( pLanguage, k_Lang_None );
			eLanguage = ( eLanguage1 != k_Lang_None ) ? eLanguage1 : PchLanguageICUCodeToELanguage( pLanguage );
		}

		// Check that we got a valid language
		if ( eLanguage == k_Lang_None || eLanguage >= k_Lang_MAX )
		{
			pAPIResponse->SetStatusCode( k_EHTTPStatusCode500InternalServerError );
			return true;
		}

		const char *pTxnID = pHTTPRequest->GetPOSTParamString( "txnid", NULL );
		if ( !pTxnID )
		{
			pAPIResponse->SetStatusCode( k_EHTTPStatusCode500InternalServerError );
			return true;
		}

		uint64 ulTxnID = strtoul( pTxnID, NULL, 0 );
		if ( !ulTxnID )
		{
			pAPIResponse->SetStatusCode( k_EHTTPStatusCode500InternalServerError );
			return true;
		}

		CGCEconStoreJobHandler::FinalizeItemTransactionResult_t Result;
		GGCEcon()->GetStoreJobHandler()->BYieldingFinalizeItemTransaction(
			true,
			SteamID,
			ulTxnID,
			Result
		);

		// Return generic steam result code to econ server, instead of Source-specific codes
		pRoot->SetChildBoolValue( "success", ( Result.m_ePurchaseResult == k_EPurchaseResultOK ) );

		// Localize user-facing message if necessary
		if ( Result.m_pUserMsgToken )
		{
			const char *pUserMsg = GGCGameBase()->LocalizeToken( Result.m_pUserMsgToken, eLanguage );
			pRoot->SetChildStringValue( "displaytext", pUserMsg );
		}

		if( Result.m_ePurchaseResult == k_EPurchaseResultOK )
		{
			CWebAPIValues *pAssets = pRoot->CreateChildArray( "assets", "asset" );

			FOR_EACH_VEC( Result.m_vecItems, i )
			{
				// Don't send back items that are not owned by the given user - this happens when a bundle or map stamp is purchased, for
				// example - the actual bundle or map stamp item will be created and written to the database, but its owner is explicitly
				// set to Account ID 0.
				if ( Result.m_vecItems[i].m_unOwnerID != SteamID.GetAccountID() )
					continue;

				CWebAPIValues *pAssetEntry = pAssets->AddChildObjectToArray();
				pAssetEntry->SetChildUInt64Value( "assetid", Result.m_vecItems[i].m_ulItemID );
				pAssetEntry->SetChildUInt32Value( "contextid", k_EEconContextBackpack );
			}
		}
		else
		{
			pRoot->SetChildStringValue( "error", CFmtStr( "Failed with errorcode %d", (int)Result.m_ePurchaseResult ) );
		}

		return true;
	}
};

REG_WEBAPI_JOB( CGCBase, CEconJob_FinalizeWebAssetTransaction, "CEconJob_FinalizeWebAssetTransaction", k_EServerTypeGC ) 

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CEconJob_GetAssetPrices : public CWebAPIJob
{
public:
	CEconJob_GetAssetPrices( CGCBase *pGC ) : CWebAPIJob( pGC ) {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconAssets", "GetAssetPrices" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleWebAPIRequestV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleWebAPIRequestV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
	{
		if( pHTTPRequest->GetRequestHeaderTimeValue( "if-modified-since", 0 ) >= GEconManager()->GetPriceSheetLastModified() )
		{
			pAPIResponse->SetStatusCode( k_EHTTPStatusCode304NotModified );
			return true;
		}

		pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
		CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );
		pAPIResponse->SetLastModified( GEconManager()->GetPriceSheetLastModified() );

		// Get the language
		ELanguage eLang = k_Lang_None;
		const char *pchLanguage = pHTTPRequest->GetGETParamString( "language", "" );
		if( *pchLanguage )
		{
			eLang = PchLanguageICUCodeToELanguage( pchLanguage );
		}

		// Get the currency filter if present
		ECurrency eCurrencyFilter = ECurrencyFromName( pHTTPRequest->GetGETParamString( "currency", "" ) );

		int currencyStart = k_ECurrencyFirst;
		int currencyMax = k_ECurrencyMax;
		if ( eCurrencyFilter != k_ECurrencyInvalid )
		{
			currencyStart = eCurrencyFilter;
			currencyMax = currencyStart + 1;
		}

		// Build the asset filters
		CUtlVector< item_definition_index_t > vecDefIndexFilters;
		CUtlVector< int > vecQuantityFilters;
		for ( uint32 i = 0; ; ++i )
		{
			const char *pCurKey = pHTTPRequest->GetGETParamString( CFmtStr( "class_name%d", i ).Access(), NULL );
			const char *pCurVal = pHTTPRequest->GetGETParamString( CFmtStr( "class_value%d", i ).Access(), NULL );
			if ( !pCurKey || !pCurVal )
			{
				break;
			}

			// We only return two class properties, so we only have two things to possibly filter on.
			if ( !Q_stricmp( pCurKey, "def_index" ) )
			{
				vecDefIndexFilters.AddToTail( atoi( pCurVal ) );
			}
			else if ( !Q_stricmp( pCurKey, "quantity" ) )
			{
				vecQuantityFilters.AddToTail( atoi( pCurVal ) );
			}
		}

		CWebAPIValues *pAssets = pRoot->CreateChildArray( "assets", "asset" );
		CWebAPIValues *pAllTags = pRoot->CreateChildObject( "tags" );
		CUtlHashtable<HKeySymbol> allTags;
		const CEconStorePriceSheet *pPrices = GEconManager()->GetPriceSheet();
		const CEconStorePriceSheet::StoreEntryMap_t &mapEntries = pPrices->GetEntries();
		FOR_EACH_MAP_FAST( mapEntries, i )
		{
			const econ_store_entry_t *pCurEntry = &mapEntries[i];

			// Add to the tags list before doing any filtering
			HKeySymbol tagId;
			FOR_EACH_VEC( pCurEntry->m_vecTagIds, i )
			{
				tagId = pCurEntry->m_vecTagIds[i];
				const char *pszTag = KeyValuesSystem()->GetStringForSymbol( pCurEntry->m_vecTagIds[i] );
				if ( allTags.Find( tagId ) == allTags.InvalidHandle() )
				{
					AddLocalizedString( pAllTags, pszTag, CFmtStr( "#Store_%s", pszTag ), eLang, true );
					allTags.Insert( tagId );
				}
			}

			// Don't do any asset class property filtering unless any filters are present
			if ( vecDefIndexFilters.Count() || vecQuantityFilters.Count() )
			{
				// If any asset class property filters are present, we'll add the item to the results
				// if it matches any of the filters.
				bool bMatchedAnyFilter = false;

				// Check def index filters first.
				FOR_EACH_VEC( vecDefIndexFilters, i )
				{
					item_definition_index_t iDefIndexFilter = vecDefIndexFilters[i];
					if ( pCurEntry->m_usDefIndex == iDefIndexFilter )
					{
						bMatchedAnyFilter = true;
						break;
					}
				}

				// Now check quantity filters
				if ( !bMatchedAnyFilter )
				{
					FOR_EACH_VEC( vecQuantityFilters, i )
					{
						int iQuantityFilter = vecQuantityFilters[i];
						if ( pCurEntry->GetQuantity() == iQuantityFilter )
						{
							bMatchedAnyFilter = true;
							break;
						}
					}
				}

				// If no filter matched, don't show the item.
				if ( !bMatchedAnyFilter )
				{
					continue;
				}
			}

			CWebAPIValues *pAssetEntry = pAssets->AddChildObjectToArray();

			pAssetEntry->SetChildStringValue( "name", CFmtStr( "%d", pCurEntry->m_usDefIndex ) );

			CWebAPIValues *pPrices = pAssetEntry->CreateChildObject( "prices" );
			CWebAPIValues *pOriginalPrices = NULL;

			for ( int i = currencyStart; i < currencyMax; i++ )
			{
				// Add the current price
				pPrices->SetChildUInt32Value( PchNameFromECurrency ( (ECurrency)i ), pCurEntry->GetCurrentPrice( (ECurrency)i ) );

				// Add the original price if we're on sale and so it differs from our current price
				if ( pCurEntry->IsOnSale( (ECurrency)i ) )
				{
					// Create the original_prices child if it hasn't been created yet.
					if ( !pOriginalPrices )
					{
						pOriginalPrices = pAssetEntry->CreateChildObject( "original_prices" );
					}

					pOriginalPrices->SetChildUInt32Value( PchNameFromECurrency ( (ECurrency)i ), pCurEntry->GetBasePrice( (ECurrency)i ) );
				}
			}

			// Add the asset class properties for this item
			CWebAPIValues *pClasses = pAssetEntry->CreateChildArray( "class", "class" );
			CWebAPIValues *pClassProperty = pClasses->AddChildObjectToArray();
			pClassProperty->SetChildStringValue( "name", "def_index" );
			pClassProperty->SetChildStringValue( "value", CFmtStr( "%d", pCurEntry->m_usDefIndex ) );
			if ( pCurEntry->GetQuantity() != 1 )
			{
				pClassProperty = pClasses->AddChildObjectToArray();
				pClassProperty->SetChildStringValue( "name", "quantity" );
				pClassProperty->SetChildStringValue( "value", CFmtStr( "%d", pCurEntry->GetQuantity() ) );
			}

			// Add the store categories
			CWebAPIValues *pTags = pAssetEntry->CreateChildArray( "tags", "tag" );
			FOR_EACH_VEC( pCurEntry->m_vecTagIds, i )
			{
				tagId = pCurEntry->m_vecTagIds[i];
				const char *pszTag = KeyValuesSystem()->GetStringForSymbol( pCurEntry->m_vecTagIds[i] );
				pTags->AddChildObjectToArray()->SetStringValue( pszTag );
			}
		}

		pRoot->SetChildBoolValue( "success", true );
		return true;
	}
};

REG_WEBAPI_JOB( CGCBase, CEconJob_GetAssetPrices, "CEconJob_GetAssetPrices", k_EServerTypeGC ) 
