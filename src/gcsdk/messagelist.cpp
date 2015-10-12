//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Provides names for GC message types
//
//=============================================================================


#include "stdafx.h"



// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


namespace GCSDK
{

CMessageListRegistration::CMessageListRegistration( MsgInfo_t *pMsgInfo, int cMsgInfo, void *pExtra )
: m_pMsgInfo( pMsgInfo ),
	m_cMsgInfo( cMsgInfo )
{
	m_pNext = sm_pFirst;
	sm_pFirst = this;
}

CMessageListRegistration *CMessageListRegistration::sm_pFirst = NULL;

//-----------------------------------------------------------------------------
// Purpose: Returns the name of a message type
//-----------------------------------------------------------------------------
const char *PchMsgNameFromEMsg( MsgType_t eMsg )
{
	const char *pchMsgName = k_rgchUnknown;
	g_theMessageList.GetMessage( eMsg, &pchMsgName, MT_GC );
	return pchMsgName;
}


//-----------------------------------------------------------------------------

CMessageList g_theMessageList;

//-----------------------------------------------------------------------------
// CMessageList
//
// builds a hash of the MsgInfo_t table so that information about messages
// can be found without searching.
//-----------------------------------------------------------------------------

CMessageList::CMessageList( ) : m_bProfiling( false )
{
}


//-----------------------------------------------------------------------------
// CMessageList
//
// builds a hash of the MsgInfo_t table so that information about messages
// can be found without searching.
//-----------------------------------------------------------------------------
bool CMessageList::BInit(  )
{
	m_bProfiling = false;

	// figure out our message count
	int cMessageInfos = 0;
	for( CMessageListRegistration *pReg = CMessageListRegistration::sm_pFirst; pReg != NULL; pReg = pReg->m_pNext)
	{
		cMessageInfos += pReg->m_cMsgInfo;
	}

	// message indexes should fit in a short
	Assert( cMessageInfos < SHRT_MAX );

	m_vecMsgInfo.EnsureCapacity( cMessageInfos );
	m_vecMsgInfo.RemoveAll();
	m_vecMessageInfoBuckets.RemoveAll();

	int nIndex = 0;
	for( CMessageListRegistration *pReg = CMessageListRegistration::sm_pFirst; pReg != NULL; pReg = pReg->m_pNext)
	{
		for ( int nRegIndex = 0; nRegIndex < pReg->m_cMsgInfo; nRegIndex++ )
		{
			nIndex = m_vecMsgInfo.AddToTail( pReg->m_pMsgInfo[nRegIndex] );

			int nSlot;
			int nBucket = HashMessage( pReg->m_pMsgInfo[nRegIndex].eMsg, nSlot );

			AssureBucket( nBucket );
			
			if ( m_vecMessageInfoBuckets[nBucket][nSlot] != -1 )
			{
				int otherIndex = m_vecMessageInfoBuckets[nBucket][nSlot];
				MsgInfo_t &otherMsg = m_vecMsgInfo[ otherIndex ];
				AssertFatalMsg2( false, "Message collision: %s redefined as %s", 
					otherMsg.pchMsgName,
					pReg->m_pMsgInfo[nRegIndex].pchMsgName);
			}
			else
			{
				m_vecMessageInfoBuckets[nBucket][nSlot] = (short) nIndex;
			}
		}
	}

	return true;
}


//-----------------------------------------------------------------------------
// Tally the sending of a message by incrementing the sent count
//		and adding the number of bytes sent with this message
//-----------------------------------------------------------------------------
void CMessageList::TallySendmessage( MsgType_t eMsgType, uint32 unMsgSize )
{
	short nIndex = 	GetMessageIndex( eMsgType );
	if ( nIndex == - 1 )
		return;

	// tally statistics for this guy
	m_vecMsgInfo[nIndex].nTimesSent++;
	m_vecMsgInfo[nIndex].uBytesSent += unMsgSize;

	if ( m_bProfiling )
	{
		m_vecMsgInfo[nIndex].nTimesSentProfile++;
		m_vecMsgInfo[nIndex].uBytesSentProfile += unMsgSize;
	}
}


//-----------------------------------------------------------------------------
// Turns snapshot profiling on and off
//-----------------------------------------------------------------------------
void CMessageList::EnableProfiling( bool bEnableProfiling )
{
	m_bProfiling = bEnableProfiling;
	if ( m_bProfiling )
	{
		// starting a new profile... clear everything
		FOR_EACH_VEC( m_vecMsgInfo, nIndex )
		{
			m_vecMsgInfo[nIndex].nTimesSentProfile = 0;
			m_vecMsgInfo[nIndex].uBytesSentProfile = 0;
		}
	}
}


//-----------------------------------------------------------------------------
// print statistics bout each message we handle
//-----------------------------------------------------------------------------
void CMessageList::PrintStats( bool bShowAll, bool bSortByFrequency, bool bProfile )
{
	// work out a sorted list
	CUtlMap<uint64, uint32> mapValueToMsg( DefLessFunc( uint64 ) );
	uint64 unTotal = 0;
	FOR_EACH_VEC( m_vecMsgInfo, n )
	{
		uint32 nTimesSent = bProfile ? m_vecMsgInfo[n].nTimesSentProfile : m_vecMsgInfo[n].nTimesSent;
		uint64 uBytesSent = bProfile ? m_vecMsgInfo[n].uBytesSentProfile : m_vecMsgInfo[n].uBytesSent;

		if ( nTimesSent == 0 && !bShowAll )
			continue;

		mapValueToMsg.Insert( bSortByFrequency ? (uint64)nTimesSent : uBytesSent, n );
		unTotal += (bSortByFrequency ? (uint64)nTimesSent : uBytesSent);
	}

	// 5, 46, 10, 14, 10, 6
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "EMsg  MessageName                                    Times Sent     Bytes Sent    PerSend       %%\n" );
	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "----- ---------------------------------------------- ---------- -------------- ---------- -------\n" );

	for ( uint16 iValue = mapValueToMsg.LastInorder(); iValue != mapValueToMsg.InvalidIndex(); iValue = mapValueToMsg.PrevInorder( iValue ) )
	{
		uint32 n = mapValueToMsg[iValue];
		uint32 nTimesSent = bProfile ? m_vecMsgInfo[n].nTimesSentProfile : m_vecMsgInfo[n].nTimesSent;
		uint64 uBytesSent = bProfile ? m_vecMsgInfo[n].uBytesSentProfile : m_vecMsgInfo[n].uBytesSent;

		uint32 uPerSend = 0;
		if ( nTimesSent > 0 )
			uPerSend = uBytesSent / nTimesSent;

		float flPerc = (bSortByFrequency ? (uint64)nTimesSent : uBytesSent) * 100.0f / unTotal;

		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "%5u %-46s %10u %14llu %10u %6.1f%%\n",
			m_vecMsgInfo[n].eMsg,
			m_vecMsgInfo[n].pchMsgName,
			nTimesSent,
			uBytesSent,
			uPerSend,
			flPerc );
	}

	EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_ALWAYS, "----- ---------------------------------------------- ---------- -------------- ---------- -------\n" );
}


//-----------------------------------------------------------------------------
// Destroys a message list by deallocating everything it's got
//-----------------------------------------------------------------------------
CMessageList::~CMessageList()
{
	int nUsedBuckets = 0;
	for ( int nIndex = 0; nIndex < m_vecMessageInfoBuckets.Count(); nIndex++ )
	{
		if ( m_vecMessageInfoBuckets[nIndex] != NULL )
		{
			FreePv( m_vecMessageInfoBuckets[nIndex] );
			m_vecMessageInfoBuckets[nIndex] = NULL;
			nUsedBuckets++;
		}
	}

	m_vecMessageInfoBuckets.RemoveAll();
}

//-----------------------------------------------------------------------------
// assure that we've got the slots in the given bucket allocated
//-----------------------------------------------------------------------------
void CMessageList::AssureBucket( int nBucket )
{
	// if this bucket is bigger then the array, extend the array
	if ( nBucket >= m_vecMessageInfoBuckets.Count() )
	{
		int nOldCount = m_vecMessageInfoBuckets.Count();
		// message ID "clumps" are usually 100 apart, so we'll try
		// to grow by 100 each time. Divide 100 by the bucket size and add
		// one for truncation to figure out our grow-by.
		int nNewCount = nBucket + (1 + (100 / m_kcBucketSize));

		// get that count
		m_vecMessageInfoBuckets.EnsureCount( nNewCount );

		// initialize the new ones to NULL
		for ( int nIndex = nOldCount; nIndex < nNewCount; nIndex++ )
		{
			m_vecMessageInfoBuckets[nIndex] = NULL;
		}
	}

	// is the bucket we want allocated?
	if ( m_vecMessageInfoBuckets[nBucket] == NULL )
	{
		// nope; get one and initialize it
		m_vecMessageInfoBuckets[nBucket] = (short*) PvAlloc( sizeof(short) * m_kcBucketSize );
		for ( int nIndex = 0; nIndex < m_kcBucketSize; nIndex++)
			m_vecMessageInfoBuckets[nBucket][nIndex] = -1;
	}

	return;
}


//-----------------------------------------------------------------------------
// Purpose: Hash an MsgType_t and return the index into m_vecMsgInfo where it can be found
//			returns -1 if the MsgType_t is unknown
//-----------------------------------------------------------------------------
short CMessageList::GetMessageIndex( MsgType_t eMsg )
{
	// find the slot and bucket for this message in our hash
	int nSlot;
	int nBucket = HashMessage( eMsg, nSlot );

	// taller than the hash?
	if ( nBucket >= m_vecMessageInfoBuckets.Count() )
		return -1;

	// not a bucket?
	if ( m_vecMessageInfoBuckets[nBucket] == NULL )
		return -1;

	// get the index back to the global array
	short nIndex = m_vecMessageInfoBuckets[nBucket][nSlot];
	return nIndex;
}


//-----------------------------------------------------------------------------
// Tests to see if a message is valid; if so, return a pointer to its name.
// A message must match at least one of the nTypeMask flags to be considered
// valid.  If provided, ppMsgName is set to k_rgchUnknown if no match,
// or the message name if matched.
//-----------------------------------------------------------------------------

bool CMessageList::GetMessage( MsgType_t eMsg, const char **ppMsgName, int nTypeMask )
{
	VPROF_BUDGET( "GetMessage", VPROF_BUDGETGROUP_JOBS_COROUTINES );

	// if an out variable for the name is provided,
	// initialize it with a pointer to "unknown" string
	if ( ppMsgName != NULL )
		*ppMsgName = k_rgchUnknown;

	short nIndex = GetMessageIndex( eMsg );

	// good index?
	if ( nIndex == -1 )
	{
		if ( ppMsgName != NULL )
		{
			char *pchFormatted = GetPchTempTextBuffer();
			V_snprintf( pchFormatted, GetCchTempTextBuffer(), "Unknown MsgType (%d) - Not Found", eMsg );
			*ppMsgName = pchFormatted;
		}
		return false;
	}

	const MsgInfo_t &msgInfo = m_vecMsgInfo[nIndex];

	// get the string out
	if ( ppMsgName != NULL )
		*ppMsgName = msgInfo.pchMsgName;

	// it's good if it matches the flags
	return ( 0 != ( msgInfo.nFlags & nTypeMask ) );
}

//-----------------------------------------------------------------------------
// Purpose: validation for the CMessageList class
//-----------------------------------------------------------------------------
#ifdef DBGFLAG_VALIDATE

void CMessageList::Validate( CValidator &validator, const char *pchName )
{
	VALIDATE_SCOPE();

	for ( int nIndex = 0; nIndex < m_vecMessageInfoBuckets.Count( ); nIndex++ )
	{
		if ( m_vecMessageInfoBuckets[nIndex] != NULL )
		{
			validator.ClaimMemory( m_vecMessageInfoBuckets[nIndex] );
		}
	}

	ValidateObj( m_vecMessageInfoBuckets );
	ValidateObj( m_vecMsgInfo );
}

#endif

} // namespace GCSDK

