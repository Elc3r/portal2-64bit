//========= Copyright (c) 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Memory allocation!
//
// $NoKeywords: $
//=============================================================================//

#include "pch_tier0.h"
#include "tier0/dbg.h"
#include "tier0/memalloc.h"
#include "memstd.h"

#if !defined(NO_MALLOC_OVERRIDE)

#if defined( _WIN32 )

#ifdef _WIN64
// Set the new-style define that indicates a a 64-bit Windows PC
#define PLATFORM_WINDOWS_PC64 1
LONGLONG
FORCEINLINE
InterlockedExchangeAdd64(
						 __inout LONGLONG volatile *Addend,
						 __in    LONGLONG Value
						 );
#else
// Set the new-style define that indicates a a 32-bit Windows PC
#define PLATFORM_WINDOWS_PC32 1
#endif

// Support for CHeapMemAlloc for easy switching to using the process heap.

const size_t MEMALLOC_MAX_AUTO_ALIGN = 16;

//-----------------------------------------------------------------------------
// IMemAlloc must guarantee 16-byte alignment for 16n-byte allocations, so we just
// force 16-byte alignment under win32 (the win64 system heap already 16-byte aligns).
// TODO: this padding negates some of the buffer-overrun protection provided by pageheap, so...
//       we should fill padding bytes with a known pattern which is checked in realloc/free
ASSERT_INVARIANT( MEMALLOC_MAX_AUTO_ALIGN == 16 );
#ifdef PLATFORM_WINDOWS_PC32
#define FORCED_ALIGNMENT 16
#else
#define FORCED_ALIGNMENT 0
#endif


// Round a size up to a multiple of 4 KB to aid in calculating how much
// memory is required if full pageheap is enabled.
static size_t RoundUpToPage( size_t nSize )
{
	nSize += 0xFFF;
	nSize &= ~0xFFF;
	return nSize;
}

static void InterlockedAddSizeT( size_t volatile *Addend, size_t Value )
{
#ifdef PLATFORM_WINDOWS_PC32
// Convenience function to deal with the necessary type-casting
	InterlockedExchangeAdd( ( LONG* )Addend, LONG( Value ) );
#else
	InterlockedExchangeAdd64( ( LONGLONG* )Addend, LONGLONG( Value ) );
#endif
}

// CHeapDefault supplies default implementations for as many functions as
// possible so that a heap implementation can be as simple as possible.
class CHeapDefault : public IMemAlloc
{
	// Since we define the debug versions of Alloc/Realloc/Free in this class but
	// not the release versions we implicitly hide the release implementations, which
	// makes it impossible for us to call them in order to implement the debug
	// versions. These using directives pull these three names into this namespace
	// so that we can call them.
	using IMemAlloc::Alloc;
	using IMemAlloc::Realloc;
	using IMemAlloc::Free;

	// Release versions
	// Alloc, Realloc, and Free must be implemented
	virtual void *Expand_NoLongerSupported( void *pMem, size_t nSize ) OVERRIDE { return 0; }

	// Debug versions
	virtual void *Alloc( size_t nSize, const char *pFileName, int nLine ) OVERRIDE { return Alloc( nSize ); }
	virtual void *Realloc( void *pMem, size_t nSize, const char *pFileName, int nLine ) OVERRIDE { return Realloc(pMem, nSize); }
	virtual void  Free( void *pMem, const char *pFileName, int nLine ) OVERRIDE { Free( pMem ); }
	virtual void *Expand_NoLongerSupported( void *pMem, size_t nSize, const char *pFileName, int nLine ) OVERRIDE { return 0; }

	// GetSize must be implemented

	// Force file + line information for an allocation
	virtual void PushAllocDbgInfo( const char *pFileName, int nLine ) OVERRIDE {}
	virtual void PopAllocDbgInfo() OVERRIDE {}

	// FIXME: Remove when we have our own allocator
	// these methods of the Crt debug code is used in our codebase currently
	virtual int32 CrtSetBreakAlloc( int32 lNewBreakAlloc ) OVERRIDE { return 0; }
	virtual	int CrtSetReportMode( int nReportType, int nReportMode ) OVERRIDE { return 0; }
	virtual int CrtIsValidHeapPointer( const void *pMem ) OVERRIDE { return 0; }
	virtual int CrtIsValidPointer( const void *pMem, unsigned int size, int access ) OVERRIDE { return 0; }
	virtual int CrtCheckMemory( void ) OVERRIDE { return 0; }
	virtual int CrtSetDbgFlag( int nNewFlag ) OVERRIDE { return 0; }
	virtual void CrtMemCheckpoint( _CrtMemState *pState ) OVERRIDE {}

	// FIXME: Make a better stats interface
	virtual void DumpStats() OVERRIDE {}
	virtual void DumpStatsFileBase( char const *pchFileBase ) OVERRIDE {}
	virtual size_t ComputeMemoryUsedBy( char const *pchSubStr ) OVERRIDE { return 0; }

	// FIXME: Remove when we have our own allocator
	virtual void* CrtSetReportFile( int nRptType, void* hFile ) OVERRIDE { return 0; }
	virtual void* CrtSetReportHook( void* pfnNewHook ) OVERRIDE { return 0; }
	virtual int CrtDbgReport( int nRptType, const char * szFile,
		int nLine, const char * szModule, const char * pMsg ) OVERRIDE { return 0; }

	virtual int heapchk() OVERRIDE { return _HEAPOK; }
	virtual bool IsDebugHeap() OVERRIDE { return 0; }

	virtual void GetActualDbgInfo( const char *&pFileName, int &nLine ) OVERRIDE { pFileName = ""; nLine = 0; }
	virtual void RegisterAllocation( const char *pFileName, int nLine, size_t nLogicalSize, size_t nActualSize, unsigned nTime ) OVERRIDE {}
	virtual void RegisterDeallocation( const char *pFileName, int nLine, size_t nLogicalSize, size_t nActualSize, unsigned nTime ) OVERRIDE {}

	virtual int GetVersion() OVERRIDE { return 0; }

	virtual void CompactHeap() OVERRIDE {}

	virtual MemAllocFailHandler_t SetAllocFailHandler( MemAllocFailHandler_t pfnMemAllocFailHandler ) OVERRIDE { return 0; }

	virtual void DumpBlockStats( void * ) OVERRIDE {}

	virtual void SetStatsExtraInfo( const char *pMapName, const char *pComment ) OVERRIDE {}

	// Returns 0 if no failure, otherwise the size_t of the last requested chunk
	virtual size_t MemoryAllocFailed() OVERRIDE { return 0; }

	virtual void CompactIncremental() OVERRIDE {}

	virtual void OutOfMemory( size_t nBytesAttempted = 0 ) OVERRIDE {}

	// Region-based allocations
	virtual void *RegionAlloc( int region, size_t nSize ) OVERRIDE { return 0; }
	virtual void *RegionAlloc( int region, size_t nSize, const char *pFileName, int nLine ) OVERRIDE { return 0; }

	// Replacement for ::GlobalMemoryStatus which accounts for unused memory in our system
	virtual void GlobalMemoryStatus( size_t *pUsedMemory, size_t *pFreeMemory ) OVERRIDE {}

	// Obtain virtual memory manager interface
	virtual IVirtualMemorySection * AllocateVirtualMemorySection( size_t numMaxBytes ) OVERRIDE { return 0; }

	// Request 'generic' memory stats (returns a list of N named values; caller should assume this list will change over time)
	virtual int GetGenericMemoryStats( GenericMemoryStat_t **ppMemoryStats ) { return 0; }

	// handles storing allocation info for coroutines
	virtual uint32 GetDebugInfoSize() { return 0; }
	virtual void SaveDebugInfo( void *pvDebugInfo ) {}
	virtual void RestoreDebugInfo( const void *pvDebugInfo ) {}
	virtual void InitDebugInfo( void *pvDebugInfo, const char *pchRootFileName, int nLine ) {}
};

class CHeapMemAlloc : public CHeapDefault
{
public:
	CHeapMemAlloc()
	{
		// Do all allocations with the shared process heap so that we can still
		// allocate from one DLL and free in another.
		m_heap = GetProcessHeap();
	}

	// minimal IMemAlloc implementation

	// Release API
public:
	virtual void *Alloc( size_t nSize ) OVERRIDE;
	virtual void *Realloc( void *pMem, size_t nSize ) OVERRIDE;
	virtual void  Free( void *pMem ) OVERRIDE;

	// Returns size of a particular allocation
	// BUGBUG: this function should be 'const'
	virtual size_t GetSize( void *pMem ) OVERRIDE;

	// Return 1 to indicate a healthy heap.
	// BUGBUG: this function should be 'const'
	virtual int CrtCheckMemory( void ) OVERRIDE;

	// BUGBUG: this function should be 'const'
	virtual void DumpStats() OVERRIDE;

	void Init(bool bZeroMemory);

private:

	void OutOfMemory( size_t nBytesAttempted = 0 );

	// Internal allocation calls used to support alignment
	void * Alloc_Unaligned( size_t nSize );
	void * Realloc_Unaligned( void *pMem, size_t nSize );
	void   Free_Unaligned( void *pMem );
	size_t GetSize_Unaligned( void *pMem ) const;

	// Handle to the process heap.
	HANDLE m_heap;
	uint32 m_HeapFlags;

	// Total outstanding bytes allocated.
	volatile size_t m_nOutstandingBytes;

	// Total outstanding committed bytes assuming that all allocations are
	// put on individual 4-KB pages (true when using full PageHeap from
	// App Verifier).
	volatile size_t m_nOutstandingPageHeapBytes;

	// Total outstanding allocations. With PageHeap enabled each allocation
	// requires an extra 4-KB page of address space.
	volatile LONG m_nOutstandingAllocations;
	LONG m_nOldOutstandingAllocations;

	// Total allocations without subtracting freed memory.
	volatile LONG m_nLifetimeAllocations;
	LONG m_nOldLifetimeAllocations;
};

void CHeapMemAlloc::Init( bool bZeroMemory )
{
	m_HeapFlags = bZeroMemory ? HEAP_ZERO_MEMORY : 0;

	// Enable application termination (breakpoint) on heap corruption. This is
	// better than trying to patch it up and continue, both from a security and
	// a bug-finding point of view.
	//HeapSetInformation( NULL, HeapEnableTerminationOnCorruption, NULL, 0 );
	// The HeapEnableTerminationOnCorruption requires a recent platform SDK,
	// so fake it up.
#if defined(PLATFORM_WINDOWS_PC)
	HeapSetInformation( NULL, (HEAP_INFORMATION_CLASS)1, NULL, 0 );
#endif

	// Do some test allocations to see whether PageHeap is enabled.
	// Initially assume that it is.
	bool bPageHeap = true;
	// Test size should be any moderately large number (more than a few
	// hundred bytes) that is a multiple of sixteen. If allocations of this
	// size are consistently aligned to the end of pages then PageHeap is
	// presumed to be enabled.
	size_t nTestSize = 0x9C0;
	void* pTestAllocs[ 5 ];
	for (int i = 0; i < _countof( pTestAllocs ); ++i)
	{
		pTestAllocs[ i ] = HeapAlloc( GetProcessHeap(), 0, nTestSize );
		size_t AllocEnd = ( ( size_t ) pTestAllocs[ i ] ) + nTestSize;
		// See if the allocation is aligned to the end of a page.
		if ( AllocEnd & 0xFFF )
			bPageHeap = false;
	}
	for (int i = 0; i < _countof( pTestAllocs ); ++i)
	{
		HeapFree( GetProcessHeap(), 0, pTestAllocs[ i ] );
	}

	// Can't use Msg here because it isn't necessarily initialized yet.
	if ( bPageHeap )
	{
		OutputDebugStringA("PageHeap is on. Memory use will be larger than normal.\n" );
	}
	else
	{
		OutputDebugStringA("PageHeap is off. Memory use will be normal.\n" );
	}
	if( bZeroMemory )
	{
		OutputDebugStringA( "  HEAP_ZERO_MEMORY is specified.\n" );
	}
}

inline size_t CHeapMemAlloc::GetSize_Unaligned( void *pMem ) const
{
	return HeapSize( m_heap, 0, pMem ) - FORCED_ALIGNMENT;
}

inline void *CHeapMemAlloc::Alloc_Unaligned( size_t nSize )
{
	// Ensure that the constructor has run already. Poorly defined
	// order of construction can result in the allocator being used
	// before it is constructed. Which could be bad.
	if ( !m_heap )
		__debugbreak();

	size_t nAdjustedSize = nSize + FORCED_ALIGNMENT;

	void* pMem = HeapAlloc( m_heap, m_HeapFlags, nAdjustedSize );
	if ( !pMem )
	{
		OutOfMemory( nSize );
	}

	InterlockedAddSizeT( &m_nOutstandingBytes, nSize );
	InterlockedAddSizeT( &m_nOutstandingPageHeapBytes, RoundUpToPage( nAdjustedSize ) );
	InterlockedIncrement( &m_nOutstandingAllocations );
	InterlockedIncrement( &m_nLifetimeAllocations );
	return pMem;
}

inline void *CHeapMemAlloc::Realloc_Unaligned( void *pMem, size_t nSize )
{
	size_t nOldSize = GetSize_Unaligned( pMem );
	size_t nOldAdjustedSize = nOldSize + FORCED_ALIGNMENT;
	size_t nAdjustedSize = nSize + FORCED_ALIGNMENT;

	void* pNewMem = HeapReAlloc( m_heap, m_HeapFlags, pMem, nAdjustedSize );
	if ( !pNewMem )
	{
		OutOfMemory( nSize );
	}

	InterlockedAddSizeT( &m_nOutstandingBytes, nSize - nOldSize );
	InterlockedAddSizeT( &m_nOutstandingPageHeapBytes, RoundUpToPage( nAdjustedSize ) );
	InterlockedAddSizeT( &m_nOutstandingPageHeapBytes, 0 - RoundUpToPage( nOldAdjustedSize ) );
	// Outstanding allocation count isn't affected by Realloc, but lifetime allocation count is
	InterlockedIncrement( &m_nLifetimeAllocations );

	return pNewMem;
}

inline void CHeapMemAlloc::Free_Unaligned( void *pMem )
{
	size_t nOldSize = GetSize_Unaligned( pMem );
	size_t nOldAdjustedSize = nOldSize + FORCED_ALIGNMENT;
	InterlockedAddSizeT( &m_nOutstandingBytes, 0 - nOldSize );
	InterlockedAddSizeT( &m_nOutstandingPageHeapBytes, 0 - RoundUpToPage( nOldAdjustedSize ) );
	InterlockedDecrement( &m_nOutstandingAllocations );

	HeapFree( m_heap, 0, pMem );
}

inline void CHeapMemAlloc::OutOfMemory( size_t nBytesAttempted )
{
	// It is crucial to stop here, before calling DumpStats, because if an OOM failure happens
	// in the logging system then DumpStats will trigger it again. This is made more complicated
	// because CUtlBuffer will have updated its size but not its pointer, leading to a buffer
	// that thinks it has more room than it actually does.
	DebuggerBreakIfDebugging();
	// Having PageHeap enabled leads to lots of allocation failures. These
	// then lead to crashes. In order to avoid confusion about the cause of
	// these crashes, halt immediately on allocation failures.
	DumpStats();
	char buffer[256];
	_snprintf( buffer, sizeof( buffer ), "***** OUT OF MEMORY! attempted allocation size: %I64d ****\n", (uint64)nBytesAttempted );
	buffer[ Q_ARRAYSIZE(buffer) - 1 ] = 0;
	// Plat_DebugString may allocate memory, so don't call it.
	//Plat_DebugString( buffer );
	Plat_ExitProcess( 0 );
}

inline void CHeapMemAlloc::DumpStats()
{
	const size_t MB = 1024 * 1024;
	Msg( "Sorry -- no stats saved to file memstats.txt when the heap allocator is enabled.\n" );
	// Print requested memory.
	Msg( "%u MB allocated.\n", ( unsigned )( m_nOutstandingBytes / MB ) );
	// Print memory after rounding up to pages.
	Msg( "%u MB memory used assuming maximum PageHeap overhead.\n", ( unsigned )( m_nOutstandingPageHeapBytes / MB ));
	// Print memory after adding in reserved page after every allocation. Do 64-bit calculations
	// because the pageHeap required memory can easily go over 4 GB.
	__int64 pageHeapBytes = m_nOutstandingPageHeapBytes + m_nOutstandingAllocations * 4096LL;
	Msg( "%u MB address space used assuming maximum PageHeap overhead.\n", ( unsigned )( pageHeapBytes / MB ));
	Msg( "%u outstanding allocations (%d delta).\n", ( unsigned )m_nOutstandingAllocations, ( int )( m_nOutstandingAllocations - m_nOldOutstandingAllocations ) );
	Msg( "%u lifetime allocations (%u delta).\n", ( unsigned )m_nLifetimeAllocations, ( unsigned )( m_nLifetimeAllocations - m_nOldLifetimeAllocations ) );

	// Update the numbers on outstanding and lifetime allocation counts so
	// that we can print out deltas.
	m_nOldOutstandingAllocations = m_nOutstandingAllocations;
	m_nOldLifetimeAllocations = m_nLifetimeAllocations;
}

int CHeapMemAlloc::CrtCheckMemory( void )
{
#ifdef _WIN32
	// HeapValidate is supposed to check the entire heap for validity. However testing with
	// intentional heap corruption suggests that it does not. If a block is corrupted and
	// then HeapValidate is called on that block then this is detected, but the same corruption
	// is not detected when passing NULL as the pointer. But, better to have this functionality
	// supported than not.
	BOOL result = HeapValidate( m_heap, 0, NULL );

	return (result != 0) ? 1 : 0;
#else
	// HeapValidate does not exist on the Xbox 360.
	return 1;
#endif
}

// Alignment-enforcing wrappers
#if ( FORCED_ALIGNMENT > 0 )
ASSERT_INVARIANT( FORCED_ALIGNMENT < 256 ); // Alignment offset has to fit in 1 byte
inline void *AlignPointer( void *pUnaligned )
{
	// Offset the pointer to align it and store the offset in the previous byte
	byte nOffset = FORCED_ALIGNMENT - ( ((uintptr_t)pUnaligned) & ( FORCED_ALIGNMENT - 1 ) );
	byte *pAligned = ((byte*)pUnaligned) + nOffset;
	pAligned[ -1 ] = nOffset;
	return pAligned;
}
inline void *UnalignPointer( void *pAligned )
{
	// Get the original unaligned pointer, using the offset stored by AlignPointer()
	byte *pUnaligned = (byte *)pAligned;
	byte nOffset = pUnaligned[ -1 ];
	pUnaligned -= nOffset;
	// Detect corruption of the offset byte (valid offsets range from 1 to FORCED_ALIGNMENT):
	if ( ((uintptr_t)pAligned) % FORCED_ALIGNMENT ) DebuggerBreakIfDebugging();
	if ( ( nOffset < 1 ) || ( nOffset > FORCED_ALIGNMENT ) ) DebuggerBreakIfDebugging();
	return pUnaligned;
}
#else  // FORCED_ALIGNMENT
inline void *AlignPointer( void *pUnaligned ) { return pUnaligned; }
inline void *UnalignPointer( void *pAligned ) { return pAligned; }
#endif // FORCED_ALIGNMENT

inline void *CHeapMemAlloc::Alloc( size_t nSize )
{
	// NOTE: see IMemAlloc 'API Rules'
	//if ( !nSize )
	//	return NULL;
	if ( !nSize )
		nSize = 1;

	return AlignPointer( Alloc_Unaligned( nSize ) );
}

inline void CHeapMemAlloc::Free( void *pMem )
{
	// NOTE: see IMemAlloc 'API Rules'
	if ( !pMem )
		return;
	return Free_Unaligned( UnalignPointer( pMem ) );
}

inline void *CHeapMemAlloc::Realloc( void *pMem, size_t nSize )
{
	// NOTE: see IMemAlloc 'API Rules'
	if ( !pMem )
	{
		return Alloc( nSize );
	}
	if ( !nSize )
	{
		Free( pMem );
		return NULL;
	}

#if ( FORCED_ALIGNMENT == 0 )

	return Realloc_Unaligned( pMem, nSize );

#else  // FORCED_ALIGNMENT

	// Can't use ReAlloc_Unaligned because the leading padding varies, so it will memcpy incorrectly.
	void * pUnaligned = UnalignPointer( pMem );
	size_t nOldSize   = GetSize_Unaligned( pUnaligned );
	void * pAligned   = AlignPointer( Alloc_Unaligned( nSize ) );
	memcpy( pAligned, pMem, MIN( nSize, nOldSize ) );
	Free_Unaligned( pUnaligned );
	return pAligned;

#endif // FORCED_ALIGNMENT
}

inline size_t CHeapMemAlloc::GetSize( void *pMem )
{
	// NOTE: see IMemAlloc 'API Rules'
	if ( !pMem )
		return 0;
	return GetSize_Unaligned( UnalignPointer( pMem ) );
}

void EnableHeapMemAlloc( bool bZeroMemory )
{
	// Indicate that we are using the process heap so that we don't
	// VirtualAlloc the memory for the standard heap.
	// To be implemented.
	// s_bUsingProcessHeap = true;

	// Place this here to guarantee it is constructed
	// before we call Init.
	static CHeapMemAlloc s_HeapMemAlloc;
	static bool s_initCalled = false;

	if ( !s_initCalled )
	{
		s_HeapMemAlloc.Init( bZeroMemory );
		SetAllocatorObject( &s_HeapMemAlloc );
		s_initCalled = true;
	}
}
void ReserveBottomMemory()
{
	// If we are running a 64-bit build then reserve all addresses below the
	// 4 GB line to push as many pointers as possible above the line.
#ifdef PLATFORM_WINDOWS_PC64
	// Avoid the cost of calling this multiple times.
	static bool s_initialized = false;
	if ( s_initialized )
		return;
	s_initialized = true;

	// Start by reserving large blocks of memory. When those reservations
	// have exhausted the bottom 4 GB then halve the size and try again.
	// The granularity for reserving address space is 64 KB so if we wanted
	// to reserve every single page we would need to continue down to 64 KB.
	// However stopping at 1 MB is sufficient because it prevents the Windows
	// heap (and dlmalloc and the small block heap) from grabbing address space

	// from the bottom 4 GB, while still allowing Steam to allocate a few pages
	// for setting up detours.
	const size_t LOW_MEM_LINE = 0x100000000LL;
	size_t totalReservation = 0;
	size_t numVAllocs = 0;
	size_t numHeapAllocs = 0;
	for ( size_t blockSize = 256 * 1024 * 1024; blockSize >= 1024 * 1024; blockSize /= 2 )
	{
		for (;;)
		{
			void* p = VirtualAlloc( 0, blockSize, MEM_RESERVE, PAGE_NOACCESS );
			if ( !p )
				break;

			if ( (size_t)p >= LOW_MEM_LINE )
			{
				// We don't need this memory, so release it completely.
				VirtualFree( p, 0, MEM_RELEASE );
				break;
			}

			totalReservation += blockSize;
			++numVAllocs;
		}
	}

	// Now repeat the same process but making heap allocations, to use up the
	// already committed heap blocks that are below the 4 GB line. Now we start
	// with 64-KB allocations and proceed down to 16-byte allocations.
	HANDLE heap = GetProcessHeap();
	for ( size_t blockSize = 64 * 1024; blockSize >= 16; blockSize /= 2 )
	{
		for (;;)
		{
			void* p = HeapAlloc( heap, 0, blockSize );
			if ( !p )
				break;

			if ( (size_t)p >= LOW_MEM_LINE )
			{
				// We don't need this memory, so release it completely.
				HeapFree( heap, 0, p );
				break;
			}

			totalReservation += blockSize;
			++numHeapAllocs;
		}
	}

	// Print diagnostics showing how many allocations we had to make in order to
	// reserve all of low memory. In one test run it took 55 virtual allocs and
	// 85 heap allocs. Note that since the process may have multiple heaps (each
	// CRT seems to have its own) there is likely to be a few MB of address space
	// that was previously reserved and is available to be handed out by some allocators.
	//char buffer[1000];
	//sprintf_s( buffer, "Reserved %1.3f MB (%d vallocs, %d heap allocs) to keep allocations out of low-memory.\n",
	//			totalReservation / (1024 * 1024.0), (int)numVAllocs, (int)numHeapAllocs );
	// Can't use Msg here because it isn't necessarily initialized yet.
	//OutputDebugString( buffer );
#endif
}

void CheckForProcessHeap()
{
	// Check the command line for the tools option
	char *pStr = (char*)Plat_GetCommandLineA();
	if ( pStr )
	{
		char tempStr[512];
		strncpy( tempStr, pStr, sizeof( tempStr ) - 1 );
		tempStr[ sizeof( tempStr ) - 1 ] = 0;
		_strupr( tempStr );
		
		// Should we reserve the bottom 4 GB of RAM in order to flush out pointer
		// truncation bugs? This helps ensure 64-bit compatibility.
		// Only applicable in 64-bit builds.
		if ( strstr( tempStr, "-RESERVELOWMEM" ) )
			ReserveBottomMemory();

		// Should we force using the process heap? This is handy for memory stressing
		// with PageHeap/AppVerifier, or gathering memory statistics with ETW/xperf.

		if ( strstr( tempStr, "-PROCESSHEAP" ) )
		{
			bool bZeroMemory = !!strstr( tempStr, "-PROCESSHEAPZEROMEM" );

			// Now all allocations will go through the system heap.
			EnableHeapMemAlloc( bZeroMemory );
		}
	}
}

#endif // _WIN32

#endif // !NO_MALLOC_OVERRIDE
