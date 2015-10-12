//===== Copyright © 1996-2009, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//

#include "mm_framework.h"

#include "vstdlib/random.h"
#include "fmtstr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


static ConVar mm_ignored_sessions_forget_time( "mm_ignored_sessions_forget_time", "120", FCVAR_DEVELOPMENTONLY );
static ConVar mm_ignored_sessions_forget_pass( "mm_ignored_sessions_forget_pass", "2", FCVAR_DEVELOPMENTONLY );

class CIgnoredSessionsMgr
{
public:
	CIgnoredSessionsMgr();

public:
	void Reset();
	void OnSearchStarted();
	bool IsIgnored( XNKID xid );
	void Ignore( XNKID xid );

protected:
	struct SessionSearchPass_t
	{
		double m_flTime;
		int m_nSearchCounter;
	};

	static bool XNKID_LessFunc( const XNKID &lhs, const XNKID &rhs )
	{
		return ( (uint64 const&) lhs ) < ( (uint64 const&) rhs );
	}

	CUtlMap< XNKID, SessionSearchPass_t > m_IgnoredSessionsAndTime;
	int m_nSearchCounter;
};

static CIgnoredSessionsMgr g_IgnoredSessionsMgr;

CIgnoredSessionsMgr::CIgnoredSessionsMgr() :
	m_IgnoredSessionsAndTime( XNKID_LessFunc ),
	m_nSearchCounter( 0 )
{
}

void CIgnoredSessionsMgr::Reset()
{
	m_nSearchCounter = 0;
	m_IgnoredSessionsAndTime.RemoveAll();
}

void CIgnoredSessionsMgr::OnSearchStarted()
{
	++ m_nSearchCounter;

	double fNow = Plat_FloatTime();
	double const fKeepIgnoredTime = mm_ignored_sessions_forget_time.GetFloat();
	int const numIgnoredSearches = mm_ignored_sessions_forget_pass.GetInt();

	// Keep sessions for only so long...
	for ( int x = m_IgnoredSessionsAndTime.FirstInorder();
		x != m_IgnoredSessionsAndTime.InvalidIndex(); )
	{
		SessionSearchPass_t ssp = m_IgnoredSessionsAndTime.Element( x );
		int xNext = m_IgnoredSessionsAndTime.NextInorder( x );
		if ( fabs( fNow - ssp.m_flTime ) > fKeepIgnoredTime &&
			m_nSearchCounter - ssp.m_nSearchCounter > numIgnoredSearches )
		{
			m_IgnoredSessionsAndTime.RemoveAt( x );
		}
		x = xNext;
	}
}

bool CIgnoredSessionsMgr::IsIgnored( XNKID xid )
{
	return ( m_IgnoredSessionsAndTime.Find( xid ) != m_IgnoredSessionsAndTime.InvalidIndex() );
}

void CIgnoredSessionsMgr::Ignore( XNKID xid )
{
	if ( ( const uint64 & )xid == 0ull )
		return;

	SessionSearchPass_t ssp = { Plat_FloatTime(), m_nSearchCounter };
	m_IgnoredSessionsAndTime.InsertOrReplace( xid, ssp );
}



//
// CMatchSessionOnlineSearch
//
// Implementation of an online session search (aka matchmaking)
//

CMatchSessionOnlineSearch::CMatchSessionOnlineSearch( KeyValues *pSettings ) :
	m_pSettings( pSettings->MakeCopy() ),
	m_autodelete_pSettings( m_pSettings ),
	m_eState( STATE_INIT ),
	m_pSysSession( NULL ),
	m_pMatchSearcher( NULL )
{
	DevMsg( "Created CMatchSessionOnlineSearch:\n" );
	KeyValuesDumpAsDevMsg( m_pSettings, 1 );
}

CMatchSessionOnlineSearch::CMatchSessionOnlineSearch() :
	m_pSettings( NULL ),
	m_autodelete_pSettings( (KeyValues*)NULL ),
	m_eState( STATE_INIT ),
	m_pSysSession( NULL ),
	m_pMatchSearcher( NULL )
{
}

CMatchSessionOnlineSearch::~CMatchSessionOnlineSearch()
{
	if ( m_pMatchSearcher )
		m_pMatchSearcher->Destroy();
	m_pMatchSearcher = NULL;

	DevMsg( "Destroying CMatchSessionOnlineSearch:\n" );
	KeyValuesDumpAsDevMsg( m_pSettings, 1 );
}

KeyValues * CMatchSessionOnlineSearch::GetSessionSettings()
{
	return m_pSettings;
}

void CMatchSessionOnlineSearch::UpdateSessionSettings( KeyValues *pSettings )
{
	Warning( "CMatchSessionOnlineSearch::UpdateSessionSettings is unavailable in state %d!\n", m_eState );
	Assert( !"CMatchSessionOnlineSearch::UpdateSessionSettings is unavailable!\n" );
}

void CMatchSessionOnlineSearch::Command( KeyValues *pCommand )
{
	Warning( "CMatchSessionOnlineSearch::Command is unavailable!\n" );
	Assert( !"CMatchSessionOnlineSearch::Command is unavailable!\n" );
}

void CMatchSessionOnlineSearch::Update()
{
	switch ( m_eState )
	{
	case STATE_INIT:
		m_eState = STATE_SEARCHING;

		// Kick off the search
		g_IgnoredSessionsMgr.OnSearchStarted();
		m_pMatchSearcher = OnStartSearching();
		
		// Update our settings with match searcher
		m_pSettings->deleteThis();
		m_pSettings = m_pMatchSearcher->GetSearchSettings()->MakeCopy();
		m_autodelete_pSettings.Assign( m_pSettings );

		// Run the first frame update on the searcher
		m_pMatchSearcher->Update();
		break;

	case STATE_SEARCHING:
		// Waiting for session search to complete
		m_pMatchSearcher->Update();
		break;

	case STATE_JOIN_NEXT:
		StartJoinNextFoundSession();
		break;

	case STATE_JOINING:
		// Waiting for the join negotiation
		if ( m_pSysSession )
		{
			m_pSysSession->Update();
		}
		break;
	}
}

void CMatchSessionOnlineSearch::Destroy()
{
	// Stop the search
	if ( m_pMatchSearcher )
	{
		m_pMatchSearcher->Destroy();
		m_pMatchSearcher = NULL;
	}

	// If we are in the middle of connecting,
	// abort
	if ( m_pSysSession )
	{
		m_pSysSession->Destroy();
		m_pSysSession = NULL;
	}

	delete this;
}

void CMatchSessionOnlineSearch::DebugPrint()
{
	DevMsg( "CMatchSessionOnlineSearch [ state=%d ]\n", m_eState );
	
	DevMsg( "System data:\n" );
	KeyValuesDumpAsDevMsg( GetSessionSystemData(), 1 );

	DevMsg( "Settings data:\n" );
	KeyValuesDumpAsDevMsg( GetSessionSettings(), 1 );
	
	if ( m_pSysSession )
		m_pSysSession->DebugPrint();
	else
		DevMsg( "SysSession is NULL\n" );

	DevMsg( "Search results outstanding: %d\n", m_arrSearchResults.Count() );
}

void CMatchSessionOnlineSearch::OnEvent( KeyValues *pEvent )
{
	char const *szEvent = pEvent->GetName();

	if ( !Q_stricmp( "mmF->SysSessionUpdate", szEvent ) )
	{
		if ( m_pSysSession && pEvent->GetPtr( "syssession", NULL ) == m_pSysSession )
		{
			// This is our session
			switch ( m_eState )
			{
			case STATE_JOINING:
				// Session was creating
				if ( char const *szError = pEvent->GetString( "error", NULL ) )
				{
					// Destroy the session
					m_pSysSession->Destroy();
					m_pSysSession = NULL;

					// Go ahead and join next available session
					m_eState = STATE_JOIN_NEXT;
				}
				else
				{
					// We have received an entirely new "settings" data and copied that to our "settings" data
					m_eState = STATE_CLOSING;

					// Now we need to create a new client session
					CSysSessionClient *pSysSession = m_pSysSession;
					KeyValues *pSettings = m_pSettings;

					// Release ownership of the resources since new match session now owns them
					m_pSysSession = NULL;
					m_pSettings = NULL;
					m_autodelete_pSettings.Assign( NULL );

					OnSearchCompletedSuccess( pSysSession, pSettings );
					return;
				}
				break;
			}
		}
	}
}

void CMatchSessionOnlineSearch::OnSearchEvent( KeyValues *pNotify )
{
	g_pMatchEventsSubscription->BroadcastEvent( pNotify );
}

CSysSessionClient * CMatchSessionOnlineSearch::OnBeginJoiningSearchResult()
{
	return new CSysSessionClient( m_pSettings );
}

void CMatchSessionOnlineSearch::OnSearchDoneNoResultsMatch()
{
	m_eState = STATE_CLOSING;

	// Reset ignored session tracker
	g_IgnoredSessionsMgr.Reset();

	// Just go ahead and create the session
	KeyValues *pSettings = m_pSettings;

	m_pSettings = NULL;
	m_autodelete_pSettings.Assign( NULL );

	OnSearchCompletedEmpty( pSettings );
}

void CMatchSessionOnlineSearch::OnSearchCompletedSuccess( CSysSessionClient *pSysSession, KeyValues *pSettings )
{
	// Destroy our instance and point at the new match interface
	CMatchSessionOnlineClient *pNewSession = new CMatchSessionOnlineClient( pSysSession, pSettings );
	g_pMMF->SetCurrentMatchSession( pNewSession );
	this->Destroy();

	DevMsg( "OnlineSearch - client fully connected to session, search finished.\n" );
	pNewSession->OnClientFullyConnectedToSession();
}

void CMatchSessionOnlineSearch::OnSearchCompletedEmpty( KeyValues *pSettings )
{
	// Remove "options" key
	if ( KeyValues *kvOptions = pSettings->FindKey( "options" ) )
	{
		pSettings->RemoveSubKey( kvOptions );
		kvOptions->deleteThis();
	}

	pSettings->SetString( "options/createreason", "searchempty" );

	g_pMatchFramework->CreateSession( pSettings );
	pSettings->deleteThis();
}

void CMatchSessionOnlineSearch::StartJoinNextFoundSession()
{
	if ( !m_arrSearchResults.Count() )
	{
		OnSearchDoneNoResultsMatch();
		return;
	}

	// Session is joining
	KeyValues *notify = new KeyValues(
		"OnMatchSessionUpdate",
			"state", "progress",
			"progress", "searchresult"
		);
	notify->SetInt( "numResults", m_arrSearchResults.Count() );
	OnSearchEvent( notify );

	// Pop a search result
	CMatchSearcher::SearchResult_t const &sr = *m_arrSearchResults.Head();
	m_arrSearchResults.RemoveMultipleFromHead( 1 );

	// Register it into the ignored session pool
	g_IgnoredSessionsMgr.Ignore( sr.GetXNKID() );

	// Set the settings to connect with
	if ( KeyValues *kvOptions = m_pSettings->FindKey( "options", true ) )
	{
#ifdef _X360
		kvOptions->SetUint64( "sessionid", ( const uint64 & ) sr.m_info.sessionID );

		char chSessionInfo[ XSESSION_INFO_STRING_LENGTH ] = {0};
		MMX360_SessionInfoToString( sr.m_info, chSessionInfo );
		kvOptions->SetString( "sessioninfo", chSessionInfo );

		kvOptions->SetPtr( "sessionHostData", sr.GetGameDetails() );

		KeyValuesDumpAsDevMsg( sr.GetGameDetails(), 1, 2 );
#else
		kvOptions->SetUint64( "sessionid", sr.m_uiLobbyId );
#endif
	}

	// Trigger client session creation
	DevMsg( "Joining session %llx, %d search results remaining...\n",
		m_pSettings->GetUint64( "options/sessionid", 0ull ),
		m_arrSearchResults.Count() );
	m_eState = STATE_JOINING;
	m_pSysSession = OnBeginJoiningSearchResult();
}

CMatchSearcher_OnlineSearch::CMatchSearcher_OnlineSearch( CMatchSessionOnlineSearch *pSession, KeyValues *pSettings ) :
	CMatchSearcher( pSettings ),
	m_pSession( pSession )
{
}

void CMatchSearcher_OnlineSearch::OnSearchEvent( KeyValues *pNotify )
{
	m_pSession->OnSearchEvent( pNotify );
}

void CMatchSearcher_OnlineSearch::OnSearchDone()
{
	// Let the base searcher finalize results
	CMatchSearcher::OnSearchDone();

	// Iterate over search results
	for ( int k = 0, kNum = GetNumSearchResults(); k < kNum; ++ k )
	{
		SearchResult_t const &sr = GetSearchResult( k );
		if ( !g_IgnoredSessionsMgr.IsIgnored( sr.GetXNKID() ) )
			m_pSession->m_arrSearchResults.AddToTail( &sr );
	}

	if ( !m_pSession->m_arrSearchResults.Count() )
	{
		m_pSession->OnSearchDoneNoResultsMatch();
		return;
	}

	// Go ahead and start joining the results
	DevMsg( "Establishing connection with %d search results.\n", m_pSession->m_arrSearchResults.Count() );
	m_pSession->m_eState = m_pSession->STATE_JOIN_NEXT;
}

CMatchSearcher * CMatchSessionOnlineSearch::OnStartSearching()
{
	CMatchSearcher *pMS = new CMatchSearcher_OnlineSearch( this, m_pSettings->MakeCopy() );

	// Let the title extend the game settings
	g_pMMF->GetMatchTitleGameSettingsMgr()->InitializeGameSettings( pMS->GetSearchSettings(), "search_online" );

	DevMsg( "CMatchSearcher_OnlineSearch title adjusted settings:\n" );
	KeyValuesDumpAsDevMsg( pMS->GetSearchSettings(), 1 );

	return pMS;
}
