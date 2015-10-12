//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Web API handlers for the Dota ability data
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
class CJobWG_DOTAGetAbilityData : public CGCWGDOTAJob
{
public:
	CJobWG_DOTAGetAbilityData( CGCDOTA *pGC ) : CGCWGDOTAJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_DOTAGetAbilityData::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	KeyValues *pAbilities = GGCDOTA()->GetAbilitiesKeyValues();
	if ( !pAbilities )
		return false;

	// just send down all the ability keys
	for ( KeyValues *pSection = pAbilities->GetFirstSubKey(); pSection; pSection = pSection->GetNextKey() )
	{
		pkvResponse->AddSubKey( pSection->MakeCopy() );
	}

	return NULL;
}

DECLARE_GCWG_JOB( CGCDOTA, CJobWG_DOTAGetAbilityData, "DOTAGetAbilityData", k_EGCWebApiPriv_None )
	
END_DECLARE_GCWG_JOB( CJobWG_DOTAGetAbilityData );