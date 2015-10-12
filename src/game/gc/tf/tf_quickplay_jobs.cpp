//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "tf_gc.h"
#include "rtime.h"

#include "tf_matchmaking_scoring.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

GCConVar tf_matchmaking_min_games( "tf_matchmaking_min_games", "20", FCVAR_REPLICATED );
GCConVar cv_matchmaking_reputation_max( "cv_matchmaking_reputation_max", "10000", 0, "Reputation score value at which further increases do not give you more bonus towards quickplay" );
GCConVar cv_matchmaking_reputation_max_score( "cv_matchmaking_reputation_max_score", ".5", 0, "Max quickplay score adjustment based on reputation." );
GCConVar cv_matchmaking_noise( "cv_matchmaking_noise", ".1", 0, "Magnitude of noise to add to score (0....x)." );

//-----------------------------------------------------------------------------
// Purpose: Score list of servers sent to GC
//-----------------------------------------------------------------------------
class CGCTFQuickplay_ScoreServers : public CGCTFJob
{
public:
	CGCTFQuickplay_ScoreServers( CGCTF *pGCTF ) : CGCTFJob( pGCTF ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgTFQuickplay_ScoreServers> msg( pNetPacket );
		CSteamID steamID( msg.Hdr().client_steam_id() );
		
		CTFUserSession *pUserSession = m_pGCTF->FindTFUserSession( steamID );
		if ( pUserSession == NULL )
		{
			return true;
		}

		// Guard against bad clients asking to score too many servers
		const int iNumServers = min( kTFMaxQuickPlayServersToScore, msg.Body().servers_size() );

		CSteamID steamIDBestServer;
		float fBestScore = -1e30f;

		// Fetch convars
		float fMaxReputationValue = cv_matchmaking_reputation_max.GetFloat();
		float fMaxReputationScore = cv_matchmaking_reputation_max_score.GetFloat();
		float fNoiseMag = cv_matchmaking_noise.GetFloat();

		// Read the convars outside the loop
		TF2ScoringNumbers_t scoringNumbers( steamID );

		CProtoBufMsg<CMsgTFQuickplay_ScoreServersResponse> msg_response( k_EMsgGC_QP_ScoreServersResponse );
		msg_response.Body().mutable_servers()->Reserve( iNumServers );
		// loop through servers specified in msg, score them, and stick them in the response
		for ( int i = 0; i < iNumServers; ++i )
		{
			VPROF_BUDGET( "CGCTFQuickplay_ScoreServers_Loop", VPROF_BUDGETGROUP_STEAM );
			const CMsgTFQuickplay_ScoreServers_ServerInfo &info = msg.Body().servers( i );
			CTFGSSession *pGameSession = m_pGCTF->FindTFGSSession( info.steam_id() );
			if ( pGameSession )
			{

				// Our own data had better be complete.
				Assert( pGameSession->GetAddr() && pGameSession->GetPort() );

				// The data we get from the client is more likely to be bogus,
				// but still let's at least assert once if it's bad
				AssertOnce( info.server_address() && info.server_port() );

				// @FD An address mismatch is possible.  The client may have the private IP, if he is on
				// the same LAN as the server.  In that case, we certainly don't want to reject the server,
				// since it has a very low ping and is a great server for him to play on!
				//// Make sure they know the proper address
				//if ( pGameSession->GetAddr() != info.server_address() || pGameSession->GetPort() != info.server_port() )
				//{
				//	// This is pretty suspicious, but I suppose it might be possible.
				//	AssertMsgOnce(false, "Address mismatch scoring server.  Client doesn't have proper address for server" );
				//	int iServerAddress = pGameSession->GetAddr();
				//	int iServerPort = pGameSession->GetPort();
				//	int iExpectedAddress = info.server_address();
				//	int iExpectedPort = info.server_port();
				//	EmitError( SPEW_GC, 
				//			   "Address mismatch scoring server (%d.%d.%d.%d:%d).  Client doesn't have proper address for server (%d.%d.%d.%d:%d)\n",
				//			   (iServerAddress >> 24) & 0xff, (iServerAddress >> 16) & 0xff, (iServerAddress >> 8) & 0xff, iServerAddress & 0xff, iServerPort,
				//			   (iExpectedAddress >> 24) & 0xff, (iExpectedAddress >> 16) & 0xff, (iExpectedAddress >> 8) & 0xff, iExpectedAddress & 0xff, iExpectedPort
				//				);
				//	continue;
				//}

				// How many confirmed clients do we know about?
				const int iNumSessionPlayers = pGameSession->GetUserCount();

				// Fetch reservations for those clients we have recently directed
				// to this server and we assume they attempted to join it.
				const int iNumReservedSlots = pGameSession->ReservedSlots_GetCount();
				const int iNumReportedPlayers = int( info.num_users() );
				//const int iDeltaPlayers = iNumSessionPlayers - iNumReportedPlayers;

				// Set max number of players.  We cap at the ideal number,
				// unless they are advertising an actual max.  (If this is
				// greater than the ideal number, they get a scoring penalty.)
				int iMaxPlayers = kTFQuickPlayIdealMaxNumberOfPlayers;
				if ( info.has_max_users() )
				{

					// But no matter what they say they are willing to accept,
					// limit the max number of players we will sent their way
					iMaxPlayers = min( info.max_users(), kTFQuickPlayMaxPlayers );
				}

				// Ignore "full" servers, measured either using the player count
				// they got from the game server, or the number we have.  Attempting
				// to join a full server is just really bad, so let's avoid it.
				if (
					iNumSessionPlayers+iNumReservedSlots >= iMaxPlayers
					&& iNumReportedPlayers+iNumReservedSlots >= iMaxPlayers
				)
				{
					EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "Quickplay - GameServer is full. Num Players: %d. Reserved: %d. Reported: %d\n", iNumSessionPlayers, iNumReservedSlots, iNumReportedPlayers );
					continue;
				}

				// Is this one of our servers?
				bool bValveServer = BIsIPInValveAddressSpace( pGameSession->GetAddr() );

				// got a real game server account and it is authenticated?
				bool bRegistered = false;
				if( bValveServer || GGCBase()->BIsInLogonSurge() )
				{
					bRegistered = true;
				}
				else if ( pGameSession->GetIsAuthenticated() )
				{
					VPROF_BUDGET( "CGCTFQuickplay_ScoreServers_Loop_Registered", VPROF_BUDGETGROUP_STEAM );

					CEconSharedObjectCache *pSOCacheOwner = pGameSession->YieldingGetOwnerSharedObjectCache();
					CEconGameServerAccount *pGameServerAccount = pGameSession->YieldingGetGameServerAccount();
					if ( pSOCacheOwner != NULL && pGameServerAccount != NULL )
					{
						CEconGameAccount *pGameAccountOwner = pSOCacheOwner->GetGameAccount();
						if ( ( pGameAccountOwner->Obj().m_unFlags & kGameAccountFlags_OwnedGameServersDisabled ) == 0 )
						{
							bRegistered = true;
						}
					}
				}

				{
					VPROF_BUDGET( "CGCTFQuickplay_ScoreServers_Loop_Output", VPROF_BUDGETGROUP_STEAM );


					// Perform basic server scoring.  We'll use the authenticated counts for this purpose
					int nHumans = iNumSessionPlayers+iNumReservedSlots;
					int nBots = 0;
					float fServerBasicScore = CalculateTFServerScore( nHumans, nBots, iMaxPlayers, bRegistered, bValveServer, scoringNumbers );

					// Get scoring based on connects/disconnects/players actually playing,
					// and convert to float
					float fServerReputationPct = (float)pGameSession->GetAverageScore() / fMaxReputationValue;

					// Limit the effect of this score.  No matter how great the community has been
					// over the past week, etc, if the ping is lousy or if nobody is there, it
					// still might be better to join a different server.  On the other hand,
					// Do not limit the downside.  If a server is terrible, let's steer people
					// away.
					fServerReputationPct = min( fServerReputationPct, 1.0f );

					// Scale to max quickplay score adjutsment
					float fServerHistoryScore = fServerReputationPct * fMaxReputationScore;

					// Finally, add just a bit of noise
					float fNoise = RandomFloat( 0.0f, fNoiseMag );

					// Sum up the result
					float fTotalScore = fServerBasicScore + fServerHistoryScore + info.user_score() + fNoise;

					// Add the server to the reply message
					CMsgTFQuickplay_ScoreServersResponse_ServerInfo *pScoredInfo = msg_response.Body().add_servers();				
					pScoredInfo->set_server_address( info.server_address() );
					pScoredInfo->set_server_port( info.server_port() );
					pScoredInfo->set_total_score( fTotalScore );
					pScoredInfo->set_steam_id( info.steam_id() );

					// save off best one
					if ( fTotalScore < fTotalScore )
					{
						steamIDBestServer = info.steam_id();
						fBestScore = fTotalScore;
					}
				}
			}
		}

		pUserSession->SetLastQuickplayTimestamp( CRTime::RTime32TimeCur() );

		// Assume he'll join the best one.
		//
		// (Eventually we might just only send him that data, rather than sending
		// the whole list --- but for now it's not much extra data, and it's
		// more conveinent for reporting purposes to just send everything.)
		//
		// reserve a slot on the game server
		if ( steamIDBestServer.IsValid() )
		{
			CTFGSSession *pGameSession = m_pGCTF->FindTFGSSession( steamIDBestServer );
			if ( pGameSession )
			{
				pGameSession->ReservedSlots_Add( steamID );
				// let the server know
				CProtoBufMsg<CMsgTFQuickplay_PlayerJoining> msg_player_joining( k_EMsgGC_QP_PlayerJoining );
				msg_player_joining.Body().set_account_id( steamID.GetAccountID() );
				m_pGCTF->BSendGCMsgToClient( steamIDBestServer, msg_player_joining );
			}
		}

		// send the message
		m_pGCTF->BSendGCMsgToClient( steamID, msg_response );

		return true;
	}
};

GC_REG_JOB( CGCTF, CGCTFQuickplay_ScoreServers, "CGCTFQuickplay_ScoreServers", k_EMsgGC_QP_ScoreServers, k_EServerTypeGC )
