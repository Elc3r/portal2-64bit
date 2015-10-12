//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CSwarmGSSession object
//
// $NoKeywords: $
//=============================================================================//

#ifndef INCLUDED_SWARM_GS_SESSION_H
#define INCLUDED_SWARM_GS_SESSION_H

#include "gcsdk/gcsession.h"


//---------------------------------------------------------------------------------
// Purpose: Adds useful swarm-specific functionality to the generic GS session class
//---------------------------------------------------------------------------------
class CSwarmGSSession : public CGCGSSession
{
public:

	CSwarmGSSession( const CSteamID & steamID, CSharedObjectCache *pCache, uint32 unServerAddr, uint16 usServerPort );

	virtual void MarkAccess();
	virtual void Run();


private:


private:
	RTime32 m_rTime32LastAccess;
};

#endif // INCLUDED_SWARM_GS_SESSION_H
