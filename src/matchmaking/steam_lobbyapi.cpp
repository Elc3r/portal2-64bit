//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//

#include "mm_framework.h"

#include "fmtstr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#if !defined( NO_STEAM ) && !defined( SWDS )

CInterlockedInt g_numSteamLeaderboardWriters;


class CSteamLeaderboardWriter
{
public:
	CSteamLeaderboardWriter( KeyValues *pViewDescription, KeyValues *pViewData );
	~CSteamLeaderboardWriter();

protected:
	CCallResult< CSteamLeaderboardWriter, LeaderboardFindResult_t > m_CallbackOnLeaderboardFindResult;
	void Steam_OnLeaderboardFindResult( LeaderboardFindResult_t *p, bool bError );

	CCallResult< CSteamLeaderboardWriter, LeaderboardScoreUploaded_t > m_CallbackOnLeaderboardScoreUploaded;
	void Steam_OnLeaderboardScoreUploaded( LeaderboardScoreUploaded_t *p, bool bError );

protected:
	KeyValues *m_pViewDescription;
	KeyValues *m_pViewData;
};

CSteamLeaderboardWriter::CSteamLeaderboardWriter( KeyValues *pViewDescription, KeyValues *pViewData ) :
	m_pViewDescription( pViewDescription->MakeCopy() ),
	m_pViewData( pViewData->MakeCopy() )
{
	SteamAPICall_t hCall;
	
	if ( m_pViewDescription->GetBool( ":nocreate" ) )
		hCall = steamapicontext->SteamUserStats()->FindLeaderboard( m_pViewData->GetName() );
	else
		hCall = steamapicontext->SteamUserStats()->FindOrCreateLeaderboard(
			m_pViewData->GetName(),
			( ELeaderboardSortMethod ) m_pViewDescription->GetInt( ":sort" ),
			( ELeaderboardDisplayType ) m_pViewDescription->GetInt( ":format" ) );

	m_CallbackOnLeaderboardFindResult.Set( hCall, this, &CSteamLeaderboardWriter::Steam_OnLeaderboardFindResult );

	++ g_numSteamLeaderboardWriters;
}

void CSteamLeaderboardWriter::Steam_OnLeaderboardFindResult( LeaderboardFindResult_t *p, bool bError )
{
	if ( bError )
	{
		Warning( "Failed to contact leaderboard server for '%s'\n", m_pViewData->GetName() );
		delete this;
		return;
	}

	if ( !p->m_bLeaderboardFound )
	{
		DevWarning( "Leaderboard '%s' was not found on server\n", m_pViewData->GetName() );
		delete this;
		return;
	}

	//
	// Upload score
	//
	int32 nScore = 0;
	nScore = ( uint32 ) m_pViewData->GetUint64( m_pViewDescription->GetString( ":score" ) );

	void *pvPayloadPtr = m_pViewData->GetPtr( ":payloadptr" );
	int nPayloadSize = m_pViewData->GetInt( ":payloadsize" );

	DevMsg( "Uploading score for leaderboard '%s'...\n", m_pViewData->GetName() );
	SteamAPICall_t hCall = steamapicontext->SteamUserStats()->UploadLeaderboardScore(
		p->m_hSteamLeaderboard,
		( ELeaderboardUploadScoreMethod ) m_pViewDescription->GetInt( ":upload" ),
		nScore,
		( int32 const *) pvPayloadPtr,
		( nPayloadSize + sizeof( int32 ) - 1 ) / sizeof( int32 ) );
	m_CallbackOnLeaderboardScoreUploaded.Set( hCall, this, &CSteamLeaderboardWriter::Steam_OnLeaderboardScoreUploaded );
}

void CSteamLeaderboardWriter::Steam_OnLeaderboardScoreUploaded( LeaderboardScoreUploaded_t *p, bool bError )
{
	if ( bError )
	{
		Warning( "Failed to upload leaderboard score for '%s'\n", m_pViewData->GetName() );
	}
	else if ( !p->m_bSuccess )
	{
		Warning( "Failed to update leaderboard score for '%s'\n", m_pViewData->GetName() );
	}
	else if ( !p->m_bScoreChanged )
	{
		DevMsg( "Leaderboard score uploaded, but not changed for '%s'\n", m_pViewData->GetName() );
	}
	else
	{
		DevMsg( "Leaderboard score uploaded for '%s', new rank %d, old rank %d\n", m_pViewData->GetName(), p->m_nGlobalRankNew, p->m_nGlobalRankPrevious );
	}

	delete this;
}

CSteamLeaderboardWriter::~CSteamLeaderboardWriter()
{
	// We need to delete leaderboard payload allocated by caller
	delete [] ( char * ) m_pViewData->GetPtr( ":payloadptr" );

	if ( m_pViewDescription )
		m_pViewDescription->deleteThis();

	if ( m_pViewData )
		m_pViewData->deleteThis();

	-- g_numSteamLeaderboardWriters;
}

void Steam_WriteLeaderboardData( KeyValues *pViewDescription, KeyValues *pViewData )
{
	MEM_ALLOC_CREDIT();

	// CSteamLeaderboardWriter is driven by Steam callbacks and will
	// delete itself when finished
	new CSteamLeaderboardWriter( pViewDescription, pViewData );
}


#endif
