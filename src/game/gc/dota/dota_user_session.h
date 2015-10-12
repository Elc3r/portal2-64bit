//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CDOTAUserSession object
//
// $NoKeywords: $
//=============================================================================//

#include "gcsdk/gcsession.h"
#include "gcsdk/sqlaccess/sqlaccess.h"
#include "dota/dota_gcmessages.h"
#include "econ/econ_user_session.h"

//---------------------------------------------------------------------------------
// Purpose: Adds useful dota-specific functionality to the generic user session class
//---------------------------------------------------------------------------------
class CDOTAUserSession : public CEconUserSession
{
	typedef CEconUserSession BaseClass;
public:
	CDOTAUserSession( const CSteamID & steamID, GCSDK::CGCSharedObjectCache *pCache );

	virtual bool BInit();

	// Overrides of base functions
	virtual void Run();
	virtual bool BSetServer( const CSteamID &steamIDGS );
	virtual bool BLeaveServer();

	virtual void Dump() const;

	// NOTE:  All of these are expecting to be wrapped inside of a SQL transaction start and commit.

	// Persona.
	bool FindAndModifyPersona( GCSDK::CSQLAccess &sqlAccess, const char *pszName, const char *pszTagLine );
	bool CreatePersona( GCSDK::CSQLAccess &sqlAccess, const char *pszName, const char *pszTagLine );

private:
};

