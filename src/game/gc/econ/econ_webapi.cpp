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

#include "tier1/netadr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

extern const char *g_AttributeDescriptionFormats[];
extern const char *g_EffectTypes[NUM_EFFECT_TYPES];

//
// All APIs for item access
//
BEGIN_GCWEB_INTERFACE_BLOCK( IEconItems )

	DECLARE_GCWEBAPI_METHOD( "GetPlayerItems", 1, k_EHTTPMethodGET, "CEconGetPlayerItemsJob", k_EWebApiPriv_Key )
		REQUIRED_GCWEBAPI_PARAM( "SteamID", k_EWebApiParamTypeUInt64, "The Steam ID to fetch items for" );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "GetSchema", 1, k_EHTTPMethodGET, "CEconGetSchemaJob", k_EWebApiPriv_Key )
		OPTIONAL_GCWEBAPI_PARAM( "language", k_EWebApiParamTypeString, "The language to return the names in. Defaults to returning string keys." );
	END_GCWEBAPI_METHOD()

	DECLARE_GCWEBAPI_METHOD( "CreditTimePlayed", 1, k_EHTTPMethodPOST, "CCreditTimePlayedJob", k_EWebApiPriv_PublisherKeyOwnsApp )
		REQUIRED_GCWEBAPI_PARAM( "SteamID", k_EWebApiParamTypeUInt64, "The Steam ID to credit time for" );
		REQUIRED_GCWEBAPI_PARAM( "Points", k_EWebApiParamTypeUInt32, "Number of points to credit" );
		OPTIONAL_GCWEBAPI_PARAM( "AppID", k_EWebApiParamTypeUInt32, "AppID of the app where the credit is coming from" );
	END_GCWEBAPI_METHOD()

END_GCWEB_INTERFACE_BLOCK( IEconItems )


//-----------------------------------------------------------------------------
// Purpose: WebAPI GetPlayerItems handler class
//-----------------------------------------------------------------------------
class CEconGetPlayerItemsJob : public CWebAPIJob
{
public:
	CEconGetPlayerItemsJob( CGCEcon *pGC ) : CWebAPIJob( pGC ) {}
	virtual ~CEconGetPlayerItemsJob() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconItems", "GetPlayerItems" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGetPlayerItemsV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetPlayerItemsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

	void AddItemValues( CWebAPIValues * pValueItem, const CEconItem * pItem );
};


REG_WEBAPI_JOB( CGCEcon, CEconGetPlayerItemsJob, "CEconGetPlayerItemsJob", k_EServerTypeGC ) 


//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GetPlayerItems
//-----------------------------------------------------------------------------
bool CEconGetPlayerItemsJob::BYieldingHandleGetPlayerItemsV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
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
void CEconGetPlayerItemsJob::AddItemValues( CWebAPIValues * pValueItem, const CEconItem * pItem )
{
	pValueItem->CreateChildObject( "defindex" )->SetUInt32Value( pItem->GetDefinitionIndex() );
	pValueItem->CreateChildObject( "level" )->SetUInt32Value( pItem->GetItemLevel() );
	pValueItem->CreateChildObject( "quality" )->SetInt32Value( pItem->GetQuality() );
	pValueItem->CreateChildObject( "inventory" )->SetUInt32Value( pItem->GetInventoryToken() );
	pValueItem->CreateChildObject( "quantity" )->SetUInt32Value( pItem->GetQuantity() );
	pValueItem->CreateChildObject( "origin" )->SetUInt32Value( pItem->GetOrigin() );
	if( pItem->GetCustomName() && pItem->GetCustomName()[0] )
		pValueItem->CreateChildObject( "custom_name" )->SetStringValue( pItem->GetCustomName() );
	if( pItem->GetCustomDesc() && pItem->GetCustomDesc()[0] )
		pValueItem->CreateChildObject( "custom_desc" )->SetStringValue( pItem->GetCustomDesc() );

	// Where is this item equipped?
	if ( pItem->GetEquippedInstanceCount() > 0 )
	{
		CWebAPIValues *pEquippedInstances = pValueItem->CreateChildArray( "equipped", "equipped" );

		for ( int i = 0; i < pItem->GetEquippedInstanceCount(); i++ )
		{
			equipped_class_t unClass;
			equipped_slot_t unSlot;
			pItem->GetEquippedInstance( i, &unClass, &unSlot );

			CWebAPIValues *pEquippedInst = pEquippedInstances->AddChildObjectToArray();
			pEquippedInst->CreateChildObject( "class" )->SetUInt32Value( unClass );
			pEquippedInst->CreateChildObject( "slot" )->SetUInt32Value( unSlot );
		}
	}

	// If the item has styles defined, report our style.
	const CEconItemDefinition *pItemDef = pItem->GetItemDefinition();
	if ( pItemDef && pItemDef->GetNumStyles() )
	{
		pValueItem->CreateChildObject( "style" )->SetUInt32Value( pItem->GetStyle() );
	}

	if( !pItem->IsTradable() )
		pValueItem->CreateChildObject( "flag_cannot_trade" )->SetBoolValue( true );

	if( !pItem->IsUsableInCrafting() )
		pValueItem->CreateChildObject( "flag_cannot_craft" )->SetBoolValue( true );

	if( pItem->CustomAttributes().Count() > 0 )
	{
		const EUniverse universe = GGCHost()->GetUniverse();
		const GameItemSchema_t *pSchema = GEconManager()->GetItemSchema();
		CWebAPIValues *pValueAttrs = pValueItem->CreateChildArray( "attributes", "attribute" );
		FOR_EACH_VEC( pItem->CustomAttributes(), nAttr )
		{
			const CEconItem::attribute_t & attr = pItem->CustomAttributes()[nAttr];

			CWebAPIValues *pAttrValue = pValueAttrs->AddChildObjectToArray();
			pAttrValue->CreateChildObject( "defindex" )->SetUInt32Value( attr.m_unDefinitionIndex );
			pAttrValue->CreateChildObject( "value" )->SetUInt32Value( attr.m_value.asUint32 );
			if( !IS_NAN( attr.m_value.asFloat ) )
				pAttrValue->CreateChildObject( "float_value" )->SetDoubleValue( attr.m_value.asFloat );

			const CEconItemAttributeDefinition *pDefinition = pSchema->GetAttributeDefinition( attr.m_unDefinitionIndex );
			if ( pDefinition->GetDescriptionFormat() == ATTDESCFORM_VALUE_IS_ACCOUNT_ID )
			{
				CSteamID steamIDPlayer( attr.m_value.asUint32, universe, k_EAccountTypeIndividual );
				CAccountDetails *pAccountDetails = m_pGC->YieldingGetAccountDetails( steamIDPlayer );
				if ( pAccountDetails )
				{
					CWebAPIValues *pAccountInfo = pAttrValue->CreateChildObject( "account_info" );
					if ( pAccountInfo )
					{
						pAccountInfo->SetChildUInt64Value( "steamid", steamIDPlayer.ConvertToUint64() );
						pAccountInfo->SetChildStringValue( "personaname", pAccountDetails->GetPersonaName() );
					}
				}
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: WebAPI GetSchema handler class
//-----------------------------------------------------------------------------
class CEconGetSchemaJob : public CWebAPIJob
{
public:
	CEconGetSchemaJob( CGCEcon *pGC ) : CWebAPIJob( pGC ) {}
	virtual ~CEconGetSchemaJob() {}

	BEGIN_WEBAPI_JOB_VERSION_ADAPTERS( "IEconItems", "GetSchema" )
		WEBAPI_JOB_VERSION_ADAPTER( 1, BYieldingHandleGetSchemaV001 )
	END_WEBAPI_JOB_VERSION_ADAPTERS()

	bool BYieldingHandleGetSchemaV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse );

};

REG_WEBAPI_JOB( CGCEcon, CEconGetSchemaJob, "CEconGetSchemaJob", k_EServerTypeGC ) 

extern const char *g_Capabilities[NUM_ITEM_CAPS];

//-----------------------------------------------------------------------------
// Purpose: Populate a capabilities object in the output
//-----------------------------------------------------------------------------
static void RenderCapability( item_capabilities_t capsBitfield, CWebAPIValues *pOutCaps )
{
	for( uint32 unBit = 0; unBit < NUM_ITEM_CAPS; unBit++ )
	{
		if( 0 != ( capsBitfield & 1<<unBit ) )
		{
			pOutCaps->SetChildBoolValue( g_Capabilities[unBit], true );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Handler for v001 of GetSchema
//-----------------------------------------------------------------------------
bool CEconGetSchemaJob::BYieldingHandleGetSchemaV001( CHTTPRequest *pHTTPRequest, CWebAPIResponse *pAPIResponse )
{
	if( pHTTPRequest->GetRequestHeaderTimeValue( "if-modified-since", 0 ) >= GEconManager()->GetItemsGameLastModified() )
	{
		pAPIResponse->SetStatusCode( k_EHTTPStatusCode304NotModified );
		return true;
	}

	pAPIResponse->SetStatusCode( k_EHTTPStatusCode200OK );
	CWebAPIValues *pRoot = pAPIResponse->CreateRootValue( "result" );
	pRoot->CreateChildObject( "status" )->SetInt32Value( k_EResultOK );
	pAPIResponse->SetLastModified( GEconManager()->GetItemsGameLastModified() );

	ELanguage eLang = k_Lang_None;
	const char *pchLanguage = pHTTPRequest->GetGETParamString( "language", "" );
	if( *pchLanguage )
	{
		eLang = PchLanguageICUCodeToELanguage( pchLanguage );
	}

	GameItemSchema_t *pSchema = GEconManager()->GetItemSchema();

	const char *szItemsGameURL = GEconManager()->GetItemsGameURL();
	if ( szItemsGameURL && szItemsGameURL[0] )
	{
		pRoot->SetChildStringValue( "items_game_url", szItemsGameURL );
	}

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

	// add the origins
	CWebAPIValues *pOriginNames = pRoot->CreateChildArray( "originNames", "originName" );
	for ( int i = 0; i < kEconItemOrigin_Max; i++ )
	{
		const char *pszOriginName = PchNameFromeEconItemOrigin( (eEconItemOrigin) i );
		if ( pszOriginName )
		{
			CWebAPIValues *pOriginName = pOriginNames->AddChildObjectToArray();
			pOriginName->SetChildInt32Value( "origin", i );
			pOriginName->SetChildStringValue( "name", pszOriginName );
		}
	}

	// add the items
	CWebAPIValues *pItemDefns = pRoot->CreateChildArray( "items", "item" );
	FOR_EACH_MAP( pSchema->GetItemDefinitionMap(), nDefn )
	{
		const GameItemDefinition_t *pDefn = dynamic_cast<GameItemDefinition_t *>( pSchema->GetItemDefinitionMap()[nDefn] );
		if ( !pDefn )
			continue;

		CWebAPIValues *pOutDefn = pItemDefns->AddChildObjectToArray();

		pOutDefn->CreateChildObject( "name" )->SetStringValue( pDefn->GetDefinitionName() );
		pOutDefn->CreateChildObject( "defindex" )->SetInt32Value( pDefn->GetDefinitionIndex() );
		pOutDefn->CreateChildObject( "item_class")->SetStringValue( pDefn->GetItemClass() );

		AddLocalizedString( pOutDefn, "item_type_name", pDefn->GetItemTypeName(), eLang );
		AddLocalizedString( pOutDefn, "item_name", pDefn->GetItemBaseName(), eLang );
		AddLocalizedString( pOutDefn, "item_description", pDefn->GetItemDesc(), eLang, false );

		pOutDefn->CreateChildObject( "proper_name" )->SetBoolValue( pDefn->HasProperName() );
#ifdef TF_GC_DLL
		if( pSchema->GetLoadoutStrings().IsValidIndex( pDefn->GetDefaultLoadoutSlot() ) )
			pOutDefn->CreateChildObject( "item_slot")->SetStringValue( GEconManager()->GetItemSchema()->GetLoadoutStrings()[ pDefn->GetDefaultLoadoutSlot() ] );
		pOutDefn->CreateChildObject( "model_player")->SetStringValue( pDefn->GetPlayerDisplayModel( 0 ) );
#else
		pOutDefn->CreateChildObject( "item_slot")->SetStringValue( pDefn->GetDefaultLoadoutSlot() >= 0 ? GEconManager()->GetItemSchema()->GetLoadoutStrings()[ pDefn->GetDefaultLoadoutSlot() ] : "invalid" );
#endif // TF_GC_DLL

		pOutDefn->CreateChildObject( "item_quality")->SetInt32Value( pDefn->GetQuality() );
		pOutDefn->CreateChildObject( "image_inventory")->SetStringValue( pDefn->GetInventoryImage() );

		pOutDefn->CreateChildObject( "min_ilevel" )->SetInt32Value( pDefn->GetMinLevel() );
		pOutDefn->CreateChildObject( "max_ilevel" )->SetInt32Value( pDefn->GetMaxLevel() );

		pOutDefn->CreateChildObject( "image_url" )->SetStringValue( pDefn->GetIconURLSmall() );
		pOutDefn->CreateChildObject( "image_url_large" )->SetStringValue( pDefn->GetIconURLLarge() );

		const char *pchDropType = pDefn->GetRawDefinition()->GetString( "drop_type", NULL );
		if( pchDropType )
		{
			pOutDefn->CreateChildObject( "drop_type" )->SetStringValue( pchDropType );
		}

		const char *pchItemSet = pDefn->GetRawDefinition()->GetString( "item_set", NULL );
		if( pchItemSet )
		{
			pOutDefn->CreateChildObject( "item_set" )->SetStringValue( pchItemSet );
		}

		const char *pchHolidayRestriction = pDefn->GetRawDefinition()->GetString( "holiday_restriction", NULL );
		if( pchHolidayRestriction )
		{
			pOutDefn->CreateChildObject( "holiday_restriction" )->SetStringValue( pchHolidayRestriction );
		}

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

		if( pDefn->GetCapabilities()  != ITEM_CAP_NONE )
		{
			CWebAPIValues *pCaps = pOutDefn->CreateChildObject( "capabilities" );
			RenderCapability( pDefn->GetCapabilities(), pCaps );
		}

		// if the item is a tool show the tools data
		const IEconTool *pEconTool = pDefn->GetEconTool();
		if( pEconTool )
		{
			CWebAPIValues *pOutToolData = pOutDefn->CreateChildObject( "tool" );
			
			pOutToolData->SetChildStringValue( "type", pEconTool->GetTypeName() );

			if( pEconTool->GetUseString() && pEconTool->GetUseString()[0] )
			{
				AddLocalizedString( pOutToolData, "use_string", pEconTool->GetUseString(), eLang );
			}
			if( pEconTool->GetUsageRestriction() && pEconTool->GetUsageRestriction()[0] )
			{
				pOutToolData->SetChildStringValue( "restriction", pEconTool->GetUsageRestriction() );
			}

			if( pEconTool->GetCapabilities() != ITEM_CAP_NONE )
			{
				CWebAPIValues *pCaps = pOutToolData->CreateChildObject( "usage_capabilities" );
				RenderCapability( pEconTool->GetCapabilities(), pCaps );
			}
		}

		// If the item has styles defined, report the possible styles.
		if ( pDefn->GetNumStyles() )
		{
			CWebAPIValues *pDestStyles = pOutDefn->CreateChildArray( "styles", "style" );
			for ( style_index_t i=0; i<pDefn->GetNumStyles(); i++ )
			{
				const CEconStyleInfo *pStyle = pDefn->GetStyleInfo( i );
				Assert( pStyle );

				CWebAPIValues *pDestStyle = pDestStyles->AddChildObjectToArray();
				AddLocalizedString( pDestStyle, "name", pStyle->GetName(), eLang );

				if ( pStyle->GetAdditionalHideBodygroups().Count() > 0 )
				{
					CWebAPIValues *pOutAdditionalHideBodygroups = pDestStyle->CreateChildObject( "additional_hidden_bodygroups" );
					FOR_EACH_VEC( pStyle->GetAdditionalHideBodygroups(), i )
					{
						pOutAdditionalHideBodygroups->SetChildInt32Value( pStyle->GetAdditionalHideBodygroups()[i], 1 );
					}
				}
			}
		}

#ifdef TF_GC_DLL
		// just skip used_by_classes for items everyone can use
		if( !pDefn->CanBeUsedByAllClasses() )
		{
			int nClass = 1;
			bool bPerClassSlots = false;

			// skip "civilian" in the loop because it isn't a real class
			CWebAPIValues *pUsableBy = pOutDefn->CreateChildArray( "used_by_classes", "class" );
			for( nClass = 1; nClass < ( LOADOUT_COUNT - 1 ); nClass++ )
			{
				if( pDefn->CanBeUsedByClass( nClass ) )
				{
					pUsableBy->AddChildObjectToArray()->SetStringValue( GEconManager()->GetItemSchema()->GetClassUsabilityStrings()[ nClass ] );

					int nSlot = pDefn->GetLoadoutSlot( nClass );
					if ( ( nSlot != LOADOUT_POSITION_INVALID ) && ( nSlot != pDefn->GetDefaultLoadoutSlot() ) )
					{
						bPerClassSlots = true;
					}
				}
			}

			if ( bPerClassSlots )
			{
				CWebAPIValues *pPerClassSlots = pOutDefn->CreateChildObject( "per_class_loadout_slots" );
				for( nClass = 1; nClass < ( LOADOUT_COUNT - 1 ); nClass++ )
				{
					if( pDefn->CanBeUsedByClass( nClass ) )
					{
						int nSlot = pDefn->GetLoadoutSlot( nClass );
						if ( nSlot != LOADOUT_POSITION_INVALID  )
						{
							pPerClassSlots->SetChildStringValue( GEconManager()->GetItemSchema()->GetClassUsabilityStrings()[ nClass ], GEconManager()->GetItemSchema()->GetLoadoutStrings()[ nSlot ] );
						}
					}
				}
			}
		}
#endif // TF_GC_DLL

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
		if( !pDefn->IsHidden() || pDefn->BForceWebSchemaOutput() )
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
		pOutDefn->SetChildBoolValue( "stored_as_integer", pDefn->IsStoredAsInteger() );
	}

	// add the item sets
	CWebAPIValues *pItemSets = pRoot->CreateChildArray( "item_sets", "item_set" );
	FOR_EACH_MAP( pSchema->GetItemSets(), nDefn )
	{
		const CEconItemSetDefinition *pItemSetDefn = &pSchema->GetItemSets()[nDefn];
		CWebAPIValues *pOutDefn = pItemSets->AddChildObjectToArray();

		pOutDefn->SetChildStringValue( "item_set", pItemSetDefn->m_pszName );

		if( pItemSetDefn->m_pszLocalizedName && pItemSetDefn->m_pszLocalizedName[0] )
		{
			if( eLang == k_Lang_None )
			{
				pOutDefn->SetChildStringValue( "name", pItemSetDefn->m_pszLocalizedName );
			}
			else
			{
				pOutDefn->SetChildStringValue( "name", GGCGameBase()->LocalizeToken( pItemSetDefn->m_pszLocalizedName, eLang ) );
			}
		}

		// bundle for the set
		if ( pItemSetDefn->m_iBundleItemDef > 0 )
		{
			const CEconItemDefinition *pTempDefn = pSchema->GetItemDefinition( pItemSetDefn->m_iBundleItemDef );
			if ( pTempDefn )
			{
				pOutDefn->SetChildStringValue( "store_bundle", pTempDefn->GetDefinitionName() );
			}
		}

		// items for the set
		if( pItemSetDefn->m_iItemDefs.Count() > 0 )
		{
			CWebAPIValues *pOutDefnItems = pOutDefn->CreateChildArray( "items", "item" );
			for ( int i = 0 ; i < pItemSetDefn->m_iItemDefs.Count() ; i++ )
			{
				const CEconItemDefinition *pTempDefn = pSchema->GetItemDefinition( pItemSetDefn->m_iItemDefs[i] );
				if ( pTempDefn )
				{
					pOutDefnItems->AddChildObjectToArray()->SetStringValue( pTempDefn->GetDefinitionName() );
				}
			}
		}

		// attributes for the set
		if( pItemSetDefn->m_iAttributes.Count() > 0 )
		{
			CWebAPIValues *pOutAttributes = pOutDefn->CreateChildArray( "attributes", "attribute" );
			for ( int i = 0 ; i < pItemSetDefn->m_iAttributes.Count() ; i++ )
			{
				const CEconItemAttributeDefinition *pTempDefn = pSchema->GetAttributeDefinition( pItemSetDefn->m_iAttributes[i].m_iAttribDefIndex );
				if ( pTempDefn )
				{
					CWebAPIValues *pOutDefnAttrib = pOutAttributes->AddChildObjectToArray();
					pOutDefnAttrib->SetChildStringValue( "name", pTempDefn->GetDefinitionName() );
					pOutDefnAttrib->SetChildStringValue( "class", pTempDefn->GetAttributeClass() );
					pOutDefnAttrib->SetChildDoubleValue( "value", pItemSetDefn->m_iAttributes[i].m_flValue );
				}
			}
		}
	}

	// add the recipes
#if 0
	CWebAPIValues *pRecipeDefns = pRoot->CreateChildArray( "recipes", "recipe" );
	FOR_EACH_MAP( pSchema->GetRecipeDefinitionMap(), nDefn )
	{
		const CEconCraftingRecipeDefinition *pDefn = &pSchema->GetRecipeDefinitionMap()[nDefn];
		CWebAPIValues *pOutDefn = pRecipeDefns->AddChildObjectToArray();

		pOutDefn->CreateChildObject( "client_display_output_name" )->SetStringValue( pDefn->GetName() );	// localize
		pOutDefn->CreateChildObject( "client_display_input_name" )->SetStringValue( pDefn->GetName() );	// localize

		pOutDefn->CreateChildObject( "name" )->SetStringValue( pDefn->GetName() );					// localize
		pOutDefn->CreateChildObject( "n_A" )->SetStringValue( pDefn->GetName_A() );					// localize
		pOutDefn->CreateChildObject( "desc_inputs" )->SetStringValue( pDefn->GetDescInputs() );		// localize
		pOutDefn->CreateChildObject( "desc_outputs" )->SetStringValue( pDefn->GetDescOutputs() );	// localize
		pOutDefn->CreateChildObject( "di_A" )->SetStringValue( pDefn->GetDescI_A() );				// localize (maybe)
		pOutDefn->CreateChildObject( "di_B" )->SetStringValue( pDefn->GetDescI_B() );				// localize (maybe)
		pOutDefn->CreateChildObject( "di_C" )->SetStringValue( pDefn->GetDescI_C() );				// localize
		pOutDefn->CreateChildObject( "do_A" )->SetStringValue( pDefn->GetDescO_A() );				// localize (maybe)
		pOutDefn->CreateChildObject( "do_B" )->SetStringValue( pDefn->GetDescO_B() );				// localize (maybe)
		pOutDefn->CreateChildObject( "do_C" )->SetStringValue( pDefn->GetDescO_C() );				// localize
		pOutDefn->CreateChildObject( "always_known" )->SetBoolValue( pDefn->IsAlwaysKnown() );

		struct OutputItemSelectionCriteria
		{
			static void OutputList ( CWebAPIValues *pParent, const CUtlVector<CItemSelectionCriteria>& vecCriteria )
			{
				FOR_EACH_VEC( vecCriteria, i )
				{
					OutputItemSelectionCriteria::Output( pOutDefn->AddChildObjectToArray(), vecCriteria[i] );
				}
			}

			static void Output ( CWebAPIValues *pCriteria, const CItemSelectionCriteria& criteria )
			{
				if ( criteria.BItemLevelSet() )
				{
					pCriteria->CreateChildObject( "item_level" )->SetUInt32Value( criteria.GetItemLevel() );
				}

				if ( criteria.BQualitySet() )
				{
					pCriteria->CreateChildObject( "quality" )->SetInt32Value( criteria.GetQuality() );
				}

				
			}
		};

		OutputItemSelectionCriteria::OutputList( pOutDefn->AddChildObjectToArray(), pDefn->GetInputItems() );
		OutputItemSelectionCriteria::OutputList( pOutDefn->AddChildObjectToArray(), pDefn->GetOutputItems() );
	}
#endif

	// add information about particle systems
	CWebAPIValues *pParticleDefns = pRoot->CreateChildArray( "attribute_controlled_attached_particles", "particle" );
	FOR_EACH_MAP( GEconManager()->GetItemSchema()->GetAttributeControlledParticleSystems(), nDefn )
	{
		const attachedparticlesystem_t & defn = GEconManager()->GetItemSchema()->GetAttributeControlledParticleSystems()[nDefn];

		CWebAPIValues *pChild = pParticleDefns->AddChildObjectToArray();

		pChild->SetChildStringValue( "system", defn.pszSystemName  );
		pChild->SetChildInt32Value( "id", defn.nSystemID  );
		pChild->SetChildBoolValue( "attach_to_rootbone", defn.bFollowRootBone  );

		if ( defn.pszAttachmentName && defn.pszAttachmentName[0] )
		{
			pChild->SetChildStringValue( "attachment", defn.pszAttachmentName  );
		}

		AddLocalizedString( pChild, "name", CFmtStr( "#Attrib_Particle%i", defn.nSystemID ), eLang );
	}

#ifdef TF_GC_DLL
	// High-level category to hold the kill eater rankings/kill score requirements.
	CWebAPIValues *pKillEaterValues = NULL;

	// High-level category to hold the all rank-up score requirements.
	CWebAPIValues *pItemLevelsCategory =  pRoot->CreateChildArray( "item_levels", "item_level" );

	const CTFItemSchema::LevelBlockDict_t& LevelBlockDict = pSchema->GetItemLevelingDataDict();
	FOR_EACH_DICT_FAST( LevelBlockDict, j )
	{
		const char *pszLevelBlockName = LevelBlockDict.GetElementName( j );
		const CUtlVector<CItemLevelingDefinition> *pLevelingData = LevelBlockDict[j];
		
		// Create a new-subsection within "item_levels" to hold this particular leveling tree.
		CWebAPIValues *pLevelNameBlock = pItemLevelsCategory->AddChildObjectToArray();
		pLevelNameBlock->SetChildStringValue( "name", pszLevelBlockName );
		
		CWebAPIValues *pLevelNameBlockArray = pLevelNameBlock->CreateChildArray( "levels", "level" );
		
		// Do we want to dump this block out later as a separate high-level section?
		if ( stricmp( pszLevelBlockName, KILL_EATER_RANK_LEVEL_BLOCK_NAME ) == 0 )
		{
			pKillEaterValues = pLevelNameBlockArray;
		}

		FOR_EACH_VEC( (*pLevelingData), i )
		{
			const CItemLevelingDefinition& defn = (*pLevelingData)[i];
			
			CWebAPIValues *pChild = pLevelNameBlockArray->AddChildObjectToArray();

			pChild->SetChildInt32Value( "level", defn.GetLevel() );
			pChild->SetChildInt32Value( "required_score", defn.GetRequiredScore() );

			AddLocalizedString( pChild, "name", defn.GetNameLocalizationKey(), eLang );
		}
	}

	// Hack to preserve previous formatting for WebAPI callers -- we put kill-eater strings in their
	// own top-level section and everything else in the "item_levels" section.
	if ( pKillEaterValues )
	{
		CWebAPIValues *pKillEaterBackwardsCompatabilitySection = pRoot->CreateChildArray( "kill_eater_ranks", "kill_eater_rank" );

		pKillEaterBackwardsCompatabilitySection->CopyFrom( pKillEaterValues );
	}

	// add the kill eater score types
	CWebAPIValues *pKillEaterScoreTypes = pRoot->CreateChildArray( "kill_eater_score_types", "kill_eater_score_type" );
	FOR_EACH_VEC( pSchema->GetKillEaterScoreTypes(), i )
	{
		const CTFItemSchema::kill_eater_score_type_t &scoreType = pSchema->GetKillEaterScoreTypes()[i];
		const char* pszTypeName = scoreType.m_pszTypeString;
		if( pszTypeName == NULL )
			continue;

		CWebAPIValues *pChild = pKillEaterScoreTypes->AddChildObjectToArray();
		pChild->SetChildInt32Value( "type", i );
		AddLocalizedString( pChild, "type_name", pszTypeName, eLang );
		pChild->SetChildStringValue( "level_data", scoreType.m_pszLevelBlockName ? scoreType.m_pszLevelBlockName : KILL_EATER_RANK_LEVEL_BLOCK_NAME );
	}
#endif // TF_GC_DLL

	return true;
}
