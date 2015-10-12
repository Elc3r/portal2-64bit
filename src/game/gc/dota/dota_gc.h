//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef GCDOTA_H
#define GCDOTA_H
#ifdef _WIN32
#pragma once
#endif

#include "econ/econ_gc.h"
#include "party.h"

class CDOTAUserSession;
class CDOTAGSSession;
class CGCChat;
class CDOTALobby;

#define DOTA_CURRENT_RANKED_SEASON 2
#define DOTA_CURRENT_CUSTOM_GAME_SEASON 3

class CGCDOTA : public CGCEcon
{
public:
	CGCDOTA( );
	virtual ~CGCDOTA();

	typedef CGCEcon Base;

	virtual bool OnInit();
	virtual void OnUninit( );
	virtual bool OnMainLoopOncePerFrame( CLimitTimer &limitTimer );

	virtual bool BYieldingFinishStartup();
	virtual bool BYieldingLoadSOCache( GCSDK::CGCSharedObjectCache *pSOCache );
	virtual void YieldingSessionStartPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStopPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStartServer( CGCGSSession *pSession );
	virtual void YieldingSessionStopServer( CGCGSSession *pSession );
	virtual void YieldingPreTestSetup();
	virtual CGCUserSession *CreateUserSession( const CSteamID & steamID, GCSDK::CGCSharedObjectCache *pSOCache ) const;
	virtual CGCGSSession *CreateGSSession( const CSteamID & steamID, GCSDK::CGCSharedObjectCache *pSOCache, uint32 unServerAddr, uint16 usServerPort ) const;

	CDOTAUserSession *FindDOTAUserSession( const CSteamID & steamID ) { return (CDOTAUserSession *)FindUserSession( steamID ); }
	CDOTAUserSession *YieldingGetLockedDOTAUserSession( const CSteamID & steamID ) { return (CDOTAUserSession *)YieldingGetLockedUserSession( steamID ); }
	CDOTAGSSession *FindDOTAGSSession( const CSteamID & steamID ) { return (CDOTAGSSession *)FindGSSession( steamID ); }
	CDOTAGSSession *YieldingGetLockedDOTAGSSession( const CSteamID & steamID ) { return (CDOTAGSSession *)YieldingGetLockedGSSession( steamID ); }

	// finds a game server without an associated CDOTALobby
	CDOTAGSSession *FindFreeGSSessionForLobby( CDOTALobby *pLobby, const char *key );

	uint32	GetNextMatchID();
	void	SetHighestMatchID( int nMatchID );
	uint8	GetCurrentSeason( bool bPrivateGame ) { return bPrivateGame ? DOTA_CURRENT_CUSTOM_GAME_SEASON : DOTA_CURRENT_RANKED_SEASON; }

	CGCChat* GetGCChat()			{ return m_pGCChat; }

	KeyValues *GetHeroesKeyValues()					{ return m_pHeroesKeyValues; }
	KeyValues *GetAbilitiesKeyValues()				{ return m_pAbilitiesKeyValues; }
	KeyValues *GetItemKeyValues()					{ return m_pItemsKeyValues; }

private:
	bool LoadKeyValuesFiles();

	uint32 m_nMatchCounter;
	CGCChat* m_pGCChat;

	KeyValues	*m_pHeroesKeyValues;
	KeyValues	*m_pAbilitiesKeyValues;
	KeyValues	*m_pItemsKeyValues;
};

extern CGCDOTA *GGCDOTA();

//-----------------------------------------------------------------------------
// Purpose: Subclasses of CGCJob that track the CGCDOTA object that the job
//			is running on
//-----------------------------------------------------------------------------
class CGCDOTAJob : public CGCEconJob
{
public:
	CGCDOTAJob( CGCDOTA *pGC ) : CGCEconJob( pGC ), m_pGCDOTA( pGC ) {}

protected:
	CGCDOTA *m_pGCDOTA;
};


class CGCWGDOTAJob : public CGCWGEconJob
{
public:
	CGCWGDOTAJob( CGCDOTA *pGC ) 
		: CGCWGEconJob( pGC ), 
		m_pGCDOTA( pGC ) {}

protected:
	CGCDOTA *m_pGCDOTA;
};

class CGCJobFindHighestMatchID : public CGCDOTAJob
{
public:
	CGCJobFindHighestMatchID( CGCDOTA *pGC ) : CGCDOTAJob( pGC )	{}
	bool BYieldingRunJob( void * );
};

#endif // GCDOTA_H
