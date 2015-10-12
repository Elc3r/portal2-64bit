//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Web API handlers for the TF item data
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "tf_gc.h"
#include "rtime.h"

#include "gcsdk/string_misc.h"
#include "gcsdk/accountdetails.h"

#include "tier1/netadr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

extern const char *g_AttributeDescriptionFormats[];
extern const char *g_EffectTypes[NUM_EFFECT_TYPES];

//
// All APIs for item access
//
BEGIN_GCWEB_INTERFACE_BLOCK( ITFItems )

	DECLARE_GCWEBAPI_METHOD( "GetPlayerItems", 1, k_EHTTPMethodGET, "CTFGetPlayerItemsJob", k_EWebApiPriv_Key )
		REQUIRED_GCWEBAPI_PARAM( "SteamID", k_EWebApiParamTypeUInt64, "The Steam ID to fetch items for" );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "GetSchema", 1, k_EHTTPMethodGET, "CTFGetSchemaJob", k_EWebApiPriv_Key )
		OPTIONAL_GCWEBAPI_PARAM( "language", k_EWebApiParamTypeString, "The language to return the names in. Defaults to returning string keys." );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "GetGoldenWrenches", 1, k_EHTTPMethodGET, "CTFGetGoldenWrenchesJob", k_EWebApiPriv_Key )
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "GetGoldenWrenches", 2, k_EHTTPMethodGET, "CTFGetGoldenWrenchesJob", k_EWebApiPriv_Key )
	END_GCWEBAPI_METHOD()

END_GCWEB_INTERFACE_BLOCK( ITFItems )

//-----------------------------------------------------------------------------
// Purpose: WebAPI GetGoldenWrenches handler class
//-----------------------------------------------------------------------------
class CTFGetGoldenWrenchesJob : public CWebAPIJob
{
public:
	CTFGetGoldenWrenchesJob( CGCTF *pGC ) : CWebAPIJob( pGC ) {}
	virtual ~CTFGetGoldenWrenchesJob() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "ITFItems", "GetGoldenWrenches" )
		WEBAPI_JOB_VERSION_ADAPTER_EXTENDED_ARRAYS( 1, BYieldingHandleGetGoldenWrenchesV002 )
		WEBAPI_JOB_VERSION_ADAPTER( 2, BYieldingHandleGetGoldenWrenchesV002 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetGoldenWrenchesV002( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

};

REG_WEBAPI_JOB( CGCTF, CTFGetGoldenWrenchesJob, "CTFGetGoldenWrenchesJob", k_EServerTypeGC ) 

//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GetGoldenWrenches
// This is also used for v1 of this method. The only difference is extended array results
//-----------------------------------------------------------------------------
bool CTFGetGoldenWrenchesJob::BYieldingHandleGetGoldenWrenchesV002( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );

	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "results" );
	CWebAPIValues *pWrenchesArray = pRoot->CreateChildArray( "wrenches", "wrench" );
	const CGCTF::tGoldenWrenchMapByUserAccountID& wrenches = GGCTF()->GetGoldenWrenches();
	FOR_EACH_MAP_FAST( wrenches, idx )
	{
		const CSchGoldenWrench& schGoldenWrench = wrenches[idx];
		CWebAPIValues *pWrenchNode = pWrenchesArray->AddChildObjectToArray();
		CSteamID steamIDPlayer( schGoldenWrench.m_unAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		pWrenchNode->CreateChildObject( "steamID" )->SetUInt64Value( steamIDPlayer.ConvertToUint64() );
		pWrenchNode->CreateChildObject( "timestamp" )->SetUInt32Value( schGoldenWrench.m_RTime32Stamp );
		pWrenchNode->CreateChildObject( "itemID" )->SetUInt64Value( schGoldenWrench.m_ulItemID );
		pWrenchNode->CreateChildObject( "wrenchNumber" )->SetUInt32Value( schGoldenWrench.m_unWrenchNumber );
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: WebAPI GetPlayerItems handler class
//-----------------------------------------------------------------------------
class CTFGetPlayerItemsJob : public CWebAPIJob
{
public:
	CTFGetPlayerItemsJob( CGCEcon *pGC ) : CWebAPIJob( pGC ) {}
	virtual ~CTFGetPlayerItemsJob() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "ITFItems", "GetPlayerItems" )
		WEBAPI_JOB_VERSION_ADAPTER_EXTENDED_ARRAYS( 1, BYieldingHandleGetPlayerItemsV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetPlayerItemsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

	void AddItemValues( CWebAPIValues * pValueItem, const CEconItem * pItem );
};


REG_WEBAPI_JOB( CGCEcon, CTFGetPlayerItemsJob, "CTFGetPlayerItemsJob", k_EServerTypeGC ) 


//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GetPlayerItems
//-----------------------------------------------------------------------------
bool CTFGetPlayerItemsJob::BYieldingHandleGetPlayerItemsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );

	CSteamID steamIDPlayer = pHTTPRequest->GetGETParamUInt64( "SteamID", 0 );
	if( !steamIDPlayer.IsValid() )
	{
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultInvalidParam );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "SteamID parameter was missing" );
		return true;
	}

	if( !steamIDPlayer.BIndividualAccount())
	{
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultInvalidParam );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "SteamID parameter was not an individual account" );
		return true;
	}

	CAccountDetails *pAccountDetails = m_pGC->YieldingGetAccountDetails( steamIDPlayer );
	if( !pAccountDetails )
	{
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultAccountNotFound );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "Unknown account" );
		return true;
	}

	if( !pAccountDetails->BHasPublicProfile() )
	{
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultAccessDenied );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( "Permission denied" );
		return true;
	}

	CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache *)m_pGC->YieldingFindOrLoadSOCache( steamIDPlayer );
	if( !pSOCache )
	{
		pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultFail );
		pRoot->CreateChildObject( "statusDetail" )->SetStringValue( CFmtStr( "Unable to load items for %s", steamIDPlayer.Render() ) );
		return false;
	}

	pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultOK );

	pRoot->CreateChildObject( "num_backpack_slots" )->SetInt32Value( pSOCache->GetNumBackpackSlots() );

	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconItem::k_nTypeID );

	CWebAPIValues *pItemArray = pRoot->CreateChildArray( "items", "item" );
	CWebAPIValues valRoot( NULL, "items", k_EWebAPIValueType_Object );
	for( uint32 unItem = 0; pTypeCache && unItem < pTypeCache->GetCount(); unItem++ )
	{
		const CEconItem *pItem = (const CEconItem *)pTypeCache->GetObject( unItem );
		CWebAPIValues *pValueItem = pItemArray->AddChildObjectToArray();

		// only provide an item ID for top level items
		pValueItem->CreateChildObject( "id" )->SetUInt64Value( pItem->GetItemID() );
		pValueItem->CreateChildObject( "original_id" )->SetUInt64Value( pItem->GetOriginalID() );

		// add the rest of the basic fields
		AddItemValues(pValueItem, pItem);

		// if this item contains another item, add that too
		if( pItem->GetInteriorItem() )
		{
			CWebAPIValues *pInteriorValue = pValueItem->CreateChildObject( "contained_item" );
			AddItemValues( pInteriorValue, pItem->GetInteriorItem() );
		}
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Adds a single items details to the web output
//-----------------------------------------------------------------------------
void CTFGetPlayerItemsJob::AddItemValues( CWebAPIValues * pValueItem, const CEconItem * pItem )
{
	pValueItem->CreateChildObject( "defindex" )->SetUInt32Value( pItem->GetDefinitionIndex() );
	pValueItem->CreateChildObject( "level" )->SetUInt32Value( pItem->GetItemLevel() );
	pValueItem->CreateChildObject( "quality" )->SetInt32Value( pItem->GetQuality() );
	pValueItem->CreateChildObject( "inventory" )->SetUInt32Value( pItem->GetInventoryToken() );
	pValueItem->CreateChildObject( "quantity" )->SetUInt32Value( pItem->GetQuantity() );
	if( pItem->GetCustomName() && pItem->GetCustomName()[0] )
		pValueItem->CreateChildObject( "custom_name" )->SetStringValue( pItem->GetCustomName() );
	if( pItem->GetCustomDesc() && pItem->GetCustomDesc()[0] )
		pValueItem->CreateChildObject( "custom_desc" )->SetStringValue( pItem->GetCustomDesc() );

	// If the item has styles defined, report our style.
	CEconItemSchema *pSchema = GEconManager()->GetItemSchema();
	if ( pSchema )
	{
		CEconItemDefinition *pItemDef = pSchema->GetItemDefinition( pItem->GetDefinitionIndex() );
		if ( pItemDef )
		{
			perteamvisuals_t *pVisData = pItemDef->GetPerTeamVisual(0);
			if ( pVisData && pVisData->m_Styles.Count() )
			{
				pValueItem->CreateChildObject( "style" )->SetUInt32Value( pItem->GetStyle() );
			}
		}
	}

	if( !pItem->IsTradable() )
		pValueItem->CreateChildObject( "flag_cannot_trade" )->SetBoolValue( true );

	if( pItem->CustomAttributes().Count() > 0 )
	{
		CWebAPIValues *pValueAttrs = pValueItem->CreateChildArray( "attributes", "attribute" );
		FOR_EACH_VEC( pItem->CustomAttributes(), nAttr )
		{
			const CEconItem::attribute_t & attr = pItem->CustomAttributes()[nAttr];

			CWebAPIValues *pAttrValue = pValueAttrs->AddChildObjectToArray();
			pAttrValue->CreateChildObject( "defindex" )->SetUInt32Value( attr.m_unDefinitionIndex );
			pAttrValue->CreateChildObject( "value" )->SetUInt32Value( attr.m_value.asUint32 );
			if( !IS_NAN( attr.m_value.asFloat ) )
				pAttrValue->CreateChildObject( "float_value" )->SetDoubleValue( attr.m_value.asFloat );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: WebAPI GetSchema handler class
//-----------------------------------------------------------------------------
class CTFGetSchemaJob : public CWebAPIJob
{
public:
	CTFGetSchemaJob( CGCEcon *pGC ) : CWebAPIJob( pGC ) {}
	virtual ~CTFGetSchemaJob() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "ITFItems", "GetSchema" )
		WEBAPI_JOB_VERSION_ADAPTER_EXTENDED_ARRAYS( 1, BYieldingHandleGetSchemaV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetSchemaV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

};

REG_WEBAPI_JOB( CGCEcon, CTFGetSchemaJob, "CTFGetSchemaJob", k_EServerTypeGC ) 


//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GetSchema
//-----------------------------------------------------------------------------
bool CTFGetSchemaJob::BYieldingHandleGetSchemaV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );
	pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultOK );

	ELanguage eLang = k_Lang_None;
	const char *pchLanguage = pHTTPRequest->GetGETParamString( "language", "" );
	if( *pchLanguage )
	{
		eLang = PchLanguageICUCodeToELanguage( pchLanguage );
	}

	CEconItemSchema *pSchema = GEconManager()->GetItemSchema();

	// add the qualities
	CWebAPIValues *pQualities = pRoot->CreateChildObject( "qualities" );
	FOR_EACH_MAP( pSchema->GetQualityDefinitionMap(), nDefn )
	{
		const CEconItemQualityDefinition & defn = pSchema->GetQualityDefinitionMap()[nDefn];

		pQualities->CreateChildObject( defn.GetName() )->SetInt32Value( defn.GetDBValue() );
	}

	// add the quality names
	if( eLang != k_Lang_None )
	{
		CWebAPIValues *pQualities = pRoot->CreateChildObject( "qualityNames" );
		FOR_EACH_MAP( pSchema->GetQualityDefinitionMap(), nDefn )
		{
			const CEconItemQualityDefinition & defn = pSchema->GetQualityDefinitionMap()[nDefn];

			const char *pszQualityLocalizationString = EconQuality_GetLocalizationString( (EEconItemQuality)defn.GetDBValue() );
			if ( pszQualityLocalizationString )
			{
				pQualities->CreateChildObject( defn.GetName() )->SetStringValue( GGCGameBase()->LocalizeToken( pszQualityLocalizationString, eLang ) );
			}
		}
	}

	// add the items
	CWebAPIValues *pItemDefns = pRoot->CreateChildArray( "items", "item" );
	FOR_EACH_MAP( pSchema->GetItemDefinitionMap(), nDefn )
	{
		const CTFItemDefinition *pDefn = dynamic_cast<CTFItemDefinition *>( pSchema->GetItemDefinitionMap()[nDefn] );
		if ( !pDefn )
			continue;

		CWebAPIValues *pOutDefn = pItemDefns->AddChildObjectToArray();

		pOutDefn->CreateChildObject( "name")->SetStringValue( pDefn->GetDefinitionName() );
		pOutDefn->CreateChildObject( "defindex" )->SetInt32Value( pDefn->GetDefinitionIndex() );
		pOutDefn->CreateChildObject( "item_class")->SetStringValue( pDefn->GetItemClass() );

		AddLocalizedString( pOutDefn, "item_type_name", pDefn->GetItemTypeName(), eLang );
		AddLocalizedString( pOutDefn, "item_name", pDefn->GetItemBaseName(), eLang );
		AddLocalizedString( pOutDefn, "item_description", pDefn->GetItemDesc(), eLang, false );

		pOutDefn->CreateChildObject( "proper_name" )->SetBoolValue( pDefn->HasProperName() );
		int iDefaultLoadoutSlot = pDefn->GetDefaultLoadoutSlot();
		pOutDefn->CreateChildObject( "item_slot")->SetStringValue( iDefaultLoadoutSlot >= 0 ? GEconManager()->GetItemSchema()->GetLoadoutStrings()[ iDefaultLoadoutSlot ] : "invalid" );
		pOutDefn->CreateChildObject( "model_player")->SetStringValue( pDefn->GetPlayerDisplayModel( 0 ) );
		pOutDefn->CreateChildObject( "item_quality")->SetInt32Value( pDefn->GetQuality() );
		pOutDefn->CreateChildObject( "image_inventory")->SetStringValue( pDefn->GetInventoryImage() );

		pOutDefn->CreateChildObject( "min_ilevel" )->SetInt32Value( pDefn->GetMinLevel() );
		pOutDefn->CreateChildObject( "max_ilevel" )->SetInt32Value( pDefn->GetMaxLevel() );

		pOutDefn->CreateChildObject( "image_url" )->SetStringValue( pDefn->GetIconURLSmall() );
		pOutDefn->CreateChildObject( "image_url_large" )->SetStringValue( pDefn->GetIconURLLarge() );

		const char *pchCraftClass = pDefn->GetRawDefinition()->GetString( "craft_class", NULL );
		if( pchCraftClass )
		{
			pOutDefn->CreateChildObject( "craft_class" )->SetStringValue( pchCraftClass );
		}

		const char *pchCraftMaterialType = pDefn->GetRawDefinition()->GetString( "craft_material_type", NULL );
		if( pchCraftMaterialType )
		{
			pOutDefn->CreateChildObject( "craft_material_type" )->SetStringValue( pchCraftMaterialType );
		}

		// If the item has styles defined, report the possible styles.
		perteamvisuals_t *pVisData = pDefn->GetPerTeamVisual(0);
		if ( pVisData && pVisData->m_Styles.Count() )
		{
			CWebAPIValues *pDestStyles = pOutDefn->CreateChildArray( "styles", "style" );
			for ( int i=0; i<pVisData->m_Styles.Count(); i++ )
			{
				CWebAPIValues *pDestStyle = pDestStyles->AddChildObjectToArray();
				AddLocalizedString( pDestStyle, "name", pVisData->m_Styles[i]->GetName(), eLang );
			}
		}

		// just skip used_by_classes for items everyone can use
		if( !pDefn->CanBeUsedByAllClasses() )
		{
			// skip "civilian" in the loop because it isn't a real class
			CWebAPIValues *pUsableBy = pOutDefn->CreateChildArray( "used_by_classes", "class" );
			for( int nClass = 1; nClass < ( LOADOUT_COUNT - 1 ); nClass++ )
			{
				if( pDefn->CanBeUsedByClass( nClass ) )
				{
					pUsableBy->AddChildObjectToArray()->SetStringValue( GEconManager()->GetItemSchema()->GetClassUsabilityStrings()[ nClass ] );
				}
			}
		}

		KeyValues *pkvSourceAttrs = pDefn->GetRawDefinition()->FindKey( "attributes" );
		if( pkvSourceAttrs )
		{
			CWebAPIValues *pDestAttrs = pOutDefn->CreateChildArray( "attributes", "attribute" );
			FOR_EACH_TRUE_SUBKEY( pkvSourceAttrs, pAttr )
			{
				CWebAPIValues *pDestAttr = pDestAttrs->AddChildObjectToArray();
				pDestAttr->CreateChildObject( "name" )->SetStringValue( pAttr->GetName() );
				pDestAttr->CreateChildObject( "class" )->SetStringValue( pAttr->GetString( "attribute_class", "" ) );
				pDestAttr->CreateChildObject( "value" )->SetDoubleValue( pAttr->GetFloat( "value", 0 ) );
			}
		}
	}

	// add the attributes
	CWebAPIValues *pAttrDefns = pRoot->CreateChildArray( "attributes", "attribute" );
	FOR_EACH_MAP( pSchema->GetAttributeDefinitionMap(), nDefn )
	{
		const CEconItemAttributeDefinition *pDefn = &pSchema->GetAttributeDefinitionMap()[nDefn];
		CWebAPIValues *pOutDefn = pAttrDefns->AddChildObjectToArray();

		pOutDefn->CreateChildObject( "name" )->SetStringValue( pDefn->GetDefinitionName() );
		pOutDefn->CreateChildObject( "defindex" )->SetInt32Value( pDefn->GetDefinitionIndex() );
		pOutDefn->CreateChildObject( "attribute_class" )->SetStringValue( pDefn->GetAttributeClass() );
		pOutDefn->CreateChildObject( "min_value" )->SetDoubleValue( pDefn->GetMinValue() );
		pOutDefn->CreateChildObject( "max_value" )->SetDoubleValue( pDefn->GetMaxValue() );
		if( !pDefn->IsHidden() )
		{
			if( pDefn->GetDescriptionString()  )
			{
				if( eLang == k_Lang_None )
				{
					pOutDefn->CreateChildObject( "description_string")->SetStringValue( pDefn->GetDescriptionString() );
				}
				else
				{
					pOutDefn->CreateChildObject( "description_string")->SetStringValue( GGCGameBase()->LocalizeToken( pDefn->GetDescriptionString(), eLang ) );
				}
			}
			pOutDefn->CreateChildObject( "description_format" )->SetStringValue( g_AttributeDescriptionFormats[ pDefn->GetDescriptionFormat() ] );
		}
		pOutDefn->CreateChildObject( "effect_type" )->SetStringValue( g_EffectTypes[ pDefn->GetEffectType() ] );
		pOutDefn->CreateChildObject( "hidden" )->SetBoolValue( pDefn->IsHidden() );
	}

	return true;
}
