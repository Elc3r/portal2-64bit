//===== Copyright 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: 
//
//===========================================================================//

#include "quakedef.h"
#include <assert.h>
#include "engine_launcher_api.h"
#include "iengine.h"
#include "ivideomode.h"
#include "igame.h"
#include "vmodes.h"
#include "modes.h"
#include "sys.h"
#include "host.h"
#include "keys.h"
#include "cdll_int.h"
#include "host_state.h"
#include "cdll_engine_int.h"
#include "sys_dll.h"
#include "tier0/vprof.h"
#include "profile.h"
#include "gl_matsysiface.h"
#include "vprof_engine.h"
#include "server.h"
#include "cl_demo.h"
#include "toolframework/itoolframework.h"
#include "toolframework/itoolsystem.h"
#include "inputsystem/iinputsystem.h"
#include "gl_cvars.h"
#include "filesystem_engine.h"
#ifndef DEDICATED
#include "vgui_baseui_interface.h"
#endif
#include "tier0/etwprof.h"
#ifdef _PS3
#include <sysutil/sysutil_sysparam.h>
#endif

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


//-----------------------------------------------------------------------------
// Forward declarations
//-----------------------------------------------------------------------------
void Sys_ShutdownGame( void );
int Sys_InitGame( CreateInterfaceFn appSystemFactory, 
			char const* pBaseDir, void *pwnd, int bIsDedicated );

// sleep time when not focus
#define NOT_FOCUS_SLEEP	50

#define DEFAULT_FPS_MAX	300
static int s_nDesiredFPSMax = DEFAULT_FPS_MAX;
static bool s_bFPSMaxDrivenByPowerSavings = false;

//-----------------------------------------------------------------------------
// ConVars and ConCommands
//-----------------------------------------------------------------------------
static void fps_max_callback( IConVar *var, const char *pOldValue, float flOldValue )
{
	// Only update s_nDesiredFPSMax when not driven by the mat_powersavingsmode ConVar (see below)
	if ( !s_bFPSMaxDrivenByPowerSavings )
	{
		s_nDesiredFPSMax = ( (ConVar *)var)->GetInt();
	}
}
ConVar fps_max( "fps_max", STRINGIFY( DEFAULT_FPS_MAX ), FCVAR_NONE, "Frame rate limiter", fps_max_callback );

// When set, this ConVar (typically driven from the advanced video settings) will drive fps_max (see above) to
// half of the refresh rate, if the user hasn't otherwise set fps_max (via console, commandline etc)
static void mat_powersavingsmode_callback( IConVar *var, const char *pOldValue, float flOldValue )
{
	s_bFPSMaxDrivenByPowerSavings = true;
	int nRefresh = s_nDesiredFPSMax;

	if ( ( (ConVar *)var)->GetBool() )
	{
		MaterialVideoMode_t mode;
		materials->GetDisplayMode( mode );
		nRefresh = MAX( 30, ( mode.m_RefreshRate + 1 ) >> 1 ); // Half of display refresh rate (min of 30Hz)
	}

	fps_max.SetValue( nRefresh );
	s_bFPSMaxDrivenByPowerSavings = false;
}
static ConVar mat_powersavingsmode( "mat_powersavingsmode", "0", FCVAR_ARCHIVE, "Power Savings Mode", mat_powersavingsmode_callback );

ConVar sleep_when_meeting_framerate( "sleep_when_meeting_framerate", IsGameConsole() ? "0" : "1", FCVAR_NONE, "Sleep instead of spinning if we're meeting the desired framerate." );
ConVar sleep_when_meeting_framerate_headroom_ms( "sleep_when_meeting_framerate_headroom_ms", IsPlatformWindowsPC() ? "2.25" : "1.25", FCVAR_NONE, "Only sleep if the current frame has at least this much time remaining, otherwise spin." );

static ConVar fps_max_splitscreen( "fps_max_splitscreen", STRINGIFY( DEFAULT_FPS_MAX ), 0, "Frame rate limiter, splitscreen" );
static ConVar async_serialize( "async_serialize", "0", 0, "Force async reads to serialize for profiling" );
#define ShouldSerializeAsync() async_serialize.GetBool()

static ConVar vx_do_not_throttle_events( "vx_do_not_throttle_events", "0", 0, "Force VXConsole updates every frame; smoother vprof data on PS3 but at a slight (~0.2ms) perf cost." );


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CEngine : public IEngine
{
public:
					CEngine( void );
	virtual			~CEngine( void );

	bool			Load( bool dedicated, const char *basedir );

	virtual void	Unload( void );
	virtual EngineState_t GetState( void );
	virtual void	SetNextState( EngineState_t iNextState );

	void			Frame( void );

	float			GetFrameTime( void );
	float			GetCurTime( void );
	
	bool			TrapKey_Event( ButtonCode_t key, bool down );
	void			TrapMouse_Event( int buttons, bool down );

	void			StartTrapMode( void );
	bool			IsTrapping( void );
	bool			CheckDoneTrapping( ButtonCode_t& key );

	int				GetQuitting( void );
	void			SetQuitting( int quittype );

private:
	bool			FilterTime( float t, float &flMinFrameTime );

	int				m_nQuitting;

	EngineState_t	m_nDLLState;
	EngineState_t	m_nNextDLLState;

	double			m_flCurrentTime;
	float			m_flFrameTime;
	double			m_flPreviousTime;
	float			m_flFilteredTime;
#ifdef _GAMECONSOLE
	float           m_flTimeSinceLastXBXProcessEventsCall;
#endif

};

static CEngine g_Engine;

IEngine *eng = ( IEngine * )&g_Engine;
//IEngineAPI *engine = NULL;


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CEngine::CEngine( void )
{
	m_nDLLState			= DLL_INACTIVE;
	m_nNextDLLState		= DLL_INACTIVE;

	m_flCurrentTime		= 0.0;
	m_flFrameTime		= 0.0f;
	m_flPreviousTime	= 0.0;
	m_flFilteredTime	= 0.0f;
#ifdef _GAMECONSOLE
	m_flTimeSinceLastXBXProcessEventsCall = 1.0e19;			// make ti call on first frame
#endif

	m_nQuitting			= QUIT_NOTQUITTING;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CEngine::~CEngine( void )
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEngine::Unload( void )
{
	Sys_ShutdownGame();

	m_nDLLState			= DLL_INACTIVE;
	m_nNextDLLState		= DLL_INACTIVE;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CEngine::Load( bool dedicated, const char *rootdir )
{
	bool success = false;

	// Activate engine
	// NOTE: We must bypass the 'next state' block here for initialization to work properly.
	m_nDLLState = m_nNextDLLState = DLL_ACTIVE;

	if ( Sys_InitGame( 
		g_AppSystemFactory,
		rootdir, 
		game->GetMainWindowAddress(), 
		dedicated ) )
	{
		success = true;

		UpdateMaterialSystemConfig();
	}

	return success;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : dt - 
// Output : Returns true on success, false on failure.
//-----------------------------------------------------------------------------
bool CEngine::FilterTime( float dt, float &flMinFrameTime )
{
	flMinFrameTime = 0.0f;

	// Dedicated's tic_rate regulates server frame rate.  Don't apply fps filter here.
	// Only do this restriction on the client. Prevents clients from accomplishing certain
	// hacks by pausing their client for a period of time.
	if ( IsPC() && !sv.IsDedicated() && !CanCheat() && ( fps_max.GetFloat() < 30 ) && !Host_IsSinglePlayerGame() )
	{
		// Don't do anything if fps_max=0 (which means it's unlimited).
		if ( fps_max.GetFloat() != 0.0f )
		{
			Warning( "sv_cheats is 0 and fps_max is being limited to a minimum of 30 (or set to 0).\n" );
			fps_max.SetValue( 30.0f );
		}
	}

	float fps = fps_max.GetFloat();
#ifdef _GAMECONSOLE
	static bool bInitializedFpsMax;
	static float flRefreshRate = 0;
	if ( !bInitializedFpsMax )
	{
		bInitializedFpsMax = true;
		{
		#ifdef _X360
			XVIDEO_MODE videoMode;
			XGetVideoMode( &videoMode );
			flRefreshRate = videoMode.RefreshRate;
		#elif defined( _PS3 )
			CellVideoOutState videoOutState;
			if ( cellVideoOutGetState( CELL_VIDEO_OUT_PRIMARY, 0, &videoOutState) >= CELL_OK )
			{
				struct { int rrFlag; float flRate; }
				arrRefreshRates[] = {
					{ CELL_VIDEO_OUT_REFRESH_RATE_59_94HZ, 59.94f },
					{ CELL_VIDEO_OUT_REFRESH_RATE_60HZ, 60.00f },
					{ CELL_VIDEO_OUT_REFRESH_RATE_50HZ, 50.00f },
					{ CELL_VIDEO_OUT_REFRESH_RATE_30HZ, 30.00f },
				};
				for ( int jj = 0; jj < ARRAYSIZE( arrRefreshRates ); ++ jj )
				{
					if ( arrRefreshRates[jj].rrFlag & videoOutState.displayMode.refreshRates )
					{
						flRefreshRate = arrRefreshRates[jj].flRate;
						break;
					}
				}
				if ( !flRefreshRate )
				{
					Warning( "Failed to determine PS3 video out refresh rate, assuming 59.94 Hz\n" );
					flRefreshRate = 59.94f;
				}
			}
			else
			{
				bInitializedFpsMax = false;
			}
		#else
			#error
		#endif
		}
		if ( flRefreshRate > 49 )
		{
			float fpsMax = flRefreshRate / 2.0f, fpsSplitscreenMax = flRefreshRate / 2.0f;
			DevMsg( "Setting fps_max to %f and fps_splitscreen_max to %f (from defaults of %f/%f ) to match refresh rate of %f\n", fpsMax, fpsSplitscreenMax, fps_max.GetFloat(), fps_max_splitscreen.GetFloat(), flRefreshRate );
			fps_max.SetValue( fpsMax );
			fps_max_splitscreen.SetValue( fpsSplitscreenMax );
		}
	}

	bool bSplitscreen = false;
	// Need a smarter way of doing this
	for ( int i = 1; i < splitscreen->GetNumSplitScreenPlayers(); i++ )
	{
		if ( splitscreen->IsValidSplitScreenSlot( i ) )
		{
			bSplitscreen = true;
			break;
		}
	}

	if ( !bSplitscreen )
	{
		fps = fps_max.GetFloat();
	}
	else
	{
		fps = fps_max_splitscreen.GetFloat();
	}
#endif

#ifdef _PS3
	{
		int nPresentFrequency = 1;
		if ( fps > 1.0f )
		{
			nPresentFrequency = int( (flRefreshRate + 1.0) / fps );
			nPresentFrequency = MAX( 1, nPresentFrequency );
		}
		g_pMaterialSystem->SetFlipPresentFrequency( nPresentFrequency );
	}
#endif
	if ( fps > 0.0f )
	{
		// Limit fps to withing tolerable range
//		fps = max( MIN_FPS, fps ); // red herring - since we're only checking if dt < 1/fps, clamping against MIN_FPS has no effect
		fps = MIN( MAX_FPS, fps );

		float minframetime = 1.0 / fps;
		
		flMinFrameTime = minframetime;

		if (
#if !defined(DEDICATED)
		    !demoplayer->IsPlayingTimeDemo() && 
#endif
			!g_bDedicatedServerBenchmarkMode && 
			dt < minframetime )
		{
			// framerate is too high
			return false;
		}
	}

	return true;
}

extern void PS3_PollSaveSystem();
//-----------------------------------------------------------------------------
// Purpose: 
// Output : int
//-----------------------------------------------------------------------------
void CEngine::Frame( void )
{
	// yield the CPU for a little while when paused, minimized, or not the focus
	// FIXME:  Move this to main windows message pump?
	if ( IsPC() && !game->IsActiveApp() && !sv.IsDedicated() )
	{
		g_pInputSystem->SleepUntilInput( NOT_FOCUS_SLEEP );
	}

	// Get current time
	m_flCurrentTime	= Sys_FloatTime();

	// Determine dt since we last checked
	float dt = m_flCurrentTime - m_flPreviousTime;

#ifdef _GAMECONSOLE
#define XBOX_PROCESS_EVENTS_MAXINTERVAL  0.2 				// 1/5 sec
		// handle Xbox system messages process xbox events occasionally. every frame is too often -
		// makes this code add up to something
		m_flTimeSinceLastXBXProcessEventsCall += MAX( 0, dt );
		if ( m_flTimeSinceLastXBXProcessEventsCall > XBOX_PROCESS_EVENTS_MAXINTERVAL || vx_do_not_throttle_events.GetBool() )
		{
			XBX_ProcessEvents();
			XBX_DispatchEventsQueue();
			m_flTimeSinceLastXBXProcessEventsCall = 0.;
		}
#endif

	// Remember old time
	m_flPreviousTime = m_flCurrentTime;

	// Accumulate current time delta into the true "frametime"
	m_flFrameTime += dt;

	// If the time is < 0, that means we've restarted. 
	// Set the new time high enough so the engine will run a frame
	if ( m_flFrameTime < 0.0f )
		return;

	// If the frametime is still too short, don't pass through
	float flMinFrameTime;
	if ( !FilterTime( m_flFrameTime, flMinFrameTime ) )
	{
		if ( !IsGameConsole() && sleep_when_meeting_framerate.GetInt() )
		{
			// Only sleep if we have enough headroom to do so in the current frame, because the variance of Sleep( 1 ) is 
			// still pretty high (even after we reduce the system's timer resolution to ~1ms by calling timeBeginPeriod).
			// So we'll use high variance Sleep( 1 )'s to fill up the frame's time up to some safe point, then spin the rest of the way.
			// Not doing this causes our overall frame time's to vary too much.
			float flHeadroomTime = sleep_when_meeting_framerate_headroom_ms.GetFloat() / 1000.0f;
			if ( ( flMinFrameTime - m_flFrameTime ) >= flHeadroomTime )
			{
				// If we are meeting our frame rate then go idle for a millisecond
				// to avoid wasting power and to let other threads/processes run.
				ThreadSleep( 1 );
			}
		}
		m_flFilteredTime += dt;
		return;
	}

	if ( ShouldSerializeAsync() )
	{
		static ConVar *pSyncReportConVar = g_pCVar->FindVar( "fs_report_sync_opens" );
		bool bReportingSyncOpens = ( pSyncReportConVar && pSyncReportConVar->GetInt() );
		int reportLevel = 0;
		if ( bReportingSyncOpens )
		{
			reportLevel = pSyncReportConVar->GetInt();
			pSyncReportConVar->SetValue( 0 );
		}
		g_pFileSystem->AsyncFinishAll();
		if ( bReportingSyncOpens )
		{
			pSyncReportConVar->SetValue( reportLevel );
		}
	}

#ifdef VPROF_ENABLED
	PreUpdateProfile( m_flFilteredTime );
#endif
	
	// Reset swallowed time...
	m_flFilteredTime = 0.0f;

#ifndef DEDICATED
	if ( !sv.IsDedicated() )
	{
		ClientDLL_FrameStageNotify( FRAME_START );
	}
#endif

#ifdef VPROF_ENABLED
	PostUpdateProfile();
#endif

	ETWRenderFrameMark( sv.IsDedicated() );

	{ // profile scope

	VPROF_BUDGET( "CEngine::Frame", VPROF_BUDGETGROUP_OTHER_UNACCOUNTED );


	switch( m_nDLLState )
	{
	case DLL_PAUSED:			// paused, in hammer
	case DLL_INACTIVE:			// no dll
		break;

	case DLL_ACTIVE:			// engine is focused
	case DLL_CLOSE:				// closing down dll
	case DLL_RESTART:			// engine is shutting down but will restart right away
		// Run the engine frame
		HostState_Frame( m_flFrameTime );
		break;
	}

	// Has the state changed?
	if ( m_nNextDLLState != m_nDLLState )
	{
		m_nDLLState = m_nNextDLLState;

		// Do special things if we change to particular states
		switch( m_nDLLState )
		{
		case DLL_CLOSE:
			SetQuitting( QUIT_TODESKTOP );
			break;
		case DLL_RESTART:
			SetQuitting( QUIT_RESTART );
			break;
		}
	}

	} // profile scope

	// Reset for next frame
	m_flFrameTime = 0.0f;

#if defined( VPROF_ENABLED ) && defined( VPROF_VXCONSOLE_EXISTS )
	UpdateVXConsoleProfile();
#endif
	// reload dlls that are marked for reload; currently for debug purposes only
#ifdef ENGINE_MANAGES_VJOBS
	extern void ReloadDlls();
	ReloadDlls();
#endif
}



//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CEngine::EngineState_t CEngine::GetState( void )
{
	return m_nDLLState;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEngine::SetNextState( EngineState_t iNextState )
{
	m_nNextDLLState = iNextState;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
float CEngine::GetFrameTime( void )
{
	return m_flFrameTime;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
float CEngine::GetCurTime( void )
{
	return m_flCurrentTime;
}


//-----------------------------------------------------------------------------
// Purpose: Flag that we are in the process of quiting
//-----------------------------------------------------------------------------
void CEngine::SetQuitting( int quittype )
{
	m_nQuitting = quittype;
}


//-----------------------------------------------------------------------------
// Purpose: Check whether we are ready to exit
//-----------------------------------------------------------------------------
int CEngine::GetQuitting( void )
{
	return m_nQuitting;
}
