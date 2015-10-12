//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CPortalUserSession object
//
// $NoKeywords: $
//=============================================================================//

#include "gcsdk/gcsession.h"
#include "portal/portal_gcmessages.h"

class CEconItem;
class CEconCraftingRecipeDefinition;
class CPortalGameAccount;
class CPortalGameAccountClient;

//---------------------------------------------------------------------------------
// Purpose: Adds useful tf-specific functionality to the generic user session class
//---------------------------------------------------------------------------------
class CPortalUserSession : public CGCUserSession
{
public:
	CPortalUserSession( const CSteamID & steamID, GCSDK::CSharedObjectCache *pCache );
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

	// Track game account 
	CPortalGameAccount *m_pGameAccount;
	CPortalGameAccountClient *m_pGameAccountClient;
};

