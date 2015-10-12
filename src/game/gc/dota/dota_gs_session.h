//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CDOTAGSSession object
//
// $NoKeywords: $
//=============================================================================//

#ifndef DOTA_GS_SESSION_H
#define DOTA_GS_SESSION_H

#include "gcsdk/gcsession.h"
#include "dota_shareddefs.h"
#include "dota_gcmessages.h"


//---------------------------------------------------------------------------------
// Purpose: Adds useful dota-specific functionality to the generic GS session class
//---------------------------------------------------------------------------------
class CDOTAGSSession : public CGCGSSession
{
public:
	CDOTAGSSession( const CSteamID & steamID, GCSDK::CGCSharedObjectCache *pCache, uint32 unServerAddr, uint16 usServerPort );

	virtual void MarkAccess();
	virtual void Run();

	virtual void PreAddUser( const CSteamID &steamIDUser );
	virtual void PreRemoveUser( const CSteamID &steamIDUser );
	virtual void PreRemoveAllUsers();
	virtual void PostRemoveAllUsers();
private:

	RTime32 m_rTime32LastAccess;
	bool m_bIsRemovingAll;
};
#endif
