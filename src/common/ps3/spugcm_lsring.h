//========== Copyright © Valve Corporation, All rights reserved. ========
// Local Store Ring, used to pass data to command buffer in IO mapped memory
// and kick processing there
//
#ifndef PS3_SPUGCM_LSRING_HDR
#define PS3_SPUGCM_LSRING_HDR

#include "ps3/spugcm_shared.h"
#include "vjobs/pcring.h"

// Lsring is the Local Store Ring, the GCM command buffer 
// configured as a ring buffer in local store. Lsring streams
// commands to the Sysring. Sysring is the cmd buffer 
// in IO mapped memory that RSX front end directly reads from.

class SpuGcmLsring: public CellGcmContextData
{
protected:
	uint32 *m_pLsring;
	// the begin in EA (in sysring)
	uint32 m_eaLsringBeginInSysring; 
	bool m_nWaitDmaBeforeFlush; // if we transfer something from main memory to LSring, we ought to wait for that transfer to complete before transferring
	bool m_wraps;	
	bool m_hasJts; // the lsring has JTS, do not attempt to force-wait for RSX
public:
	static uint GetDmaTag(){ return VJOB_IOBUFFER_DMATAG ; } // it's using the DMA tag through g_lsSharedState->PutLsBuffer()
		
	void Init( void * pLsring, uint nPrecreatedCmdBytes );
	int32_t Flush( uint nMinReserveCommands = 0 );
	void Reserve( uint nCount );

	uint LsToLocalOffset( uint32 * lsCommand );
	uint LsToEa( uint32 * lsCommand );
	uint32 * EaToLs( uint32 eaCommand );
	uint EaToLocalOffset( uint eaCommand ); 
	
	void ClearJtsDeadlockGuard() { m_hasJts = false; }
	uint AppendJts(); // returns eaJTS 
	uint AppendAlignedJts( uint nReserveWords ); // returns eaJTS 
	void WaitDmaBeforeFlush( uint nTag ) { m_nWaitDmaBeforeFlush |=  1 << nTag ; }
public:
	enum { LSRING_SLACK = SPUGCM_SIZEOF_SYSRING_ENDOFSEGMENT_SIGNAL_COMMAND + 0x40 };
	uint32 *GetLsringEnd(){ return AddBytes( m_pLsring, SPUGCM_LSRING_SIZE - LSRING_SLACK ); }
	void FinishAfterDma( vector unsigned int *lsTemp );
	
	#if 0
	uint m_nDebugMarkers;
	uint m_arrDebugMarkers[0x40];
	void InitDebugMarkers()
	{
		m_nDebugMarkers = 0;
		V_memset( m_arrDebugMarkers, 0, sizeof( m_arrDebugMarkers ) );
	}
	void DebugWord( uint nWord ) { m_arrDebugMarkers[ ( m_nDebugMarkers++ ) & ( ARRAYSIZE( m_arrDebugMarkers ) - 1 ) ] = nWord ; }
	void DebugMarker( uint nMark ){ DebugWord( ( nMark << 24 ) | LsToLocalOffset( this->current ) ); }
	#else
	void InitDebugMarkers(){}
	void DebugWord( uint nWord ) { }
	void DebugMarker( uint nMark ){ }
	#endif
	
protected:
	void WaitSysring( bool bWrap );
	void PutLsBuffer( );
	void ExtendLsringSegment( uint nLsringSegmentSize );
	void RestartLsringSegment( uint nMinReserveBytes );

	int32_t NewCallback( uint nCount );
	static int32_t CallbackDelegatorNew( struct CellGcmContextData *pContext, uint32_t nCount );
	
	static int32_t CallbackDelegatorNoWrap( struct CellGcmContextData *pContext, uint32_t nCount );
	static int32_t CallbackDelegatorMustWrap( struct CellGcmContextData *pContext, uint32_t nCount );
	int32_t CallbackNoWrap( struct CellGcmContextData *pContext, uint32_t nCount );
	int32_t CallbackMustWrap( struct CellGcmContextData *pContext, uint32_t nCount );
};





inline uint SpuGcmLsring::LsToLocalOffset( uint32 * lsCommand )
{
	return EaToLocalOffset( LsToEa( lsCommand ) );
}

inline uint SpuGcmLsring::LsToEa( uint32 * lsCommand )
{
	Assert( lsCommand >= this->begin && lsCommand < this->end );
	return m_eaLsringBeginInSysring + uintp( lsCommand ) - uintp( this->begin );
}

inline uint32 * SpuGcmLsring::EaToLs( uint32 eaCommand )
{
	uint32 * lsCommand = ( uint32* ) ( eaCommand - m_eaLsringBeginInSysring + uintp( this->begin ) );
	Assert( lsCommand >= this->begin && lsCommand < this->end );
	return lsCommand;
}


inline uint SpuGcmLsring::EaToLocalOffset( uint eaCommand )
{
	Assert( EaToLs( eaCommand ) >= this->begin && EaToLs( eaCommand ) < this->end );
	return eaCommand + g_lsSharedState->m_nIoOffsetDelta;
}


extern uint g_nLsringMaxSegmentBytes; // this is for debugging only

extern SpuGcmLsring g_gcmCtx;
#define GCM_FUNC( GCM_FUNCTION, ...) GCM_FUNCTION ## Inline( &g_gcmCtx, ##__VA_ARGS__ )
#define GCM_FUNC_NOINLINE( GCM_FUNCTION, ...) GCM_FUNCTION( &g_gcmCtx, ##__VA_ARGS__ )
#define GCM_CTX_RESERVE( COUNT ) do{ g_gcmCtx.Reserve( COUNT ); }while(0)



inline int32_t SpuGcmLsring::Flush( uint nCount )
{
	// only flush when there's overflow or when there's any data to flush
	if( this->current + nCount > this->end || this->begin != this->current )
	{
		NewCallback( nCount );
	}

	return CELL_OK;
}

inline void SpuGcmLsring::Reserve( uint nCount )
{
	if( this->current + nCount > this->end )
	{
		Flush( nCount );
	}
}

#endif