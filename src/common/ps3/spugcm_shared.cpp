//========== Copyright © Valve Corporation, All rights reserved. ========
#include "spugcm_shared.h"
#include "spu_job_shared.h"

CSpuGcmSharedState * g_lsSharedState = NULL;


bool ShouldSkipStep( uint nCommand )
{
	if( nCommand == CELL_GCM_METHOD(CELL_GCM_NV4097_SET_SEMAPHORE_OFFSET, 1) )
	{
		return true; // this is part of Write...Label
	}
	
	return false; // nothing suspicious that would hang RSX here
}

void CSpuGcmSharedState::Validate()
{
}

// point RSX PUT register to the given ( eaPut ) address
// eaPut : Effective Address (NOT offset!) to set PUT register to
// IMPORTANT: this transfer must always have a fence
// Returns: eaPut converted to local offset
uint CSpuGcmSharedState::SetRsxPutFenceToEa( vector unsigned int * lsTemp, uint eaPut, uint nDmaTag )
{
	Assert( lsTemp != NULL );
	uint nLocalOffsetPut = eaPut + m_nIoOffsetDelta;
	
	if( SPUGCM_DEBUG_MODE && ( m_nDebuggerRunMask & 2 ) )
	{
		Validate();
		// step-by-step execution
		uint nLocalOffsetExpectedGet = VjobDmaGetUint32( uintp( &m_eaGcmControlRegister->put ), VJOB_IOBUFFER_DMATAG, 0, 0 ), nLastGoodOffset = VjobDmaGetUint32( uintp( &m_eaGcmControlRegister->get ), VJOB_IOBUFFER_DMATAG, 0, 0 );
		uint arrJumpHistory[16]={}, nJumps = 0;
		
		uint nLastCallReturn = 1, nCommand = 0, nSubcommands = 0;
		for(;;)								   
		{
			uint nAttempts = 0, nApparentGet;
			Validate();
			while( ( nApparentGet = VjobDmaGetUint32( uintp( &m_eaGcmControlRegister->get ), VJOB_IOBUFFER_DMATAG, 0, 0 ) ) != nLocalOffsetExpectedGet )
			{
				if( !( (++nAttempts) % 4000000 ) )
				{
					VjobSpuLog( "Cannot single-step RSX from offset %X to %X. Apparent Get=%X\n", nLastGoodOffset, nLocalOffsetExpectedGet, nApparentGet );
				}
				continue; // RSX is running...
			}
			nLastGoodOffset = nLocalOffsetExpectedGet;
				
			if( nLocalOffsetExpectedGet == nLocalOffsetPut )
				break; // arrived! RSX is idling
				
			uint nStepPut = nLocalOffsetExpectedGet;
			
			nSubcommands = 0;
			do	
			{
				nCommand = VjobDmaGetUint32( nStepPut - m_nIoOffsetDelta, VJOB_IOBUFFER_DMATAG, 0, 0 );
				++nSubcommands;
			
				if( IsGcmMethodJump( nCommand ) )
				{
					uint nJumpSite = nCommand & ~0xE0000003;
					Assert( !( nCommand & 3 ) && nJumpSite < g_lsSharedState->GetCmdBufferSize() );
					arrJumpHistory[(nJumps++)&(ARRAYSIZE(arrJumpHistory)-1)] = nStepPut;
					nStepPut = nJumpSite;
				}
				else if( IsGcmMethodCall( nCommand ) )
				{
					Assert( !( nCommand & 0xE0000000 ) );
					uint nCallSite = nCommand & ~0xE0000003;
					Assert( nCallSite < g_lsSharedState->GetCmdBufferSize() || nCallSite == g_lsSharedState->m_nIoLocalOffsetEmptyFragmentProgramSetupRoutine );
					if( nCallSite < 4096 )
					{
						// we're calling into system command buffer; sometimes tracing into there may lead to unexplicable hangs.
						nStepPut += 4; // just pretend it's a normal command and wait for the call to complete 
					}
					else
					{
						nLastCallReturn = nStepPut + 4; // the return will return to the next instruction
						arrJumpHistory[(nJumps++)&(ARRAYSIZE(arrJumpHistory)-1)] = nStepPut;
						nStepPut = nCallSite;
					}
				}
				else if( IsGcmMethodRet( nCommand ) )
				{
					arrJumpHistory[(nJumps++)&(ARRAYSIZE(arrJumpHistory)-1)] = nStepPut;
					if( nLastCallReturn != 1 )
					{
						nStepPut = nLastCallReturn;
						nLastCallReturn = 1;
					}
					else
					{
						nStepPut = nLocalOffsetPut;
						VjobSpuLog( "Ret @%X has unknown destination, waiting @%X\n", nLocalOffsetExpectedGet, nStepPut );
					}
				}
				else
				{
					nStepPut += 4 * ( 1 + GetGcmMethodCount( nCommand ) );
				}
			}
			while( ShouldSkipStep( nCommand ) && nStepPut != nLocalOffsetPut );
			
			VjobDmaPutUint32( nStepPut, uintp( &m_eaGcmControlRegister->put ), VJOB_IOBUFFER_DMATAG, 0, 0 );
			nLocalOffsetExpectedGet = nStepPut;
		}
	}
	else
	{
		uint32 * lsRsxPut = PrepareSmallPut32( lsTemp, &m_eaGcmControlRegister->put, nLocalOffsetPut );
	#ifndef SPU
		__sync();  // required to change RSX PUT from PPU; not required from SPU if we are using a fence (and we are)
	#endif
		VjobDmaSmallPutf( lsRsxPut, ( uintp ) &m_eaGcmControlRegister->put, sizeof( uint32 ), nDmaTag, 0, 0 );
	}

	if( !IsCert() && ( m_nDebuggerRunMask & 4 ) )
	{
		while( VjobDmaGetUint32( (uintp)&m_eaGcmControlRegister->get, DMATAG_SYNC, 0, 0 ) != nLocalOffsetPut )
		{
			continue;
		}
	}

	return nLocalOffsetPut;
}


void CSpuGcmSharedState::SetRsxPut( vector unsigned int * lsTemp )
{
	uint eaSysringPutEnd = m_sysring.EaPut(); // this is right after the command buffer
	SetRsxPutFenceToEa( lsTemp, eaSysringPutEnd, VJOB_IOBUFFER_DMATAG ); // this is the new PUT offset; let RSX know about the new buffer
}


void CSpuGcmSharedState::SysringFinish()
{
	uint nLocalOffsetPut = m_sysring.EaPut() + m_nIoOffsetDelta;
	uint nSpins = 0;
#ifdef SPU
	Assert( nLocalOffsetPut == VjobDmaGetUint32( (uintp)&m_eaGcmControlRegister->put, DMATAG_SYNC, 0, 0 ) );
	while( VjobDmaGetUint32( (uintp)&m_eaGcmControlRegister->get, DMATAG_SYNC, 0, 0 ) != nLocalOffsetPut )
	{
		++nSpins;
	}
#else
	Assert( nLocalOffsetPut == m_eaGcmControlRegister->put );
	while( m_eaGcmControlRegister->get != nLocalOffsetPut )
	{
		sys_timer_usleep( 30 );
		++nSpins;
	}
#endif
}



uint32 * CSpuGcmSharedState::PutCmdBuffer( uint32 * pBegin, uint32 * pEnd, uint nDmaTag )
{
	uint32 * pNewEnd = pEnd;
	while( 0xC & uintp( pNewEnd ) )
	{
		*( pNewEnd++ ) = CELL_GCM_METHOD_NOP;
	}
	uint nSizeofPut = uintp( pNewEnd ) - uintp( pBegin );
	Assert( !( nSizeofPut & 0xF ) );
	uint eaSysringPutBegin = m_sysring.EaPut(); // this is where everything gets transferred
	m_sysring.Put( nSizeofPut );
	//////////////////////////////////////////////////////////////////////////
	// DMA the buffer out into SYSring and let RSX know
	VjobDmaLargePut( pBegin, eaSysringPutBegin, nSizeofPut, nDmaTag, 0, 0 );

	return AddBytes( pBegin, nSizeofPut );
}




uint32 * CSpuGcmSharedState::PutLsBuffer( uint32 * pBegin, uint32 * pEnd )
{
	uint32 * pNewEnd = pEnd;
	// we'll need it all aligned, in any case..
	while( 0xF & uintp( pNewEnd ) )
	{
		*( pNewEnd++ ) = CELL_GCM_METHOD_NOP;	
	}
	Assert( !( 0xF & uintp( pNewEnd ) ) );

	//
	// decide whether to put a SetReference or WriteLabel value in the cmd stream to signal
	// 
	m_nSysringPuts++;
	
	uint nSysringPutBegin = m_sysring.m_nPut, eaSysringPutBegin = m_sysring.EaPut(); // this is where everything gets transferred
	uint nSizeofCmdBuffer = uintp( pNewEnd ) - uintp( pBegin );
	m_sysring.Put( nSizeofCmdBuffer );
	
	uint nSysringPutAfter = nSysringPutBegin + ( nSizeofCmdBuffer + SPUGCM_SIZEOF_SYSRING_ENDOFSEGMENT_SIGNAL_COMMAND ) ;
	uint shouldPutSignal = ( ( nSysringPutBegin ^ nSysringPutAfter ) >> m_nSysringSegmentSizeLog2 ) ; // we crossed a segment boundary (or wrapped around)
	if( shouldPutSignal )
	{
	#if SPUGCM_USE_SET_REFERENCE_FOR_SYSRING_SIGNAL
		m_sysring.Put( 16 );
		pNewEnd[0] = CELL_GCM_METHOD( CELL_GCM_NV406E_SET_REFERENCE, 1 );
		pNewEnd[1] = CELL_GCM_ENDIAN_SWAP( m_sysring.GetSignal() );
		pNewEnd[2] = CELL_GCM_METHOD_NOP;
		pNewEnd[3] = CELL_GCM_METHOD_NOP;
		pNewEnd   += 4;
	#else
		COMPILE_TIME_ASSERT( sizeof( SetLabelAlignedCommand_t ) == 16 );

		uint32 eaPutLabel = m_sysring.EaPut();
		m_sysring.Put( 16 );

		V_memcpy( pNewEnd, &m_sysringRo.m_head[0], 16 );
		pNewEnd[3] = CELL_GCM_ENDIAN_SWAP( m_sysring.GetSignal() );
		OnSysringSingal( pNewEnd[3], eaPutLabel );
		m_nLastSignal = pNewEnd[3];
		pNewEnd += 4;
	#endif
	}

	uint nSysringPutEnd = m_sysring.m_nPut;
	uint nSizeofPut = nSysringPutEnd - nSysringPutBegin;
	Assert( !( nSizeofPut & 0xF ) );

	//if( shouldPutSignal ) VjobSpuLog( "Put %x..%x%s\n", nSysringPutBegin, nSysringPutEnd, shouldPutSignal? " signal":"" );

	//////////////////////////////////////////////////////////////////////////
	// DMA the buffer out into SYSring and let RSX know (maybe later, not now)
	
	VjobDmaLargePutf( pBegin, eaSysringPutBegin, nSizeofPut, VJOB_IOBUFFER_DMATAG, 0, 0 );

	#ifndef _CERT
	uint nSpins = 0;
	if( SPUGCM_DEBUG_MODE > 1 )//( g_nBreakMask & 0x80000000 )
	{
		uint32 * lsCurrentCommand = pBegin;
		while( lsCurrentCommand < pNewEnd )
		{
			uint nCurrentCommand = *lsCurrentCommand;
			if( IsGcmMethodJump( nCurrentCommand ) || IsGcmMethodRet( nCurrentCommand ) )
				break;
			uint32 *lsNextCommand = lsCurrentCommand + 1 + GetSafeGcmMethodCount( nCurrentCommand );

			uint eaNextCommand = eaSysringPutBegin + uint( lsNextCommand ) - uint( pBegin );
			vector unsigned int temp;
			// NOTE: temp is on stack only because we are absolutely sure the DMA will finish before we end the while( nGet != nLocalOffsetNextCommand ) loop
			uint nLocalOffsetNextCommand = SetRsxPutFenceToEa( &temp, eaNextCommand, VJOB_IOBUFFER_DMATAG ); 

			uint nSpins = 0, nGet;
			do
			{	
				nGet = SpuGcmDmaGetUint32( &m_eaGcmControlRegister->get );
				g_lsSharedState->m_nDebugLastSeenGet = nGet;
				++nSpins;
			}
			while( nGet != nLocalOffsetNextCommand );
			lsCurrentCommand = lsNextCommand;		
		}
	}
	(void)nSpins;
	#endif

	return pNewEnd;
}


void CSpuGcmSharedState::WrapSequence( )
{
	uintp eaEnd = m_sysring.EaPut(); 
	Assert( !( 0xF & eaEnd ) );
	Assert( m_sysring.CanWrapAndPut( SPUGCM_SIZEOF_SYSRING_ENDOFSEGMENT_SIGNAL_COMMAND ) );
	m_sysring.Wrap();
	m_nSysringWrapCounter++;
#if SPUGCM_USE_SET_REFERENCE_FOR_SYSRING_SIGNAL
	m_sysringWrap.m_nSetRef[0] = CELL_GCM_METHOD( CELL_GCM_NV406E_SET_REFERENCE, 1 );
	m_sysringWrap.m_nSetRef[1] = CELL_GCM_ENDIAN_SWAP( m_sysring.GetSignal() );

	// IMPORTANT: we are guaranteed to have 4 bytes after the end of the sysring buffer
	// IMPORTANT: we are guaranteed to have g_lsSharedState->m_nJumpToBegin at 16-byte boundary to avoid crashing DMA during small transfer
	VjobDmaPut( &g_lsSharedState->m_sysringWrap, eaEnd, sizeof( SysringWrapSequence ), VJOB_IOBUFFER_DMATAG, 0, 0 );
#else
	//VjobSpuLog("WrapSequence(put=%x, signal=%x)\n", m_sysring.m_nPut, m_sysring.GetHead()->m_nCmd[3] );
	VjobDmaPut( &m_sysringWrap.m_tail, eaEnd, sizeof( m_sysringWrap.m_tail ), VJOB_IOBUFFER_DMATAG, 0, 0 );
	const SetLabelAlignedCommand_t * lsSetLabel = m_sysring.GetHead( m_sysringRo );
 	VjobDmaPut( lsSetLabel, m_sysring.EaPut(), sizeof( SetLabelAlignedCommand_t ), VJOB_IOBUFFER_DMATAG, 0, 0 );	
 	uint eaPutLabel = m_sysring.EaPut();
 	uint nSignal = lsSetLabel->m_cmd.m_nCmd[3];
	m_sysring.Put( sizeof( SetLabelAlignedCommand_t ) );
	OnSysringSingal( nSignal, eaPutLabel | 1 );
	m_nLastSignal = nSignal;
#endif
}


bool CSpuGcmSharedState::HasSysringFreeBytes( bool bWrap, uint nCmdBytesAligned )
{
	return bWrap ? m_sysring.CanWrapAndPut( nCmdBytesAligned + ( SPUGCM_USE_SET_REFERENCE_FOR_SYSRING_SIGNAL ? sizeof( SysringWrapSequence ) : sizeof( SetLabelAlignedCommand_t ) )) : m_sysring.CanPutNoWrap( nCmdBytesAligned );
}
 

CSpuGcmSharedState::WaitSysringResult_t CSpuGcmSharedState::WaitSysringFreeBytes( bool bWrap, uint nCmdBytesAligned )
{
	// do the following to allow some slack in SYSring
	//nCmdBytesAligned += 8*1024;
	//bWrap = bWrap || m_sysring.MustWrap( nCmdBytesAligned ) ;
	
	uint nSysringSpins = 0;
	// 0x10 won't hurt in case we forgot to add it for the signal commands..
	// +1 is a must because we have to take care to NEVER get into situation when put == get
	// but we can't do it here because bWrap must be consistent with the externally determined bWrap
	// however we know that wrap sequence will add 16 bytes in front of the buffer, 
	// and we have to wait before we wrap to account for the case when there's a slack in the end of the buffer
	// and RSX consumption of SYSring didn't wrap yet.
	while( !HasSysringFreeBytes( bWrap, nCmdBytesAligned ) )
	{
		UpdateSysringSignal( );
		++nSysringSpins;

		if( nSysringSpins > 1000000 )
		{
			// check that we aren't hanging: test for GET==PUT; something may be wrong 
			if( IsRsxFinished() )
			{
				UpdateSysringSignal( );
				Assert( HasSysringFreeBytes( bWrap, nCmdBytesAligned ) );// there's a bug in the lsring, we need to find it!
				// hard reset will not help because it'll throw off all jumps. We can fix it by walking and fixing up the command buffer, but hopefully won't need to.
				//if( !m_sysring.CanWrapAndPut( nCmdBytesAligned ) )
				//	m_sysring.HardReset();
				return SYSRING_HARD_RESET;
			}
		}
	}
	
	if( bWrap )
	{
		Assert( ( m_sysring.m_nPut ^ m_sysring.m_nEnd ) & m_sysring.ODD_BIT );
		Assert( ( m_sysring.m_nEnd & ~m_sysring.ODD_BIT ) > nCmdBytesAligned + 0x10 );
	}
	
	if( nSysringSpins > 1 )
		m_nSysringWaitSpins += nSysringSpins;
	return SYSRING_READY;
}