//========== Copyright © Valve Corporation, All rights reserved. ========
#include "spugcm_lsring.h"
#include "spu_job_shared.h"


uint g_nLsringMaxSegmentBytes = SPUGCM_LSRING_SIZE - SpuGcmLsring::LSRING_SLACK;
SpuGcmLsring g_gcmCtx;


// Assumption: nPrecreatedCmdBytes is the size of pre-constructed (presumably on PPU) GCM command stream, starting at pLsring, we need to make sure we don't screw it up before DMA'ing it out to SYSring
void SpuGcmLsring::Init( void * pLsring, uint nPrecreatedCmdBytes )
{
	uint nMinBytesInSegmentUnaligned = nPrecreatedCmdBytes + SPUGCM_SIZEOF_SYSRING_ENDOFSEGMENT_SIGNAL_COMMAND + 16;
	// prepare the GCM context	; TODO: heuristics to avoid wasting more than a few kb at the end of the SYSring
	m_pLsring        = ( uint32 * )pLsring;
	this->begin      = ( uint32* ) pLsring;
	this->current    = ( uint32* ) AddBytes( pLsring, nPrecreatedCmdBytes );
	this->callback   = CallbackDelegatorNew;
	m_hasJts         = false;
	m_nWaitDmaBeforeFlush = 0;
	
	uint nLsringSegmentSize = Min<uint>( SPUGCM_LSRING_SIZE - LSRING_SLACK, 1u << g_lsSharedState->m_nSysringSegmentSizeLog2 );
	
	// try to avoid huge slacks in the end of sysbuffer by cutting the lsring segment right at the beginning of the job
	uint nSysringMaxSlackBytes = ( 1u << g_lsSharedState->m_nSysringSegmentSizeLog2 ) / 8;
	uint nNoWrapCapacity = g_lsSharedState->m_sysring.GetNoWrapCapacity();
	if( nNoWrapCapacity > nSysringMaxSlackBytes )
	{
		// limit the slack
		nLsringSegmentSize = Min<uint>( nLsringSegmentSize, nNoWrapCapacity );
	}
	
	ExtendLsringSegment( AlignValue( Max<uint>( nMinBytesInSegmentUnaligned, nLsringSegmentSize ), 16 ) );
	InitDebugMarkers();
	Assert( this->end >= this->current );
}





// note: nLsringSegmentSize already excludes some slack for end-of-segment signal command
// but we must take it into account when deciding whether to wrap the segment in SYSring
void SpuGcmLsring::ExtendLsringSegment( uint nLsringSegmentSize )
{	
	Assert( !( nLsringSegmentSize & 0xF ) );
	uint32 * pBegin = this->begin;
	if( g_lsSharedState->m_sysring.MustWrap( nLsringSegmentSize + SPUGCM_SYSRING_GAPSLACK ) )
	{
		// we have to wrap the SYSRING, so preallocate the LSRING buffer to write from the very beginning of SYSRING
		// we won't write the label immediately at the end of the SYSRING, so we can write the whole SYSRING segment here
		// we have to fit the precreated commands; we try to fit the SYSRING segment; 
		// but we can't fit more than the whole LSRING size
		this->end = AddBytes( pBegin, nLsringSegmentSize );
		m_eaLsringBeginInSysring = g_lsSharedState->m_sysring.EaWrapAndPut();
		m_wraps = true;
		//this->callback   = CallbackDelegatorMustWrap;
	}
	else
	{
		// we don't have to wrap ; compute the buffer in such a way that:
		// 1. LSRING segment fits precreated bytes, and is as close to SYSRING segments size as possible
		// 2. LSRING segment fits into SYSRING segment without wrapping SYSRING
		// so, limit the LSRING segment size so that we don't have to wrap, leaving at least space for SYSRING EOS signal command (either set reference or write texture or cmdbuf label)
		nLsringSegmentSize = Min<uint>( nLsringSegmentSize, g_lsSharedState->m_sysring.GetNoWrapCapacity() - SPUGCM_SIZEOF_SYSRING_ENDOFSEGMENT_SIGNAL_COMMAND );
		this->end = AddBytes( pBegin, nLsringSegmentSize );
		m_eaLsringBeginInSysring = g_lsSharedState->m_sysring.EaPut();
		m_wraps = false;
		//this->callback   = CallbackDelegatorNoWrap;
	}
}

inline void SpuGcmLsring::WaitSysring( bool bWrap )
{
	uint nCmdBytesAligned = AlignValue( uint( this->current ) - uint( this->begin ) + SPUGCM_SIZEOF_SYSRING_ENDOFSEGMENT_SIGNAL_COMMAND, 16 );

	// before we can wrap the Sysring, we need to wait for End to reach a puttable state
	g_lsSharedState->WaitSysringFreeBytes( bWrap, nCmdBytesAligned );
	
	if( bWrap )
	{
		Assert( ( g_lsSharedState->m_sysring.m_nEnd & 0x7FFFFFFF ) > 0x10 );
	}
}


inline void SpuGcmLsring::PutLsBuffer()
{
	//if( m_nWaitDmaBeforeFlush )
	{
		//VjobWaitTagStatusAll( m_nWaitDmaBeforeFlush );
		//m_nWaitDmaBeforeFlush = 0;
	}
	this->current = g_lsSharedState->PutLsBuffer( this->begin, this->current );
}

int32_t SpuGcmLsring::NewCallback( uint32_t nCount )
{
	//uint nSysringSpins = 0;

	BreakOn( 1 );
	
	// we need space to put the SYSRING EOS signal..
	// we should probably wait for a little bit more than we need, in the unlikely case our scheme fails and we have to wait for put==get condition,
	// which could mean either RSX hanging or starving ( finished ). If we always wait for a few extra bytes to be free in SYSRING, put==get will 
	// definitely mean RSX is starving, which is good

	WaitSysring( m_wraps );
	//uintp eaWrapSequence = g_lsSharedState->m_sysring.EaPut();
	
	// IMPORTANT: we are guaranteed to have 4 bytes after the end of the sysring buffer
	// IMPORTANT: we are guaranteed to have g_lsSharedState->m_nJumpToBegin at 16-byte boundary to avoid crashing DMA during small transfer
	Assert( !( 0xF & ( g_lsSharedState->m_sysring.EaPut() | uint( &g_lsSharedState->m_sysringWrap.m_tail ) ) ) );
	if( m_wraps )
	{
		g_lsSharedState->WrapSequence( );
		Assert( ( g_lsSharedState->m_sysring.m_nEnd & 0x7FFFFFFF ) > 0x10 );
	}

	// NOTE: this sequence relies on the following behavior.
	// RSX prefetches command buffer in 128-byte cache lines, and does not invalidate it until it sees a jump/call/ret command
	// this means that even if RSX executes SetRef commands , stalls, and SPU will overwrite JumpToBegin with something else,
	// RSX will not flush the cache line and will execute JumpToBegin anyway.
	// However, if this were to be more than 16-byte command sequence, it's possible that JumpToBegin ended up on a separte cache line
	// from SetReference command. In this case, it is concievable (although exceptionally improbable) that JumpToBegin may be overwritten
	// before RSX reads it and has a chance to execute.
	//VjobDmaPut( &g_lsSharedState->m_sysringWrap, eaWrapSequence, sizeof( SysringWrapSequence ), VJOB_IOBUFFER_DMATAG, 0, 0 );


	// Assert that we predicted EA correctly when we started this LSRING; otherwise, our jumps will be thrown off
	Assert( m_eaLsringBeginInSysring == g_lsSharedState->m_sysring.EaPut() );
	
	PutLsBuffer();
	
	RestartLsringSegment( nCount * sizeof( uint32 ) );
	return CELL_OK;
}



inline int32_t SpuGcmLsring::CallbackMustWrap( struct CellGcmContextData *pContext, uint32_t nCount )
{
	//uint nSysringSpins = 0;

	BreakOn( 1 );
	
	// we need space to put the SYSRING EOS signal..
	// we should probably wait for a little bit more than we need, in the unlikely case our scheme fails and we have to wait for put==get condition,
	// which could mean either RSX hanging or starving ( finished ). If we always wait for a few extra bytes to be free in SYSRING, put==get will 
	// definitely mean RSX is starving, which is good

	WaitSysring( true );
	//uintp eaWrapSequence = g_lsSharedState->m_sysring.EaPut();

	// IMPORTANT: we are guaranteed to have 4 bytes after the end of the sysring buffer
	// IMPORTANT: we are guaranteed to have g_lsSharedState->m_nJumpToBegin at 16-byte boundary to avoid crashing DMA during small transfer
	Assert( !( 0xF & ( g_lsSharedState->m_sysring.EaPut() | uint( &g_lsSharedState->m_sysringWrap.m_tail ) ) ) );
	g_lsSharedState->WrapSequence( );

	// NOTE: this sequence relies on the following behavior.
	// RSX prefetches command buffer in 128-byte cache lines, and does not invalidate it until it sees a jump/call/ret command
	// this means that even if RSX executes SetRef commands , stalls, and SPU will overwrite JumpToBegin with something else,
	// RSX will not flush the cache line and will execute JumpToBegin anyway.
	// However, if this were to be more than 16-byte command sequence, it's possible that JumpToBegin ended up on a separte cache line
	// from SetReference command. In this case, it is concievable (although exceptionally improbable) that JumpToBegin may be overwritten
	// before RSX reads it and has a chance to execute.
	//VjobDmaPut( &g_lsSharedState->m_sysringWrap, eaWrapSequence, sizeof( SysringWrapSequence ), VJOB_IOBUFFER_DMATAG, 0, 0 );


	// Assert that we predicted EA correctly when we started this LSRING; otherwise, our jumps will be thrown off
	Assert( m_eaLsringBeginInSysring == g_lsSharedState->m_sysring.EaPut() );
	
	PutLsBuffer();
	
	RestartLsringSegment( nCount * sizeof( uint32 ) );
	return CELL_OK;
}




// begin..current: finish
void SpuGcmLsring::FinishAfterDma( vector unsigned int *lsTemp )
{
	uint32 * lsCurrentCommand = this->begin;
	if( !m_hasJts ) // stop short of trying to wait for JTS and deadlocking
	{
		while( lsCurrentCommand < this->current )
		{
			uint32 *lsNextCommand = lsCurrentCommand + 1 + GetSafeGcmMethodCount( *lsCurrentCommand );

			uint eaNextCommand = LsToEa( lsNextCommand );
			uint nLocalOffsetNextCommand = g_lsSharedState->SetRsxPutFenceToEa( lsTemp, eaNextCommand, VJOB_IOBUFFER_DMATAG );
			
			uint nSpins = 0, nGet;
			do
			{
				nGet = SpuGcmDmaGetUint32( &g_lsSharedState->m_eaGcmControlRegister->get );
				g_lsSharedState->m_nDebugLastSeenGet = nGet;
				++nSpins;
			}
			while( nGet != nLocalOffsetNextCommand );
			lsCurrentCommand = lsNextCommand;		
		}
	}
}




inline int32_t SpuGcmLsring::CallbackNoWrap( struct CellGcmContextData *pContext, uint32_t nCount )
{
	//uint nSysringSpins = 0;

	BreakOn( 2 );

	// we need space to put the SYSRING EOS signal..
	// we should probably wait for a little bit more than we need, in the unlikely case our scheme fails and we have to wait for put==get condition,
	// which could mean either RSX hanging or starving ( finished ). If we always wait for a few extra bytes to be free in SYSRING, put==get will 
	// definitely mean RSX is starving, which is good

	// no jumps, we continue writing into the same continuous buffer
	// wait for the space to free up and returns EA of the subbuffer to DMA our cmd buffer to
	
	WaitSysring( false );
	Assert( m_eaLsringBeginInSysring == g_lsSharedState->m_sysring.EaPut() );
	
	PutLsBuffer();

	RestartLsringSegment( nCount * sizeof( uint32 ) );
	return CELL_OK;
}





//////////////////////////////////////////////////////////////////////////
// nMinReserveBytes is the absolute minimum bytes to reserve
// Assumption: this function assumes we don't have any useful data after this->begin
// i.e. there's no preconstructed buffer like at the beginning in Init()
// 
void SpuGcmLsring::RestartLsringSegment( uint nMinReserveBytes )
{
	// now , initialize the next LSRing segment. We really want it to be the size of SYSRing segment, 
	// but we need to take care not to write past the end of SYSRING. If there isn't much space left in SYSRING,
	// we'd rather wrap around now.. Also, we need to wrap if there isn't much space left in LSRING
	Assert( !( uintp( this->current ) & 15 ) && this->current <= AddBytes( GetLsringEnd(), LSRING_SLACK ) );
	
	uint nSysringMaxSegmentBytes = 1u << g_lsSharedState->m_nSysringSegmentSizeLog2 ;
	Assert( nMinReserveBytes < nSysringMaxSegmentBytes );
	int nLsringMinSegmentBytes = ( int )( Min<uint>( nSysringMaxSegmentBytes / 8, ( SPUGCM_LSRING_SIZE - LSRING_SLACK ) / 8 ) & -16 );
	int nLsringSegment = Min<int>( int( GetLsringEnd() ) - int( this->current ), int( g_nLsringMaxSegmentBytes ) );
	if( nLsringSegment < nLsringMinSegmentBytes )
	{
		// I want to return to the start of the buffer; wait for all DMA to complete and restart
		nLsringSegment = SPUGCM_LSRING_SIZE - LSRING_SLACK;
		this->current = m_pLsring;
		// wait for the whole buffer to flush out before restarting writing to LSRING 
		// we're using simple single-buffered scheme here
		VjobWaitTagStatusAll( 1 << VJOB_IOBUFFER_DMATAG ); 
	}
	
	this->begin = this->current;

	int nSysringSpaceLeft = g_lsSharedState->m_sysring.GetNoWrapCapacity();
	
	// only if there's some useable slack left in the SYSRING, try to limit LSRing segment size to fit into that slack
	if( nSysringSpaceLeft >= nLsringMinSegmentBytes )
	{
		nLsringSegment = Min<int>( nLsringSegment, nSysringSpaceLeft );
	}
	// lsring may not be greater than max sysring segment size
	nLsringSegment = Min<uint>( nLsringSegment, nSysringMaxSegmentBytes ) & -16; // the segment size must be 16-byte aligned
	
	// we'll try to allocate optimal segment, but we MUST allocate AT LEAST nMinReserveBytes
	ExtendLsringSegment( Max<uint>( nMinReserveBytes, nLsringSegment ) );
}


uint SpuGcmLsring::AppendJts()
{
	uint32 * pJts = this->current;
	uint32 eaJts = LsToEa( pJts );
	uint32 nLocalOffsetJts = EaToLocalOffset( eaJts );
	*pJts = CELL_GCM_JUMP( nLocalOffsetJts );
	this->current += 1; // +1
	m_hasJts = true;
	return eaJts;
}


//
// fill buffer with the given count of JTS'es
//
uint SpuGcmLsring::AppendAlignedJts( uint nReserveWords ) // returns eaJTS
{
	Reserve( 3 ); // +3 is for alignment
	while( 0xF & uintp( this->current ) )
	{
		*( this->current++ ) = CELL_GCM_METHOD_NOP;
	}
	
	uint nQwords = ( nReserveWords + 3 ) / 4;
	Reserve( nQwords * 4 );
	
	uint eaJts = LsToEa( this->current );
	uint32 nLocalOffsetJts = EaToLocalOffset( eaJts );
	vector unsigned int vuJts = ( vector unsigned int ){ CELL_GCM_JUMP( nLocalOffsetJts ), CELL_GCM_JUMP( nLocalOffsetJts + 4 ), CELL_GCM_JUMP( nLocalOffsetJts + 8 ), CELL_GCM_JUMP( nLocalOffsetJts + 12 ) };
	for( uint i = 0; i < nQwords; ++i )	// 1 word already written
	{
		*( vector unsigned int *)this->current = vuJts;
		this->current += 4;
		vuJts = vec_add( vuJts, ( vector unsigned int ){ 16, 16, 16, 16 } );
	}

	return eaJts;	
}


int32_t SpuGcmLsring::CallbackDelegatorNoWrap( struct CellGcmContextData *pContext, uint32_t nCount )
{
	// reservation count must NEVER exceed the Sysring segment size, or deadlocks are possible
	Assert( !( nCount >> g_lsSharedState->m_nSysringSegmentSizeLog2 ) );
	return ( ( SpuGcmLsring* )pContext )->CallbackNoWrap( pContext, nCount );
}

int32_t SpuGcmLsring::CallbackDelegatorMustWrap( struct CellGcmContextData *pContext, uint32_t nCount )
{
	// reservation count must NEVER exceed the Sysring segment size, or deadlocks are possible
	Assert( !( nCount >> g_lsSharedState->m_nSysringSegmentSizeLog2 ) );
	return ( ( SpuGcmLsring* )pContext )->CallbackMustWrap( pContext, nCount );
}

int32_t SpuGcmLsring::CallbackDelegatorNew( struct CellGcmContextData *pContext, uint32_t nCount )
{
	Assert( !( nCount >> g_lsSharedState->m_nSysringSegmentSizeLog2 ) );
	return ( ( SpuGcmLsring* )pContext )->NewCallback( nCount );
}


