//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Web API handlers for getting a list of matches
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "dota_gc.h"
#include "rtime.h"

#include "gcsdk/string_misc.h"
#include "gcsdk/accountdetails.h"

#include "tier1/netadr.h"

using namespace GCSDK;


// -----------------------------------------------------------------------------
// Purpose: Returns a list of recent matches
// -----------------------------------------------------------------------------
class CJobWG_DOTAGetMatches : public CGCWGDOTAJob
{
public:
	CJobWG_DOTAGetMatches( CGCDOTA *pGC ) : CGCWGDOTAJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_DOTAGetMatches::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	int nPage = pkvRequest->GetInt( "Page", 0 );
	int nPageSize = 10;

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( nPage );
	sqlAccess.AddBindParam( nPageSize );
	if( !sqlAccess.BYieldingExecute( "CGCJobRequestMatchHistoryList::BYieldingRunJobFromMsg",
		"DECLARE @Page int "
		"SET @Page = ? "
		"DECLARE @PageSize int "
		"SET @PageSize = ? "

		"SELECT TOP 10 "
		"Matches.MatchID, WinningTeam, StartTime "
		"FROM Matches "
		"ORDER BY Matches.MatchID DESC"	
		) )
		return false;

	uint32 nRecordCount = sqlAccess.GetResultSetRowCount( 0 );

	for ( unsigned int iRecord = 0; iRecord < nRecordCount; iRecord++ )
	{
		CSQLRecord recCurrent = sqlAccess.GetResultRecord( 0, iRecord );

		// pull data from the record
		uint32 unMatchID;
		uint32 unDate;
		bool bGoodGuysWin;

		DbgVerify( recCurrent.BGetUint32Value( 0, &unMatchID ) );		
		DbgVerify( recCurrent.BGetBoolValue( 1, &bGoodGuysWin ) );
		DbgVerify( recCurrent.BGetUint32Value( 2, &unDate ) );
	
		char szBuffer[128];
		Q_snprintf( szBuffer, sizeof( szBuffer ), "%u", unMatchID );
		KeyValues *pkvMatch = new KeyValues( szBuffer );

		pkvMatch->SetInt( "MatchID", unMatchID );
		pkvMatch->SetBool( "GoodGuysWin", bGoodGuysWin );
		pkvMatch->SetInt( "Date", unDate );

		pkvResponse->AddSubKey( pkvMatch );
	}

	return NULL;
}

DECLARE_GCWG_JOB( CGCDOTA, CJobWG_DOTAGetMatches, "DOTAGetMatches", k_EGCWebApiPriv_None )
	REQUIRED_GCWG_PARAM( "Page", "Which page of matches to return" )
END_DECLARE_GCWG_JOB( CJobWG_DOTAGetMatches );