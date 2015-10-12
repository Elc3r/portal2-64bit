//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the CTFUserSession object
//
// $NoKeywords: $
//=============================================================================//

#ifndef TF_USER_SESSION_H
#define TF_USER_SESSION_H
#ifdef _WIN32
#pragma once
#endif

#include "econ/econ_user_session.h"
#include "tf/tf_gcmessages.h"

//---------------------------------------------------------------------------------
// Purpose: Adds useful tf-specific functionality to the generic user session class
//---------------------------------------------------------------------------------
class CTFUserSession : public CEconUserSession
{
DECLARE_CLASS_MEMPOOL( CTFUserSession );

public:
	typedef CEconUserSession Base;

	CTFUserSession( const CSteamID & steamID, GCSDK::CGCSharedObjectCache *pCache );
	virtual ~CTFUserSession();

	virtual bool BSetServer( const CSteamID &steamIDGS );
	virtual bool BLeaveServer();

	void ClearCoachingData();

	void SetCoachSteamID( const CSteamID &coachSteamID ) { m_coachSteamID = coachSteamID; }
	const CSteamID &GetCoachSteamID() const { return m_coachSteamID; }

	void SetStudentSteamID( const CSteamID &studentSteamID ) { m_studentSteamID = studentSteamID; }
	const CSteamID &GetStudentSteamID() const { return m_studentSteamID; }

	void SetCoachGameSessionID( const CSteamID &coachGameSessionSteamID ) { m_coachGameSessionSteamID = coachGameSessionSteamID; }

	void SetCanLikeCoach( bool bCanLike ) { m_bCanLikeCoach = bCanLike; }
	bool GetCanLikeCoach() const { return m_bCanLikeCoach; }

	virtual void YieldingCheckItemDeletion( CEconItem &item );
	virtual void YieldingModifyCraftedItemResult( GCSDK::CSQLAccess *pSQLAccess, CEconItem *pItem );
	virtual bool YieldingProcessCraftParamsForResult( CItemSelectionCriteria *pItemSelectionCriteria, /*const*/ KeyValues& kvCraftParams );
	virtual void OnEquippedStateChange( CEconItem *pItem, bool bIsNowEquipped );
	virtual bool ValidateEquippedStateChange( CEconItem *pItem, uint16 unNewClass, uint16 unNewSlot ) const;

	virtual void NotifyGiftsDistributed( int iNumGiftsDistributed );

	bool BCanDuel() const;

	void SetLastQuickplayTimestamp( RTime32 rtTime ) { m_rtLastQuickplay = rtTime; }
	RTime32 GetLastQuickplayTimestamp() const { return m_rtLastQuickplay; }

protected:
	virtual void CheckPlayOnGameServerEligibility();

private:

	// Coaching
	bool m_bCanLikeCoach;
	CSteamID m_coachSteamID;
	CSteamID m_studentSteamID;
	CSteamID m_coachGameSessionSteamID;

	RTime32 m_rtLastQuickplay;
};

#endif
