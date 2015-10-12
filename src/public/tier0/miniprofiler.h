//========= Copyright c 1996-2008, Valve Corporation, All rights reserved. ============
// This will contain things like helper functions to measure tick count of small pieces
// of code precisely; or measure performance counters (L2 misses, mispredictions etc.)
// on different hardware.
//=====================================================================================

// this class defines a section of code to measure

#ifndef TIER0_MINIPROFILER_HDR
#define TIER0_MINIPROFILER_HDR

#include "microprofiler.h"


#if !defined(_CERT) && ( defined( WIN32 ) || defined( _X360 ) || defined( _PS3 ) ) //	&& !defined(_LINUX)
#define ENABLE_HARDWARE_PROFILER 0
#else
#define ENABLE_HARDWARE_PROFILER 0
#endif


class CMiniProfiler;
class CLinkedMiniProfiler;

#ifdef TIER0_DLL_EXPORT
extern "C"
{
	DLL_EXPORT CMiniProfiler * g_pLastMiniProfiler;
	DLL_EXPORT uint32 g_nMiniProfilerFrame;
}
#else
DLL_IMPORT void PublishAll( CLinkedMiniProfiler * pList, uint32 nHistoryMax );
#if ENABLE_HARDWARE_PROFILER
DLL_IMPORT CMiniProfiler * g_pLastMiniProfiler;
#endif
#endif

#if ENABLE_HARDWARE_PROFILER

typedef CMicroProfilerSample CMiniProfilerSample;
class CMiniProfiler: public CMicroProfiler
{
public:
	uint32 m_numTimeBaseTicksInCallees; // this is the time to subtract from m_numTimeBaseTicks to get the "exclusive" time in this block
public:
	CMiniProfiler()
	{
		Reset();
	}

	void SubCallee( int numTimeBaseTicks )
	{
		m_numTimeBaseTicksInCallees += numTimeBaseTicks;
	}

	void Reset()
	{
		m_numTimeBaseTicks = 0;
		m_numCalls = 0;
		m_numTimeBaseTicksInCallees = 0;
	}

	DLL_CLASS_EXPORT  void Publish( const char *szMessage, ... );
};

#else

class CMiniProfilerSample
{
public:
	int GetElapsed()const
	{
		return 0;
	}
};
class CMiniProfiler
{
public:
	CMiniProfiler() {}
	void Begin() {}
	void End() {}
	void Add( int numTimeBaseTicks, int numCalls = 1 ) {}
	void Add( const CMiniProfilerSample &sample ) {}
	void SubCallee( int numTimeBaseTicks ) {}
	void Reset() {}
	void Damp( int shift = 1 ) {}
	void Publish( const char *szMessage, ... ) {}
};

#endif




class CMiniProfilerGuard: public CMiniProfilerSample
{
#if ENABLE_HARDWARE_PROFILER
	CMiniProfiler *m_pProfiler, *m_pLastProfiler;
	int m_numCallsToAdd;
#endif
public:
	CMiniProfilerGuard( CMiniProfiler *pProfiler, int numCallsToAdd = 1 )
	{
#if ENABLE_HARDWARE_PROFILER
		PREFETCH_CACHE_LINE( pProfiler, 0 );
		m_numCallsToAdd = numCallsToAdd;
		m_pProfiler = pProfiler;
		m_pLastProfiler = g_pLastMiniProfiler;
		g_pLastMiniProfiler = pProfiler;
#endif
	}
	~CMiniProfilerGuard()
	{
#if ENABLE_HARDWARE_PROFILER
		int nElapsed = GetElapsed();
		m_pProfiler->Add( nElapsed, m_numCallsToAdd );
		m_pLastProfiler->SubCallee( nElapsed );
		g_pLastMiniProfiler = m_pLastProfiler;
#endif
	}
};

class CMiniProfilerAntiGuard: public CMiniProfilerSample
{
#if ENABLE_HARDWARE_PROFILER
	CMiniProfiler *m_pProfiler;
#endif
public:
	CMiniProfilerAntiGuard( CMiniProfiler *pProfiler )
	{
#if ENABLE_HARDWARE_PROFILER
		m_pProfiler = pProfiler;
#endif
	}
	~CMiniProfilerAntiGuard()
	{
#if ENABLE_HARDWARE_PROFILER
		m_pProfiler->Add( -GetElapsed() );
#endif
	}
};



class CLinkedMiniProfiler: public CMiniProfiler
{
public:
#if ENABLE_HARDWARE_PROFILER
	CLinkedMiniProfiler *m_pNext, **m_ppPrev;
	const char *m_szName;
	uint m_nHistoryMax, m_nHistoryLength;
	CMiniProfiler *m_pHistory;
	uint32 m_nFrameHistoryBegins;
#endif
public:
	CLinkedMiniProfiler( const char *szName, CLinkedMiniProfiler**ppList )
	{
#if ENABLE_HARDWARE_PROFILER
		m_nFrameHistoryBegins = 0;
		m_pNext = *ppList;
		m_ppPrev = ppList;
		*ppList = this;
		m_szName = szName;
		m_pHistory = NULL;
		m_nHistoryLength = 0;
		m_nHistoryMax = 0;
#endif
	}


	~CLinkedMiniProfiler()
	{
#if ENABLE_HARDWARE_PROFILER
		// We need to remove miniprofiler from the list properly. This is an issue because we unload DLLs sometimes.
		*m_ppPrev = m_pNext; // that's it: we just remove this object from the list by linking previous object with the next
		if ( m_pNext )
			m_pNext->m_ppPrev = m_ppPrev;
#endif
	}

	void Publish( uint nHistoryMax );
	void PurgeHistory();
};

#endif
