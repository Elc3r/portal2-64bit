//
// Purpose: Holds the CTFGSSession object
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "convar.h"
#include "tf_halloween.h"
#include "econ_game_account_server.h"
#include <checksum_md5.h>

using namespace GCSDK;

// -------------------------------------------------------------------------

extern JobID_t GameServer_SaveAccountRecord( CTFGSSession *pGameSession );
extern void CalculateStanding( CEconGameServerAccount *pGameServerAccount, eGameServerScoreStanding &standing, eGameServerScoreStandingTrend &trend );


// -------------------------------------------------------------------------

IMPLEMENT_CLASS_MEMPOOL( CTFGSSession, 1000, CUtlMemoryPool::GROW_SLOW );

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

GCConVar cv_gs_session_stale_seconds( "gs_session_stale_seconds", "300" );
GCConVar cv_gs_session_scoring_connect_penalty( "gs_session_scoring_connect_penalty", "15" );
GCConVar cv_gs_session_scoring_points_per_minute( "gs_session_scoring_points_per_minute", "1" );
GCConVar cv_gs_session_scoring_max_minutes_per_user( "gs_session_scoring_max_minutes_per_user", "45" );
GCConVar cv_gs_session_scoring_max_players( "gs_session_scoring_max_players", "24" );
GCConVar cv_gs_session_reserved_slot_stale_seconds( "gs_session_reserved_slot_stale_seconds", "5" );
GCConVar cv_gs_session_save_score_interval( "gs_session_save_score_interval", "5" );
// -------------------------------------------------------------------------
//
// -------------------------------------------------------------------------
CTFGSSession::CTFGSSession( const CSteamID & steamID, CGCSharedObjectCache *pCache, uint32 unServerAddr, uint16 usServerPort ) 
	: CEconGSSession( steamID, pCache, unServerAddr, usServerPort )
	, m_unAccountID( 0 )
	, m_bIsRemovingAll( false )
	, m_iScoreIndex( 0 )
	, m_jobIDSaveAccountRecord( k_GIDNil )
	, m_rtLastTimeScoreCalculated( 0 )
	, m_rtTimeToSaveScore( 0 )
	, m_mapAccountToStartTime( DefLessFunc( uint32 ) )
	, m_mapReservedSlots( DefLessFunc( uint32 ) )
	, m_bIsValveServer( BIsIPInValveAddressSpace( unServerAddr ) )
	, m_iScoreTotal( 0 )
{
	memset( m_iScores, 0, sizeof( m_iScores ) );
	MarkAccess();
}

// -------------------------------------------------------------------------
//
// -------------------------------------------------------------------------
CTFGSSession::~CTFGSSession()
{
}

// -------------------------------------------------------------------------
// Purpose: Runs on each session once every five seconds.  If you have 
//			periodic work for the session to do, add it here. This does not
//			run as part of a job, so long-running work will need to run a 
//			job to perform that work.
// -------------------------------------------------------------------------
void CTFGSSession::Run()
{
	VPROF_BUDGET( "CTFGSSession::Run()", VPROF_BUDGETGROUP_STEAM );

	// If we're locked try again later
	if ( GGCTF()->IsSteamIDLocked( GetSteamID() ) )
		return;

	CGCGSSession::Run();

	// If the session is stale, check to see if it's still around on Steam
	if ( CRTime::RTime32TimeCur() > m_rTime32LastAccess &&
		 CRTime::RTime32TimeCur() - m_rTime32LastAccess > (uint32)cv_gs_session_stale_seconds.GetInt() )
	{
		CGCJob *pJob = new CGCJobVerifySession( GGCTF(), GetSteamID() );
		pJob->StartJob( NULL );
	}

	// expire duels that haven't been started and are old
	for ( int i = 0; i < m_vecDuels.Count(); )
	{
		duel_minigame_t &duel = m_vecDuels[i];
		if ( duel.m_bStarted == false && duel.m_rtExpireTime < CRTime::RTime32TimeCur() )
		{
			m_vecDuels.FastRemove( i );
		}
		else
		{
			++i;
		}
	}

	// expire reserved slots
	ReservedSlots_Expire();

	// run any holiday specific code
	if ( GGCTF()->IsHolidayActive( kHoliday_Halloween ) )
	{
		Halloween_Run( this );
	}
	
	// calculate the current score
	CalculateScore();
}

// -------------------------------------------------------------------------
// Purpose: Make a note that the session was accessed so that we can age
//			them out as appropriate.
// -------------------------------------------------------------------------
void CTFGSSession::MarkAccess()
{
	m_rTime32LastAccess = CRTime::RTime32TimeCur();
}


// -----------------------------------------------------------------------------
// Purpose: Called when users are added or removed from the session
// -----------------------------------------------------------------------------
void CTFGSSession::PreAddUser( const CSteamID &steamIDUser )
{
	CEconGSSession::PreAddUser( steamIDUser );

	OnNumUsersChanged();

	CEconUserSession *pNewUserSession = GGCGameBase()->FindEconUserSession( steamIDUser );
	if ( pNewUserSession )
	{
		int idx = m_mapAccountToStartTime.Find( steamIDUser.GetAccountID() );
		if ( !m_mapAccountToStartTime.IsValidIndex( idx ) )
		{
			MEM_ALLOC_CREDIT_( "CTFGSSession::AccountToStartTime" );
			AdjustScore( -cv_gs_session_scoring_connect_penalty.GetInt() );
			m_mapAccountToStartTime.Insert( steamIDUser.GetAccountID(), CRTime::RTime32TimeCur() );
		}

		pNewUserSession->RecordRewardPoints( this );

		// make sure there are no duels this player is in if they reconnect--sometimes the duel doesn't
		// get removed properly if the game server doesn't send a message to the GC
		FOR_EACH_VEC( m_vecDuels, i )
		{
			duel_minigame_t &duel = m_vecDuels[i];
			if ( duel.m_steamIDInitiator == steamIDUser || duel.m_steamIDTarget == steamIDUser )
			{
				m_vecDuels.FastRemove( i );
				break;
			}
		}

		ReservedSlots_Remove( steamIDUser );
	}
}


// -----------------------------------------------------------------------------
// Purpose: Called when users are added or removed from the session
// -----------------------------------------------------------------------------
void CTFGSSession::PreRemoveUser( const CSteamID &steamIDUser )
{
}


// -----------------------------------------------------------------------------
// Purpose: Called when users are added or removed from the session
// -----------------------------------------------------------------------------
void CTFGSSession::PostRemoveUser( const CSteamID &steamIDUser )
{
	CEconGSSession::PostRemoveUser( steamIDUser );
	// We need to unsubscribe all existing users from the leaving user's cache,
	// and unsubscribe the leaving user from all existing users' caches.
	CEconUserSession *pLeavingUserSession = GGCGameBase()->FindEconUserSession( steamIDUser );
	if ( pLeavingUserSession )
	{
		pLeavingUserSession->RecordRewardPoints( this );

		ReservedSlots_Remove( steamIDUser );
	}
	if ( !m_bIsRemovingAll )
	{
		OnNumUsersChanged();
		CalculateScore();
	}
}

// -----------------------------------------------------------------------------
// Purpose: 
// -----------------------------------------------------------------------------
void CTFGSSession::PreRemoveAllUsers()
{
	m_bIsRemovingAll = true;
	OnNumUsersChanged();
	CalculateScore();
}

// -----------------------------------------------------------------------------
// Purpose: 
// -----------------------------------------------------------------------------
void CTFGSSession::PostRemoveAllUsers()
{
	m_bIsRemovingAll = false;
}

// -----------------------------------------------------------------------------
// Purpose: 
// -----------------------------------------------------------------------------
void CTFGSSession::Dump( bool bFull ) const
{
	CGCGSSession::Dump( bFull );
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Number of Reserved Slots: %d\n", m_mapReservedSlots.Count() );
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Current Level: %s\n", m_strCurrentLevelName.Get() != NULL ? m_strCurrentLevelName.Get() : "<none>" );
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Account ID: %d\n", m_unAccountID );
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Number of Duels: %d\n", m_vecDuels.Count() );
	}
}

// -----------------------------------------------------------------------------
void CTFGSSession::YieldingStartAuthentication()
{

	// Valve server?
	if ( m_bIsValveServer )
	{

		EUniverse universe = GGCHost()->GetUniverse();

		// It's one of ours.  See if there's already an account, by IP
		CSQLAccess sqlAccess;
		static const CColumnSet csGameServerAccount = CSET_3_COL( CSchGameServerAccount, k_iField_unAccountID, k_iField_identityToken, k_iField_unOwnerAccountID );
		static const CColumnSet csWhereClause = CSET_2_COL( CSchGameServerAccount, k_iField_unValveIP, k_iField_unValvePort ); 
		CSchGameServerAccount schGameServerAccount;
		schGameServerAccount.m_unValveIP = GetAddr();
		schGameServerAccount.m_unValvePort = GetPort();
		bool bSuccess = true;
		if ( sqlAccess.BYieldingReadRecordWithWhereColumns( &schGameServerAccount, csGameServerAccount, csWhereClause ) )
		{
			// Already exists.  We had better know the ID
			Assert( schGameServerAccount.m_unAccountID );
			SetAccountID( schGameServerAccount.m_unAccountID );
			SetOwnerSteamID( CSteamID( schGameServerAccount.m_unOwnerAccountID, universe, k_EAccountTypeIndividual ) );
		}
		else
		{

			uint32 unAccountID = GGCTF()->GetNextGameServerAccountID();

			// Create a new account
			CEconGameServerAccount *pGameServerAccount = new CEconGameServerAccount();
			pGameServerAccount->Obj().m_unAccountID = unAccountID;
			// create a randomized token using all printable ASCII characters
			char identityToken[16];
			GameServerAccount_GenerateIdentityToken( identityToken, ARRAYSIZE( identityToken ) );
			WRITE_VAR_CHAR_FIELD( pGameServerAccount->Obj(), m_identityToken, identityToken );
			pGameServerAccount->Obj().m_unFlags = 0;
			pGameServerAccount->Obj().m_eOrigin = kGSAOrigin_AutoRegister;
			pGameServerAccount->Obj().m_rtime32Created = CRTime::RTime32TimeCur();
			pGameServerAccount->Obj().m_unValveIP = GetAddr();
			pGameServerAccount->Obj().m_unValvePort = GetPort();

			// Select steam account to own the server
			switch ( universe )
			{
				case k_EUniversePublic:
					// Public steam universe: "gordon_dedicated_server"
					// http://steamsupport/account_main.php?steamID=76561198043634209
					m_steamIDOwner.SetFromUint64( 76561198043634209UL );
					break;

				case k_EUniverseBeta:
					// Beta steam universe: "gordon_dedicated_server"
					// http://steamsupportbeta/account_main.php?steamID=148618791998439818
					m_steamIDOwner.SetFromUint64( 148618791998439818UL );
					break;

				default:
					Assert( false );
				case k_EUniverseDev:
					// Dev steam universe: Just assign it to account #1
					m_steamIDOwner.Set( 1, universe, k_EAccountTypeIndividual );
					break;
			}
			Assert( m_steamIDOwner.GetEUniverse() == universe );
			pGameServerAccount->Obj().m_unOwnerAccountID = m_steamIDOwner.GetAccountID();

			// This is a new server.  This *should* rarely occur, so let's send some spew.
			// If it fills up the log, it's a problem, anyway
			EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Auto-registering valve server at address %d.%d.%d.%d:%d, account ID %d\n",
				(schGameServerAccount.m_unValveIP>>24)&255, (schGameServerAccount.m_unValveIP>>16)&255, (schGameServerAccount.m_unValveIP>>8)&255, schGameServerAccount.m_unValveIP&255,
				schGameServerAccount.m_unValvePort, unAccountID );

			// Create it
			CSQLAccess sqlAccess;
			bSuccess = sqlAccess.BBeginTransaction( "AutoRegisterGameServer" );
			bSuccess &= pGameServerAccount->BYieldingAddInsertToTransaction( sqlAccess );
			bSuccess &= sqlAccess.BCommitTransaction();

			CEconSharedObjectCache *pSOCache = YieldingGetOwnerSharedObjectCache();
			if ( pSOCache && bSuccess )
			{
				pSOCache->AddObject( pGameServerAccount );
				SetAccountID( unAccountID );
			}
			else
			{
				delete pGameServerAccount;
				EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "!FAILED! to register!" );
				bSuccess = false;
			}
		}

		// OK, now finish up, the same as if they had successfully responded
		// to the auth challenge
		CEconGameServerAccount *pGameServerAccount = NULL;
		if ( bSuccess )
		{
			pGameServerAccount = YieldingGetGameServerAccount();
		}
		if ( pGameServerAccount )
		{
			YieldingFinishAuthentication( pGameServerAccount );
		}

		// Send a confirmation message to the server, so something will get spit out --- for diagnostic purposes.
		GCSDK::CProtoBufMsg< CMsgGC_GameServer_AuthResult > msg( k_EMsgGC_GameServer_AuthResult );
		msg.Body().set_is_valve_server( true );
		if ( pGameServerAccount )
		{

			// populate standing and standing trend
			eGameServerScoreStanding standing;
			eGameServerScoreStandingTrend trend;
			CalculateStanding( pGameServerAccount, standing, trend );

			msg.Body().set_game_server_standing( standing );
			msg.Body().set_game_server_standing_trend( trend );
			msg.Body().set_authenticated( true );
		}
		else
		{
			msg.Body().set_authenticated( false );
			msg.Body().set_message( "Failed to auto-create game server session?" );
		}
		GGCTF()->BSendGCMsgToClient( GetSteamID(), msg );
	}
	else
	{
		// Start authentication.
		SendAuthChallenge();
	}
}

// -----------------------------------------------------------------------------
void CTFGSSession::YieldingFinishAuthentication( CEconGameServerAccount *pGameServerAccount )
{
	Assert( GetIsAuthenticated() );
	PopulateScores( pGameServerAccount );
	GGCTF()->AddAuthenticatedGameServer( GetAccountID(), GetSteamID() );
	// re-add to match-making
	CUtlString previousLevel = GetCurrentLevel();
	GGCTF()->NotifyGameServerChangedLevel( this, previousLevel.Get() );
}


// -----------------------------------------------------------------------------
// Purpose: 
// -----------------------------------------------------------------------------
void CTFGSSession::SendAuthChallenge()
{

	// We really shouldn't be sending another auth challenge, if they are already authenticated.
	if ( GetIsAuthenticated() )
	{
		netadr_t netadr;
		netadr.SetIPAndPort( GetAddr(), GetPort() );
		EmitInfo( SPEW_GC, 3, LOG_ALWAYS, "Sending auth challenge to game server %s %s, who is already authenticated?\n",
			 netadr.ToString(),
			 GetSteamID().Render()
		);
	}

	// Should be challenging our own servers...
	Assert( !m_bIsValveServer );

	GCSDK::CProtoBufMsg< CMsgGC_GameServer_AuthChallenge > msg( k_EMsgGC_GameServer_AuthChallenge );
	CFmtStr1024 sChallenge;
	sChallenge.AppendFormat( "%u", GetSteamID().GetAccountID() ^ CRTime::RTime32TimeCur() );
	m_strChallenge.Set( sChallenge );
	msg.Body().set_challenge_string( m_strChallenge.Get() );
	GGCTF()->BSendGCMsgToClient( GetSteamID(), msg );
}

// -----------------------------------------------------------------------------
// Purpose: 
// -----------------------------------------------------------------------------
CEconGameServerAccount *CTFGSSession::YieldingGetGameServerAccount() const
{
	return GetGameServerAccount( YieldingGetOwnerSharedObjectCache() );
}

// -----------------------------------------------------------------------------
// Purpose: Adjust score for current day, as well as long-running total
// -----------------------------------------------------------------------------
void CTFGSSession::AdjustScore( int iAmount )
{
	Assert( m_iScoreIndex >= 0 && m_iScoreIndex < Q_ARRAYSIZE(m_iScores) );
	m_iScores[ m_iScoreIndex ] += iAmount;
	m_iScoreTotal += iAmount;
}

// -----------------------------------------------------------------------------
// Purpose: 
// -----------------------------------------------------------------------------
void CTFGSSession::CalculateScore()
{
	// no need to do any of this in logon surge. We'll catch it in our first run
	// loop call after the surge ends
	if( GGCGameBase()->BIsInLogonSurge() )
		return;

	// job exists to save the account record?  don't bother saving the score
	if ( GGCGameBase()->GetJobMgr().BJobExists( m_jobIDSaveAccountRecord ) )
		return;

	// save the score at a different interval than we calculate the score
	if ( m_rtTimeToSaveScore != 0 && m_rtTimeToSaveScore < CRTime::RTime32TimeCur() )
	{
		m_jobIDSaveAccountRecord = GameServer_SaveAccountRecord( this );				
		m_rtTimeToSaveScore = 0;
		return;
	}

	// remove the timestamp for accounts that have been around long enough to max out the points
	// note that we keep data for user sessions that are no longer connected, to make sure users
	// can't over-penalize a server by connecting and disconnecting
	const int kMaxMinutes = cv_gs_session_scoring_max_minutes_per_user.GetInt();
	CSteamID steamID( 0, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	int iNumRelevantAccounts = 0;
	RTime32 rtNow = CRTime::RTime32TimeCur();
	int it = m_mapAccountToStartTime.FirstInorder();
	while ( m_mapAccountToStartTime.IsValidIndex( it ) )
	{
		int idx = it;
		it = m_mapAccountToStartTime.NextInorder( it );
		// remove if the expiry time is in the past
		RTime32 rtStartTime = m_mapAccountToStartTime[idx];
		RTime32 rtExpire = CRTime::RTime32DateAdd( rtStartTime, kMaxMinutes, k_ETimeUnitMinute );
		if ( rtExpire <= rtNow )
		{
			m_mapAccountToStartTime.RemoveAt( idx );
		}
		else
		{
			// see if the session is still around--if it is, it can contribute to the score
			uint32 unAccountID = m_mapAccountToStartTime.Key( idx );
			steamID.SetAccountID( unAccountID );
			if ( GGCGameBase()->FindUserSession( steamID ) != NULL )
			{
				++iNumRelevantAccounts;
			}
		}
	}

	// check to see if we need to reset
	CRTime now;
	now.SetToCurrentTime();
	int iDayOfWeek = now.GetDayOfWeek();
	if ( iDayOfWeek != m_iScoreIndex )
	{
		m_iScoreIndex = iDayOfWeek;
		m_iScores[ m_iScoreIndex ] = 0;
	}

	// now calculate the score based on how it has been since the last update
	// note that we only set the last time the score was calculated if we crossed the minute threshold
	if ( m_rtLastTimeScoreCalculated != 0 )
	{
		int dt = rtNow - m_rtLastTimeScoreCalculated;
		int minutes = dt / 60;
		if ( minutes > 0 )
		{
			int iScoreDelta = cv_gs_session_scoring_points_per_minute.GetInt() * minutes * min( iNumRelevantAccounts, cv_gs_session_scoring_max_players.GetInt() );
			if ( iScoreDelta != 0 )
			{
				AdjustScore( iScoreDelta );
				if ( m_steamIDOwner.IsValid() )
				{
					if ( m_rtTimeToSaveScore == 0 )
					{
						m_rtTimeToSaveScore = CRTime::RTime32DateAdd( CRTime::RTime32TimeCur(), cv_gs_session_save_score_interval.GetInt(), k_ETimeUnitMinute );
					}
				}
			}
			m_rtLastTimeScoreCalculated = rtNow;
		}
	}
	else
	{
		m_rtLastTimeScoreCalculated = rtNow;
	}
}

// -----------------------------------------------------------------------------
// Purpose: Called when users are added or removed from the session
// -----------------------------------------------------------------------------
void CTFGSSession::OnNumUsersChanged()
{
	// Iterating backwards because we'll remove users if they're not found
	for ( int i = GetUserCount() - 1; i >= 0; i-- )
	{
		// We may not be in a job, and we're not getting a locked session. No yielding!
		CEconUserSession *pUser = GGCGameBase()->FindEconUserSession( GetUserID( i ) );
		if ( !pUser || GetSteamID() != pUser->GetSteamIDGS()  )
		{
			// Evidence that our user list is out of sync. This user has either logged
			// off or moved on and we didn't hear about it.
			EmitError( SPEW_GC, "User %s on GS %s is either gone or no longer on this server\n", GetUserID( i ).Render(), GetSteamID().Render() );
			BRemoveUser( GetUserID( i ) );
			continue;
		}
	}
}

// -----------------------------------------------------------------------------
// Purpose: 
// -----------------------------------------------------------------------------
CEconSharedObjectCache *CTFGSSession::YieldingGetOwnerSharedObjectCache() const
{
	VPROF_BUDGET( "CTFGSSession::YieldingGetOwnerSharedObjectCache", VPROF_BUDGETGROUP_STEAM );
	if ( m_steamIDOwner.IsValid() )
	{
		return GGCTF()->YieldingFindOrLoadEconSOCache( m_steamIDOwner );
	}
	return NULL;
}


// -----------------------------------------------------------------------------
// Purpose: 
// -----------------------------------------------------------------------------
CEconGameServerAccount *CTFGSSession::GetGameServerAccount( CEconSharedObjectCache* pSOCache ) const
{
	if ( pSOCache )
	{
		CEconGameServerAccount index;
		index.Obj().m_unAccountID = m_unAccountID;
		return (CEconGameServerAccount*)pSOCache->FindSharedObject( index );
	}
	return NULL;
}

// -------------------------------------------------------------------------
// Mini-game: Duel

bool CTFGSSession::Duel_HasInitiatedDuelRequest( const CSteamID &steamIDInitiator, CSteamID *pSteamIDTarget, uint8 *pAsPlayerClass )
{
	FOR_EACH_VEC( m_vecDuels, i )
	{
		duel_minigame_t &duel = m_vecDuels[i];
		if ( duel.m_steamIDInitiator == steamIDInitiator )
		{
			if ( pSteamIDTarget )
			{
				*pSteamIDTarget = duel.m_steamIDTarget;
			}
			if ( pAsPlayerClass )
			{
				*pAsPlayerClass = duel.m_usAsPlayerClass;
			}
			return true;
		}
	}
	return false;
}

bool CTFGSSession::Duel_IsInADuel( const CSteamID &steamID )
{
	FOR_EACH_VEC( m_vecDuels, i )
	{
		duel_minigame_t &duel = m_vecDuels[i];
		if ( duel.m_steamIDInitiator == steamID || duel.m_steamIDTarget == steamID )
		{
			return duel.m_bStarted;
		}
	}
	return false;
}

duel_minigame_t *CTFGSSession::Duel_GetExisting( const CSteamID &steamIDInitiator, const CSteamID &steamIDTarget )
{
	FOR_EACH_VEC( m_vecDuels, i )
	{
		duel_minigame_t &duel = m_vecDuels[i];
		if ( duel.m_steamIDInitiator == steamIDInitiator && duel.m_steamIDTarget == steamIDTarget )
		{
			return &duel;
		}
	}
	return NULL;
}

void CTFGSSession::Duel_Add( const CSteamID &steamIDInitiator, const CSteamID &steamIDTarget, uint64 iItemID, uint8 usPlayerClass )
{
	int idx = m_vecDuels.AddToTail();
	duel_minigame_t &duel = m_vecDuels[idx];
	duel.m_steamIDInitiator = steamIDInitiator;
	duel.m_steamIDTarget = steamIDTarget;
	duel.m_iAssociatedItemID = iItemID;
	int secondsLifetime = 30;
	duel.m_rtExpireTime = CRTime::RTime32DateAdd( CRTime::RTime32TimeCur(), secondsLifetime, k_ETimeUnitSecond );
	duel.m_bStarted = false;
	duel.m_usAsPlayerClass = usPlayerClass;
}

void CTFGSSession::Duel_Start( const CSteamID &steamIDInitiator, const CSteamID &steamIDTarget )
{
	duel_minigame_t *pDuel = Duel_GetExisting( steamIDInitiator, steamIDTarget );
	if ( pDuel )
	{
		pDuel->m_bStarted = true;
	}
}

void CTFGSSession::Duel_Remove( const CSteamID &steamIDInitiator, const CSteamID &steamIDTarget )
{
	FOR_EACH_VEC( m_vecDuels, i )
	{
		duel_minigame_t &duel = m_vecDuels[i];
		if ( duel.m_steamIDInitiator == steamIDInitiator && duel.m_steamIDTarget == steamIDTarget )
		{
			m_vecDuels.FastRemove( i );
			return;
		}
	}
}

void CTFGSSession::Duel_RemoveRequests( const CSteamID &steamID )
{
	for ( int i = m_vecDuels.Count() - 1; i >= 0; --i )
	{
		duel_minigame_t &duel = m_vecDuels[i];
		if ( duel.m_bStarted == false && ( duel.m_steamIDTarget == steamID || duel.m_steamIDInitiator == steamID ) )
		{
			m_vecDuels.FastRemove( i );
		}
	}
}

int CTFGSSession::GetAverageScore() const
{
	int iScore = 0;
	for ( int i = 0; i < kMaxScoreHistory; ++i )
	{
		iScore += m_iScores[i];
	}
	iScore /= kMaxScoreHistory;
	return iScore;
}

int CTFGSSession::GetScore( int idx ) const
{
	Assert( idx >= 0 && idx < ARRAYSIZE( m_iScores ) );
	if ( idx >= 0 && idx < ARRAYSIZE( m_iScores ) )
	{
		return m_iScores[idx];
	}
	return 0;
}

void CTFGSSession::PopulateScores( CEconGameServerAccount *pGameServerAccount )
{
	if ( !pGameServerAccount )
	{
		Assert( pGameServerAccount );
		return;
	}
	m_iScoreIndex = clamp( pGameServerAccount->Obj().m_iScoreIndex, 0, kMaxScoreHistory - 1 );
	m_iScores[0] = pGameServerAccount->Obj().m_iScoreSun;
	m_iScores[1] = pGameServerAccount->Obj().m_iScoreMon;
	m_iScores[2] = pGameServerAccount->Obj().m_iScoreTue;
	m_iScores[3] = pGameServerAccount->Obj().m_iScoreWed;
	m_iScores[4] = pGameServerAccount->Obj().m_iScoreThu;
	m_iScores[5] = pGameServerAccount->Obj().m_iScoreFri;
	m_iScores[6] = pGameServerAccount->Obj().m_iScoreSat;
	m_iScoreTotal = pGameServerAccount->Obj().m_iScoreTotal;
}

void CTFGSSession::ReservedSlots_Add( const CSteamID &steamIDUser )
{
	MEM_ALLOC_CREDIT_( "CTFGSSession::ReservedSlots" );
	m_mapReservedSlots.Insert( steamIDUser.GetAccountID(), CRTime::RTime32TimeCur() + cv_gs_session_reserved_slot_stale_seconds.GetInt() );
}

int CTFGSSession::ReservedSlots_GetCount() const
{
	return m_mapReservedSlots.Count();
}

void CTFGSSession::ReservedSlots_Remove( const CSteamID &steamIDUser )
{
	m_mapReservedSlots.Remove( steamIDUser.GetAccountID() );
}

void CTFGSSession::ReservedSlots_Expire()
{
	RTime32 rtNow = CRTime::RTime32TimeCur();
	int it = m_mapReservedSlots.FirstInorder();
	while ( m_mapReservedSlots.IsValidIndex( it ) )
	{
		int idx = it;
		it = m_mapReservedSlots.NextInorder( it );
		RTime32 rtExpire = m_mapReservedSlots[idx];
		if ( rtExpire <= rtNow )
		{
			m_mapReservedSlots.RemoveAt( idx );
		}
	}
}
