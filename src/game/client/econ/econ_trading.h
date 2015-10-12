 //========= Copyright © 2010, Valve LLC, All rights reserved. ============
//
// Purpose: Interface for the client to interact with the CTradingSession
//
// $NoKeywords: $
//=============================================================================

#ifndef TF_TRADING_H
#define TF_TRADING_H
#ifdef _WIN32
#pragma once
#endif

class CTradingSession;
class CEconItemView;

/**
 * @return CTradingSession the trading session from the client's POV
 */
CTradingSession& Trading_GetLocalSession();

/**
 * @return CSteamID of the client
 */
CSteamID Trading_GetLocalPlayerSteamID();

/**
 * Request a trade session with the player by player index (i.e. in the same game)
 * @param iPlayerIdx
 */
void Trading_RequestTrade( int iPlayerIdx );

/**
 * Request a trade session with the player by CSteamID
 * @param steamID
 */
void Trading_RequestTrade( const CSteamID &steamID );

/**
 * Sets the item in the trade offer at the given position, moving it if necessary
 * @param pItem
 * @param bShowcase
 */
void Trading_SetItem( CEconItemView *pItem, uint8 unPosition, bool bShowcase );

/**
 * Remove the indicated item from the trade offer
 * @param pItem
 * @param bShowcase
 */
void Trading_RemoveItem( CEconItemView *pItem );

/**
 * Toggle trade readiness
 * @todo should just have a set function?
 */
void Trading_ToggleReadiness();

/**
 * Confirm the trade
 */
void Trading_Confirm();

/**
 * Cancel the current trading session
 */
void Trading_Cancel();

#endif // TF_TRADING_H
