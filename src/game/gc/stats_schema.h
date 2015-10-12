//====== Copyright ©, Valve Corporation, All rights reserved. =================
//
// Purpose: Provides quick accessors to the Steam stats and achievements schema
//
//=============================================================================

#ifndef STATS_SCHEMA_H
#define STATS_SCHEMA_H
#ifdef _WIN32
#pragma once
#endif

//-----------------------------------------------------------------------------
// Purpose: Provides quick accessors to the Steam stats and achievements schema
//-----------------------------------------------------------------------------
class CGCStatsSchema
{
public:
	CGCStatsSchema();
	~CGCStatsSchema();

	bool BYieldingInit( AppId_t unAppID = 0 );

	const CUtlVector<uint16> &GetAchievementStatIDs() const;
	const char *PchAchievementName( uint16 usStatID, uint32 nBitID ) const;
	const CMsgAMGetUserGameStats & GetAchievementMsg() const { return m_getAchievementMsg; }
	int32 GetStatByName( const char *pszName ) const;
	bool BGetAchievementBit( const char *pchName, uint16 *pusStatID, uint16 *pusBitID ) const;
	AppId_t GetAppID() const { return m_unAppID; }
	void Dump( ) const;

private:
	void Clear();
	bool BInitFromKV( KeyValues *pKVSchema );
	static inline uint32 MakeKey( uint32 unStatID, uint32 unBitID );
	static inline void SplitKey( uint32 unKey, uint16 *pusStatID, uint16 *pusBitID );

	AppId_t m_unAppID;
	CUtlVector<uint16> m_vecAchievementStatIDs;
	CMsgAMGetUserGameStats m_getAchievementMsg;
	CUtlMap< uint32, UtlSymId_t > m_mapAchievementNames;
	CUtlMap< UtlSymId_t, uint32 > m_mapAchievements;
	CUtlMap< UtlSymId_t, uint32 > m_mapStats;

	// A symbol table is used to store the strings as it lays out memory more efficiently than
	// just allocating from the heap.
	CUtlSymbolTable	m_symTableStrings;
};

void RecursiveDumpKV( KeyValues *pKV, int level = 0 );

#endif
