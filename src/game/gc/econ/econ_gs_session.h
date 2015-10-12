//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CEconGSSession object
//
// $NoKeywords: $
//=============================================================================//

#ifndef ECON_GS_SESSION_H
#define ECON_GS_SESSION_H
#ifdef _WIN32
#pragma once
#endif

#include "gcsdk/gcsession.h"

//---------------------------------------------------------------------------------
// Purpose: Adds econ functionality to the generic GS session class
//---------------------------------------------------------------------------------
class CEconGSSession : public CGCGSSession
{
	DECLARE_CLASS_MEMPOOL( CEconGSSession );

public:
	CEconGSSession( const CSteamID & steamID, CGCSharedObjectCache *pCache, uint32 unServerAddr, uint16 usServerPort ) : CGCGSSession( steamID, pCache, unServerAddr, usServerPort ) {}
	virtual ~CEconGSSession() {}

protected:
	virtual void PreAddUser( const CSteamID &steamIDUser );
	virtual void PostRemoveUser( const CSteamID &steamIDUser );
};

#endif // ECON_GS_SESSION_H