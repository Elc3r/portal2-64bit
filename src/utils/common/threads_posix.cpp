//========= Copyright � 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $Workfile:     $
// $Date:         $
//
//-----------------------------------------------------------------------------
// $Log: $
//
// $NoKeywords: $
//=============================================================================//

#define	USED

#include "cmdlib.h"
#define NO_THREAD_NAMES
#include "threads.h"
#include "pacifier.h"
#include "threadtools.h"

#if defined _OSX
#include <sys/sysctl.h>
#endif

#define	MAX_THREADS	16


class CRunThreadsData
{
public:
	int m_iThread;
	void *m_pUserData;
	RunThreadsFn m_Fn;
};

CRunThreadsData g_RunThreadsData[MAX_THREADS];

int		dispatch;
int		workcount;
qboolean		pacifier;

qboolean	threaded;
bool g_bLowPriorityThreads = false;

void * g_ThreadData[MAX_THREADS];
ThreadHandle_t g_ThreadHandles[MAX_THREADS];



/*
=============
GetThreadWork

=============
*/
int	GetThreadWork (void)
{
	int	r;

	ThreadLock ();

	if (dispatch == workcount)
	{
		ThreadUnlock ();
		return -1;
	}

	UpdatePacifier( (float)dispatch / workcount );

	r = dispatch;
	dispatch++;
	ThreadUnlock ();

	return r;
}


ThreadWorkerFn workfunction;

void ThreadWorkerFunction( int iThread, void *pUserData )
{
	int		work;

	while (1)
	{
		work = GetThreadWork ();
		if (work == -1)
			break;
		 
		workfunction( iThread, work );
	}
}

void RunThreadsOnIndividual (int workcnt, qboolean showpacifier, ThreadWorkerFn func)
{
	if (numthreads == -1)
		ThreadSetDefault ();
	
	workfunction = func;
	RunThreadsOn (workcnt, showpacifier, ThreadWorkerFunction);
}


/*
===================================================================

WIN32

===================================================================
*/

int		numthreads = -1;
CThreadMutex		crit;
static int enter;


void SetLowPriority() { }


void ThreadSetDefault (void)
{
	if (numthreads == -1)	// not set manually
	{
#if defined(_OSX)
        size_t len = 2;
        int mib[len];
        mib[0] = CTL_HW;
        size_t size;
        int physicalCPUS = 1, logicalCPUS = 1;
        
        sysctlnametomib("hw.physicalcpu", mib, &len);
        size = sizeof(physicalCPUS);
        sysctl( mib, len, &physicalCPUS, &size, NULL, 0 );
        
        sysctlnametomib("hw.logicalcpu", mib, &len);
        size = sizeof(logicalCPUS);
        sysctl( mib, len, &logicalCPUS, &size, NULL, 0 );
        
        numthreads = MIN( MAX( physicalCPUS, logicalCPUS ), MAX_THREADS );
#else
        Assert( !"implement ThreadSetDefault" );
        numthreads = 1;
#endif
	}

	Msg ("%i threads\n", numthreads);
}


void ThreadLock (void)
{
	if (!threaded)
		return;
	crit.Lock();
	if (enter)
		Error ("Recursive ThreadLock\n");
	enter = 1;
}

void ThreadUnlock (void)
{
	if (!threaded)
		return;
	if (!enter)
		Error ("ThreadUnlock without lock\n");
	enter = 0;
	crit.Unlock();
}


// This runs in the thread and dispatches a RunThreadsFn call.
DWORD InternalRunThreadsFn( void* pParameter )
{
	CRunThreadsData *pData = (CRunThreadsData*)pParameter;
	pData->m_Fn( pData->m_iThread, pData->m_pUserData );
	return 0;
}


void RunThreads_Start( RunThreadsFn fn, void *pUserData, ERunThreadsPriority ePriority )
{
	Assert( numthreads > 0 );
	threaded = true;

	if ( numthreads > MAX_TOOL_THREADS )
		numthreads = MAX_TOOL_THREADS;

	for ( int i=0; i < numthreads ;i++ )
	{
		g_RunThreadsData[i].m_iThread = i;
		g_RunThreadsData[i].m_pUserData = pUserData;
		g_RunThreadsData[i].m_Fn = fn;

		DWORD dwDummy;
        g_ThreadHandles[i] = CreateSimpleThread( (ThreadFunc_t)fn, pUserData );

		if ( ePriority == k_eRunThreadsPriority_UseGlobalState )
		{
			if( g_bLowPriorityThreads )
				ThreadSetPriority( g_ThreadHandles[i], CThread::PRIORITY_LOW );
		}
		else if ( ePriority == k_eRunThreadsPriority_Idle )
		{
			ThreadSetPriority( g_ThreadHandles[i], CThread::PRIORITY_LOW );
		}
	}
}


void RunThreads_End()
{
	for ( int i=0; i < numthreads; i++ )
		ThreadJoin( g_ThreadHandles[i] );

	threaded = false;
}
	

/*
=============
RunThreadsOn
=============
*/
void RunThreadsOn( int workcnt, qboolean showpacifier, RunThreadsFn fn, void *pUserData )
{
	int		start, end;

	start = Plat_FloatTime();
	dispatch = 0;
	workcount = workcnt;
	StartPacifier("");
	pacifier = showpacifier;

#ifdef _PROFILE
	threaded = false;
	(*func)( 0 );
	return;
#endif

	
	RunThreads_Start( fn, pUserData );
	RunThreads_End();


	end = Plat_FloatTime();
	if (pacifier)
	{
		EndPacifier(false);
		printf (" (%i)\n", end-start);
	}
}


