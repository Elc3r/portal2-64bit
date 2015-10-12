#ifndef _INCLUDED_C_ASW_DEBRIEF_STATS_H
#define _INCLUDED_C_ASW_DEBRIEF_STATS_H
#ifdef _WIN32
#pragma once
#endif

#include "asw_shareddefs.h"

class C_ASW_Debrief_Stats : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_ASW_Debrief_Stats, C_BaseEntity );
	DECLARE_CLIENTCLASS();

					C_ASW_Debrief_Stats();
	virtual			~C_ASW_Debrief_Stats();

	virtual void OnDataChanged( DataUpdateType_t type );
	
	int GetKills(int iMarineIndex) { return m_iKills[iMarineIndex]; }
	float GetAccuracy(int iMarineIndex) { return m_fAccuracy[iMarineIndex]; }
	int GetFriendlyFire(int iMarineIndex) { return m_iFF[iMarineIndex]; }
	int GetDamageTaken(int iMarineIndex) { return m_iDamage[iMarineIndex]; }
	int GetShotsFired(int iMarineIndex) { return m_iShotsFired[iMarineIndex]; }
	int GetAliensBurned(int iMarineIndex) { return m_iAliensBurned[iMarineIndex]; }
	int GetHealthHealed(int iMarineIndex) { return m_iHealthHealed[iMarineIndex]; }
	int GetFastHacks(int iMarineIndex) { return m_iFastHacks[iMarineIndex]; }
	bool GetSurvived(int iMarineIndex) { return m_bSurvived[iMarineIndex]; }
	int GetAwardedMoney(int iMarineIndex) { return m_iAwardedMoney[iMarineIndex]; }
	int GetMoneyRank(int iMarineIndex) { return m_iMoneyRank[iMarineIndex]; }
	int GetSkillPointsAwarded(int iMarineIndex) { return m_iSkillPointsAwarded[iMarineIndex]; }
	bool IsWounded(int iMarineIndex) { return (m_iWounded[iMarineIndex] > 0); }

	int GetHighestKills();
	float GetHighestAccuracy();
	int GetHighestFriendlyFire();
	int GetHighestDamageTaken();
	int GetHighestShotsFired();
	int GetHighestAliensBurned();
	int GetHighestHealthHealed();
	int GetHighestFastHacks();
	int GetLowestFriendlyFire();
	int GetLowestDamageTaken();	
	int GetHighestSkillPointsAwarded();

	int GetTotalKills() { return m_iTotalKills; }
	float GetTimeTaken() { return m_fTimeTaken; }

	int GetBestKills() { return m_iBestKills; }
	float GetBestTime() { return m_fBestTimeTaken; }
	int GetSpeedrunTime() { return m_iSpeedrunTime; }

	// per marine
	CNetworkArray( int,		m_iKills,		ASW_MAX_MARINE_RESOURCES );
	CNetworkArray( float,	m_fAccuracy,	ASW_MAX_MARINE_RESOURCES );
	CNetworkArray( int,		m_iFF,			ASW_MAX_MARINE_RESOURCES );
	CNetworkArray( int,		m_iDamage,		ASW_MAX_MARINE_RESOURCES );
	CNetworkArray( int,		m_iShotsFired,	ASW_MAX_MARINE_RESOURCES );
	CNetworkArray( int,		m_iWounded,		ASW_MAX_MARINE_RESOURCES );
	CNetworkArray( int,		m_iAliensBurned,		ASW_MAX_MARINE_RESOURCES );
	CNetworkArray( int,		m_iHealthHealed,		ASW_MAX_MARINE_RESOURCES );
	CNetworkArray( int,		m_iFastHacks,		ASW_MAX_MARINE_RESOURCES );
	CNetworkArray( bool,	m_bSurvived,		ASW_MAX_MARINE_RESOURCES );
	CNetworkArray( int,		m_iAwardedMoney,		ASW_MAX_MARINE_RESOURCES );
	CNetworkArray( int,		m_iMoneyRank,		ASW_MAX_MARINE_RESOURCES );
	CNetworkArray( int,		m_iSkillPointsAwarded,		ASW_MAX_MARINE_RESOURCES );	

	// for the team
	CNetworkVar( int,		m_iNumSurvivors );
	CNetworkVar( float,		m_fTimeTaken );
	CNetworkVar( int,		m_iTotalKills );
	CNetworkVar( int,		m_iEggKills );
	CNetworkVar( int,		m_iParasiteKills );
	CNetworkVar( int,		m_iDroneKills );
	CNetworkVar( int,		m_iShieldbugKills );

	// debrief text
	CNetworkString( m_DebriefText1, 255 );
	CNetworkString( m_DebriefText2, 255 );
	CNetworkString( m_DebriefText3, 255 );

	CNetworkVar( bool, m_bJustUnlockedCarnage );
	CNetworkVar( bool, m_bJustUnlockedUber );
	CNetworkVar( bool, m_bJustUnlockedHardcore );
	CNetworkVar( bool, m_bBeatSpeedrunTime );
	
	CNetworkVar( float,		m_fBestTimeTaken );
	CNetworkVar( int,		m_iBestKills );
	CNetworkVar( int,		m_iSpeedrunTime );	

	bool m_bCreated;	// has this client entity had its data update created yet

private:
	C_ASW_Debrief_Stats( const C_ASW_Debrief_Stats & ); // not defined, not accessible
};


#endif // _INCLUDED_C_ASW_DEBRIEF_STATS_H