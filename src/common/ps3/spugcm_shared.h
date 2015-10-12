//========== Copyright © Valve Corporation, All rights reserved. ========
// THese declarations are shared between SPU and PPU
//
#ifndef SPU_GCM_SHARED_DECLARATIONS_HDR
#define SPU_GCM_SHARED_DECLARATIONS_HDR

#ifndef _PS3
#error "This file is PS/3 specific"
#endif

#include "cg/cg.h"
#include "ps3/spu_job_shared.h"
#include "vjobs/pcring.h"
#include "ps3/dxabstract_gcm_shared.h"
#include "ps3/ps3_gcm_config.h"
#include "ps3/ps3_gcm_shared.h"
#include "ps3/vjobchain4.h"
#include "ps3/rsx_spu_double_ring.h"
#include "ps3/vjobpool.h"
#include "vjobs/edgegeom_shared.h"
#include "vjobs/edgegeomparams_shared.h"



// this is the non-volatile version of CellGcmControl struct
/*
struct CellGcmControlMirror_t
{
	uint32 put;
	uint32 get;
	uint32 ref;
};
*/




inline uint32 SpuGcmDmaGetUint32( volatile uint32 * ea )
{
	return VjobDmaGetUint32( ( uint64_t )ea, DMATAG_SYNC, 0, 0 );
}



inline uint GetGcmMethodCount( uint nMethodHeader )
{
	return ( nMethodHeader >> CELL_GCM_COUNT_SHIFT ) & 0x7FF;
}


inline uint IsGcmMethodNonIncrementing( uint nMethodHeader )
{
	return nMethodHeader & 0x40000000;
}

inline uint IsGcmMethodCall( uint nMethodHeader )
{
	return ( nMethodHeader & 3 ) == 2;
}

inline uint IsGcmMethodJump( uint nMethodHeader )
{
	return ( nMethodHeader & 0xE0000000 ) == CELL_GCM_METHOD_FLAG_JUMP; //0x20000000;
}

inline uint IsGcmMethodRet( uint nMethodHeader )
{
	return nMethodHeader == CELL_GCM_RETURN();// 0x00020000
}


inline uint GetSafeGcmMethodCount( uint nMethodHeader )
{
	return IsGcmMethodCall( nMethodHeader ) || IsGcmMethodJump( nMethodHeader ) || IsGcmMethodRet( nMethodHeader ) ? 0 : GetGcmMethodCount( nMethodHeader );
}

struct ALIGN16 DxAbstractGcmStateBase_t
{
	float viewZ[2]; // near-far Z
	uint16 blends[2]; // src-dst blend
	struct
	{
		uint32 func;
		uint32 ref;
	} alphaFunc;
	struct
	{
		uint32 fail;
		uint32 dfail;
		uint32 dpass;
	} stencilOp;
	struct
	{
		uint32 func;
		uint32 ref;
		uint32 mask;
	} stencilFunc;
	struct
	{
		uint16 x, y, w, h, enabled;
	} scissor;
	struct
	{
		union F32U32Union_t
		{
			float f32;
			uint32 u32;
		}factor, units;
	} depthBias;
	uint32 userClipPlanesState;
	uint32 boardClipPlanesState;

	uint32 shaderVxConstants;
}
ALIGN16_POST;



struct SetVertexDataArrayCache_t
{
	union Data_t
	{
		vector int m_vi;
		struct Unpacked_t
		{
			uint32 m_uiLocalMemoryBuffer; // after adding the offset 

			uint32 m_nSize;
			uint32 m_nStride;
			uint32 m_nType;

			//IDirect3DVertexBuffer9 *m_vtxBuffer; // for debug only
			//uint32 m_nBaseVertexOffset; // debug only
		} m_unpacked;
	} m_data;

	SetVertexDataArrayCache_t(){}
	SetVertexDataArrayCache_t( D3DStreamDesc &dsd, D3DVERTEXELEMENT9_GCM::GcmDecl_t const &gcmvad, uint nBaseVertexIndex )
	{
		//m_vtxBuffer           = dsd.m_vtxBuffer;
		uint nBaseVertexOffset   = dsd.m_offset + ( nBaseVertexIndex * dsd.m_stride ) + gcmvad.m_offset;
		uint uiLocalMemoryBuffer = dsd.m_nLocalBufferOffset + nBaseVertexOffset;
		
		m_data.m_vi = ( vector int ) { uiLocalMemoryBuffer, gcmvad.m_datasize, gcmvad.m_datatype, dsd.m_stride };
		
		// 		m_stride              = dsd.m_stride;
		// 		m_size                = gcmvad.m_datasize;
		// 		m_type                = gcmvad.m_datatype;
	}
	
	uint GetLocalOffset()const { return m_data.m_unpacked.m_uiLocalMemoryBuffer; }
	
	bool IsNull()const { return vec_all_eq( m_data.m_vi, (vector int){0,0,0,0} ); }
	void SetNull(){ m_data.m_vi = ( vector int ){0,0,0,0}; }
	void Invalidate(){ m_data.m_vi = (vector int){-1,-1,-1,-1};}
	bool operator != ( const SetVertexDataArrayCache_t& that ) const { return !vec_all_eq( m_data.m_vi, that.m_data.m_vi ); }
	void operator = ( const SetVertexDataArrayCache_t& that ) { m_data.m_vi = that.m_data.m_vi ; }
};


struct ALIGN16 DxAbstractGcmState_t: public DxAbstractGcmStateBase_t
{
	D3DStreamDesc       ALIGN16 m_dxGcmVertexStreamSources[ D3D_MAX_STREAMS ] ALIGN16_POST;
	CPs3gcmTextureData_t        m_textures[D3D_MAX_TEXTURES];				// PS3 can set surfaces as textures too
	D3DSamplerDesc		 		m_samplers[D3D_MAX_SAMPLERS];					// set by SetSamplerState..

	float m_viewportScales[4];
	float m_viewportOffsets[4];
	uint16 m_viewportSize[4];
	uint32 m_nSetColorMask;

	enum GcmDirtyStateFlags_t
	{
		kDirtyBlendFactor		=	( 1 << 0 ),
		kDirtyAlphaFunc			=	( 1 << 1 ),
		kDirtyStencilOp			=	( 1 << 2 ),
		kDirtyStencilFunc		=	( 1 << 3 ),
		kDirtyScissor			=	( 1 << 4 ),
		kDirtyDepthBias			=	( 1 << 5 )
	};

	enum GcmDirtyCacheFlags_t
	{
		kDirtyVxConstants		=	( 1 << 8 ),
		kDirtyClipPlanes		=	( 1 << 9 ),
		kDirtyVxShader			=	( 1 << 10 ),
		kDirtyPxShader			=	( 1 << 11 ),
		kDirtyPxConstants		=	( 1 << 12 ),

		kDirtyVxCache           =   ( 1 << 13 ),
		kDirtyTxCache           =   ( 1 << 15 )
		//kDirtyResetSurfaceToKnownDefaultState   =  ( 1 << 14 )
	};

	// intercepted vertex shader constants, used to prime EdgeGeom
	float m_matViewProjection[16];
	float m_matModel[12];
	
	void UpdateVtxBufferOffset( IDirect3DVertexBuffer9 * vtxBuffer, uint nLocalBufferOffset )
	{
		for( uint i = 0; i < D3D_MAX_STREAMS; ++i )
		{
			if( m_dxGcmVertexStreamSources[i].m_vtxBuffer == vtxBuffer )
			{
				m_dxGcmVertexStreamSources[i].m_nLocalBufferOffset = nLocalBufferOffset; // new local buffer offset
			}
		}
	}

	enum GcmRenderStateFlags_t
	{
		kGcmRenderStateCullEnabled			=		( 1 << 0 ),		// 1 = Face culling enabled; 0 = disabled
		kGcmRenderStateFrontFaceCCW			=		( 1 << 1 ),		// If face culling enabled then: 1 = GCM front face CCW; 0 = CW
	};

	uint16 m_uiGcmRenderStateFlags;

	// the last cellGcmSetSurface() surface width and height
	uint16 m_nSurfaceWidth;
	uint16 m_nSurfaceHeight;	

	// dirty mask for operations that can be batched up
	uint16 dirtyStatesMask;
	uint16 dirtyCachesMask;
	uint16 dirtySamplersMask;
	//uint16 boundVertexDataArray; // initially, default value is 0 because initially, all vertex data arrays are unbound by default

	uint8 m_nSetDepthMask; // could (and should) be 1 bit, but SPU compiler has a bug dealing with bitfields
	uint8 m_nReserved;

} ALIGN16_POST;









// PPU (Fake) Ring Cmd Buffer: Pcbring
// System (RSX) Cmd Buffer: Sysring

// NOTE: this sequence relies on the following behavior.
// RSX prefetches command buffer in 128-byte cache lines, and does not invalidate it until it sees a jump/call/ret command
// this means that even if RSX executes SetRef commands , stalls, and SPU will overwrite JumpToBegin with something else,
// RSX will not flush the cache line and will execute JumpToBegin anyway.
// However, if this were to be more than 16-byte command sequence, it's possible that JumpToBegin ended up on a separte cache line
// from SetReference command. In this case, it is concievable (although exceptionally improbable) that JumpToBegin may be overwritten
// before RSX reads it and has a chance to execute.

struct ALIGN16 SysringWrapSequence
{
#if SPUGCM_USE_SET_REFERENCE_FOR_SYSRING_SIGNAL
	uint32 m_nSetRef[2];
	uint32 m_nJumpToBegin;
	uint32 m_nNop;
#else
	struct ALIGN16 Tail_t
	{
		uint32 m_nJumpToBegin;
		uint32 m_nNops[3];
	}ALIGN16_POST;
	Tail_t m_tail;
#endif
}
ALIGN16_POST;



struct SpuSetVertexShader_t
{
	uint32 m_nVertexShaderCmdBufferWords; // 16-byte aligned size of cmd buffer containing vertex shader load code
	uint32 * m_eaVertexShaderCmdBuffer; // 16-byte aligned cmd buffer that loads the ertex shader
	uint32 m_nVertexShaderAttributeOutputMask; // the mask of useful attributes that vertex program passes to fragment program
	uint32 m_nVertexShaderAttributeInputMask;
	
	void Reset()
	{
		m_nVertexShaderCmdBufferWords      = 0;
		m_eaVertexShaderCmdBuffer          = NULL;
		m_nVertexShaderAttributeOutputMask = 0;
		m_nVertexShaderAttributeInputMask  = 0;
	}
};


// this is used to avoid setting the same state multiple times on SPU
struct ALIGN16 SpuCachedRenderState_t
{
	SetVertexDataArrayCache_t m_cacheSetVertexDataArray[ D3D_MAX_STREAMS ];

	uint32 m_nDisabledSamplers;
	uint32 m_nSetTransformBranchBits; // the bits that were set by previous commands (to avoid setting them again)
} ALIGN16_POST;


#define SPU_GCM_DEBUG_TRACE 0


#if SPU_GCM_DEBUG_TRACE
struct ALIGN16 SpuGcmDebugTrace_t
{
	uint32 m_nSignal;
	uint32 m_nCode;
	uint32 m_nPut, m_nEnd;
}ALIGN16_POST;
#endif


struct BeginFrameRecord_t
{
	uint32 *m_eaBegin, *m_eaEnd;
};

struct ALIGN16 ZPassSavedState_t
{
	DxAbstractGcmState_t m_dxGcmState;
} ALIGN16_POST;


// the state saved for deferred queue execution
struct ALIGN16 DeferredState_t
{
	fltx4 m_vertexShaderConsts[128];
	fltx4 m_fragmentProgramConsts[MAX_FPCP_VIRTUAL_CONST_COUNT];
};


// this gets changed by SPU jobs (and transferred back to main memory )
// everything that's not, must go to the main class
class ALIGN16 CSpuGcmSharedState_Mutable
{
public:
	SysFifo m_sysring;
	
	uintp m_eaLastJobThatUpdatedMe;

	// uint32 m_nLastFreePpuGcmCmdBufferSegment; // this buffer, and all buffers before it (starting at the buffer in use)
	uint32 m_nPcbringEnd;

	// how many times did we spin-wait for the Sysring end?
	uint32 m_nSysringWaitSpins, m_nSysringPuts;

	uint32 m_nSpuDrawGet[4]; // we really only need [2] elements; the others [2..3] are for convenience only and are write-only

	uint m_nFpcPatchCounterOfLastSyncJob, m_nFpcPatchCounter, m_nFpcpStartRangesAfterLastSync;

	uint32 m_nLastSignal;

	PixelShader9Data_t *m_eaPixelShader;
	uint32 m_nDebugLastSeenGet;
	uint32 m_nSysringWrapCounter;	// debug/profile variable
	
	DxAbstractGcmState_t m_dxGcmState;
	VjobChain4 m_fpcpJobChain;
	VjobChain4 m_edgeJobChain;
	SpuCachedRenderState_t m_cachedRenderState;
	VjobPool<job_edgegeom::JobDescriptor_t> m_jobPoolEdgeGeom;
	RsxSpuDoubleRing m_fpcpRing;
	SpuSetVertexShader_t m_vertexShaderData;
	CEdgeGeomFeeder m_edgeGeomFeeder;
	
	BeginFrameRecord_t m_pastFrames[4];
	uint m_nPastFrame;

	ZPassSavedState_t * m_eaZPassSavedState;
	
	uint m_nLastRsxInterruptValue;
	
	CBitArray<CELL_GCM_VTXPRG_MAX_CONST> m_changedVertexConstants;

	// these masks collect things that were changed during Z pre-pass
	uint16 m_changedStatesMask;
	uint16 m_changedCachesMask;
	uint16 m_changedSamplersMask;

	enum EnumConst_t { LAYER_ZPASS = 1, LAYER_RENDER = 2, LAYER_RENDER_AND_Z = 3 };

	// the bit(s) corresponding to the draw pass/layer currently being rendered (1->render, 2->z prepass)
	uint8 m_nDrawLayerBits;      
	
	// if a bit is set, it means we need to render in this layer.
	// if( ( m_nDrawLayerBits & m_nDrawPassPredicates ) != 0 ) Draw()
	uint8 m_nDrawLayerPredicates;
	
	uint8 IsLayerRender()const{return m_nDrawLayerBits & LAYER_RENDER;}
	uint8 IsLayerZPass()const{return m_nDrawLayerBits & LAYER_ZPASS;}
	uint8 IsLayerPredEnabled()const{return m_nDrawLayerBits & m_nDrawLayerPredicates;}
	
	
	void PutMeBackToMainMemory( uintp eaSharedState, uint nDmaTag )
	{
		const uint nCacheLineSize = 128;
		// m_eaLastJobThatUpdatedMe is used to sync PPU with SPU, so it must always be in the first cache line
		Assert( ( uintp( &m_eaLastJobThatUpdatedMe ) ^ uintp( this ) ) < nCacheLineSize );

		// put the rest of the structure back, then the first cache line
		VjobDmaPutf( ( void* )( uintp( this ) + nCacheLineSize ), eaSharedState + nCacheLineSize, sizeof( CSpuGcmSharedState_Mutable ) - nCacheLineSize, nDmaTag, 0, 0 );
		VjobDmaPutf( this, eaSharedState, nCacheLineSize, nDmaTag, 0, 0 ); 
	}
	
	
	#if SPU_GCM_DEBUG_TRACE
	enum { DEBUG_BUFFER_COUNT = 0x100 };
	SpuGcmDebugTrace_t* m_eaDebugTraceBuffer;
	uint32 m_nDebugTraceBufferNext;
	bool IsLastLabelInEaRange( uint eaBegin, uint eaEnd )
	{
		if( m_nLastSignal != m_sysring.GetInvalidSignal() )
		{
			uint eaLastLabelEnd = m_sysring.PutToEa( m_nLastSignal );
			return eaBegin < eaLastLabelEnd && eaLastLabelEnd - 16 < eaEnd;
		}
		else
			return false;
	}
	#endif
	void OnSysringSingal( uint nSignal, uint nCode );
	void OnBeginFrame( uint32 * eaBegin )
	{
		// see libgcm-Overview_e.pdf 5.3 Resetting the RSX™ Context for the initial values after frame flip
	
		// redundant: will lead to redundant disabling of all samplers at the beginning of the frame, even though they're disabled anyway after flip
		m_cachedRenderState.m_nDisabledSamplers       = 0; 
		
		for( uint i = 0; i < D3D_MAX_STREAMS; ++i )
			m_cachedRenderState.m_cacheSetVertexDataArray[i].SetNull();
		
		m_nPastFrame = ( m_nPastFrame + 1 ) % ARRAYSIZE( m_pastFrames );
		m_pastFrames[m_nPastFrame].m_eaBegin = m_pastFrames[m_nPastFrame].m_eaEnd = eaBegin;
		
		m_cachedRenderState.m_nSetTransformBranchBits = 0;
		// specifying -1 here would effectively invalidate cache; we can also specify 01010101h because that's what this value is after the start of the frame
		m_dxGcmState.m_nSetColorMask = 0xFFFFFFFF;//CELL_GCM_COLOR_MASK_A|CELL_GCM_COLOR_MASK_R|CELL_GCM_COLOR_MASK_G|CELL_GCM_COLOR_MASK_B;
		m_dxGcmState.m_nSetDepthMask = 1; // CELL_GCM_TRUE
		
		m_changedVertexConstants.Clear();
	}
	void OnEndFrame( uint32 * eaEnd )
	{
		m_pastFrames[m_nPastFrame].m_eaEnd = eaEnd;
	}
	
	const BeginFrameRecord_t & GetPastFrame( uint nFrame )const
	{
		return m_pastFrames[ ( m_nPastFrame - nFrame ) % ARRAYSIZE( m_pastFrames )];
	}
	
	uint GetCmdBufferSize()const // UNRELIABLE: PLEASE USE FOR DEBUGGING ONLY
	{
		return m_sysring.m_nSize + 0x1000;
	}
	
	#ifndef SPU
	bool CanReplayPastFrames( uint nReplayFrames, uint nSlack = 0x20 )const
	{
		for( uint nFrame = 0 ; nFrame < nReplayFrames; ++nFrame )
		{
			const BeginFrameRecord_t & pastFrame = GetPastFrame( nFrame );
			if( pastFrame.m_eaBegin[0] | pastFrame.m_eaBegin[1] | pastFrame.m_eaBegin[2] | pastFrame.m_eaBegin[3] )
				return false;
			if( pastFrame.m_eaEnd[0] | pastFrame.m_eaEnd[1] | pastFrame.m_eaEnd[2] | pastFrame.m_eaEnd[3] )
				return false;
		}
		// didn't find any frame that we can't replay
		return true;
	}
	#endif
	
	void ValidateLastLabel()
	{
	#ifdef _DEBUG
		if( m_nLastSignal != m_sysring.GetInvalidSignal() )
		{
			uint eaLastLabelEnd = m_sysring.PutToEa( m_nLastSignal );
			bool afterEnd = ( m_nLastSignal & ~m_sysring.ODD_BIT ) >= ( m_sysring.m_nEnd & ~m_sysring.ODD_BIT );
			bool beforePut = ( m_nLastSignal & ~m_sysring.ODD_BIT ) <= ( m_sysring.m_nPut & ~m_sysring.ODD_BIT );
			if( ( ( m_sysring.m_nEnd ^ m_sysring.m_nPut ) & m_sysring.ODD_BIT ) ? afterEnd && beforePut : afterEnd || beforePut )
			{
				VjobWaitTagStatusAll( 1 << VJOB_IOBUFFER_DMATAG );
				Assert( VjobDmaGetUint32( eaLastLabelEnd - 4, VJOB_IOBUFFER_DMATAG, 0, 0 ) == m_nLastSignal );
			}
		}
	#endif
	}
	
};



class ALIGN128 CSpuGcmSharedState: public CSpuGcmSharedState_Mutable
{
public:
	//enum { NUM_SYSTEM_SEGMENTS = 4 }; // number of segments in system command buffer
	// 	uint32 * m_pEaSystemCommandBuffer; // the start of command buffer (that RSX actually reads)
	// 	uint32 m_nSysringSegmentWords;  // must be 4-word-aligned
	// 	uint16 m_nSysringPut, m_nSysringEnd;
	PcRingRo_t m_sysringRo;
	CellSpursJobHeader m_jobFpcPatch2; // use this to spawn job_fpcpatch2 from other spugcm jobs
	CellSpursJobHeader m_jobEdgeGeom;

	job_fpcpatch::FpcPatchState_t * m_eaFpcpSharedState;
	CEdgeGeomRing * m_eaEdgeGeomRing;
	
	uint32 m_nFpcpBufferMask;

	SysringWrapSequence m_sysringWrap; // must be 16-byte aligned!
	
	uint32 m_nSysringSegmentSizeLog2; // NOTE: GCM callback reservation count must NEVER exceed the Sysring segment size, or deadlocks are possible

	uint32 m_nPcbringSize;

	uint32 m_nIoOffsetDelta; // add this to EA to get IO Local Offset
	
	// the EA of label that RSX is writing time to time to signal that RSX has completed the read of a piece of (sysring) cmd buffer and it's ok to reuse it already
	//uint32 *m_pEaSysringEndLabel;

	CellGcmControl * m_eaGcmControlRegister;
	uint32 * m_eaSysringLabel;
	uint32 m_eaLocalBaseAddress	;
	uint32 m_nDebuggerBreakMask;
	uint32 * m_eaDebugLabel[3];
	uint32 m_nDebuggerRunMask;
	uint32 m_nDrawIndexedPrimitives;

	uint32 m_nIoLocalOffsetEmptyFragmentProgramSetupRoutine;

	uint32 m_nBackBufferWidth, m_nBackBufferHeight;
	D3DPRESENT_PARAMETERS_SHARED m_presentationParameters;
	uint16 m_nRenderSize[2];	// with & height of the render buffer
	const CPs3gcmTextureLayout::Format_t *m_eaPs3texFormats;
	fltx4 *m_eaVertexProgramConstants;
	
	bool m_enableStallWarnings;

public:
	uint32  PrepareCmdBufferWithSignal( uint32 * pBegin, uint32 * pEnd );
	uint32* PutCmdBufferWithSignal( uint32 * pBegin, uint32 * pEnd, uint nDmaTag );
	uint32* PutCmdBuffer( uint32 * pBegin, uint32 * pEnd, uint nDmaTag );
	//uint32* ProcessLsBuffer( uint32 * pBegin, uint32 * pEnd, uint nDmaTag );
	uint32* PutLsBuffer( uint32 * pBegin, uint32 * pEnd );
	uint32* PutCmdBufferSmart( uint32 * pBegin, uint32 * pEnd, uint nDmaTag );
	void WrapSequence( );
	uint SetRsxPutFenceToEa( vector unsigned int * lsTemp, uint eaPut, uint nDmaTag );
	void SetRsxPut( vector unsigned int * lsTemp );
	void SysringFinish();
	bool HasSysringFreeBytes( bool bWrap, uint nCmdBytesAligned );
	void Validate();
	
	enum WaitSysringResult_t
	{
		SYSRING_READY,
		SYSRING_HARD_RESET
	};

	WaitSysringResult_t WaitSysringFreeBytes( bool bWrap, uint nCmdBytesAligned );

	inline void UpdateSysringSignal(  )
	{
		uint nSignal = SpuGcmDmaGetUint32( SPUGCM_USE_SET_REFERENCE_FOR_SYSRING_SIGNAL ? &m_eaGcmControlRegister->ref : m_eaSysringLabel );
		//if( nSignal != m_sysring.m_nEnd ) VjobSpuLog("NotifySignal %x->%x\n", m_sysring.m_nEnd, nSignal );

		if( m_sysring.IsSignalDifferent( nSignal ) )
		{
			OnSysringSingal( nSignal, 0xFFFFFFFF );
		}
		
		m_sysring.NotifySignal( nSignal );
	}
	inline bool IsRsxFinished()
	{
		uint nGet = SpuGcmDmaGetUint32( &m_eaGcmControlRegister->get );
		m_nDebugLastSeenGet = nGet;
		if( SPUGCM_ENABLE_NOTIFY_RSX_GET )
			return m_sysring.NotifyRsxGet( nGet - SYSTEM_CMD_BUFFER_RESERVED_AREA );
		else
			return m_sysring.IsRsxFinished( nGet - SYSTEM_CMD_BUFFER_RESERVED_AREA );
	}
	
	enum ConstEnum_t
	{
		SYSWRAP_HEAD_SIZE = sizeof( SetLabelAlignedCommand_t )
	};

}
ALIGN128_POST;



inline void CSpuGcmSharedState_Mutable::OnSysringSingal( uint nSignal, uint nCode )
{
#if SPU_GCM_DEBUG_TRACE
	SpuGcmDebugTrace_t debugTrace;
	debugTrace.m_nPut    = m_sysring.m_nPut;
	debugTrace.m_nEnd    = m_sysring.m_nEnd;
	debugTrace.m_nSignal = nSignal;
	debugTrace.m_nCode   = nCode;
	VjobDmaPut( &debugTrace, uintp( m_eaDebugTraceBuffer + ( m_nDebugTraceBufferNext & ( DEBUG_BUFFER_COUNT - 1 ) ) ), sizeof( debugTrace ), DMATAG_SYNC, 0, 0 );
	VjobWaitTagStatusAll( 1 << DMATAG_SYNC );
	m_nDebugTraceBufferNext++;
#endif
}


extern CSpuGcmSharedState * g_lsSharedState ;


#endif