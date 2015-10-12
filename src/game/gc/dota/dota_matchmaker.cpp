//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================


#include "cbase.h"
#include "gcsdk/accountdetails.h"
#include "dota_matchmaker.h"
#include "dota_partymanager.h"
#include "dota_lobbymanager.h"
#include "dota_party.h"
#include "dota_lobby.h"
#include "dota_game_herodata.h"
#include <algorithm>

using namespace GCSDK;

CDOTAMatchmaker::CDOTAMatchmaker()
{
	m_bLowHigh = false;
}

CDOTAMatchmaker::~CDOTAMatchmaker()
{

}

GCConVar dota_lobby_target_team_size( "dota_lobby_target_team_size", "5", 0, "How many players to target per team for a lobby" );
GCConVar dota_mm_debug( "dota_mm_debug", "0", 0, "Spew matchmaking debug output" );
GCConVar dota_mm_min_wait_time( "dota_mm_min_wait_time", "60", 0, "How many seconds you must wait before you get put into a lobby (to allow maximum amount of people)" );
GCConVar dota_mm_server_assignment_timeout( "dota_mm_server_assignment_timeout", "5", 0, "Seconds to wait for a server to acknowedge receipt of lobby" );

//-----------------------------------------------------------------------------
class CGCJobGenerateMatchmakingReport : public CGCJob
{
public:
	CGCJobGenerateMatchmakingReport( CGCBase *pGC, CUtlVector<PlayerGroupID_t> &choosenParties, CUtlVector<PlayerGroupID_t> Teams[DOTA_GC_TEAMS] ) 
	: CGCJob( pGC )
	{
		m_chosen = choosenParties;
		for ( int i = 0; i < DOTA_GC_TEAMS; ++i )
		{
			m_teams[i] = Teams[i];
		}
	}

	void YieldingReportPlayer( CUtlVector<CUtlString> &reportText, int m, const CSteamID &steamID, uint32 rank )
	{
		CAccountDetails *playerDetails = GGCBase()->YieldingGetAccountDetails( steamID );
		if ( playerDetails )
		{
			reportText.AddToTail( CUtlString( CFmtStr( "%s%s[%s:%s](%d)", m ? " " : "", 
													   steamID.Render(), 
													   playerDetails->GetAccountName(),
													   playerDetails->GetPersonaName(),
													   rank ) ) );
		}
		else
		{
			reportText.AddToTail( CUtlString( CFmtStr( "%s%s(%d)", m ? " " : "", steamID.Render(), rank ) ) );
		}
	}

	virtual bool BYieldingRunGCJob()
	{
		CUtlVector<CUtlString> reportText;

		reportText.AddToTail( CUtlString("Matchmaking Report\n\n") );
		reportText.AddToTail( CUtlString("Chosen Party List:\n") );

		FOR_EACH_VEC( m_chosen, i )
		{
			CDOTAParty *pParty = static_cast<CDOTAParty*>( PartyManager()->FindParty( m_chosen[i] ) );
			if ( !pParty )
			{
				continue;
			}

			reportText.AddToTail( CUtlString( CFmtStr( "\tParty %u %d players (", pParty->GetGroupID(), pParty->GetNumMembers() ) ) );
			for ( int m = 0; m < pParty->GetNumMembers(); m++ )
			{
				YieldingReportPlayer( reportText, m, pParty->GetMember( m ), pParty->Obj().member_ranks(m) );
			}
			reportText.AddToTail( CUtlString( ")\n" ) );
		}

		reportText.AddToTail( CUtlString("\nLobby List:\n") );
		reportText.AddToTail( CUtlString("\tGood Guys:\n") );
		FOR_EACH_VEC( m_teams[0], i )
		{
			CDOTAParty *pParty = static_cast<CDOTAParty*>( PartyManager()->FindParty( m_teams[0][i] ) );
			if ( !pParty )
			{
				continue;
			}
			reportText.AddToTail( CUtlString( CFmtStr( "\t\tParty %u %d players (", pParty->GetGroupID(), pParty->GetNumMembers() ) ) );
			for ( int m = 0; m < pParty->GetNumMembers(); m++ )
			{
				YieldingReportPlayer( reportText, m, pParty->GetMember( m ), pParty->Obj().member_ranks(m) );
			}
			reportText.AddToTail( CUtlString( ")\n" ) );
		}

		reportText.AddToTail( CUtlString("\tBad Guys:\n") );
		FOR_EACH_VEC( m_teams[1], i )
		{
			CDOTAParty *pParty = static_cast<CDOTAParty*>( PartyManager()->FindParty( m_teams[1][i] ) );
			if ( !pParty )
			{
				continue;
			}
			reportText.AddToTail( CUtlString( CFmtStr( "\t\tParty %u %d players (", pParty->GetGroupID(), pParty->GetNumMembers() ) ) );
			for ( int m = 0; m < pParty->GetNumMembers(); m++ )
			{
				YieldingReportPlayer( reportText, m, pParty->GetMember( m ), pParty->Obj().member_ranks(m) );
			}
			reportText.AddToTail( CUtlString( ")\n" ) );
		}

		GGCDOTA()->PostAlert( k_EAlertTypeReport, false, "Matchmaking Sweep", &reportText );

		return true;
	}

private:
	CUtlVector<PlayerGroupID_t> m_chosen;
	CUtlVector<PlayerGroupID_t> m_teams[DOTA_GC_TEAMS];
};


//-----------------------------------------------------------------------------
static int LowerSortCachedParty( CDOTACachedParty *const *pLHS, CDOTACachedParty *const *pRHS )
{
	return (*pLHS)->m_nAverageRank - (*pRHS)->m_nAverageRank;
}

static int HigherSortCachedParty( CDOTACachedParty *const *pLHS, CDOTACachedParty *const *pRHS )
{
	return (*pRHS)->m_nAverageRank - (*pLHS)->m_nAverageRank;
}

void CDOTAMatchmaker::YldDoMatchmakingSweep()
{
	// See if we have at least enough mimimum before we start
	const int nGoalPeople = dota_lobby_target_team_size.GetInt() * 2;

	int numAvailablePeople = 0;
	for ( int i = 0; i < SearchingParties().Count(); i++ )
	{
		CDOTAParty *pParty = static_cast<CDOTAParty*>( PartyManager()->FindParty( SearchingParties()[i] ) );
		if ( !pParty )
			continue;

		RTime32 nTimeWaited = CRTime::RTime32TimeCur() - pParty->GetStartedMatchmakingTime();
		if ( nTimeWaited >= (RTime32)dota_mm_min_wait_time.GetInt() )
		{
			numAvailablePeople += pParty->GetNumMembers();
		}
	}

	if ( numAvailablePeople < nGoalPeople )
	{
		return; // Still not enough people yet
	}

	CUtlVector<CDOTACachedParty*> ChosenParties;
	for ( int i = 0; i < SearchingParties().Count(); i++ )
	{
		CDOTAParty *pParty = static_cast<CDOTAParty*>( PartyManager()->FindParty( SearchingParties()[i] ) );
		if ( !pParty )
			continue;

		CDOTACachedParty *pCachedParty = new CDOTACachedParty();
		pCachedParty->m_nPartyID = SearchingParties()[i];
		uint32 rankTotal = 0;
		for ( int m = 0; m < pParty->GetNumMembers(); m++ )
		{
			pCachedParty->m_members.AddToTail( pParty->GetMember( m ) );
			pCachedParty->m_ranks.AddToTail( pParty->Obj().member_ranks(m) );
			rankTotal += pParty->Obj().member_ranks(m);
		}

		// Average for now, a ranked set based on std dev is probably a better choice in the future
		pCachedParty->m_nAverageRank = rankTotal / pParty->GetNumMembers();

		ChosenParties.AddToTail( pCachedParty );
	}

	// Sort
	ChosenParties.Sort( m_bLowHigh ? LowerSortCachedParty : HigherSortCachedParty );

	CUtlVector<PlayerGroupID_t> chosenPartyIDs;
	chosenPartyIDs.EnsureCapacity( ChosenParties.Count() );
	FOR_EACH_VEC( ChosenParties, i )
	{
		chosenPartyIDs.AddToTail( ChosenParties[i]->m_nPartyID );
	}

	// Now attempt to build a lobby
	CUtlVector<CDOTACachedParty*> LobbyParties;
	int nPeople = 0;
	int chosenIndex = 0;
	while ( chosenIndex < ChosenParties.Count() && nPeople < nGoalPeople )
	{
		CDOTAParty *pParty = static_cast<CDOTAParty*>( PartyManager()->FindParty( ChosenParties[chosenIndex]->m_nPartyID ) );
		if ( !pParty )
		{
			++chosenIndex;
			continue;
		}

		// party would take us over the goal?
		if ( nPeople + pParty->GetNumMembers() > nGoalPeople )
		{
			++chosenIndex;
			continue;
		}

		LobbyParties.AddToTail( ChosenParties[chosenIndex] );
		ChosenParties.Remove( chosenIndex );
		nPeople += pParty->GetNumMembers();
	}

	if ( nPeople >= nGoalPeople )
	{
		CUtlVector<PlayerGroupID_t> Teams[DOTA_GC_TEAMS];
		if ( FindBalancedTeams( dota_lobby_target_team_size.GetInt(), &LobbyParties, &Teams[0] ) )
		{
			// we have enough people to start a lobby!
			// with those 10 people, find the most balanced teams
			DOTALobbyManager()->YldCreateLobbyFromParties( &Teams[0] );

			// Post a report
			CGCJobGenerateMatchmakingReport *pJob = new CGCJobGenerateMatchmakingReport( GGCBase(), chosenPartyIDs, Teams );
			pJob->StartJob( NULL );
		}

		m_bLowHigh = !m_bLowHigh;
	}

	ChosenParties.PurgeAndDeleteElements();
	LobbyParties.PurgeAndDeleteElements();
}

// brute force test all party combinations to find the most balanced
bool CDOTAMatchmaker::FindBalancedTeams( int nDesiredTeamSize, CUtlVector<CDOTACachedParty*> *pChosenParties, CUtlVector<PlayerGroupID_t> *pTeams )
{
	const uint32 INVALID_ORDER = 99999;
	std::vector<int> order( pChosenParties->Count() );
	std::vector<int> best_order( pChosenParties->Count() );
	uint32 nBestOrderRankDifference = INVALID_ORDER;
	int nTotalPlayers = 0;
	for ( int p = 0; p < pChosenParties->Count(); p++ )			
	{
		order[p] = p;		// start with 0->n order
		nTotalPlayers += pChosenParties->Element( p )->m_members.Count();
	}

	// can't balance if teams don't have an equal number of players
	if ( nTotalPlayers != nDesiredTeamSize * 2 )
		return false;

	// test each permutation
	do 
	{
		// evaluate elo balance for this order

		// stack up people on the good team until it's full, then switch to the bad team
		int nTeam = DOTA_GC_TEAM_GOOD_GUYS;
		uint32 nTotalRank[DOTA_GC_TEAMS] = { 0, 0 };
		int nTeamSize[DOTA_GC_TEAMS] = { 0, 0 };
		bool bOverflow = false;
		for ( unsigned int p = 0; p < order.size(); p++ )
		{
			CDOTACachedParty *pCachedParty = pChosenParties->Element( order[p] );
			// will this party fit on the current team?
			if ( nTeamSize[nTeam] + pCachedParty->m_members.Count() > nDesiredTeamSize )
			{
				// We've overflowed a team.  This party ordering is bad, so abort.
				bOverflow = true;
				break;
			}
			nTeamSize[nTeam] += pCachedParty->m_members.Count();
			nTotalRank[nTeam] += pCachedParty->m_nAverageRank * pCachedParty->m_members.Count();

			// good team full?
			if ( nTeamSize[nTeam] >= nDesiredTeamSize && ( nTeam == DOTA_GC_TEAM_GOOD_GUYS ) )
			{
				nTeam = DOTA_GC_TEAM_BAD_GUYS;
			}
		}
		if ( !bOverflow )
		{
			// measure rank difference and save order if it's the best so far
			uint32 nRankDifference = ( nTotalRank[DOTA_GC_TEAM_GOOD_GUYS] < nTotalRank[DOTA_GC_TEAM_BAD_GUYS] ) ? nTotalRank[DOTA_GC_TEAM_BAD_GUYS] - nTotalRank[DOTA_GC_TEAM_GOOD_GUYS] : nTotalRank[DOTA_GC_TEAM_GOOD_GUYS] - nTotalRank[DOTA_GC_TEAM_BAD_GUYS];
			if ( nRankDifference < nBestOrderRankDifference )
			{
				nBestOrderRankDifference = nRankDifference;
				best_order = order;
			}
		}
	} while ( next_permutation( order.begin(), order.end() ) );

	// if we didn't find any valid order, abort
	if ( nBestOrderRankDifference == INVALID_ORDER )
		return false;

	// assemble teamIDs for the best order
	pTeams[DOTA_GC_TEAM_GOOD_GUYS].RemoveAll();
	pTeams[DOTA_GC_TEAM_BAD_GUYS].RemoveAll();

	int nTeam = DOTA_GC_TEAM_GOOD_GUYS;
	int nTeamSize[DOTA_GC_TEAMS] = { 0, 0 };
	for ( unsigned int p = 0; p < best_order.size(); p++ )
	{
		CDOTACachedParty *pCachedParty = pChosenParties->Element( best_order[p] );
		pTeams[nTeam].AddToTail( pCachedParty->m_nPartyID );
		nTeamSize[nTeam] += pCachedParty->m_members.Count();

		// good team full?
		if ( nTeamSize[nTeam] >= nDesiredTeamSize && ( nTeam == DOTA_GC_TEAM_GOOD_GUYS ) )
		{
			nTeam = DOTA_GC_TEAM_BAD_GUYS;
		}
	}

	return true;
}

void CDOTAMatchmaker::YldDoServerSweep()
{
	int i = 0;
	while ( i < PendingServerLobbies().Count() )
	{
		CDOTALobbyManager::PendingServerLobbyEntry_t &entry = PendingServerLobbies()[i];
		CDOTALobby *pLobby = static_cast<CDOTALobby*>( LobbyManager()->FindGroup( entry.m_LobbyID ) );
		if ( !pLobby || pLobby->GetState() != CSODOTALobby_State_SERVERSETUP )
		{
			PendingServerLobbies().FastRemove(i);
			continue;
		}

		++i;

		// If there is already a server assigned, we're waiting to timeout
		if ( pLobby->GetServerID() != k_steamIDNil )
		{
			if ( entry.m_time.CServerMicroSecsPassed() > dota_mm_server_assignment_timeout.GetInt() * k_nMillion )
			{
				// This server never responded, clear it and pick another
				CDOTAGSSession *pGSSession = GGCDOTA()->YieldingGetLockedDOTAGSSession( pLobby->GetServerID() );
				if ( pGSSession )
				{
					pGSSession->GetSOCache()->RemoveObject( *pLobby );
					GGCDOTA()->UnlockSteamID( pLobby->GetServerID() );
				}
				DOTALobbyManager()->m_mapGameServersToLobbies.Remove( pLobby->GetServerID() );
				pLobby->SetServerId( k_steamIDNil );
				DOTALobbyManager()->SendGroupStorageAndNetworkUpdate( pLobby );
			}
			continue; // We're waiting for the assigned server to respond
		}

		CDOTAGSSession *pGSSession = GGCDOTA()->FindFreeGSSessionForLobby( pLobby, pLobby->Obj().gc_private().has_search_key() ? pLobby->Obj().gc_private().search_key().c_str() : NULL );
		if ( pGSSession )
		{
			entry.m_time.SetToJobTime();
			pLobby->SetServerId( pGSSession->GetSteamID() );
			DOTALobbyManager()->m_mapGameServersToLobbies.InsertOrReplace( pGSSession->GetSteamID(), pLobby->GetGroupID() );
			pGSSession->GetSOCache()->AddObject( pLobby );
			DOTALobbyManager()->SendGroupStorageAndNetworkUpdate( pLobby );
		}
	}
}

