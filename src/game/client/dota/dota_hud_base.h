//=========== Copyright © Valve Corporation, All rights reserved. ============//
//
//
//
//===========================================================================//
#ifndef DOTA_HUD_BASE_H
#define DOTA_HUD_BASE_H
#ifdef _WIN32
#pragma once
#endif

class CDOTAHUDDataManager
{
public:

	// Construction/Destruction.
	CDOTAHUDDataManager();
	~CDOTAHUDDataManager();

	bool Init( );
	void Shutdown();

private:

	// HUD data string pool.
	CStringPool	m_HUDStringPool;

	struct HUDEntry_t
	{
		string_t m_iszLocalizedToken;
		string_t m_iszDictionaryName;
		string_t m_iszEntryName;
		string_t m_iszHUDName;
	};

	struct HUDTable_t
	{
		CUtlVector<HUDEntry_t>	m_Entries;
	};

	CUtlMap<string_t, HUDTable_t, unsigned short> m_HUDData;
};

CDOTAHUDDataManager *DOTAHUDDataManager();

#endif // DOTA_HUD_BASE_H
