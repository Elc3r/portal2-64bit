//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Web API handlers for the TF item data
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "econ_gc.h"
#include "rtime.h"

#include "gcsdk/string_misc.h"
#include "gcsdk/accountdetails.h"
#include "gcsdk/enumutils.h"
#include "econ_crafting_recipe.h"
#include "gcsdk/sharedobjecttransaction.h"
#include "tier1/netadr.h"
#include "econ_assetapi_context.h"
#include "localization_provider.h"
#include "econ_jobs_store.h"
#include "vgui/ilocalize.h"
#include "econ_item_description.h"

#ifdef TF_GC_DLL
#include "tf_shareddefs.h"
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

extern const char *g_AttributeDescriptionFormats[];
extern const char *g_EffectTypes[NUM_EFFECT_TYPES];

const char *k_AssetColorRed = "FF5555";
const char *k_AssetColorGreen = "55FF55";
const char *k_AssetColorWhite = "FFFFFF";


//-----------------------------------------------------------------------------
// Enum Utilities
//-----------------------------------------------------------------------------

ENUMSTRINGS_START( EEconContext )
	{ 	k_EEconContextOverview, "Overview" },
	{ 	k_EEconContextBackpack, "Backpack" },
	{ 	k_EEconContextRecipes, "Recipes" },
	{ 	k_EEconContextMapContribution, "Map Contributions" },
	{ 	k_EEconContextDropCapRollover, "Drop Cap Rollover" },
	{ 	k_EEconContextPurchases, "Purchases" },
	{ 	k_EEconContextDuels, "Duels" },
	{ 	k_EEconContextTrades, "Trades" },
	{ 	k_EEConContextOwnedGameServers, "Owned Game Servers" },
	
	{ 	k_EEconContextReplayContest, "Replay Contest" },
ENUMSTRINGS_END( EEconContext )


ENUMSTRINGS_START( EEconContextCategories )
{	k_EEconContextCategory_Backpack, "Backpack" },
{	k_EEconContextCategory_History,	 "History"	},
ENUMSTRINGS_END( EEconContextCategories )


ENUMSTRINGS_START( ETradeRollbackResult )
{ k_ETradeRollback_Success, "Success" },
{ k_ETradeRollback_PermanentFailure, "PermanentFailure" },
{ k_ETradeRollback_TemporaryFailure, "TemporaryFailure" },
ENUMSTRINGS_END( ETradeRollbackResult );


//-----------------------------------------------------------------------------
// Utility Macros & Functions
//-----------------------------------------------------------------------------

void AddCommand( CWebAPIValues *pCommands, const char *pchCommand, KeyValues *pkvArguments )
{
	CWebAPIValues *pCommand = pCommands->AddChildObjectToArray();
	pCommand->CreateChildObject( "name" )->SetStringValue( pchCommand );

	CUtlBuffer buf;
	pkvArguments->WriteAsBinary( buf );
	buf.PutChar( 0 );

	pCommand->CreateChildObject( "arguments" )->SetBinaryValue( (uint8 *)buf.Base(), buf.TellMaxPut() );
}


//-----------------------------------------------------------------------------
// Purpose: Adds a new line to the description of the asset
//-----------------------------------------------------------------------------
void AddAssetDescription( CWebAPIValues *pList, const char *pchName, const char *pchValue, const char *pchColor )
{
	CWebAPIValues *pDescLine = pList->AddChildObjectToArray();
	pDescLine->CreateChildObject( "name" )->SetStringValue( pchName );
	pDescLine->CreateChildObject( "value" )->SetStringValue( pchValue );
	if( pchColor )
		pDescLine->CreateChildObject( "color" )->SetStringValue( pchColor );
}


void GetRecipeName( CFmtStr & sDesc, const CEconCraftingRecipeDefinition *pRecipe )
{
	char rchRecipeName[1024];
	Q_StrSubst( GGCGameBase()->LocalizeToken( pRecipe->GetName(), k_Lang_English ),
		"%s1", GGCGameBase()->LocalizeToken( pRecipe->GetName_A(), k_Lang_English ),
		rchRecipeName, Q_ARRAYSIZE( rchRecipeName ) );
	sDesc = rchRecipeName;
}


void YieldingGetActionDataDesc( CFmtStr & sDesc, CSteamID & steamIDData, uint32 unData, EItemAction eAction )
{
	// some actions provide some extra data
	switch( eAction )
	{
	case k_EItemActionCDKeyGrant:
	case k_EItemActionCDKeyRevoke:
	case k_EItemActionPackageItem_Revoked:
	case k_EItemActionPackageItem:
		{
			const char *pchPackageName = GEconManager()->GetPackageItemManager().GetPackageName( unData >> 16 );
			sDesc = pchPackageName ? pchPackageName : "unknown";
		}
		break;

	case k_EItemActionAwardAchievement:
	case k_EItemActionCrossGameAchievement:
		{
			const AchievementAward_t *pAward = GEconManager()->GetItemSchema()->GetAchievementRewardByData( unData );
			if( !pAward )
			{
				sDesc.sprintf( "Unknown Achievement (%d)", unData );
			}
			else
			{
				if( pAward->m_unSourceAppId == GGCGameBase()->GetAppID() )
				{
					sDesc = pAward->m_sNativeName.Get();
				}
				else
				{
					sDesc.sprintf( "%s (App %d)", pAward->m_sNativeName.Get(), pAward->m_unSourceAppId );
				}
			}
		}
		break;

	case k_EItemActionCraftDestroy:
	case k_EItemActionCraftCreate:
		{
			CEconCraftingRecipeDefinition *pRecipe = GEconManager()->GetItemSchema()->GetRecipeDefinition( unData );
			if( !pRecipe )
			{
				sDesc = "Unknown Recipe" ;
			}
			else
			{
				GetRecipeName( sDesc, pRecipe );
			}
		}
		break;

	case k_EItemActionAwardThirdPartyPromo:
	case k_EItemActionUpgradeThirdPartyPromo:
		{
			CEconPromo *pPromo = GEconManager()->GetPromoManager().FindPromo( unData );
			if( !pPromo )
			{
				sDesc = "Unknown";
			}
			else
			{
				sDesc = pPromo->GetName();
			}
		}
		break;

	case k_EItemActionManualCreate:
	case k_EItemActionSupportDelete:
	case k_EItemActionSupportCreatedByUndo:
	case k_EItemActionSupportDeletedByUndo:
	case k_EItemActionSupportRename_Add:
	case k_EItemActionSupportRename_Remove:
	case k_EItemActionSupportDescribe_Add:
	case k_EItemActionSupportDescribe_Remove:
		{
			CSteamID steamIDSupport( unData, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
			CAccountDetails *pSupportAccount = GGCGameBase()->YieldingGetAccountDetails( steamIDSupport );
			if( pSupportAccount )
			{
				sDesc = pSupportAccount->GetAccountName();
			}
			else
			{
				sDesc.sprintf( "UNKNOWN %s", steamIDSupport.Render() );
			}
		}
		break;
	case k_EItemActionPeriodicScoreReward_Add:
	case k_EItemActionPeriodicScoreReward_Remove:
		sDesc.sprintf( "Time period: %d", unData );
		break;

	case k_EItemActionUseItem:
		sDesc.sprintf( "Server pop: %d", unData );
		break;

	case k_EItemActionAwardGift_Giver:
	case k_EItemActionAwardGift_Receiver:
	case k_EItemActionItemTraded_Add:
	case k_EItemActionItemTraded_Remove:
	case k_EItemActionTradeRollback_Add:
	case k_EItemActionTradeRollback_Remove:
	case k_EItemActionGiftDelivery_Add:
	case k_EItemActionGiftDelivery_Remove:
		{
			steamIDData = CSteamID( unData, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		}
		break;

	case k_EItemActionQuantityChanged:
	case k_EItemActionSupportQuantityChangedByUndo:
		sDesc.sprintf( "Old qty: %d", unData );
		break;

	case k_EItemActionLimitExceeded:
		if( unData )
			sDesc.sprintf( "Limit: %d", unData );
		else
			sDesc.sprintf( "Unknown Limit" );
		break;

	case k_EItemActionAwardTime:
		sDesc.sprintf( "Points: %d", unData );
		break;

	case k_EItemActionEconSetUnowned:
	case k_EItemActionEconSetOwned:
		sDesc.sprintf( "%d", unData );
		break;
	}
}

// -----------------------------------------------------------------------------
// Purpose: Returns true if this kind of action destroys an item
// -----------------------------------------------------------------------------
bool BIsActionDestructive( EItemAction eAction )
{
	switch( eAction )
	{
	case k_EItemActionDelete:
	case k_EItemActionBanned:
	case k_EItemActionCraftDestroy:
	case k_EItemActionLimitExceeded:
	case k_EItemActionSupportDelete:
	case k_EItemActionSupportDeletedByUndo:
	case k_EItemActionNameChanged_Remove:
	case k_EItemActionUnlockCrate_Remove:
	case k_EItemActionPaintItem_Remove:
	case k_EItemActionAddItemToSocket_Remove:
	case k_EItemActionAddSocketToItem_Remove:
	case k_EItemActionRemoveSocketItem_Remove:
	case k_EItemActionCustomizeItemTexture_Remove:
	case k_EItemActionItemTraded_Remove:
	case k_EItemActionUseItem:
	case k_EItemActionSupportRename_Remove:
	case k_EItemActionUnpackItemBundle:
	case k_EItemActionUnpurchase:
	case k_EItemActionRemoveItemName_Remove:
	case k_EItemActionRemoveItemPaint_Remove:
	case k_EItemActionGiftWrap_Remove:
	case k_EItemActionGiftDelivery_Remove:
	case k_EItemActionGiftUnwrap_Remove:
	case k_EItemActionPackageItem_Revoked:
	case k_EItemActionCafeOrSchoolItem_Remove:
	case k_EItemActionVACBanned_Remove:
	case k_EItemActionUpgradeThirdPartyPromo:
	case k_EItemActionExpired:
	case k_EItemActionRemoveItemCraftIndex_Remove:
	case k_EItemActionRemoveItemMakersMark_Remove:
	case k_EItemActionTradeRollback_Remove:
	case k_EItemActionCDKeyRevoke:
	case k_EItemActionCollectItem_RemoveCollection:
	case k_EItemActionCollectItem_CollectedItem:
	case k_EItemActionEconSetUnowned:
		return true;

	default:
		return false;
	}
}

// -----------------------------------------------------------------------------
// Purpose: Returns true if this kind of action creates an item
// -----------------------------------------------------------------------------
bool BIsActionCreative( EItemAction eAction )
{
	switch( eAction )
	{
	case k_EItemActionSupportCreatedByUndo:
	case k_EItemActionRestored:
	case k_EItemActionGSCreate:
	case k_EItemActionAwardAchievement:
	case k_EItemActionAwardTime:
	case k_EItemActionManualCreate:
	case k_EItemActionCraftCreate:
	case k_EItemActionAutoGrantItem:
	case k_EItemActionCrossGameAchievement:
	case k_EItemActionAwardGift_Receiver:
	case k_EItemActionPurchase:	
	case k_EItemActionNameChanged_Add:
	case k_EItemActionUnlockCrate_Add:
	case k_EItemActionPaintItem_Add:
	case k_EItemActionAddItemToSocket_Add:
	case k_EItemActionAddSocketToItem_Add:	
	case k_EItemActionRemoveSocketItem_Add:	
	case k_EItemActionCustomizeItemTexture_Add:
	case k_EItemActionItemTraded_Add:
	case k_EItemActionSupportRename_Add:
	case k_EItemActionCreateItemFromBundle:
	case k_EItemActionAwardStorePromotionItem:
	case k_EItemActionEarnedItem:
	case k_EItemActionRefundedItem:
	case k_EItemActionAwardThirdPartyPromo:
	case k_EItemActionRemoveItemName_Add:
	case k_EItemActionRemoveItemPaint_Add:
	case k_EItemActionHalloweenDrop:
	case k_EItemActionSteamWorkshopContributor:
	case k_EItemActionGiftWrap_Add:
	case k_EItemActionGiftDelivery_Add:
	case k_EItemActionGiftUnwrap_Add:
	case k_EItemActionPackageItem:
	case k_EItemActionHandleMapToken:
	case k_EItemActionTradeRollback_Add:
	case k_EItemActionRemoveItemCraftIndex_Add:
	case k_EItemActionRemoveItemMakersMark_Add:
	case k_EItemActionCDKeyGrant:
	case k_EItemActionCollectItem_UpdateCollection:
	case k_EItemActionCollectItem_RedeemReward:
	case k_EItemActionEconSetOwned:
		return true;

	default:
		return false;
	}
}

// -----------------------------------------------------------------------------
// Purpose: Returns true if this kind of action changes the quanity on an item
// -----------------------------------------------------------------------------
bool BIsActionQuantityChange( EItemAction eAction )
{
	switch( eAction )
	{
	case k_EItemActionSupportQuantityChangedByUndo:
	case k_EItemActionQuantityChanged:
		return true;

	default:
		return false;
	}
}

// -----------------------------------------------------------------------------
// Purpose: Returns true if this kind of action can be undone
// -----------------------------------------------------------------------------
bool BCanUndoAction( EItemAction eAction )
{
	return BIsActionCreative( eAction ) || BIsActionDestructive( eAction ) || BIsActionQuantityChange( eAction );
}


// -----------------------------------------------------------------------------
// Purpose: convert the paint color float into rgb string.  Char buffer should be at least 7 char long
// -----------------------------------------------------------------------------
static void GetHexStringFromRGB( Color rgb, char *pszRGB )
{
	// it appears to be in bgr instead of rgb, so reverse the values when we read them out here
	byte b = rgb.r();
	byte g = rgb.g();
	byte r = rgb.b();
	V_binarytohex( &r, 1, pszRGB, 3 );
	V_binarytohex( &g, 1, pszRGB + 2, 3 );
	V_binarytohex( &b, 1, pszRGB + 4, 3 );
}


// -----------------------------------------------------------------------------
// Purpose: convert the paint color float into rgb string.  Char buffer should be at least 7 char long
// -----------------------------------------------------------------------------
static void GetHexStringFromPaintColor( float flPaint, char *pszRGB )
{
	uint32 unValue = (uint32)flPaint;
	Color rgb;
	rgb.SetRawColor( unValue );

	GetHexStringFromRGB( rgb, pszRGB );
}


// -----------------------------------------------------------------------------
// Purpose: Constructs a new URL if necessary to show the icon with any annotated images
// -----------------------------------------------------------------------------
CUtlString CreateGCItemURL( const CEconItem * pItem, const char *pchIconURL )
{
	CUtlString str = pchIconURL;

	// First, find the definition of the RGB setting attribute
	const char *pszAttribName = "set item tint RGB";
	const char *pszAttribName2 = "set item tint RGB 2";
	static const CEconItemAttributeDefinition *pRGBAttrib = GEconManager()->GetItemSchema()->GetAttributeDefinitionByName( pszAttribName );
	static const CEconItemAttributeDefinition *pRGBAttrib2 = GEconManager()->GetItemSchema()->GetAttributeDefinitionByName( pszAttribName2 );
	if ( !pRGBAttrib || !pRGBAttrib2 )
		return str;

	CUtlString param;
	float flValue = 0;
	bool bIsPainted = pItem->HasCustomAttribute( pRGBAttrib->GetDefinitionIndex(), &flValue );
	bool bIsPaintCan = bIsPainted ? false : pItem->GetItemDefinition()->HasStaticAttribute( pRGBAttrib->GetDefinitionIndex(), &flValue );
	if ( bIsPainted || bIsPaintCan )
	{
		float flValue2 = 0;
		bool bIsTeamPaint = bIsPainted ? pItem->HasCustomAttribute( pRGBAttrib2->GetDefinitionIndex(), &flValue2 ) : pItem->GetItemDefinition()->HasStaticAttribute( pRGBAttrib2->GetDefinitionIndex(), &flValue2 );

		char pszRGB[7] = { 0 };
		uint32 unValue = (uint32)flValue;
		if ( unValue == 1 )
		{
			Color rgb;
			rgb.SetRawColor( RGB_INT_RED );
			GetHexStringFromRGB( rgb, pszRGB );
		}
		else
		{
			GetHexStringFromPaintColor( flValue, pszRGB );
		}

		param += "paint=";
		param += pszRGB;

		if ( bIsTeamPaint )
		{
			GetHexStringFromPaintColor( flValue2, pszRGB );
			param += "&paint2=";
			param += pszRGB;
		}
		else if ( unValue == 1 )
		{
			Color rgb;
			rgb.SetRawColor( RGB_INT_BLUE );
			GetHexStringFromRGB( rgb, pszRGB );
			param += "&paint2=";
			param += pszRGB;
		}

		if ( bIsPaintCan )
			param += "&paintcan=1";
	}

	pItem->BYieldingLoadInteriorItem();
	if ( pItem->GetInteriorItem() )
	{
		if ( param.Length() )
			param += "&";
		param += "gift=1";

		// convert the image to that of the interior item
		const CEconItemDefinition *pDef = GEconManager()->GetItemSchema()->GetItemDefinition( pItem->GetInteriorItem()->GetDefinitionIndex() );
		if ( !pDef )
			return str;

		pchIconURL = pDef->GetIconURLSmall();
	}

	if ( param.Length() )
	{
		param += "&appid=";
		param += CFmtStr( "%d", GGCGameBase()->GetAppID() );

		// convert the old URL to a new URL, and append the parameters
		if ( Q_strstr( pchIconURL, GGCEcon()->GetCDNURL() ) )
		{
			pchIconURL += Q_strlen( GGCEcon()->GetCDNURL() );
		}

		param += CFmtStr( "&img=%s", pchIconURL );

		const char *pchImageURL = "http://steamcommunity.com/economy/tf2/";
		if ( GGCHost()->GetUniverse() == k_EUniverseDev )
			pchImageURL = "http://localhost/community/economy/tf2/";
		else if ( GGCHost()->GetUniverse() == k_EUniverseBeta )
			pchImageURL = "http://beta.steamcommunity.com/economy/tf2/";

		str = CFmtStr( "%s?%s", pchImageURL, param.Get() );
	}

	return str;

}

void AddItemWebHistory( const CEconItem * pItem, CWebAPIValues * pHistory ) 
{
	CSQLAccess sqlAccess;
	// read the audit records
	sqlAccess.AddBindParam( pItem->GetOriginalID() );
	sqlAccess.AddBindParam( pItem->GetOriginalID() );
	CUtlVector<CSchItemAudit> vecAudit;
	CColumnSet csetItemAudit = CSET_6_COL( CSchItemAudit, 
		k_iField_RTime32Stamp,
		k_iField_eAction,
		k_iField_unOwnerID,
		k_iField_unServerIP,
		k_iField_usServerPort,
		k_iField_unData);
	sqlAccess.BYieldingReadRecordsWithWhereClause( &vecAudit, "ItemID IN (SELECT TOP 100 ID FROM Item WHERE OriginalID = ? OR ID = ?) ORDER BY Timestamp DESC", csetItemAudit );


	FOR_EACH_VEC( vecAudit, nAudit )
	{
		CWebAPIValues *pEvent = pHistory->AddChildObjectToArray();

		const CSchItemAudit & schAudit = vecAudit[nAudit];

		pEvent->CreateChildObject( "action" )->SetStringValue( PchFriendlyNameFromEItemAction( (EItemAction)schAudit.m_eAction ) );
		pEvent->CreateChildObject( "timestamp" )->SetUInt32Value( schAudit.m_RTime32Stamp );

		CSteamID ownerID( schAudit.m_unOwnerID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		pEvent->CreateChildObject( "ownerid" )->SetUInt64Value( ownerID.ConvertToUint64() );

		CFmtStr sDataDesc;
		CSteamID steamIDData;
		YieldingGetActionDataDesc( sDataDesc, steamIDData, schAudit.m_unData, (EItemAction)schAudit.m_eAction );

		if( sDataDesc.Length() > 0 )
		{
			pEvent->CreateChildObject( "data" )->SetStringValue( sDataDesc );
		}
		if( steamIDData.IsValid() )
		{
			pEvent->CreateChildObject( "steamid" )->SetUInt64Value( steamIDData.ConvertToUint64() );
		}
	}
}


//-----------------------------------------------------------------------------
// CEconContext
//-----------------------------------------------------------------------------


//-----------------------------------------------------------------------------
// Purpose: Static singleton list of contexts.
//-----------------------------------------------------------------------------
CUtlVector<CEconContext*> &GEconContexts()
{
	static CUtlVector<CEconContext*> s_vecContexts;
	return s_vecContexts;
}

CUtlVector<const ContextType_t*> &GEconContextTypes()
{
	static CUtlVector<const ContextType_t*> s_vecContextTypes;
	return s_vecContextTypes;
}

void CEconContext::RegisterContextType( const ContextType_t *pContextType )
{
	GEconContextTypes().AddToTail( pContextType );
}

//-----------------------------------------------------------------------------
// Purpose: Instantiates a context type.
//-----------------------------------------------------------------------------
void CEconContext::CreateContext( const ContextType_t *pContextType )
{
	// Ensure count in vector with blanks as nulls.
	int desiredCount = pContextType->m_iID+1;
	if ( GEconContexts().Count() < desiredCount )
	{
		int oldTail = GEconContexts().Count();
		GEconContexts().AddMultipleToTail( desiredCount - GEconContexts().Count() );
		for ( int i=oldTail; i<GEconContexts().Count(); i++ )
		{
			GEconContexts()[i] = NULL;
		}
	}
	GEconContexts()[pContextType->m_iID] = pContextType->m_pContextFactory( GGCEcon() );
}

bool CEconContext::OnInit( void )
{
	CUtlVector<const ContextType_t*> &vecContextTypes = GEconContextTypes();
	FOR_EACH_VEC( vecContextTypes, i )
	{
		const ContextType_t *pContextType = vecContextTypes[i];
		CreateContext( pContextType );
	}
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Cleanup on shutdown.
//-----------------------------------------------------------------------------
void CEconContext::OnUninit( void )
{
	GEconContexts().PurgeAndDeleteElements();
}


//-----------------------------------------------------------------------------
// Purpose: Overview Context
//-----------------------------------------------------------------------------
class CEconContextOverview : public CEconContext
{
public:
	CEconContextOverview( CGCEcon *pGC ) :
		CEconContext( pGC )
		{
			SetTypeID( CEconGameAccount::k_nTypeID );
			SetCategories( k_EEconContextCategory_Backpack );
		}

	virtual void GetCommands( CWebAPIValues* pEntry, CEconSharedObjectCache *pSOCache );
	virtual bool HandleCommand( const char* pchCommand, CEconSharedObjectCache *pSOCache, CHTTPRequest *pHTTPRequest, CFmtStr& sError );
	virtual bool BYldGetContextContents( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets, CLocalizationProvider & localizationProvider, bool bSupport );
	virtual bool BYieldingGetAssetClassInfo( CUtlDict< CUtlConstString > & dictValues, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider );
protected:
	bool BYieldingChangeTradingPrivileges( CFmtStr & sError, CEconSharedObjectCache *pSOCache, CHTTPRequest *pHTTPRequest );
};
REG_ECON_CONTEXT( CGCEcon, CEconContextOverview, "Overview", k_EEconContextOverview )

//-----------------------------------------------------------------------------
// Purpose: Add Overview Context Commands
//-----------------------------------------------------------------------------
void CEconContextOverview::GetCommands( CWebAPIValues* pEntry, CEconSharedObjectCache *pSOCache )
{
	CWebAPIValues *pCommands = pEntry->CreateChildArray( "commands", "command" );

	CWebAPIValues *pCommand = pCommands->AddChildObjectToArray();
	pCommand->CreateChildObject( "name" )->SetStringValue( "Change Trading Privileges" );
	pCommand->CreateChildObject( "description" )->SetStringValue( "Change trading privileges" );
	{
		CWebAPIValues *pOptions = pCommand->CreateChildArray( "options", "option" );
		CWebAPIValues *pOption = pOptions->AddChildObjectToArray();
		pOption->CreateChildObject( "name" )->SetStringValue( "Ban Time" );
		pOption->CreateChildObject( "type" )->SetStringValue( "dropdown" );
		pOption->CreateChildObject( "default" )->SetStringValue( "Please select ban action" );
		// values
		CWebAPIValues *pValues = pOption->CreateChildArray( "values", "value" );
		CWebAPIValues *pValue = NULL;
		RTime32 rtNow = CRTime::RTime32TimeCur();
		// Please Select
		pValue = pValues->AddChildObjectToArray();
		pValue->CreateChildObject( "name" )->SetStringValue( "Please select ban action" );
		pValue->CreateChildObject( "value" )->SetInt32Value( 1 ); // magic value that's ignored
		// remove
		pValue = pValues->AddChildObjectToArray();
		pValue->CreateChildObject( "name" )->SetStringValue( "Remove" );
		pValue->CreateChildObject( "value" )->SetInt32Value( 0 );
		// 1 week
		pValue = pValues->AddChildObjectToArray();
		pValue->CreateChildObject( "name" )->SetStringValue( "1 week" );
		pValue->CreateChildObject( "value" )->SetInt32Value( CRTime::RTime32DateAdd( rtNow, 1, k_ETimeUnitWeek ) );
		// 2 weeks
		pValue = pValues->AddChildObjectToArray();
		pValue->CreateChildObject( "name" )->SetStringValue( "2 weeks" );
		pValue->CreateChildObject( "value" )->SetInt32Value( CRTime::RTime32DateAdd( rtNow, 2, k_ETimeUnitWeek ) );
		// 3 weeks
		pValue = pValues->AddChildObjectToArray();
		pValue->CreateChildObject( "name" )->SetStringValue( "3 weeks" );
		pValue->CreateChildObject( "value" )->SetInt32Value( CRTime::RTime32DateAdd( rtNow, 3, k_ETimeUnitWeek ) );
		// 4 weeks
		pValue = pValues->AddChildObjectToArray();
		pValue->CreateChildObject( "name" )->SetStringValue( "4 weeks" );
		pValue->CreateChildObject( "value" )->SetInt32Value( CRTime::RTime32DateAdd( rtNow, 4, k_ETimeUnitWeek ) );
		// 5 weeks
		pValue = pValues->AddChildObjectToArray();
		pValue->CreateChildObject( "name" )->SetStringValue( "5 weeks" );
		pValue->CreateChildObject( "value" )->SetInt32Value( CRTime::RTime32DateAdd( rtNow, 5, k_ETimeUnitWeek ) );
		// 10 weeks
		pValue = pValues->AddChildObjectToArray();
		pValue->CreateChildObject( "name" )->SetStringValue( "10 weeks" );
		pValue->CreateChildObject( "value" )->SetInt32Value( CRTime::RTime32DateAdd( rtNow, 10, k_ETimeUnitWeek ) );
		// 52 weeks
		pValue = pValues->AddChildObjectToArray();
		pValue->CreateChildObject( "name" )->SetStringValue( "1 year" );
		pValue->CreateChildObject( "value" )->SetInt32Value( CRTime::RTime32DateAdd( rtNow, 1, k_ETimeUnitYear ) );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Overview context command handler.
//-----------------------------------------------------------------------------
bool CEconContextOverview::HandleCommand( const char* pchCommand, CEconSharedObjectCache *pSOCache, CHTTPRequest *pHTTPRequest, CFmtStr& sError )
{
	bool bSuccess = false;

	if ( !Q_stricmp( pchCommand, "Change Trading Privileges" ) )
	{
		bSuccess = BYieldingChangeTradingPrivileges( sError, pSOCache, pHTTPRequest );
	}

	return bSuccess;
}


//-----------------------------------------------------------------------------
// Purpose: Gets overview information for the support tool
//-----------------------------------------------------------------------------
bool CEconContextOverview::BYldGetContextContents( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets, CLocalizationProvider & localizationProvider, bool bSupport )
{
	CWebAPIValues *pAsset = pAssets->AddChildObjectToArray();

	pAsset->CreateChildObject( "id" )->SetUInt64Value( pSOCache->GetOwner().GetAccountID() );

	CWebAPIValues *pClasses = pAsset->CreateChildArray( "class", "class" );
	AddClassEntry( pClasses, "overviewid", pSOCache->GetOwner().GetAccountID() );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Gets the icon and name for an overview
//-----------------------------------------------------------------------------
bool CEconContextOverview::BYieldingGetAssetClassInfo( CUtlDict< CUtlConstString > & dictValues, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider )
{
	int nIndex = dictValues.Find( "overviewid" );
	if( !dictValues.IsValidIndex( nIndex ) )
		return false;

	// set this appearance to expire immediately
	pAsset->SetChildStringValue( "cache_expiration", CRTime::RTime32ToRFC3339UTCString( CRTime::RTime32TimeCur() ) );

	CSteamID steamID( Q_atoui64( dictValues[ nIndex ].Get() ), GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	CAccountDetails *pAccountDetails = GGCGameBase()->YieldingGetAccountDetails( steamID );
	if( !pAccountDetails )
		return false;
	CEconSharedObjectCache *pSOCache = GGCEcon()->YieldingFindOrLoadEconSOCache( steamID );
	if( !pSOCache )
		return false;
	CEconGameAccount *pGameAccount = pSOCache->GetGameAccount();

	pAsset->CreateChildObject( "icon_url" )->SetStringValue( "" );
	pAsset->CreateChildObject( "name" )->SetStringValue( pAccountDetails->GetAccountName() );

	// normally all of this kind of stuff would come back with GetAssetClassInfo, but we never want to do that 
	// for the overview because we don't want the econ server to cache our stuff
	CWebAPIValues *pDesc = pAsset->CreateChildArray( "descriptions", "description" );

	if ( pSOCache->BHasTemporaryTradeBan()  )
	{
		AddAssetDescription( pDesc, "trading ban", CFmtStr( "Trading Ban Until %s", CRTime::Render( pGameAccount->Obj().m_rtime32TradeBanExpiration ) ) );
	}	

	AddAssetDescription( pDesc, "Additional Backpack Slots", CFmtStr( "Additional Backpack Slots: %d", pGameAccount->Obj().m_unAdditionalBackpackSlots ) );

	AddAssetDescription( pDesc, "Gifts Distributed", CFmtStr( "Gifts Distributed: %d", pGameAccount->Obj().m_unNumGiftsGiven ) );

	AddAssetDescription( pDesc, "Owned Game Servers", CFmtStr( "Owned Game Servers: %s", ( pGameAccount->Obj().m_unFlags & kGameAccountFlags_OwnedGameServersDisabled ) != 0 ? "DISABLED" : "Enabled" ) );

	// timed drop details
	AddAssetDescription( pDesc, "rollover", CFmtStr( "Last Rollover: %s", CRTime::Render( pGameAccount->Obj().m_unLastCapRollover ) ) );
	AddAssetDescription( pDesc, "Current Points", CFmtStr( "Current Points: %d of %d", pGameAccount->Obj().m_unRewardPoints, pGameAccount->Obj().m_unPointCap ) );
	AddAssetDescription( pDesc, "Next Drop", CFmtStr( "Next Drop: %d (%d min)", pGameAccount->Obj().m_unNextRewardAt, pGameAccount->Obj().m_unNextRewardAt - pGameAccount->Obj().m_unRewardPoints ) );
	AddAssetDescription( pDesc, "Next Crate Drop", CFmtStr( "Next Crate Drop: %d (%d min)", pGameAccount->Obj().m_unNextSupplyCrateAt, pGameAccount->Obj().m_unNextSupplyCrateAt - pGameAccount->Obj().m_unRewardPoints ) );
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Runs the 
//-----------------------------------------------------------------------------
bool CEconContextOverview::BYieldingChangeTradingPrivileges( CFmtStr & sError, CEconSharedObjectCache *pSOCache, CHTTPRequest *pHTTPRequest )
{
	uint32 unBanTime = pHTTPRequest->GetPOSTParamUInt32( "Ban_Time", 1 );

	// if the ban time is 1, the support agent didn't actually pick anything so we should
	// ignore this request
	if( unBanTime == 1 )
		return true;

	CEconGameAccount *pGameAccount = pSOCache->GetGameAccount();
	if ( pGameAccount->Obj().m_rtime32TradeBanExpiration == unBanTime ) 
	{
		sError.sprintf( "Trade Ban expiration is the same as the current value!" );
		return false;
	}

	CSQLAccess sqlAccess;
	CSharedObjectTransaction transaction( sqlAccess, "Change Trading Privileges" );
	transaction.AddManagedObject( pSOCache, pGameAccount );
	pGameAccount->Obj().m_rtime32TradeBanExpiration = unBanTime;
	transaction.BModifiedObject( pGameAccount, CSchGameAccount::k_iField_rtime32TradeBanExpiration );
	if ( transaction.BYieldingCommit() == false )
	{
		sError.sprintf( "Unable to commit changes to the game account!" );
		return false;
	}
	

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Backpack Context
//-----------------------------------------------------------------------------

enum RollbackAction
{
	Create,
	Destroy,
	Nothing
};

struct ItemWork_t
{
	uint64 m_ulItemID;
	RollbackAction m_eAction;
	uint32 m_unNewQuantity; // this is zero if quantity shouldn't be set
};

class CEconContextBackpack : public CEconContext
{
public:
	CEconContextBackpack( CGCEcon *pGC ) :
		CEconContext( pGC )
		{
			SetTypeID( CEconItem::k_nTypeID );
			SetCategories( k_EEconContextCategory_Backpack | k_EEconContextCategory_History );
			SetUserFacing( true );
		}

	virtual void GetCommands( CWebAPIValues* pEntry, CEconSharedObjectCache *pSOCache );
	virtual bool HandleCommand( const char* pchCommand, CEconSharedObjectCache *pSOCache, CHTTPRequest *pHTTPRequest, CFmtStr& sError );
	virtual bool GetUserHistory( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, RTime32 rtStart, RTime32 rtEnd );
	virtual bool GetHistoryCommandDetails( const CSteamID & steamIDPlayer, const char *pchCommand, KeyValues *pkvArguments, CWebAPIValues *pRoot );
	virtual bool HandleHistoryCommand( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, uint32 unActorAccountID, CUtlVector< Command_t > &vecCommands );
	virtual bool YldSupport_GetAssetHistory(  uint64 ulItemID, CWebAPIValues *pHistory );
	virtual bool BYieldingGetExportedAssets( CEconSharedObjectCache *pSOCache, CWebAPIValues *pRoot );
	virtual bool BYldGetContextContents( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets, CLocalizationProvider & localizationProvider, bool bSupport );
	virtual bool BYieldingGetAssetClass( uint64 ulAssetID, CWebAPIValues *pAsset );
	virtual bool BYieldingGetAssetClassInfo( CUtlDict< CUtlConstString > & dictValues, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider );

	virtual bool YldTrading_SetAssetUnowned( CEconSharedObjectCache *pCache, uint64 ulAssetID, uint64 ulAmount, uint32 unAuditAction, uint64 ulAuditReference, bool bLeaveOriginal, bool bRequestRepeated, uint64 *pulNewAssetID, CUtlString & sError );
	virtual bool YldTrading_SetAssetOwned( CEconSharedObjectCache *pCache, uint64 ulAssetID, uint64 ulAmount, uint32 unAuditAction, uint64 ulAuditReference, bool bRequestRepeated, uint64 *pulNewAssetID, CUtlString & sError );

private:
	bool BIsActionConnected( EItemAction eLastAction, uint32 unLastData, EItemAction eCurrentAction, uint32 unData );
	bool BYieldingBackpackReload( CFmtStr & sError, CGCSharedObjectCache *pSOCache );
	bool BYieldingBackpackDeleteAll( CFmtStr & sError, CGCSharedObjectCache *pSOCache, uint32 unActorID, CHTTPRequest *pHTTPRequest );
	bool BYieldingBackpackAddItem( CFmtStr & sError, CGCSharedObjectCache *pSOCache, uint32 unActorID, CHTTPRequest *pHTTPRequest );
	bool BYieldingBackpackDeleteItem( CFmtStr & sError, CGCSharedObjectCache *pSOCache, uint32 unActorID, CHTTPRequest *pHTTPRequest );
	bool BYieldingBackpackAddTestAssets( CFmtStr & sError, CGCSharedObjectCache *pSOCache, uint32 unActorID, CHTTPRequest *pHTTPRequest );
	bool BYieldingGetUndoDetails( const CSteamID & steamIDPlayer, KeyValues *pkvArguments, CWebAPIValues *pRoot );
	bool BYieldingGetRollbackDetails( const CSteamID & steamIDPlayer, KeyValues *pkvArguments, CWebAPIValues *pRoot );
	void ProcessEventForRollback(const CSchItemAudit & schAudit, CUtlMap<uint64, ItemWork_t> &mapItemWork );
	bool BYieldingAddDeleteToTransaction( CSQLAccess & sqlAccess, uint64 ulItemID, uint32 unActorAccountID, CEconSharedObjectCache *pSOCache );
	bool BYieldingAddRestoreToTransaction( CSQLAccess & sqlAccess, uint64 ulItemID, uint32 unActorAccountID, CEconSharedObjectCache *pSOCache );
	bool BYieldingAddSetQuantityToTransaction( CSQLAccess & sqlAccess, uint64 ulItemID, uint32 unNewQuantity, CEconSharedObjectCache *pSOCache );
	bool BReadItemFromClass( CEconItem &item, CUtlDict< CUtlConstString > & dictValues, const char *pchPrefix = NULL );
	bool BYieldingGetAssetInfoInternal( CEconItem *pItem, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider, bool bSupport = false );
	void WriteItemClassValuesToWebAPIValues( CWebAPIValues *pClass, CEconItem *pItem, const CEconItemDefinition *pDef, const bool bIsFreeAcount, const char *pchPrefix = NULL );
	void ConvertEconItemDescAttributesToWebApiAttributes( const CEconItemDescription& pEconItemDesc, CWebAPIValues *pDescValues );

	virtual EResult YldCDKey_ProcessTransaction( uint64 ulSteamTxnID );

	ItemWork_t & FindOrCreateItemWork( uint64 ulItemID, CUtlMap<uint64, ItemWork_t> &mapItemWork );
};
REG_ECON_CONTEXT( CGCEcon, CEconContextBackpack, "Backpack", k_EEconContextBackpack )


void CEconContextBackpack::GetCommands( CWebAPIValues* pEntry, CEconSharedObjectCache *pSOCache )
{
	CWebAPIValues *pCommands = pEntry->CreateChildArray( "commands", "command" );

	const CEconItemSchema *pSchema = GEconManager()->GetItemSchema();

	// -----------------------
	// reload command
	// -----------------------
	CWebAPIValues *pCommand = pCommands->AddChildObjectToArray();
	pCommand->CreateChildObject( "name" )->SetStringValue( "Reload" );
	pCommand->CreateChildObject( "description" )->SetStringValue( "Reload the user's information from the database." );
	pCommand->CreateChildObject( "record_note" )->SetBoolValue( false ); // defaults to true

	// -----------------------
	// delete all
	// -----------------------
	pCommand = pCommands->AddChildObjectToArray();
	pCommand->CreateChildObject( "name" )->SetStringValue( "Delete All" );
	pCommand->CreateChildObject( "description" )->SetStringValue( "Delete all of the user's items." );
	CWebAPIValues *pOptions = pCommand->CreateChildArray( "options", "option" );
	CWebAPIValues *pOption = pOptions->AddChildObjectToArray();
	pOption->CreateChildObject( "name" )->SetStringValue( "Delete Purchased Items" );
	pOption->CreateChildObject( "type" )->SetStringValue( "checkbox" );
	pOption->CreateChildObject( "default" )->SetBoolValue( false );

	// -----------------------
	// add item
	// -----------------------
	pCommand = pCommands->AddChildObjectToArray();
	pCommand->CreateChildObject( "name" )->SetStringValue( "Add Item" );
	pCommand->CreateChildObject( "description" )->SetStringValue( "Adds an item for the user. Please don't set Quality, Particle Effect, or Level unless you know what you're doing." );
	pOptions = pCommand->CreateChildArray( "options", "option" );

	// -- quality dropdown --
	pOption = pOptions->AddChildObjectToArray();
	pOption->CreateChildObject( "name" )->SetStringValue( "Quality" );
	pOption->CreateChildObject( "type" )->SetStringValue( "dropdown" );
	pOption->CreateChildObject( "default" )->SetStringValue( "unique" );

	CWebAPIValues *pValues = pOption->CreateChildArray( "values", "value" );
	CWebAPIValues *pValue = pValues->AddChildObjectToArray();
	pValue->CreateChildObject( "name" )->SetStringValue( "Any" );
	pValue->CreateChildObject( "value" )->SetStringValue( "Any" );
	FOR_EACH_MAP( pSchema->GetQualityDefinitionMap(), nDefn )
	{
		const CEconItemQualityDefinition & defn = pSchema->GetQualityDefinitionMap()[nDefn];
		
		const char *pszQualityLocalizationString = EconQuality_GetLocalizationString( (EEconItemQuality)defn.GetDBValue() );
		if ( pszQualityLocalizationString )
		{
			pValue = pValues->AddChildObjectToArray();
			pValue->CreateChildObject( "name" )->SetStringValue( GGCGameBase()->LocalizeToken( pszQualityLocalizationString, k_Lang_English ) );
			pValue->CreateChildObject( "value" )->SetStringValue( defn.GetName() );
		}
	}

	// -- particle dropdown --
	pOption = pOptions->AddChildObjectToArray();
	pOption->CreateChildObject( "name" )->SetStringValue( "Particle Effect" );
	pOption->CreateChildObject( "type" )->SetStringValue( "dropdown" );
	pOption->CreateChildObject( "default" )->SetStringValue( "none" );

	pValues = pOption->CreateChildArray( "values", "value" );
	pValue = pValues->AddChildObjectToArray();
	pValue->CreateChildObject( "name" )->SetStringValue( "None" );
	pValue->CreateChildObject( "value" )->SetInt32Value( 0 );
	FOR_EACH_MAP( pSchema->GetAttributeControlledParticleSystems(), nDefn )
	{
		const attachedparticlesystem_t & defn = pSchema->GetAttributeControlledParticleSystems()[nDefn];
		pValue = pValues->AddChildObjectToArray();

		pValue->CreateChildObject( "name" )->SetStringValue( defn.pszSystemName );
		pValue->CreateChildObject( "value" )->SetInt32Value( defn.nSystemID );
	}

	// -- level textbox --
	pOption = pOptions->AddChildObjectToArray();
	pOption->CreateChildObject( "name" )->SetStringValue( "Level" );
	pOption->CreateChildObject( "type" )->SetStringValue( "numeric" );
	pOption->CreateChildObject( "default" )->SetUInt32Value( 0 );

	// -- notrade checkbox --
	pOption = pOptions->AddChildObjectToArray();
	pOption->CreateChildObject( "name" )->SetStringValue( "Not Tradable" );
	pOption->CreateChildObject( "type" )->SetStringValue( "checkbox" );
	pOption->CreateChildObject( "default" )->SetBoolValue( false );

	// -- nocraft checkbox --
	pOption = pOptions->AddChildObjectToArray();
	pOption->CreateChildObject( "name" )->SetStringValue( "Not Usable In Crafting" );
	pOption->CreateChildObject( "type" )->SetStringValue( "checkbox" );
	pOption->CreateChildObject( "default" )->SetBoolValue( false );

	// -- item type picker --
	pOption = pOptions->AddChildObjectToArray();
	pOption->CreateChildObject( "name" )->SetStringValue( "Item Type" );
	pOption->CreateChildObject( "type" )->SetStringValue( "type_picker" );

	CWebAPIValues *pTypes = pOption->CreateChildArray( "types", "type" );

	FOR_EACH_MAP_FAST( pSchema->GetItemDefinitionMap(), iItem )
	{
		const GameItemDefinition_t *pItemDef = dynamic_cast<GameItemDefinition_t *>( pSchema->GetItemDefinitionMap()[iItem] );
		if( !pItemDef || pItemDef->IsHidden() || pItemDef->IsBaseItem() )
			continue;

		// don't include bundles either
		if( pItemDef->GetBundleInfo() )
			continue;

		CWebAPIValues *pType = pTypes->AddChildObjectToArray();
		pType->CreateChildObject( "value" )->SetStringValue( pItemDef->GetDefinitionName() );
		pType->CreateChildObject( "icon_url" )->SetStringValue( pItemDef->GetIconURLSmall() );
		pType->CreateChildObject( "name" )->SetStringValue( GGCGameBase()->LocalizeToken( pItemDef->GetItemBaseName(), k_Lang_English ) );

#ifdef TF_GC_DLL
		CWebAPIValues *pTags = pType->CreateChildArray( "tags", "tag" );
		if ( pItemDef->GetDefaultLoadoutSlot() >= 0 )
			pTags->AddChildObjectToArray()->SetStringValue( CFmtStr( "Slot: %s", GEconManager()->GetItemSchema()->GetLoadoutStrings()[ pItemDef->GetDefaultLoadoutSlot() ] ) );

		if( pItemDef->CanBeUsedByAllClasses() )
		{
			pTags->AddChildObjectToArray()->SetStringValue( "Used By: All" );
		}
		else
		{
			for ( int iClass = 1; iClass < (LOADOUT_COUNT-1); iClass++ )
			{
				if( pItemDef->CanBeUsedByClass( iClass ) )
				{
					pTags->AddChildObjectToArray()->SetStringValue( CFmtStr( "Used By: %s", GEconManager()->GetItemSchema()->GetClassUsabilityStrings()[ iClass ] ) );
				}
			}
		}
#endif // TF_GC_DLL
	}

	// -----------------------
	// delete item
	// -----------------------
	pCommand = pCommands->AddChildObjectToArray();
	pCommand->CreateChildObject( "name" )->SetStringValue( "Delete Item" );
	pCommand->SetChildBoolValue( "asset_command", true );
	pCommand->CreateChildObject( "description" )->SetStringValue( "Delete an item" );


	// -----------------------
	// Add Test Assets command
	// -----------------------
	if( GGCHost()->GetUniverse() != k_EUniversePublic )
	{
		pCommand = pCommands->AddChildObjectToArray();
		pCommand->CreateChildObject( "name" )->SetStringValue( "Add Test Assets" );
		pCommand->CreateChildObject( "description" )->SetStringValue( "Adds a bunch of test items." );
	}


}


//-----------------------------------------------------------------------------
// Purpose: Sorts items by backpack slot
//-----------------------------------------------------------------------------
class CEconItemLessFuncForGetContextContents
{
public:
	bool Less( const CEconItem *entryLHS, const CEconItem *entryRHS, void *pCtx )
	{
		return ExtractBackpackPositionFromBackend( entryLHS->GetInventoryToken() ) < ExtractBackpackPositionFromBackend( entryRHS->GetInventoryToken() );
	}
};


//-----------------------------------------------------------------------------
// Purpose: Gets information on an asset
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BYldGetContextContents( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets, CLocalizationProvider & localizationProvider, bool bSupport )
{
	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconItem::k_nTypeID );

	const bool bIsFreeAccount = pSOCache->GetIsFreeAccount();

	CUtlSortVector< CEconItem *, CEconItemLessFuncForGetContextContents > vecItems;
	bool bSuccess = true;
	for( uint32 unItem = 0; pTypeCache && unItem < pTypeCache->GetCount(); unItem++ )
	{
		CEconItem *pItem = (CEconItem *)pTypeCache->GetObject( unItem );

		// don't show foreign items in the economy
		if( pItem->IsForeign() )
			continue;

		vecItems.Insert( pItem );
	}

	FOR_EACH_VEC( vecItems, unItem )
	{
		CEconItem *pItem = vecItems[unItem];
		CWebAPIValues *pAsset = pAssets->AddChildObjectToArray();

		const CEconItemDefinition *pDef = GEconManager()->GetItemSchema()->GetItemDefinition( pItem->GetDefinitionIndex() );
		if( !pDef )
			continue;

		pAsset->SetChildUInt64Value( "id", pItem->GetItemID() );

		CWebAPIValues *pClass = pAsset->CreateChildArray( "class", "e" );
		WriteItemClassValuesToWebAPIValues( pClass, pItem, pDef, bIsFreeAccount );

		pItem->BYieldingLoadInteriorItem();
		if( pItem->GetInteriorItem() )
		{
			CEconItem *pInteriorItem = pItem->GetInteriorItem();
			const CEconItemDefinition *pInteriorDef = GEconManager()->GetItemSchema()->GetItemDefinition( pInteriorItem->GetDefinitionIndex() );
		
			if( pInteriorDef )
			{
				AddClassEntry( pClass, "has_interior_item", 1 );
				WriteItemClassValuesToWebAPIValues( pClass, pInteriorItem, pInteriorDef, bIsFreeAccount, "interioritem_" );
			}
		}
	}

	return bSuccess;
}


//-----------------------------------------------------------------------------
// Purpose: Gets the class of an asset
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BYieldingGetAssetClass( uint64 ulAssetID, CWebAPIValues *pAsset )
{
	CEconItem item;
	if( !item.BYieldingSerializeFromDatabase( ulAssetID ) )
		return false;

	const CSteamID ownerSteamID( CSteamID( item.GetAccountID(), GGCHost()->GetUniverse(), k_EAccountTypeIndividual ) );

	// Load the SO cache just to pull the free account status from.
	bool bIsFreeAccount;
	{
		CEconSharedObjectCache *pSOCache = GGCEcon()->YieldingFindOrLoadEconSOCache( ownerSteamID );
		bIsFreeAccount = pSOCache ? pSOCache->GetIsFreeAccount() : true;
	}
	
	pAsset->SetChildUInt64Value( "id", item.GetItemID() );

	if ( item.GetAccountID() )
		pAsset->SetChildUInt64Value( "owner", ownerSteamID.ConvertToUint64() );
	else
		pAsset->SetChildUInt64Value( "owner", 0 );

	const CEconItemDefinition *pDef = GEconManager()->GetItemSchema()->GetItemDefinition( item.GetDefinitionIndex() );
	if( !pDef )
		return false;

	CWebAPIValues *pClass = pAsset->CreateChildArray( "class", "e" );
	WriteItemClassValuesToWebAPIValues( pClass, &item, pDef, bIsFreeAccount );

	item.BYieldingLoadInteriorItem();
	if( item.GetInteriorItem() )
	{
		CEconItem *pInteriorItem = item.GetInteriorItem();
		const CEconItemDefinition *pInteriorDef = GEconManager()->GetItemSchema()->GetItemDefinition( pInteriorItem->GetDefinitionIndex() );

		if( pInteriorDef )
		{
			AddClassEntry( pClass, "has_interior_item", 1 );
			WriteItemClassValuesToWebAPIValues( pClass, pInteriorItem, pInteriorDef, bIsFreeAccount, "interioritem_" );
		}
	}
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Gets information on an asset
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BYieldingGetAssetClassInfo( CUtlDict< CUtlConstString > & dictValues, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider )
{
	CEconItem item;
	if ( !BReadItemFromClass( item, dictValues ) )
		return false;

	int nInteriorItem = dictValues.Find( "has_interior_item" );
	if ( dictValues.IsValidIndex( nInteriorItem ) && Q_atoi( dictValues[nInteriorItem].Get() ) )
	{
		CEconItem *pInteriorItem = new CEconItem;
		if ( BReadItemFromClass( *pInteriorItem, dictValues, "interioritem_" ) )
		{
			item.SetInteriorItem( pInteriorItem );
		}
	}

	// now return the info for the item we just created
	return BYieldingGetAssetInfoInternal( &item, pAsset, localizationProvider );
}


//-----------------------------------------------------------------------------
// Purpose: Read item attributes from a class dictionary
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BReadItemFromClass( CEconItem &item, CUtlDict< CUtlConstString > & dictValues, const char *pchPrefix )
{
	int nClass = dictValues.Find( CFmtStr( "%s%s", pchPrefix ? pchPrefix : "", "def_index" ) );
	if( !dictValues.IsValidIndex( nClass ) )
		return false;

	uint16 usDefIndex = (uint16)Q_atoi( dictValues[ nClass ].Get() );
	const CEconItemDefinition *pDefn = GEconManager()->GetItemSchema()->GetItemDefinition( usDefIndex );
	if( !pDefn )
		return false;

	item.SetDefinitionIndex( usDefIndex );
	item.SetItemLevel( pDefn->GetMinLevel() );

	nClass = dictValues.Find( pchPrefix ? CFmtStr( "%s%s", pchPrefix, "quality" ) : "quality" );
	if( dictValues.IsValidIndex( nClass ) )
		item.SetQuality( Q_atoi( dictValues[ nClass ].Get() ) );
	else
		item.SetQuality( AE_UNIQUE );

	nClass = dictValues.Find( pchPrefix ? CFmtStr( "%s%s", pchPrefix, "origin" ) : "origin" );
	if( dictValues.IsValidIndex( nClass ) )
		item.SetOrigin( (eEconItemOrigin) Q_atoi( dictValues[ nClass ].Get() ) );
	else
		item.SetOrigin( kEconItemOrigin_Drop );

	nClass = dictValues.Find( pchPrefix ? CFmtStr( "%s%s", pchPrefix, "flags" ) : "flags" );
	if( dictValues.IsValidIndex( nClass ) )
		item.SetFlags( Q_atoi( dictValues[ nClass ].Get() ) );

	nClass = dictValues.Find( pchPrefix ? CFmtStr( "%s%s", pchPrefix, "free_trade_restricted" ) : "free_trade_restricted" );
	if( dictValues.IsValidIndex( nClass ) )
		item.SetFlag( kEconItemFlag_CannotTrade );

	nClass = dictValues.Find( pchPrefix ? CFmtStr( "%s%s", pchPrefix, "quantity" ) : "quantity" );
	if( dictValues.IsValidIndex( nClass ) )
		item.SetQuantity( Q_atoi( dictValues[ nClass ].Get() ) );

	nClass = dictValues.Find( pchPrefix ? CFmtStr( "%s%s", pchPrefix, "level" ) : "level" );
	if( dictValues.IsValidIndex( nClass ) )
		item.SetItemLevel( Q_atoi( dictValues[ nClass ].Get() ) );

	nClass = dictValues.Find( pchPrefix ? CFmtStr( "%s%s", pchPrefix, "custom_name" ) : "custom_name" );
	if( dictValues.IsValidIndex( nClass ) )
		item.SetCustomName( dictValues[ nClass ].Get() );

	nClass = dictValues.Find( pchPrefix ? CFmtStr( "%s%s", pchPrefix, "custom_desc" ) : "custom_desc" );
	if( dictValues.IsValidIndex( nClass ) )
		item.SetCustomDesc( dictValues[ nClass ].Get() );

	int cchPrefix = pchPrefix ? Q_strlen( pchPrefix ) : 0;
	// then handle the attributes
	FOR_EACH_DICT( dictValues, nClass )
	{
		const char *pchName = dictValues.GetElementName( nClass );

		// advance past the prefix (and skip anything attribute name shorter than the prefix)
		if ( pchPrefix && !Q_strncmp( pchName, pchPrefix, cchPrefix ) )
			continue;
		else
			pchName += cchPrefix;

		if( *pchName != '@' )
			continue;

		const CEconItemAttributeDefinition *pAttrDefn = GEconManager()->GetItemSchema()->GetAttributeDefinitionByName( pchName+1 );
		if( !pAttrDefn )
			continue; // ignore attrs we've never heard of

		if( pAttrDefn->IsStoredAsInteger() )
		{
			uint32 unValue = (uint32)Q_atoui64( dictValues[ nClass ].Get() );
			item.AddCustomIntAttribute( pAttrDefn->GetDefinitionIndex(), unValue );
		}
		else if( pAttrDefn->IsStoredAsFloat() )
		{
			float fValue = (uint32)Q_atof( dictValues[ nClass ].Get() );
			item.AddCustomAttribute( pAttrDefn->GetDefinitionIndex(), fValue );
		}
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Adds a class array entry
//-----------------------------------------------------------------------------
void AddClassEntry( CWebAPIValues *pClassArray, const char *pchName, const char *pchValue, bool bIsInstanceData )
{
	CWebAPIValues *pClassEntry = pClassArray->AddChildObjectToArray();
	pClassEntry->SetChildStringValue( "name", pchName );
	pClassEntry->SetChildStringValue( "value", pchValue );
	if( bIsInstanceData )
		pClassEntry->SetChildBoolValue( "instance", true );
}

void AddClassEntry( CWebAPIValues *pClassArray, const char *pchName, int64 nValue, bool bIsInstanceData )
{
	AddClassEntry( pClassArray, pchName, CFmtStr( "%lld", nValue ), bIsInstanceData );
}

void AddClassEntry( CWebAPIValues *pClassArray, const char *pchName, uint64 ulValue, bool bIsInstanceData )
{
	AddClassEntry( pClassArray, pchName, CFmtStr( "%llu", ulValue ), bIsInstanceData );
}


void AddClassEntry( CWebAPIValues *pClassArray, const char *pchName, float fValue, bool bIsInstanceData )
{
	AddClassEntry( pClassArray, pchName, CFmtStr( "%f", fValue ), bIsInstanceData );
}

void AddAssetTag( CWebAPIValues *pTags, const char *pchInternalName, const char *pchLocalizedName, const char *pchCategory = "Misc", const char *pchCategoryName = NULL, const char *pchColor = NULL )
{
	CWebAPIValues *pTag = pTags->AddChildObjectToArray();
	if( *pchInternalName == '#' )
		pchInternalName++;
	pTag->SetChildStringValue( "internal_name", pchInternalName );
	pTag->SetChildStringValue( "name", pchLocalizedName && *pchLocalizedName ? pchLocalizedName : pchInternalName );
	pTag->SetChildStringValue( "category", pchCategory );
	if( pchColor )
		pTag->SetChildStringValue( "color", pchColor );
	pTag->SetChildStringValue( "category_name", pchCategoryName ? pchCategoryName : pchCategory );

}

//-----------------------------------------------------------------------------
// Purpose: Populates a webapivalues object with the user-facing info for an item
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BYieldingGetAssetInfoInternal( CEconItem *pItem, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider, bool bSupport )
{
	VPROF_BUDGET( "CEconContextBackpack::BYieldingGetAssetInfoInternal()", VPROF_BUDGETGROUP_STEAM );
	const CEconItemDefinition *pDef = GEconManager()->GetItemSchema()->GetItemDefinition( pItem->GetDefinitionIndex() );
	const CEconItemQualityDefinition *pQuality = GEconManager()->GetItemSchema()->GetQualityDefinition( pItem->GetQuality() );
	const CEconColorDefinition *pBackgroundColor = GEconManager()->GetItemSchema()->GetColorDefinitionByName( "web_item_background_color" );

	CWebAPIValues *pDescValues = pAsset->CreateChildArray( "descriptions", "description" );
	CWebAPIValues *pFraudWarnings = pAsset->CreateChildArray( "fraudwarnings", "fraudwarning" );

	// only provide an item ID for top level items
	if( pItem->GetItemID() != 0 )
		pAsset->CreateChildObject( "id" )->SetUInt64Value( pItem->GetItemID() );
	pAsset->CreateChildObject( "tradable" )->SetBoolValue( pItem->IsTradable() );
	
	if ( pBackgroundColor && pBackgroundColor->GetHexColor() && pBackgroundColor->GetHexColor()[0] )
		pAsset->SetChildStringValue( "background_color", pBackgroundColor->GetHexColor() + 1 );

	pAsset->CreateChildObject( "icon_url" )->SetStringValue( CreateGCItemURL( pItem, pDef->GetIconURLLarge() ) );
	// fraud warnings will be displayed in red below the item name, to warn the user about potential problems with the item
	if ( pItem->GetCustomName() )
	{
		char rgchRenameMsg[256];
		g_pVGuiLocalize->ConstructString( rgchRenameMsg, ARRAYSIZE(rgchRenameMsg), localizationProvider.Find( "Attrib_Renamed" ), 1, localizationProvider.Find( pDef->GetItemBaseName() ) );
		pFraudWarnings->AddChildObjectToArray()->SetStringValue( rgchRenameMsg );
	}

	// Generate our item description and copy the attributes to our native format.
	{
		VPROF_BUDGET( "GetUserInventory - Getting descriptions", VPROF_BUDGETGROUP_STEAM );
		CEconItemDescription ItemDesc;
		IEconItemDescription::YieldingFillOutEconItemDescription( &ItemDesc, &localizationProvider, pItem );

		const econ_item_description_line_t *pNameLine = ItemDesc.GetFirstLineWithMetaType( kDescLineFlag_Name ),
										   *pTypeLine = ItemDesc.GetFirstLineWithMetaType( kDescLineFlag_Type );

		pAsset->SetChildStringValue( "name", pNameLine ? pNameLine->sText.Get() : LOCCHAR("") );
		pAsset->SetChildStringValue( "type", pTypeLine ? pTypeLine->sText.Get() : LOCCHAR("") );

		ConvertEconItemDescAttributesToWebApiAttributes( ItemDesc, pDescValues );
	}

	if ( pQuality )
	{
		const char *pchQualityColor = pQuality->GetHexColor();
		if ( pchQualityColor && pchQualityColor[0] == '#' )
			pAsset->CreateChildObject( "name_color" )->SetStringValue( pchQualityColor + 1 );
	}

	// add actions (web links), for tf2 items we just have the tf2 wiki page
#ifdef TF_GC_DLL
	CWebAPIValues *pActions = pAsset->CreateChildArray( "actions", "action" );
	CWebAPIValues *pWikiAction = pActions->AddChildObjectToArray();
	pWikiAction->SetChildStringValue( "name", localizationProvider.Find( "ArmoryButton_Wiki" ) );
	pWikiAction->SetChildStringValue( "link", CFmtStr( "http://wiki.teamfortress.com/scripts/itemredirect.php?id=%d&lang=%s", pDef->GetDefinitionIndex(), GetLanguageICUName( localizationProvider.GetELang() ) ) );
#endif

	// add some tags
	CWebAPIValues *pTags = pAsset->CreateChildArray( "tags", "tag" );
	if( pQuality )
	{
		const char *pszQualityLocalizationString = EconQuality_GetLocalizationString( (EEconItemQuality)pQuality->GetDBValue() );
		if( pszQualityLocalizationString )
		{
			const char *pchQualityColor = pQuality->GetHexColor();
			if ( pchQualityColor && pchQualityColor[0] == '#' )
				pchQualityColor = pchQualityColor + 1;
			AddAssetTag( pTags, pQuality->GetName(), localizationProvider.Find( pszQualityLocalizationString ), "Quality", localizationProvider.Find( "#TF_Tag_Category_Quality") , pchQualityColor );
		}
	}

#ifdef TF_GC_DLL
	CTFItemDefinition *pTFDef = (CTFItemDefinition *)pDef;
	const CTFItemSchema *pSchema = (CTFItemSchema *)GEconManager()->GetItemSchema();
	if( pDef->GetEconTool() && 0 != Q_stricmp( pDef->GetItemClass(), "supply_crate" ) )
	{
		AddAssetTag( pTags, pDef->GetItemTypeName(), localizationProvider.Find( pDef->GetItemTypeName() ), "Type", localizationProvider.Find( "#TF_Tag_Category_Type" ) );
	}
	else if( pTFDef->GetDefaultLoadoutSlot() != -1 )
	{
		// wearables
		AddAssetTag( pTags, pSchema->GetLoadoutStrings()[ pTFDef->GetDefaultLoadoutSlot() ], 
			localizationProvider.Find( pSchema->GetLoadoutStringsForDisplay()[ pTFDef->GetDefaultLoadoutSlot() ] ), "Type", localizationProvider.Find( "#TF_Tag_Category_Type" ) );
	}
	else if( !Q_stricmp( pDef->GetItemClass(), "craft_item" ) )
	{
		AddAssetTag( pTags, "Craft Item", localizationProvider.Find( "#TF_CraftItem" ), "Type", localizationProvider.Find( "#TF_Tag_Category_Type" ) );
	}
	else if( !Q_stricmp( pDef->GetItemClass(), "supply_crate" ) )
	{
		AddAssetTag( pTags, "Supply Crate", localizationProvider.Find( "#TF_Tag_Crate" ), "Type", localizationProvider.Find( "#TF_Tag_Category_Type" ) );
	}

	for( int iClass = TF_FIRST_NORMAL_CLASS; iClass < TF_LAST_NORMAL_CLASS; iClass++ )
	{
		if( pTFDef->CanBeUsedByClass( iClass ) )
		{
			const char *pchClassName = pSchema->GetClassUsabilityStrings()[ iClass ];
			AddAssetTag( pTags, pchClassName, localizationProvider.Find( pchClassName ), "Class", localizationProvider.Find( "#TF_Tag_Category_Class" ) );
		}
	}
#endif

	// if this item contains another item, add that too
	pItem->BYieldingLoadInteriorItem();
	if( pItem->GetInteriorItem() )
	{
		CEconItem *pInteriorItem = pItem->GetInteriorItem();
		const CEconItemDefinition *pInteriorDef = GEconManager()->GetItemSchema()->GetItemDefinition( pInteriorItem->GetDefinitionIndex() );
		const CEconItemQualityDefinition *pInteriorQuality = GEconManager()->GetItemSchema()->GetQualityDefinition( pInteriorItem->GetQuality() );

		// FIXME: make ability to only generate name?
		CEconItemDescription InteriorItemDesc;
		IEconItemDescription::YieldingFillOutEconItemDescription( &InteriorItemDesc, &localizationProvider, pInteriorItem );

		const char *pchInteriorNameColor = NULL;
		if ( pInteriorQuality )
		{
			const char *pchQualityColor = pInteriorQuality->GetHexColor();
			if ( pchQualityColor && pchQualityColor[0] == '#' )
				pchInteriorNameColor = pchQualityColor + 1;
		}

		const econ_item_description_line_t *pItemNameLine = InteriorItemDesc.GetFirstLineWithMetaType( kDescLineFlag_Name );
		if ( pItemNameLine )
		{
			// FIXME: move new localization functions so this code can use them as well?
			locchar_t rgchContainedNameString[128];
			rgchContainedNameString[0] = '\n';
			g_pVGuiLocalize->ConstructString( rgchContainedNameString + 1, ARRAYSIZE(rgchContainedNameString) - 1, localizationProvider.Find( "#Attrib_ReferencedItem" ), 1, pItemNameLine->sText.Get() );

			AddAssetDescription( pDescValues, "attribute", rgchContainedNameString, pchInteriorNameColor );
		}

		if ( pInteriorDef->GetItemTypeName() )
		{
			const locchar_t *pchItemTypeName = localizationProvider.Find( pInteriorDef->GetItemTypeName() );
			if ( pchItemTypeName && pchItemTypeName[0] )
			{
				locchar_t *pchItemTypeFmt = localizationProvider.Find( "ItemTypeDesc" );
				locchar_t rgchItemType[128];

				g_pVGuiLocalize->ConstructString( rgchItemType, ARRAYSIZE( rgchItemType ), pchItemTypeFmt, 2, CFmtStr( "%d", pItem->GetItemLevel() ).Access(), pchItemTypeName );
				pAsset->CreateChildObject( "type" )->SetStringValue( rgchItemType );
				AddAssetDescription( pDescValues, "attribute", rgchItemType, NULL );
			}
		}

		// we are not doing attributes of the contained item, just listing that it contians something
		//ConvertEconItemViewAttributesToWebApiAttributes( ItemViewInterior, pDescValues );

	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Write out the class values for an item/definition combo
//-----------------------------------------------------------------------------
void CEconContextBackpack::WriteItemClassValuesToWebAPIValues( CWebAPIValues *pClass, CEconItem *pItem, const CEconItemDefinition *pDef, const bool bIsFreeAcount, const char *pchPrefix )
{
	VPROF_BUDGET( "CEconContextBackpack::WriteItemClassValuesToWebAPIValues()", VPROF_BUDGETGROUP_STEAM );
	CFmtStr fmtPrefix( "%s%%s", pchPrefix ? pchPrefix : "" );
	CFmtStr fmtPrefixAttr( "%s@%%s", pchPrefix ? pchPrefix : "" );

	AddClassEntry( pClass, CFmtStr( fmtPrefix, "def_index" ), pDef->GetDefinitionIndex() );
	if( pItem->GetQuality() != AE_UNIQUE )
		AddClassEntry( pClass, CFmtStr( fmtPrefix, "quality" ), pItem->GetQuality() );
	if( pDef->GetMinLevel() != pDef->GetMaxLevel() && pDef->GetMinLevel() != pItem->GetItemLevel() )
		AddClassEntry( pClass, CFmtStr( fmtPrefix, "level" ), pItem->GetItemLevel(), true );
	if( pItem->GetQuantity() != 1 )
		AddClassEntry( pClass, CFmtStr( fmtPrefix, "quantity" ), pItem->GetQuantity() );

	// make these flags show up in the class
	uint8 unFlags = pItem->GetFlags();
	if( !pItem->IsUsableInCrafting() )
		unFlags |= kEconItemFlag_CannotBeUsedInCrafting;
	if( !pItem->IsTradable() )
		unFlags |= kEconItemFlag_CannotTrade;
	if( bIsFreeAcount && !pItem->CheckFlags( kEconItemFlag_CanBeTradedByFreeAccounts ) )
		AddClassEntry( pClass, CFmtStr( fmtPrefix, "free_trade_restricted" ), 1, true );
	if( unFlags != 0 )
		AddClassEntry( pClass, CFmtStr( fmtPrefix, "flags" ), unFlags );

	// origin itself is always Instance data, but its side-effects may be represented in flags above
	if( pItem->GetOrigin() != kEconItemOrigin_Drop )
		AddClassEntry( pClass, CFmtStr( fmtPrefix, "origin" ), pItem->GetOrigin(), true );
	FOR_EACH_VEC( pItem->CustomAttributes(), nAttr )
	{
		const CEconItem::attribute_t & attr = pItem->CustomAttributes()[ nAttr ];
		const CEconItemAttributeDefinition *pAttrDefn = GEconManager()->GetItemSchema()->GetAttributeDefinition( attr.m_unDefinitionIndex );

		if( pAttrDefn->IsStoredAsFloat() )
		{
			AddClassEntry( pClass, CFmtStr( fmtPrefixAttr, pAttrDefn->GetDefinitionName() ), attr.m_value.asFloat, pAttrDefn->IsInstanceData() );
		}
		else if( pAttrDefn->IsStoredAsInteger() )
		{
			AddClassEntry( pClass, CFmtStr( fmtPrefixAttr, pAttrDefn->GetDefinitionName() ), attr.m_value.asUint32, pAttrDefn->IsInstanceData() );
		}

	}
	if( pItem->GetCustomName() )
		AddClassEntry( pClass, CFmtStr( fmtPrefix, "custom_name" ), pItem->GetCustomName(), true );
	if( pItem->GetCustomDesc() )
		AddClassEntry( pClass, CFmtStr( fmtPrefix, "custom_desc" ), pItem->GetCustomDesc(), true );
}


//-----------------------------------------------------------------------------
// Purpose: Converts the attribute list from an EconItemView to the expected return api values from GetUserInventory
//-----------------------------------------------------------------------------
void CEconContextBackpack::ConvertEconItemDescAttributesToWebApiAttributes( const CEconItemDescription& pEconItemDesc, CWebAPIValues *pDescValues )
{
	VPROF_BUDGET( "CEconContextBackpack::ConvertEconItemDescAttributesToWebApiAttributes()", VPROF_BUDGETGROUP_STEAM );
	for ( unsigned int i = 0; i < pEconItemDesc.GetLineCount(); i++ )
	{
		const econ_item_description_line_t& line = pEconItemDesc.GetLine(i);

		// Skip the name/title lines which we'll handle elsewhere.
		if ( line.unMetaType & (kDescLineFlag_Name | kDescLineFlag_Type) )
			continue;

		const char *pchColor = GetHexColorForAttribColor( line.eColor );

		// handle new and old color formats (strip off leading '#' if present)
		if ( pchColor && pchColor[0] == '#' )
			pchColor++;

		// let the display decide the best color for "neutral" attributes
		if ( line.eColor == ATTRIB_COL_NEUTRAL )
			pchColor = NULL;
			
		AddAssetDescription( pDescValues, "attribute", line.sText.Get(), pchColor );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Fetches exportable assets for the user
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BYieldingGetExportedAssets( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets )
{
	CGCSharedObjectTypeCache *pTypeCache =  pSOCache->GetTypeCache( CEconItem::k_nTypeID );

	for( uint32 unItem = 0; pTypeCache && unItem < pTypeCache->GetCount(); unItem++ )
	{
		const CEconItem *pItem = (const CEconItem *)pTypeCache->GetObject( unItem );

		CEconItemDefinition *pDefn = GEconManager()->GetItemSchema()->GetItemDefinition( pItem->GetDefinitionIndex() );

		// imported items aren't exported
		if( pDefn->IsImported() )
			continue;

		// tools aren't exported
		if( pDefn->GetEconTool() )
			continue;

		// wrapped gifts aren't exported
		if( pItem->GetInteriorItem() )
			continue;

		CWebAPIValues *pValueItem = pAssets->AddChildObjectToArray();

		// let the item add itself to the output
		pItem->ExportToAPI( pValueItem );
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Fetches the user's backpack history
//-----------------------------------------------------------------------------
bool CEconContextBackpack::GetUserHistory( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, RTime32 rtStart, RTime32 rtEnd )
{
	CSQLAccess sqlAccess;

	static const char *pchQuery = "SELECT ItemID, timestamp, action, serverip, serverport, data, Item.defindex "
		"FROM ItemAudit, Item "
		"WHERE ItemAudit.ItemID = Item.ID AND ItemAudit.OwnerID = ? AND ItemAudit.timestamp > ? AND ItemAudit.timestamp <= ? "
		"ORDER BY TimeStamp DESC" ;

	// read the audit records
	sqlAccess.AddBindParam( steamIDPlayer.GetAccountID() );
	sqlAccess.AddBindParam( rtStart );
	sqlAccess.AddBindParam( rtEnd );
	if( !sqlAccess.BYieldingExecute( "GetAccountHistory", pchQuery ) )
	{
		VERIFY_PARAM_MSG( false, CFmtStr( "GetAccountHistory couldn't read audit history for %s", steamIDPlayer.Render() ) );
	}

	// put the audit records in the results
	CWebAPIValues *pTransactions = pRoot->CreateChildArray( "transactions", "transaction" );
	CWebAPIValues *pTransaction = NULL;
	CWebAPIValues *pAuditRecords = NULL;
	CWebAPIValues *pTxnActionNode = NULL;
	CWebAPIValues *pTxnCommands = NULL;
	KeyValuesAD pkvUndoArguments( "arguments" );
	KeyValuesAD pkvRollbackArguments( "arguments" );

	RTime32 unLastTime = 0;
	EItemAction eLastAction = k_EItemActionInvalid;
	uint32 unLastData = 0;
	bool bCanUndoTxn = true;

	CUtlMap<uint64, CUtlVector< EItemAction > *> mapCountForItem;
	mapCountForItem.SetLessFunc( DefLessFunc( uint64 ) );

	FOR_EACH_SQL_RESULT( sqlAccess, 0, sqlRecord )
	{
		uint64 itemID;
		uint32 timestamp;
		uint8 action;
		uint32 serverip;
		uint16 serverPort;
		uint32 data;
		uint16 defIndex;
		VERIFY_PARAM_MSG( sqlRecord.BGetUint64Value( 0, &itemID ), "Unable to read item ID from SQL" );
		VERIFY_PARAM_MSG( sqlRecord.BGetUint32Value( 1, &timestamp ), "Unable to read timestamp from SQL" );
		VERIFY_PARAM_MSG( sqlRecord.BGetUint8Value( 2, &action ), "Unable to read action from SQL" );
		VERIFY_PARAM_MSG( sqlRecord.BGetUint32Value( 3, &serverip ), "Unable to read serverip from SQL" );
		VERIFY_PARAM_MSG( sqlRecord.BGetUint16Value( 4, &serverPort ), "Unable to read serverPort from SQL" );
		VERIFY_PARAM_MSG( sqlRecord.BGetUint32Value( 5, &data ), "Unable to read data from SQL" );
		VERIFY_PARAM_MSG( sqlRecord.BGetUint16Value( 6, &defIndex ), "Unable to read defIndex from SQL" );

		CUtlVector< EItemAction > *pActions;
		int nItemIdIndex = mapCountForItem.Find( itemID );
		if( mapCountForItem.IsValidIndex( nItemIdIndex ) )
		{
			pActions = mapCountForItem[nItemIdIndex];
		}
		else
		{
			pActions = new CUtlVector<EItemAction>();
			nItemIdIndex = mapCountForItem.Insert( itemID, pActions );
		}
		pActions->AddToTail( (EItemAction)action );

		if( !pTransaction || unLastTime != timestamp || !BIsActionConnected( eLastAction, unLastData, (EItemAction)action, data ) )
		{
			// if there was a previous transaction, add Undo as appropriate
			if( pTxnCommands )
			{
				if( bCanUndoTxn )
					AddCommand( pTxnCommands, "Undo", pkvUndoArguments );
				AddCommand( pTxnCommands, "Rollback", pkvRollbackArguments );// every txn can rollback
			}
			bCanUndoTxn = true; // assume we can until we find out we can't
			pkvUndoArguments->Clear();

			pTransaction = pTransactions->AddChildObjectToArray();
			pAuditRecords = pTransaction->CreateChildArray( "records", "record" );
			pTxnCommands = pTransaction->CreateChildArray( "commands", "command" );
			pTransaction->CreateChildObject( "timestamp" )->SetUInt32Value( timestamp );
			eLastAction = (EItemAction)action;
			unLastTime = timestamp;
			unLastData = data;
			pkvUndoArguments->SetInt( "timestamp", timestamp );
			pkvRollbackArguments->SetInt( "timestamp", timestamp );

			CFmtStr sDataDesc;
			CSteamID steamIDData;
			YieldingGetActionDataDesc( sDataDesc, steamIDData, data, (EItemAction)action );
			pTxnActionNode = pTransaction->CreateChildObject( "action" );
			CFmtStr sAction = PchFriendlyNameFromEItemAction( (EItemAction)action );
			if( sDataDesc.Length() > 0 )
			{
				sAction.AppendFormat( ": %s", sDataDesc.Access() );
			}
			pTxnActionNode->SetStringValue( sAction );
			if( steamIDData.IsValid() )
			{
				pTransaction->CreateChildObject( "action_steamid" )->SetUInt64Value( steamIDData.ConvertToUint64() );
			}

		}

		const CEconItemDefinition *pItemDef = GEconManager()->GetItemSchema()->GetItemDefinition( defIndex );

		CWebAPIValues *pRecord = pAuditRecords->AddChildObjectToArray();
		pRecord->CreateChildObject( "action" )->SetStringValue( PchFriendlyNameFromEItemAction( (EItemAction)action ) );
		pRecord->CreateChildObject( "id" )->SetUInt64Value( itemID );
		pRecord->CreateChildObject( "name" )->SetStringValue( pItemDef ? GGCGameBase()->LocalizeToken( pItemDef->GetItemBaseName(), k_Lang_English ) : "UNKNOWN TYPE" );
		pRecord->CreateChildObject( "icon_url" )->SetStringValue( pItemDef ? pItemDef->GetIconURLSmall() : ""  );
		pRecord->CreateChildObject( "has_details" )->SetInt32Value( 1 ); // all items have details

		KeyValues *pkvActions = pkvUndoArguments->FindKey( "actions", true );
		KeyValues *pkvNewAction = pkvActions->CreateNewKey();
		pkvNewAction->SetInt( "action", action );
		pkvNewAction->SetUint64( "id", itemID );

		if( BIsActionCreative( (EItemAction)action ) )
		{
			pRecord->CreateChildObject( "prefix" )->SetStringValue( "Add" );
			pRecord->CreateChildObject( "color" )->SetStringValue( k_AssetColorGreen );
		}
		else if( BIsActionDestructive( (EItemAction)action ) )
		{
			pRecord->CreateChildObject( "prefix" )->SetStringValue( "Remove" );
			pRecord->CreateChildObject( "color" )->SetStringValue( k_AssetColorRed );
		}
		else if( BIsActionQuantityChange( (EItemAction)action ) )
		{
			pRecord->CreateChildObject( "prefix" )->SetStringValue( "Modify" );
		}

		// some kinds of transactions have a preference about which type shows up in the txn
		bool bReplaceTxnAction = false;
		switch( eLastAction )
		{
		case k_EItemActionAwardGift_Giver:
			bReplaceTxnAction = action == k_EItemActionUseItem;
			break;

		case k_EItemActionUnpackItemBundle:
		case k_EItemActionCreateItemFromBundle:
		case k_EItemActionAwardStorePromotionItem:
			bReplaceTxnAction = action == k_EItemActionPurchase;
			break;
		}

		if( bReplaceTxnAction )
		{
			eLastAction = (EItemAction)action;
			unLastData = data;

			CFmtStr sDataDesc;
			CSteamID steamIDData;
			YieldingGetActionDataDesc( sDataDesc, steamIDData, data, (EItemAction)action );
			CFmtStr sAction = PchFriendlyNameFromEItemAction( (EItemAction)action );
			if( sDataDesc.Length() > 0 )
			{
				sAction.AppendFormat( ": %s", sDataDesc.Access() );
			}
			pTxnActionNode->SetStringValue( sAction );
			if( steamIDData.IsValid() )
			{
				pTransaction->CreateChildObject( "action_steamid" )->SetUInt64Value( steamIDData.ConvertToUint64() );
			}
		}

		bool bCanUndo = false;
		switch( pActions->Count() )
		{
			// usually you can only undo the last action for an item
		case 1:
			bCanUndo = true;
			break;

			// the special case is when you have exactly a purchase and unpack for a
			// bundle item. These both happen at the same time, so if you can't undo 
			// in this case you can't undo bundle purchases at all
		case 2: 
			// can't really depend on the order here because the time is the same on both of them
			bCanUndo = 
				pActions->Element(0) == k_EItemActionUnpackItemBundle && pActions->Element(1) == k_EItemActionPurchase
				|| pActions->Element(1) == k_EItemActionUnpackItemBundle && pActions->Element(0) == k_EItemActionPurchase;
			break;
		}

		bCanUndoTxn = bCanUndo && bCanUndoTxn;
	}

	// if there was a final transaction, add Undo as appropriate
	if( pTxnCommands )
	{
		if( bCanUndoTxn )
			AddCommand( pTxnCommands, "Undo", pkvUndoArguments );
		AddCommand( pTxnCommands, "Rollback", pkvRollbackArguments );// every txn can rollback
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Backpack context command handler.
//-----------------------------------------------------------------------------
bool CEconContextBackpack::HandleCommand( const char* pchCommand, CEconSharedObjectCache *pSOCache, CHTTPRequest *pHTTPRequest, CFmtStr& sError )
{
	uint32 unActorID = pHTTPRequest->GetPOSTParamUInt32( "actorid", 0 );

	bool bSuccess = false;

	if ( !Q_stricmp( pchCommand, "Reload" ) )
	{
		bSuccess = BYieldingBackpackReload( sError, pSOCache );
	}
	else if ( !Q_stricmp( pchCommand, "Delete All") )
	{
		bSuccess = BYieldingBackpackDeleteAll( sError, pSOCache, unActorID, pHTTPRequest );
	}
	else if ( !Q_stricmp( pchCommand, "Add Item") )
	{
		bSuccess = BYieldingBackpackAddItem( sError, pSOCache, unActorID, pHTTPRequest );
	}
	else if ( !Q_stricmp( pchCommand, "Delete Item" ) )
	{
		bSuccess = BYieldingBackpackDeleteItem( sError, pSOCache, unActorID, pHTTPRequest );
	}
	else if ( !Q_stricmp( pchCommand, "Add Test Assets" ) )
	{
		if( GGCHost()->GetUniverse() != k_EUniversePublic )
		{
			bSuccess = BYieldingBackpackAddTestAssets( sError, pSOCache, unActorID, pHTTPRequest );
		}
	}

	return bSuccess;
}


//-----------------------------------------------------------------------------
// Purpose: Returns true if two item audit actions are part of the same
//			transaction.
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BIsActionConnected( EItemAction eLastAction, uint32 unLastData, EItemAction eCurrentAction, uint32 unData )
{
	bool bActionsConnected = false;
	bool bCompareData = true;
	switch( eLastAction )
	{
	case k_EItemActionCraftDestroy:
	case k_EItemActionCraftCreate:
		bActionsConnected = eCurrentAction == k_EItemActionCraftDestroy || eCurrentAction == k_EItemActionCraftCreate;
		break;

	case k_EItemActionSupportDelete:
		bActionsConnected = eCurrentAction == k_EItemActionSupportDelete;
		break;

	case k_EItemActionUnpurchase:
		bActionsConnected = eCurrentAction == k_EItemActionUnpurchase;
		break;

	case k_EItemActionConvertItem:
		bActionsConnected = eCurrentAction == k_EItemActionConvertItem;
		break;

	case k_EItemActionLimitExceeded:
		bActionsConnected = eCurrentAction == k_EItemActionLimitExceeded;
		break;

	case k_EItemActionSupportCreatedByUndo:
	case k_EItemActionSupportDeletedByUndo:
	case k_EItemActionSupportQuantityChangedByUndo:
		bActionsConnected = eCurrentAction == k_EItemActionSupportCreatedByUndo || eCurrentAction == k_EItemActionSupportDeletedByUndo || eCurrentAction == k_EItemActionSupportQuantityChangedByUndo;
		bCompareData = eCurrentAction != k_EItemActionSupportQuantityChangedByUndo && eLastAction != k_EItemActionSupportQuantityChangedByUndo;
		break;

	case k_EItemActionNameChanged_Add:
	case k_EItemActionNameChanged_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionNameChanged_Add || eCurrentAction == k_EItemActionNameChanged_Remove;
		break;

	case k_EItemActionUnlockCrate_Add:
	case k_EItemActionUnlockCrate_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionUnlockCrate_Add || eCurrentAction == k_EItemActionUnlockCrate_Remove;
		break;

	case k_EItemActionPaintItem_Add:
	case k_EItemActionPaintItem_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionPaintItem_Add || eCurrentAction == k_EItemActionPaintItem_Remove;
		break;

	case k_EItemActionAddItemToSocket_Add:
	case k_EItemActionAddItemToSocket_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionAddItemToSocket_Add || eCurrentAction == k_EItemActionAddItemToSocket_Remove;
		break;

	case k_EItemActionAddSocketToItem_Add:
	case k_EItemActionAddSocketToItem_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionAddSocketToItem_Add || eCurrentAction == k_EItemActionAddSocketToItem_Remove;
		break;

	case k_EItemActionRemoveSocketItem_Add:
	case k_EItemActionRemoveSocketItem_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionRemoveSocketItem_Add || eCurrentAction == k_EItemActionRemoveSocketItem_Remove;
		break;

	case k_EItemActionCustomizeItemTexture_Add:
	case k_EItemActionCustomizeItemTexture_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionCustomizeItemTexture_Add || eCurrentAction == k_EItemActionCustomizeItemTexture_Remove;
		break;

	case k_EItemActionItemTraded_Add:
	case k_EItemActionItemTraded_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionItemTraded_Add || eCurrentAction == k_EItemActionItemTraded_Remove;
		break;

	case k_EItemActionSupportRename_Add:
	case k_EItemActionSupportRename_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionSupportRename_Add || eCurrentAction == k_EItemActionSupportRename_Remove;
		break;

	case k_EItemActionSupportDescribe_Add:
	case k_EItemActionSupportDescribe_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionSupportDescribe_Add || eCurrentAction == k_EItemActionSupportDescribe_Remove;
		break;

	case k_EItemActionPeriodicScoreReward_Add:
	case k_EItemActionPeriodicScoreReward_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionPeriodicScoreReward_Add || eCurrentAction == k_EItemActionPeriodicScoreReward_Remove;
		break;

	case k_EItemActionUseItem:
		bActionsConnected = eCurrentAction == k_EItemActionUseItem || eCurrentAction == k_EItemActionAwardGift_Giver || eCurrentAction == k_EItemActionEarnedItem || eCurrentAction == k_EItemActionQuantityChanged;;
		bCompareData = false;
		break;

	case k_EItemActionAwardGift_Giver:
		bActionsConnected = eCurrentAction == k_EItemActionUseItem || eCurrentAction == k_EItemActionAwardGift_Giver;
		bCompareData = false;
		break;

	case k_EItemActionEarnedItem:
		bActionsConnected = eCurrentAction == k_EItemActionEarnedItem || eCurrentAction == k_EItemActionUseItem || eCurrentAction == k_EItemActionQuantityChanged;
		break;

	case k_EItemActionPurchase:
	case k_EItemActionUnpackItemBundle:
	case k_EItemActionCreateItemFromBundle:
	case k_EItemActionAwardStorePromotionItem:
		bActionsConnected = eCurrentAction == k_EItemActionPurchase || eCurrentAction == k_EItemActionUnpackItemBundle || eCurrentAction == k_EItemActionCreateItemFromBundle || eCurrentAction == k_EItemActionAwardStorePromotionItem;
		bCompareData = false;
		break;

	case k_EItemActionRemoveItemName_Remove:
	case k_EItemActionRemoveItemName_Add:
		bActionsConnected = eCurrentAction == k_EItemActionRemoveItemName_Remove || eCurrentAction == k_EItemActionRemoveItemName_Add;
		break;

	case k_EItemActionRemoveItemPaint_Remove:
	case k_EItemActionRemoveItemPaint_Add:
		bActionsConnected = eCurrentAction == k_EItemActionRemoveItemPaint_Remove || eCurrentAction == k_EItemActionRemoveItemPaint_Add;
		break;

	case k_EItemActionGiftWrap_Add:
	case k_EItemActionGiftWrap_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionGiftWrap_Remove || eCurrentAction == k_EItemActionGiftWrap_Add;
		break;

	case k_EItemActionGiftDelivery_Add:
	case k_EItemActionGiftDelivery_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionGiftDelivery_Remove || eCurrentAction == k_EItemActionGiftDelivery_Add;
		break;

	case k_EItemActionGiftUnwrap_Add:
	case k_EItemActionGiftUnwrap_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionGiftUnwrap_Remove || eCurrentAction == k_EItemActionGiftUnwrap_Add;
		break;

	case k_EItemActionPackageItem:
		bActionsConnected = eCurrentAction == k_EItemActionPackageItem && ( unLastData & 0xFFFF0000 ) == ( unData & 0xFFFF0000 );
		bCompareData = false;
		break;

	case k_EItemActionPackageItem_Revoked:
		bActionsConnected = eCurrentAction == k_EItemActionPackageItem_Revoked && ( unLastData & 0xFFFF0000 ) == ( unData & 0xFFFF0000 );
		bCompareData = false;
		break;

	case k_EItemActionCafeOrSchoolItem_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionCafeOrSchoolItem_Remove;
		break;

	case k_EItemActionVACBanned_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionVACBanned_Remove;
		break;

	case k_EItemActionManualCreate:
		bActionsConnected = eCurrentAction == k_EItemActionManualCreate;
		break;

	case k_EItemActionAwardThirdPartyPromo:
	case k_EItemActionUpgradeThirdPartyPromo:
		bActionsConnected = eCurrentAction == k_EItemActionAwardThirdPartyPromo ||  eCurrentAction == k_EItemActionUpgradeThirdPartyPromo;
		break;

	case k_EItemActionTradeRollback_Add:
	case k_EItemActionTradeRollback_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionTradeRollback_Add || eCurrentAction == k_EItemActionTradeRollback_Remove;
		break;

	case k_EItemActionRemoveItemCraftIndex_Add:
	case k_EItemActionRemoveItemCraftIndex_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionRemoveItemCraftIndex_Add || eCurrentAction == k_EItemActionRemoveItemCraftIndex_Remove;
		break;

	case k_EItemActionRemoveItemMakersMark_Add:
	case k_EItemActionRemoveItemMakersMark_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionRemoveItemMakersMark_Add || eCurrentAction == k_EItemActionRemoveItemMakersMark_Remove;
		break;

	case k_EItemActionCDKeyGrant:
		bActionsConnected = eCurrentAction == k_EItemActionCDKeyGrant;
		bCompareData = false;
		break;

	case k_EItemActionCDKeyRevoke:
		bActionsConnected = eCurrentAction == k_EItemActionCDKeyRevoke;
		bCompareData = false;
		break;

	case k_EItemActionWeddingRing_Add:
	case k_EItemActionWeddingRing_Remove:
		bActionsConnected = eCurrentAction == k_EItemActionWeddingRing_Add || eCurrentAction == k_EItemActionWeddingRing_Remove;
		break;

	case k_EItemActionEconSetUnowned:
	case k_EItemActionEconSetOwned:
		bActionsConnected = eCurrentAction == k_EItemActionEconSetUnowned || eCurrentAction == k_EItemActionEconSetOwned;
		break;

	case k_EItemActionCollectItem_CollectedItem:
	case k_EItemActionCollectItem_UpdateCollection:
	case k_EItemActionCollectItem_RemoveCollection:
	case k_EItemActionCollectItem_RedeemReward:
		bActionsConnected = eCurrentAction == k_EItemActionCollectItem_CollectedItem || 
						    eCurrentAction == k_EItemActionCollectItem_UpdateCollection || 
							eCurrentAction == k_EItemActionCollectItem_RemoveCollection ||
							eCurrentAction == k_EItemActionCollectItem_RedeemReward;
		break;
	}

	if( bCompareData )
	{
		return bActionsConnected && unLastData == unData;
	}
	else
	{
		return bActionsConnected;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Runs the reload cache command
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BYieldingBackpackReload( CFmtStr & sError, CGCSharedObjectCache *pSOCache )
{
	m_pGCEcon->YieldingReloadCache( pSOCache );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Runs the delete all command
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BYieldingBackpackDeleteAll( CFmtStr & sError, CGCSharedObjectCache *pSOCache, uint32 unActorID, CHTTPRequest *pHTTPRequest )
{
	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconItem::k_nTypeID );
	if( !pTypeCache )
	{
		// no items to delete
		return true;
	}

	bool bDeletePurchased = pHTTPRequest->GetPOSTParamBool( "Delete_Purchased_Items", false );

	// "delete" the items by changing all their owners 
	CSQLAccess sqlAccess;
	CSharedObjectTransaction soTransaction( sqlAccess, "Delete All" );

	uint32 unDeleteCount = 0;
	for( uint32 unIndex = 0; unIndex < pTypeCache->GetCount(); unIndex++ )
	{
		CEconItem *pItem = (CEconItem *)pTypeCache->GetObject( unIndex );
		if ( !bDeletePurchased && ( pItem->GetOrigin() == kEconItemOrigin_Purchased || pItem->GetOrigin() == kEconItemOrigin_StorePromotion || pItem->GetOrigin() == kEconItemOrigin_Achievement ) )
			continue;

		// add the delete to the list
		soTransaction.BRemoveObject( pSOCache, pItem );
		YieldingAddAuditRecord( &sqlAccess, pItem, pSOCache->GetOwner().GetAccountID(), k_EItemActionSupportDelete, unActorID );
		unDeleteCount++;
	}

	if( !unDeleteCount )
	{
		soTransaction.Rollback();
		return true;
	}

	if ( !soTransaction.BYieldingCommit() )
	{
		sError.sprintf( "Unable to delete objects for %s", pSOCache->GetOwner().Render() );
		return false;
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Runs the add item command
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BYieldingBackpackAddItem( CFmtStr & sError, CGCSharedObjectCache *pSOCache, uint32 unActorID, CHTTPRequest *pHTTPRequest )
{
	const char *pchDefnName = pHTTPRequest->GetPOSTParamString( "Item_Type", "" );
	const CEconItemDefinition *pDefn = GEconManager()->GetItemSchema()->GetItemDefinitionByName( pchDefnName );
	if( !pDefn )
	{
		sError.sprintf( "Unable to find item type %s", pchDefnName );
		return false;
	}

	bool bNoTrade = pHTTPRequest->GetPOSTParamBool( "Not_Tradable", false );
	bool bNoCraft = pHTTPRequest->GetPOSTParamBool( "Not_Usable_In_Crafting", false );
	uint32 unLevel = pHTTPRequest->GetPOSTParamUInt32( "Level", 0 );
	uint32 unParticle = pHTTPRequest->GetPOSTParamUInt32( "Particle_Effect", 0 );

	const char *pchQuality = pHTTPRequest->GetPOSTParamString( "Quality", "Any" );
	uint8 nQuality = k_unItemQuality_Any;
	if( 0 != Q_stricmp( pchQuality, "Any" ) )
	{
		if ( !GEconManager()->GetItemSchema()->BGetItemQualityFromName( pchQuality, &nQuality ) )
		{
			sError.sprintf( "Unknown Quality %s", pchQuality );
			return false;
		}
	}

	// make the item
	CEconItem *pItem = GEconManager()->GetItemFactory().CreateSpecificItem( pSOCache, pDefn->GetDefinitionIndex() );
	if( !pItem )
	{
		sError.sprintf( "Could not create item of type %d", pDefn->GetDefinitionIndex() );
		return false;
	}

	// record that this item came from the support tool
	pItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_SUPPORT ) );
	pItem->SetOrigin( kEconItemOrigin_SupportGranted );

	// maybe set the quality and level
	if( nQuality != k_unItemQuality_Any )
	{
		pItem->SetQuality( nQuality );
	}
	if( unLevel != 0 )
	{
		pItem->SetItemLevel( unLevel );
	}
	if( unParticle != 0 )
	{
		const CEconItemAttributeDefinition *pAttr = GEconManager()->GetItemSchema()->GetAttributeDefinitionByName( "attach particle effect" );
		Assert( pAttr );
		if( pAttr )
			pItem->AddOrSetCustomAttribute( pAttr->GetDefinitionIndex(), unParticle );
	}

	// set the requested flags
	uint32 unFlags = 0;
	if( bNoTrade )
		unFlags |= kEconItemFlag_CannotTrade;
	if( bNoCraft )
		unFlags |= kEconItemFlag_CannotBeUsedInCrafting;
	pItem->SetFlags( unFlags );

	// add it to the DB
	if( !YieldingAddItemToDatabase( pItem, pSOCache->GetOwner(), k_EItemActionManualCreate, unActorID ) )
	{
		delete pItem;
		sError.sprintf( "Could not add item of type %s to the database", pchDefnName );
		return false;
	}

	ADDOBJECT( pSOCache, pItem );

	CEconUserSession *pSession = GGCGameBase()->YieldingGetLockedEconUserSession( pSOCache->GetOwner() );
	if( pSession )
	{
		// update the expiration time
		pSession->YieldingExpireItems();
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Runs the delete item command
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BYieldingBackpackDeleteItem( CFmtStr & sError, CGCSharedObjectCache *pBaseSOCache, uint32 unActorID, CHTTPRequest *pHTTPRequest )
{
	CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache *)pBaseSOCache;

	uint64 ulItemID = pHTTPRequest->GetPOSTParamUInt64( "assetid", 0 );
	if( !ulItemID )
	{
		sError = "Missing asset ID";
		return false;
	}

	CEconItem *pItem = pSOCache->FindItem( ulItemID );
	if( !pItem )
	{
		sError.sprintf( "%s does not appear to own item %llu", pSOCache->GetOwner().Render(), ulItemID );
		return false;
	}

	// "delete" the item by changing its owner
	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "CEconJobAssetCommand_Delete" );
	pItem->BYieldingAddRemoveToTransaction( sqlAccess );
	YieldingAddAuditRecord( &sqlAccess, pItem, pSOCache->GetOwner().GetAccountID(), k_EItemActionSupportDelete, unActorID );
	pSOCache->BDestroyObject( *pItem, false );

	if( !sqlAccess.BCommitTransaction() )
	{
		sError = "Unable to write deletion to the database";
		return false;
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Adds some random items to the user
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BYieldingBackpackAddTestAssets( CFmtStr & sError, CGCSharedObjectCache *pBaseSOCache, uint32 unActorID, CHTTPRequest *pHTTPRequest )
{
	const CEconLootListDefinition *pLL = GEconManager()->GetItemSchema()->GetLootListByName( "test_random_item_drops" );
	if ( !pLL )
	{
		sError = "Unable to find loot list";
		return false;
	}

	CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache *)pBaseSOCache;

	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "AddTestAssets" );

	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconItem::k_nTypeID, true );
	const uint32 unMaxItems = pSOCache->GetNumBackpackSlots();
	uint32 unCurrentItems = pTypeCache->GetCount();

	CUtlVector< CEconItem * > vecItems;

	for(uint32 i=0; i<10 && unCurrentItems < unMaxItems; i++ )
	{
		CEconItem *pItem = pLL->GenerateSingleRollSingleItem( pSOCache->GetGameAccount() );
		if ( pItem->BYieldingAddInsertToTransaction( sqlAccess ) == false )
		{
			break;
		}
		unCurrentItems++;
		vecItems.AddToTail( pItem );
		YieldingAddAuditRecord( &sqlAccess, pItem, pSOCache->GetOwner().GetAccountID(), k_EItemActionManualCreate, unActorID );
	}

	if( !vecItems.Count() )
	{
		sqlAccess.RollbackTransaction();
		sError = "Failed to create any items";
		return false;
	}

	if( !sqlAccess.BCommitTransaction() )
	{
		vecItems.PurgeAndDeleteElements();
		sError = "Unable to write deletion to the database";
		return false;
	}
	else
	{
		FOR_EACH_VEC( vecItems, nItem )
		{
			pSOCache->AddObject( vecItems[ nItem ] );
		}
		return true;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Gets the list of operations that will actually be performed for
//			a history command. This list is returned to the support tool.
//-----------------------------------------------------------------------------
bool CEconContextBackpack::GetHistoryCommandDetails( const CSteamID & steamIDPlayer, const char *pchCommand, KeyValues *pkvArguments, CWebAPIValues *pRoot )
{
	if( !Q_stricmp( "undo", pchCommand ) )
	{
		return BYieldingGetUndoDetails( steamIDPlayer, pkvArguments, pRoot );
	}
	else if( !Q_stricmp( "rollback", pchCommand ) )
	{
		return BYieldingGetRollbackDetails( steamIDPlayer, pkvArguments, pRoot );
	}
	else
	{
		VERIFY_PARAM_MSG( false, CFmtStr( "Unknown command %s", pchCommand ) );
		return false;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Gets command details for the undo command
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BYieldingGetUndoDetails( const CSteamID & steamIDPlayer, KeyValues *pkvArguments, CWebAPIValues *pRoot )
{
	CSQLAccess sqlAccess;

	static const char *pchQuery = "SELECT timestamp, action, ownerID, data "
		"FROM ItemAudit "
		"WHERE ItemAudit.ItemID = ? "
		"ORDER BY timestamp ";

	KeyValues *pkvActions = pkvArguments->FindKey( "actions", false );
	VERIFY_PARAM( pkvActions );

	RTime32 unTimestamp = pkvArguments->GetInt( "timestamp", 0 );
	VERIFY_PARAM( unTimestamp );

	CWebAPIValues *pActions = pRoot->CreateChildArray( "actions", "action" );

	FOR_EACH_TRUE_SUBKEY( pkvActions, pkvAction )
	{
		uint64 ulItemID = pkvAction->GetUint64( "id", 0 );
		VERIFY_PARAM( ulItemID != 0 );
		EItemAction eAction =  (EItemAction)pkvAction->GetInt( "action", k_EItemActionInvalid );
		VERIFY_PARAM( eAction != k_EItemActionInvalid );

		// see if we even support undo for this kind of action
		VERIFY_PARAM_MSG( BCanUndoAction( eAction ), CFmtStr( "UndoItemAction can't undo actions of type %s", PchNameFromEItemAction( eAction ) ) );

		// read all the records for this item ID. There are probably only a few
		sqlAccess.AddBindParam( ulItemID );
		CUtlVector< CSchItemAudit > vecAudit;
		VERIFY_PARAM_MSG( sqlAccess.BYieldingReadRecordsWithQuery( &vecAudit, pchQuery, CSET_4_COL( CSchItemAudit, k_iField_RTime32Stamp, k_iField_eAction, k_iField_unOwnerID, k_iField_unData ) ),
			CFmtStr( "BYieldingGetUndoDetails couldn't read audit history for %llu", ulItemID ) );

		// see which event this is within the list
		int nUndoEvent = -1;
		FOR_EACH_VEC( vecAudit, nEvent )
		{
			if( vecAudit[nEvent].m_eAction == eAction && vecAudit[nEvent].m_RTime32Stamp == unTimestamp )
			{
				nUndoEvent = nEvent;
			}
		}

		// we can't rollback events we can't find
		VERIFY_PARAM_MSG( nUndoEvent != -1, CFmtStr( "UndoItemAction can't find action to undo %llu, %u, %s", ulItemID, unTimestamp, PchNameFromEItemAction( eAction ) ) );

		// we can't rollback events unless they are the last one for the item
		VERIFY_PARAM_MSG( nUndoEvent == vecAudit.Count()-1, CFmtStr( "UndoItemAction can't undo %llu, %u, %s because it is not the last event", ulItemID, unTimestamp, PchNameFromEItemAction( eAction ) ) );

		// find the item's type
		static const CColumnSet csetItem = CSET_2_COL( CSchItem, k_iField_unDefIndex, k_iField_unOrigin );
		CSchItem schItem;
		schItem.m_ulID = ulItemID;
		VERIFY_PARAM_MSG( sqlAccess.BYieldingReadRecordWithWhereColumns( &schItem, csetItem, CSET_1_COL( CSchItem, k_iField_ulID ) ),
			CFmtStr( "Unable to find asset %llu", ulItemID ) );
		const CEconItemDefinition *pDefn = GEconManager()->GetItemSchema()->GetItemDefinition( schItem.m_unDefIndex );
		VERIFY_PARAM( pDefn );

		// looks good. pack up the details we'll display to the user
		CWebAPIValues *pAction = pActions->AddChildObjectToArray();
		pAction->CreateChildObject( "id" )->SetUInt64Value( ulItemID );
		pAction->CreateChildObject( "icon_url" )->SetStringValue( pDefn->GetIconURLSmall() );
		pAction->CreateChildObject( "name" )->SetStringValue( GGCGameBase()->LocalizeToken( pDefn->GetItemBaseName(), k_Lang_English ) );
		pAction->CreateChildObject( "note" )->SetStringValue( PchNameFromeEconItemOrigin( (eEconItemOrigin) schItem.m_unOrigin ) );

		if( BIsActionCreative( eAction ) )
		{
			pAction->CreateChildObject( "command" )->SetStringValue( "Delete" );
		}
		else if( BIsActionDestructive( eAction ) )
		{
			pAction->CreateChildObject( "command" )->SetStringValue( "Restore" );
		}
		else if( BIsActionQuantityChange( eAction ) )
		{
			pAction->CreateChildObject( "command" )->SetStringValue( "SetQuantity" );
			pAction->CreateChildObject( "argument" )->SetInt32Value( vecAudit[nUndoEvent].m_unData );
		}

	}

	return true;
}


// -----------------------------------------------------------------------------
// Purpose: Find or create an item work struct for this itemID and return it.
// -----------------------------------------------------------------------------
ItemWork_t& CEconContextBackpack::FindOrCreateItemWork( uint64 ulItemID, CUtlMap<uint64, ItemWork_t> &mapItemWork )
{
	int nIndex = mapItemWork.Find( ulItemID );
	if( !mapItemWork.IsValidIndex( nIndex ) )
	{
		// add a new do-nothing item work struct
		ItemWork_t itemWork;
		itemWork.m_ulItemID = ulItemID;
		itemWork.m_eAction = Nothing;
		itemWork.m_unNewQuantity = 0;

		nIndex = mapItemWork.Insert( ulItemID, itemWork );
	}
	return mapItemWork[ nIndex ];
}


// -----------------------------------------------------------------------------
// Purpose: Add the next audit event in the rollback sequence to the work list.
//			Each audit record to be rolled back is passed to this function from
//			newest to oldest. What work to do is accumulated per item ID.
// -----------------------------------------------------------------------------
void CEconContextBackpack::ProcessEventForRollback(const CSchItemAudit & schAudit, CUtlMap<uint64, ItemWork_t> &mapItemWork )
{
	ItemWork_t & itemWork = FindOrCreateItemWork( schAudit.m_ulItemID, mapItemWork );
	if( BIsActionCreative( (EItemAction)schAudit.m_eAction ) )
	{
		switch ( itemWork.m_eAction )
		{
		case Create:
			// we were destroying later in the record, which means
			// ignoring that destroy and this create will result in 
			// no change to the item
			itemWork.m_eAction = Nothing;
			break;
		case Destroy:
			// this should never happen, but destroy anyway
			AssertMsg1( false, "Extra create in audit record for %llu", itemWork.m_ulItemID );
			break;
		case Nothing:
			// We've got nothing to do with this item yet, so roll back 
			// the create by destroying it
			itemWork.m_eAction = Destroy;
			break;
		}
	}
	else if( BIsActionDestructive( (EItemAction)schAudit.m_eAction ) )
	{
		switch ( itemWork.m_eAction )
		{
		case Create:
			// this should never happen, but create anyway
			AssertMsg1( false, "Extra create in audit record for %llu", itemWork.m_ulItemID );
			break;
		case Destroy:
			// we were creating later in the record, which means
			// ignoring that create and this destroy will result in 
			// no change to the item
			itemWork.m_eAction = Nothing;
			break;
		case Nothing:
			// We've got nothing to do with this item yet, so roll back 
			// the create by destroying it
			itemWork.m_eAction = Create;
			break;
		}
	}
	else if( BIsActionQuantityChange( (EItemAction)schAudit.m_eAction ) )
	{
		// We always want the oldest quantity change event because it
		// has the quantity at the rollback time
		itemWork.m_unNewQuantity = schAudit.m_unData;
	}
}


// -----------------------------------------------------------------------------
// Purpose: Gets command details for the rollback command
// -----------------------------------------------------------------------------
bool CEconContextBackpack::BYieldingGetRollbackDetails( const CSteamID & steamIDPlayer, KeyValues *pkvArguments, CWebAPIValues *pRoot )
{
	RTime32 unTimestamp = pkvArguments->GetInt( "timestamp", 0 );
	VERIFY_PARAM( unTimestamp );

	// read all the current quantity values for relevant items
	static const char *pchQtyQuery = "SELECT DISTINCT ID, Quantity "
		"FROM Item INNER JOIN ItemAudit ON ID=ItemID "
		"WHERE Action IN (5, 53) AND OwnerID = ? AND Timestamp >= ?"; // QtyUpdated and QtyUpdated_Undo;

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( steamIDPlayer.GetAccountID() );
	sqlAccess.AddBindParam( unTimestamp );
	CUtlVector< CSchItem > vecItemQty;
	if( !sqlAccess.BYieldingReadRecordsWithQuery( &vecItemQty, pchQtyQuery, CSET_2_COL( CSchItem, k_iField_ulID, k_iField_unQuantity ) ) )
	{
		VERIFY_PARAM_MSG( false, CFmtStr( "Rollback couldn't read item quantities history for %s", steamIDPlayer.Render() ) );
		return false;
	}

	static const char *pchQuery = "SELECT ItemID, timestamp, action, data "
		"FROM ItemAudit "
		"WHERE OwnerID = ? AND ItemAudit.timestamp >= ? "
		"ORDER BY timestamp DESC";

	// read all the records for this item ID. There are probably only a few
	sqlAccess.AddBindParam( steamIDPlayer.GetAccountID() );
	sqlAccess.AddBindParam( unTimestamp );
	CUtlVector< CSchItemAudit > vecAudit;
	if( !sqlAccess.BYieldingReadRecordsWithQuery( &vecAudit, pchQuery, CSET_4_COL( CSchItemAudit, k_iField_ulItemID, k_iField_RTime32Stamp, k_iField_eAction, k_iField_unData ) ) )
	{
		VERIFY_PARAM_MSG( false, CFmtStr( "Rollback couldn't read audit history for %s", steamIDPlayer.Render() ) );
		return false;
	}

	CUtlMap<uint64, ItemWork_t> mapItemWork;
	mapItemWork.SetLessFunc( DefLessFunc(uint64) );

	// process all the events to build our list of work
	FOR_EACH_VEC( vecAudit, nEvent )
	{
		ProcessEventForRollback( vecAudit[nEvent], mapItemWork );
	}

	// Build a list of work we're going to do
	CWebAPIValues *pActions = pRoot->CreateChildArray( "actions", "action" );
	FOR_EACH_MAP_FAST( mapItemWork, nItem )
	{
		ItemWork_t & itemWork = mapItemWork[nItem];

		CSchItem schItem;
		schItem.m_ulID = itemWork.m_ulItemID;

		VERIFY_PARAM( sqlAccess.BYieldingReadRecordWithWhereColumns( &schItem, CSET_3_COL( CSchItem, k_iField_unDefIndex, k_iField_unQuantity, k_iField_unOrigin ), CSET_1_COL( CSchItem, k_iField_ulID ) ) );

		const CEconItemDefinition *pDefn = GEconManager()->GetItemSchema()->GetItemDefinition( schItem.m_unDefIndex );
		VERIFY_PARAM( pDefn );

		switch( itemWork.m_eAction )
		{
		case Create:
			{
				CWebAPIValues *pAction = pActions->AddChildObjectToArray();
				pAction->CreateChildObject( "id" )->SetUInt64Value( itemWork.m_ulItemID );
				pAction->CreateChildObject( "icon_url" )->SetStringValue( pDefn->GetIconURLSmall() );
				pAction->CreateChildObject( "name" )->SetStringValue( GGCGameBase()->LocalizeToken( pDefn->GetItemBaseName(), k_Lang_English ) );
				pAction->CreateChildObject( "command" )->SetStringValue( "Restore" );
				pAction->CreateChildObject( "note" )->SetStringValue( PchNameFromeEconItemOrigin( (eEconItemOrigin) schItem.m_unOrigin ) );
			}
			break;
		case Destroy:
			{
				CWebAPIValues *pAction = pActions->AddChildObjectToArray();
				pAction->CreateChildObject( "id" )->SetUInt64Value( itemWork.m_ulItemID );
				pAction->CreateChildObject( "icon_url" )->SetStringValue( pDefn->GetIconURLSmall() );
				pAction->CreateChildObject( "name" )->SetStringValue( GGCGameBase()->LocalizeToken( pDefn->GetItemBaseName(), k_Lang_English ) );
				pAction->CreateChildObject( "command" )->SetStringValue( "Delete" );
				pAction->CreateChildObject( "note" )->SetStringValue( PchNameFromeEconItemOrigin( (eEconItemOrigin) schItem.m_unOrigin ) );
			}
			break;
		}

		// if we have a new quantity set that too, just in case
		if( itemWork.m_unNewQuantity != 0 )
		{
			CWebAPIValues *pAction = pActions->AddChildObjectToArray();
			pAction->CreateChildObject( "id" )->SetUInt64Value( itemWork.m_ulItemID );
			pAction->CreateChildObject( "icon_url" )->SetStringValue( pDefn->GetIconURLSmall() );
			pAction->CreateChildObject( "name" )->SetStringValue( GGCGameBase()->LocalizeToken( pDefn->GetItemBaseName(), k_Lang_English ) );
			pAction->CreateChildObject( "command" )->SetStringValue( "SetQuantity" );
			pAction->CreateChildObject( "argument" )->SetInt32Value( itemWork.m_unNewQuantity );
			pAction->CreateChildObject( "note" )->SetStringValue( PchNameFromeEconItemOrigin( (eEconItemOrigin) schItem.m_unOrigin ) );
		}
	}

	mapItemWork.Purge();

	return true;
}


// -----------------------------------------------------------------------------
// Purpose: Process a history command. Called after the support agent has 
//			confirmed the command details.
// -----------------------------------------------------------------------------
bool CEconContextBackpack::HandleHistoryCommand( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, uint32 unActorAccountID, CUtlVector< Command_t > &vecCommands )
{
	CSQLAccess sqlAccess;

	CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache*) GGCGameBase()->YieldingGetLockedSOCache( steamIDPlayer );
	VERIFY_PARAM( pSOCache );

	sqlAccess.BBeginTransaction( "Account History Command" );

	bool bSuccess = true;
	FOR_EACH_VEC( vecCommands, nCommand )
	{
		const Command_t & cmd = vecCommands[nCommand];
		if( !Q_stricmp( "delete", cmd.m_pchCommand ) )
		{
			bSuccess = BYieldingAddDeleteToTransaction( sqlAccess, cmd.m_ulAssetID, unActorAccountID, pSOCache ) && bSuccess;
		}
		else if( !Q_stricmp( "restore", cmd.m_pchCommand ) )
		{
			bSuccess = BYieldingAddRestoreToTransaction( sqlAccess, cmd.m_ulAssetID, unActorAccountID, pSOCache ) && bSuccess;
		}
		else if( !Q_stricmp( "setquantity", cmd.m_pchCommand ) )
		{
			bSuccess = BYieldingAddSetQuantityToTransaction( sqlAccess, cmd.m_ulAssetID, Q_atoi( cmd.m_pchArgument ), pSOCache ) && bSuccess;
		}
		else
		{
			bSuccess = false;
		}
	}

	bSuccess = sqlAccess.BCommitTransaction( ) && bSuccess;
	if( bSuccess )
		GGCGameBase()->YieldingReloadCache( pSOCache );

	return bSuccess;
}


//-----------------------------------------------------------------------------
// Purpose: deletes an item from a backpack
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BYieldingAddDeleteToTransaction( CSQLAccess & sqlAccess, uint64 ulItemID, uint32 unActorAccountID, CEconSharedObjectCache *pSOCache )
{
	// figure out what fields we're updating and querying on
	static const CColumnSet csUpdate = CSET_1_COL( CSchItem, k_iField_unAccountID );
	static const CColumnSet csWhere = CSET_1_COL( CSchItem, k_iField_ulID );

	// make the change to the item itself
	CSchItem schItem;
	schItem.m_ulID = ulItemID;
	schItem.m_unAccountID = 0;
	sqlAccess.BYieldingUpdateRecord( schItem, csWhere, csUpdate );

	// get the session if there is one so we can add these audit records to the cache
	// this will already be locked because we have a locked SO cache
	CEconUserSession *pSession = GGCGameBase()->FindEconUserSession( pSOCache->GetOwner() );

	// Build the audit record
	CSchItemAudit schItemAudit;
	schItemAudit.m_RTime32Stamp = CRTime::RTime32TimeCur();
	schItemAudit.m_eAction = k_EItemActionSupportDeletedByUndo;
	schItemAudit.m_unOwnerID = pSOCache->GetOwner().GetAccountID();
	schItemAudit.m_ulItemID = ulItemID;
	schItemAudit.m_unServerIP = 0;
	schItemAudit.m_usServerPort = 0;
	schItemAudit.m_unData = unActorAccountID;
	sqlAccess.BYieldingInsertRecord( &schItemAudit );

	if( pSession )
		pSession->RecordAuditRecord( schItemAudit );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: restores a deleted item
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BYieldingAddRestoreToTransaction( CSQLAccess & sqlAccess, uint64 ulItemID, uint32 unActorAccountID, CEconSharedObjectCache *pSOCache )
{
	// figure out what fields we're updating and querying on
	static const CColumnSet csUpdate = CSET_2_COL( CSchItem, k_iField_unAccountID, k_iField_unInventory );
	static const CColumnSet csWhere = CSET_1_COL( CSchItem, k_iField_ulID );

	// make the change to the item itself
	CSchItem schItem;
	schItem.m_ulID = ulItemID;
	schItem.m_unAccountID = pSOCache->GetOwner().GetAccountID();
	schItem.m_unInventory = GetUnacknowledgedPositionFor(UNACK_ITEM_SUPPORT);
	sqlAccess.BYieldingUpdateRecord( schItem, csWhere, csUpdate );

	// get the session if there is one so we can add these audit records to the cache
	CEconUserSession *pSession = GGCGameBase()->FindEconUserSession( pSOCache->GetOwner() );

	// Build the audit record
	CSchItemAudit schItemAudit;
	schItemAudit.m_RTime32Stamp = CRTime::RTime32TimeCur();
	schItemAudit.m_eAction = k_EItemActionSupportCreatedByUndo;
	schItemAudit.m_unOwnerID = pSOCache->GetOwner().GetAccountID();
	schItemAudit.m_ulItemID = ulItemID;
	schItemAudit.m_unServerIP = 0;
	schItemAudit.m_usServerPort = 0;
	schItemAudit.m_unData = unActorAccountID;
	sqlAccess.BYieldingInsertRecord( &schItemAudit );

	if( pSession )
		pSession->RecordAuditRecord( schItemAudit );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: sets the quantity of an item
//-----------------------------------------------------------------------------
bool CEconContextBackpack::BYieldingAddSetQuantityToTransaction( CSQLAccess & sqlAccess, uint64 ulItemID, uint32 unNewQuantity, CEconSharedObjectCache *pSOCache )
{
	// figure out what fields we're updating and querying on
	static const CColumnSet csUpdate = CSET_1_COL( CSchItem, k_iField_unQuantity );
	static const CColumnSet csWhere = CSET_1_COL( CSchItem, k_iField_ulID );

	// start a transaction for all this work
	CSQLAccess sqlAccess2;

	// read the old quantity
	CSchItem schItem;
	schItem.m_ulID = ulItemID;
	if( !sqlAccess2.BYieldingReadRecordWithWhereColumns( &schItem, csUpdate, csWhere ) )
	{
		EmitError( SPEW_GC, "Unable to read old item %llu to undo qty change\n", ulItemID );
		return false;
	}
	uint32 unOldQuantity = schItem.m_unQuantity;

	// write the audit record in a transaction with the actual item change
	CSchItemAudit schItemAudit;
	schItemAudit.m_RTime32Stamp = CRTime::RTime32TimeCur();
	schItemAudit.m_ulItemID = ulItemID;
	schItemAudit.m_eAction = k_EItemActionSupportQuantityChangedByUndo;
	schItemAudit.m_unOwnerID = pSOCache->GetOwner().GetAccountID();
	schItemAudit.m_unServerIP = 0;
	schItemAudit.m_usServerPort = 0;
	schItemAudit.m_unData = unOldQuantity;

	DbgVerify( sqlAccess.BYieldingInsertRecord( &schItemAudit ) );

	CEconUserSession *pSession = GGCGameBase()->FindEconUserSession( pSOCache->GetOwner() );
	if( pSession )
	{
		pSession->RecordAuditRecord( schItemAudit );
	}

	schItem.m_unQuantity = unNewQuantity;

	DbgVerify( sqlAccess.BYieldingUpdateRecord( schItem, csWhere, csUpdate ) );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Adds item details to a webAPI result for the support tool
//-----------------------------------------------------------------------------
bool CEconContextBackpack::YldSupport_GetAssetHistory( uint64 ulItemID, CWebAPIValues *pHistory )
{
	// Look for that item in the database.
	CEconItem item;
	if( !item.BYieldingSerializeFromDatabase( ulItemID ) )
		return false;

	AddItemWebHistory( &item, pHistory );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Transfers an asset to the unowned state at the econ server's request
//-----------------------------------------------------------------------------
bool CEconContextBackpack::YldTrading_SetAssetUnowned( CEconSharedObjectCache *pCache, uint64 ulAssetID, uint64 ulAmount, uint32 unAuditAction, uint64 ulAuditReference, bool bLeaveOriginal, bool bRequestRepeated, uint64 *pulNewAssetID, CUtlString & sError )
{
	CSQLAccess sqlAccess;
	if( ulAmount != 1 )
	{
		sError = "We don't support stackable items yet";
		return false;
	}

	CEconItem *pItem = pCache->FindItem( ulAssetID );
	if( !pItem )
	{
		// this might be a repeat. If so, see if we can load the item from the DB
		if( bRequestRepeated )
		{
			CSchEconOwnershipAudit schOwnershipAudit;
			schOwnershipAudit.m_ulItemID = ulAssetID;
			schOwnershipAudit.m_unEconAction = unAuditAction;
			schOwnershipAudit.m_ulReference = ulAuditReference;

			// check to see if we recorded this call last time if not, this isn't really 
			// a repeat
			if( sqlAccess.BYieldingReadRecordWithWhereColumns( &schOwnershipAudit, CSET_1_COL( CSchEconOwnershipAudit, k_iField_ulNewItemID ), CSET_3_COL( CSchEconOwnershipAudit, k_iField_ulItemID, k_iField_unEconAction, k_iField_ulReference ) ) )
			{
				CEconItem item;
				if( item.BYieldingSerializeFromDatabase( ulAssetID ) )
				{
					if( item.GetAccountID() == 0 )
					{
						*pulNewAssetID = ulAssetID;
						return true;
					}
				}
			}
		}

		sError.Format( "Unable to find item %llu", ulAssetID );
		return false;
	}
	else if ( !pItem->IsTradable() )
	{
		sError.Format( "Item %llu is not tradable", ulAssetID );
		return false;
	}
	


	sqlAccess.BBeginTransaction( "SetAssetUnowned" );

	CSchEconOwnershipAudit schOwnershipAudit;
	if( bLeaveOriginal )
	{
		CEconItem item = *pItem;
		item.SetAccountID( 0 );
		*pulNewAssetID = GEconManager()->GetItemFactory().GetNextID(); 
		item.SetItemID( *pulNewAssetID );
		item.SetInventoryToken( GetUnacknowledgedPositionFor(UNACK_ITEM_TRADED) );
		item.SetInUse( false );
		item.OnTraded();
		item.BYieldingAddInsertToTransaction( sqlAccess );

		YieldingAddAuditRecord( &sqlAccess, &item, 0, k_EItemActionEconSetUnowned, unAuditAction);

		schOwnershipAudit.m_ulNewItemID = *pulNewAssetID;
	}
	else
	{
		pItem->BYieldingAddRemoveToTransaction( sqlAccess );
		schOwnershipAudit.m_ulNewItemID = 0;
	}

	YieldingAddAuditRecord( &sqlAccess, pItem, pCache->GetOwner().GetAccountID(), k_EItemActionEconSetUnowned, unAuditAction);

	schOwnershipAudit.m_ulItemID = ulAssetID;
	schOwnershipAudit.m_rtTimeStamp = CRTime::RTime32TimeCur();
	schOwnershipAudit.m_unAction = k_EItemActionEconSetUnowned;
	schOwnershipAudit.m_unEconAction = unAuditAction;
	schOwnershipAudit.m_ulReference = ulAuditReference;
	sqlAccess.BYieldingInsertRecord( &schOwnershipAudit );

	if( !sqlAccess.BCommitTransaction() )
	{
		sError = "Unable to write deletion to the database";
		return false;
	}

	if( !bLeaveOriginal )
	{
		pCache->BDestroyObject( *pItem, false );
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Transfers an asset from the unowned state to a user at the econ server's request
//-----------------------------------------------------------------------------
bool CEconContextBackpack::YldTrading_SetAssetOwned( CEconSharedObjectCache *pCache, uint64 ulAssetID, uint64 ulAmount, uint32 unAuditAction, uint64 ulAuditReference, bool bRequestRepeated, uint64 *pulNewAssetID, CUtlString & sError )
{
	if( ulAmount != 1 )
	{
		sError = "We don't support stackable items";
		return false;
	}

	CSQLAccess sqlAccess;

	// BYieldingReadRecordWithWhereColumns is no good because we can't distinguish between a SQL failure and no results.
	// Let's use BYieldingReadRecordsWithWhereClause and assert that there is no more than one result.
	CUtlVector< CSchEconOwnershipAudit > vecOwnershipAudit;
	sqlAccess.AddBindParam( ulAssetID );
	sqlAccess.AddBindParam( k_EItemActionEconSetOwned );
	sqlAccess.AddBindParam( unAuditAction );
	sqlAccess.AddBindParam( ulAuditReference );

	if ( !sqlAccess.BYieldingReadRecordsWithWhereClause( &vecOwnershipAudit, "ItemID = ? AND Action = ? AND EconAction = ? AND Reference = ?", CSET_1_COL( CSchEconOwnershipAudit, k_iField_ulNewItemID ) ) )
	{
		EmitError( SPEW_GC, "SetAssetOwned: Failed to query ownership audit table\n" );
		sError = "Failed to query ownership audit table";
		return false;
	}

	Assert( vecOwnershipAudit.Count() < 2 );

	// If we've discovered this is a repeat request, check that the trade server has indicated that it might be.
	if ( vecOwnershipAudit.Count() > 0 )
	{
		EmitWarning( SPEW_GC, SPEW_ALWAYS, "SetAssetOwned: Repeat SetOwned request for %llu -> %llu on trade %llu\n", ulAssetID, vecOwnershipAudit[0].m_ulNewItemID, ulAuditReference );
		if ( bRequestRepeated )
		{
			// The trade server knew this might be a repeat request, so just return the already-generated item ID to it.
			*pulNewAssetID = vecOwnershipAudit[0].m_ulNewItemID;
			return true;
		}
		else
		{
			EmitError( SPEW_GC, "SetAssetOwned: Unexpected duplicate request %u for item %llu\n", unAuditAction, ulAssetID );
			sError = "Unexpected duplicate request";
			return false;
		}
	}

	// We've never seen this request before, so go ahead and create the item.
	CEconItem item;
	if( !item.BYieldingSerializeFromDatabase( ulAssetID ) )
	{
		EmitError( SPEW_GC, "SetAssetOwned: Unable to find item %llu.\n", ulAssetID );
		sError.Format( "Unable to find item %llu", ulAssetID );
		return false;
	}

	if( item.GetAccountID() != 0 )
	{
		EmitError( SPEW_GC, "SetAssetOwned: item %llu is owned by accout %u, not unowned\n", ulAssetID, item.GetAccountID() );
		sError.Format( "item %llu is owned by accout %u, not unowned", ulAssetID, item.GetAccountID() );
		return false;
	}

	sqlAccess.BBeginTransaction( "SetAssetOwned" );

	CEconItem *pNewItem = new CEconItem;
	*pNewItem = item;

	pNewItem->SetAccountID( pCache->GetOwner().GetAccountID() );
	*pulNewAssetID = GEconManager()->GetItemFactory().GetNextID(); 
	pNewItem->SetItemID( *pulNewAssetID );
	pNewItem->SetInventoryToken( GetUnacknowledgedPositionFor(UNACK_ITEM_TRADED) );
	pNewItem->SetInUse( false );
	pNewItem->OnTraded();
	pNewItem->BYieldingAddInsertToTransaction( sqlAccess );

	YieldingAddAuditRecord( &sqlAccess, pNewItem, pCache->GetOwner().GetAccountID(), k_EItemActionEconSetOwned, unAuditAction);

	CSchEconOwnershipAudit schOwnershipAudit;
	schOwnershipAudit.m_ulItemID = ulAssetID;
	schOwnershipAudit.m_rtTimeStamp = CRTime::RTime32TimeCur();
	schOwnershipAudit.m_unAction = k_EItemActionEconSetOwned;
	schOwnershipAudit.m_unEconAction = unAuditAction;
	schOwnershipAudit.m_ulReference = ulAuditReference;
	schOwnershipAudit.m_ulNewItemID = *pulNewAssetID;
	sqlAccess.BYieldingInsertRecord( &schOwnershipAudit );

	if( !sqlAccess.BCommitTransaction() )
	{
		EmitError( SPEW_GC, "SetAssetOwned: Unable to write re-owning to the database\n" );
		sError = "Unable to write re-owning to the database";
		delete pNewItem;
		return false;
	}

	pCache->AddObject( pNewItem );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Grants one or more items as the result of a CD key being used
//-----------------------------------------------------------------------------
EResult CEconContextBackpack::YldCDKey_ProcessTransaction( uint64 ulTxnID )
{
	if( GGCEcon()->GetStoreJobHandler()->BYieldingProcessTransaction( ulTxnID ) )
		return k_EResultOK;
	else
		return k_EResultFail;
}


//-----------------------------------------------------------------------------
// Purpose: Recipes Context
//-----------------------------------------------------------------------------
class CEconContextRecipes : public CEconContext
{
public:
	CEconContextRecipes( CGCEcon *pGC ) :
		CEconContext( pGC )
		{
			SetTypeID( CEconCraftingRecipe::k_nTypeID );
			SetCategories( k_EEconContextCategory_Backpack );
		}

	virtual bool BYldGetContextContents( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets, CLocalizationProvider & localizationProvider, bool bSupport );
	virtual bool BYieldingGetAssetClassInfo( CUtlDict< CUtlConstString > & dictValues, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider );
};
REG_ECON_CONTEXT( CGCEcon, CEconContextRecipes, "Recipes", k_EEconContextRecipes )

bool CEconContextRecipes::BYldGetContextContents( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets, CLocalizationProvider & localizationProvider, bool bSupport )
{
	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconCraftingRecipe::k_nTypeID );
	for( uint32 unObject = 0; pTypeCache && unObject < pTypeCache->GetCount(); unObject++ )
	{
		CEconCraftingRecipe *pRecipe = (CEconCraftingRecipe *)pTypeCache->GetObject( unObject );
		const CEconCraftingRecipeDefinition *pDefn = pRecipe->GetDefinition();
		if( !pRecipe )
			continue;

		CWebAPIValues *pOutputRecipe = pAssets->AddChildObjectToArray();
		pOutputRecipe->CreateChildObject( "id" )->SetUInt64Value( pDefn->GetDefinitionIndex() );
		
		CWebAPIValues *pClass = pOutputRecipe->CreateChildArray( "class", "e" );
		AddClassEntry( pClass, "recipe", pDefn->GetDefinitionIndex() );
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Returns tne name of a recipe from its asset class
//-----------------------------------------------------------------------------
bool CEconContextRecipes::BYieldingGetAssetClassInfo( CUtlDict< CUtlConstString > & dictValues, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider )
{
	int nIndex = dictValues.Find( "recipe" );
	if( !dictValues.IsValidIndex( nIndex ) )
		return false;

	int nDefn = Q_atoi( dictValues[ nIndex ].Get() );
	const CEconCraftingRecipeDefinition *pDefn = GEconManager()->GetItemSchema()->GetRecipeDefinition( nDefn );

	pAsset->SetChildStringValue( "icon_url", "" );

	CFmtStr sRecipeName;
	GetRecipeName( sRecipeName, pDefn );
	pAsset->SetChildStringValue( "name", sRecipeName );
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: DropCapRollover Context
//-----------------------------------------------------------------------------
class CEconContextDropCapRollover : public CEconContext
{
public:
	CEconContextDropCapRollover( CGCEcon *pGC ) :
	  CEconContext( pGC )
	  {
		  SetCategories( k_EEconContextCategory_History );
	  }

	  virtual bool GetUserHistory( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, RTime32 rtStart, RTime32 rtEnd );
};
REG_ECON_CONTEXT( CGCEcon, CEconContextDropCapRollover, "Drop Cap Rollover", k_EEconContextDropCapRollover )

bool CEconContextDropCapRollover::GetUserHistory( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, RTime32 rtStart, RTime32 rtEnd )
{
	CUtlVector< CSchPointCapAudit > vecRollovers;

	// read the audit records
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( steamIDPlayer.GetAccountID() );
	sqlAccess.AddBindParam( rtStart );
	sqlAccess.AddBindParam( rtEnd );
	VERIFY_PARAM_MSG( sqlAccess.BYieldingReadRecordsWithWhereClause( &vecRollovers, "AccountID = ? AND TimeStamp > ? AND TimeStamp <= ?", CSET_FULL( CSchPointCapAudit ) ),
		"Couldn't read drop cap rollover history" );

	CWebAPIValues *pTransactions = pRoot->CreateChildArray( "transactions", "transaction" );

	FOR_EACH_VEC( vecRollovers, nRollover )
	{
		CSchPointCapAudit & schAudit = vecRollovers[nRollover];

		CWebAPIValues *pTransaction = pTransactions->AddChildObjectToArray();
		pTransaction->CreateChildObject( "timestamp" )->SetUInt32Value( schAudit.m_RTime32Stamp );
		pTransaction->CreateChildObject( "action" )->SetStringValue( "Rollover" );

		CWebAPIValues *pAuditRecords = pTransaction->CreateChildArray( "records", "record" );

		CWebAPIValues *pRecord = pAuditRecords->AddChildObjectToArray();
		pRecord->CreateChildObject( "name" )->SetStringValue( CFmtStr( "Old points: %d of %d", schAudit.m_unRewardPoints, schAudit.m_unPointCap ) );

		pRecord = pAuditRecords->AddChildObjectToArray();
		pRecord->CreateChildObject( "name" )->SetStringValue( CFmtStr( "Old next reward: %d", schAudit.m_unNextRewardAt ) );

	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Purchases Context
//-----------------------------------------------------------------------------
class CEconContextPurchases : public CEconContext
{
public:
	CEconContextPurchases( CGCEcon *pGC ) :
	  CEconContext( pGC )
	  {
		  SetCategories( k_EEconContextCategory_History );
	  }

	  virtual bool GetUserHistory( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, RTime32 rtStart, RTime32 rtEnd );
};
REG_ECON_CONTEXT( CGCEcon, CEconContextPurchases, "Purchases", k_EEconContextPurchases )

bool CEconContextPurchases::GetUserHistory( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, RTime32 rtStart, RTime32 rtEnd )
{
	static const char *pchTxnQuery = "SELECT TxnID, SteamTxnID, TimeInit, TimeLastMod, Currency, Status FROM TFTransaction "
		"    WHERE AccountID = ? AND TimeInit >= ? AND TimeInit < ? "
		"    ORDER BY TxnID ";
	static CColumnSet csTxnRead = CSET_6_COL( CSchTFTransaction, k_iField_ulTxnID, k_iField_ulSteamTxnID, k_iField_RTime32Init, k_iField_RTime32LastMod, k_iField_eCurrency, k_iField_eStatus );

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( steamIDPlayer.GetAccountID() );
	sqlAccess.AddBindParam( rtStart );
	sqlAccess.AddBindParam( rtEnd );
	CUtlVector< CSchTFTransaction> vecTransactions;
	VERIFY_PARAM( sqlAccess.BYieldingReadRecordsWithQuery( &vecTransactions, pchTxnQuery, csTxnRead ) );

	static const char *pchLineItemQuery =
		"SELECT TFTransaction.TxnID, Line, ItemID, DefIndex, Cost FROM TxnLineItem "
		"    INNER JOIN TFTransaction ON TxnLineItem.TxnID = TFTransaction.TxnID "
		"    WHERE AccountID = ? AND TimeInit >= ? AND TimeInit < ? "
		"    ORDER BY TxnID, Line ";
	static CColumnSet csLineItemRead = CSET_5_COL( CSchTxnLineItem, k_iField_ulTxnID, k_iField_ucLine, k_iField_ulItemID, k_iField_usDefIndex, k_iField_unCost );
	sqlAccess.AddBindParam( steamIDPlayer.GetAccountID() );
	sqlAccess.AddBindParam( rtStart );
	sqlAccess.AddBindParam( rtEnd );
	CUtlVector< CSchTxnLineItem > vecLineItems;
	VERIFY_PARAM( sqlAccess.BYieldingReadRecordsWithQuery( &vecLineItems, pchLineItemQuery, csLineItemRead ) );


	CWebAPIValues *pTransactions = pRoot->CreateChildArray( "transactions", "transaction" );
	int nNextLineItem = 0;
	FOR_EACH_VEC( vecTransactions, nTxn )
	{
		CSchTFTransaction & schTxn = vecTransactions[nTxn];

		CWebAPIValues *pTransaction = pTransactions->AddChildObjectToArray();
		pTransaction->CreateChildObject( "timestamp" )->SetUInt32Value( schTxn.m_RTime32Init );
		pTransaction->CreateChildObject( "action" )->SetStringValue( CFmtStr( "Purchase: %s\n%llu (Steam Txn %llu)", PchNameFromEPurchaseState( (EPurchaseState)schTxn.m_eStatus ), schTxn.m_ulTxnID, schTxn.m_ulSteamTxnID ) );

		CWebAPIValues *pAuditRecords = pTransaction->CreateChildArray( "records", "record" );

		// we'll fill this one in after we process the line items
		CWebAPIValues *pTotalRecord = pAuditRecords->AddChildObjectToArray();

		item_price_t unTotal = 0;
		while( nNextLineItem < vecLineItems.Count() && vecLineItems[nNextLineItem].m_ulTxnID == schTxn.m_ulTxnID )
		{
			const CSchTxnLineItem & schLineItem = vecLineItems[nNextLineItem];
			nNextLineItem++;

			CWebAPIValues *pLineItem = pAuditRecords->AddChildObjectToArray();
			const CEconItemDefinition *pDefn = GEconManager()->GetItemSchema()->GetItemDefinition( schLineItem.m_usDefIndex );
			pLineItem->CreateChildObject( "action" )->SetStringValue( "Purchase" );
			pLineItem->CreateChildObject( "id" )->SetUInt64Value( schLineItem.m_ulItemID );
			pLineItem->CreateChildObject( "name" )->SetStringValue( pDefn ? GGCGameBase()->LocalizeToken( pDefn->GetItemBaseName(), k_Lang_English ) : "UNKNOWN TYPE" );
			pLineItem->CreateChildObject( "icon_url" )->SetStringValue( pDefn ? pDefn->GetIconURLSmall() : ""  );
			pLineItem->CreateChildObject( "detail_context" )->SetUInt64Value( k_EEconContextBackpack );

			unTotal += schLineItem.m_unCost;
		}

		if( schTxn.m_eCurrency == k_ECurrencyInvalid )
		{
			pTotalRecord->SetChildStringValue( "name", "Non-monetary purchase" );
		}
		else
		{
			pTotalRecord->CreateChildObject( "name" )->SetStringValue( CFmtStr( "Total: %d.%d %s", unTotal/100, unTotal%100, PchNameFromECurrency( (ECurrency) schTxn.m_eCurrency )  ) );
		}
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Trades Context
//-----------------------------------------------------------------------------
class CEconContextTrades : public CEconContext
{
public:
	CEconContextTrades( CGCEcon *pGC ) :
	  CEconContext( pGC )
	  {
		  SetCategories( k_EEconContextCategory_History );
	  }

	  virtual bool GetUserHistory( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, RTime32 rtStart, RTime32 rtEnd );
};
REG_ECON_CONTEXT( CGCEcon, CEconContextTrades, "Trades", k_EEconContextTrades )

bool CEconContextTrades::GetUserHistory( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, RTime32 rtStart, RTime32 rtEnd )
{
	static const char *pchWhere = " ( AccountIDPartyA = ? OR AccountIDPartyB = ? ) AND TimeStamp >= ? AND TimeStamp < ? ";
	static CColumnSet csRead = CSET_FULL( CSchTradeAudit );

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( steamIDPlayer.GetAccountID() );
	sqlAccess.AddBindParam( steamIDPlayer.GetAccountID() );
	sqlAccess.AddBindParam( rtStart );
	sqlAccess.AddBindParam( rtEnd );
	CUtlVector< CSchTradeAudit > vecTrades;
	VERIFY_PARAM( sqlAccess.BYieldingReadRecordsWithWhereClause( &vecTrades, pchWhere, csRead ) );

	CWebAPIValues *pTransactions = pRoot->CreateChildArray( "transactions", "transaction" );
	FOR_EACH_VEC( vecTrades, nTrade )
	{
		CSchTradeAudit & schTrade = vecTrades[nTrade];

		CWebAPIValues *pTransaction = pTransactions->AddChildObjectToArray();
		pTransaction->CreateChildObject( "timestamp" )->SetUInt32Value( schTrade.m_RTime32Stamp );

		// who initiated this one?
		bool bThisPlayerPartyA = schTrade.m_unAccountIDPartyA == steamIDPlayer.GetAccountID();
		uint32 unThisPlayerItemCount = bThisPlayerPartyA ? schTrade.m_unItemCountPartyA : schTrade.m_unItemCountPartyB;
		uint32 unOtherPlayerItemCount = !bThisPlayerPartyA ? schTrade.m_unItemCountPartyA : schTrade.m_unItemCountPartyB;

		pTransaction->CreateChildObject( "action" )->SetStringValue( "Trade" );

		CSteamID steamIDPartner( bThisPlayerPartyA ? schTrade.m_unAccountIDPartyB : schTrade.m_unAccountIDPartyA, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		pTransaction->CreateChildObject( "partner_steamid" )->SetUInt64Value( steamIDPartner.ConvertToUint64() );

		CWebAPIValues *pAuditRecords = pTransaction->CreateChildArray( "records", "record" );

		CWebAPIValues *pRecord = pAuditRecords->AddChildObjectToArray();
		pRecord->CreateChildObject( "action" )->SetStringValue( "Lost" );
		pRecord->CreateChildObject( "name" )->SetStringValue( CFmtStr( "%d items", unThisPlayerItemCount ) );

		pRecord = pAuditRecords->AddChildObjectToArray();
		pRecord->CreateChildObject( "action" )->SetStringValue( "Gained" );
		pRecord->CreateChildObject( "name" )->SetStringValue( CFmtStr( "%d items", unOtherPlayerItemCount ) );
	}

	return true;
}


