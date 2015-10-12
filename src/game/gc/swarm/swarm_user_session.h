//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CSwarmUserSession object
//
// $NoKeywords: $
//=============================================================================//

#ifndef _INCLUDED_SWARM_USER_SESSION_H
#define _INCLUDED_SWARM_USER_SESSION_H

#include "gcsdk/gcsession.h"
#include "gcsdk/sqlaccess/sqlaccess.h"
#include "swarm/swarm_gcmessages.h"

//---------------------------------------------------------------------------------
// Purpose: Adds useful swarm-specific functionality to the generic user session class
//---------------------------------------------------------------------------------
class CSwarmUserSession : public GCSDK::CGCUserSession
{
public:
	CSwarmUserSession( const CSteamID & steamID, GCSDK::CSharedObjectCache *pCache );
	bool BInit();

	// Overrides of base functions
	virtual void Run();
	virtual void MarkAccess();
	virtual bool BSetServer( const CSteamID &steamIDGS );
	virtual bool BLeaveServer();

	virtual void Dump() const;
private:

	// The last time this session was accessed
	RTime32 m_rTime32LastAccess;
};

#endif // _INCLUDED_SWARM_USER_SESSION_H