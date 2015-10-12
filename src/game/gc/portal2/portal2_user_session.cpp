//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CPortal2UserSession object
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include <time.h>
#include "convar.h"
#include "rtime.h"
#include "portal2_user_session.h"

using namespace GCSDK;


CPortal2UserSession::CPortal2UserSession( const CSteamID & steamID, GCSDK::CGCSharedObjectCache *pCache ) : CEconUserSession( steamID, pCache )
{
}
