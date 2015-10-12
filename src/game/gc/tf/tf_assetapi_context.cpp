//========= Copyright 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "tf_gc.h"
#include "gcsdk/accountdetails.h"
#include "gcsdk/gcleaderboardapi.h"

#include "econ/econ_assetapi_context.h"

#include "econ_contribution.h"
#include "econ_game_account_server.h"
#include "tf_coach_rating.h"
#include "tf_duel_summary.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


enum ETFContext
{
	k_ETFContextRoot = k_EEConContextMax + 1,
	k_ETFContextCoachRating,
};

//-----------------------------------------------------------------------------
// Purpose: Map Contribution Context
//-----------------------------------------------------------------------------
class CEconContextMapContribution : public CEconContext
{
public:
	CEconContextMapContribution( CGCEcon *pGC ) :
	  CEconContext( pGC )
	  {
		  SetTypeID( CTFMapContribution::k_nTypeID );
		  SetCategories( k_EEconContextCategory_Backpack );
	  }

	virtual void GetCommands( CWebAPIValues* pEntry, CEconSharedObjectCache *pSOCache );
	virtual bool HandleCommand( const char* pchCommand, CEconSharedObjectCache *pSOCache, CHTTPRequest *pHTTPRequest, CFmtStr& sError );
	virtual bool BYldGetContextContents( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets, CLocalizationProvider & localizationProvider, bool bSupport );
	virtual bool BYieldingGetAssetClassInfo( CUtlDict< CUtlConstString > & dictValues, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider );

	bool BYieldingContributionsModifyCount( CFmtStr & sError, CGCSharedObjectCache *pBaseSOCache, uint32 unActorID, CHTTPRequest *pHTTPRequest );
	bool BYieldingContributionsUpdateLeaderboards( CFmtStr & sError, CGCSharedObjectCache *pBaseSOCache );
};
REG_ECON_CONTEXT( CGCEcon, CEconContextMapContribution, "Map Contributions", k_EEconContextMapContribution )

void CEconContextMapContribution::GetCommands( CWebAPIValues* pEntry, CEconSharedObjectCache *pSOCache )
{
	CWebAPIValues *pCommands = pEntry->CreateChildArray( "commands", "command" );

	// -----------------------
	// adjust quantity (per asset)
	// -----------------------
	CWebAPIValues *pCommand = pCommands->AddChildObjectToArray();
	pCommand->CreateChildObject( "name" )->SetStringValue( "Modify Count" );
	pCommand->SetChildBoolValue( "asset_command", true );
	pCommand->CreateChildObject( "description" )->SetStringValue( "Change the number of credited contributions" );

	// -- new quantity field --
	CWebAPIValues *pOptions = pCommand->CreateChildArray( "options", "option" );
	CWebAPIValues *pOption = pOptions->AddChildObjectToArray();

	pOption->CreateChildObject( "name" )->SetStringValue( "New Quantity" );
	pOption->CreateChildObject( "type" )->SetStringValue( "numeric" );
	pOption->CreateChildObject( "default" )->SetInt32Value( 0 );

	// -----------------------
	// update all leaderboards
	// -----------------------
	pCommand = pCommands->AddChildObjectToArray();
	pCommand->CreateChildObject( "name" )->SetStringValue( "Update Contribution Leaderboards" );
	pCommand->CreateChildObject( "description" )->SetStringValue( "Copy the current contribution values to the leaderboard for this user" );
}

bool CEconContextMapContribution::HandleCommand( const char* pchCommand, CEconSharedObjectCache *pSOCache, CHTTPRequest *pHTTPRequest, CFmtStr& sError )
{
	uint32 unActorID = pHTTPRequest->GetPOSTParamUInt32( "actorid", 0 );

	bool bSuccess = false;

	if ( !Q_stricmp( pchCommand, "Modify Count" ) )
	{
		bSuccess = BYieldingContributionsModifyCount( sError, pSOCache, unActorID, pHTTPRequest );
	}
	else if ( !Q_stricmp( pchCommand, "Update Contribution Leaderboards" ) )
	{
		bSuccess = BYieldingContributionsUpdateLeaderboards( sError, pSOCache );
	}

	return bSuccess;
}

bool CEconContextMapContribution::BYieldingContributionsModifyCount( CFmtStr & sError, CGCSharedObjectCache *pBaseSOCache, uint32 unActorID, CHTTPRequest *pHTTPRequest )
{
	CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache *)pBaseSOCache;

	uint64 ulID = pHTTPRequest->GetPOSTParamUInt64( "assetid", 0 );
	if( !ulID )
	{
		sError = "Missing ID";
		return false;
	}

	CGCSharedObjectTypeCache *pMapContributionTypeCache = pSOCache->GetTypeCache( CTFMapContribution::k_nTypeID );
	if ( !pMapContributionTypeCache )
	{
		sError.sprintf( "%s does not appear to have any map contributions", pSOCache->GetOwner().Render() );
		return false;
	}

	CTFMapContribution *pContribution = NULL;
	for ( uint32 i = 0; i < pMapContributionTypeCache->GetCount(); i++ )
	{
		CTFMapContribution *pTestContribution = assert_cast<CTFMapContribution *>( pMapContributionTypeCache->GetObject(i) );
		if ( pTestContribution->Obj().def_index() == ulID )
		{
			pContribution = pTestContribution;
			break;
		}
	}

	if( !pContribution )
	{
		sError.sprintf( "%s does not appear to own contribution for type %llu", pSOCache->GetOwner().Render(), ulID );
		return false;
	}

	int iAdjustment = pHTTPRequest->GetPOSTParamInt32( "New_Quantity", 0 );
	if ( iAdjustment <= 0 )
	{
		sError = "Missing/invalid adjustment value";
		return false;
	}

	// "delete" the item by changing its owner
	CSQLAccess sqlAccess;
	CSharedObjectTransaction transaction( sqlAccess, "BYieldingContributionsModifyCount" );
	
	// update this object
	transaction.AddManagedObject( pSOCache, pContribution );
	pContribution->Obj().set_contribution_level( iAdjustment );
	
	if( !transaction.BModifiedObject( pContribution, CSOTFMapContribution::kContributionLevelFieldNumber ) ||
		!transaction.BYieldingCommit() )
	{
		sError = "Unable to write transaction to the database";
		return false;
	}

	// if the transaction succeeded, update the leaderboard
	uint32 unLeaderboardID = GGCTF()->Leaderboard_GetForMapToken( pContribution->Obj().def_index() );
	if ( unLeaderboardID != 0 )
	{
		Leaderboard_YieldingSetScore( unLeaderboardID, pSOCache->GetOwner(), k_ELeaderboardUploadScoreMethodKeepBest, pContribution->Obj().contribution_level() );
	}

	return true;
}

bool CEconContextMapContribution::BYieldingContributionsUpdateLeaderboards( CFmtStr & sError, CGCSharedObjectCache *pBaseSOCache )
{
	CGCSharedObjectTypeCache *pMapContributionTypeCache = pBaseSOCache->GetTypeCache( CTFMapContribution::k_nTypeID );
	if ( !pMapContributionTypeCache )
	{
		sError.sprintf( "%s does not appear to have any map contributions", pBaseSOCache->GetOwner().Render() );
		return false;
	}

	for ( uint32 i = 0; i < pMapContributionTypeCache->GetCount(); i++ )
	{
		CTFMapContribution *pContribution = assert_cast<CTFMapContribution *>( pMapContributionTypeCache->GetObject(i) );
		Assert( pContribution );

		uint32 unLeaderboardID = GGCTF()->Leaderboard_GetForMapToken( pContribution->Obj().def_index() );
		if ( unLeaderboardID != 0 )
		{
			Leaderboard_YieldingSetScore( unLeaderboardID, pBaseSOCache->GetOwner(), k_ELeaderboardUploadScoreMethodKeepBest, pContribution->Obj().contribution_level() );
		}
	}

	return true;
}

bool CEconContextMapContribution::BYldGetContextContents( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets, CLocalizationProvider & localizationProvider, bool bSupport )
{
	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CTFMapContribution::k_nTypeID );
	for( uint32 unObject = 0; unObject < pTypeCache->GetCount(); unObject++ )
	{
		CTFMapContribution *pMap = (CTFMapContribution *)pTypeCache->GetObject( unObject );

		CWebAPIValues *pOutputMap = pAssets->AddChildObjectToArray();
		pOutputMap->CreateChildObject( "id" )->SetUInt64Value( pMap->Obj().def_index() );

		CWebAPIValues *pClass = pOutputMap->CreateChildArray( "class", "e" );
		AddClassEntry( pClass, "mapcontribution", pMap->Obj().def_index() );
		AddClassEntry( pClass, "mapcontribution_level", pMap->Obj().contribution_level(), true );
	}

	return true;
}

bool CEconContextMapContribution::BYieldingGetAssetClassInfo( CUtlDict< CUtlConstString > & dictValues, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider )
{
	int nIndex = dictValues.Find( "mapcontribution" );
	if( !dictValues.IsValidIndex( nIndex ) )
		return false;

	int nDefIndex = Q_atoi( dictValues[ nIndex ].Get() );
	const CEconItemDefinition *pDefn = GEconManager()->GetItemSchema()->GetItemDefinition( nDefIndex );
	if( !pDefn )
		return false;

	pAsset->CreateChildObject( "icon_url" )->SetStringValue( pDefn->GetIconURLSmall() );
	pAsset->CreateChildObject( "name" )->SetStringValue( GGCGameBase()->LocalizeToken( pDefn->GetItemBaseName(), k_Lang_English ) );

	CWebAPIValues *pDesc = pAsset->CreateChildArray( "descriptions", "description" );
	nIndex = dictValues.Find( "mapcontribution_level" );
	if( dictValues.IsValidIndex( nIndex ) )
		AddAssetDescription( pDesc, "Level", CFmtStr( "Contribution Level %s", dictValues[ nIndex ] ) );
	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Game Servers Context
//-----------------------------------------------------------------------------
class CEconContextGameServers : public CEconContext
{
public:
	CEconContextGameServers( CGCEcon *pGC ) : CEconContext( pGC )
	{
		SetTypeID( CEconGameServerAccount::k_nTypeID );
		SetCategories( k_EEconContextCategory_Backpack );
	}

	virtual void GetCommands( CWebAPIValues* pEntry, CEconSharedObjectCache *pSOCache );
	virtual bool HandleCommand( const char* pchCommand, CEconSharedObjectCache *pSOCache, CHTTPRequest *pHTTPRequest, CFmtStr& sError );
	virtual bool BYldGetContextContents( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets, CLocalizationProvider & localizationProvider, bool bSupport );
	virtual bool BYieldingGetAssetClassInfo( CUtlDict< CUtlConstString > & dictValues, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider );

private:
	bool BYieldingOwnedGameServerAdd( CFmtStr & sError, CGCSharedObjectCache *pSOCache, uint32 unActorID, CHTTPRequest *pHTTPRequest );
	bool BYieldingChangeGameServerPermissions( CFmtStr & sError, CGCSharedObjectCache *pSOCache, uint32 unActorID, CHTTPRequest *pHTTPRequest, bool bEnable );
};
REG_ECON_CONTEXT( CGCEcon, CEconContextGameServers, "Owned Game Servers", k_EEConContextOwnedGameServers )

void CEconContextGameServers::GetCommands( CWebAPIValues* pEntry, CEconSharedObjectCache *pSOCache )
{
	CWebAPIValues *pCommands = pEntry->CreateChildArray( "commands", "command" );

	// add new command
	CWebAPIValues *pCommand = pCommands->AddChildObjectToArray();
	pCommand->CreateChildObject( "name" )->SetStringValue( "Add New" );
	pCommand->CreateChildObject( "description" )->SetStringValue( "Adds a new game server to the account." );

	CEconSharedObjectCache *pEconSOCache = (CEconSharedObjectCache*) pSOCache;
	CEconGameAccount *pGameAccount = pEconSOCache->GetGameAccount();
	// game server enable/disable
	pCommand = pCommands->AddChildObjectToArray();
	pCommand->CreateChildObject( "name" )->SetStringValue( ( pGameAccount->Obj().m_unFlags & kGameAccountFlags_OwnedGameServersDisabled ) != 0 ? "Enable Game Servers" : "Disable Game Servers" );
	pCommand->CreateChildObject( "description" )->SetStringValue( "Enable/Disable game servers for this account" );
}

bool CEconContextGameServers::BYldGetContextContents( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets, CLocalizationProvider & localizationProvider, bool bSupport )
{
	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconGameServerAccount::k_nTypeID );
	if ( pTypeCache != NULL )
	{
		for ( uint32 unObject = 0; unObject < pTypeCache->GetCount(); ++unObject )
		{
			CEconGameServerAccount *pAccount = (CEconGameServerAccount*)pTypeCache->GetObject( unObject );
			const CSchGameServerAccount &account = pAccount->Obj();

			CWebAPIValues *pOutput = pAssets->AddChildObjectToArray();

			uint64 ulGameserverID = ( (uint64)(pSOCache->GetOwner().GetAccountID()) << 32 ) | account.m_unAccountID;
			pOutput->CreateChildObject( "id" )->SetUInt64Value( ulGameserverID );
			CWebAPIValues *pClass = pOutput->CreateChildArray( "class", "e" );
			AddClassEntry( pClass, "game_server", ulGameserverID );

		}
	}

	return true;

}

bool CEconContextGameServers::BYieldingGetAssetClassInfo( CUtlDict< CUtlConstString > & dictValues, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider )
{
	int nIndex = dictValues.Find( "game_server" );
	if( !dictValues.IsValidIndex( nIndex ) )
		return false;

	uint64 ulGameserverID = Q_atoui64( dictValues[ nIndex ].Get() );

	// set this appearance to expire immediately
	pAsset->SetChildStringValue( "cache_expiration", CRTime::RTime32ToRFC3339UTCString( CRTime::RTime32TimeCur() ) );

	CSteamID steamID( 0xFFFFFFFF & ( ulGameserverID >> 32 ), GGCHost()->GetUniverse(), k_EAccountTypeIndividual );

	CTFSharedObjectCache *pSOCache = GGCTF()->YieldingFindOrLoadTFSOCache( steamID );
	if( !pSOCache )
		return false;

	uint32 unGameserverAccountID = 0xFFFFFFFF & ulGameserverID;
	CEconGameServerAccount *pGSAccount = NULL;
	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconGameServerAccount::k_nTypeID );
	if ( pTypeCache != NULL )
	{
		for ( uint32 unObject = 0; unObject < pTypeCache->GetCount(); ++unObject )
		{
			CEconGameServerAccount *pTestAccount = (CEconGameServerAccount*)pTypeCache->GetObject( unObject );
			if( pTestAccount->Obj().m_unAccountID  == unGameserverAccountID )
			{
				pGSAccount = pTestAccount;
				break;
			}
		}
	}

	if( !pGSAccount )
		return false;

	const CSchGameServerAccount &account = pGSAccount->Obj();
	CWebAPIValues *pDesc = pAsset->CreateChildArray( "descriptions", "description" );
	AddAssetDescription( pDesc, "Scores (week)", CFmtStr( "Scores (week) [ %d | %d | %d | %d | %d | %d | %d ]", account.m_iScoreSun, account.m_iScoreMon, account.m_iScoreTue, account.m_iScoreWed, account.m_iScoreThu, account.m_iScoreFri, account.m_iScoreSat ) );

	switch ( account.m_eOrigin )
	{
	case kGSAOrigin_Player:	   
		AddAssetDescription( pDesc, "Created by", "Created by Player" );
		break;
	case kGSAOrigin_Support:
		AddAssetDescription( pDesc, "Created by", "Created by Customer Support" );
		break;
	case kGSAOrigin_AutoRegister:
		AddAssetDescription( pDesc, "Created by", "Automatically registered" );
		break;
	}
	AddAssetDescription( pDesc, "creation time", CFmtStr( "Created at %s", CRTime::RTime32ToString( account.m_rtime32Created ) ) );
	pAsset->CreateChildObject( "icon_url" )->SetStringValue( "" );
	pAsset->CreateChildObject( "name" )->SetStringValue( "Game Server" );
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Game server context command handler.
//-----------------------------------------------------------------------------
bool CEconContextGameServers::HandleCommand( const char* pchCommand, CEconSharedObjectCache *pSOCache, CHTTPRequest *pHTTPRequest, CFmtStr& sError )
{
	uint32 unActorID = pHTTPRequest->GetPOSTParamUInt32( "actorid", 0 );

	bool bSuccess = false;

	if ( !Q_stricmp( pchCommand, "Add New" ) )
	{
		bSuccess = BYieldingOwnedGameServerAdd( sError, pSOCache, unActorID, pHTTPRequest );
	}
	else if ( !Q_stricmp( pchCommand, "Enable Game Servers" ) )
	{
		bSuccess = BYieldingChangeGameServerPermissions( sError, pSOCache, unActorID, pHTTPRequest, true );
	}
	else if ( !Q_stricmp( pchCommand, "Disable Game Servers" ) )
	{
		bSuccess = BYieldingChangeGameServerPermissions( sError, pSOCache, unActorID, pHTTPRequest, false );
	}

	return bSuccess;
}

//-----------------------------------------------------------------------------
// Purpose: Runs the add new game server command
//-----------------------------------------------------------------------------
bool CEconContextGameServers::BYieldingOwnedGameServerAdd( CFmtStr & sError, CGCSharedObjectCache *pSOCache, uint32 unActorID, CHTTPRequest *pHTTPRequest )
{
	CEconGameServerAccount *pGameServerAccount = new CEconGameServerAccount();
	pGameServerAccount->Obj().m_unAccountID = GGCTF()->GetNextGameServerAccountID();
	pGameServerAccount->Obj().m_unOwnerAccountID = pSOCache->GetOwner().GetAccountID();

	// Create a randomized token using all printable ASCII characters.
	char identityToken[16];
	GameServerAccount_GenerateIdentityToken( identityToken, ARRAYSIZE( identityToken ) );
	WRITE_VAR_CHAR_FIELD( pGameServerAccount->Obj(), m_identityToken, identityToken );
	pGameServerAccount->Obj().m_unFlags = 0;
	pGameServerAccount->Obj().m_eOrigin = kGSAOrigin_Support;
	pGameServerAccount->Obj().m_rtime32Created = CRTime::RTime32TimeCur();

	CSQLAccess sqlAccess;
	bool bSuccess = sqlAccess.BBeginTransaction( "AddGameServer" );

	bSuccess &= pGameServerAccount->BYieldingAddInsertToTransaction( sqlAccess );
	bSuccess &= sqlAccess.BCommitTransaction();

	if ( bSuccess )
	{
		pSOCache->AddObject( pGameServerAccount );
	}
	else
	{
		delete pGameServerAccount;
	}

	return bSuccess;
}

//-----------------------------------------------------------------------------
// Purpose: Enable/Disable game server permissions
//-----------------------------------------------------------------------------
bool CEconContextGameServers::BYieldingChangeGameServerPermissions( CFmtStr & sError, CGCSharedObjectCache *pSOCache, uint32 unActorID, CHTTPRequest *pHTTPRequest, bool bEnable )
{
	bool bSuccess = false;

	CEconSharedObjectCache *pEconSOCache = (CEconSharedObjectCache*)pSOCache;
	CEconGameAccount *pGameAccount = pEconSOCache->GetGameAccount();
	if ( pGameAccount )
	{
		if ( bEnable )
		{
			pGameAccount->Obj().m_unFlags &= ~kGameAccountFlags_OwnedGameServersDisabled;
		}
		else
		{
			pGameAccount->Obj().m_unFlags |= kGameAccountFlags_OwnedGameServersDisabled;
		}
		pSOCache->DirtyObjectField( pGameAccount, CSchGameAccount::k_iField_unFlags );
		m_pGCEcon->AddCacheToWritebackQueue( pSOCache );
		bSuccess = true;
	}

	return bSuccess;
}

//-----------------------------------------------------------------------------
// Purpose: Duels Context
//-----------------------------------------------------------------------------
class CEconContextDuels : public CEconContext
{
public:
	CEconContextDuels( CGCEcon *pGC ) :
	  CEconContext( pGC )
	  {
		  SetCategories( k_EEconContextCategory_History );
	  }

	  virtual bool GetUserHistory( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, RTime32 rtStart, RTime32 rtEnd );
};
REG_ECON_CONTEXT( CGCEcon, CEconContextDuels, "Duels", k_EEconContextDuels )

bool CEconContextDuels::GetUserHistory( const CSteamID & steamIDPlayer, CWebAPIValues *pRoot, RTime32 rtStart, RTime32 rtEnd )
{
	static const char *pchWhere = " ( AccountIDInitiator = ? OR AccountIDInitiator = ? ) AND TimeStamp >= ? AND TimeStamp < ? ";
	static CColumnSet csRead = CSET_FULL( CSchDuelHistory );

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( steamIDPlayer.GetAccountID() );
	sqlAccess.AddBindParam( steamIDPlayer.GetAccountID() );
	sqlAccess.AddBindParam( rtStart );
	sqlAccess.AddBindParam( rtEnd );
	CUtlVector< CSchDuelHistory > vecDuels;
	VERIFY_PARAM( sqlAccess.BYieldingReadRecordsWithWhereClause( &vecDuels, pchWhere, csRead ) );

	CWebAPIValues *pTransactions = pRoot->CreateChildArray( "transactions", "transaction" );
	FOR_EACH_VEC( vecDuels, nDuel )
	{
		CSchDuelHistory & schDuel = vecDuels[nDuel];

		CWebAPIValues *pTransaction = pTransactions->AddChildObjectToArray();
		pTransaction->CreateChildObject( "timestamp" )->SetUInt32Value( schDuel.m_RTime32Stamp );

		// who initiated this one?
		bool bThisPlayerInitiated = schDuel.m_unAccountIDInitiator == steamIDPlayer.GetAccountID();
		uint32 unThisPlayerScore = bThisPlayerInitiated ? schDuel.m_unScoreInitiator : schDuel.m_unScoreTarget;
		uint32 unOtherPlayerScore = !bThisPlayerInitiated ? schDuel.m_unScoreInitiator : schDuel.m_unScoreTarget;

		CFmtStr sAction;
		if( schDuel.m_eDuelEndReason == kDuelEndReason_DuelOver )
		{
			// see if this player won
			if( unThisPlayerScore > unOtherPlayerScore )
				sAction = "Duel: Won";
			else
				sAction = "Duel: Lost";
		}
		else
		{
			sAction.sprintf( "Duel: %s", PchNameFromeDuelEndReason( (eDuelEndReason)schDuel.m_eDuelEndReason ) );
		}
		pTransaction->CreateChildObject( "action" )->SetStringValue( sAction );

		CSteamID steamIDPartner( bThisPlayerInitiated ? schDuel.m_unAccountIDTarget : schDuel.m_unAccountIDInitiator, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		pTransaction->CreateChildObject( "partner_steamid" )->SetUInt64Value( steamIDPartner.ConvertToUint64() );

		CWebAPIValues *pAuditRecords = pTransaction->CreateChildArray( "records", "record" );

		CWebAPIValues *pRecord = pAuditRecords->AddChildObjectToArray();
		pRecord->CreateChildObject( "action" )->SetStringValue( "Score" );
		pRecord->CreateChildObject( "name" )->SetStringValue( CFmtStr( "%d - %d", unThisPlayerScore, unOtherPlayerScore ) );
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Coach Rating
//-----------------------------------------------------------------------------
class CContextCoachRating : public CEconContext
{
public:
	CContextCoachRating( CGCEcon *pGC ) : CEconContext( pGC )
	{
		SetTypeID( CTFCoachRating::k_nTypeID );
		SetCategories( k_EEconContextCategory_Backpack );
	}

	virtual bool BYldGetContextContents( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets, CLocalizationProvider & localizationProvider, bool bSupport );
	virtual bool BYieldingGetAssetClassInfo( CUtlDict< CUtlConstString > & dictValues, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider );
};

REG_ECON_CONTEXT( CGCEcon, CContextCoachRating, "Coach Rating", k_ETFContextCoachRating )

bool CContextCoachRating::BYldGetContextContents( CEconSharedObjectCache *pSOCache, CWebAPIValues *pAssets, CLocalizationProvider & localizationProvider, bool bSupport )
{
	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CTFCoachRating::k_nTypeID );
	if ( pTypeCache != NULL )
	{
		for( uint32 unObject = 0; unObject < pTypeCache->GetCount(); unObject++ )
		{
			CTFCoachRating *pAsset = (CTFCoachRating *)pTypeCache->GetObject( unObject );

			CAccountDetails *pAccountDetails = GGCGameBase()->YieldingGetAccountDetails( CSteamID( pAsset->Obj().m_unAccountIDStudent, 1, GGCHost()->GetUniverse(), k_EAccountTypeIndividual ) );
			if( !pAccountDetails )
				continue;

			CWebAPIValues *pOutputMap = pAssets->AddChildObjectToArray();

			CWebAPIValues *pClass = pOutputMap->CreateChildArray( "class", "e" );
			AddClassEntry( pClass, "coachrating", pAccountDetails->GetAccountName() );

			pOutputMap->CreateChildObject( "id" )->SetUInt64Value( pAsset->Obj().m_unAccountIDStudent );

			CWebAPIValues *pDesc = pOutputMap->CreateChildArray( "descriptions", "description" );
			AddAssetDescription( pDesc, "Rating", CFmtStr( "%s", pAsset->Obj().m_eRating != 0 ? "like" : "dislike" ) );
			AddAssetDescription( pDesc, "Coach Time", CRTime::RTime32ToString( pAsset->Obj().m_RTime32Stamp ) );
		}
	}

	return true;
}

bool CContextCoachRating::BYieldingGetAssetClassInfo( CUtlDict< CUtlConstString > & dictValues, CWebAPIValues *pAsset, CLocalizationProvider & localizationProvider )
{
	int nIndex = dictValues.Find( "coachrating" );
	if( !dictValues.IsValidIndex( nIndex ) )
		return false;

	pAsset->CreateChildObject( "icon_url" )->SetStringValue( "" );
	pAsset->CreateChildObject( "name" )->SetStringValue( dictValues[ nIndex ].Get() );
	return true;
}
