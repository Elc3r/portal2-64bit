#include "cbase.h"
// this system only exists if VPROF is enabled.
#ifdef VPROF_ENABLED

#include "asw_auto_perf.h"
#include "asw_gamerules.h"

#if defined( _WINDOWS )
	#undef INVALID_HANDLE_VALUE
	#include <winsock.h>
#elif defined( _GAMECONSOLE )
	#include "xbox/xbox_win32stubs.h"
#else // some unknown platform?
	#error("You need to declare some implementation of GetUserName() here.")
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

#pragma message("TODO: find a way to eliminate this class from memory when cvar is false.")
CASW_Auto_Perf g_ASW_AutoPerf; ///< singleton object

ConVar asw_auto_perf( "asw_auto_perf", "0", FCVAR_DEVELOPMENTONLY, "Automatically dump a vprof report when framerate drops below this" );
ConVar asw_auto_perf_verbose( "asw_auto_perf_verbose", "0", FCVAR_DEVELOPMENTONLY, "Print vprof hierarchy along with other reports" );
ConVar asw_auto_perf_out_directory( "asw_auto_perf_out_directory", "", FCVAR_DEVELOPMENTONLY, "Directory into which to write the auto perf files. (TEMPORARILY DEPRECATED)" );
ConVar asw_auto_perf_min_secs_report( "asw_auto_perf_min_secs_report", "6.0f", FCVAR_DEVELOPMENTONLY, "A bad perf spot must last for this many seconds before a report is written." );


DEFINE_LOGGING_CHANNEL_NO_TAGS( LOG_GENERAL, "General" );

// constants
#define MIN_SECONDS_FOR_REPORT  asw_auto_perf_min_secs_report.GetInt() //< perf must be bad for this long before emitting a report.
#define AUTO_PERF_HYSTERIESIS 0.66f
#define AUTO_PERF_MIN_INTERVAL_BETWEEN_REPORTS 10.f

CASW_Auto_Perf::CASW_Auto_Perf() : 
	CAutoGameSystemPerFrame("ASW_Auto_Perf"), 
	m_bIsRecording(false)
{

}

void CASW_Auto_Perf::LevelInitPostEntity()
{
	m_flPrevFrame = Plat_FloatTime(); // initialize to something useful
}

void CASW_Auto_Perf::Update( float frametime )
{
	if ( !asw_auto_perf.GetBool() || ASWGameRules()->GetGameState() != ASW_GS_INGAME  )
	{
		if ( m_bIsRecording )
		{
			// stop recording.
			StopRecording();
		}

		return;
	}

	const double flRealCurtime = Plat_FloatTime(); // don't repeat the call to Plat_FloatTime (ain't cheap)
	double realframetime = flRealCurtime - m_flPrevFrame; // ignore host_timescale etc, go by wall clock
	realframetime = fsel( realframetime, realframetime, 0.000001f ); // prevent divide by zero (even though IEEE754 says op below would be +INF and subsequent comparisons fine)
	float flInstantFramerate = 1.0f / realframetime;  // framerate for this frame. 

	bool bFramerateOverThreshold = flInstantFramerate > FPSThreshold(); // this is good

	// the "high" signal means under threshold previously (like a signal wire in a watchdog circuit)
	if ( bFramerateOverThreshold && m_bSignalHigh )
	{
		m_bSignalHigh = false;
		m_flFallingEdgeTime = flRealCurtime;
	}
	else if ( !bFramerateOverThreshold && !m_bSignalHigh )
	{
		m_bSignalHigh = true;
		m_flRisingEdgeTime = flRealCurtime;
	}

	if ( m_bIsRecording )
	{
		if ( bFramerateOverThreshold )
		{
			if ( flRealCurtime - m_flFallingEdgeTime > AUTO_PERF_HYSTERIESIS )
			{
				if ( flRealCurtime - m_flStartRecordingTime >= MIN_SECONDS_FOR_REPORT )
				{
					EmitReport( asw_auto_perf_verbose.GetBool() );
				}
			StopRecording();	
			}
		}
		// else if we're recording and framerate still below thresh, keep recording.
	}
	else
	{
		if ( !bFramerateOverThreshold  ) // don't record transient one-off hitches
		{
			// don't start recording again after having just stopped 
			if ( flRealCurtime - m_flLastReportTime > AUTO_PERF_MIN_INTERVAL_BETWEEN_REPORTS && 
				 flRealCurtime - m_flRisingEdgeTime > AUTO_PERF_HYSTERIESIS )
			{
				StartRecording();
			}
		}
	}

	m_flPrevFrame = flRealCurtime;
}

void CASW_Auto_Perf::StartRecording()
{
	AssertMsg( !g_VProfCurrentProfile.IsEnabled(), "AutoPerf enabled recording when it was already on\n" );

	engine->ClientCmd_Unrestricted("vprof_on");

	m_flStartRecordingTime = Plat_FloatTime();

	m_bIsRecording = true;
}

void CASW_Auto_Perf::StopRecording()
{
	AssertMsg( g_VProfCurrentProfile.IsEnabled(), "AutoPerf disabled recording when it was not on\n" );

	engine->ClientCmd_Unrestricted("vprof_off");
	g_VProfCurrentProfile.Reset();

	m_bIsRecording = false;
}

namespace // don't let this definition leak out into other modules
{
	// simple class to force a logging channel to a file
#ifndef _GAMECONSOLE
	class MsgLogger
	{
	public:
		MsgLogger( const char *pFilename, const char *pPathId = NULL ) : m_logFile(INVALID_LOGGING_FILE_HANDLE)
		{
			m_logFile = filelogginglistener->BeginLoggingToFile( pFilename, "w", pPathId );
			filelogginglistener->AssignLogChannel( LOG_GENERAL, m_logFile );
		}

		~MsgLogger()
		{
			if ( m_logFile != INVALID_LOGGING_FILE_HANDLE )
			{
				filelogginglistener->EndLoggingToFile( m_logFile );
			}
		}

	protected:
		LoggingFileHandle_t m_logFile;
	};
#else // dummy version for 360
	class MsgLogger
	{
	public:
		MsgLogger( const char *pFilename ) {};
	};
#endif
}

void CASW_Auto_Perf::EmitReport( bool bWithHierarchy )
{
	g_VProfCurrentProfile.Pause();

	// make a temporary filename unique to player and time
	bool bDirectorySpecified = asw_auto_perf_out_directory.GetRawValue().m_StringLength > 0;

	char username[64] = {0};
	DWORD usernameLength = sizeof(username) - 1;
	GetUserName( username, &usernameLength );

	char szFileName[MAX_PATH] = {0};
	char szFullPath[MAX_PATH] = {0};
	struct tm timeinfo;
	Plat_GetLocalTime( &timeinfo );
	int fileLen = V_snprintf( szFileName, MAX_PATH, "autoperf_%s__%2d_%3d_%2d_%2d_%2d.txt", 
		username, 
		timeinfo.tm_year % 100, timeinfo.tm_yday, timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec );
	fileLen;
	if ( bDirectorySpecified )
	{
		V_strncpy( szFullPath, asw_auto_perf_out_directory.GetString(), MAX_PATH );
		V_AppendSlash( szFullPath, MAX_PATH );
		V_strncat( szFullPath, szFileName, MAX_PATH );
	}

	MsgLogger logfile( szFullPath ); // RAII, sets logging msg to file

	g_VProfCurrentProfile.OutputReport( bWithHierarchy ? VPRT_HIERARCHY : (VPRT_FULL & ~VPRT_HIERARCHY) );
	g_VProfCurrentProfile.Resume();

	m_flLastReportTime = Plat_FloatTime();
}

#endif // VPROF_ENABLED
// end file