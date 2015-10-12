//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Web API handlers for the Dota item data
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
// Purpose: Returns a page of players
// -----------------------------------------------------------------------------
class CJobWG_DOTAGetItemData : public CGCWGDOTAJob
{
public:
	CJobWG_DOTAGetItemData( CGCDOTA *pGC ) : CGCWGDOTAJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_DOTAGetItemData::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	KeyValues *pItems = GGCDOTA()->GetItemKeyValues();
	if ( !pItems )
		return false;

	for ( KeyValues *pSection = pItems->GetFirstSubKey(); pSection; pSection = pSection->GetNextKey() )
	{
		char szBuffer[128];
		Q_snprintf( szBuffer, sizeof( szBuffer ), "%d", pSection->GetInt( "ID", 0 ) );

		KeyValues *pkvItem = pSection->MakeCopy();

		pkvItem->SetName( szBuffer );

		pkvResponse->AddSubKey( pkvItem );
	}

	return true;
}

DECLARE_GCWG_JOB( CGCDOTA, CJobWG_DOTAGetItemData, "DOTAGetItemData", k_EGCWebApiPriv_None )
	
END_DECLARE_GCWG_JOB( CJobWG_DOTAGetItemData );