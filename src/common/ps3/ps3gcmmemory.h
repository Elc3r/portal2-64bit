//========== Copyright © 2010, Valve Corporation, All rights reserved. ========
// Structures for allocating RSX local and IO main memory. 
// This header is split off of ps3gcmstate to simplify mutual dependencies
// between global SpuGcm and global GcmState
//
#ifndef PS3_COMMON_GCM_MEMORY_2_HDR
#define PS3_COMMON_GCM_MEMORY_2_HDR
//////////////////////////////////////////////////////////////////////////

#include "shaderapi/gpumemorystats.h"
#include "ps3/ps3_gcm_config.h"

//////////////////////////////////////////////////////////////////////////
//
// GCM global state and m_display
//

enum CPs3gcmAllocationPool_t
{
	kGcmAllocPoolDefault,
	kGcmAllocPoolDynamicNewPath,
	kGcmAllocPoolDynamic,
	kGcmAllocPoolTiledColorFB,		// Frame-buffer tiled color memory (should be first preset tiled region)
	kGcmAllocPoolTiledColorFBQ,		// Quarter-frame-buffer tiled color memory
	kGcmAllocPoolTiledColor512,		// 512x512 tiled color memory
	kGcmAllocPoolTiledColorMisc,	// Last tiled color region
	kGcmAllocPoolTiledD24S8,
	kGcmAllocPoolMainMemory,		// Pool in the main RSX-mapped IO memory
	kGcmAllocPoolMallocMemory,		// Pool in malloc-backed non-RSX-mapped memory
	kGcmAllocPoolCount
};

#define PS3GCMALLOCATIONPOOL( uType ) ( (CPs3gcmAllocationPool_t)( ( ((uint32)(uType)) >> 28 ) & 0xF ) )
#define PS3GCMALLOCATIONALIGN( uType ) ( ((uint32)(uType)) & 0xFFFFFF )
#define PS3GCMALLOCATIONTYPE( uAlign, ePool, iType ) (((uint32)(uAlign))&0xFFFFFF) | ( (((uint32)(iType))&0xF) << 24 ) | ( (((uint32)(ePool))&0xF) << 28 )

#define PS3GCM_VBIB_IN_IO_MEMORY 0


enum CPs3gcmAllocationType_t
{
	// Default pool
	kAllocPs3gcmTextureData =			PS3GCMALLOCATIONTYPE( 128,		kGcmAllocPoolDefault,		1 ),
	kAllocPs3GcmVertexBuffer =			PS3GCMALLOCATIONTYPE( 2,		PS3GCM_VBIB_IN_IO_MEMORY ? kGcmAllocPoolMainMemory : kGcmAllocPoolDefault,		2 ),  // #
	kAllocPs3GcmIndexBuffer =			PS3GCMALLOCATIONTYPE( 2,		PS3GCM_VBIB_IN_IO_MEMORY ? kGcmAllocPoolMainMemory : kGcmAllocPoolDefault,		3 ),  // #
	kAllocPs3GcmShader =				PS3GCMALLOCATIONTYPE( 128,		kGcmAllocPoolDefault,		4 ), // even though shaders MAY be aligned on 64-byte boundary, it's easier to implement synchronization with 128-byte aligned shaders
	kAllocPs3GcmEdgeGeomBuffer =		PS3GCMALLOCATIONTYPE( 128,		kGcmAllocPoolDefault,		5 ),

	// Dynamic pool
	kAllocPs3GcmVertexBufferDynamic =	PS3GCMALLOCATIONTYPE( 2,		PS3GCM_VBIB_IN_IO_MEMORY ? kGcmAllocPoolMainMemory : kGcmAllocPoolDynamic,		PS3GCM_VBIB_IN_IO_MEMORY ? 4 : 1 ),  // #
	kAllocPs3GcmIndexBufferDynamic =	PS3GCMALLOCATIONTYPE( 2,		PS3GCM_VBIB_IN_IO_MEMORY ? kGcmAllocPoolMainMemory : kGcmAllocPoolDynamic,		PS3GCM_VBIB_IN_IO_MEMORY ? 5 : 2 ),  // #
	kAllocPs3GcmDynamicBufferPool =		PS3GCMALLOCATIONTYPE( 2,		PS3GCM_VBIB_IN_IO_MEMORY ? kGcmAllocPoolMainMemory : kGcmAllocPoolDynamicNewPath, PS3GCM_VBIB_IN_IO_MEMORY ? 6 : 1 ),// #

	// Malloc memory pool
	kAllocPs3GcmVertexBufferDma =		PS3GCMALLOCATIONTYPE( 16,		kGcmAllocPoolMallocMemory,	1 ),
	kAllocPs3GcmIndexBufferDma =		PS3GCMALLOCATIONTYPE( 16,		kGcmAllocPoolMallocMemory,	2 ),

	// Tiled pools
	kAllocPs3gcmColorBufferFB =			PS3GCMALLOCATIONTYPE( 64,		kGcmAllocPoolTiledColorFB,	1 ),
	kAllocPs3gcmColorBufferFBQ =		PS3GCMALLOCATIONTYPE( 64,		kGcmAllocPoolTiledColorFBQ,	1 ),
	kAllocPs3gcmColorBuffer512 =		PS3GCMALLOCATIONTYPE( 64,		kGcmAllocPoolTiledColor512,	1 ),
	kAllocPs3gcmColorBufferMisc =		PS3GCMALLOCATIONTYPE( 64*1024,	kGcmAllocPoolTiledColorMisc,1 ),
	kAllocPs3gcmDepthBuffer =			PS3GCMALLOCATIONTYPE( 64*1024,	kGcmAllocPoolTiledD24S8,	1 ),
};
struct CPs3gcmLocalMemoryBlockSystemGlobal;
#define  CPs3gcmLocalMemoryBlock_DEFINED
struct CPs3gcmLocalMemoryBlock
{
public:
	CPs3gcmLocalMemoryBlock() {}

#ifndef _CERT
#define GCMLOCALMEMORYBLOCKDEBUG
	uint64 m_dbgGuardCookie;			// Debug cookie used to guard when calling code let block go out of scope without freeing it
#endif

protected:
	uint32 m_nLocalMemoryOffset;		// Offset in RSX local memory
	uint32 m_uiSize;					// Actual allocation size, might be larger than requested allocation size
	CPs3gcmAllocationType_t m_uType;	// Allocation type with required alignment
	uint32 m_uiIndex;					// Index of the allocation in allocation tracking system

	void Alloc();						// Internal implementation of Local Memory Allocator

	// Prevent copying (since patch-back mechanism needs to access the allocated blocks)
	CPs3gcmLocalMemoryBlock( CPs3gcmLocalMemoryBlock const &x ) { V_memcpy( this, &x, sizeof( CPs3gcmLocalMemoryBlock ) ); }
	CPs3gcmLocalMemoryBlock& operator =( CPs3gcmLocalMemoryBlock const &x ) { V_memcpy( this, &x, sizeof( CPs3gcmLocalMemoryBlock ) ); return *this; }

public:
	inline void Assign( CPs3gcmLocalMemoryBlockSystemGlobal const &x ) { V_memcpy( this, &x, sizeof( CPs3gcmLocalMemoryBlock ) ); }
	inline void Alloc( CPs3gcmAllocationType_t uType, uint32 uiSize ) { m_uType = uType; m_uiSize = uiSize; Alloc(); }
	inline void AttachToExternalMemory( CPs3gcmAllocationType_t uType, uint32 nOffset, uint32 uiSize ) { m_uType = uType; m_uiSize = uiSize; m_nLocalMemoryOffset = nOffset; m_uiIndex = ~0; }
	void Free();
	void FreeAndAllocNew() { Free(); Alloc(); }

	inline uint32 Offset() const { return m_nLocalMemoryOffset; }
	inline uint32 Size() const { return m_uiSize; }
	inline bool IsLocalMemory() const { return PS3GCMALLOCATIONPOOL( m_uType ) < kGcmAllocPoolMainMemory; }
	inline bool IsRsxMappedMemory() const { return PS3GCMALLOCATIONPOOL( m_uType ) < kGcmAllocPoolMallocMemory; }
	inline uint8 GcmMemoryLocation() const { return IsLocalMemory() ? CELL_GCM_LOCATION_LOCAL : CELL_GCM_LOCATION_MAIN; }
	#ifndef SPU
	char * DataInLocalMemory() const;
	char * DataInMainMemory() const;
	char * DataInMallocMemory() const;
	char * DataInAnyMemory() const;
	#endif

	// Tiled memory access
	uint32 TiledMemoryTagAreaBase() const;
	uint32 TiledMemoryIndex() const;

	// Zcull memory access
	uint32 ZcullMemoryIndex() const;
	uint32 ZcullMemoryStart() const;
};
struct CPs3gcmLocalMemoryBlockSystemGlobal : public CPs3gcmLocalMemoryBlock
{
public:
	CPs3gcmLocalMemoryBlockSystemGlobal() {}

private:
	// Prevent copying (since patch-back mechanism needs to access the allocated blocks)
	CPs3gcmLocalMemoryBlockSystemGlobal( CPs3gcmLocalMemoryBlock const &x );
	CPs3gcmLocalMemoryBlockSystemGlobal& operator =( CPs3gcmLocalMemoryBlockSystemGlobal const &x );
};

struct CPs3gcmDisplay
{
	uint32 surfaceFlipIdx;	// which scanout color buffer will be presented with flip
	enum EnumConst_t { SURFACE_COUNT = 3 };
	CPs3gcmLocalMemoryBlockSystemGlobal surfaceColor[SURFACE_COUNT];	// scanout color buffers for double-buffering (need one more to avoid overwriting old buffer)
	CPs3gcmLocalMemoryBlockSystemGlobal surfaceDepth;	// depth buffer
	
	void Flip()
	{
		surfaceFlipIdx = NextSurfaceIndex();
	}
	
	uint NextSurfaceIndex( int nFrame = 1 )const
	{
		return ( surfaceFlipIdx + nFrame ) % SURFACE_COUNT;
	}

	uint PrevSurfaceIndex( int nFrame )const
	{
		int nResult = int( surfaceFlipIdx + 1000000 * SURFACE_COUNT - nFrame ) % int( SURFACE_COUNT );
		Assert( uint( nResult ) < SURFACE_COUNT ); // if this is negative, it means we did ( ( something ) mod 2 ) mod 3, which makes no sense in this context
		return uint( nResult );
	}
};





#endif