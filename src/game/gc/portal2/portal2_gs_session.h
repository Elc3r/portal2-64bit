//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CPortal2GSSession object
//
// $NoKeywords: $
//=============================================================================//

#ifndef PORTAL2_GS_SESSION_H
#define PORTAL2_GS_SESSION_H

#include "econ/econ_gs_session.h"

//---------------------------------------------------------------------------------
// Purpose: Adds useful Portal2-specific functionality to the generic GS session class
//---------------------------------------------------------------------------------
class CPortal2GSSession : public CEconGSSession
{
public:
	CPortal2GSSession( const CSteamID & steamID, GCSDK::CGCSharedObjectCache *pCache, uint32 unServerAddr, uint16 usServerPort );

private:
};
#endif
