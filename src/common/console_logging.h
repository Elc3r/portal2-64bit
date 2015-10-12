//============ Copyright (c) Valve Corporation, All rights reserved. ============
//
// Console logging helper class.
//
//===============================================================================

#ifndef CONSOLE_LOGGING_H
#define CONSOLE_LOGGING_H

#if defined( COMPILER_MSVC )
#pragma once
#endif

#include "tier0/logging.h"
#include "interfaces/interfaces.h"

class CConsoleLoggingListener : public ILoggingListener
{
public:
	virtual void Log( const LoggingContext_t *pContext, const tchar *pMessage )
	{
		if ( ( pContext->m_Flags & LCF_DO_NOT_ECHO ) != 0 )
		{
			return;
		}

		switch( pContext->m_Severity)
		{
		case LS_ASSERT:
			g_pCVar->ConsoleColorPrintf( Color( 255, 192, 0, 255 ), pMessage );
			break;

		case LS_ERROR:
			g_pCVar->ConsoleColorPrintf( Color( 255, 0, 0, 255 ), pMessage );
			break;

		case LS_WARNING:
			g_pCVar->ConsoleColorPrintf( Color( 192, 192, 0, 255 ), pMessage );
			break;

		case LS_MESSAGE:
			{
				Color c = pContext->m_Color == UNSPECIFIED_LOGGING_COLOR ? Color( 255, 255, 255, 255 ) : pContext->m_Color;
				if ( LoggingSystem_HasTag( pContext->m_ChannelID, "Developer" ) )
					g_pCVar->ConsoleDPrintf( pMessage );
				else
					g_pCVar->ConsoleColorPrintf( c, pMessage );
			}
			break;
		}

	}
};

#endif // CONSOLE_LOGGING_H