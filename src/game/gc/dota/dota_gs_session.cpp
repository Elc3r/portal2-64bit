//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CDOTAGSSession object
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "convar.h"
#include "dota_gcjob_match.h"
#include "gcsdk/accountdetails.h"

using namespace GCSDK;

GCConVar cv_gs_session_stale_seconds( "gs_session_stale_seconds", "300" );

CDOTAGSSession::CDOTAGSSession( const CSteamID & steamID, CGCSharedObjectCache *pCache, uint32 unServerAddr, uint16 usServerPort ) 
: CGCGSSession( steamID, pCache, unServerAddr, usServerPort )
{
	MarkAccess();
}


// -------------------------------------------------------------------------
// Purpose: Runs on each session once every five seconds.  If you have 
//			periodic work for the session to do, add it here. This does not
//			run as part of a job, so long-running work will need to run a 
//			job to perform that work.
// -------------------------------------------------------------------------
void CDOTAGSSession::Run()
{
	// If we're locked try again later
	if ( GGCDOTA()->IsSteamIDLocked( GetSteamID() ) )
		return;

	CGCGSSession::Run();

	// If the session is stale, check to see if it's still around on Steam
	if ( CRTime::RTime32TimeCur() > m_rTime32LastAccess &&
		 CRTime::RTime32TimeCur() - m_rTime32LastAccess > (uint32)cv_gs_session_stale_seconds.GetInt() )
	{
		CGCJob *pJob = new CGCJobVerifySession( GGCDOTA(), GetSteamID() );
		pJob->StartJob( NULL );
	}
}


// -------------------------------------------------------------------------
// Purpose: Make a note that the session was accessed so that we can age
//			them out as appropriate.
// -------------------------------------------------------------------------
void CDOTAGSSession::MarkAccess()
{
	m_rTime32LastAccess = CRTime::RTime32TimeCur();
}


// -----------------------------------------------------------------------------
// Purpose: Called when users are added or removed from the session
// -----------------------------------------------------------------------------
void CDOTAGSSession::PreAddUser( const CSteamID &steamIDUser )
{
}


void CDOTAGSSession::PreRemoveUser( const CSteamID &steamIDUser )
{
	
}


void CDOTAGSSession::PreRemoveAllUsers()
{

}


void CDOTAGSSession::PostRemoveAllUsers()
{

}


//-----------------------------------------------------------------------------
void DateToMonthDayYear( uint32 unMatchDate, uint8 &unMonth, uint8 &unDay, uint16 &unYear )
{
	// 0 = January in code, so add 1 for readability
	unMonth = ( ( unMatchDate >> 8 ) & 0x000000ff ) + 1;		
	unDay = ( ( unMatchDate >> 16 ) & 0x000000ff );
	unYear = ( unMatchDate & 0x000000ff ) + 2000;
}

//-----------------------------------------------------------------------------
// Purpose: Sends user back the requested list of live games with sourceTV support
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobFindSourceTVGames : public CGCDOTAJob
{
public:
	CGCJobFindSourceTVGames( CGCDOTA *pGC ) : CGCDOTAJob( pGC ) { }

	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgFindSourceTVGames> msg( pNetPacket );
	
		CSteamID steamID( msg.Hdr().client_steam_id() );	
		if ( !steamID.BIndividualAccount() )
			return false;
	
		// find GS sessions with users and sourceTV
		CUtlVector<CSteamID> vecServerIDs;
		for( CGCGSSession **ppSession = m_pGCDOTA->GetFirstGSSession(); ppSession != NULL && vecServerIDs.Count() < 5; ppSession = m_pGCDOTA->GetNextGSSession( ppSession ) )
		{
			CDOTAGSSession *pSession = static_cast<CDOTAGSSession*>( *ppSession );
			if ( pSession->GetUserCount() > 0 && pSession->m_unServerTVPort != 0 )
			{
				vecServerIDs.AddToTail( pSession->GetSteamID() );
			}		
		}
	
		CProtoBufMsg<CMsgSourceTVGamesResponse> msgResponse( k_EMsgGCSourceTVGamesResponse );
	
		for ( int i = 0; i < vecServerIDs.Count(); i++ )
		{
			CDOTAGSSession *pGSSession = m_pGCDOTA->FindDOTAGSSession( vecServerIDs[i] );
			if ( !pGSSession )
				continue;

			CSourceTVGame *pGame = msgResponse.Body().add_games();
			pGame->set_source_tv_public_addr( pGSSession->m_unServerPublicIPAddr );
			pGame->set_source_tv_private_addr( pGSSession->m_unServerPrivateIPAddr );
			pGame->set_source_tv_port( pGSSession->m_unServerTVPort );
	
			CUtlVector<uint64> vecPlayers[DOTA_GC_TEAMS];
			CUtlString sPlayers[DOTA_GC_TEAMS];
	
			// TODO: Query the server's lobby object to find out which players are on which team.  If server doesn't have a lobby object, don't show it.
	
		
			// For now, the team lists will be empty, so grab the whole connected user list instead
			CUtlVector<CSteamID> vecOtherPlayers;
			CUtlString sOtherPlayers;
			if ( vecPlayers[DOTA_GC_TEAM_GOOD_GUYS].Count() <= 0 && vecPlayers[DOTA_GC_TEAM_BAD_GUYS].Count() <= 0 )
			{
				int nNumUsers = pGSSession->GetUserCount();
				for ( int u = 0; u < nNumUsers; u++ )
				{
					vecOtherPlayers.AddToTail( pGSSession->GetUserID( u ) );
				}
	
				for ( int u = 0; u < vecOtherPlayers.Count(); u++ )
				{
					CAccountDetails *pDetails = GGCDOTA()->YieldingGetAccountDetails( vecOtherPlayers[u] );
					if ( pDetails )
					{
						if ( u > 0 )
						{
							sOtherPlayers += ", ";
						}
						sOtherPlayers += pDetails->GetPersonaName();
					}
				}
			}
			else
			{
				for ( int t = 0; t < DOTA_GC_TEAMS; t++ )
				{
					for ( int u = 0; u < vecPlayers[t].Count(); u++ )
					{
						CSteamID steamIDForPlayer( vecPlayers[t][u] );
						CAccountDetails *pDetails = GGCDOTA()->YieldingGetAccountDetails( steamIDForPlayer );
						if ( pDetails )
						{
							if ( u > 0 )
							{
								sPlayers[t] += ", ";
							}
							sPlayers[t] += pDetails->GetPersonaName();
						}
					}
				}
			}

			pGame->set_good_players( sPlayers[DOTA_GC_TEAM_GOOD_GUYS].String() );
			pGame->set_bad_players( sPlayers[DOTA_GC_TEAM_BAD_GUYS].String() );
			pGame->set_other_players( sOtherPlayers.String() );
		}
	
		m_pGCDOTA->BReplyToMessage( msgResponse, msg );
		return true;
	}
};

GC_REG_JOB( CGCDOTA, CGCJobFindSourceTVGames, "CGCJobFindSourceTVGames", k_EMsgGCFindSourceTVGames, k_EServerTypeGC );

GC_CON_COMMAND( dump_dota_gs, "Dumps information about all active GS sessions" )
{
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, ">>>Start GS sessions\n" );

	for( CGCGSSession **ppSession = GGCDOTA()->GetFirstGSSession(); ppSession != NULL; ppSession = GGCDOTA()->GetNextGSSession( ppSession ) )
	{

		CDOTAGSSession *pSession = static_cast<CDOTAGSSession*>( *ppSession );

		netadr_t publicAdr( pSession->m_unServerPublicIPAddr, pSession->m_unServerPort );
		netadr_t privateAdr( pSession->m_unServerPrivateIPAddr, pSession->m_unServerPort );

		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "  GS:%s Users:%d ip:%s/%s port:%d tvport:%d\n",
				  pSession->GetSteamID().Render(),
				  pSession->GetUserCount(),
				  publicAdr.ToString(true),
				  privateAdr.ToString(true),
				  pSession->m_unServerPort,
				  pSession->m_unServerTVPort );
	}

	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "<<<End GS Sessions\n" );
}