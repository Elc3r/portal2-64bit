//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "econ_manager.h"
#include "gcgamebase.h"
#include "gcsdk/sqlaccess/schemaupdate.h"
#include "gcsdk/accountdetails.h"
#include "gcsdk/gcleaderboardapi.h"
#include "econ_experiment.h"
#include "econ_game_account_client.h"
#include "econ/econ_sharedobjectcache.h"
#include "vstdlib/vstrtools.h"
#include "filesystem.h"

#ifdef TF_GC_DLL
#include "econ/econ_game_account_server.h"
#endif

#include "econ/econ_assetapi_context.h"
#include "econ/econ_item_preset.h"

//#include "shared_gcmessages.h"

#include "econ_item.h"
#include "econ_crafting_recipe.h"
#include "tier1/checksum_sha1.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

static bool ComputeFileSHA1Ascii( const char *pszFilename, char *pchResult ) {
	CUtlBuffer buf;
	if ( !g_pFullFileSystem->ReadFile( pszFilename, "GAME", buf ) )
	{
		return false;
	}
	SHADigest_t digestBinary;

	CSHA1 sha1;
	sha1.Update( (unsigned char *)buf.Base(), buf.TellPut() );
	sha1.Final();
	sha1.GetHash( digestBinary );
	V_binarytohex( digestBinary, 20, pchResult, 41 );

	return true;
}

extern void InitGCItemMessageTypes();
extern void SendSessionClosedMessage( const CSteamID &steamID, EGCMsgSessionClosed eReason );

void AddObject_Validated( CGCSharedObjectCache *pSOCache, CEconItem *pItem, const char* pFile, int iLine )
{
	if ( pSOCache->GetOwner().GetAccountID() != pItem->GetAccountID() )
	{
		EmitError( SPEW_GC, 
			"%s:%d - AddObject_Validated failed! Attempting to add item %llu to %s cache, but owned by %u.\n", 
			pFile, iLine, pItem->GetItemID(), pSOCache->GetOwner().Render(), pItem->GetAccountID() );
	}
	else
	{
		pSOCache->AddObject( pItem );
	}
}

void DestroyObject_Validated( CGCSharedObjectCache *pSOCache, CEconItem *pItem, const char* pFile, int iLine )
{
	if ( pSOCache->GetOwner().GetAccountID() != pItem->GetAccountID() )
	{
		EmitError( SPEW_GC, 
			"%s:%d - DestroyObject_Validated failed! Attempting to add item %llu to %s cache, but owned by %u.\n", 
			pFile, iLine, pItem->GetItemID(), pSOCache->GetOwner().Render(), pItem->GetAccountID() );
	}
	else
	{
		pSOCache->BDestroyObject( *pItem, false );
	}
}

GCConVar cv_expire_trade_session_period( "trading_expire_trade_sessions_period", "30" );
GCConVar cv_expire_trade_session_lifetime( "trading_expire_trade_sessions_lifetime", "1800" );
GCConVar cv_trade_request_lifetime( "trading_trade_request_lifetime", "30" );
GCConVar cv_expire_not_started_trade_session_lifetime( "cv_expire_not_started_trade_session_lifetime", "30" );
GCConVar cv_settlement_interval( "settlement_interval", "300" );
GCConVar cv_first_settlement_delay( "first_settlement_delay", "900" );
GCConVar cv_crafting_disabled( "cv_crafting_disabled", "0" );
GCConVar cv_steam_workshop_enabled( "steam_workshop_enabled", "0" );
GCConVar gc_steam_payment_rules_enabled( "gc_steam_payment_rules_enabled", "1", 0, "If non-zero, export payment rules to Steam at startup time." );
GCConVar gc_steam_payment_rules_webapi_errors_are_fatal( "gc_steam_payment_rules_webapi_errors_are_fatal", "0", 0, "If non-zero, WebAPI failures initializing payment rules on Steam will prevent GC startup. Intended to be set to zero for dev universe testing, etc." );

CEconManager g_EconManager;

CEconManager *GEconManager()
{
	return &g_EconManager;
}

GameItemSchema_t *GetItemSchema()
{
	return GEconManager()->GetItemSchema();
}

CEconManager::CEconManager( ) 
: m_rtLastCheckTradingSessions( 0 )
, m_mapTradingSessionsByUserAccountID( DefLessFunc(uint32) )
, m_mapTradeRequestsByID( DefLessFunc(uint32) )
, m_mapTradeRequestsForUser( DefLessFunc(uint32) )
, m_unTradeRequestCounter( 1 )
, m_vecTradingSessions()
, m_ulNextOrderID( 0 )
, m_rtLastSettlement( 0 )
, m_unItemsGameVersion( 0 )
, m_rtItemsGameLastModified( 0 )
, m_rtPriceSheetLastModified( 0 )
{
	m_szItemsGameURL[0] = '\0';
	KeyValues::SetUseGrowableStringTable( true );
}


CEconManager::~CEconManager()
{
	m_mapTradingSessionsByUserAccountID.RemoveAll();
	FOR_EACH_VEC( m_vecTradingSessions, nIndex )
	{
		delete m_vecTradingSessions[nIndex];
	}
	m_vecTradingSessions.RemoveAll();
}


//-----------------------------------------------------------------------------
// Purpose: Performs initialization of stuff that the game-specific GC needs to
//			init
//-----------------------------------------------------------------------------
bool CEconManager::OnInit()
{
	InitGCItemMessageTypes();

	REG_SHARED_OBJECT_SUBCLASS( CEconItem, k_ESOFlag_SendToOwningUser|k_ESOFlag_SendToOtherUsers|k_SOFlag_SendToGameservers );
	REG_SHARED_OBJECT_SUBCLASS( CEconCraftingRecipe, k_ESOFlag_SendToOwningUser );
	REG_SHARED_OBJECT_SUBCLASS( CEconGameAccount, 0 );
	REG_SHARED_OBJECT_SUBCLASS( CEconGameAccountClient, k_ESOFlag_SendToOwningUser );
	REG_SHARED_OBJECT_SUBCLASS( CEconExperiment, 0 );
	REG_SHARED_OBJECT_SUBCLASS( CEconClaimCode, k_ESOFlag_SendToOwningUser );
	REG_SHARED_OBJECT_SUBCLASS( CSelectedItemPreset, k_ESOFlag_SendToOwningUser );
	REG_SHARED_OBJECT_SUBCLASS( CEconItemPresetInstance, k_ESOFlag_SendToOwningUser );

	m_rtLastSettlement = CRTime::RTime32TimeCur() + cv_first_settlement_delay.GetInt() - cv_settlement_interval.GetInt();

	return true;
}



//-----------------------------------------------------------------------------
// Purpose: Final step before the DLL is unloaded
//-----------------------------------------------------------------------------
void CEconManager::OnUninit( )
{
	m_packageItems.OnUninit();
}


//-----------------------------------------------------------------------------
// Purpose: Called every frame. Mostly updates times and pulses the job manager
//-----------------------------------------------------------------------------
GCConVar cv_econ_force_sale_calculation_time( "econ_force_sale_calculation_time", "" );

static RTime32 GetCurrentTimeSaleTime()
{
	static const RTime32 CRTime_Invalid = (RTime32)-1;

	RTime32 timeForStoreSales = CRTime_Invalid;

	const char *pszForcedCalculationTime = cv_econ_force_sale_calculation_time.GetString();
	if ( pszForcedCalculationTime && pszForcedCalculationTime[0] )
	{
		timeForStoreSales = CRTime::RTime32FromString( pszForcedCalculationTime );
	}

	return timeForStoreSales == CRTime_Invalid
		 ? CRTime::RTime32TimeCur()
		 : timeForStoreSales;
}

GC_CON_COMMAND( econ_forced_sales_dump, "Display information about which timed sales are currently active." )
{
	GEconManager()->GetPriceSheet()->DumpTimeSaleState( GetCurrentTimeSaleTime() );
}

bool CEconManager::OnMainLoopOncePerFrame( CLimitTimer &limitTimer )
{
	// remove any trading sessions that are no longer being used
	ExpireTradingSessions();

	// update our store prices for any sales if any are intended to be active now
	m_PriceSheet.UpdatePricesForTimedSales( GetCurrentTimeSaleTime() );

	// run the settlement report if it's been a while
	if( m_rtLastSettlement + cv_settlement_interval.GetInt() <= CRTime::RTime32TimeCur() )
	{
		StartStoreSettlementJob();
		m_rtLastSettlement = CRTime::RTime32TimeCur();
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Perform any post-SQL startup work
//-----------------------------------------------------------------------------
bool CEconManager::BYieldingFinishStartup()
{
	if( !m_factory.BYieldingInit() )
	{
		EmitError( SPEW_GC, "Unable to init econ item factory\n" );
		return false;
	}

	// Only need to load the stats if we have any achievement based item drops
	if( GetItemSchema()->BHasAchievementRewards() && !GGCGameBase()->BYieldingLoadStats( GGCBase()->GetAppID() ) )
	{
		EmitError( SPEW_GC, "Unable to load our own stats\n" );
		return false;
	}

	if( !m_promos.BYieldingInit( &m_factory ) )
	{
		EmitError( SPEW_GC, "Unable to init econ promos\n" );
		return false;
	}
	if( !m_packageItems.BYieldingInit( &m_factory ) )
	{
		EmitError( SPEW_GC, "Unable to init package items\n" );
		return false;
	}

	const char k_chStoreFilename[] = "scripts/items/unencrypted/store.txt";
	m_rtPriceSheetLastModified = g_pFullFileSystem->GetFileTime( k_chStoreFilename, "GAME" );

	KeyValuesAD pPriceSheetKV( "ItemDatafile" );
	if ( pPriceSheetKV->LoadFromFile( g_pFullFileSystem, k_chStoreFilename, "GAME" ) )
	{
		if ( !m_PriceSheet.InitFromKV( pPriceSheetKV ) )
		{
			EmitError( SPEW_GC, "Unable to initialize store price sheet!\n" );
			return false;
		}

		m_PriceSheet.SetVersionStamp( CRTime::RTime32TimeCur() );

		// Remove keys we don't want to send to clients (!).
		KeyValues *pKVTimedSales = pPriceSheetKV->FindKey( "timed_sales" );
		if ( pKVTimedSales )
		{
			pPriceSheetKV->RemoveSubKey( pKVTimedSales );
			pKVTimedSales->deleteThis();
		}

		pPriceSheetKV->WriteAsBinary( m_bufSerializedPriceSheet );
	}
	else
	{
		EmitError( SPEW_GC, "Unable to load store.txt!\n" );
		return false;
	}

	// Set up the initial state for our popular items after a startup. We have to do this manually here because
	// it needs to take place after the item schema *and* the store price sheet are initialized.
	GGCEcon()->SeedPopularItems();

	const char k_chItemsGameFilename[] = "scripts/items/items_game.txt";
	m_rtItemsGameLastModified = g_pFullFileSystem->GetFileTime( k_chItemsGameFilename, "GAME" );

	KeyValuesAD pItemsGameKV( "ItemsGameFile" );
	if ( pItemsGameKV->LoadFromFile( g_pFullFileSystem, k_chItemsGameFilename, "GAME" ) )
	{
		pItemsGameKV->WriteAsBinary( m_bufSerializedItemsGame );
		m_unItemsGameVersion = CEconItemSchema::CalculateKeyValuesVersion( pItemsGameKV );
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Loaded item schema version %08X from %s\n", m_unItemsGameVersion, k_chItemsGameFilename );
	}
	else
	{
		EmitError( SPEW_GC, "Unable to load %s!\n", k_chItemsGameFilename );
		return false;
	}

	// Determine how to distribute items_game info.
	// On dev universe, just always send the file contents
	m_szItemsGameURL[0] = '\0';
	if ( GGCHost()->GetUniverse() != k_EUniverseDev )
	{
		KeyValuesAD pItemsGameConfigKV( "ItemsGameConfig" );
		if ( pItemsGameConfigKV->LoadFromFile( g_pFullFileSystem, "scripts/items/unencrypted/items_game_config.txt", "GAME" ) )
		{
			const char *szDigest = pItemsGameConfigKV->GetString( "sha1", "" );
			if ( strlen(szDigest) != 40 )
			{
				EmitError( SPEW_GC, "items_game_config.txt has missing or invalid sha1!\n" );
				return false;
			}

			// Verify that the config file has the proper hash!  This confirms that whoever deployed the
			// file to the CDN deployed the same file that we are using, and we won't be telling
			// clients to update their schema from a 404 URL.
			char chActualDigest[44];
			if ( !ComputeFileSHA1Ascii( k_chItemsGameFilename, chActualDigest ) )
			{
				Assert( false ); // but we just loaded it earlier!
				EmitError( SPEW_GC, "Unable to get SHA1 of %s!\n", k_chItemsGameFilename );
				return false;
			}
			if ( Q_stricmp( szDigest, chActualDigest ) )
			{
				EmitError( SPEW_GC, "Hash mismatch of %s vs. expected value in items_game_config.txt!\n", k_chItemsGameFilename );
				EmitError( SPEW_GC, "Actual hash is %s, expected value is %s\n", chActualDigest, szDigest );
				return false;
			}

			// Format the URL
			if ( !GGCEcon()->FormatCDNHashedFileUrl( k_chItemsGameFilename, szDigest, m_szItemsGameURL, sizeof(m_szItemsGameURL) ) )
			{
				m_szItemsGameURL[0] = '\0';
			}
		}
		else
		{
			EmitError( SPEW_GC, "Unable to load items_game_config.txt!\n" );
			return false;
		}
	}

	if ( m_szItemsGameURL[0] == '\0' )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "No item schema URL; direct data will be delivered to clients\n" );
	}
	else
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Item schema URL: %s\n", m_szItemsGameURL );
	}

	// Load up icon URLs
	{
		KeyValuesAD pItemIconsConfigKV( "ItemIconsConfig" );
		const char *szIconTable = "scripts/items/unencrypted/item_icons_config.txt";
		if ( pItemIconsConfigKV->LoadFromFile( g_pFullFileSystem, szIconTable, "GAME" ) )
		{
			// Fetch CDN root
			const char *pCdnRoot = GGCEcon()->GetCDNURL();
			Assert( pCdnRoot != NULL && pCdnRoot[0] );

			// Set URLs for each item
			int nDefCount = GetItemSchema()->GetItemDefinitionMap().Count();
			for ( int idx = 0 ; idx < nDefCount ; ++idx )
			{
				CEconItemDefinition *def = GetItemSchema()->GetItemDefinitionMap()[idx];

				const char *szName = def->GetInventoryImage();
				if ( szName == NULL || szName[0] == '\0' )
				{
					continue;
				}

				char fname[ MAX_PATH ];
				Q_FileBase( szName, fname, sizeof(fname) );

				KeyValues *pKey = pItemIconsConfigKV->FindKey(fname);
				if ( pKey == NULL )
				{
					EmitWarning( SPEW_GC, SPEW_ALWAYS, "Item icon '%s' not found in %s\n", fname, szIconTable);
					continue;
				}

				char szUrl[512];
				const char *szRelName;

				szRelName = pKey->GetString( "url", "" );
				if ( *szRelName )
				{
					Q_snprintf( szUrl, sizeof(szUrl), "%s%s", pCdnRoot, szRelName );
					def->SetIconURLSmall( szUrl );
				}

				szRelName = pKey->GetString( "url_large", "" );
				if ( *szRelName )
				{
					Q_snprintf( szUrl, sizeof(szUrl), "%s%s", pCdnRoot, szRelName );
					def->SetIconURLLarge( szUrl );
				}
			}
		}
		else
		{
			EmitError( SPEW_GC, "Unable to load %s!\n", szIconTable );
			return false;
		}
	}

	{
		CSQLAccess sqlAccess;
		if ( sqlAccess.BYieldingExecuteSingleResult<uint64, uint64>( NULL, "SELECT MAX(TxnID) FROM TFTransaction", k_EGCSQLType_int64, &m_ulNextOrderID, NULL ) )
		{
			m_ulNextOrderID++; // our next ID is one past the current max ID
		}
		else
		{
			EmitError( SPEW_GC, "Unable to select max transaction ID\n" );
			return false;
		}
	}

	// make sure we have a status entry
	CSchStatus schStatus;
	CSQLAccess sqlAccess;
	if( !sqlAccess.BYieldingReadRecordWithWhereColumns( &schStatus, CSET_FULL( CSchStatus ), CSET_EMPTY( CSchStatus ) ) )
	{
		// if we couldn't read the record we'll need to insert one with default values
		schStatus.m_rtime32LastSettlement = CRTime::RTime32FromString( "2010-01-01" ); // process all transactions the first time

		DbgVerify( sqlAccess.BYieldingInsertRecord( &schStatus ) );
	}

	if ( !BYieldingFinishStartup_Experiments() )
	{
		EmitError( SPEW_GC, "Unable to initialize experiments!\n" );
		return false;
	}

	if ( !BYieldingFinishStartup_SteamWorkshop() )
	{
		EmitError( SPEW_GC, "Unable to initialize Steam Workshop data!\n" );
		return false;
	}

	if ( !BYieldingFinishStartup_ExportPaymentRules() )
	{
		EmitError( SPEW_GC, "Unable to initialize payment rules!\n" );
		return false;
	}

	return true;
}

static bool BYieldingDispatchPaymentRulesWebAPICall( CSteamAPIRequest& apiRequest )
{
	CHTTPResponse apiResponse;
	if ( !GGCGameBase()->BYieldingSendHTTPRequest( &apiRequest, &apiResponse ) )
	{
		EmitError( SPEW_GC, "Payment rules: web API call to %s did not get a response.\n", apiRequest.GetURL() );
		return false;
	}

	KeyValuesAD pKVResponse( "response" );
	pKVResponse->UsesEscapeSequences( true );
	pKVResponse->LoadFromBuffer( "webResponse", *apiResponse.GetBodyBuffer() );

	if ( k_EHTTPStatusCode200OK != apiResponse.GetStatusCode() || k_EResultOK != pKVResponse->GetInt( "result" ) )
	{
		EmitError( SPEW_GC, "Payment rules: web API call to %s failed with status %d, error %d: %s\n", 
			apiRequest.GetURL(),
			apiResponse.GetStatusCode(),
			pKVResponse->GetInt( "result", 0 ), 
			pKVResponse->GetString( "error", "<unspecified>" ) );
		return false;
	}

	return true;
}

struct PaymentInfo_t
{
	uint64		ulSteamId;
	uint32		unGameItemId;
	float		fRevenuePercentage;
	const char	*sGameItemDescription;
};

static PaymentInfo_t s_PaymentInfo[] = {
// valve items
	76561198046010419,	1,		100.0,			"AUTOMATON'S TOPHAT",
	76561198046010419,	2,		100.0,			"BIONIC BEANIE",
	76561198046010419,	3,		100.0,			"MOUSTACHIO",
	76561198046010419,	4,		100.0,			"NINJA SKINS",
	76561198046010419,	5,		100.0,			"MILITARY SKINS",
	76561198046010419,	6,		100.0,			"STARBURST SKINS",
	76561198046010419,	7,		100.0,			"MOON SKINS",
	76561198046010419,	8,		100.0,			"WCC SKINS",
	76561198046010419,	9,		100.0,			"SAFETY GLASSES",
	76561198046010419,	10,		100.0,			"P-BODY SITSPIN",
	76561198046010419,	11,		100.0,			"CUBE N SKULL FLAGS",
	76561198046010419,	12,		100.0,			"MOON FLAG",
	76561198046010419,	14,		100.0,			"METALLIC MOUSTACHE",
	76561198046010419,	15,		100.0,			"P-BODY FACEPALM",
	76561198046010419,	16,		100.0,			"P-BODY SHRUG",
	76561198046010419,	17,		100.0,			"P-BODY THUMBS UP",
	76561198046010419,	18,		100.0,			"P-BODY FIST PUMP",
	76561198046010419,	19,		100.0,			"P-BODY PRETZEL WAVE",
	76561198046010419,	20,		100.0,			"P-BODY SPIN JUMP",
	76561198046010419,	21,		100.0,			"ATLAS FACEPALM",
	76561198046010419,	22,		100.0,			"ATLAS SHRUG",
	76561198046010419,	23,		100.0,			"ATLAS THUMBS UP",
	76561198046010419,	24,		100.0,			"ATLAS FIST PUMP",
	76561198046010419,	25,		100.0,			"ATLAS HEAD SPIN",
	76561198046010419,	26,		100.0,			"ATLAS DANCE SPIN",
	76561198046010419,	27,		100.0,			"BOT'S BERET",
	76561198046010419,	28,		100.0,			"ATLAS DRIBBLE",
	76561198046010419,	29,		100.0,			"ATLAS ROLL",
	76561198046010419,	30,		100.0,			"P-BODY SELFSPIN",
// partner items
 	76561198041729568,	31,		50.0,			"AMNESIA FLAG",
	76561198041704453,	32,		50.0,			"AUDIOSURF FLAG",
	76561198041729712,	33,		50.0,			"BIT.TRIP FLAG",
	76561198041704495,	34,		50.0,			"COGS FLAG",
	76561198041704273,	35,		50.0,			"1 2 3 KICK IT FLAG",
	76561198041729734,	36,		50.0,			"DEFENSE GRID FLAG",
	76561198041729758,	37,		50.0,			"KILLING FLOOR FLAG",
	76561198041704273,	38,		50.0,			"AaaaaAA!!! FLAG",
	76561198041729758,	39,		50.0,			"THE BALL FLAG",
	76561198041729784,	40,		50.0,			"RUSH FLAG",
	76561198041729806,	41,		50.0,			"SUPER MEAT BOY FLAG",
	76561198041729784,	42,		50.0,			"TOKI TORI FLAG",
	76561198041704273,	43,		50.0,			"THE WONDERFUL END OF THE WORLD FLAG",
// bundles
	// 2000		"COMPLETE PACK"
	76561198046010419,	2000,	80.555555556,			"COMPLETE PACK",  // 29 VALVE ITEMS
	76561198041729568,	2000,	1.3890004717,			"COMPLETE PACK",  // AMNESIA FLAG
	76561198041704453,	2000,	1.3890004717,			"COMPLETE PACK",  // AUDIOSURF FLAG
	76561198041729712,	2000,	1.3890004717,			"COMPLETE PACK",  // BIT.TRIP FLAG
	76561198041704495,	2000,	1.3890004717,			"COMPLETE PACK",  // COGS FLAG
	76561198041704273,	2000,	1.3890004717,			"COMPLETE PACK",  // 1 2 3 KICK IT FLAG
	76561198041729734,	2000,	1.3890004717,			"COMPLETE PACK",  // DEFENSE GRID FLAG
	76561198041729758,	2000,	1.3890004717,			"COMPLETE PACK",  // KILLING FLOOR FLAG
	// 2001		"COMPLETE PACK (PART 2)"
	76561198046010419,	2001,	69.047619048,			"COMPLETE PACK (PART 2)",  // 29 VALVE ITEMS
	76561198041729568,	2001,	1.1905015047,			"COMPLETE PACK (PART 2)",  // AMNESIA FLAG
	76561198041704453,	2001,	1.1905015047,			"COMPLETE PACK (PART 2)",  // AUDIOSURF FLAG
	76561198041729712,	2001,	1.1905015047,			"COMPLETE PACK (PART 2)",  // BIT.TRIP FLAG
	76561198041704495,	2001,	1.1905015047,			"COMPLETE PACK (PART 2)",  // COGS FLAG
	76561198041704273,	2001,	3.5714986724,			"COMPLETE PACK (PART 2)",  // 1 2 3 KICK IT FLAG, AaaaaAA!!! FLAG, THE WONDERFUL END OF THE WORLD FLAG
	76561198041729734,	2001,	1.1905015047,			"COMPLETE PACK (PART 2)",  // DEFENSE GRID FLAG
	76561198041729758,	2001,	2.3809971677,			"COMPLETE PACK (PART 2)",  // KILLING FLOOR FLAG, THE BALL FLAG
	76561198041729784,	2001,	2.3809971677,			"COMPLETE PACK (PART 2)",  // RUSH FLAG, TOKI TORI FLAG
	76561198041729806,	2001,	1.1905015047,			"COMPLETE PACK (PART 2)",  // SUPER MEAT BOY FLAG
	// 2002		"ARG FLAGS CATCHUP PACK"
	76561198041704273,	2002,	16.666884658,			"ARG FLAGS CATCHUP PACK",  // AaaaaAA!!! FLAG, THE WONDERFUL END OF THE WORLD FLAG
	76561198041729758,	2002,	8.3333333334,			"ARG FLAGS CATCHUP PACK",  // THE BALL FLAG
	76561198041729784,	2002,	16.666884658,			"ARG FLAGS CATCHUP PACK",  // RUSH FLAG, TOKI TORI FLAG
	76561198041729806,	2002,	8.3333333334,			"ARG FLAGS CATCHUP PACK",  // SUPER MEAT BOY FLAG
};

bool CEconManager::BYieldingFinishStartup_ExportPaymentRules()
{
	if ( !gc_steam_payment_rules_enabled.GetBool() )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Steam payment rule export disabled.\n" );
		return true;
	}

	CSteamAPIRequest PartnerItemsWebAPI( k_EHTTPMethodPOST, "ISteamWorkshop", "SetPartnerItemPaymentRules", 1 );
	PartnerItemsWebAPI.SetPOSTParamString( "appid", "620" );
	PartnerItemsWebAPI.SetPOSTParamUInt32( "itemcount", ARRAYSIZE( s_PaymentInfo ) );

	for ( int i = 0; i < ARRAYSIZE( s_PaymentInfo ); ++i )
	{
		const PaymentInfo_t& partnerData = s_PaymentInfo[i];

		PartnerItemsWebAPI.SetPOSTParamUInt64( CFmtStr( "steamid[%u]", i ),				partnerData.ulSteamId );
		PartnerItemsWebAPI.SetPOSTParamUInt32( CFmtStr( "gameitemid[%u]", i ),			partnerData.unGameItemId );
		PartnerItemsWebAPI.SetPOSTParamFloat( CFmtStr( "revenuepercentage[%u]", i ),	partnerData.fRevenuePercentage );
		PartnerItemsWebAPI.SetPOSTParamString( CFmtStr( "gameitemdescription[%u]", i ), partnerData.sGameItemDescription );
	}

	if ( !BYieldingDispatchPaymentRulesWebAPICall( PartnerItemsWebAPI ) && gc_steam_payment_rules_webapi_errors_are_fatal.GetBool() )
		return false;

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Loads experiments data
//-----------------------------------------------------------------------------
bool CEconManager::BYieldingFinishStartup_Experiments()
{
	CSQLAccess sqlAccess;

	// for each experiment, fill out how many people are currently in each
	static const CColumnSet csExperimentGroup = CSET_1_COL( CSchExperimentGroup, k_iField_unNumParticipants );
	CFmtStr1024 sStatement;
	BuildSelectStatementText( &sStatement, csExperimentGroup );
	sStatement.Append( " WHERE ExperimentID = ? AND GroupNumber = ?" );

	CSQLAccess sqlAccessForInserts;

	CUtlVector< CExperimentDefinition > &vecExperiments = GetItemSchema()->GetExperiments();
	FOR_EACH_VEC( vecExperiments, i )
	{
		CExperimentDefinition &experiment = vecExperiments[i];
		if ( experiment.IsEnabled() == false )
		{
			continue;
		}
		CUtlVector< experiment_group_t > &groups = experiment.GetGroups();
		uint32 unNumParticipants = 0;
		FOR_EACH_VEC( groups, j )
		{
			experiment_group_t &group = groups[j];
			CSQLAccess sqlAccess;
			sqlAccess.AddBindParam( experiment.GetID() );
			sqlAccess.AddBindParam( j );
			if ( !sqlAccess.BYieldingExecute( "ExperimentGroup", sStatement ) )
			{
				continue;
			}
			// if there is no row, then insert one
			if ( sqlAccess.GetResultSetRowCount( 0 ) == 0 )
			{
				if ( !sqlAccessForInserts.BInTransaction() )
				{
					sqlAccessForInserts.BBeginTransaction( "AddExperimentGroups" );
				}					
				CSchExperimentGroup experimentGroupRow;
				experimentGroupRow.m_unExperimentID = experiment.GetID();
				experimentGroupRow.m_unGroupNumber = j;
				experimentGroupRow.m_unNumParticipants = 0;
				sqlAccessForInserts.BYieldingInsertRecord( &experimentGroupRow );
				continue;
			}
			// read out the number of participants
			CSchExperimentGroup experimentGroupRow;
			sqlAccess.GetResultRecord( 0, 0 ).BWriteToRecord( &experimentGroupRow, csExperimentGroup );
			group.m_unNumParticipants = experimentGroupRow.m_unNumParticipants;
			unNumParticipants += experimentGroupRow.m_unNumParticipants;
		}
		experiment.SetNumParticipants( unNumParticipants );
	}

	// add rows to DB
	if ( sqlAccessForInserts.BInTransaction() )
	{
		return sqlAccessForInserts.BCommitTransaction();
	}		

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
static void AddSteamWorkshopItemDataToAPIRequest( CSteamAPIRequest &apiRequest, uint32 unItemDefIndex, const char *pDescription, uint32 unItemNumber, uint64 nPublishedFileID, float flRevenuePercentage )
{
	apiRequest.SetPOSTParamUInt64( CFmtStr( "publishedfileid[%u]", unItemNumber ), nPublishedFileID );
	apiRequest.SetPOSTParamUInt32( CFmtStr( "gameitemid[%u]", unItemNumber ), unItemDefIndex );
	apiRequest.SetPOSTParamFloat( CFmtStr( "revenuepercentage[%u]", unItemNumber ), flRevenuePercentage );
	apiRequest.SetPOSTParamString( CFmtStr( "gameitemdescription[%u]", unItemNumber ), pDescription );	
	apiRequest.SetPOSTParamString( CFmtStr( "developeruserdata[%u]", unItemNumber ), CFmtStr( "%u", unItemDefIndex ) );		
}

//-----------------------------------------------------------------------------
// Purpose:
// Input  : pkvWorkshopItems - full Workshop init file KV block
//			pWorkshopItemDef - the item definition of the item that's responsible
//							   for adding these subitems -- might be a tool or a
//							   bundle
//			vecSubItems - list of the item definitions we're going to be adding;
//						  guaranteed to have only valid entries
//-----------------------------------------------------------------------------
bool AddSteamWorkshipSubItemDataToAPIRequest ( KeyValues *pkvWorkshopItems, const CEconItemDefinition *pWorkshopItemDef, float fBaseRevenueSharePercentage, const CUtlVector<CEconItemDefinition *>& vecSubItems, CSteamAPIRequest *out_pApiRequest, uint32 *out_punNumItems )
{
	Assert( pkvWorkshopItems );
	Assert( out_pApiRequest );

	if ( vecSubItems.Count() == 0 )
		return false;

	// revenue percentage each item gets, split evenly among all the items for simplicity
	// (instead of trying to figure out relative weighting, which may change mid-month)
	const float flRevenuePercentage = fBaseRevenueSharePercentage / float ( max( 1, vecSubItems.Count() ) );

	FOR_EACH_VEC( vecSubItems, i )
	{
		const CEconItemDefinition *pSubItemDef = vecSubItems[i];

		// not all items in a bundle need to be a workshop item (e.g. a Valve created hat in a bundle with community contributor items),
		// but revenue is still split evenly among all the items
		KeyValues *pkvBundledItem = pkvWorkshopItems->FindKey( pSubItemDef->GetDefinitionName() );
		if ( pkvBundledItem )
		{
			// note that we still reference the workshop item, because that is the one that will be sold and matched in transactions
			uint64 nPublishedFileID = pkvBundledItem->GetUint64( "workshop_file_id", 0 );
			AddSteamWorkshopItemDataToAPIRequest( *out_pApiRequest, pWorkshopItemDef->GetDefinitionIndex(), CFmtStrMax( "%s [%s]", pWorkshopItemDef->GetDefinitionName(), pSubItemDef->GetDefinitionName() ), *out_punNumItems, nPublishedFileID, flRevenuePercentage );
			++(*out_punNumItems);
		}
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Tells Steam about Steam Workshop items
//-----------------------------------------------------------------------------
bool CEconManager::BYieldingFinishStartup_SteamWorkshop()
{
	if ( !cv_steam_workshop_enabled.GetBool() )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Steam Workshop integration disabled." );
		return true;
	}

	// Prepare the WebAPI request
	CSteamAPIRequest apiRequest( k_EHTTPMethodPOST, "ISteamWorkshop", "AssociateWorkshopItems", 1 );
	apiRequest.SetPOSTParamString( "appid", CFmtStr( "%u", GGCBase()->GetAppID() ) );

	const char *pchConfigFile;
	switch( GGCHost()->GetUniverse() )
	{
	case k_EUniversePublic:
		pchConfigFile = "scripts/items/unencrypted/steamworkshop_public.txt";
		break;
	case k_EUniverseBeta:
		pchConfigFile = "scripts/items/unencrypted/steamworkshop_beta.txt";
		break;
	default:
	case k_EUniverseInternal:
	case k_EUniverseDev:
		pchConfigFile = "scripts/items/unencrypted/steamworkshop_dev.txt";
		break;
	}

	KeyValuesAD pkvSteamWorkshop( "steamworkshop" );
	CUtlVector< CUtlString > vecErrors;
	if ( !pkvSteamWorkshop->LoadFromFile( g_pFullFileSystem, pchConfigFile, "GAME" ) )
	{
		EmitError ( SPEW_GC, "Unable to read the Steam Workshop items from %s\n", pchConfigFile );
		return false;
	}

	KeyValues *pkvWorkshopItems = pkvSteamWorkshop->FindKey( "items" );
	if ( !pkvSteamWorkshop )
	{
		EmitError ( SPEW_GC, "Unable to find SteamWorkshop 'items' block inside %s\n", pchConfigFile );
		return false;
	}

	CUtlRBTree< uint64, int > rbTreePublishedFileIDs;
	SetDefLessFunc( rbTreePublishedFileIDs );
	uint32 unNumItems = 0;
	FOR_EACH_TRUE_SUBKEY( pkvWorkshopItems, pkvItem )
	{
		const char *pName = pkvItem->GetName();
		CEconItemDefinition *pWorkshopItemDef = GetItemSchema()->GetItemDefinitionByName( pName );
		if ( !pWorkshopItemDef )
		{
			EmitError ( SPEW_GC, "Unable to find item '%s' for Steam Workshop initialization!\n", pName );
			return false;
		}

		// overall revenue percentage allocated for this item
		float flRevenuePercentage = pkvItem->GetFloat( "revenue_split", 0.0f );

		// check to make sure, at the top level, there is only one reference to each published file
		// otherwise there may be copy & paste errors
		uint64 nPublishedFileID = pkvItem->GetUint64( "workshop_file_id", 0 );
		if ( nPublishedFileID != 0 )
		{
			if ( rbTreePublishedFileIDs.Find( nPublishedFileID ) != rbTreePublishedFileIDs.InvalidIndex() )
			{
				EmitError( SPEW_GC, "More than one item points to the same workshop published file! %s => %llu.\n", pName, nPublishedFileID );
				return false;
			}
			rbTreePublishedFileIDs.Insert( nPublishedFileID );
		}

		if ( pWorkshopItemDef->IsBundle() )
		{
			// bundle items should never have any workshop IDs specified
			if ( nPublishedFileID != 0 )
			{
				EmitError ( SPEW_GC, "Bundled item '%s' specified non-zero workshop ID '%llu' for Steam Workshop initialization!\n", pName, nPublishedFileID );
				return false;
			}

			bundleinfo_t *pBundleInfo = pWorkshopItemDef->GetBundleInfo();

			// build list of valid workshop items
			CUtlVector<CEconItemDefinition *> vecBundledItemDefs;
			FOR_EACH_VEC( pBundleInfo->vecItemDefIDs, bundleIdx )
			{
				CEconItemDefinition *pBundledItemDef = GetItemSchema()->GetItemDefinition( pBundleInfo->vecItemDefIDs[bundleIdx] );
				if ( !pBundledItemDef )
				{
					EmitError ( SPEW_GC, "Unable to find bundled item '%u' for Steam Workshop initialization!\n", pBundleInfo->vecItemDefIDs[bundleIdx] );
					return false;
				}

				vecBundledItemDefs.AddToTail( pBundledItemDef );
			}

			if ( !AddSteamWorkshipSubItemDataToAPIRequest( pkvWorkshopItems, pWorkshopItemDef, flRevenuePercentage, vecBundledItemDefs, &apiRequest, &unNumItems ) )
				return false;
		}
		else
		{
			// if we're not a bundle, maybe we're manually specifying our "bundle" contents via a bunch
			// of other item definitions -- we use this functionality to manually share a single item's revenue
			// across a bunch of contributors, ie., for sharing the revenue from a tool
			KeyValues *pkvMultipleWorkshopIDRoot = pkvItem->FindKey( "workshop_file_ids" );
			if ( pkvMultipleWorkshopIDRoot )
			{
				CUtlVector<CEconItemDefinition *> vecSubItemDefs;
				FOR_EACH_SUBKEY( pkvMultipleWorkshopIDRoot, pkvSubItem )
				{
					CEconItemDefinition *pSubItemDef = GetItemSchema()->GetItemDefinitionByName( pkvSubItem->GetName() );
					if ( !pSubItemDef )
					{
						EmitError ( SPEW_GC, "Unable to find sub item '%s' for Steam Workshop initialization!\n", pkvSubItem->GetName() );
						return false;
					}

					vecSubItemDefs.AddToTail( pSubItemDef );
				}

				if ( !AddSteamWorkshipSubItemDataToAPIRequest( pkvWorkshopItems, pWorkshopItemDef, flRevenuePercentage, vecSubItemDefs, &apiRequest, &unNumItems ) )
					return false;
			}
			// nope, this is just a single standard item
			else
			{	
				AddSteamWorkshopItemDataToAPIRequest( apiRequest, pWorkshopItemDef->GetDefinitionIndex(), pWorkshopItemDef->GetDefinitionName(), unNumItems, nPublishedFileID, flRevenuePercentage );
				++unNumItems;
			}
		}
	}

	if ( unNumItems > 0 )
	{
		apiRequest.SetPOSTParamUInt32( "itemcount", unNumItems );
		CHTTPResponse apiResponse;
		if ( !GGCGameBase()->BYieldingSendHTTPRequest( &apiRequest, &apiResponse ) )
		{
			EmitError( SPEW_GC, "Web call to %s did not get a response.\n", apiRequest.GetURL() );
			return false;
		}

		if ( k_EHTTPStatusCode200OK != apiResponse.GetStatusCode() )
		{
			EmitError( SPEW_GC, "Web call to %s got failure code %d\n", apiRequest.GetURL(), apiResponse.GetStatusCode() );
			return false;
		}

		KeyValuesAD pKVResponse( "response" );
		pKVResponse->UsesEscapeSequences( true );
		pKVResponse->LoadFromBuffer( "webResponse", *apiResponse.GetBodyBuffer() );

		if ( k_EResultOK != pKVResponse->GetInt( "result" ) )
		{
			EmitError( SPEW_MICROTXN, "Web call to %s failed with error %d: %s\n", 
				apiRequest.GetURL(),
				pKVResponse->GetInt( "error/errorcode", k_EPurchaseResultFail ), 
				pKVResponse->GetString( "error/errordesc" ) );
			return false;
		}
		else
		{
			KeyValues *pContributors = pKVResponse->FindKey( "contributors", false );
			if ( pContributors )
			{
				FOR_EACH_TRUE_SUBKEY( pContributors, pItem )
				{
					CEconItemDefinition *pWorkshopItemDef = GetItemSchema()->GetItemDefinition( Q_atoi( pItem->GetName() ) );
					if ( !pWorkshopItemDef || pWorkshopItemDef->IsBundle() )
						continue;

					FOR_EACH_SUBKEY( pItem, pIndividualContributor )
					{
						EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Item %s has contributor %u\n", pWorkshopItemDef->GetDefinitionName(), pIndividualContributor->GetInt() );
						GEconManager()->AddSteamWorkshopContributor( pIndividualContributor->GetInt(), pWorkshopItemDef->GetDefinitionIndex() );
					}
				}
			}
		}
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Loads all TF shared objects into the cache
//-----------------------------------------------------------------------------
bool CEconManager::BYieldingLoadIndividualSOCache( CEconSharedObjectCache *pSOCache )
{
	// @note Tom Bui: for some reason, we sometimes hit this before the item schema is up, which matches
	// what we are seeing where there are lingering jobs before the new GC prop is finished
	static CSchemaAttributeDefHandle pAttrib_TradableAfter( "tradable after date" );
	if ( pAttrib_TradableAfter == NULL )
	{
		EmitError( SPEW_GC, "Unable to find attribute 'tradable after date' in BYieldingLoadIndividualSOCache()!\n" );
		return false;
	}
	const attrib_definition_index_t kAttribID_TradableAfter = pAttrib_TradableAfter->GetDefinitionIndex();

	// game servers don't have anything in their caches.
	Assert( pSOCache->GetOwner().BIndividualAccount() );

	// set the ban flag if they're banned. This will prevent any subscriptions
	// to the user's SO cache.
	CAccountDetails *pAccountDetails = GGCBase()->YieldingGetAccountDetails( pSOCache->GetOwner() );
	if ( pAccountDetails == NULL )
	{
		EmitError( SPEW_GC, "Unable to get account details for %s in BYieldingLoadIndividualSOCache()\n", pSOCache->GetOwner().Render() );
		return false;
	}

	bool bRemovedNonPurchasedItems = pAccountDetails->BIsVacBanned();
	pSOCache->SetIsVACBanned( pAccountDetails->BIsVacBanned() );
	pSOCache->SetIsSchoolAccount( pAccountDetails->BIsSchoolAccount() );
	pSOCache->SetIsCafeAccount( pAccountDetails->BIsCyberCafe() );
	pSOCache->SetIsLimited( pAccountDetails->BIsLimitedAccount() );

	uint32 unAccountID = pSOCache->GetOwner().GetAccountID();

	// for converting items from the old unique quality value to the new unique quality value
	static CUtlMap< uint32, bool, int > sMapKeepUnique( DefLessFunc( uint32 ) );
	if ( sMapKeepUnique.Count() == 0 )
	{
		const CEconItemSchema::ItemDefinitionMap_t& mapItemDefs = GEconManager()->GetItemSchema()->GetItemDefinitionMap();
		FOR_EACH_MAP( mapItemDefs, i )
		{
			CEconItemDefinition *pItemDef = mapItemDefs[i];
			const char *pCraftClass = pItemDef->GetRawDefinition()->GetString( "craft_class" );
			// if this is a weapon or a hat that can be crafted, then they should stay unique
			if ( pCraftClass != NULL && ( Q_strcmp( pCraftClass, "weapon" ) == 0 || Q_strcmp( pCraftClass, "hat" ) == 0 ) )
			{
				continue;
			}
			sMapKeepUnique.Insert( pItemDef->GetDefinitionIndex(), true );
		}
	}

	// Build the query. We only need to do that once.
	enum
	{
		kQueryResultSet_GameAccount			= 0,
		kQueryResultSet_Items				= 1,
		kQueryResultSet_Attributes			= 2,
		kQueryResultSet_Recipes				= 3,
		kQueryResultSet_Experiments			= 4,
		kQueryResultSet_ClaimCodes			= 5,
		kQueryResultSet_EquippedInstances	= 6,
		kQueryResultSet_SelectedItemPresets	= 7,
		kQueryResultSet_ItemPresetInstances	= 8,

		kQueryResultSetCount
	};

	static uint32 sExpectedResults = 0;
	static CFmtStrMax sLoadQuery;
	if ( 0 == sLoadQuery.Length() )
	{
		sLoadQuery.Append( 
			"DECLARE @AccountID int "
			"SET @AccountID = ? " );

		// GameAccount
		CFmtStr1024 sStatement;
		BuildSelectStatementText( &sStatement, CSET_FULL( CSchGameAccount ) );
		sStatement.Append( " WHERE AccountID = @AccountID " );
		sLoadQuery.Append( sStatement );
		DbgVerify( kQueryResultSet_GameAccount == sExpectedResults++ );

		// EconItems
		sLoadQuery.Append( 
			// Items, ordered by ID
			"SELECT ID, OriginalID, DefIndex, [Level], EQuality, Inventory, Quantity, Name, Item.Flags, Item.Origin, Item.Style, Description "
			"FROM Item "
			"WHERE Item.AccountID = @AccountID "
			"ORDER BY ID ASC " );
		DbgVerify( kQueryResultSet_Items == sExpectedResults++ );

		sLoadQuery.Append( 
			// Attributes, ordered by the same ID so we can iterate over them
			// in sync with items
			"SELECT a.ItemId, a.AttrDefIndex, a.Value "
			"FROM ItemAttribute a INNER JOIN Item i ON a.ItemID = i.ID "
			"WHERE i.AccountID = @AccountID "
			"ORDER BY i.ID ASC " );
		DbgVerify( kQueryResultSet_Attributes == sExpectedResults++ );

		// Recipes
		BuildSelectStatementText( &sStatement, CSET_FULL( CSchRecipe ) );
		sStatement.Append( " WHERE AccountID = @AccountID " );
		sLoadQuery.Append( sStatement );
		DbgVerify( kQueryResultSet_Recipes == sExpectedResults++ );

		// Experiment
		BuildSelectStatementText( &sStatement, CSET_FULL( CSchExperiment ) );
		sStatement.Append( " WHERE AccountID = @AccountID " );
		sLoadQuery.Append( sStatement );
		DbgVerify( kQueryResultSet_Experiments == sExpectedResults++ );

		// Claim codes
		BuildSelectStatementText( &sStatement, CSET_FULL( CSchAssignedClaimCode ) );
		sStatement.Append( " WHERE AccountID = @AccountID " );
		sLoadQuery.Append( sStatement );
		DbgVerify( kQueryResultSet_ClaimCodes == sExpectedResults++ );

		// Current item equipped state, ordered by item IDs for easy iteration.
		BuildSelectStatementText( &sStatement, CSET_FULL( CSchEquipInstance ) );
		sStatement.Append( " WHERE AccountID = @AccountID " );
		sStatement.Append( " ORDER BY ItemID ASC " );
		sLoadQuery.Append( sStatement );
		DbgVerify( kQueryResultSet_EquippedInstances == sExpectedResults++ );

		// Selected items
		BuildSelectStatementText( &sStatement, CSET_FULL( CSchSelectedItemPreset ) );
		sStatement.Append( " WHERE AccountID = @AccountID " );
		sLoadQuery.Append( sStatement );
		DbgVerify( kQueryResultSet_SelectedItemPresets == sExpectedResults++ );

		// Item presets
		BuildSelectStatementText( &sStatement, CSET_FULL( CSchItemPresetInstance ) );
		sStatement.Append( " WHERE AccountID = @AccountID " );
		sLoadQuery.Append( sStatement );
		DbgVerify( kQueryResultSet_ItemPresetInstances == sExpectedResults++ );
	}

	Assert( kQueryResultSetCount == sExpectedResults );

	// Load the cache from SQL
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( unAccountID );
	if( !sqlAccess.BYieldingExecute( "CEconManager::BYieldingLoadIndividualSOCache", sLoadQuery ) )
		return false;

	if ( sqlAccess.GetResultSetCount() != sExpectedResults )
	{
		EmitError( SPEW_GC, "Unable to load SO Cache for %s.  Got %d results back, but expected %d!\n", 
				   pSOCache->GetOwner().Render(), sqlAccess.GetResultSetCount(), sExpectedResults );
		return false;
	}

	// load the game account
	CEconGameAccount templateGameAccount( unAccountID );
	templateGameAccount.Obj().m_usWasFreeAccount = pAccountDetails->BIsFreeTrialAccountOrDemo() ? 1 : 0;
	if ( !pSOCache->BYieldingLoadSchSingleton<CEconGameAccount>( sqlAccess.GetResults()->GetResultSet( kQueryResultSet_GameAccount ), CSET_FULL( CSchGameAccount ), templateGameAccount ) )
		return false;

	// load the full set of our equipped items -- this data will be added to each item below as the items
	// themselves get loaded
	static CColumnSet csEquipInst = CSET_FULL( CSchEquipInstance );
	if ( !pSOCache->BYieldingLoadSchObjects<CEconEquipInstance>( sqlAccess.GetResults()->GetResultSet( kQueryResultSet_EquippedInstances ), csEquipInst, CEconEquipInstance() ) )
		return false;

	static CColumnSet csSelectedPresetItems = CSET_FULL( CSchSelectedItemPreset );
	if ( !pSOCache->BYieldingLoadProtoBufObjects<CSelectedItemPreset, CSchSelectedItemPreset>( sqlAccess.GetResults()->GetResultSet( kQueryResultSet_SelectedItemPresets ), csSelectedPresetItems ) )
		return false;

	static CColumnSet csItemPresetInstances = CSET_FULL( CSchItemPresetInstance );
	if ( !pSOCache->BYieldingLoadProtoBufObjects<CEconItemPresetInstance, CSchItemPresetInstance>( sqlAccess.GetResults()->GetResultSet( kQueryResultSet_ItemPresetInstances ), csItemPresetInstances ) )
		return false;

	CSQLAccess sqlAccessForUpdates;
	sqlAccessForUpdates.BBeginTransaction( "UpdateSOCache" );

	// if we haven't converted truly unique items back yet, then do so now
	CEconGameAccount *pGameAccount = (CEconGameAccount *)pSOCache->GetTypeCache( CEconGameAccount::k_nTypeID )->GetObject( 0 );
	bool bConvertedItems = ( pGameAccount->Obj().m_unFlags & kGameAccountFlags_ConvertedUniques ) != 0;
	if ( !bConvertedItems )
	{
		pGameAccount->Obj().m_unFlags |= kGameAccountFlags_ConvertedUniques;
	}
	bool bConvertedFlags = ( pGameAccount->Obj().m_unFlags & kGameAccountFlags_ConvertItemFlagsToOrigin ) != 0;
	if ( !bConvertedFlags )
	{
		pGameAccount->Obj().m_unFlags |= kGameAccountFlags_ConvertItemFlagsToOrigin;
	}
#ifdef PORTAL2_GC_DLL
	const bool bNeedToRemoveAllItems = false;
#else
	const bool bNeedToRemoveAllItems = ( pGameAccount->Obj().m_unFlags & kGameAccountFlags_RemoveCafeOrSchoolItems ) == 0 && ( pAccountDetails->BIsCyberCafe() || pAccountDetails->BIsSchoolAccount() );
#endif
	if ( bNeedToRemoveAllItems )
	{
		pGameAccount->Obj().m_unFlags |= kGameAccountFlags_RemoveCafeOrSchoolItems;
	}
	bool bNeedToCleanupItemNames = ( pGameAccount->Obj().m_unFlags & kGameAccountFlags_CleanupItemNames ) == 0;
	if ( bNeedToCleanupItemNames )
	{
		pGameAccount->Obj().m_unFlags |= kGameAccountFlags_CleanupItemNames;
	}
	bool bNeedToConvertEquipSlots = ( pGameAccount->Obj().m_unFlags & kGameAccountFlags_UpdatedEquippedSlots ) == 0;
	if ( bNeedToConvertEquipSlots )
	{
		pGameAccount->Obj().m_unFlags |= kGameAccountFlags_UpdatedEquippedSlots;
	}

	CColumnSet csUpdateGameAccount = CSET_EMPTY( CSchGameAccount );
	if ( bConvertedItems == false || bConvertedFlags == false || bNeedToRemoveAllItems || bNeedToCleanupItemNames || bNeedToConvertEquipSlots )
	{
		csUpdateGameAccount.BAddColumn( CSchGameAccount::k_iField_unFlags );
	}

	// Parse out the items
	static const CColumnSet csItem = CSET_12_COL( CSchItem, k_iField_ulID, k_iField_ulOriginalID, k_iField_unDefIndex, k_iField_unLevel, k_iField_nQuality, k_iField_unInventory, k_iField_unQuantity, k_iField_VarCharCustomName, k_iField_unFlags, k_iField_unOrigin, k_iField_unStyle, k_iField_VarCharCustomDesc );
	static const CColumnSet csAttr = CSET_3_COL( CSchItemAttribute, k_iField_ulItemID, k_iField_unAttrDefIndex, k_iField_unValue );
	static const CColumnSet scEquip = CSET_FULL( CSchEquipInstance );
	int nAttrRecord = 0;
	int iLastAttrRead = -1;
	int nEquipRecord = 0;
	int nLastReadEquipRecord = -1;
	CSchItemAttribute schAttribute;
	CSchEquipInstance schEquip;

	pSOCache->GetTypeCache( CEconItem::k_nTypeID, true )->EnsureCapacity( sqlAccess.GetResultSetRowCount( kQueryResultSet_Items ) );

	RTime32 rtNow = CRTime::RTime32TimeCur();

	// Get the items from the result and add them to the cache
	for ( uint32 nItemRecord = 0; nItemRecord < sqlAccess.GetResultSetRowCount( kQueryResultSet_Items ); nItemRecord++ )
	{
		CSchItem item;
		item.m_unAccountID = unAccountID;
		sqlAccess.GetResultRecord( kQueryResultSet_Items, nItemRecord ).BWriteToRecord( &item, csItem );
		const CEconItemDefinition *pItemDef = GetItemSchema()->GetItemDefinition( item.m_unDefIndex );
		if ( pItemDef == NULL )
		{
			EmitError( SPEW_GC,	"Unable to find item definition %d for item %llu owned by %s!\n", item.m_unDefIndex, item.m_ulID, pSOCache->GetOwner().Render() );
			continue;
		}

		CEconItem *pItem = new CEconItem;		
		pItem->DeserializeFromSchemaItem( item );

		// if we are removing all items...
		if ( bNeedToRemoveAllItems )
		{
			pItem->BYieldingAddRemoveToTransaction( sqlAccessForUpdates );
			YieldingAddAuditRecord( &sqlAccessForUpdates, pItem, unAccountID, k_EItemActionCafeOrSchoolItem_Remove, 0 );
			delete pItem;
			continue;
		}
		if ( bRemovedNonPurchasedItems && false == ( pItem->GetOrigin() == kEconItemOrigin_Purchased || pItem->GetOrigin() == kEconItemOrigin_StorePromotion ) )
		{
			pItem->BYieldingAddRemoveToTransaction( sqlAccessForUpdates );
			YieldingAddAuditRecord( &sqlAccessForUpdates, pItem, unAccountID, k_EItemActionVACBanned_Remove, 0 );
			delete pItem;
			continue;
		}

		// What slots is this item equipped in, if any?
		while ( (uint32)nEquipRecord < sqlAccess.GetResultSetRowCount( kQueryResultSet_EquippedInstances ) )
		{
			if ( nEquipRecord != nLastReadEquipRecord )
			{
				sqlAccess.GetResultRecord( kQueryResultSet_EquippedInstances, nEquipRecord ).BWriteToRecord( &schEquip, scEquip );
				nLastReadEquipRecord = nEquipRecord;
			}

			// Skip slots with nothing equipped.
			if ( schEquip.m_ulItemID != INVALID_ITEM_ID )
			{
				if ( schEquip.m_ulItemID > pItem->GetItemID() )
					break;

				if( schEquip.m_ulItemID == pItem->GetItemID() )
				{
					pItem->UpdateEquippedState( schEquip.m_unClassID, schEquip.m_unSlotID );
				}
			}

			nEquipRecord++;
		}

		// Get the item's custom attributes
		while ( (uint32)nAttrRecord < sqlAccess.GetResultSetRowCount( kQueryResultSet_Attributes ) )
		{
			if ( nAttrRecord != iLastAttrRead )
			{
				sqlAccess.GetResultRecord( kQueryResultSet_Attributes, nAttrRecord ).BWriteToRecord( &schAttribute, csAttr );
				iLastAttrRead = nAttrRecord;
			}

			if ( schAttribute.m_ulItemID > pItem->GetItemID() )
				break;

			if( schAttribute.m_ulItemID == pItem->GetItemID() )
			{
				bool bAddAttribute = true;
			
				if ( schAttribute.m_unAttrDefIndex == kAttribID_TradableAfter )
				{
					RTime32 rtTradableAfter = schAttribute.m_unValue;
					bAddAttribute = rtTradableAfter > rtNow;
				}

				if ( bAddAttribute )
				{
					pItem->AddCustomIntAttribute( schAttribute.m_unAttrDefIndex, schAttribute.m_unValue );
				}
			}

			nAttrRecord++;
		}

		pItem->Compact();
		ADDOBJECT( pSOCache, pItem );

		CColumnSet csUpdate = CSET_EMPTY( CSchItem );

		// converted items
		if ( !bConvertedItems || !bConvertedFlags )
		{
			// if this item is truly unique, keep it unique
			bool bKeepUnique = AE_DEPRECATED_UNIQUE == pItem->GetQuality() && sMapKeepUnique.IsValidIndex( sMapKeepUnique.Find( pItem->GetDefinitionIndex() ) );
			if ( bKeepUnique )
			{
				pItem->SetQuality( AE_UNIQUE );
				csUpdate.BAddColumn( CSchItem::k_iField_nQuality );
			}
			uint8 unFlags = pItem->GetFlags();
			uint8 unNewFlags = 0;
			// if this is a gift item, we want to make sure that it is tradable and craftable by removing those flags and marking it as a gift
			static CSchemaAttributeDefHandle pAttrDef_GifterAccountID( "gifter account id" );
			bool bGiftedItem = pItem->FindAttribute( pAttrDef_GifterAccountID );
			if ( bGiftedItem && bConvertedFlags == false )
			{
				pItem->SetOrigin( kEconItemOrigin_Gifted );
				csUpdate.BAddColumn( CSchItem::k_iField_unOrigin );
			}
			else if ( ( unFlags & kDeprecated_EconItemFlag_AchievementGrantedItem ) != 0 )
			{
				// make vintage achievement items be like any other vintage item
				// and all "new" (since the Mann-conomy update) achievement items will be NOT tradable
				if ( pItem->GetQuality() != AE_VINTAGE )
				{
					pItem->SetOrigin( kEconItemOrigin_Achievement );
					csUpdate.BAddColumn( CSchItem::k_iField_unOrigin );
				}
			}
			else if ( ( unFlags & kDeprecated_EconItemFlag_Purchased ) != 0 )
			{
				pItem->SetOrigin( kEconItemOrigin_Purchased );
				csUpdate.BAddColumn( CSchItem::k_iField_unOrigin );
			}
			else if ( ( unFlags & kDeprecated_EconItemFlag_Promotion ) != 0 )
			{
				pItem->SetOrigin( kEconItemOrigin_StorePromotion );
				csUpdate.BAddColumn( CSchItem::k_iField_unOrigin );
			}
			if ( !bConvertedFlags && unNewFlags != unFlags )
			{
				pItem->SetFlags( unNewFlags );
				csUpdate.BAddColumn( CSchItem::k_iField_unFlags );
			}
		}

		// if we are cleaning up names/descriptions with bogus characters
		if( bNeedToCleanupItemNames )
		{
			if( pItem->GetCustomName() )
			{
				wchar_t rwchName[ MAX_ITEM_CUSTOM_NAME_DATABASE_SIZE ];
				Q_UTF8ToUnicode( pItem->GetCustomName(), rwchName, sizeof( rwchName ) );
				if( BCleanupUserProvidedString( rwchName ) )
				{
					char rchFixedName[ MAX_ITEM_CUSTOM_NAME_DATABASE_SIZE ];
					Q_UnicodeToUTF8( rwchName, rchFixedName, sizeof( rchFixedName ) );
					pItem->SetCustomName( rchFixedName );
					csUpdate.BAddColumn( CSchItem::k_iField_VarCharCustomName );
				}
			}
			if( pItem->GetCustomDesc() )
			{
				wchar_t rwchDesc[ MAX_ITEM_CUSTOM_DESC_DATABASE_SIZE ];
				Q_UTF8ToUnicode( pItem->GetCustomDesc(), rwchDesc, sizeof( rwchDesc ) );
				if( BCleanupUserProvidedString( rwchDesc ) )
				{
					char rchFixedDesc[ MAX_ITEM_CUSTOM_DESC_DATABASE_SIZE ];
					Q_UnicodeToUTF8( rwchDesc, rchFixedDesc, sizeof( rchFixedDesc ) );
					pItem->SetCustomDesc( rchFixedDesc );
					csUpdate.BAddColumn( CSchItem::k_iField_VarCharCustomDesc );
				}
			}
		}

		// forced quality is different?
		if ( pItem->GetQuality() != pItemDef->GetForcedQuality() && pItemDef->GetForcedQuality() != k_unItemQuality_Any )
		{
			pItem->SetQuality( pItemDef->GetForcedQuality() );
			csUpdate.BAddColumn( CSchItem::k_iField_nQuality );
		}

		// update the record in the DB if there's anything to update
		if ( csUpdate.IsEmpty() == false )
		{
			static const CColumnSet csWhere = CSET_1_COL( CSchItem, k_iField_ulID );
			CSchItem item;
			pItem->SerializeToSchemaItem( item );
			sqlAccessForUpdates.BYieldingUpdateRecord( item, csWhere, csUpdate );
			YieldingAddAuditRecord( &sqlAccessForUpdates, pItem, unAccountID, k_EItemActionConvertItem, 0 );
		}

#ifdef TF_GC_DLL
		// update this item's equipped state from the old-style "use middle bits to represent classes"
		// format to the new format where we explicitly track
		if ( bNeedToConvertEquipSlots )
		{
			uint16 unEquipSlots = (uint16)((pItem->GetInventoryToken() & ~(kBackendPosition_Unacked | kBackendPosition_NewFormat)) >> 16);
			if ( unEquipSlots )
			{
				for ( int i = 0; i < 9; i++ )
				{
					// if the item was equipped for a class previously, we equip it in whatever the default
					// slot for the item is now
					if ( unEquipSlots & (1 << i) )
					{
						const equipped_class_t unClassID = i;
						const equipped_slot_t  unSlotID	 = pItem->GetItemDefinition()->GetLoadoutSlot( i );	// default loadout slot for this class

						// set up all the internal state of this item correctly including the GC-side equipment
						// map and the per-item equipped state
						CEconEquipInstance::AssignItemToSlot( unAccountID, pSOCache, pItem, unClassID, unSlotID );
					}
				}

				// clear out the bits that were set to indicate equipped state previously
				pItem->SetInventoryToken( pItem->GetInventoryToken() & (kBackendPositionMask_Position | kBackendPositionMask_FormatFlags) );
			}
		}
#endif // TF_GC_DLL
	}

	if ( csUpdateGameAccount.IsEmpty() == false )
	{
		static const CColumnSet csWhere = CSET_1_COL( CSchGameAccount, k_iField_unAccountID );
		sqlAccessForUpdates.BYieldingUpdateRecord( pGameAccount->Obj(), csWhere, csUpdateGameAccount );
	}

	// commit any changes
	sqlAccessForUpdates.BCommitTransaction( true );

	// Load any discovered recipes...
	static CColumnSet csRecipe = CSET_FULL( CSchRecipe );
	FOR_EACH_SQL_RESULT( sqlAccess, 3, recipeRecord )
	{
		CSchRecipe schRecipe;
		recipeRecord.BWriteToRecord( &schRecipe, csRecipe );

		// ...but only put recipes in the SO cache if they *aren't* always-known. Always-known
		// recipes will be loaded on the client. It's possible for formerly-discoverable-but-now-
		// always-known recipes to still be in the DB, which is why we check here.
		const CEconCraftingRecipeDefinition *pDefn = GetItemSchema()->GetRecipeDefinition( schRecipe.m_unDefIndex );
		if( pDefn && !pDefn->IsAlwaysKnown() )
		{
			CEconCraftingRecipe *pRecipe = new CEconCraftingRecipe( pDefn );
			pSOCache->AddObject( pRecipe );
		}
	}

	// load the game client account
	CEconGameAccountClient *pGAClient = new CEconGameAccountClient();
	pGAClient->Obj().set_additional_backpack_slots( pGameAccount->Obj().m_unAdditionalBackpackSlots );
	pGAClient->Obj().set_in_coaches_list( false );
	pGAClient->Obj().set_trade_ban_expiration( pGameAccount->Obj().m_rtime32TradeBanExpiration );
	pGAClient->Obj().set_need_to_choose_most_helpful_friend( ( pGameAccount->Obj().m_unFlags & kGameAccountFlags_NeedToChooseMostHelpfulFriend ) != 0 );
	pGAClient->Obj().set_preview_item_def( pGameAccount->Obj().m_unPreviewItemDef );

	// if Steam says we're a full account *or* we've made a purchase we force ourselves to be a full, premium
	// account; it's possible for these to be out of sync if for whatever reason subscribing to the game package
	// on the Steam side failed, or if the player was subscribed to the Steam package in advance but has never
	// made a purchase; we fall back to maximum permissiveness in these cases
	const bool bIsPremiumAccount = !pAccountDetails->BIsFreeTrialAccountOrDemo()
								|| (pGameAccount->Obj().m_unFlags & kGameAccountFlags_MadeFirstPurchase) != 0;

	pGAClient->Obj().set_trial_account( !bIsPremiumAccount );

	// we have to pass the game account client object in here because we haven't interested it into the SOCache
	// yet so there's no other way to find it
	pGAClient->Obj().set_eligible_for_online_play( pSOCache->BAllowedToPlayOnGameServers( pGAClient ) );

	pSOCache->AddObject( pGAClient );

	// if something has gone wrong somewhere, we might be a premium account that still doesn't have a
	// subscription on the Steam side
	if ( !pSOCache->GetIsFreeAccount() && pAccountDetails->BIsFreeTrialAccountOrDemo() )
	{
		extern bool BYieldingAddAppropriateFreeSubscription( CGCBase *, const CSteamID& );
		BYieldingAddAppropriateFreeSubscription( GGCBase(), pSOCache->GetOwner() );
	}

	// load experiments
	static CColumnSet csExperiment = CSET_FULL( CSchExperiment );
	pSOCache->BYieldingLoadSchObjects<CEconExperiment>( sqlAccess.GetResults()->GetResultSet( kQueryResultSet_Experiments ), csExperiment, CEconExperiment() );

	// load claim codes
	static CColumnSet csClaimCode = CSET_FULL( CSchAssignedClaimCode );
	pSOCache->BYieldingLoadProtoBufObjects<CEconClaimCode, CSchAssignedClaimCode>( sqlAccess.GetResults()->GetResultSet( kQueryResultSet_ClaimCodes ), csClaimCode );

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Loads foreign items from each app we accept them from
//-----------------------------------------------------------------------------
void CEconManager::YieldingLoadForeignItems( CEconSharedObjectCache *pSOCache, bool bVerbose )
{
	// Load the cache from SQL
	CSQLAccess sqlAccess;
	CUtlVector< CSchForeignItem > vecForeignItems;
	static CColumnSet csRead = CSET_FULL( CSchForeignItem );
	sqlAccess.AddBindParam( pSOCache->GetOwner().GetAccountID() );
	if( !sqlAccess.BYieldingReadRecordsWithWhereClause( &vecForeignItems, "AccountID = ?", csRead ) )
	{
		EmitError( SPEW_GC, "Unable to load foreign items %s.\n", 
			pSOCache->GetOwner().Render() );
		return;
	}

	FOR_EACH_VEC( GetItemSchema()->GetForeignApps(), nApp )
	{
		AppId_t unAppID = GetItemSchema()->GetForeignApps()[ nApp ];
		YieldingLoadForeignItemsForApp( unAppID, vecForeignItems, pSOCache, bVerbose );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Loads foreign items from each app we accept them from
//-----------------------------------------------------------------------------
void CEconManager::YieldingLoadForeignItemsForApp( AppId_t unAppID, const CUtlVector< CSchForeignItem > & vecForeignItems, CEconSharedObjectCache *pSOCache, bool bVerbose )
{
	if( bVerbose )
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Requesting foreign items for %s from app %d\n", pSOCache->GetOwner().Render(), unAppID );

	GCSDK::CSteamAPIRequest request( k_EHTTPMethodGET, "ISteamEconomy", "GetExportedAssetsForUser", 1 );
	request.SetGETParamUInt32( "contextid", k_EEconContextBackpack );
	request.SetGETParamUInt64( "steamid", pSOCache->GetOwner().ConvertToUint64() );
	request.SetGETParamUInt32( "appid", unAppID );
	request.SetGETParamString( "format", "json" );

	CHTTPResponse apiResponse;
	if ( !GGCGameBase()->BYieldingSendHTTPRequest( &request, &apiResponse ) )
	{
		EmitError( SPEW_GC, "Web call to %s did not get a response.\n", request.GetURL() );
		return;
	}

	if ( k_EHTTPStatusCode200OK != apiResponse.GetStatusCode() )
	{
		EmitError( SPEW_GC, "Web call to %s got failure code %d. User %s for app %d will not have foreign items until next logon.\n", request.GetURL(), apiResponse.GetStatusCode(), pSOCache->GetOwner().Render(), unAppID );
		// try to give more info
		if ( apiResponse.GetBodyBuffer() )
		{
			CWebAPIValuesAD pResponse;
			pResponse.Take( CWebAPIValues::ParseJSON( *apiResponse.GetBodyBuffer() ) );
			if ( pResponse )
			{
				CWebAPIValues *pRoot = pResponse->GetFirstChild();
				if ( pRoot )
				{
					CUtlString strErrorValue;
					pRoot->GetChildStringValue( strErrorValue, "error", "<not found>" );
					EmitError( SPEW_GC, "Web call result code and error for %s: %d, %s.\n", pSOCache->GetOwner().Render(), pRoot->GetChildInt32Value( "result", k_EResultFail ), strErrorValue.Get() );
				}
			}
		}
		return;
	}

	if( !apiResponse.GetBodyBuffer() )
	{
		EmitError( SPEW_GC, "Web call to %s for %s had no body buffer. This app will not have foreign items until next logon.\n", request.GetURL(), pSOCache->GetOwner().Render()  );
		return;
	}

	CWebAPIValuesAD pResponse;
	pResponse.Take( CWebAPIValues::ParseJSON( *apiResponse.GetBodyBuffer() ) );
	if( !pResponse )
	{
		EmitError( SPEW_GC, "Web call to %s for %s had unparsable JSON. This app will not have foreign items until next logon.\n", request.GetURL(), pSOCache->GetOwner().Render() );
		return;
	}

	CWebAPIValues *pRoot = pResponse->GetFirstChild();
	if( !pRoot )
	{
		EmitError( SPEW_GC, "Web call to %s for %s had no root. This app will not have foreign items until next logon.\n", request.GetURL(), pSOCache->GetOwner().Render() );
		return;
	}

	CWebAPIValues *pAssets = pRoot->FindChild( "assets" );
	if( !pAssets )
	{
		EmitError( SPEW_GC, "Web call to %s for %s had no assets member. This app will not have foreign items until next logon.\n", request.GetURL(), pSOCache->GetOwner().Render() );
		return;
	}

	// make a vector of bools to track which items we've dealt with
	CUtlVector< bool > vecUsed( 0, vecForeignItems.Count() );
	vecUsed.SetSize( vecForeignItems.Count() );
	Q_memset( vecUsed.Base(), 0, sizeof(bool) * vecUsed.Count() );

	// we'll probably need to do some DB work
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "importing foreign items" );

	// for each item in the response
	FOR_EACH_WEBAPI_CHILD( pAssets, pAsset )
	{
		//   if we have a local view of it for this app id
		uint16 usForeignDefIndex = (uint16) pAsset->GetChildUInt32Value( "def_index" );
		const CEconItemDefinition *pDefn = GetItemSchema()->GetAppItemImport( unAppID, usForeignDefIndex );
		if( !pDefn )
		{
			if( bVerbose )
				EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tSkipping item of type %d because it has no local definition\n", usForeignDefIndex );
			continue;
		}
		uint64 ulForeignID = pAsset->GetChildUInt64Value( "id", 0 );
		if( !ulForeignID )
		{
			if( bVerbose )
				EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tSkipping item of type %d because it has a zero id from the webapi query\n", usForeignDefIndex );
			continue;
		}

		//     if it is in the list we read from the db
		int nRecord = -1;
		uint64 ulLocalID = 0;
		uint32 unInventory = GetUnacknowledgedPositionFor( UNACK_ITEM_FOREIGN );
		FOR_EACH_VEC( vecForeignItems, nItem )
		{
			if( vecForeignItems[nItem].m_unAppID == unAppID && vecForeignItems[nItem].m_ulForeignID == ulForeignID )
			{
				//       mark it as used
				nRecord = nItem;
				vecUsed[nItem] = true;
				ulLocalID = vecForeignItems[nItem].m_ulID;
				unInventory = vecForeignItems[nItem].m_unInventory;
				break;
			}
		}

		//       add it the ForeignItem table if we didn't find it in the stuff we read from the DB
		if( !ulLocalID )
		{
			CSchForeignItem schForeignItem;
			schForeignItem.m_ulForeignID = ulForeignID;
			schForeignItem.m_ulID = ulLocalID = GetItemFactory().GetNextID();
			schForeignItem.m_unAccountID = pSOCache->GetOwner().GetAccountID();
			schForeignItem.m_unAppID = unAppID;
			schForeignItem.m_unContext = k_EEconContextBackpack;
			schForeignItem.m_unInventory = unInventory;
			schForeignItem.m_unDefIndex = pDefn->GetDefinitionIndex();
			schForeignItem.m_unForeignDefIndex = usForeignDefIndex;

			if( bVerbose )
				EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tAdding foreign item %llu of type %s to the DB\n", ulLocalID, pDefn->GetDefinitionName() );

			sqlAccess.BYieldingInsertRecord( &schForeignItem );
		}

		// do we have this object in the SO Cache already?  if not, create a new one
		if ( pSOCache->FindItem( ulLocalID ) == NULL )
		{
			if( bVerbose )
				EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tAdding foreign item %llu of type %s to the SO Cache\n", ulLocalID, pDefn->GetDefinitionName() );

			//     create the CEconItem and add it to the cache
			CEconItem *pItem = GetItemFactory().CreateSpecificItem( pSOCache, pDefn->GetDefinitionIndex() );
			pItem->BImportFromAPI( pAsset );
			pItem->SetItemID( ulLocalID );
			pItem->SetInventoryToken( unInventory );
			pItem->SetAccountID( pSOCache->GetOwner().GetAccountID() );
			pItem->SetOrigin( kEconItemOrigin_Foreign );
			pSOCache->AddObject( pItem );
		}
		else
		{
			if( bVerbose )
				EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tNot adding foreign item %llu of type %s to the SO Cache because it was already there\n", ulLocalID, pDefn->GetDefinitionName() );
		}
	}

	// remove items that we didn't find
	FOR_EACH_VEC( vecForeignItems, nItem )
	{
		// items we've used are fine
		if( vecUsed[nItem] )
			continue;

		// items from other apps are fine
		if( vecForeignItems[nItem].m_unAppID != unAppID )
			continue;

		if( bVerbose )
			EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "\tRemoving foreign item %llu from the DB and cache because it wasn't found\n", vecForeignItems[nItem].m_ulID );

		// other items should be deleted
		static CColumnSet csDelete =  CSET_1_COL( CSchForeignItem, k_iField_ulID );
		sqlAccess.BYieldingDeleteRecord( vecForeignItems[nItem], csDelete );

		// remove in-memory copy from SO Cache
		CEconItem soIndex;
		soIndex.SetItemID( vecForeignItems[nItem].m_ulID );
		pSOCache->BDestroyObject( soIndex, false );
	}

	// commit the transaction to write all the inserts and deletes to the DB
	if( !sqlAccess.BCommitTransaction( true ) )
	{
		EmitError( SPEW_GC, "Unable to write foreign item updates to the DB.\n" );
		return;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Loads foreign items from each app we accept them from
//-----------------------------------------------------------------------------
void CEconManager::CleanupUserSession( CEconUserSession *pUserSession )
{
	// delete any active trading sessions
	CTradingSession *pTradingSession = GetTradingSessionByUser( pUserSession->GetSteamID() );
	if ( pTradingSession )
	{
		DeleteTradingSession( pTradingSession );
	}
	// delete any outstanding trade requests initiate by this user and for this user
	DeleteAllTradeRequestsForUser( pUserSession->GetSteamID() );
	DeleteTradeRequest( pUserSession->GetCurrentTradeRequestID() );
}

// -------------------------------------------------------------------------
// Purpose: Grants all items the user may not have gotten while the GC was offline
// Input:	steamID - The user to check for
// -------------------------------------------------------------------------
void CEconManager::YieldingGrantMissingItems( const CSteamID &steamID )
{
	AssertRunningJob();

	CEconUserSession *pSession = GGCGameBase()->YieldingGetLockedEconUserSession( steamID );
	if ( !pSession )
	{
		EmitInfo( SPEW_GC, 3, 3, "Unable to grant missing items to %s because they logged out. We'll catch them next time.\n", steamID.Render() );
		return;
	}

	if ( pSession->GetEconSOCache()->BAllowedToGainItems_Achievements() )
	{
		YieldingGrantMissingAchievementItems( pSession );
	}
	if ( pSession->GetEconSOCache()->BAllowedToGainItems_PackageSubscriptions() )
	{
		m_packageItems.YieldingGrantItems( pSession );
		YieldingConvertPackageItemGrants( pSession );
	}
	if ( pSession->GetEconSOCache()->BAllowedToGainItems_SteamWorkshopContributions() )
	{
		YieldingGrantSteamWorkshopContributionItems( pSession );
	}


	// load foreign items
	YieldingLoadForeignItems( pSession->GetEconSOCache() );
}


// -------------------------------------------------------------------------
// Purpose: Checks to see if this user earned any items he did not get
// Input:	pSession - the session of the user to award items to
// -------------------------------------------------------------------------
void CEconManager::YieldingGrantMissingAchievementItems( CEconUserSession *pSession )
{
	AssertRunningJob();

	// read all our achievement stats
	CUtlVector< CGCGameBase::AchievementEarned_t > vecAchievements;
	GGCGameBase()->YieldingGetAllAchievements( pSession->GetSteamID(), vecAchievements );

	YieldingAwardAchievementItems( pSession, vecAchievements.Base(), vecAchievements.Count() );
}

// -------------------------------------------------------------------------
// Purpose: Checks to see if this user is supposed to get a self-made version of a Steam Workshop item
// Input:	pSession - the session of the user to award items to
// -------------------------------------------------------------------------
void CEconManager::YieldingGrantSteamWorkshopContributionItems( CEconUserSession *pSession )
{
	static CSchemaAttributeDefHandle pAttrib_AttachedParticleEffect( "attach particle effect" );
	if ( pAttrib_AttachedParticleEffect == NULL )
	{
		EmitError( SPEW_GC, "Cannot find \"attach particle effect\" attribute description!\n" );
		return;
	}

	const CSteamID &steamID = pSession->GetSteamID();

	CUtlVector< item_definition_index_t > vecItemDefs;
	GetSteamWorkshopContributions( steamID.GetAccountID(), vecItemDefs );

	GCSDK::CSQLAccess sqlAccess;
	CSharedObjectTransaction transaction( sqlAccess, "YieldingGrantSteamWorkshopContributionItems" );
	FOR_EACH_VEC( vecItemDefs, idx )
	{
		item_definition_index_t nItemDef = vecItemDefs[idx];

		if ( pSession->BHasItemAudit( k_EItemActionSteamWorkshopContributor, nItemDef ) )
			continue;

		const CEconItemDefinition *pItemDef = GetItemSchema()->GetItemDefinition( nItemDef );
		if ( !pItemDef )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "YieldingGrantSteamWorkshopContributionItems - Cannot find item %u!\n", nItemDef );
			continue;
		}

		CEconItem * pItem = GetItemFactory().CreateSpecificItem( pSession->GetSOCache(), nItemDef );
		if ( pItem == NULL )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "YieldingGrantSteamWorkshopContributionItems - Could not create an item (def index: %u) for %s!\n", nItemDef, steamID.Render() );
			continue;
		}

		// from steam workshop
		pItem->SetOrigin( kEconItemOrigin_SteamWorkshopContribution );

		// earned
		pItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_EARNED ) );

		// self-made
		pItem->SetQuality( AE_SELFMADE );

		// All self-made items are level 50
		pItem->SetItemLevel( 50 );

		// add the community sparkle
		pItem->AddOrSetCustomAttribute( pAttrib_AttachedParticleEffect->GetDefinitionIndex(), 4 );		// Community sparkle particle effect index

		// audit record
		YieldingAddAuditRecord( &sqlAccess, pItem, steamID.GetAccountID(), k_EItemActionSteamWorkshopContributor, nItemDef );

		// add to transaction
		transaction.BAddNewObject( pSession->GetSOCache(), pItem );
	}

	transaction.BYieldingCommit( true );
}

// -------------------------------------------------------------------------
// Purpose: Awards all appropriate items for the achievements in the provided list
// Input:	pSession - the session of the user to award items to
// -------------------------------------------------------------------------
void CEconManager::YieldingAwardAchievementItems( CEconUserSession *pSession, CGCGameBase::AchievementEarned_t *rAchievementEarned, uint32 cAchievementEarned )
{
	// if we didn't successfully load audit records for the user we'll have to award these items
	// next time they log in, because we have no clue what they've already earned
	if( !pSession->BReadAuditRecords() )
		return;

	CGCSharedObjectCache *pSoCache = pSession->GetSOCache();
	CSteamID steamID = pSession->GetSteamID();

	// Keep a list of the items the user should have. The data field
	// is what we'll use to identify the audit record for when the item
	// was created.
	CUtlVector<AchievementAward_t> vecNewAwards;

	for( uint32 unAchievement = 0; unAchievement < cAchievementEarned; unAchievement++ )
	{
		const CGCGameBase::AchievementEarned_t & ach = rAchievementEarned[ unAchievement ];

		const AchievementAward_t *pAward = GetItemSchema()->GetAchievementReward( ach.m_sNativeName, ach.m_unSourceAppId );

		// not every achievement has an award
		if( !pAward )
			continue;

		// skip achievements we've already earned
		EItemAction eExpectedAction = ach.m_unSourceAppId == GGCBase()->GetAppID() ? k_EItemActionAwardAchievement : k_EItemActionCrossGameAchievement;
		if ( pSession->BHasItemAudit( eExpectedAction, pAward->m_unAuditData ) )
			continue;


		vecNewAwards.AddToTail( *pAward );
	}

	// maybe we lucked out and there are no items to create
	if( vecNewAwards.Count() == 0 )
		return;

	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "GrantMissingAchievementItems" );
	CUtlVector<CEconItem *> vecItems( 0, vecNewAwards.Count() );

	FOR_EACH_VEC( vecNewAwards, i )
	{
		const AchievementAward_t & award = vecNewAwards[i];

		// Check to see if the item has already been created
		EItemAction eExpectedAction = award.m_unSourceAppId == GGCBase()->GetAppID() ? k_EItemActionAwardAchievement : k_EItemActionCrossGameAchievement;

		// If not, unpack the achievement id to look up what item we should get
		FOR_EACH_VEC( award.m_vecDefIndex, nItem )
		{
			CEconItem * pItem = GetItemFactory().CreateSpecificItem( pSoCache, award.m_vecDefIndex[nItem] );
			pItem->SetOrigin( kEconItemOrigin_Achievement );
			if ( !pItem )
			{
				sqlAccess.RollbackTransaction();
				vecItems.PurgeAndDeleteElements();
				RETURN_WITH_ERROR( NULL, CFmtStr( "Could not create item for achievement %s", award.m_sNativeName.Get() ), k_EResultIgnored );
			}

			pItem->SetAccountID( steamID.GetAccountID() );
			pItem->BYieldingAddInsertToTransaction( sqlAccess );
			YieldingAddAuditRecord( &sqlAccess, pItem, steamID.GetAccountID(), eExpectedAction, award.m_unAuditData );
			vecItems.AddToTail( pItem );
		}
	}

	if ( 0 == vecItems.Count() )
	{
		sqlAccess.RollbackTransaction();
		RETURN_WITH_ERROR( NULL, "This client is not missing any achievement items.", k_EResultIgnored );
	}

	if ( !sqlAccess.BCommitTransaction() )
	{
		vecItems.PurgeAndDeleteElements();
		RETURN_WITH_ERROR( NULL, "Unable to commit new items to SQL", k_EResultFail );
	}

	FOR_EACH_VEC( vecItems, i )
	{
		ADDOBJECT( pSoCache, vecItems[i] );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Converts package items to match their old incarnations if appropriate.
//			We have 
//-----------------------------------------------------------------------------
void CEconManager::YieldingConvertPackageItemGrants( CEconUserSession *pSession )
{
	// we only need to do this once
	if( pSession->GetEconGameAccount()->Obj().m_unFlags & kGameAccountFlags_ConvertPackageItemGrants )
		return;

	pSession = GGCGameBase()->YieldingGetLockedEconUserSession( pSession->GetSteamID() );
	if( !pSession )
	{
		// lost the session before we could convert. We'll get them next time
		return;
	}

	// see if we've created Bill's hat or Worms hat twice
	CUtlVector< uint64 > vecBillsHat, vecWormsHat;
	FOR_EACH_VEC( pSession->GetItemAudits(), nAudit )
	{
		const CEconUserSession::SessionItemAudit_t & audit = pSession->GetItemAudits()[nAudit];
		if( audit.m_eAction != k_EItemActionPackageItem )
			continue;

		if( audit.m_unData == 0x60001 ) // Bill's Hat
		{
			vecBillsHat.AddToTail( audit.m_ulItemID );
		}
		else if( audit.m_unData == 0x50001 ) // worms
		{
			vecWormsHat.AddToTail( audit.m_ulItemID );
		}
	}

	CSQLAccess sqlAccess;

	sqlAccess.BBeginTransaction( "YieldingConvertPackageItemGrants" );

	pSession->GetEconGameAccount()->Obj().m_unFlags |= kGameAccountFlags_ConvertPackageItemGrants;
	pSession->GetSOCache()->DirtyObjectField( pSession->GetEconGameAccount(), CSchGameAccount::k_iField_unFlags );
	pSession->GetSOCache()->BYieldingAddWriteToTransaction( pSession->GetEconGameAccount(), sqlAccess );

	BYieldingConvertPackageItem( sqlAccess, pSession, vecBillsHat, 0x60001 );
	BYieldingConvertPackageItem( sqlAccess, pSession, vecWormsHat, 0x50001 );

	if( !sqlAccess.BCommitTransaction() )
	{
		GGCBase()->PostAlert( k_EAlertTypeInfo, false, CFmtStr( "Unable to write package item conversion for %s", pSession->GetSteamID().Render() ) );	
	}
}


//-----------------------------------------------------------------------------
// Purpose: Copies the older item's quality, level, and flags onto the newer item
//-----------------------------------------------------------------------------
bool CEconManager::BYieldingConvertPackageItem( CSQLAccess & sqlAccess, CEconUserSession *pSession, const CUtlVector< uint64 > & vecItemIDs, uint32 unData )
{
	// if we don't have exactly two item IDs there's nothing to do here
	if( 2 != vecItemIDs.Count() )
		return false;

	// figure out which is which
	uint64 ulOldItem = min( vecItemIDs[0], vecItemIDs[1] );
	uint64 ulNewItem = max( vecItemIDs[0], vecItemIDs[1] );


	// find the new item in the cache
	CEconItem itemSearch;
	itemSearch.SetItemID( ulNewItem );
	CEconItem *pNewItem = (CEconItem *)pSession->GetSOCache()->FindSharedObject( itemSearch );

	// if they don't own the new item anymore, nothing to convert
	if( !pNewItem )
		return false;

	// read the old item
	CSQLAccess sqlAccess2;
	CSchItem schOldItem;
	schOldItem.m_ulID = ulOldItem;
	if( !sqlAccess2.BYieldingReadRecordWithWhereColumns( &schOldItem, CSET_3_COL( CSchItem, k_iField_unLevel, k_iField_nQuality, k_iField_unFlags ), CSET_1_COL( CSchItem, k_iField_ulID ) ) )
	{
		EmitError( SPEW_GC, "Unable to read item %llu to convert its replacement\n", ulOldItem );
		return false;
	}

	// update the fields. CEconItem can't handle dirty fields for flags, quality, or level so
	// we have to do this the hard way
	CColumnSet csDirty = CSET_EMPTY( CSchItem );
	if( schOldItem.m_unFlags != pNewItem->GetFlags() )
	{
		pNewItem->SetFlags( schOldItem.m_unFlags );
		csDirty.BAddColumn( CSchItem::k_iField_unFlags );
	}
	if( schOldItem.m_nQuality != pNewItem->GetQuality() )
	{
		pNewItem->SetQuality( schOldItem.m_nQuality );
		csDirty.BAddColumn( CSchItem::k_iField_nQuality );
	}
	if( schOldItem.m_unLevel != pNewItem->GetItemLevel() )
	{
		pNewItem->SetItemLevel( schOldItem.m_unLevel );
		csDirty.BAddColumn( CSchItem::k_iField_unLevel );
	}

	// if anything updated, add it to the transaction
	if( !csDirty.IsEmpty() )
	{
		schOldItem.m_ulID = ulNewItem; // use the old item that already has all these values to write to the DB
		sqlAccess.BYieldingUpdateRecord( schOldItem, CSET_1_COL( CSchItem, k_iField_ulID ), csDirty );
		YieldingAddAuditRecord( &sqlAccess, pNewItem, pSession->GetSteamID().GetAccountID(), k_EItemActionConvertItem, unData );
		return true;
	}
	else 
	{
		return false;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CTradingSession *CEconManager::GetTradingSessionByUser( const CSteamID &steamID )
{
	int idx = m_mapTradingSessionsByUserAccountID.Find( steamID.GetAccountID() );
	if ( m_mapTradingSessionsByUserAccountID.IsValidIndex( idx ) )
	{
		return m_mapTradingSessionsByUserAccountID[idx];
	}
	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CTradingSession *CEconManager::CreateTradingSession( const CSteamID &steamIDPartyA, const CSteamID &steamIDPartyB )
{
	CTradingSession *pTradingSession = new CTradingSession( steamIDPartyA, steamIDPartyB );
	m_vecTradingSessions.AddToTail( pTradingSession );

	// Verify that we don't already have entries for either of these users in our list of trading sessions.
	// If we multiply-add the same account then we will run into problems later trying to delete a specific
	// session.
	{
		tTradingSessionsByUserAccountID::IndexType_t iExistingPartyAIndex = m_mapTradingSessionsByUserAccountID.Find( steamIDPartyA.GetAccountID() ),
													 iExistingPartyBIndex = m_mapTradingSessionsByUserAccountID.Find( steamIDPartyB.GetAccountID() );

		if ( m_mapTradingSessionsByUserAccountID.IsValidIndex( iExistingPartyAIndex ) )
		{
			EmitWarning( SPEW_GC, SPEW_ALWAYS, "Adding duplicate trading session to map for A account %s (partner: %s).\n", 
				steamIDPartyA.Render(), steamIDPartyB.Render() );
		}

		if ( m_mapTradingSessionsByUserAccountID.IsValidIndex( iExistingPartyBIndex ) )
		{
			EmitWarning( SPEW_GC, SPEW_ALWAYS, "Adding duplicate trading session to map for B account %s (partner: %s).\n", 
				steamIDPartyB.Render(), steamIDPartyA.Render() );
		}
	}

	m_mapTradingSessionsByUserAccountID.Insert( steamIDPartyA.GetAccountID(), pTradingSession );
	m_mapTradingSessionsByUserAccountID.Insert( steamIDPartyB.GetAccountID(), pTradingSession );
	return pTradingSession;
}


//-----------------------------------------------------------------------------
// Purpose: Cleans up trading sessions
//-----------------------------------------------------------------------------
class CGCTrading_CleanupTradingSessionJob : public CGCGameBaseJob
{
public:
	CGCTrading_CleanupTradingSessionJob( CGCGameBase *pGCGameBase, const CSteamID &steamIDPartyA, const CSteamID &steamIDPartyB ) 
		: CGCGameBaseJob( pGCGameBase )
		, m_steamIDPartyA( steamIDPartyA )
		, m_steamIDPartyB( steamIDPartyB )
	{
	}

	virtual bool BYieldingRunGCJob()
	{
		CTradingSession *pTradingSessionA = GEconManager()->GetTradingSessionByUser( m_steamIDPartyA );
		CTradingSession *pTradingSessionB = GEconManager()->GetTradingSessionByUser( m_steamIDPartyB );

		// they've started a trade with each other again, abort
		if ( pTradingSessionA != NULL && pTradingSessionA == pTradingSessionB )
		{
			return true;
		}

		// if either user is not logged in, we don't have to do anything
		CEconUserSession *pUserSessionPartyA = m_pGCGameBase->FindEconUserSession( m_steamIDPartyA );
		CEconUserSession *pUserSessionPartyB = m_pGCGameBase->FindEconUserSession( m_steamIDPartyB );
		if ( pUserSessionPartyA == NULL || pUserSessionPartyB == NULL )
		{
			return true;
		}

		// have party B subscribe to changes in party A's CGCSharedObjectCache
		CGCSharedObjectCache *pSOCachePartyA = m_pGCGameBase->YieldingGetLockedSOCache( m_steamIDPartyA );
		if ( pSOCachePartyA )
		{
			pSOCachePartyA->SetTradingPartner( CSteamID() );
		}
		m_pGCGameBase->UnlockSteamID( m_steamIDPartyA );

		// have party A subscribe to changes in party B's CGCSharedObjectCache
		CGCSharedObjectCache *pSOCachePartyB = m_pGCGameBase->YieldingGetLockedSOCache( m_steamIDPartyB );
		if ( pSOCachePartyB )
		{
			pSOCachePartyB->SetTradingPartner( CSteamID() );
		}
		m_pGCGameBase->UnlockSteamID( m_steamIDPartyB );

		return true;
	}

private:
	CSteamID m_steamIDPartyA;
	CSteamID m_steamIDPartyB;
};


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEconManager::DeleteTradingSession( CTradingSession* pTradingSession )
{
	if ( pTradingSession )
	{
		CSteamID steamIDPartyA = pTradingSession->GetSteamIDPartyA();
		CSteamID steamIDPartyB = pTradingSession->GetSteamIDPartyB();
		m_mapTradingSessionsByUserAccountID.Remove( steamIDPartyA.GetAccountID() );
		m_mapTradingSessionsByUserAccountID.Remove( steamIDPartyB.GetAccountID() );
		m_vecTradingSessions.FindAndFastRemove( pTradingSession );
		delete pTradingSession;

		CGCTrading_CleanupTradingSessionJob *pJob = new CGCTrading_CleanupTradingSessionJob( GGCGameBase(), steamIDPartyA, steamIDPartyB );
		pJob->StartJob( NULL );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Cancels a trading session (unless it's in the middle of
//			transferring items.)
// Returns: True if the session was cancelled. False if it was moving items
//			and couldn't be cancelled.
//-----------------------------------------------------------------------------
bool CEconManager::BCancelTradingSession( CTradingSession *pTradingSession )
{
	// trade in progress, ignore
	if ( pTradingSession->GetCanModify() == false )
	{
		return false;
	}

	// notify both parties that the session was closed
	CSteamID steamIDPartyA = pTradingSession->GetSteamIDPartyA();
	CSteamID steamIDPartyB = pTradingSession->GetSteamIDPartyB();
	SendSessionClosedMessage( steamIDPartyA, k_EGCMsgSessionClosed_Canceled );
	SendSessionClosedMessage( steamIDPartyB, k_EGCMsgSessionClosed_Canceled );

	// delete the trading session
	DeleteTradingSession( pTradingSession );
	return false;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CEconManager::HasTradeRequest( uint32 unTradeRequestID )
{
	return GetTradeRequest( unTradeRequestID ) != NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
TradeRequest_t *CEconManager::GetTradeRequest( uint32 unTradeRequestID )
{
	int idx = m_mapTradeRequestsByID.Find( unTradeRequestID );
	if ( idx != m_mapTradeRequestsByID.InvalidIndex() )
	{
		// only return it if it hasn't expired
		RTime32 nowTime = CRTime::RTime32TimeCur();
		TradeRequest_t &tradeRequest = m_mapTradeRequestsByID[idx];
		RTime32 expireTime = tradeRequest.rtExpireTimestamp;
		if ( expireTime > nowTime )
			return &tradeRequest;
	}
	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
uint32 CEconManager::CreateTradeRequest( const CSteamID &steamIDPartyA, const CSteamID &steamIDPartyB )
{
	// create the trade request and index by trade request id
	uint32 unTradeRequestID = m_unTradeRequestCounter++;
	TradeRequest_t tradeRequest = { steamIDPartyA, steamIDPartyB, CRTime::RTime32TimeCur() + cv_trade_request_lifetime.GetInt() };
	m_mapTradeRequestsByID.Insert( unTradeRequestID, tradeRequest );
	// add to list of trade request for party B
	int idx = m_mapTradeRequestsForUser.Find( steamIDPartyB.GetAccountID() );
	if ( m_mapTradeRequestsForUser.IsValidIndex( idx ) == false )
	{
		idx = m_mapTradeRequestsForUser.Insert( steamIDPartyB.GetAccountID(), GCTradeRequestsContainer() );
	}
	m_mapTradeRequestsForUser[idx].m_vecTradeRequests.AddToTail( unTradeRequestID );
	// finally return the trade request id
	return unTradeRequestID;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEconManager::DeleteTradeRequest( uint32 unTradeRequestID )
{
	int idx = m_mapTradeRequestsByID.Find( unTradeRequestID );
	if ( m_mapTradeRequestsByID.IsValidIndex( idx ) )
	{
		TradeRequest_t &tradeRequest = m_mapTradeRequestsByID[idx];
		RemoveTradeRequestForUser( tradeRequest.steamIDPartyB, unTradeRequestID );
		m_mapTradeRequestsByID.RemoveAt( idx );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CEconManager::tTradeRequestVector *CEconManager::GetTradeRequestsForUser( const CSteamID &steamID )
{
	int idx = m_mapTradeRequestsForUser.Find( steamID.GetAccountID() );
	if ( m_mapTradeRequestsForUser.IsValidIndex( idx ) )
	{
		return &m_mapTradeRequestsForUser[idx].m_vecTradeRequests;
	}
	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEconManager::RemoveTradeRequestForUser( const CSteamID &steamID, uint32 unTradeRequestID )
{
	tTradeRequestVector *pTradeRequestVector = GetTradeRequestsForUser( steamID );
	if ( pTradeRequestVector )
	{
		pTradeRequestVector->FindAndFastRemove( unTradeRequestID );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEconManager::DeleteAllTradeRequestsForUser( const CSteamID &steamID )
{
	int idx = m_mapTradeRequestsForUser.Find( steamID.GetAccountID() );
	if ( m_mapTradeRequestsForUser.IsValidIndex( idx ) )
	{
		tTradeRequestVector &tradeRequests = m_mapTradeRequestsForUser[idx].m_vecTradeRequests;
		FOR_EACH_VEC( tradeRequests, i )
		{
			m_mapTradeRequestsByID.Remove( tradeRequests[i] );
		}
		m_mapTradeRequestsForUser.RemoveAt( idx );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEconManager::ExpireTradingSessions()
{
	VPROF_BUDGET( "ExpireTradingSessions", VPROF_BUDGETGROUP_STEAM );

	// delete stale trading sessions and trade requests
	if ( cv_expire_trade_session_period.GetInt() > 0 )
	{
		if ( 0 == m_rtLastCheckTradingSessions )
		{
			m_rtLastCheckTradingSessions = CRTime::RTime32TimeCur();
		}

		if ( CRTime::RTime32TimeCur() > m_rtLastCheckTradingSessions + cv_expire_trade_session_period.GetInt() )
		{
			m_rtLastCheckTradingSessions = CRTime::RTime32TimeCur();
			for ( int i = 0; i < m_vecTradingSessions.Count(); )
			{
				CTradingSession *pTradingSession = m_vecTradingSessions[i];

				// ignore trading sessions that are in the process of transfering items
				if ( pTradingSession->GetCanModify() == true )
				{
					RTime32 rtLastTouched = pTradingSession->GetLastTouchedTime();

					// delete any trading sessions that are REALLY old and no one has done anything with them
					if ( ( rtLastTouched + cv_expire_trade_session_lifetime.GetInt() ) < m_rtLastCheckTradingSessions )
					{
						EmitWarning( SPEW_GC, SPEW_ALWAYS, "Expiring trading session between %s and %s because it is really old (last touched: %d).\n", 
							pTradingSession->GetSteamIDPartyA().Render(), pTradingSession->GetSteamIDPartyA().Render(), rtLastTouched );
						DeleteTradingSession( pTradingSession );
						continue;
					}

					// delete any trading sessions that haven't started and are old
					if ( pTradingSession->GetHasStarted() == false && 
						( ( rtLastTouched + cv_expire_not_started_trade_session_lifetime.GetInt() ) < m_rtLastCheckTradingSessions ) )
					{
						EmitWarning( SPEW_GC, SPEW_ALWAYS, "Expiring trading session between %s and %s because it hasn't started and is old (last touched: %d).\n", 
							pTradingSession->GetSteamIDPartyA().Render(), pTradingSession->GetSteamIDPartyA().Render(), rtLastTouched );
						DeleteTradingSession( pTradingSession );
						continue;
					}
				}

				// increment
				++i;
			}

			// remove old trade requests
			RTime32 nowTime = CRTime::RTime32TimeCur();
			int i = m_mapTradeRequestsByID.FirstInorder();
			while ( m_mapTradeRequestsByID.IsValidIndex( i ) )
			{
				int idx = i;
				i = m_mapTradeRequestsByID.NextInorder( i );
				TradeRequest_t &tradeRequest = m_mapTradeRequestsByID[idx];
				RTime32 expireTime = tradeRequest.rtExpireTimestamp;
				if ( expireTime < nowTime )
				{
					EmitInfo( SPEW_GC, 4, LOG_ALWAYS, "Expiring trading request between %s and %s because it is old (expires: %d).\n", 
						tradeRequest.steamIDPartyA.Render(), tradeRequest.steamIDPartyB.Render(), expireTime );
					uint32 unTradeRequestID = m_mapTradeRequestsByID.Key( idx );
					RemoveTradeRequestForUser( tradeRequest.steamIDPartyB, unTradeRequestID );
					m_mapTradeRequestsByID.RemoveAt( idx );
				}
			}
		}
	}
}


// -------------------------------------------------------------------------------
// Purpose: Turns all control characters in the provided string into spaces.
// Returns: True if any characters in the string were changed
// -------------------------------------------------------------------------------
bool CEconManager::BCleanupUserProvidedString( wchar_t *wchUserProvidedString )
{
	wchar_t *c = wchUserProvidedString;
	bool bChangedString = false;
	while( *c )
	{
		// turn all control characters into spaces
		if( *c < L' ' )
		{
			bChangedString = true;
			*c = L' ';
		}
		c++;
	}

	return bChangedString;
}

bool CEconManager::BCleanupUserProvidedString( char *pchUserProvidedString, uint32 cubBuffer )
{
	wchar_t *pwTemp = (wchar_t *)stackalloc( sizeof( wchar_t ) * cubBuffer );
	Q_UTF8ToUnicode( pchUserProvidedString, pwTemp, cubBuffer );
	bool bChangedString = BCleanupUserProvidedString( pwTemp );
	if( bChangedString )
	{
		Q_UnicodeToUTF8( pwTemp, pchUserProvidedString, cubBuffer );
	}

	return bChangedString;
}

void CEconManager::AddSteamWorkshopContributor( uint32 unAccountID, item_definition_index_t nItemDefIdx )
{
	uint32 idx = m_hashTableItemsByContributors.Find( unAccountID );
	if ( m_hashTableItemsByContributors.InvalidHandle() == idx )
	{
		idx = m_hashTableItemsByContributors.Insert( unAccountID );
	}
	m_hashTableItemsByContributors[idx].AddToTail( nItemDefIdx );
}

void CEconManager::GetSteamWorkshopContributions( uint32 unAccountID, CUtlVector<item_definition_index_t> &vecItemDefIDs )
{
	uint32 idx = m_hashTableItemsByContributors.Find( unAccountID );
	if ( m_hashTableItemsByContributors.InvalidHandle() != idx )
	{
		const CUtlVector<item_definition_index_t> &itemDefs = m_hashTableItemsByContributors[idx];
		vecItemDefIDs.CopyArray( itemDefs.Base(), itemDefs.Count() );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Dumps info specific to the econ GC
//-----------------------------------------------------------------------------
void CEconManager::Dump() const
{
	int nEconItem = CGCSharedObjectTypeCache::GetCachedObjectCount( CEconItem::k_nTypeID );
	int nRecipe = CGCSharedObjectTypeCache::GetCachedObjectCount( CEconCraftingRecipe::k_nTypeID );
	int nGameAccount = CGCSharedObjectTypeCache::GetCachedObjectCount( CEconGameAccount::k_nTypeID );
	int nGameAccountClient = CGCSharedObjectTypeCache::GetCachedObjectCount( CEconGameAccountClient::k_nTypeID );

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "\n" );
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Shared Object stats\n" );
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CEconItem       %12d (>%s, ~%.2f/user cache)\n", nEconItem, V_pretifymem( nEconItem * sizeof( CEconItem ), 2, true ), SafeCalcPct( nEconItem, GGCGameBase()->GetSOCacheCount() - GGCGameBase()->GetGSSessionCount() ) / 100.0f );
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CEconCraftingRecipe           %12d (>%s, ~%.2f/user cache)\n", nRecipe, V_pretifymem( nRecipe * sizeof( CEconCraftingRecipe ), 2, true ), SafeCalcPct( nRecipe,GGCGameBase()->GetSOCacheCount() - GGCGameBase()->GetGSSessionCount() ) / 100.0f );
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CEconGameAccount        %12d (>%s)\n", nGameAccount, V_pretifymem( nGameAccount * sizeof( CEconGameAccount ), 2, true ) );
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "CEconGameAccountClient  %12d (>%s)\n", nGameAccountClient, V_pretifymem( nGameAccountClient * sizeof( CEconGameAccountClient ), 2, true ) );
}


GC_CON_COMMAND( load_foreign_items, "<username> Loads foreign items for a user" )
{
	if ( args.ArgC() != 2 ) 
	{
		EmitError( SPEW_CONSOLE, "Usage: <username> Loads foreign items for the user\n" );
		return;
	}

	CSteamID steamID = GGCGameBase()->YieldingGuessSteamIDFromInput( args[ 1 ] );
	if( !steamID.IsValid() )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Unable to find user %s\n", args[ 1 ] );
		return;
	}

	CEconSharedObjectCache *pSOCache = GGCEcon()->YieldingGetLockedEconSOCache( steamID );
	if( !pSOCache )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Unable to load items for user %s\n", args[ 1 ] );
		return;
	}


	GEconManager()->YieldingLoadForeignItems( pSOCache, true );
}
