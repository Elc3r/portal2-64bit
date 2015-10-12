//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with game server auth and such
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "econ_game_account_server.h"
#include "tf_gc.h"
#include "tf_gs_session.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

// -------------------------------------------------------------------------

GCConVar cv_max_owned_game_servers( "cv_max_owned_game_servers", "100" );
GCConVar cv_game_server_standing_trend_delta_fast( "cv_game_server_standing_trend_delta", "1000" );
GCConVar cv_game_server_standing_trend_delta( "cv_game_server_standing_trend_delta", "100" );

// -------------------------------------------------------------------------
void CalculateStanding( CEconGameServerAccount *pGameServerAccount, eGameServerScoreStanding &standing, eGameServerScoreStandingTrend &trend )
{
	if ( pGameServerAccount == NULL )
	{
		Assert( pGameServerAccount );
		standing = kGSStanding_Bad;
		trend = kGSStandingTrend_Steady;
		return;
	}

	// get the average score, not including today
	int iScores[CTFGSSession::kMaxScoreHistory];
	int iScoreIndex = clamp( pGameServerAccount->Obj().m_iScoreIndex, 0, CTFGSSession::kMaxScoreHistory - 1 );
	iScores[0] = pGameServerAccount->Obj().m_iScoreSun;
	iScores[1] = pGameServerAccount->Obj().m_iScoreMon;
	iScores[2] = pGameServerAccount->Obj().m_iScoreTue;
	iScores[3] = pGameServerAccount->Obj().m_iScoreWed;
	iScores[4] = pGameServerAccount->Obj().m_iScoreThu;
	iScores[5] = pGameServerAccount->Obj().m_iScoreFri;
	iScores[6] = pGameServerAccount->Obj().m_iScoreSat;
	int iAverageScore = 0;
	for ( int j = 0; j < CTFGSSession::kMaxScoreHistory; ++j )
	{
		if ( j != iScoreIndex )
		{
			iAverageScore += iScores[j];
		}
	}
	iAverageScore /= ( CTFGSSession::kMaxScoreHistory - 1 );
	// standing is based purely on being above or below 0
	standing = iAverageScore < 0 ? kGSStanding_Bad : kGSStanding_Good;
	int iScoreIndexYesterday = iScoreIndex > 0 ? iScoreIndex - 1 : CTFGSSession::kMaxScoreHistory - 1;
	// trend is based on deltas from average
	trend = kGSStandingTrend_Steady;
	int iScoreYesterday = iScores[iScoreIndexYesterday];
	int iScoreDelta = iScoreYesterday - iAverageScore;
	if ( iScoreDelta > cv_game_server_standing_trend_delta_fast.GetInt() )
	{
		trend = kGSStandingTrend_Up;
	}
	else if ( iScoreDelta > cv_game_server_standing_trend_delta.GetInt() )
	{
		trend = kGSStandingTrend_SteadyUp;
	}
	else if ( iScoreDelta < -cv_game_server_standing_trend_delta_fast.GetInt())
	{
		trend = kGSStandingTrend_Down;
	}
	else if ( iScoreDelta < -cv_game_server_standing_trend_delta.GetInt())
	{
		trend = kGSStandingTrend_SteadyDown;
	}
}

// -------------------------------------------------------------------------

class CGC_GS_SaveAccountRecord : public CGCGameBaseJob
{
public:
	CGC_GS_SaveAccountRecord( const CSteamID &steamID )
		: CGCGameBaseJob( GGCGameBase() )
		, m_steamIDGameServer( steamID )
	{
	}

	bool BSetScore( CEconSharedObjectCache *pSOCacheOwner, CEconGameServerAccount *pGameServerAccount, int iDay, int iScore )
	{
#define SET_SCORE( day, score ) \
		if ( pGameServerAccount->Obj().m_iScore##day != iScore ) \
		{  \
			pGameServerAccount->Obj().m_iScore##day = iScore; \
			pSOCacheOwner->DirtyObjectField( pGameServerAccount, CSchGameServerAccount::k_iField_iScore##day ); \
			return true; \
		}
		
		switch ( iDay )
		{
		case 0:	SET_SCORE( Sun, iScore ); break;
		case 1:	SET_SCORE( Mon, iScore ); break;
		case 2:	SET_SCORE( Tue, iScore ); break;
		case 3:	SET_SCORE( Wed, iScore ); break;
		case 4:	SET_SCORE( Thu, iScore ); break;
		case 5:	SET_SCORE( Fri, iScore ); break;
		case 6:	SET_SCORE( Sat, iScore ); break;
		}
		return false;

#undef SET_SCORE
	}

	virtual bool BYieldingRunGCJob()
	{
		CTFGSSession *pGameSession = (CTFGSSession*)m_pGCGameBase->FindGSSession( m_steamIDGameServer );
		if ( pGameSession == NULL )
			return true;

		// pull data out of the game session while we can, before the yield
		int iScoreIndex = pGameSession->GetScoreIndex();
		int iScores[CTFGSSession::kMaxScoreHistory];
		for ( int i = 0; i < CTFGSSession::kMaxScoreHistory; ++i )
		{
			iScores[i] = pGameSession->GetScore( i );
		}
		CEconGameServerAccount index;
		index.Obj().m_unAccountID = pGameSession->GetAccountID();

		// now yield to get the owner (game session may go away)
		CEconSharedObjectCache *pSOCacheOwner = pGameSession->YieldingGetOwnerSharedObjectCache();
		if ( pSOCacheOwner == NULL )
			return true;

		if ( !m_pGCGameBase->BYieldingLockSteamID( pSOCacheOwner->GetOwner() ) )
			return false;

		CEconGameServerAccount *pGameServerAccount = (CEconGameServerAccount*)pSOCacheOwner->FindSharedObject( index );
		if ( pGameServerAccount == NULL )
			return true;

		bool bDirty = false;
		if ( pGameServerAccount->Obj().m_iScoreIndex != iScoreIndex )
		{
			pGameServerAccount->Obj().m_iScoreIndex = iScoreIndex;
			pSOCacheOwner->DirtyObjectField( pGameServerAccount, CSchGameServerAccount::k_iField_iScoreIndex );
			bDirty = true;
		}
		if ( pGameServerAccount->Obj().m_iScoreTotal != pGameSession->GetScoreTotal() )
		{
			pGameServerAccount->Obj().m_iScoreTotal = pGameSession->GetScoreTotal();
			pSOCacheOwner->DirtyObjectField( pGameServerAccount, CSchGameServerAccount::k_iField_iScoreTotal );
			bDirty = true;
		}
		for ( int i = 0; i < CTFGSSession::kMaxScoreHistory; ++i )
		{
			bDirty |= BSetScore( pSOCacheOwner, pGameServerAccount, i, iScores[i] );
		}
		if ( bDirty )
		{
			m_pGCGameBase->AddCacheToWritebackQueue( pSOCacheOwner );
		}

		return true;
	}

protected:
	CSteamID m_steamIDGameServer;
};

JobID_t GameServer_SaveAccountRecord( CTFGSSession *pGameSession )
{
	CGC_GS_SaveAccountRecord *pJob = new CGC_GS_SaveAccountRecord( pGameSession->GetSteamID() );
	pJob->StartJob( NULL );
	return pJob->GetJobID();
}

// -------------------------------------------------------------------------

class CGC_GS_LevelInfo : public CGCTFJob
{
public:
	CGC_GS_LevelInfo( CGCTF *pGC ) : CGCTFJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg< CMsgGC_GameServer_LevelInfo > msg( pNetPacket );
		CSteamID steamIDGameServer( msg.Hdr().client_steam_id() );

		CTFGSSession *pGameSession = m_pGCTF->FindTFGSSession( steamIDGameServer );
		if ( pGameSession == NULL )
		{
			return true;
		}

		CUtlString previousLevel = pGameSession->GetCurrentLevel();

		bool bLevelLoaded = msg.Body().level_loaded();
		if ( bLevelLoaded )
		{
			CUtlString currentLevel = msg.Body().level_name().c_str();
			pGameSession->SetCurrentLevel( currentLevel.Get() );
		}
		else
		{
			pGameSession->SetCurrentLevel( "" );
		}
		m_pGCTF->NotifyGameServerChangedLevel( pGameSession, previousLevel.Get() );

		return true;
	}
};
GC_REG_JOB( CGCTF, CGC_GS_LevelInfo, "CGC_GS_LevelInfo", k_EMsgGC_GameServer_LevelInfo, GCSDK::k_EServerTypeGC );

// -------------------------------------------------------------------------

class CGC_GS_AuthChallengeResponse : public CGCTFJob
{
public:
	CGC_GS_AuthChallengeResponse( CGCTF *pGC ) : CGCTFJob( pGC ) { }

	bool BSendRejection( CTFGSSession *pGameSession, const char *msg )
	{
		// tell the game server
		GCSDK::CProtoBufMsg< CMsgGC_GameServer_AuthResult > msg_response( k_EMsgGC_GameServer_AuthResult );
		msg_response.Body().set_authenticated( false );
		msg_response.Body().set_message( msg );

		// Make sure they don't hang around!
		if ( pGameSession->GetIsAuthenticated() )
		{
			// Make sure we don't have a session hanging around
			m_pGCTF->RemoveAuthenticatedGameServer( pGameSession );
			Assert( !pGameSession->GetIsAuthenticated() );
		}
		m_pGCTF->BSendGCMsgToClient( pGameSession->GetSteamID(), msg_response );
		return true;
	}

	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg< CMsgGC_GameServer_AuthChallengeResponse > msg( pNetPacket );
		CSteamID steamIDGameServer( msg.Hdr().client_steam_id() );
		uint32 nGSAccountID = msg.Body().game_server_account_id();

		CTFGSSession *pGameSession = m_pGCTF->YieldingGetLockedTFGSSession( steamIDGameServer );
		if ( pGameSession == NULL )
			return true;

		netadr_t netadr;
		netadr.SetIPAndPort( pGameSession->GetAddr(), pGameSession->GetPort() );

		// We really shouldn't be sending another auth challenge, if they are already authenticated.
		if ( pGameSession->GetIsAuthenticated() )
		{
			netadr_t netadr;
			netadr.SetIPAndPort( pGameSession->GetAddr(), pGameSession->GetPort() );
			EmitInfo( SPEW_GC, 3, LOG_ALWAYS, "Received auth challenge response from game server %s %s for account %d, who is already authenticated to account %d?\n",
				 netadr.ToString(),
				 pGameSession->GetSteamID().Render(),
				 nGSAccountID,
				 pGameSession->GetAccountID()
			);
			if ( pGameSession->GetAccountID() != nGSAccountID )
			{
				return BSendRejection( pGameSession, CFmtStr( "You are already logged into account %d but attempting to log into account %d.  You have been logged out of all accounts,", pGameSession->GetAccountID(), nGSAccountID ).Access() );
			}
		}

		unsigned char computedDigest[16];
		if ( msg.Body().hashed_challenge_string().size() != sizeof( computedDigest ) )
		{
			return BSendRejection( pGameSession, "Incorrect challenge size" );
		}

		memcpy( computedDigest, msg.Body().hashed_challenge_string().data(), sizeof( computedDigest ) );

		// Load the account from SQL
		CSQLAccess sqlAccess;
		static const CColumnSet csGameServerAccount = CSET_2_COL( CSchGameServerAccount, k_iField_unOwnerAccountID, k_iField_identityToken );
		static const CColumnSet csWhereClause = CSET_1_COL( CSchGameServerAccount, k_iField_unAccountID ); 
		CSchGameServerAccount schGameServerAccount;
		schGameServerAccount.m_unAccountID = nGSAccountID;
		if ( sqlAccess.BYieldingReadRecordWithWhereColumns( &schGameServerAccount, csGameServerAccount, csWhereClause ) == false )
			return BSendRejection( pGameSession, "No such game account" );

		const char *pIdentityToken = READ_VAR_CHAR_FIELD( schGameServerAccount, m_identityToken );
		if ( pIdentityToken == NULL )
			return BSendRejection( pGameSession, "Game account is missing identity token" );

		MD5Context_t ctx;
		unsigned char digest[16]; // The MD5 Hash
		memset( &ctx, 0, sizeof( ctx ) );
		memset( digest, 0, sizeof( digest ) );
		
		const CUtlString &identityChallenge = pGameSession->GetIdentityChallenge();
		// hash together the identity token and the challenge
		MD5Init( &ctx );
		MD5Update( &ctx, (unsigned char*)pIdentityToken, Q_strlen( pIdentityToken ) );
		MD5Update( &ctx, (unsigned char*)identityChallenge.Get(), identityChallenge.Length() );
		MD5Final( digest, &ctx );
		
		// and compare
		if ( Q_memcmp( computedDigest, digest, sizeof( digest ) ) != 0 )
		{
			return BSendRejection( pGameSession, "Incorrect identity token" );
		}

		// if authenticated, make sure that the game server accounts have not been disabled
		CSteamID steamIDOwner( schGameServerAccount.m_unOwnerAccountID, GGCHost()->GetUniverse(), k_EAccountTypeIndividual );		
		pGameSession->SetOwnerSteamID( steamIDOwner );
		pGameSession->SetAccountID( nGSAccountID );
		CEconSharedObjectCache *pSOCacheOwner = pGameSession->YieldingGetOwnerSharedObjectCache();
		if ( pSOCacheOwner == NULL )
		{
			pGameSession->SetAccountID( 0 );
			return BSendRejection( pGameSession, "Cannot locate owner's steam account" );
		}
		CEconGameAccount *pGameAccountOwner = pSOCacheOwner->GetGameAccount();
		if ( pGameAccountOwner == NULL )
		{
			pGameSession->SetAccountID( 0 );
			return BSendRejection( pGameSession, "Cannot locate owner's game account" );
		}
		if ( pGameAccountOwner->Obj().m_unFlags & kGameAccountFlags_OwnedGameServersDisabled )
		{
			pGameSession->SetAccountID( 0 );
			return BSendRejection( pGameSession, "Game servers are disabled for the Steam ID that owns this game server account" );
		}

		// another check to make sure that there wasn't another game session using the same account id
		// check to see if someone else has been authenticated with this game server account id 
		CSteamID steamIDOtherGameServer;
		if ( m_pGCTF->GetAuthenticatedServerSteamIDByAccountID( nGSAccountID, steamIDOtherGameServer ) )
		{
			if ( steamIDOtherGameServer == steamIDGameServer )
			{
				EmitError( SPEW_GC, "Game Server %s (%s) logged into the account id %d multiple times!\n", 
						   pGameSession->GetSteamID().Render(),
						   netadr.ToString(),
						   msg.Body().game_server_account_id() );
			}
			else
			{
				CTFGSSession *pOtherGameSession = m_pGCTF->FindTFGSSession( steamIDOtherGameServer );
				if ( pOtherGameSession )
				{
					// there was another session!  we need to remove that game session from authentication
					CFmtStr sServerAddr, sServerAddrOther;
					sServerAddr = netadr.ToString();
					netadr.SetIPAndPort( pOtherGameSession->GetAddr(), pOtherGameSession->GetPort() );
					sServerAddrOther = netadr.ToString();
					EmitError( SPEW_GC, "Game Server %s (%s) is trying to use the game server account id %d, but another Game Server has already been authenticated as %s (%s)!\n", 
							   pGameSession->GetSteamID().Render(),
							   sServerAddr.Access(),
							   msg.Body().game_server_account_id(),
							   steamIDOtherGameServer.Render(),
							   sServerAddrOther.Access() );

					// Send them a message and kick them off
					BSendRejection( pOtherGameSession, CFmtStr( "Server at %s logging into account %d; kicking your server at %s off of that account", sServerAddr.Access(), nGSAccountID, sServerAddrOther.Access() ).Access() );
				}
			}
		}

		// Check if server is banned by IP or account
		{

			const char *pchQuery = "SELECT COUNT(*) FROM BannedGameServer WHERE IPAddress = ? OR AccountID = ?";
			sqlAccess.AddBindParam( (int32)pGameSession->GetAddr() ); // Remember, SQL doesn't have unsigned types
			sqlAccess.AddBindParam( (int32)msg.Body().game_server_account_id() );

			int nResult = -1;
			if ( !sqlAccess.BYieldingExecuteScalarInt( "GS Logon check if banned", pchQuery, &nResult ) )
			{
				pGameSession->SetAccountID( 0 );
				return BSendRejection( pGameSession, "SQL failure during ban check" );
			}
			if ( nResult != 0 )
			{
				pGameSession->SetAccountID( 0 );
				return BSendRejection( pGameSession, "Cannot sign into a registered account.  Your IP address or game server account is currently banned." );
			}
		}

		// finally, set the appropriate values
		CEconGameServerAccount *pGameServerAccount = pGameSession->YieldingGetGameServerAccount();
		if ( pGameServerAccount == NULL )
		{
			EmitError( SPEW_GC, "Game Server account id %d (%s, GSSteam=%s, ownerSteamID=%s) authenticated, but cannot find game server account?!\n", 
				msg.Body().game_server_account_id(),
				netadr.ToString(),
				steamIDGameServer.Render(),
				steamIDOwner.Render()
			);

			// give them a failure reply.
			pGameSession->SetAccountID( 0 );
			return BSendRejection( pGameSession, "Cannot locate game server account" );
		}

		pGameSession->YieldingFinishAuthentication( pGameServerAccount );

		// populate standing and standing trend
		eGameServerScoreStanding standing = kGSStanding_Bad;
		eGameServerScoreStandingTrend trend = kGSStandingTrend_Down;
		CalculateStanding( pGameServerAccount, standing, trend );

		// Send them the success message
		GCSDK::CProtoBufMsg< CMsgGC_GameServer_AuthResult > msg_response( k_EMsgGC_GameServer_AuthResult );
		msg_response.Body().set_authenticated( true );
		msg_response.Body().set_game_server_standing( standing );
		msg_response.Body().set_game_server_standing_trend( trend );
		return m_pGCTF->BSendGCMsgToClient( pGameSession->GetSteamID(), msg_response );
	}
};
GC_REG_JOB( CGCTF, CGC_GS_AuthChallengeResponse, "CGC_GS_AuthChallengeResponse", k_EMsgGC_GameServer_AuthChallengeResponse, GCSDK::k_EServerTypeGC );

// -------------------------------------------------------------------------

class CGC_GS_CreateIdentity : public CGCTFJob
{
public:
	CGC_GS_CreateIdentity( CGCTF *pGC ) : CGCTFJob( pGC ) { }

	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg< CMsgGC_GameServer_CreateIdentity > msg( pNetPacket );
		CSteamID steamID( msg.Hdr().client_steam_id() );

		bool bConsoleJob = false;
		BYieldingRunJob( m_pGCTF, steamID, bConsoleJob );

		return true;
	}

	static bool BYieldingRunJob(
		CGCTF *pGC, const CSteamID &steamID, bool bConsoleJob )
	{

		CTFUserSession *pUserSession = pGC->YieldingGetLockedTFUserSession( steamID );
		if ( pUserSession == NULL )
		{
			if ( bConsoleJob )
			{
				EmitError( SPEW_CONSOLE, "No player session.  Player must be currently playing TF\n" );
			}
			return false;
		}


		bool bSuccess = false;
		GCSDK::CProtoBufMsg< CMsgGC_GameServer_CreateIdentityResponse > msg_response( k_EMsgGC_GameServer_CreateIdentityResponse );
		msg_response.Body().set_status( CMsgGC_GameServer_CreateIdentityResponse::kStatus_GenericFailure ); // assume the worst
		if ( bConsoleJob || pUserSession->GetEconSOCache()->BAllowedToCreateOwnedGameServerAccount() )
		{
			CGCSharedObjectTypeCache *pTypeCache = pUserSession->GetEconSOCache()->GetTypeCache( CEconGameServerAccount::k_nTypeID, true );
			uint32 unCount = pTypeCache->GetCount();		
			if ( bConsoleJob || unCount < (uint32)cv_max_owned_game_servers.GetInt() )
			{
				CEconSharedObjectCache *pSOCache = pUserSession->GetEconSOCache();
				// need to pull this out
				CEconGameServerAccount *pGameServerAccount = new CEconGameServerAccount();
				pGameServerAccount->Obj().m_unAccountID = GGCTF()->GetNextGameServerAccountID();
				pGameServerAccount->Obj().m_unOwnerAccountID = pSOCache->GetOwner().GetAccountID();
				pGameServerAccount->Obj().m_unValveIP = 0;
				pGameServerAccount->Obj().m_unValvePort = 0;
				// create a randomized token
				char identityToken[16];
				GameServerAccount_GenerateIdentityToken( identityToken, ARRAYSIZE( identityToken ) );
				WRITE_VAR_CHAR_FIELD( pGameServerAccount->Obj(), m_identityToken, identityToken );
				pGameServerAccount->Obj().m_unFlags = 0;
				pGameServerAccount->Obj().m_eOrigin = kGSAOrigin_Player;
				pGameServerAccount->Obj().m_rtime32Created = CRTime::RTime32TimeCur();

				CSQLAccess sqlAccess;
				bSuccess = sqlAccess.BBeginTransaction( "AddGameServer" );

				bSuccess &= pGameServerAccount->BYieldingAddInsertToTransaction( sqlAccess );
				bSuccess &= sqlAccess.BCommitTransaction();

				if ( bSuccess )
				{
					if ( bConsoleJob )
					{
						// Dump results to the console
						EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS,
							"tf_server_identity_account_id = %u\n",
							pGameServerAccount->Obj().m_unAccountID
						);
						EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS,
							"tf_server_identity_token = %s\n",
							identityToken
						);
					}
					else
					{
						// Put it into the message
						msg_response.Body().set_status( CMsgGC_GameServer_CreateIdentityResponse::kStatus_Created );
						msg_response.Body().set_game_server_account_id( pGameServerAccount->Obj().m_unAccountID );
						msg_response.Body().set_game_server_identity_token( identityToken );
					}
					pSOCache->AddObject( pGameServerAccount );
				}
				else
				{
					delete pGameServerAccount;

					if ( bConsoleJob )
					{
						EmitError( SPEW_CONSOLE, "Failed to create GS identity\n" );
					}
				}
			}
			else
			{
				msg_response.Body().set_status( CMsgGC_GameServer_CreateIdentityResponse::kStatus_TooMany );
			}
		}
		else
		{
			msg_response.Body().set_status( CMsgGC_GameServer_CreateIdentityResponse::kStatus_NoPrivs );
		}

		// send the reply, if we were called from a message
		if ( !bConsoleJob )
		{
			msg_response.Body().set_account_created( bSuccess );
			pGC->BSendGCMsgToClient( steamID, msg_response );
		}

		return bSuccess;
	}
};
GC_REG_JOB( CGCTF, CGC_GS_CreateIdentity, "CGC_GS_CreateIdentity", k_EMsgGC_GameServer_CreateIdentity, GCSDK::k_EServerTypeGC );

GC_CON_COMMAND( gs_create_identity, "<accountID> <num>\n\tCreates <num> game server identities for the specified steam ID" )
{
	if ( !BCheckArgs( 2, args, gs_create_identity_command ) )
		return;

	CSteamID playerID = GGCGameBase()->YieldingGuessSteamIDFromInput( args[1] );
	if( !playerID.IsValid() )
	{
		EmitError( SPEW_CONSOLE, "Invalid AccountID %s\n", args[1] );
		return;
	}

	if ( playerID.GetEUniverse() != GGCHost()->GetUniverse() )
	{
		EmitError( SPEW_GC, "Wrong universe for Steam ID.\n" );
		return;
	}

	int nNumAccounts = atoi(args[2]);
	if ( nNumAccounts < 1 || nNumAccounts > 100 )
	{
		EmitError( SPEW_GC, "Please enter a <num> from 1...100.\n" );
		return;
	}

	// Loop over number of accounts requested and do a new job for each one.
	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Creating %d game servers for steam ID %s, from console command request\n", nNumAccounts, playerID.Render() );
	for ( int i = 0 ; i < nNumAccounts ; ++i )
	{

		bool bConsoleJob = true;
		if ( !CGC_GS_CreateIdentity::BYieldingRunJob( GGCTF(), playerID, bConsoleJob ) )
		{
			break;
		}
	}
}

// -------------------------------------------------------------------------

class CGC_GS_List : public CGCTFJob
{
public:
	CGC_GS_List( CGCTF *pGC ) : CGCTFJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg< CMsgGC_GameServer_List > msg( pNetPacket );
		CSteamID steamID( msg.Hdr().client_steam_id() );

		CTFUserSession *pUserSession = m_pGCTF->FindTFUserSession( steamID );
		if ( pUserSession == NULL )
		{
			return true;
		}

		GCSDK::CProtoBufMsg< CMsgGC_GameServer_ListResponse > msg_response( k_EMsgGC_GameServer_ListResponse );

		CGCSharedObjectTypeCache *pTypeCache = pUserSession->GetEconSOCache()->GetTypeCache( CEconGameServerAccount::k_nTypeID );
		if ( pTypeCache )
		{
			for ( uint32 i = 0; i < pTypeCache->GetCount(); ++i )
			{
				CEconGameServerAccount *pGameServerAccount = (CEconGameServerAccount*)pTypeCache->GetObject( i );
				CMsgGC_GameServer_ListResponse_GameServerIdentity *pIdentity = msg_response.Body().add_owned_game_servers();
				pIdentity->set_game_server_account_id( pGameServerAccount->Obj().m_unAccountID );
				const char *pIdentityToken = READ_VAR_CHAR_FIELD( pGameServerAccount->Obj(), m_identityToken );
				pIdentity->set_game_server_identity_token( pIdentityToken );
				// populate standing and standing trend
				eGameServerScoreStanding standing = kGSStanding_Bad;
				eGameServerScoreStandingTrend trend = kGSStandingTrend_Down;
				CalculateStanding( pGameServerAccount, standing, trend );
				pIdentity->set_game_server_standing( standing );
				pIdentity->set_game_server_standing_trend( trend );
			}
		}

		m_pGCTF->BSendGCMsgToClient( steamID, msg_response );

		return true;
	}
};
GC_REG_JOB( CGCTF, CGC_GS_List, "CGC_GS_List", k_EMsgGC_GameServer_List, GCSDK::k_EServerTypeGC );

// -------------------------------------------------------------------------

class CGC_GS_ResetIdentity : public CGCTFJob
{
public:
	CGC_GS_ResetIdentity( CGCTF *pGC ) : CGCTFJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg< CMsgGC_GameServer_ResetIdentity > msg( pNetPacket );
		CSteamID steamID( msg.Hdr().client_steam_id() );

		GCSDK::CProtoBufMsg< CMsgGC_GameServer_ResetIdentityResponse > msg_response( k_EMsgGC_GameServer_ResetIdentityResponse );
		msg_response.Body().set_game_server_identity_token_reset( false );

		CTFUserSession *pUserSession = m_pGCTF->YieldingGetLockedTFUserSession( steamID );
		if ( pUserSession == NULL )
		{
			return true;
		}

		if ( pUserSession->GetEconSOCache()->BAllowedToCreateOwnedGameServerAccount() == false )
			return false;

		CEconSharedObjectCache *pSOCache = pUserSession->GetEconSOCache();
		CEconGameServerAccount soIndex;
		soIndex.Obj().m_unAccountID = msg.Body().game_server_account_id();
		CEconGameServerAccount *pGameServerAccount = (CEconGameServerAccount *) pSOCache->FindSharedObject( soIndex );
		if ( !pGameServerAccount )
		{
			GGCTF()->BSendGCMsgToClient( steamID, msg_response );
			return false;
		}

		CSQLAccess sqlAccess;
		CSharedObjectTransaction transaction( sqlAccess, "GameServerResetIdentityToken" );

		transaction.AddManagedObject( pSOCache, pGameServerAccount );

		// create a randomized token using all printable ASCII characters
		char identityToken[16];
		GameServerAccount_GenerateIdentityToken( identityToken, ARRAYSIZE( identityToken ) );
		WRITE_VAR_CHAR_FIELD( pGameServerAccount->Obj(), m_identityToken, identityToken );

		transaction.BModifiedObject( pGameServerAccount, CSchGameServerAccount::k_iField_identityToken );

		if ( !transaction.BYieldingCommit() )
			return false;

		// send response to client
		msg_response.Body().set_game_server_account_id( msg.Body().game_server_account_id() );
		msg_response.Body().set_game_server_identity_token( identityToken );
		msg_response.Body().set_game_server_identity_token_reset( true );
		GGCTF()->BSendGCMsgToClient( steamID, msg_response );

		return true;
	}
};
GC_REG_JOB( CGCTF, CGC_GS_ResetIdentity, "CGC_GS_ResetIdentity", k_EMsgGC_GameServer_ResetIdentity, GCSDK::k_EServerTypeGC );
