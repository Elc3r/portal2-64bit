//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CPortal2UserSession object
//
// $NoKeywords: $
//=============================================================================//

#ifndef PORTAL2_USER_SESSION_H
#define PORTAL2_USER_SESSION_H
#ifdef _WIN32
#pragma once
#endif

#include "gcsdk/gcsession.h"
#include "gcsdk/sqlaccess/sqlaccess.h"
#include "econ/econ_user_session.h"

//---------------------------------------------------------------------------------
// Purpose: Adds useful Portal2-specific functionality to the generic user session class
//---------------------------------------------------------------------------------
class CPortal2UserSession : public CEconUserSession
{
	typedef CEconUserSession BaseClass;
public:
	CPortal2UserSession( const CSteamID & steamID, GCSDK::CGCSharedObjectCache *pCache );
};

#endif // PORTAL2_USER_SESSION_H