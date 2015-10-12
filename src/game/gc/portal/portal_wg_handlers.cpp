//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: WG handlers for the TF GC
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "portal_gc.h"
#include "gcsdk/string_misc.h"
#include "rtime.h"
#include "tier1/netadr.h"
using namespace GCSDK;


// -----------------------------------------------------------------------------
// Purpose: Deletes a list of items from the user
// -----------------------------------------------------------------------------
class CJobWG_ReceiveRadioCode : public CGCWGPortalJob
{
public:
	CJobWG_ReceiveRadioCode( CPortalGC *pGC ) : CGCWGPortalJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
	{
		CSteamID steamID( pkvRequest->GetUint64( "steamID" ) );
		uint32 code = pkvRequest->GetUint64( "radiocode" );

		// Validate then mark them as new-content worthy, give them a decryption key for content.
		CSharedObjectCache *pSOCache = m_pPortalGC->YieldingFindOrLoadSOCache( steamID );
		if( !pSOCache )
		{
			EmitError( SPEW_GC, "SO Cache find or load failed for %s.\n", steamID.Render() );
			return false;
		}

		CSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CSchGameAccountClient::k_iTable, true );

		Assert( pTypeCache && pTypeCache->GetCount() == 1 );
		if( !pTypeCache || pTypeCache->GetCount() != 1 )
		{
			EmitError( SPEW_GC, "Game account client load failed for %s.\n", steamID.Render() );
			return false;
		}

		CPortalGameAccountClient *pGameAccountClient = (CPortalGameAccountClient*)pTypeCache->GetObject( 0 );

		Assert( pGameAccountClient );
		if ( !pGameAccountClient )
		{
			EmitError( SPEW_GC, "SOC did not contain a CPortalGameAccountClient for %s.\n", steamID.Render() );
			return false;
		}

		return true;
	}

};

DECLARE_GCWG_JOB( CPortalGC, CJobWG_ReceiveRadioCode, "ReceiveRadioCode", k_EGCWebApiPriv_None )
	REQUIRED_GCWG_PARAM( "steamID", "The steam ID of the user to submit code for" )
	REQUIRED_GCWG_PARAM( "radiocode", "A number assigned to their account when the first launched portal." )
END_DECLARE_GCWG_JOB( CJobWG_ReceiveRadioCode );
