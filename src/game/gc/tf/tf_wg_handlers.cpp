//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: WG handlers for the TF GC
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "tf_gc.h"
#include "gcsdk/string_misc.h"
#include "rtime.h"
#include "tier1/netadr.h"

#include "tf_duel_summary.h"
#include "econ_game_account_server.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

extern const char* PchNameFromDefIndex( uint32 unDefIndex );
extern const char* PchIconURLFromDefIndex( uint32 unDefIndex );

// -----------------------------------------------------------------------------
// Purpose: Returns KeyValues for all Golden Wrenches granted, oldest to newest
// -----------------------------------------------------------------------------
class CJobWG_GetGoldenWrenches : public CGCWGTFJob
{
public:
	CJobWG_GetGoldenWrenches( CGCTF *pGC ) : CGCWGTFJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
	{
		KeyValues *pKVItems = pkvResponse->FindKey( "items", true );
		const CGCTF::tGoldenWrenchMapByUserAccountID& wrenches = m_pGCTF->GetGoldenWrenches();
		FOR_EACH_MAP_FAST( wrenches, idx )
		{
			const CSchGoldenWrench& schGoldenWrench = wrenches[idx];
			KeyValues *pKVItem = pKVItems->CreateNewKey();
			pKVItem->SetInt( "accountID", schGoldenWrench.m_unAccountID );
			pKVItem->SetString( "timestamp", CRTime::Render( schGoldenWrench.m_RTime32Stamp ) );
			pKVItem->SetUint64( "itemID", schGoldenWrench.m_ulItemID );
			pKVItem->SetInt( "wrenchNumber", schGoldenWrench.m_unWrenchNumber );
		}
		return true;
	}

};
DECLARE_GCWG_JOB( CGCTF, CJobWG_GetGoldenWrenches, "GetGoldenWrenches", k_EGCWebApiPriv_None )
END_DECLARE_GCWG_JOB( CJobWG_GetGoldenWrenches );


// -----------------------------------------------------------------------------
// Purpose: Gets a summary of what's going on with the GC
// -----------------------------------------------------------------------------
class CJobWG_GetOverview : public CGCWGTFJob
{
public:
	CJobWG_GetOverview( CGCTF *pGC ) : CGCWGTFJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};


bool CJobWG_GetOverview::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	static const CEconItemAttributeDefinition *pSeriesAttrib = GEconManager()->GetItemSchema()->GetAttributeDefinitionByName( "set supply crate series" );

	static const char *pchQuery = "SELECT DefIndex, Data, COUNT(*) "
		"    FROM Gift "
		"    INNER JOIN ItemAudit ON Gift.ItemID = ItemAudit.ItemID "
		"    INNER JOIN Item ON Gift.ItemID = Item.ID "
		"    WHERE Action = 25 AND Timestamp > ?" // UseItem
		"    GROUP BY DefIndex, Data; " // data is server pop
		"SELECT Value, Action, COUNT(*) "
		"FROM SupplyCrate "
		"INNER JOIN ItemAudit ON SupplyCrate.ItemID = ItemAudit.ItemID "
		"INNER JOIN ItemAttribute ON SupplyCrate.ItemID = ItemAttribute.ItemID AND ItemAttribute.AttrDefIndex = ? "
		"WHERE Action IN (7, 28) AND Timestamp > ? " // timed drop and decode
		"GROUP BY Value, Action; ";

	RTime32 rtimeOneWeekAgo = CRTime::RTime32TimeCur() - k_cSecondsPerWeek;

	// read the audit records
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( rtimeOneWeekAgo );
	sqlAccess.AddBindParam( pSeriesAttrib->GetDefinitionIndex() );
	sqlAccess.AddBindParam( rtimeOneWeekAgo );
	if( !sqlAccess.BYieldingExecute( "GetOverview", pchQuery ) )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetOverview couldn't read from SQL" ), k_EResultFail );
		return true;
	}

	if( sqlAccess.GetResultSetCount() != 2 )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "GetOverview got %d result sets instead of 2", sqlAccess.GetResultSetCount() ), k_EResultFail );
		return true;
	}

	Assert( 2 == sqlAccess.GetResults()->GetResultSet( 0 )->GetColumnCount() );
	Assert( 3 == sqlAccess.GetResults()->GetResultSet( 1 )->GetColumnCount() );

	KeyValues *pkvGifts = pkvResponse->FindKey( "gifts", true );
	FOR_EACH_SQL_RESULT( sqlAccess, 0, record )
	{	// DefIndex, Data, COUNT(*)
		uint16 usDefIndex;
		uint32 unServerPop, unCount;

		record.BGetUint16Value( 0, &usDefIndex );
		record.BGetUint32Value( 1, &unServerPop );
		record.BGetUint32Value( 2, &unCount );

		const char *pchName = PchNameFromDefIndex( usDefIndex );

		KeyValues *pkvGiftType = pkvGifts->FindKey( pchName, false );
		if( !pkvGiftType )
		{
			pkvGiftType = pkvGifts->FindKey( pchName, true );
			pkvGiftType->SetString( "icon_url", PchIconURLFromDefIndex( usDefIndex ) );
		}

		pkvGiftType->SetInt( CFmtStr("%d", unServerPop ), unCount );
	}

	KeyValues *pkvCrates = pkvResponse->FindKey( "crates", true );
	FOR_EACH_SQL_RESULT( sqlAccess, 1, record )
	{	// Series, Action, COUNT(*)
		uint32 unSeries, unCount;
		uint8 ubAction;

		record.BGetUint32Value( 0, &unSeries );
		record.BGetUint8Value( 1, &ubAction);
		record.BGetUint32Value( 2, &unCount );

		// fix up series. It's actually encoded as a float when it's stored
		unSeries = *((float *)&unSeries);

		KeyValues *pkvSeries = pkvCrates->FindKey( CFmtStr( "%d", unSeries ), true );

		switch( (EItemAction) ubAction )
		{
		case k_EItemActionAwardTime:
			pkvSeries->SetInt( "dropped", unCount );
			break;
		case k_EItemActionUnlockCrate_Remove:
			pkvSeries->SetInt( "opened", unCount );
			break;
		default:
			Assert( false );
			break;
		}
	}
	return true;
}

DECLARE_GCWG_JOB( CGCTF, CJobWG_GetOverview, "GetOverview", k_EGCWebApiPriv_Support )
END_DECLARE_GCWG_JOB( CJobWG_GetOverview);
