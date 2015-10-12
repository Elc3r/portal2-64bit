//========= Copyright (c), Valve LLC, All rights reserved. ============
//
// Purpose:
//
// $NoKeywords: $
//=============================================================================


#include "stdafx.h"
#include "steamextra/gamecoordinator/igamecoordinatorhost.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static char const * const g_pchLoggerVprofNode = "Logger";

namespace GCSDK
{

int g_nMaxSpewLevel = 3;
int g_nMaxLogLevel = 3;

//-----------------------------------------------------------------------------
// Purpose: Sends an event back to the GC host for logging
// Input:	pchGroupName - group to log to
//			spewType - the type of the message
//			iLevel - level of spew ( 0..4 )
//			iLevelLog - level for logging
//			pchMsg - printf format
//-----------------------------------------------------------------------------
void EmitBaseMessageV( const char *pchGroupName, SpewType_t spewType, int iSpewLevel, int iLevelLog, const char *pchMsg, va_list vaArgs )
{
	// filter spew on the GC in the simplest way possible for now
	if( iSpewLevel > g_nMaxSpewLevel && iLevelLog > g_nMaxLogLevel )
		return;

	char *pchBuf = GetPchTempTextBuffer();
	Q_vsnprintf(pchBuf, GetCchTempTextBuffer(), pchMsg, vaArgs );

	VPROF_BUDGET( "GCHost", VPROF_BUDGETGROUP_STEAM );
#ifdef GC
	{
		VPROF_BUDGET( "GCHost - EmitMessage", VPROF_BUDGETGROUP_STEAM );
		GGCHost()->EmitMessage( pchGroupName, spewType, iSpewLevel, iLevelLog, pchBuf );
	}
#else
	// TODO: Actually log it
	DevMsg( "%s", pchBuf );
#endif
}


//-----------------------------------------------------------------------------
// Purpose: Sends an event through the system
// Input:	pchGroupName - group to log to
//			iLevel - level of spew ( 0..4 )
//			iLevelLog - level for logging
//			pchMsg - printf format
//-----------------------------------------------------------------------------
void EmitInfo( const char *pchGroupName, int iSpewLevel, int iLevelLog, const char *pchMsg, ... )
{
//	VPROF_BUDGET( g_pchLoggerVprofNode, VPROF_BUDGETGROUP_LOGGER );
	va_list args;
	va_start( args, pchMsg );
	EmitInfoV( pchGroupName, iSpewLevel, iLevelLog, pchMsg, args );
	va_end( args );
}

void EmitInfoV( const char *pchGroupName, int iSpewLevel, int iLevelLog, const char *pchMsg, va_list vaArgs )
{
//	VPROF_BUDGET( g_pchLoggerVprofNode, VPROF_BUDGETGROUP_LOGGER );
	EmitBaseMessageV( pchGroupName, SPEW_MESSAGE, iSpewLevel, iLevelLog, pchMsg, vaArgs );
}

//-----------------------------------------------------------------------------
// Purpose: Sends an event through the system
// Input:	pchGroupName - group to log to
//			iLevel - level of spew ( 0..4 )
//			pchMsg - printf format
//-----------------------------------------------------------------------------
void EmitWarning( const char *pchGroupName, int iLevel, const char *pchMsg, ... )
{
//	VPROF_BUDGET( g_pchLoggerVprofNode, VPROF_BUDGETGROUP_LOGGER );
	va_list args;
	va_start( args, pchMsg );
	EmitBaseMessageV( pchGroupName, SPEW_WARNING, iLevel, LOG_ALWAYS, pchMsg, args );
	va_end( args );
}


//-----------------------------------------------------------------------------
// Purpose: Sends an event through the system
// Input:	pchGroupName - group to log to
//			pchMsg - printf format
//-----------------------------------------------------------------------------
void EmitError( const char *pchGroupName, const char *pchMsg, ... )
{
//	VPROF_BUDGET( g_pchLoggerVprofNode, VPROF_BUDGETGROUP_LOGGER );
	va_list args;
	va_start( args, pchMsg );
	EmitBaseMessageV( pchGroupName, SPEW_ERROR, SPEW_ALWAYS, LOG_ALWAYS, pchMsg, args );
	va_end( args );
}

//-----------------------------------------------------------------------------
// Purpose: Sends an event through the system
// Input:	pchGroupName - group to log to
//			pchMsg - printf format
//-----------------------------------------------------------------------------
void EmitAssertError( const char *pchGroupName, const char *pchMsg, ... )
{
//	VPROF_BUDGET( g_pchLoggerVprofNode, VPROF_BUDGETGROUP_LOGGER );
	va_list args;
	va_start( args, pchMsg );
	EmitBaseMessageV( pchGroupName, SPEW_ASSERT, SPEW_ALWAYS, LOG_ALWAYS, pchMsg, args );
	va_end( args );
}

} // namespace GCSDK
