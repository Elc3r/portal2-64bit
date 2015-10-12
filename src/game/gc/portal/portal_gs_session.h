//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CPortalGSSession object
//
// $NoKeywords: $
//=============================================================================//

#include "gcsdk/gcsession.h"

//---------------------------------------------------------------------------------
// Purpose: Adds useful tf-specific functionality to the generic GS session class
//---------------------------------------------------------------------------------
class CPortalGSSession : public CGCGSSession
{
public:
	CPortalGSSession( const CSteamID & steamID, CSharedObjectCache *pCache, uint32 unServerAddr, uint16 usServerPort );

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

