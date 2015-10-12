//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Web API handlers for the Dota hero data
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
class CJobWG_DOTAGetHeroData : public CGCWGDOTAJob
{
public:
	CJobWG_DOTAGetHeroData( CGCDOTA *pGC ) : CGCWGDOTAJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};

bool CJobWG_DOTAGetHeroData::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	KeyValues *pHeroes = GGCDOTA()->GetHeroesKeyValues();
	if ( !pHeroes )
		return false;

	for ( KeyValues *pSection = pHeroes->GetFirstSubKey(); pSection; pSection = pSection->GetNextKey() )
	{
		if ( !Q_strcmp( "npc_dota_hero_base", pSection->GetName() ) )
			continue;

		if ( Q_strstr( pSection->GetName(), "npc_dota_hero_" ) == NULL )
			continue;

		char szBuffer[128];
		Q_snprintf( szBuffer, sizeof( szBuffer ), "%d", pSection->GetInt( "HeroID", 0 ) );

		KeyValues *pkvHero = pSection->MakeCopy();
		pkvHero->SetName( szBuffer );
		pkvHero->SetString( "HeroClass", pSection->GetName() );

		pkvResponse->AddSubKey( pkvHero );
	}

	return NULL;
}

DECLARE_GCWG_JOB( CGCDOTA, CJobWG_DOTAGetHeroData, "DOTAGetHeroData", k_EGCWebApiPriv_None )
	
END_DECLARE_GCWG_JOB( CJobWG_DOTAGetHeroData );