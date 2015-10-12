//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CDOTAUserSession object
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include <time.h>
#include "convar.h"
#include "rtime.h"
#include "dota_gcjob_elo_test.h"

using namespace GCSDK;


CDOTAUserSession::CDOTAUserSession( const CSteamID & steamID, GCSDK::CGCSharedObjectCache *pCache ) : CEconUserSession( steamID, pCache )
{
}


bool CDOTAUserSession::BInit()
{
	if ( NULL == GetSOCache() )
		return false;

	CSharedObjectTypeCache *pTypeCache = GetSOCache()->GetTypeCache( CDOTAHeroStandings::k_nTypeID );
	Assert( pTypeCache );
	if( !pTypeCache )
	{
		EmitError( SPEW_GC, "Game account load failed. Session for %s will be thrown out.\n", GetSteamID().Render() );
		return false;
	}

	// tell this user his session is ready
	//EmitInfo( SPEW_GC, SPEW_ALWAYS, 4, "CDOTAUserSession::BInit sending creation to %u\n", GetSteamID().GetAccountID() );
	GCSDK::CGCMsg<MsgGCUserSessionCreated_t> msg( k_EMsgGCUserSessionCreated );

	GGCDOTA()->BSendGCMsgToClient( GetSteamID(), msg );

	return BaseClass::BInit();
}


bool CDOTAUserSession::BSetServer( const CSteamID &steamIDGS )
{
	if ( CEconUserSession::BSetServer( steamIDGS ) )
	{
		if( steamIDGS.IsValid() )
		{
			GetSOCache()->AddSubscriber( steamIDGS );
		}
		return true;
	}

	return false;
}


bool CDOTAUserSession::BLeaveServer()
{
	if ( GetSteamIDGS().BGameServerAccount() )
	{
		GetSOCache()->RemoveSubscriber( GetSteamIDGS() );
	}

	return CEconUserSession::BLeaveServer();
}


// -------------------------------------------------------------------------
// Purpose: Runs on each session once every five seconds.  If you have 
//			periodic work for the session to do, add it here. This does not
//			run as part of a job, so long-running work will need to run a 
//			job to perform that work.
// -------------------------------------------------------------------------
void CDOTAUserSession::Run()
{
	// If we're locked try again later
	if ( GGCDOTA()->IsSteamIDLocked( GetSteamID() ) )
		return;

	CEconUserSession::Run();
}


// -------------------------------------------------------------------------
// Purpose: Dumps useful information about the DOTA user session
// -------------------------------------------------------------------------
void CDOTAUserSession::Dump() const
{
	CEconUserSession::Dump();
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pszName - 
//			*pszTagLine - 
// Output : Returns true on success, false on failure
//-----------------------------------------------------------------------------
bool CDOTAUserSession::FindAndModifyPersona( GCSDK::CSQLAccess &sqlAccess, const char *pszName, const char *pszTagLine )
{
	// If the user has played with this hero before find the record and update it.
	CDOTAGameAccountClient iSharedObject;
	iSharedObject.Obj().set_account_id( GetSteamID().GetAccountID() );
	CDOTAGameAccountClient *pPlayerSummary = static_cast<CDOTAGameAccountClient*>( GetSOCache()->FindSharedObject( iSharedObject ) );
	if ( !pPlayerSummary )
		return false;

	// Update in the persona data.
	pPlayerSummary->SetPersonaName( pszName );
	GetSOCache()->DirtyObjectField( pPlayerSummary, CSchGameAccountClient::k_iField_szPersonaName );

	pPlayerSummary->SetTagLine( pszTagLine );
	GetSOCache()->DirtyObjectField( pPlayerSummary, CSchGameAccountClient::k_iField_szTagLine );

	// Add the change to the transaction.
	// TODO: Fix this!  Not supported with protobuf based objects
	GetSOCache()->BYieldingAddWriteToTransaction( pPlayerSummary, sqlAccess );
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pszName - 
//			*pszTagLine - 
// Output : Returns true on success, false on failure
//-----------------------------------------------------------------------------
bool CDOTAUserSession::CreatePersona( GCSDK::CSQLAccess &sqlAccess, const char *pszName, const char *pszTagLine )
{
	// Create a new shared object.
	CDOTAGameAccountClient *pPlayerSummary = new CDOTAGameAccountClient();
	if ( !pPlayerSummary )
		return false;
	pPlayerSummary->Obj().set_account_id( GetSteamID().GetAccountID() );

	// Fill in the persona data.
	pPlayerSummary->SetPersonaName( pszName );
	pPlayerSummary->SetTagLine( pszTagLine );
	pPlayerSummary->SetRank( DOTA_STARTING_ELO );

	// Add object to the cache.
	// TODO: Fix this!  Not supported with protobuf based objects
	GetSOCache()->BYieldingAddWriteToTransaction( pPlayerSummary, sqlAccess );

	GetSOCache()->AddObject( pPlayerSummary );
	return true;
}