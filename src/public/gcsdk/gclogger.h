//========= Copyright (c), Valve LLC, All rights reserved. ============
//
// Purpose:
//
// $NoKeywords: $
//=============================================================================

#ifndef GCLOGGER_H
#define GCLOGGER_H

namespace GCSDK
{

static const char *SPEW_SYSTEM_MISC =	"system";			// Misc system events (timers, etc.)
static const char *SPEW_JOB =	"job";						// for remote jobs, admin jobs, jobmgr, etc.???
static const char *SPEW_CONSOLE =	"console";
static const char *SPEW_GC =	"gc";						// for messages from the game coordinator
static const char *SPEW_SQL =	"sql";
static const char *SPEW_NETWORK =	"network";
static const char *SPEW_SHAREDOBJ =	"sharedobj";
static const char *SPEW_MICROTXN =	"microtxn";
static const char *SPEW_PROMO =	"promo";
static const char *SPEW_PKGITEM =	"pkgitem";
static const char *SPEW_ECONOMY =	"econ";
static const char *SPEW_LEADERBOARD = "leaderboard";


void EmitInfo( const char *pchGroupName, int iLevel, int iLevelLog, PRINTF_FORMAT_STRING const char *pchMsg, ... ); 
void EmitInfoV( const char *pchGroupName, int iLevel, int iLevelLog, const char *pchMsg, va_list vaArgs ); 

void EmitWarning( const char *pchGroupName, int iLevel, PRINTF_FORMAT_STRING const char *pchMsg, ... ); 

void EmitError( const char *pchGroupName, PRINTF_FORMAT_STRING const char *pchMsg, ... ); 

// Emit an assert-like error, generating a minidump
void EmitAssertError( const char *pchGroupName, PRINTF_FORMAT_STRING const char *pchMsg, ... ); 

} // namespace GCSDK

#endif // GCLOGGER_H
