//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CPortal2GSSession object
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "convar.h"
#include "gcsdk/accountdetails.h"

using namespace GCSDK;

CPortal2GSSession::CPortal2GSSession( const CSteamID & steamID, CGCSharedObjectCache *pCache, uint32 unServerAddr, uint16 usServerPort ) 
	: CEconGSSession( steamID, pCache, unServerAddr, usServerPort )
{
}
