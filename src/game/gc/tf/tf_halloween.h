 //========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//


#ifndef TFHALLOWEEN_H
#define TFHALLOWEEN_H
#ifdef _WIN32
#pragma once
#endif

class CTFGSSession;

/**
 * Run any Halloween logic for game sessions that are higher priority 
 */
void Halloween_ProcessPriorityGameSessions();

/**
 * Run any Halloween logic for the game session.
 * @param pGameSession
 */
void Halloween_Run( CTFGSSession *pGameSession );

/**
 * Server stopped running, so remove any reserved items.
 * @param pGameSession
 */
void Halloween_ServerStopped( CTFGSSession *pGameSession );

#endif // TFHALLOWEEN_H
