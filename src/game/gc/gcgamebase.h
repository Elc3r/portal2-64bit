//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef GCGAMEBASE_H
#define GCGAMEBASE_H
#ifdef _WIN32
#pragma once
#endif

#include "gcsdk/gcsdk.h"
#include "gcsdk/gcbase.h"
#include "gcsdk/gcjob.h"
#include "stats_schema.h"
#include "base_scheduledmessages.h"

#include "language.h"


using GCSDK::CGCGSSession;
using GCSDK::CGCUserSession;
using GCSDK::CGCSharedObjectCache;
class CEconUserSession;

struct GCMsgToBroadcast
{
	GCMsgToBroadcast() : m_rtExpireTime(0), m_pMessage(0) {}
	RTime32 m_rtExpireTime;
	GCSDK::IProtoBufMsg *m_pMessage;
};


class CGCGameBase : public GCSDK::CGCBase
{
public:
	typedef CUtlMap< uint64, GCMsgToBroadcast, int > tMessagesToBroadcast;

	CGCGameBase( );
	virtual ~CGCGameBase();

	virtual bool OnInit();
	virtual void OnUninit();
	virtual bool BYieldingFinishStartup();
	virtual bool BYieldingPostStartup() { return true; }
	virtual void YieldingSessionStartPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStopPlaying( CGCUserSession *pSession );
	virtual void YieldingSessionStartServer( CGCGSSession *pSession );
	virtual void YieldingSessionStopServer( CGCGSSession *pSession );

	bool BYieldingInitLocalization( const char *pchPathPrefix, const char *pPathID = NULL );

	virtual bool OnMainLoopOncePerFrame( CLimitTimer &limitTimer );
	virtual bool OnMainLoopUntilFrameCompletion( CLimitTimer &limitTimer );
	virtual void YieldingGracefulShutdown();

	virtual const char *LocalizeToken( const char *pchToken, ELanguage eLanguage, bool bReturnTokenIfNotFound = true );

	virtual const char *GetSteamAPIKey();

	CEconUserSession *FindEconUserSession( const CSteamID & steamID ) const { return (CEconUserSession *)FindUserSession( steamID ); }
	CEconUserSession *YieldingGetLockedEconUserSession( const CSteamID & steamID ) { return (CEconUserSession *)YieldingGetLockedUserSession( steamID ); }

	bool BIsDevMode() const { return m_bDevMode; }
	virtual void Dump() const;
	bool BYieldingLoadStats( AppId_t unAppID, bool bForceReload = false );
	const CGCStatsSchema *GetStatsSchema( AppId_t unAppID ) const;

	struct AchievementEarned_t
	{
		CUtlString m_sNativeName;
		AppId_t m_unSourceAppId;
		uint16 m_usStatID;
		uint32 m_unBitID;
	};

	void YieldingGetAllAchievements( const CSteamID & steamID, CUtlVector< AchievementEarned_t > & vecAchievements );

	uint32 GetChangeCount( const CSteamID & steamID );
	uint32 IncrementChangeCount( const CSteamID & steamID );

	// send a system message to all logged in players
	void SendSystemMessage( const char *pchMessage );

	// Adds a message to a "queue" of messages to send out.  User sessions will decide when they want
	// to pick up the message and actually send it down to the client.
	// @param pMessage the message you want broadcasted.  note that the GC will handle deleting the message for you.
	// @param secondsLifetime how long you want this message to live.  set to 0 if you want it to never expire.
	void BroadcastMsgToAllUserClients( GCSDK::IProtoBufMsg* pMessage, int secondsLifetime = 10 );

	// @return counter indicating the number of messages broadcast ever.  used as a sort of "dirty" bit.
	uint64 GetBroadcastedMessageCounter() const { return m_ulBroadcastedMessageCounter; }

	// @return tMessagesToBroadcast the messages to send.  the key of the map is the message # in the queue.
	const tMessagesToBroadcast &GetMessagesToBroadcast() const { return m_mapMessagesToBroadcast; }

	// If the ConVar is replicated, will let all the clients know
	void ConVarUpdated( ConVar *pConVar );

	KeyValues *GetConfig() { return m_kvConfig; }
	bool BWriteConfig();
	CScheduledMessages & GetScheduledMessages() { return m_ScheduledMessages; }

private:
	bool BReadConfig();
	void BuildConVarMessage();

	const GCSDK::IProtoBufMsg *m_pConVarsMsg;

	CScheduledMessages m_ScheduledMessages;

	bool m_bDevMode;
	CUtlMap< AppId_t, CGCStatsSchema *> m_mapStatsSchema;

	CUtlMap< CSteamID, uint32, int > m_mapChangeCount;
	KeyValuesAD m_kvConfig;
	KeyValuesAD m_kvWebAPIKeys;

	typedef CUtlSymbolTableLargeBase< CNonThreadsafeTree< false >, false, 512 * 1024 > CUtlSymbolTableLarge512K;

	// We're using symbol tables for the localized strings because there are many duplicated strings (tokens, and English is in every file)
	// Also, it lays out the memory more efficiently than just allocating from the heap. Two tables are used, partly because the tokens
	// table is case-insensitive and the values are not, but also because we have fewer tokens and this allows us to store 2-byte refs.
	CUtlSymbolTable m_LocSymbolTableTokens;
	CUtlSymbolTableLarge512K m_LocSymbolTableValues;
	CUtlMap<UtlSymId_t, UtlSymLargeId_t> m_rgmapLocTokens[k_Lang_MAX];

	uint64 m_ulBroadcastedMessageCounter;
	tMessagesToBroadcast m_mapMessagesToBroadcast;

	RTime32 m_rtLastMemoryDump;
};

extern CGCGameBase *GGCGameBase();

bool BCheckArgs( int nArgs, const CCommand &args, const ConCommandBase &command );

//-----------------------------------------------------------------------------
// Purpose: Subclasses of CGCJob that track the CGCTF object that the job
//			is running on
//-----------------------------------------------------------------------------
class CGCGameBaseJob : public GCSDK::CGCJob
{
public:
	CGCGameBaseJob( CGCGameBase *pGC ) : CGCJob( pGC ), m_pGCGameBase( pGC ) {}

protected:
	CGCGameBase *m_pGCGameBase;
};


class CGCGameBaseWGJob : public GCSDK::CGCWGJob
{
public:
	CGCGameBaseWGJob( CGCGameBase *pGC ) 
		: CGCWGJob( pGC ), 
		m_pGCGameBase( pGC ) {}

protected:
	CGCGameBase *m_pGCGameBase;
};


#endif // GCGAMEBASE_H
