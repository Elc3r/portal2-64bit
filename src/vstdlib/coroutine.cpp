//====== Copyright 1996-2004, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
// Build Notes: In order for the coroutine system to work a few build options
//				need to be set for coroutine.cpp itself.  These are the VPC
//				entries for those options:
//	$Compiler
//	{
//		$EnableC++Exceptions				"No"
//		$BasicRuntimeChecks					"Default"
//		$EnableFloatingPointExceptions		"No"
//	}
//
//			If you have not set these options you will get a strange popup in
//		Visual Studio at the end of Coroutine_Continue().
//
//=============================================================================

//#include "pch_vstdlib.h"

#include "vstdlib/coroutine.h"
#include "tier0/vprof.h"
#include "tier1/utllinkedlist.h"
#include "tier1/utlvector.h"

#ifdef _WIN64
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <intrin.h>
#else
#include <setjmp.h>
#endif

// for debugging
//#define CHECK_STACK_CORRUPTION


#ifndef STEAM
#define PvAlloc(x) malloc(x)
#define FreePv(x) free(x)
#define RelAssert(x) Assert(x)
#endif

#ifdef CHECK_STACK_CORRUPTION
#include "tier1/checksum_md5.h"
#include "../tier1/checksum_md5.cpp"
#endif // CHECK_STACK_CORRUPTION

//#define COROUTINE_TRACE
#ifdef COROUTINE_TRACE
#include "tier1/fmtstr.h"
static CFmtStr g_fmtstr;
extern "C"	__declspec(dllimport) void __stdcall OutputDebugStringA( const char * );
inline void CoroutineDbgMsg( const char *pchMsg )
{
	OutputDebugStringA( pchMsg );
}
#else
#define CoroutineDbgMsg( pchMsg )
#endif // COROUTINE_TRACE



static const int k_cubCoroutineStackGapSmall = 64;

#ifdef _WIN64
// Each fiber has its own stack. Measure depth within the current fiber.
#define GetStackPtr( pStackPtr ) byte *pStackPtr = (byte *)_AddressOfReturnAddress()
#else
// return values from setjmp()
static const int k_iSetJmpStateSaved = 0x00;
static const int k_iSetJmpContinue	= 0x01;
static const int k_iSetJmpDone		= 0x02;
static const int k_iSetJmpDbgBreak	= 0x03;

// distance up the stack that coroutine functions stacks' start
static const int k_cubCoroutineStackGap = (64 * 1024);	

// cap the size of allocated stacks
static const int k_cubMaxCoroutineStackSize = (32 * 1024);


#ifdef WIN32
#define GetStackPtr( pStackPtr )	byte *pStackPtr;	__asm mov pStackPtr, esp	
#elif GNUC
// Capture the actual stack pointer; a frame address omits live local variables.
#if defined(__aarch64__)
#define GetStackPtr( pStackPtr ) byte *pStackPtr; __asm__ __volatile__( "mov %0, sp" : "=r"(pStackPtr) )
#elif defined(__x86_64__)
#define GetStackPtr( pStackPtr ) byte *pStackPtr; __asm__ __volatile__( "movq %%rsp, %0" : "=r"(pStackPtr) )
#elif defined(__i386__)
#define GetStackPtr( pStackPtr ) byte *pStackPtr; __asm__ __volatile__( "movl %%esp, %0" : "=r"(pStackPtr) )
#else
#define GetStackPtr( pStackPtr ) byte *pStackPtr = (byte *)__builtin_frame_address(0)
#endif
#else
#error
#endif
#endif

//-----------------------------------------------------------------------------
// Purpose: single coroutine descriptor
//-----------------------------------------------------------------------------
class CCoroutine
{
public:

	CCoroutine()
	{
		m_pStackHigh = NULL;
		m_pFunc = NULL;
#ifdef STEAM
		m_pVProfNode = NULL;
		m_pvVProfScope = NULL;
#endif
		m_pchName = "(none)";
		m_pchDebugMsg = NULL;
#ifdef _WIN64
		m_pFiber = NULL;
		m_pCaller = NULL;
		m_bFinished = false;
#else
		m_pStackLow = m_pSavedStack = NULL;
		m_cubSavedStack = 0;
		m_iJumpCode = 0;
#endif
	}

#ifdef _WIN64
	~CCoroutine()
	{
		if ( m_pFiber )
			DeleteFiber( m_pFiber );
	}
#else
	jmp_buf &GetRegisters()
	{
		return m_Registers;
	}

	~CCoroutine()
	{
		if ( m_pSavedStack )
		{
			FreePv( m_pSavedStack );
		}
	}

	// Restore and jump from a fresh frame below the caller's padding. The
	// caller's spills and stack canary may be overwritten, so control must
	// never return to it after the copy (or check its canary before longjmp).
	NOINLINE void RestoreStackAndJump( int iJumpCode )
	{
		if ( m_cubSavedStack )
		{
			Assert( m_pStackHigh );
			Assert( m_pSavedStack );
			
			// Assert we're not about to trash our own immediate stack
			GetStackPtr( pStack );
			if ( pStack >= m_pStackLow && pStack <= m_pStackHigh )
			{
				AssertMsg3( false, "Restoring stack over ESP (%x, %x, %x)\n", pStack, m_pStackLow, m_pStackHigh );
			}

			memcpy( m_pStackLow, m_pSavedStack, m_cubSavedStack );

#ifdef CHECK_STACK_CORRUPTION
			MD5Init( &m_md52 );
			MD5Update( &m_md52, m_pStackLow, m_cubSavedStack );
			MD5Final( m_digest2, &m_md52 );
			Assert( 0 == Q_memcmp( m_digest, m_digest2,MD5_DIGEST_LENGTH  ) );
#endif

			// free the saved stack info
			m_cubSavedStack = 0;
			FreePv( m_pSavedStack );
			m_pSavedStack = NULL;

			// If we were the "main thread", reset our stack pos to zero
			if ( NULL == m_pFunc )
			{
				m_pStackLow = m_pStackHigh = 0;
			}

			// resume accounting against the vprof node we were in when we yielded
#ifdef STEAM
			if ( m_pvVProfScope && m_pVProfNode && m_pVProfNode->GetProfile()->IsEnabled() )
			{
				m_pVProfNode->GetProfile()->EnterScope( m_pVProfNode->GetName(), 0, VPROF_BUDGETGROUP_JOBS_COROUTINES, false, m_pvVProfScope );
			}
#endif

		}
		longjmp( GetRegisters(), iJumpCode );
	}

	FORCEINLINE void SaveStack()
	{
		if ( m_pSavedStack )
		{
			FreePv( m_pSavedStack );
		}


		GetStackPtr( pLocal );

		m_pStackLow = pLocal;
		m_cubSavedStack = (m_pStackHigh - m_pStackLow);
		m_pSavedStack = (byte *)PvAlloc( m_cubSavedStack );

		// if you hit this assert, it's because you're allocating way too much stuff on the stack in your job
		// check you haven't got any overly large string buffers allocated on the stack
		Assert( m_cubSavedStack < k_cubMaxCoroutineStackSize );

#ifdef STEAM
		CVProfile *pProfile = GetVProfProfileForCurrentThread();
		void *pvVProfScope = pProfile->GetCurrentScope(); 
		CVProfNode *pVProfNode = pProfile->GetCurrentNode();

		// pvVProfScope may be NULL, but NULL is < pLocal, so that's fine
		// see if the current vprof scope object (the one created by the VPROF macro) is in
		// the stack we're about to save.  if it is, exit scope (stop accounting across the yield)
		if ( pvVProfScope > (void*)pLocal && pvVProfScope < (void*)( pLocal + m_cubSavedStack ) )
		{
			m_pvVProfScope = pvVProfScope;
			m_pVProfNode = pVProfNode;
			pProfile->ExitScope();
		} 
		else
		{
			m_pvVProfScope = NULL;
			m_pVProfNode = NULL;
		}
#endif

		// save the stack in the newly allocated slot
		memcpy( m_pSavedStack, m_pStackLow, m_cubSavedStack );

#ifdef CHECK_STACK_CORRUPTION
		MD5Init( &m_md5 );
		MD5Update( &m_md5, m_pSavedStack, m_cubSavedStack );
		MD5Final( m_digest, &m_md5 );
#endif
	}

#endif // !_WIN64

#ifdef DBGFLAG_VALIDATE
	void Validate( CValidator &validator, const char *pchName )
	{
		validator.Push( "CCoroutine", this, pchName );
#ifndef _WIN64
		validator.ClaimMemory( m_pSavedStack );
#endif
		validator.Pop();
	}
#endif

#ifdef _WIN64
	void *m_pFiber;
	void *m_pCaller;
	bool m_bFinished;
#else
	jmp_buf m_Registers;
	byte *m_pStackLow;		// low point on the stack we plan on saving (stack ptr when we yield)
	byte *m_pSavedStack;	// pointer to the saved stack (allocated on heap)
	int m_cubSavedStack;	// amount of data on stack
	int m_iJumpCode;
#endif
	byte *m_pStackHigh;
	const char *m_pchName;
	const char *m_pchDebugMsg;

	CoroutineFunc_t m_pFunc;
	void *m_pvParam;
#ifdef STEAM
	CVProfNode *m_pVProfNode;
	void *m_pvVProfScope;
#endif

#ifdef CHECK_STACK_CORRUPTION
	MD5Context_t m_md5;
	unsigned char m_digest[MD5_DIGEST_LENGTH];
	MD5Context_t m_md52;
	unsigned char m_digest2[MD5_DIGEST_LENGTH];
#endif
};

//-----------------------------------------------------------------------------
// Purpose: manages list of all coroutines
//-----------------------------------------------------------------------------
class CCoroutineMgr
{
public:
	CCoroutineMgr()
	{
		m_topofexceptionchain = 0;

		// reserve the 0 index as the main coroutine
		HCoroutine hMainCoroutine = m_ListCoroutines.AddToTail();

		m_ListCoroutines[hMainCoroutine].m_pchName = "(main)";

		// mark it as currently running
		m_VecCoroutineStack.AddToTail( hMainCoroutine );
	}

	HCoroutine CreateCoroutine( CoroutineFunc_t pFunc, void *pvParam )
	{
		HCoroutine hCoroutine = m_ListCoroutines.AddToTail();

		CoroutineDbgMsg( g_fmtstr.sprintf( "Coroutine_Create() %x\n", &m_ListCoroutines[hCoroutine] ) );

		m_ListCoroutines[hCoroutine].m_pFunc = pFunc;
		m_ListCoroutines[hCoroutine].m_pvParam = pvParam;
		m_ListCoroutines[hCoroutine].m_pchName = "(no name set)";

		return hCoroutine;
	}

	HCoroutine GetActiveCoroutineHandle()
	{
		// look up the coroutine of the last item on the stack
		return m_VecCoroutineStack[m_VecCoroutineStack.Count() - 1];
	}

	CCoroutine &GetActiveCoroutine()
	{
		// look up the coroutine of the last item on the stack
		return m_ListCoroutines[GetActiveCoroutineHandle()];
	}

	CCoroutine &GetPreviouslyActiveCoroutine()
	{
		// look up the coroutine that ran the current coroutine
		return m_ListCoroutines[m_VecCoroutineStack[m_VecCoroutineStack.Count() - 2]];
	}

	bool IsValidCoroutine( HCoroutine hCoroutine )
	{
		return m_ListCoroutines.IsValidIndex( hCoroutine ) && hCoroutine > 0;
	}

#ifdef _WIN64
	bool IsOnStack( HCoroutine hCoroutine ) const
	{
		return m_VecCoroutineStack.Find( hCoroutine ) != m_VecCoroutineStack.InvalidIndex();
	}

	void FinishFiber()
	{
		GetActiveCoroutine().m_bFinished = true;
		SwitchToFiber( GetActiveCoroutine().m_pCaller );
	}
#endif

	void SetActiveCoroutine( HCoroutine hCoroutine )
	{
		m_VecCoroutineStack.AddToTail( hCoroutine );
	}

	void PopCoroutineStack()
	{
		Assert( m_VecCoroutineStack.Count() > 1 );
		m_VecCoroutineStack.Remove( m_VecCoroutineStack.Count() - 1 );
	}

	bool IsAnyCoroutineActive()
	{
		return m_VecCoroutineStack.Count() > 1;
	}

	void DeleteCoroutine( HCoroutine hCoroutine )
	{
		m_ListCoroutines.Remove( hCoroutine );
	}

#ifdef DBGFLAG_VALIDATE
	void Validate( CValidator &validator, const char *pchName )
	{
		validator.Push( "CCoroutineMgr", this, pchName );

		ValidateObj( m_ListCoroutines );
		FOR_EACH_LL( m_ListCoroutines, iRoutine )
		{
			ValidateObj( m_ListCoroutines[iRoutine] );
		}
		ValidateObj( m_VecCoroutineStack );

		validator.Pop();
	}
#endif // DBGFLAG_VALIDATE

	uint32 m_topofexceptionchain;

private:
	CUtlLinkedList<CCoroutine, HCoroutine> m_ListCoroutines;
	CUtlVector<HCoroutine> m_VecCoroutineStack;
};

CTHREADLOCALPTR( CCoroutineMgr ) g_ThreadLocalCoroutineMgr;
//GenericThreadLocals::CThreadLocalPtr< CCoroutineMgr > 
CUtlVector< CCoroutineMgr * > g_VecPCoroutineMgr;
CThreadMutex g_ThreadMutexCoroutineMgr;

CCoroutineMgr &GCoroutineMgr()
{
	if ( !g_ThreadLocalCoroutineMgr )
	{
		AUTO_LOCK( g_ThreadMutexCoroutineMgr );
		g_ThreadLocalCoroutineMgr = new CCoroutineMgr();
		g_VecPCoroutineMgr.AddToTail( g_ThreadLocalCoroutineMgr );
	}
	
	return *g_ThreadLocalCoroutineMgr;
}


//-----------------------------------------------------------------------------
// Purpose: call when a thread is quiting to release any per-thread memory
//-----------------------------------------------------------------------------
void Coroutine_ReleaseThreadMemory()
{
	AUTO_LOCK( g_ThreadMutexCoroutineMgr );

	CCoroutineMgr *pCoroutineMgr = g_ThreadLocalCoroutineMgr;
	if ( pCoroutineMgr )
	{
#ifdef _WIN64
		if ( pCoroutineMgr->IsAnyCoroutineActive() )
			Error( "Cannot release coroutine memory from a running coroutine" );
#endif
		int iCoroutineMgr = g_VecPCoroutineMgr.Find( pCoroutineMgr );
		delete g_VecPCoroutineMgr[iCoroutineMgr];
		g_VecPCoroutineMgr.Remove( iCoroutineMgr );
		g_ThreadLocalCoroutineMgr = NULL;
	}
}


#ifdef _WIN64
// longjmp on Windows x64 unwinds the caller's stack. A suspended coroutine
// is not an ancestor of its caller, so switch stacks with Windows fibers.
static void WINAPI Coroutine_LaunchFiber( void * )
{
	CCoroutineMgr &mgr = GCoroutineMgr();
	CCoroutine &current = mgr.GetActiveCoroutine();
	GetStackPtr( top );
	current.m_pStackHigh = top;
	current.m_pFunc( current.m_pvParam );

	// Creating nested jobs can relocate the manager's list.
	mgr.FinishFiber();
}
#else
void NOINLINE Coroutine_Launch( CCoroutine &coroutine );
void Coroutine_Finish();
#endif

//-----------------------------------------------------------------------------
// Purpose: Creates a soroutine, specified by the function, returns a handle
//-----------------------------------------------------------------------------
HCoroutine Coroutine_Create( CoroutineFunc_t pFunc, void *pvParam )
{
	return GCoroutineMgr().CreateCoroutine( pFunc, pvParam );
}


//-----------------------------------------------------------------------------
// Purpose: Continues a current coroutine
// input:	hCoroutine -		the coroutine to continue
//			pchDebugMsg -		if non-NULL, it will generate an assertion in
//								that coroutine, then that coroutine will 
//								immediately yield back to this thread
//-----------------------------------------------------------------------------
static const char *k_pchDebugMsg_GenericBreak = (const char *)1;

bool Internal_Coroutine_Continue( HCoroutine hCoroutine, const char *pchDebugMsg, const char *pchName )
{
	CCoroutineMgr &coroutineMgr = GCoroutineMgr();
	Assert( coroutineMgr.IsValidCoroutine(hCoroutine) );

#ifdef _WIN64
	if ( !coroutineMgr.IsValidCoroutine( hCoroutine ) || coroutineMgr.IsOnStack( hCoroutine ) )
		Error( "Invalid or already running coroutine %d", hCoroutine );
	const bool convert = !IsThreadAFiber();
	void *caller = convert ? ConvertThreadToFiberEx( NULL, FIBER_FLAG_FLOAT_SWITCH ) : GetCurrentFiber();
	if ( !caller )
		Error( "Cannot convert coroutine thread to fiber (%lu)", GetLastError() );

	coroutineMgr.SetActiveCoroutine( hCoroutine );
	CCoroutine &coroutine = coroutineMgr.GetActiveCoroutine();
	if ( pchName )
		coroutine.m_pchName = pchName;
	if ( !coroutine.m_pFiber )
	{
		coroutine.m_pFiber = CreateFiberEx( 0, 0, FIBER_FLAG_FLOAT_SWITCH, Coroutine_LaunchFiber, NULL );
		if ( !coroutine.m_pFiber )
			Error( "Cannot create coroutine fiber (%lu)", GetLastError() );
	}
	else
	{
		coroutine.m_pchDebugMsg = pchDebugMsg;
	}
	coroutine.m_pCaller = caller;
	SwitchToFiber( coroutine.m_pFiber );
	if ( convert && !ConvertFiberToThread() )
		Error( "Cannot restore coroutine thread (%lu)", GetLastError() );

	bool bStillRunning = !coroutineMgr.GetActiveCoroutine().m_bFinished;
	if ( !bStillRunning )
		coroutineMgr.DeleteCoroutine( hCoroutine );
#else
	bool bInCoroutineAlready = coroutineMgr.IsAnyCoroutineActive();

#ifdef _WIN32
	// make sure nobody has a try/catch block and then yielded
	// because we hate that and we will crash
	uint32 topofexceptionchain;
	__asm mov eax, dword ptr fs:[0]
	__asm mov topofexceptionchain, eax
	if ( coroutineMgr.m_topofexceptionchain == 0 )
		coroutineMgr.m_topofexceptionchain = topofexceptionchain;
	else
	{
		Assert( topofexceptionchain == coroutineMgr.m_topofexceptionchain );
	}
#endif

	// start the new coroutine
	coroutineMgr.SetActiveCoroutine( hCoroutine );

	CCoroutine &coroutinePrev = coroutineMgr.GetPreviouslyActiveCoroutine();
	CCoroutine &coroutine = coroutineMgr.GetActiveCoroutine();
	if ( pchName )
		coroutine.m_pchName = pchName;

	CoroutineDbgMsg( g_fmtstr.sprintf( "Coroutine_Continue() %s#%x -> %s#%x\n", coroutinePrev.m_pchName, &coroutinePrev, coroutine.m_pchName, &coroutine ) );

	bool bStillRunning = true;

	// set the point for the coroutine to jump back to
	int iResult = setjmp( coroutinePrev.GetRegisters() );
	if ( iResult == k_iSetJmpStateSaved )
	{
		// copy the new stack in place
		if ( coroutine.m_pSavedStack )
		{
			// save any of the main stack that overlaps where the coroutine stack is going to go
			GetStackPtr( pStackSavePoint );
			if ( pStackSavePoint <= coroutine.m_pStackHigh )
			{
				// save the main stack from where the coroutine stack wishes to start
				// if the previous coroutine already had a stack save point, just save
				// the whole thing.
				if ( NULL == coroutinePrev.m_pStackHigh )
				{
					coroutinePrev.m_pStackHigh = coroutine.m_pStackHigh;
				}
				else
				{
					Assert( coroutine.m_pStackHigh <= coroutinePrev.m_pStackHigh );
				}
				coroutinePrev.SaveStack();
				CoroutineDbgMsg( g_fmtstr.sprintf( "SaveStack() %s#%x [%x - %x]\n", coroutinePrev.m_pchName, &coroutinePrev, coroutinePrev.m_pStackLow, coroutinePrev.m_pStackHigh ) );
			}

			// If the coroutine's stack is close enough to where we are on the stack, we need to push ourselves
			// down past it, so that the memcpy() doesn't screw up the RestoreStack->memcpy call chain.
			if ( coroutine.m_pStackHigh > ( pStackSavePoint - 2048 ) )
			{
				// If the entire CR stack is above us, we don't need to pad ourselves.
				if ( coroutine.m_pStackLow < pStackSavePoint )
				{
					// push ourselves down
					int cubPush = pStackSavePoint - coroutine.m_pStackLow + 256;
					volatile byte *pvStackGap = (byte *)stackalloc( cubPush );
					pvStackGap[cubPush - 1] = 0;
				}
			}

			// This needs to go right here - after we've maybe padded the stack (so that iJumpCode does not
			// get stepped on) and before the RestoreStack() call (because that might step on pchDebugMsg!).
			if ( pchDebugMsg == NULL )
			{					
				coroutine.m_iJumpCode = k_iSetJmpContinue;
				coroutine.m_pchDebugMsg = NULL;
			}
			else if ( pchDebugMsg == k_pchDebugMsg_GenericBreak )
			{
				coroutine.m_iJumpCode = k_iSetJmpDbgBreak;
				coroutine.m_pchDebugMsg = NULL;
			}
			else
			{
				coroutine.m_iJumpCode = k_iSetJmpDbgBreak;
				coroutine.m_pchDebugMsg = pchDebugMsg;
			}

			// restore the coroutine stack
			CoroutineDbgMsg( g_fmtstr.sprintf( "RestoreStack() %s#%x [%x - %x] (current %x)\n", coroutine.m_pchName, &coroutine, coroutine.m_pStackLow, coroutine.m_pStackHigh, pStackSavePoint ) );
			coroutine.RestoreStackAndJump( coroutine.m_iJumpCode );
		}
		else
		{

			// set the stack pos for the new coroutine
			// jump a long way forward on the stack
			// Touch the dynamic padding so the optimizer keeps the stack gap.
			int cubGap = bInCoroutineAlready ? k_cubCoroutineStackGapSmall : k_cubCoroutineStackGap;
			volatile byte *pvStackGap = (byte *)stackalloc( cubGap );
			pvStackGap[cubGap - 1] = 0;

			// hasn't started yet, so launch
			Coroutine_Launch( coroutine );
		}

		// when the job yields, the above setjmp() will be called again with non-zero value
		// code here will never run
	}
	else if ( iResult == k_iSetJmpContinue )
	{
		// just pass through
	}
	else if ( iResult == k_iSetJmpDone )
	{
		// we're done, remove the coroutine
		coroutineMgr.DeleteCoroutine( Coroutine_GetCurrentlyActive() );
		bStillRunning = false;
	}

#endif
	// job has suspended itself, we'll get back to it later
	coroutineMgr.PopCoroutineStack();
	return bStillRunning;
}


//-----------------------------------------------------------------------------
// Purpose: Continues a current coroutine
//-----------------------------------------------------------------------------
bool Coroutine_Continue( HCoroutine hCoroutine, const char *pchName )
{
	return Internal_Coroutine_Continue( hCoroutine, NULL, pchName );
}


//-----------------------------------------------------------------------------
// Purpose: launches a coroutine way ahead on the stack
//-----------------------------------------------------------------------------
#ifndef _WIN64
void NOINLINE Coroutine_Launch( CCoroutine &coroutine )
{
	// set our marker
	GetStackPtr( pEsp );
	coroutine.m_pStackHigh = pEsp;

	// run the function
	coroutine.m_pFunc( coroutine.m_pvParam );

	// longjmp back to the main 'thread'
	Coroutine_Finish();
}
#endif


//-----------------------------------------------------------------------------
// Purpose: cancels a currently running coroutine
//-----------------------------------------------------------------------------
void Coroutine_Cancel( HCoroutine hCoroutine )
{
	CCoroutineMgr &mgr = GCoroutineMgr();
#ifdef _WIN64
	// DeleteFiber on the executing fiber terminates the entire thread.
	if ( mgr.IsOnStack( hCoroutine ) )
	{
		if ( !mgr.IsAnyCoroutineActive() || hCoroutine != mgr.GetActiveCoroutineHandle() )
			Error( "Cannot cancel a coroutine waiting for a nested job" );
		mgr.FinishFiber();
		return;
	}
#endif
	mgr.DeleteCoroutine( hCoroutine );
}

//-----------------------------------------------------------------------------
// Purpose: cause a debug break in the specified coroutine
//-----------------------------------------------------------------------------
void Coroutine_DebugBreak( HCoroutine hCoroutine )
{
	Internal_Coroutine_Continue( hCoroutine, k_pchDebugMsg_GenericBreak, NULL );
}

//-----------------------------------------------------------------------------
// Purpose: generate an assert (perhaps generating a minidump), with the
// specified failure message, in the specified coroutine
//-----------------------------------------------------------------------------
void Coroutine_DebugAssert( HCoroutine hCoroutine, const char *pchMsg )
{
	Assert( pchMsg );
	Internal_Coroutine_Continue( hCoroutine, pchMsg, NULL );
}

//-----------------------------------------------------------------------------
// Purpose: returns true if the code is currently running inside of a coroutine
//-----------------------------------------------------------------------------
bool Coroutine_IsActive()
{
	return GCoroutineMgr().IsAnyCoroutineActive();
}


//-----------------------------------------------------------------------------
// Purpose: returns a handle the currently active coroutine
//-----------------------------------------------------------------------------
HCoroutine Coroutine_GetCurrentlyActive()
{
	Assert( Coroutine_IsActive() );
	return GCoroutineMgr().GetActiveCoroutineHandle();
}


//-----------------------------------------------------------------------------
// Purpose: lets the main thread continue
//-----------------------------------------------------------------------------
void Coroutine_YieldToMain()
{
	// if you've hit this assert, it's because you're calling yield when not in a coroutine
	Assert( Coroutine_IsActive() );
	CCoroutineMgr &coroutineMgr = GCoroutineMgr();
#ifdef _WIN64
	for ( ;; )
	{
		SwitchToFiber( coroutineMgr.GetActiveCoroutine().m_pCaller );
		const char *msg = coroutineMgr.GetActiveCoroutine().m_pchDebugMsg;
		if ( !msg )
			return;
		coroutineMgr.GetActiveCoroutine().m_pchDebugMsg = NULL;
		if ( msg == k_pchDebugMsg_GenericBreak )
			DebuggerBreakIfDebugging();
		else
			AssertMsg1( false, "%s", msg );
	}
#else
	CCoroutine &coroutinePrev = coroutineMgr.GetPreviouslyActiveCoroutine();
	CCoroutine &coroutine = coroutineMgr.GetActiveCoroutine();
	CoroutineDbgMsg( g_fmtstr.sprintf( "Coroutine_YieldToMain() %s#%x -> %s#%x\n", coroutine.m_pchName, &coroutine, coroutinePrev.m_pchName, &coroutinePrev ) );

#ifdef _WIN32
	// make sure nobody has a try/catch block and then yielded
	// because we hate that and we will crash
	uint32 topofexceptionchain;
	__asm mov eax, dword ptr fs:[0]
	__asm mov topofexceptionchain, eax
		if ( coroutineMgr.m_topofexceptionchain == 0 )
			coroutineMgr.m_topofexceptionchain = topofexceptionchain;
		else
		{
			Assert( topofexceptionchain == coroutineMgr.m_topofexceptionchain );
		}
#endif

	int iResult = setjmp( coroutine.GetRegisters() );
	if ( ( iResult == k_iSetJmpStateSaved ) || ( iResult == k_iSetJmpDbgBreak ) )
	{

		
		// break / assert requested?
		if ( iResult == k_iSetJmpDbgBreak )
		{
			// Assert (minidump) requested?
			if ( coroutine.m_pchDebugMsg )
			{
				// Generate a failed assertion
				AssertMsg1( !"Coroutine assert requested", "%s", coroutine.m_pchDebugMsg );
			}
			else
			{
				// If we were loaded only to debug, call a break
				DebuggerBreakIfDebugging();
			}

			// Now IMMEDIATELY yield back to the main thread
		}

		// Clear message, regardless
		coroutine.m_pchDebugMsg = NULL;

		// save our stack - all the way to the top, err bottom err, the end of it ( where esp is )
		coroutine.SaveStack();
		CoroutineDbgMsg( g_fmtstr.sprintf( "SaveStack() %s#%x [%x - %x]\n", coroutine.m_pchName, &coroutine, coroutine.m_pStackLow, coroutine.m_pStackHigh ) );

		// restore the main thread stack
		// allocate a bunch of stack padding so we don't kill ourselves while in stack restoration
		GetStackPtr( pStackPtr );
		if ( pStackPtr >= (coroutinePrev.m_pStackHigh - coroutinePrev.m_cubSavedStack) && (pStackPtr - 2048) <= coroutinePrev.m_pStackHigh )
		{
			int cubPush = coroutinePrev.m_cubSavedStack + 512;
			volatile byte *pvStackGap = (byte *)stackalloc( cubPush );
			pvStackGap[cubPush - 1] = 0;
		}

		CoroutineDbgMsg( g_fmtstr.sprintf( "RestoreStack() %s#%x [%x - %x]\n", coroutinePrev.m_pchName, &coroutinePrev, coroutinePrev.m_pStackLow, coroutinePrev.m_pStackHigh ) );
		coroutinePrev.RestoreStackAndJump( k_iSetJmpContinue );
	}
	else
	{
		// we've been restored, now continue on our merry way
	}
#endif
}

//-----------------------------------------------------------------------------
// Purpose: done with the Coroutine, terminate safely
//-----------------------------------------------------------------------------
#ifndef _WIN64
void Coroutine_Finish()
{
	Assert( Coroutine_IsActive() );

	CoroutineDbgMsg( g_fmtstr.sprintf( "Coroutine_Finish() %s#%x -> %s#%x\n", GCoroutineMgr().GetActiveCoroutine().m_pchName, &GCoroutineMgr().GetActiveCoroutine(), GCoroutineMgr().GetPreviouslyActiveCoroutine().m_pchName, &GCoroutineMgr().GetPreviouslyActiveCoroutine() ) );

	// allocate a bunch of stack padding so we don't kill ourselves while in stack restoration
	int cubPush = GCoroutineMgr().GetPreviouslyActiveCoroutine().m_cubSavedStack + 512;
	volatile byte *pvStackGap = (byte *)stackalloc( cubPush );
	pvStackGap[cubPush - 1] = 0;
	GCoroutineMgr().GetPreviouslyActiveCoroutine().RestoreStackAndJump( k_iSetJmpDone );
}
#endif

#ifdef STEAM
//-----------------------------------------------------------------------------
// Purpose: Coroutine that spawns another coroutine
//-----------------------------------------------------------------------------
void CoroutineTestFunc( void *pvRelaunch )
{
	static const char *g_pchTestString = "test string";

	char rgchT[256];
	Q_strncpy( rgchT, g_pchTestString, sizeof(rgchT) );

	// yield
	Coroutine_YieldToMain();

	// ensure the string is still valid
	RelAssert( 0 == Q_strcmp( rgchT, g_pchTestString ) );

	if ( !pvRelaunch )
	{
		// test launching coroutines inside of coroutines
		HCoroutine hCoroutine = Coroutine_Create( &CoroutineTestFunc, (void *)(size_t)0xFFFFFFFF );
		// first pass the coroutines should all still be running
		RelAssert( Coroutine_Continue( hCoroutine, NULL ) == true );
		// second pass the coroutines should all be finished
		RelAssert( Coroutine_Continue( hCoroutine, NULL ) == false );
	}
}


// test that just spins a few times
void CoroutineTestL2( void * )
{
	// spin a few times
	for ( int i = 0; i < 5; i++ )
	{
		Coroutine_YieldToMain();
	}
}


// level 1 of a test
void CoroutineTestL1( void *pvecCoroutineL2 )
{
	CUtlVector<HCoroutine> &vecCoroutineL2 = *(CUtlVector<HCoroutine> *)pvecCoroutineL2;

	int x = 20;

	// launch a set of coroutines
	for ( int i = 0; i < 20; i++ )
	{
		HCoroutine hCoroutine = Coroutine_Create( &CoroutineTestL2, NULL );
		vecCoroutineL2.AddToTail( hCoroutine );
		Coroutine_Continue( hCoroutine, NULL );

		// now yield back to main occasionally
		if ( i % 2 == 1 )
			Coroutine_YieldToMain();
	}

	Assert( x == 20 );
}


//-----------------------------------------------------------------------------
// Purpose: runs a self-test of the coroutine system
//			it's working if it doesn't crash
//-----------------------------------------------------------------------------
bool Coroutine_Test()
{
	// basic calling of a  coroutine
	HCoroutine hCoroutine = Coroutine_Create( &CoroutineTestFunc, NULL );
	Coroutine_Continue( hCoroutine, NULL );
	Coroutine_Continue( hCoroutine, NULL );

	// now test 
	CUtlVector<HCoroutine> vecCoroutineL2;
	hCoroutine = Coroutine_Create( &CoroutineTestL1, &vecCoroutineL2 );
	Coroutine_Continue( hCoroutine, NULL );

	// run the sub-coroutines until they're all done
	while ( vecCoroutineL2.Count() )
	{
		if ( hCoroutine && !Coroutine_Continue( hCoroutine, NULL ) )
			hCoroutine = NULL;

		FOR_EACH_VEC_BACK( vecCoroutineL2, i )
		{
			if ( !Coroutine_Continue( vecCoroutineL2[i], NULL ) )
				vecCoroutineL2.Remove( i );
		}
	}


	// new one
	hCoroutine = Coroutine_Create( &CoroutineTestFunc, NULL );
	// it has yielded, now continue it's call
	{
		// pop our stack up so it collides with the coroutine stack position
		Coroutine_Continue( hCoroutine, NULL );
		void *pvAlloca = stackalloc( k_cubCoroutineStackGapSmall );
		(void) (pvAlloca);
		Coroutine_Continue( hCoroutine, NULL );
	}

	// now do a whole bunch of them
	static const int k_nSimultaneousCoroutines = 10 * 1000;
	CUtlVector<HCoroutine> coroutines;
	Assert( coroutines.Base() == NULL );
	for (int i = 0; i < k_nSimultaneousCoroutines; i++)
	{
		coroutines.AddToTail( Coroutine_Create( &CoroutineTestFunc, NULL ) );
	}

	for (int i = 0; i < coroutines.Count(); i++)
	{
		// first pass the coroutines should all still be running
		RelAssert( Coroutine_Continue( coroutines[i], NULL ) == true );
	}

	for (int i = 0; i < coroutines.Count(); i++)
	{
		// second pass the coroutines should all be finished
		RelAssert( Coroutine_Continue( coroutines[i], NULL ) == false );
	}

	return true;
}
#endif

//-----------------------------------------------------------------------------
// Purpose: returns approximate stack depth of current coroutine.  
//-----------------------------------------------------------------------------
size_t Coroutine_GetStackDepth()
{
	// should only get called from a coroutine
	Assert( GCoroutineMgr().IsAnyCoroutineActive() );
	if ( !GCoroutineMgr().IsAnyCoroutineActive() )
		return 0;

	GetStackPtr( pLocal );
	CCoroutine &coroutine = GCoroutineMgr().GetActiveCoroutine();
	return ( coroutine.m_pStackHigh - pLocal );
}


//-----------------------------------------------------------------------------
// Purpose: validates memory
//-----------------------------------------------------------------------------
void Coroutine_ValidateGlobals( class CValidator &validator )
{
#ifdef DBGFLAG_VALIDATE
	AUTO_LOCK( g_ThreadMutexCoroutineMgr );

	for ( int i = 0; i < g_VecPCoroutineMgr.Count(); i++ )
	{
		ValidatePtr( g_VecPCoroutineMgr[i] );
	}
	ValidateObj( g_VecPCoroutineMgr );

#endif
}
