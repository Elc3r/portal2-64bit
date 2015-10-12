 //========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CTFGSSession object
//
// $NoKeywords: $
//=============================================================================//

#ifndef TF_GS_SESSION_H
#define TF_GS_SESSION_H
#ifdef _WIN32
#pragma once
#endif

#include "econ/econ_gs_session.h"

class CEconGameServerAccount;

struct duel_minigame_t
{
	CSteamID m_steamIDInitiator;
	CSteamID m_steamIDTarget;
	uint64 m_iAssociatedItemID;
	RTime32 m_rtExpireTime;
	bool m_bStarted;
	uint8 m_usAsPlayerClass;
};

//---------------------------------------------------------------------------------
// Purpose: Adds useful tf-specific functionality to the generic GS session class
//---------------------------------------------------------------------------------
class CTFGSSession : public CEconGSSession
{
	DECLARE_CLASS_MEMPOOL( CTFGSSession );

public:
	CTFGSSession( const CSteamID & steamID, CGCSharedObjectCache *pCache, uint32 unServerAddr, uint16 usServerPort );
	virtual ~CTFGSSession();

	virtual void MarkAccess();
	virtual void Run();

	virtual void Dump( bool bFull = true ) const;

	void SendAuthChallenge();
	void YieldingStartAuthentication();
	void YieldingFinishAuthentication( CEconGameServerAccount *pGameServerAccount );

	const char *GetCurrentLevel() const { return m_strCurrentLevelName.Get(); }
	void SetCurrentLevel( const char* pLevelName ) { m_strCurrentLevelName.Set( pLevelName ); }

	const CUtlString &GetIdentityChallenge() const { return m_strChallenge; }
	void SetIdentityChallenge( const char* pToken ) { m_strChallenge.Set( pToken ); }

	bool GetIsAuthenticated() const { return ( m_unAccountID != 0 ); }

	const CSteamID &GetOwnerSteamID() const { return m_steamIDOwner; }
	void SetOwnerSteamID( const CSteamID &steamIDOwner ) { m_steamIDOwner = steamIDOwner; }

	uint32 GetAccountID() const { return m_unAccountID; }
	void SetAccountID( uint32 unAccountID ) { m_unAccountID = unAccountID; }

	CEconSharedObjectCache *YieldingGetOwnerSharedObjectCache() const;
	CEconGameServerAccount *YieldingGetGameServerAccount() const;

	// Duel
	bool Duel_HasInitiatedDuelRequest( const CSteamID &steamIDInitiator, CSteamID *pSteamIDTarget = NULL, uint8 *pAsPlayerClass = NULL );
	bool Duel_IsInADuel( const CSteamID &steamID );
	duel_minigame_t *Duel_GetExisting( const CSteamID &steamIDInitiator, const CSteamID &steamIDTarget );
	void Duel_Add( const CSteamID &steamIDInitiator, const CSteamID &steamIDTarget, uint64 iItemID, uint8 usPlayerClass );
	void Duel_Start( const CSteamID &steamIDInitiator, const CSteamID &steamIDTarget );
	void Duel_Remove( const CSteamID &steamIDInitiator, const CSteamID &steamIDTarget );
	void Duel_RemoveRequests( const CSteamID &steamID );

	// scoring
	enum
	{
		kMaxScoreHistory = 7
	};
	int GetAverageScore() const;
	int GetScore( int idx ) const;
	int64 GetScoreTotal() const { return m_iScoreTotal; }
	int GetScoreIndex() const { return m_iScoreIndex; }
	void PopulateScores( CEconGameServerAccount *pGameServerAccount );

	// Reserved slots
	void ReservedSlots_Add( const CSteamID &steamIDUser );
	int ReservedSlots_GetCount() const;
	void ReservedSlots_Remove( const CSteamID &steamIDUser );
	void ReservedSlots_Expire();

	inline bool BIsValveServer() const { return m_bIsValveServer; }

protected:

	virtual void PreAddUser( const CSteamID &steamIDUser );
	virtual void PreRemoveUser( const CSteamID &steamIDUser );
	virtual void PostRemoveUser( const CSteamID &steamIDUser );
	virtual void PreRemoveAllUsers();
	virtual void PostRemoveAllUsers();

private:
	void OnNumUsersChanged();
	CEconGameServerAccount *GetGameServerAccount( CEconSharedObjectCache *pSOCache ) const;
	void CalculateScore();

	CUtlString m_strCurrentLevelName;
	CUtlString m_strChallenge;

	CSteamID m_steamIDOwner;
	uint32 m_unAccountID;
	RTime32 m_rTime32LastAccess;
	bool m_bIsRemovingAll;
	bool m_bIsValveServer;

	// Halloween
	bool m_bCanGiveOutHalloweenItem;

	// Mini-game: Dueling
	typedef CUtlVector< duel_minigame_t > tDuels;
	tDuels m_vecDuels;

	// scoring based on number of connections and how long player's stay on the server
	int m_iScoreIndex;
	RTime32 m_rtLastTimeScoreCalculated;
	RTime32 m_rtTimeToSaveScore;
	JobID_t m_jobIDSaveAccountRecord;
	int m_iScores[kMaxScoreHistory];
	int64 m_iScoreTotal;
	CUtlMap< uint32, RTime32, int > m_mapAccountToStartTime;

	// reserved slots
	CUtlMap< uint32, RTime32, int > m_mapReservedSlots;

	void AdjustScore( int iAmount );
};

#endif // TF_GS_SESSION_H
