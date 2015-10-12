//========= Copyright (c) Valve Corporation, All rights reserved. ============
//
// this is even smaller profiler than miniprofiler: there is no linking or bookkeeping
// of any kind, it's just to throw in quick profilers that don't mess with code speed
// even in CERT builds
//
#ifndef TIER0MICROPROFILERHDR
#define TIER0MICROPROFILERHDR

#include <tier0/cache_hints.h>
#include <tier0/dbg.h>




// define this to 1 to enable microprofiler; 2 to enable miniprofiler
#define ENABLE_MICRO_PROFILER 0








#ifdef IS_WINDOWS_PC
#include <intrin.h>	// get __rdtsc
#endif


#if defined(_LINUX) || defined( OSX )
inline int GetTimebaseRegister( void )
{
	unsigned long long int nRet;
	__asm__ volatile (".byte 0x0f, 0x31" : "=A" (nRet));
	return ( int ) nRet;
}

#else
inline int GetTimebaseRegister()
{
#if defined( _X360 )
	return __mftb32(); // X360: ~64 CPU ticks resolution
#elif defined( _PS3 )
	// The timebase frequency on PS/3 is 79.8 MHz, see sys_time_get_timebase_frequency()
	// this works out to 40.10025 clock ticks per timebase tick
	return __mftb();
#elif defined( OSX )
	return GetTimebaseRegister();
#else
	return __rdtsc();
#endif
}
#endif



#if ENABLE_MICRO_PROFILER > 0

class CMicroProfilerSample
{
	int m_nTimeBaseBegin;       // time base is kept here instead of using -= and += for better reliability and to avoid a cache miss at the beginning of the profiled section

public:
	CMicroProfilerSample()
	{
		m_nTimeBaseBegin = GetTimebaseRegister();
	}

	int GetElapsed()const
	{
		return GetTimebaseRegister() - m_nTimeBaseBegin;
	}
};




class CMicroProfiler
{
public:
	// numTicks is 
	uint32 m_numTimeBaseTicks;	 // this will be totally screwed between Begin() and End()
	uint32 m_numCalls;
public:
	CMicroProfiler()
	{
		Reset();
	}


	void Begin()
	{
		m_numTimeBaseTicks -= GetTimebaseRegister();
	}

	void End()
	{
		m_numTimeBaseTicks += GetTimebaseRegister();
		m_numCalls ++;
	}


	void Add(int numTimeBaseTicks, int numCalls = 1)
	{
		m_numTimeBaseTicks += numTimeBaseTicks;
		m_numCalls += numCalls;
	}

	void Add(const CMicroProfilerSample &sample)
	{
		Add( sample.GetElapsed() );
	}

	void Reset()
	{
		m_numTimeBaseTicks = 0;
		m_numCalls = 0;
	}

	void Damp(int shift = 1)
	{
		m_numTimeBaseTicks >>= shift;
		m_numCalls >>= shift;
	}
	
	void Print( const char * pPrefix )const
	{
		if( m_numCalls )
		{
			Msg( "%5.2f ms = %5.0f * %5d, %s\n", GetTotalMilliseconds(), GetAverageTicks(), m_numCalls, pPrefix );
		}
	}
	void PrintAndReset( const char * pPrefix )
	{
		Print( pPrefix );
		Reset();
	}
	
	float GetTotalMilliseconds()const { return m_numTimeBaseTicks / 79800.0 ; }
	float GetAverageTicks() const { return m_numTimeBaseTicks * 40.1f / m_numCalls; }
};

class CMicroProfilerGuard: public CMicroProfilerSample
{
	CMicroProfiler *m_pProfiler;
public:
	CMicroProfilerGuard( CMicroProfiler *pProfiler )
	{
		m_pProfiler = pProfiler;
	}
	~CMicroProfilerGuard()
	{
		m_pProfiler->Add( GetElapsed() );
	}
};
#define MICRO_PROFILE( MP ) CMicroProfilerGuard localAutoMpg( &( MP ) )

#else


class CMicroProfilerSample
{public:
	CMicroProfilerSample(){}
	int GetElapsed()const{ return 0;}
};




class CMicroProfiler
{ public:
	CMicroProfiler(){}
	void Begin(){}
	void End(){}
	void Add(int numTimeBaseTicks, int numCalls = 1){}
	void Add(const CMicroProfilerSample &sample){}
	void Reset(){}
	void Damp(int shift = 1){}
	void Print( const char * pPrefix )const{}
	void PrintAndReset( const char * pPrefix ){}
	float GetTotalMilliseconds()const { return 0; }
	float GetAverageTicks() const { return 0; }
};

class CMicroProfilerGuard: public CMicroProfilerSample
{
public:
	CMicroProfilerGuard( CMicroProfiler *pProfiler ){}
	~CMicroProfilerGuard(){}
};

#define MICRO_PROFILE( MP ) 
#endif


#endif