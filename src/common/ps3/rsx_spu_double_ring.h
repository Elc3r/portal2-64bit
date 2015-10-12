//================ Copyright (c) 1996-2010 Valve Corporation. All Rights Reserved. =================
//
// Double ring buffer used for bidirectional communication between RSX and SPU
// One ring buffer is (externally managed) jobchain(s) that call into entries in IO address space
// that RSX patches (changing from JTS to RET). The other ring buffer is supposedly in local memory
// and is supposedly split into segments. RSX consumes the local memory buffer, and releases it 
// segment-by-segment. SPU runs ahead of it and produces the segments and notifies the RSX 
// using JTS external to the classes here
//
//
#ifndef RSX_SPU_DOUBLE_RING_HDR
#define RSX_SPU_DOUBLE_RING_HDR


#include <cell/spurs/queue.h>
#include "ps3/spu_utlvector.h"

class VjobChain4;


class RsxSpuDoubleRing
{
public:
	struct Segment_t
	{
		Segment_t(){}
		Segment_t( uintp eaBase, uint64 * pSpuJts ){ m_eaBase = eaBase; m_pSpuJts = pSpuJts; }
		uintp m_eaBase; // the base address (128-byte aligned) where the segment starts
		uint64 * m_pSpuJts; // the JTS that gets released with RET when RSX is finished with this segment
	};
	
	struct IoBufferEntry_t
	{
		uint64 m_nMutableGuard; // switches between JTS and RET
		uint64 m_nConstRet; // always RET
	};
	
/*
	enum ConstEnum_t
	{
		IO_BUFFER_COUNT = 1024,
		IO_BUFFER_SIZE = IO_BUFFER_COUNT * sizeof( uint64 ),
		IO_BUFFER_ALIGNMENT = sizeof( uint64 )
	};
*/

	RsxSpuDoubleRing()
	{
		m_isRsxBufferLockedForSpu = false;
		m_pIoBuffer = NULL;
		m_nIoBufferCount = 0;
		m_nIoBufferNextIndex = 0; // invalid
		m_eaRsxBuffer = m_eaRsxBufferEnd = 0;
	}

	#ifndef SPU
	void SetIoBuffer( void * pIoBuffer, uint nSize );
	void SetRsxBuffer( void * eaRsxBuffer, uint nSize, uint nIdealSegmentSize, uint nMaxJobsPerSegment );
	void OnGcmInit( uint nIoBufferOffsetDelta );
	#endif
	
	// NOTE: minimum alignment must be 128, because with stores not aligned on 128 byte boundary,
	//  RSX L2 cache will cache old data and may not reset the cache until we reset the next ring buffer, potentially a few frames later
	//  RSX L2 cache is not coherent with main memory L2 cache and DMA transfers do not invalidate it
	void * LockRsxMemoryForSpu( VjobChain4 * pSyncChain, uint nSize, uint nAlignment = 128 );
	void UnlockRsxMemoryForSpu();
	
	void * GetRsxBuffer(){ return (void*) m_eaRsxBuffer ;}
	uint GetRsxBufferSize() { return m_eaRsxBufferEnd - m_eaRsxBuffer; }

	uint GetMaxJobsPerSegment() const { return m_nMaxJobsPerSegment; }
protected:
	void CommitSpuSegment( );
	void InternalGuardAndLock( VjobChain4 * pSyncChain, uintp eaRsxMem );
	void InternalSwitchRing( VjobChain4 * pSyncChain );
protected:
	// SPU waits on this buffer. RSX releases it (writes into it)
	IoBufferEntry_t * m_pIoBuffer;  
	// number of total entries in m_pIoBuffer, must be power of 2
	uint m_nIoBufferCount; 
	
	uint m_nIoBufferOffsetDelta;
	
	// the guards for the past few RSX rings: when we switch the ring, we remember the guard that guarantees that the whole ring is done rendering
	// when the ring is done rendering, all guards 2 rings ago have already been used by SPUs and can be discarded, because 
	// the RSX ring can only render when the data in the SPU ring was produced in previous ring iteration; and that could only be produced when
	// the RSX ring 2 rings ago has been rendered fully. We can add another ring for history keeping
	//uint64 * m_pIoBaseGuards[4];  
	
	// the segment that needs to be released next; counting down. This should always correspond to m_eaRsxBufferAlloc
	//uint m_nSegmentInUse; 
	
	// the index of the last used entry in m_pIoBuffer; entries get used counting down (decrementing this index) 
	// this entry corresponds to the last entry released, its corresponding segment index will be ( m_nSegmentInUse + 1 ) % m_nRsxSegmentCount
	uint m_nIoBufferNextIndex;
	
	
	// the log_2(size) of one logical segment in the RSX buffer
	//uint m_nRsxSegmentShift;
	//uint m_nRsxSegmentCount; // segment 
	
	// the base and end EA of the ring buffer on RSX to allocate in ringbuffer manner
	// This is EA but kept as uintp for ease of alignment manipulation; we aren't writing anything into these addresses in this class
	// we just allocate address ranges and keep the markers and synchronization records
	uintp m_eaRsxBuffer, m_eaRsxBufferEnd;
	
	// all segments will be >= than this
	uint m_nIdealSegmentSize;
	
	// each segments will only have this many allocations in it. Or less.
	// this is required to avoid deadlocking on allocation of a job header in the SPU job ring buffer (external to this class)
	uint m_nMaxJobsPerSegment;

	// on each ring, we track down the segments of used memory; SPU ring "used" means scheduled for spu to write into;
	// RSX ring "used" means RSX already rendered from it and it's ready for scheduling for spu to write into;
	//
	// each segment will have a guard for SPU to wait for:
	//    1. Read the RSX buffer, use new segment, make SPU wait for the guard
	//    2. Write the SPU buffer, allocate the guard and poke JTS into it.
	//    3. SPU buffer becomes RSX buffer, because RSX will read from segments as soon as they're prepared by SPUs
	//    4. Read the RSX buffer (former SPU buffer), poke InlineTransfer into GCM command stream to release the guard
	//
	// WARNING: these vectors only allocate memory at the beginning; they should never do runtime reallocations.
	CUtlSpuVectorFixed< Segment_t, 32 > m_ringSpu, m_ringRsx;
	
	// the memory at and after this pointer is allocated ; this is the end of the usable region for allocation
	uintp m_eaRingSpuBase; 
	
	// this is the address at which the last segment was created (segment contains a guard/signal to release the segment in the future RSX ring)
	uintp m_eaRingSpuLastSegment;
	
	// this is the count of allocations made in SPU ring in the segment we're currently building
	uintp m_nRingSpuJobCount;

	// the start index of the rest of rsx ring segments
	uint m_nRingRsxNextSegment; 
	
	// the base address of the free (already waited for) segment in rsx ring
	uint m_eaRingRsxBase;
	
	// this is a debug const, we should never be over this count of segments in a single ring
	uint m_nMaxSegmentsPerRing ;

	// this flag will track whether we called RsxSpuDoubleRing::LockRsxMemoryForSpu() last
	// because we need to call RsxSpuDoubleRing::UnlockRsxMemoryForSpu() for each lock
	bool m_isRsxBufferLockedForSpu;
	
	
	friend class FpcPatchState; // for debugging only!
};



//
//
//////////////////////////////////////////////////////////////////////////
//  Some functions live here because inlining them is measurably faster.
//  They are called 600 times per frame in the "2 portals in corner" test case
//
//

inline void RsxSpuDoubleRing::UnlockRsxMemoryForSpu()
{
	if( m_isRsxBufferLockedForSpu )
	{
		m_nRingSpuJobCount++;
		// is it time to signal about availability of this segment?
		if ( m_nRingSpuJobCount >= m_nMaxJobsPerSegment
			|| ( ( ( m_eaRingSpuLastSegment - 1 ) ^ ( m_eaRingSpuBase - 1 ) ) & ~( m_nIdealSegmentSize - 1 ) ) != 0
			)
		{
			Assert( m_eaRingSpuBase < m_eaRingSpuLastSegment ); // if there's time to switch segments, it must always be due to some allocation
			// we either exhausted the max job count per segment (and thus the allocation limit in some jobPool somewhere outside)
			// or we crossed the segment line. We must signal this to the RSX ring by creating another segment right here.
			CommitSpuSegment( );
		}

		Assert( m_eaRingSpuBase >= m_eaRsxBuffer ); 
		m_isRsxBufferLockedForSpu = false; 
	}
}


inline void * RsxSpuDoubleRing::LockRsxMemoryForSpu( VjobChain4 * pSyncChain, uint nSize, uint nAlignment )
{
	Assert( !m_isRsxBufferLockedForSpu ); // always call Unlock first before locking! SHould I just call it here?
	AssertSpuMsg( nSize + nAlignment <= m_eaRsxBufferEnd - m_eaRsxBuffer, "RsxSpuDoubleRing: Trying to lock too much memory: %d bytes\n", nSize ); 

	uintp eaRsxMem = ( m_eaRingSpuBase - nSize ) & ~( nAlignment - 1 ); // allocate a 128-byte aligned chunk, because we're doing fragment programs with this class now
	if( eaRsxMem >= m_eaRingRsxBase )
	{
		// most common case : we don't need to lock anything because it's already unlocked for SPU use
		m_eaRingSpuBase = eaRsxMem;
	}
	else if( eaRsxMem >= m_eaRsxBuffer )
	{
		InternalGuardAndLock( pSyncChain, eaRsxMem );
	}
	else
	{
		Assert( eaRsxMem < m_eaRsxBuffer );
		InternalSwitchRing( pSyncChain );

		eaRsxMem = ( m_eaRingSpuBase - nSize ) & ~( nAlignment - 1 );
		AssertSpuMsg( eaRsxMem >= m_eaRsxBuffer, "Trying to allocate %d bytes of RSX buffer from RSX-SPU double ring buffer of size %d\n", nSize, m_eaRsxBufferEnd - m_eaRsxBuffer );

		InternalGuardAndLock( pSyncChain, eaRsxMem );
	}
	
	m_isRsxBufferLockedForSpu = true; // now the buffer is locked!
	
	return (void*)eaRsxMem;
}


#endif