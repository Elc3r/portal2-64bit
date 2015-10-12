//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#include "cbase.h"
#include "matchmaker.h"
#include "tier1/utlrbtree.h"

#define RANK_RANGE_INTERNAL 2000

//#define UNIT_TEST

bool MatchPartiesLessFunc( const CMatchParty *a, const CMatchParty *b )
{
	if ( a->average_rank() < b->average_rank() )
	{
		return true;
	}
	
	if ( a->average_rank() > b->average_rank() )
	{
		return false;
	}

	return a->party_id() < b->party_id();
}

CMatchmaker::CMatchmaker()
	: m_indexCurrent( MatchPartiesMap_t::InvalidIndex() )
	, m_mapPartyIDs( DefLessFunc( uint64 ) )
	, m_pnQuantileRankLowList( NULL ), m_pnQuantileRankHighList( NULL ), m_nQuantiles( 0 )
{
	m_mapMatchParties.SetLessFunc( MatchPartiesLessFunc );
}

CMatchmaker::~CMatchmaker()
{
	MatchPartiesMap_t::IndexType_t index = m_mapMatchParties.FirstInorder();
	for ( ; index != m_mapMatchParties.InvalidIndex(); index = m_mapMatchParties.NextInorder( index ) )
	{
		delete m_mapMatchParties.Element( index );
	}
}

void CMatchmaker::SetMatchmakerInit( const CMatchmakerInit &init )
{
	m_init = init;
	m_pnQuantileRankLowList = m_init.quantiles().data();
	m_pnQuantileRankHighList = m_init.quantiles().data() + 1;
	m_nQuantiles = m_init.quantiles_size() - 1;
}

bool CMatchmaker::AdvanceIndex( bool bForward, bool bReset )
{
	// Reset if asked
	if ( bReset )
	{
		m_indexCurrent = m_mapMatchParties.InvalidIndex();
	}

	// Round robin for now. Perhaps special attention at the ends in the future
	if ( bForward )
	{
		if ( m_indexCurrent == m_mapMatchParties.InvalidIndex() )
		{
			m_indexCurrent = m_mapMatchParties.FirstInorder();
			return true;
		}

		m_indexCurrent = m_mapMatchParties.NextInorder( m_indexCurrent );
	}
	else
	{
		if ( m_indexCurrent == m_mapMatchParties.InvalidIndex() )
		{
			m_indexCurrent = m_mapMatchParties.LastInorder();
			return true;
		}

		m_indexCurrent = m_mapMatchParties.PrevInorder( m_indexCurrent );
	}
	return false;
}

bool CMatchmaker::IsMatch( int matchGroup, uint32 rtimeCurrent, const CMatchParty *pMatchPartyMatch, const CUtlVectorFixed< const CMatchParty *, MATCH_SIZE_MAX > &candidates )
{
	// Do a symmetric range check against all existing candidates
	for ( int i = 0; i < candidates.Count(); i++ )
	{
		// Can't match with itself
		const CMatchParty *pMatchParty = candidates[ i ];
		if ( pMatchParty->party_id() == pMatchPartyMatch->party_id() )
		{
			// Shouldn't happen
			Log( "Trying to match with the same party id.\n" );
			return false;
		}

		// Check search key
		if ( pMatchParty->search_key() != pMatchPartyMatch->search_key() )
		{
			return false;
		}

		if ( pMatchParty->low_priority() != pMatchPartyMatch->low_priority() )
		{
			return false;
		}

		// Calc min waited
		uint32 nSecondsWaited = rtimeCurrent - pMatchParty->time_started();
		uint32 nSecondsWaitedMatch = rtimeCurrent - pMatchPartyMatch->time_started();
		int nSecondsWaitedMin = ( nSecondsWaited < nSecondsWaitedMatch ) ? nSecondsWaited : nSecondsWaitedMatch;
		int nSecondsWaitedMax = ( nSecondsWaited > nSecondsWaitedMatch ) ? nSecondsWaited : nSecondsWaitedMatch;
		
		// players that have waited a long time can override the wait time of who they are matching to.
		int nLongWaitHelperTime = nSecondsWaitedMax * m_init.wait_time_match_bonus();
		if ( nLongWaitHelperTime > nSecondsWaitedMin )
		{
			nSecondsWaitedMin = nLongWaitHelperTime;
		}

		// Check to see if we are an optimal match
		if ( m_init.universe_public() && nSecondsWaitedMin < (int) m_init.optimal_match_time() )
		{
			float flSearchFraction = nSecondsWaitedMin / ( (float) m_init.optimal_match_time() );
			if ( !IsOptimalMatch( pMatchParty, pMatchPartyMatch, flSearchFraction ) )
				return false;
		}

		// Calc max member count (narrows the search range for larger parties)
		int nMemberCountMax;
		if ( pMatchParty->members_size() > pMatchPartyMatch->members_size() )
		{
			nMemberCountMax = pMatchParty->members_size();
		}
		else
		{
			nMemberCountMax = pMatchPartyMatch->members_size();
		}

		// Determine if this is a low priority match. We want to narrow the valid range for matching in this case.
		bool bHasLowPriority = ( pMatchParty->low_priority() || pMatchPartyMatch->low_priority() );

		// Calc rank ranges with these new metrics
		uint32 nRankLow, nRankHigh;
		CalcRankRange( matchGroup, rtimeCurrent, pMatchParty, &nRankLow, &nRankHigh, nSecondsWaitedMin, nMemberCountMax, bHasLowPriority );
		uint32 nRankLowMatch, nRankHighMatch;
		CalcRankRange( matchGroup, rtimeCurrent, pMatchPartyMatch, &nRankLowMatch, &nRankHighMatch, nSecondsWaitedMin, nMemberCountMax, bHasLowPriority );

		// If their edges don't overlap, no match
		if ( pMatchParty->average_rank() < pMatchPartyMatch->average_rank() )
		{
			if ( nRankHigh < nRankLowMatch )
			{
				return false;
			}
		}
		else
		{
			if ( nRankHighMatch < nRankLow )
			{
				return false;
			}	
		}
	}

	// TODO: Add other checks here.
	return true;
}

// We want to split new players and existing players so they will play with people well suited to them.
bool CMatchmaker::IsOptimalMatch( const CMatchParty *pMatchParty1, const CMatchParty *pMatchParty2, float flSearchFraction )
{
	if ( GetRelativeDifference( pMatchParty1->average_games_won(), pMatchParty2->average_games_won(), m_init.optimal_match_experience_scale() ) > flSearchFraction )
		return false;

	// Add in some kind of Karma based match

	return true;
}

// If the numbers are the same return 0, if they are completely different return 1.0
// The base scale will make low values closer to match with higher nearby values. A value of 10 will allow a value of 0 to match a 10 at a fraction of 0.5
float CMatchmaker::GetRelativeDifference( int nVal1, int nVal2, int nBaseScale )
{
	float flDivisor = nVal1 + nVal2 + nBaseScale;
	if ( flDivisor == 0.0f )
		return 0.0f;

	return abs( nVal1 - nVal2 ) / flDivisor;
}

bool CMatchmaker::CanMatch( int matchGroup, const CMatchParty *pMatchParty )
{
	// Check if this party is allowed to match.
	// Check to see if this party is in the match group.
	uint matchMask = 1 << matchGroup;
	if ( ( pMatchParty->match_group_mask() & matchMask ) == 0 )
	{
		return false;
	}

	// TODO: Add other checks here.
	return true;
}

bool CMatchmaker::InitMatchDescription( int matchGroup, const CUtlVectorFixed< const CMatchParty *, MATCH_SIZE_MAX > &candidates, uint64 nPartyID, CMatchDescription *pMatchDescription )
{
	pMatchDescription->Clear();
	pMatchDescription->set_match_group( matchGroup );
	pMatchDescription->set_party_id_matcher( nPartyID );
	int nMemberCount = 0;
	for ( int i = 0; i < candidates.Count(); i++ )
	{
		const CMatchParty *pMatchParty = candidates[ i ] ;
		*pMatchDescription->add_parties() = *pMatchParty;
		nMemberCount += pMatchParty->members_size();
	}
	pMatchDescription->set_member_count( nMemberCount );
	return CalcBalancedTeams( pMatchDescription );
}

bool CMatchmaker::CalcBalancedTeams( CMatchDescription *pMatchDescription )
{
	// Statically calculate possible match permutations.
	// For a 10 player match, this will result in 252 valid 5 on 5 permutations.
	static CUtlVector< uint32 > s_vecMatchMasks;
	static uint32 s_nDesiredMatchSize;
	if ( s_nDesiredMatchSize != pMatchDescription->member_count() )
	{
		// New match size
		s_nDesiredMatchSize = pMatchDescription->member_count();
		s_vecMatchMasks.Purge();

		// Each player is on one side or the other. Keep the high bit
		// 0 so it is always on the '0' team. This halves the permutations checked.
		uint32 nPermutations = ( 1 << ( s_nDesiredMatchSize - 1) );
		for ( uint32 i = 0; i < nPermutations; i++ )
		{
			// Needs an equal balance of members on each side.
			// Party membership filtering will be done on the fly.
			// Count the number of 1 bits.
			uint32 nCount = 0;
			for ( int n = i; n != 0; n &= ( n - 1 ) )
			{
				nCount++;
			}

			// If not equal to the team size, this is an invalid permutation
			if ( nCount != pMatchDescription->member_count() / 2 )
			{
				continue;
			}

			// Remember this permutation for later. The 1's represent one team,
			// the 0's the other team. The bit positions represent players from
			// the parties linearly layed out.
			s_vecMatchMasks.AddToTail( i );
		}
	}

	// Calculate matching masks for each party. These will be used to determine
	// if a given match permutation results in a split party.
	CUtlVectorFixed< uint32, MATCH_SIZE_MAX > vecPartyMasks;
	int nBitIndexCurrent = 0;
	for ( int j = 0; j < pMatchDescription->parties_size(); j++ )
	{
		const CMatchParty *pMatchParty = &pMatchDescription->parties( j );
		uint32 nMask = 0;
		for ( int k = 0; k < pMatchParty->members_size(); k++ )
		{
			nMask |= ( 1 << nBitIndexCurrent );
			nBitIndexCurrent++;
		}
		vecPartyMasks.AddToTail( nMask );
	}

	// Try each match permutation, and find the one that results in the best balanced teams.
	// Filter out any permutations that results in players of a single party being on
	// different teams.
	int nBestPermutation = -1;
	uint32 nBestRankDifference = UINT_MAX;
	for ( int i = 0; i < s_vecMatchMasks.Count(); i++ )
	{
		// See if this permutation splits a party between teams.
		// A party has to be all on one team, or this permutation is invalid.
		bool bInvalid = false;
		for ( int j = 0; j < vecPartyMasks.Count(); j++ )
		{
			uint32 nResult = vecPartyMasks[ j ] & s_vecMatchMasks[ i ];
			if ( nResult != 0 && nResult != vecPartyMasks[ j ] )
			{
				bInvalid = true;
				break;
			}
		}
		if ( bInvalid )
		{
			continue;
		}

		// At this point, we know the team counts are balanced, and that
		// no party is split between teams. Add up rank for each team.
		uint32 nTotalRank[ 2 ] = { 0, 0 };
		for ( int j = 0; j < pMatchDescription->parties_size(); j++ )
		{
			const CMatchParty *pMatchParty = &pMatchDescription->parties( j );
			int nTeam = ( vecPartyMasks[ j ] & s_vecMatchMasks[ i ] ) != 0;
			nTotalRank[ nTeam ] += pMatchParty->average_rank() * pMatchParty->members_size();
		}

		// Remember the permutation with the smallest rank difference.
		uint32 nRankDifference = ( nTotalRank[ 0 ] < nTotalRank[ 1 ] ) ? nTotalRank[ 1 ] - nTotalRank[ 0 ] : nTotalRank[ 0 ] - nTotalRank[ 1 ];
		if ( nRankDifference < nBestRankDifference )
		{
			nBestPermutation = i;
			nBestRankDifference = nRankDifference;
			if ( nBestRankDifference == 0 )
			{
				break;
			}
		}
	}

	// If we didn't find any valid order, abort
	if ( nBestPermutation < 0 )
	{
		return false;
	}

	// Return the teams from the best permutation
	pMatchDescription->clear_teams();
	pMatchDescription->add_teams();
	pMatchDescription->add_teams();
	pMatchDescription->set_rank_difference( nBestRankDifference );
	for ( int i = 0; i < pMatchDescription->parties_size(); i++ )
	{
		const CMatchParty *pMatchParty = &pMatchDescription->parties( i );
		int nTeam = ( vecPartyMasks[ i ] & s_vecMatchMasks[ nBestPermutation ] ) != 0;
		pMatchDescription->mutable_teams( nTeam )->add_party_ids( pMatchParty->party_id() );
	}

	return true;
}

bool CMatchmaker::FindMatch( int matchGroup, uint32 rtimeCurrent, int nMatchSize, int *pnPlayerCount, CMatchDescription *pMatchDescription )
{
	// The number of matching players FindMatch finds.
	*pnPlayerCount = 0;

	// If no current index, no match
	if ( m_indexCurrent == m_mapMatchParties.InvalidIndex() )
	{
		return false;
	}
	Assert( m_mapMatchParties.IsValidIndex( m_indexCurrent ) );

	// Make sure this party is allowed to match now. Assert against rank assumptions.
	CMatchParty *pMatchParty = m_mapMatchParties.Element( m_indexCurrent );
	Assert( pMatchParty->average_rank() >= RANK_MIN && pMatchParty->average_rank() <= RANK_MAX );

	// If the match is not qualified to match, return.
	if ( !CanMatch( matchGroup, pMatchParty ) )
	{
		return false;
	}

	// Current index is part of the candidate match
	Assert( nMatchSize <= MATCH_SIZE_MAX );
	CUtlVectorFixed< const CMatchParty *, MATCH_SIZE_MAX > candidates;
	candidates.AddToTail( pMatchParty );
	*pnPlayerCount = pMatchParty->members_size();

	// Set up searching index above and below this index
	MatchPartiesMap_t::IndexType_t indexLower = m_mapMatchParties.PrevInorder( m_indexCurrent );
	MatchPartiesMap_t::IndexType_t indexHigher = m_mapMatchParties.NextInorder( m_indexCurrent );

	// Find matches within range, searching by rank above and below
	uint32 nRankLowMin, nRankHighMax;
	CalcRankRange( matchGroup, rtimeCurrent, pMatchParty, &nRankLowMin, &nRankHighMax );
	while ( true )
	{
		MatchPartiesMap_t::IndexType_t indexNext;
		if ( indexLower == m_mapMatchParties.InvalidIndex() )
		{
			if ( indexHigher == m_mapMatchParties.InvalidIndex() )
			{
				break;
			}

			indexNext = indexHigher;
			indexHigher = m_mapMatchParties.NextInorder( indexHigher );
		}
		else
		{
			if ( indexHigher == m_mapMatchParties.InvalidIndex() )
			{
				indexNext = indexLower;
				indexLower = m_mapMatchParties.PrevInorder( indexLower );
			}
			else
			{
				int nDeltaRankLower = pMatchParty->average_rank() - m_mapMatchParties[ indexLower ]->average_rank();
				int nDeltaRankHigher = m_mapMatchParties[ indexHigher ]->average_rank() - pMatchParty->average_rank();
				if ( nDeltaRankLower <= nDeltaRankHigher )
				{
					indexNext = indexLower;
					indexLower = m_mapMatchParties.PrevInorder( indexLower );
				}
				else
				{
					indexNext = indexHigher;
					indexHigher = m_mapMatchParties.NextInorder( indexHigher );
				}
			}
		}

		// Is this party outside of the rank range? Shut off that direction and try again.
		const CMatchParty *pMatchPartyNext = m_mapMatchParties.Element( indexNext );
		if ( pMatchPartyNext->average_rank() < nRankLowMin )
		{
			indexLower = m_mapMatchParties.InvalidIndex();
			continue;
		}
		if ( pMatchPartyNext->average_rank() > nRankHighMax )
		{
			indexHigher = m_mapMatchParties.InvalidIndex();
			continue;
		}

		// Is this party a match?
		if ( pMatchPartyNext->members_size() + *pnPlayerCount <= nMatchSize )
		{
			if ( CanMatch( matchGroup, pMatchPartyNext ) && IsMatch( matchGroup, rtimeCurrent, pMatchPartyNext, candidates ) )
			{
				candidates.AddToTail( pMatchPartyNext );
				*pnPlayerCount += pMatchPartyNext->members_size();
				if ( *pnPlayerCount == nMatchSize )
				{
					return InitMatchDescription( matchGroup, candidates, pMatchParty->party_id(), pMatchDescription );
				}
			}
		}
	}

	return false;
}

CMatchParty *CMatchmaker::GetCurrentMatchParty()
{
	if ( m_mapMatchParties.IsValidIndex( m_indexCurrent ) )
	{
		return m_mapMatchParties.Element( m_indexCurrent );
	}
	return NULL;
}

const CMatchParty *CMatchmaker::GetMatchParty( uint64 nPartyID )
{
	PartyIDMap_t::IndexType_t indexPartyID = m_mapPartyIDs.Find( nPartyID );
	if ( indexPartyID == PartyIDMap_t::InvalidIndex() )
	{
		return NULL;
	}
	return m_mapMatchParties.Element( m_mapPartyIDs.Element( indexPartyID ) );
}

bool CMatchmaker::AddMatchParty( const CMatchParty *pMatchParty )
{
	// Already in searching parties?
	PartyIDMap_t::IndexType_t indexPartyID = m_mapPartyIDs.Find( pMatchParty->party_id() );
	if ( indexPartyID != PartyIDMap_t::InvalidIndex() )
	{
		Log( "Failed adding party %016llx to matchmaker. Party is already matchmaking.\n", pMatchParty->party_id() );
		return false;
	}

	// Insert. Two maps, because m_mapMatchParties is sorted by rank (and group id),
	// m_mapPartyIDs is a group id to m_mapMatchParties index map.
	CMatchParty *pMatchPartyNew = new CMatchParty;
	pMatchPartyNew->CopyFrom( *pMatchParty );
	MatchPartiesMap_t::IndexType_t indexParty = m_mapMatchParties.Insert( pMatchPartyNew );
	if ( indexParty == m_mapMatchParties.InvalidIndex() )
	{
		Log( "Failed adding party %016llx to matchmaker. Can't add to searching parties.\n", pMatchParty->party_id() );
		delete pMatchPartyNew;
		return false;
	}
	m_mapPartyIDs.Insert( pMatchParty->party_id(), indexParty );
	Log( "Successfully added party %016llx to matchmaker.\n", pMatchParty->party_id() );
	return true;
}

bool CMatchmaker::RemoveMatchParty( uint64 nPartyID )
{
	// Being tracked by matchmaker?
	PartyIDMap_t::IndexType_t indexPartyID = m_mapPartyIDs.Find( nPartyID );
	if ( indexPartyID == PartyIDMap_t::InvalidIndex() )
	{
		Log( "Failed removing party %016llx from matchmaker. Not in PartyID map.\n", nPartyID );
		return false;
	}

	// Lookup the index
	MatchPartiesMap_t::IndexType_t indexParty = m_mapPartyIDs.Element( indexPartyID );
	if ( !m_mapMatchParties.IsValidIndex( indexParty ) )
	{
		// This shouldn't ever happen
		Log( "Failed removing party %016llx from matchmaker. Map index invalid.\n", nPartyID );
		m_mapPartyIDs.RemoveAt( indexPartyID );
		return false;
	}

	// Adjust the current index if it is pointing to this entry
	if ( indexParty == m_indexCurrent )
	{
		AdvanceIndex();
	}

	// Cleanup
	CMatchParty *pMatchParty = m_mapMatchParties.Element( indexParty );
	delete pMatchParty;
	m_mapPartyIDs.RemoveAt( indexPartyID );
	m_mapMatchParties.RemoveAt( indexParty );
	Log( "Successfully removed party %016llx from matchmaker.\n", nPartyID );
	return true;
}

int CMatchmaker::FindQuantileIndex( uint32 nRank, uint32 *pnQuantiles, uint32 nQuantiles )
{
	// Binary search to find a given rank's quantile index. Cap to either end.
	int *pnQuantileRankLowList = ( int * )pnQuantiles;
	int *pnQuantileRankHighList = ( int * )pnQuantiles + 1;
	int nBuckets = nQuantiles - 1;

	int nIndexLow = 0;
	int nIndexHigh = nBuckets - 1;
	int nRankFind = ( int )nRank;

	int nIndex = -1;
	while ( true )
	{
		int nIndexNew = ( nIndexLow + nIndexHigh ) / 2;
		if ( nIndex == nIndexNew )
		{
			return nIndex;
		}
		nIndex = nIndexNew;
		if ( nRankFind > pnQuantileRankHighList[ nIndex ] )
		{
			nIndexLow = nIndex + 1;
			if ( nIndexLow >= nBuckets )
			{
				nIndexLow = nBuckets - 1;
			}
		}
		else if ( nRankFind < pnQuantileRankLowList[ nIndex ] )
		{
			nIndexHigh = nIndex - 1;
			if ( nIndexHigh < 0 )
			{
				nIndexHigh = 0;
			}
		}
	}
}

void CMatchmaker::CalcRankRange( int matchGroup, uint32 rtimeCurrent, const CMatchParty *pMatchParty, uint32 *pnRankLow, uint32 *pnRankHigh, int nSecondsWaited, int nMemberCount, bool bHasLowPriority )
{
	// Special case for search keys. A party with a search key can only play
	// other parties with the same search key, so a wide search is needed.
	uint32 nRankLow, nRankHigh;
#ifndef UNIT_TEST
	if ( !pMatchParty->search_key().empty() )
	{
		nRankLow = pMatchParty->average_rank() - RANK_MAX;
		nRankHigh = pMatchParty->average_rank() + RANK_MAX;
	}
	else
#endif
	{
		// Calc waited minutes fraction of max range, capped at max
		if ( nSecondsWaited == -1 )
		{
			nSecondsWaited = rtimeCurrent - pMatchParty->time_started();
		}
		float flMinutesWaited = nSecondsWaited / 60.0f;
		if ( flMinutesWaited >= m_init.minute_range_max() )
		{
			flMinutesWaited = m_init.minute_range_max();
		}
		float flFraction = flMinutesWaited / m_init.minute_range_max();

#ifndef UNIT_TEST
		// Special handling for non-public or special match groups
		if ( ( m_init.max_range_group_mask() & ( 1 << matchGroup ) ) != 0 || m_init.max_range_only() )
		{
			nRankLow = pMatchParty->average_rank() - RANK_RANGE_INTERNAL;
			nRankHigh = pMatchParty->average_rank() + RANK_RANGE_INTERNAL;
		}
		else
#endif
		{
			// Figure out the quantile range, and cap at ends
			uint32 nQuantileRange = flFraction * m_init.quantile_range();
			uint32 nQuantileLow = 0;
			if ( pMatchParty->quantile_index() >= nQuantileRange )
			{
				nQuantileLow = pMatchParty->quantile_index() - nQuantileRange;
			}
		
			uint32 nQuantileHigh = pMatchParty->quantile_index() + nQuantileRange;
			if ( nQuantileHigh > m_nQuantiles - 1 )
			{
				nQuantileHigh = m_nQuantiles - 1;
			}

			// Get rank range, scaled by member count
			if ( nMemberCount <= 0 )
			{
				nMemberCount = pMatchParty->members_size();

				// Shouldn't happen, but if it does this will prevent divide by zero
				Assert( nMemberCount > 0 );
				if ( nMemberCount <= 0 )
				{
					nMemberCount = 1;
				}
			}

			float flMemberCountDivisor = 1 + ( nMemberCount - 1 ) * m_init.member_count_scale();
			float flLowPriorityDivisor = bHasLowPriority ? m_init.low_priority_divisor() : 1.0f;

			nRankLow = pMatchParty->average_rank() - ( pMatchParty->average_rank() - m_pnQuantileRankLowList[ nQuantileLow ] ) / ( flMemberCountDivisor * flLowPriorityDivisor );
			nRankHigh = pMatchParty->average_rank() + ( m_pnQuantileRankHighList[ nQuantileHigh ] - pMatchParty->average_rank() ) / ( flMemberCountDivisor * flLowPriorityDivisor );
		}
	}

	// Extend the range if this party isn't in it (could happen at the ends).
	if ( nRankLow > pMatchParty->average_rank() )
	{
		nRankLow = pMatchParty->average_rank();
	}
	if ( nRankHigh < pMatchParty->average_rank() )
	{
		nRankHigh = pMatchParty->average_rank();
	}

	// Clamp at RANK_MIN and RANK_MAX.
	if ( nRankLow < RANK_MIN )
	{
		nRankLow = RANK_MIN;
	}
	if ( nRankHigh > RANK_MAX )
	{
		nRankHigh = RANK_MAX;
	}

	Assert( nRankLow <= pMatchParty->average_rank() && nRankHigh >= pMatchParty->average_rank() );

	*pnRankLow = nRankLow;
	*pnRankHigh = nRankHigh;
}
