//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "tf_halloween.h"
#include "utlmap.h"

#include "gcsdk/sqlaccess/sqlaccess.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// -------------------------------------------------------------------------

enum EHalloweenLootList
{
	kLootList_Halloween2010_Masks								= 0,	// this needs to stay as element 0 to be the default for nonspecified entries in valid_item_pos!
	kLootList_Halloween2011_CostumePieces,
	kLootList_Halloween2011_CostumePieces_HauntedQuality,

	kLootListCount_Halloween2011
};

static CSchemaLootListDefHandle g_pHalloweenLootLists[] =
{
	CSchemaLootListDefHandle( "halloween_loot_list_2010" ),
	CSchemaLootListDefHandle( "halloween_loot_list_2011_costume_pieces" ),
	CSchemaLootListDefHandle( "halloween_loot_list_2011_costume_pieces__haunted_quality" ),
};

COMPILE_TIME_ASSERT( ARRAYSIZE( g_pHalloweenLootLists ) == kLootListCount_Halloween2011 );

struct valid_item_pos
{
	float x, y, z;
	EHalloweenLootList eLootList;
};

static valid_item_pos kValidPositions_MannManor[] = {
	{ -725.000000, 1362.500000, -639.968750 },
	{ -3137.500000, 1500.000000, -1023.968750 },
	{ -1212.500000, 1187.500000, -959.968750 },
	{ -3150.000000, 1375.000000, -791.968750 },
	{ -2237.500000, 2150.000000, -1015.968750 },
	{ -1837.500000, 2250.000000, -895.968750 },
	{ -1162.500000, 1837.500000, -959.968750 },
	{ -3662.500000, 1212.500000, -1024.431152 },
	{ -912.500000, 3937.500000, -1039.968750 },
	{ -175.000000, 1837.500000, -1007.968750 },
	{ -1575.000000, 1762.500000, -959.968750 },
	{ -1625.000000, 1387.500000, -959.968750 },
	{ -850.000000, 1025.000000, -639.468750 },
	{ -2625.000000, 3750.000000, -1086.180908 },
	{ -450.000000, 1850.000000, -1006.910278 },
	{ -2775.000000, 1425.000000, -1023.968750 },
	{ -2037.500000, 1625.000000, -895.968750 },
	{ -637.500000, 2475.000000, -767.968750 },
	{ -3637.500000, 2862.500000, -903.968750 },
	{ -2812.500000, 1325.000000, -791.968750 },
	{ -1212.500000, 2162.500000, -959.968750 },
	{ -1525.000000, 2662.500000, -895.968750 },
	{ -2837.500000, 2537.500000, -1085.712402 },
	{ -1312.500000, 3787.500000, -1079.968750 },
	{ -2450.000000, 1637.500000, -895.968750 },
	{ -625.000000, 1037.500000, -639.968750 },
	{ -3625.000000, 2587.500000, -903.968750 },
	{ -2800.000000, 3362.500000, -1087.954102 },
	{ -2250.000000, 1625.000000, -895.968750 },
	{ -1775.000000, 2825.000000, -783.968750 },
	{ -3712.500000, 2100.000000, -671.968750 },
	{ -3500.000000, 2100.000000, -863.968750 },
	{ -1400.000000, 3325.000000, -1088.116577 },
	{ -800.000000, 2825.000000, -767.968750 },
	{ -1787.500000, 2575.000000, -767.968750 },
	{ -2962.500000, 3187.500000, -668.908264 },
	{ -1962.500000, 1900.000000, -895.968750 },
	{ -712.500000, 2262.500000, -767.968750 },
	{ -587.500000, 3887.500000, -1099.458862 },
	{ -3737.500000, 2112.500000, -863.968750 },
	{ -3212.500000, 1237.500000, -1023.968750 },
	{ -1325.000000, 3987.500000, -1079.968750 },
	{ -737.500000, 1887.500000, -1007.968750 },
	{ -2837.500000, 2137.500000, -1083.385742 },
	{ -3112.500000, 1137.500000, -791.968750 },
	{ -2275.000000, 3187.500000, -767.968750 },
	{ -1475.000000, 2962.500000, -847.968750 },
	{ -3425.000000, 2137.500000, -671.968750 },
	{ -3450.000000, 2912.500000, -903.968750 },
	{ -1725.000000, 3737.500000, -1050.131104 },
	{ -850.000000, 3237.500000, -1031.956299 },
	{ -2650.000000, 2512.500000, -1085.018555 },
	{ -2487.500000, 2037.500000, -1050.676147 },
	{ -1600.000000, 1175.000000, -959.968750 },
	{ -650.000000, 1937.500000, -743.482178 },
	{ -650.000000, 1775.000000, -692.995728 },
	{ -1012.500000, 1500.000000, -639.968750 },
	{ -3700.000000, 1275.000000, -811.867065 },
	{ -3112.500000, 1600.000000, -791.968750 },
	{ -2950.000000, 1850.000000, -1053.853516 },
	{ -1225.000000, 3475.000000, -1086.870605 },
	{ -1150.000000, 3300.000000, -1070.466187 },
	{ -925.000000, 3425.000000, -1050.419189 },
	{ -650.000000, 3300.000000, -1043.805176 },
	{ -625.000000, 2800.000000, -767.968750 },
	{ -2775.000000, 1650.000000, -1023.968750 },
	{ -3575.000000, 1100.000000, -808.125854 },
	{ -1212.500000, 1425.000000, -959.968750 },
	{ -1737.500000, 3000.000000, -783.968750 },
	{ -1462.500000, 2437.500000, -895.968750 },
	{ -862.500000, 2200.000000, -767.968750 },
	{ -2962.500000, 3550.000000, -671.968750 },
	{ -3462.500000, 2487.500000, -903.968750 },
	{ -1012.500000, 3150.000000, -1048.620605 },
	{ -562.500000, 3725.000000, -1087.434692 },
	{ -2062.500000, 3250.000000, -984.070923 },
	{ -2675.000000, 2112.500000, -1082.104248 },
	{ -2487.500000, 2400.000000, -1051.597046 },
	{ -2037.500000, 3137.500000, -838.662476 },
	{ -3062.500000, 1262.500000, -1023.968750 },
	{ -2887.500000, 2812.500000, -694.111816 },
	{ -2987.500000, 3250.000000, -1086.727539 },
	{ -2812.500000, 3762.500000, -1086.203857 },
	{ -2350.000000, 3537.500000, -1082.763184 },
	{ -2162.500000, 3837.500000, -967.968750 },
	{ -1562.500000, 3312.500000, -1079.254028 },
	{ -1375.000000, 3500.000000, -1085.550903 },
	{ -887.500000, 3700.000000, -1059.968750 },
	{ -2812.500000, 2287.500000, -1081.588135 },
	{ -2687.500000, 2362.500000, -1081.903198 },
	{ -2337.500000, 2412.500000, -1023.968750 },
	{ -1950.000000, 1437.500000, -895.968750 },
	{ -2850.000000, 1112.500000, -872.148926 },
	{ -1350.000000, 1862.500000, -959.968750 },
	{ -1600.000000, 2425.000000, -830.815613 },
	{ -3487.500000, 1262.500000, -809.627197 },
	{ -3475.000000, 1237.500000, -1023.968750 },
	{ -2875.000000, 2787.500000, -1085.673584 },
	{ -3012.500000, 2062.500000, -1073.808105 },
	{ -2550.000000, 3962.500000, -1087.083984 },
	{ -1512.500000, 3812.500000, -1079.644287 },
	{ -1100.000000, 3437.500000, -1073.367554 },
	{ -750.000000, 3562.500000, -1059.989502 },
	{ -850.000000, 2987.500000, -767.968750 },
	{ -575.000000, 2287.500000, -767.968750 },
	{ -1175.000000, 2337.500000, -959.968750 },
	{ -1850.000000, 3175.000000, -916.482300 },
	{ -2675.000000, 1125.000000, -954.482300 },
	{ -1562.500000, 1575.000000, -959.968750 },
	{ -600.000000, 525.000000, -759.968750 },
	{ -2962.500000, 2975.000000, -671.584595 },
	{ -3687.500000, 2275.000000, -751.524414 },
	{ -3437.500000, 2250.000000, -863.968750 },
	{ -2750.000000, 1500.000000, -791.968750 },
	{ -2862.500000, 3025.000000, -1088.080444 },
	{ -2650.000000, 3400.000000, -1086.712158 },
	{ -2037.500000, 3850.000000, -967.968750 },
	{ -2050.000000, 3537.500000, -1039.457031 },
	{ -1262.500000, 3625.000000, -1079.968750 },
	{ -1100.000000, 3725.000000, -1079.968750 },
	{ -1137.500000, 2975.000000, -1064.579102 },
	{ -1100.000000, 2800.000000, -1035.468262 },
	{ -1000.000000, 3300.000000, -1043.383545 },
	{ -900.000000, 3550.000000, -1069.937378 },
	{ -675.000000, 3437.500000, -1038.987061 },
	{ -625.000000, 3162.500000, -1048.860962 },
	{ -2825.000000, 1975.000000, -1071.794189 },
	{ -2875.000000, 1250.000000, -1023.968750 },
	{ -2625.000000, 1950.000000, -1080.477051 },
	{ -2512.500000, 2600.000000, -1060.309570 },
	{ -2675.000000, 1250.000000, -990.329102 },
	{ -1025.000000, 1262.500000, -618.168762 },
	{ -2850.000000, 3175.000000, -1091.269287 },
	{ -2275.000000, 3862.500000, -993.140991 },
	{ -1987.500000, 3650.000000, -1038.143188 },
	{ -1937.500000, 3475.000000, -1009.303223 },
	{ -1625.000000, 3925.000000, -1057.784912 },
	{ -575.000000, 3562.500000, -1064.084229 },
	{ -2450.000000, 3400.000000, -1092.235474 },
	{ -1675.000000, 3537.500000, -1058.036133 },
	{ -1187.500000, 2562.500000, -990.317749 },
	{ -1612.500000, 2975.000000, -815.968750 },
	{ -1175.000000, 4000.000000, -1059.968750 },
	{ -2200.000000, 2425.000000, -1023.968750 },
	{ -2162.500000, 3425.000000, -1036.134521 },
	{ -1450.000000, 2187.500000, -767.968750 },
	{ -1100.000000, 2187.500000, -767.968750 },
};

const float g_flPlayerEyeHeight = 70.0f;

static valid_item_pos kValidPositions_Viaduct[] =
{
	{ -1056.508423, 120.524803, 307.972595 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -1245.718750, -371.585114, 316.206665 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -1755.105469, -602.121094, 211.415222 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -1866.556030, -11.241785, 311.038757 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -1801.210083, 567.631775, 221.211823 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -2254.645996, -501.424133, 323.972595 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -2210.340576, 376.084320, 323.972595 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -1888.754272, 639.861633, 204.341263 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -1903.123413, -641.635986, 203.944336 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -1212.720703, 990.511353, 227.972595 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -1225.367554, -966.919922, 227.972595 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -2486.856934, -1201.215576, 194.879059 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -2568.440674, 1470.992432, 195.961288 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -1681.012573, -1190.597534, 131.972595 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -1668.416504, 1226.122070, 131.972595 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -2459.953125, 394.793518, 323.972595 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -2495.843994, -505.581940, 323.972595 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -1507.193359, -632.548096, 207.798416 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -1515.489746, 637.124756, 207.442322 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -1533.132202, 6.273134, 299.123474 - g_flPlayerEyeHeight,		kLootList_Halloween2011_CostumePieces },
	{ -1533.132202, 6.273134, 299.123474 - g_flPlayerEyeHeight,		kLootList_Halloween2011_CostumePieces },
	{ -1533.132202, 6.273134, 299.123474 - g_flPlayerEyeHeight,		kLootList_Halloween2011_CostumePieces },
	{ -1533.132202, 6.273134, 299.123474 - g_flPlayerEyeHeight,		kLootList_Halloween2011_CostumePieces },
	{ -1533.132202, 6.273134, 299.123474 - g_flPlayerEyeHeight,		kLootList_Halloween2011_CostumePieces },
	{ -1533.132202, 6.273134, 299.123474 - g_flPlayerEyeHeight,		kLootList_Halloween2011_CostumePieces },
	{ -1533.132202, 6.273134, 299.123474 - g_flPlayerEyeHeight,		kLootList_Halloween2011_CostumePieces },
	{ -1767.763306, -31.788916, 304.332611 - g_flPlayerEyeHeight,	kLootList_Halloween2011_CostumePieces },
	{ -1314.115601, 1.664654, 304.332611 - g_flPlayerEyeHeight,		kLootList_Halloween2011_CostumePieces },

	{ 1292.179932, -1308.389160, -11538.466797,		kLootList_Halloween2011_CostumePieces_HauntedQuality },
	{ 3102.983154, -515.724304, -11529.782227,		kLootList_Halloween2011_CostumePieces_HauntedQuality },
	{ 1707.592896, -167.414261, -11426.027344,		kLootList_Halloween2011_CostumePieces_HauntedQuality },
	{ 2377.932373, -418.106079, -11594.238281,		kLootList_Halloween2011_CostumePieces_HauntedQuality },
	{ 2020.802612, -990.747986, -11552.770508,		kLootList_Halloween2011_CostumePieces_HauntedQuality },
	{ 1584.247681, 8.084749, -11426.027344,			kLootList_Halloween2011_CostumePieces_HauntedQuality },
	{ 3102.983154, -515.724304, -11529.782227,		kLootList_Halloween2011_CostumePieces_HauntedQuality },
};

struct halloween_map_info
{
	const char	   *m_pszMapName;
	valid_item_pos *m_pPositions;
	int				m_pPositionCount;
};

static halloween_map_info g_HalloweenMapInfo[] =
{
	{ "cp_manor_event",		kValidPositions_MannManor,	ARRAYSIZE( kValidPositions_MannManor ) },
	{ "koth_viaduct_event",	kValidPositions_Viaduct,	ARRAYSIZE( kValidPositions_Viaduct ) },
};

COMPILE_TIME_ASSERT( ARRAYSIZE( g_HalloweenMapInfo ) == kHalloweenMapCount );

// -------------------------------------------------------------------------

GCConVar cv_halloween_min_players( "cv_halloween_min_players", "10" );
GCConVar cv_halloween_seconds_per_server_interval( "cv_halloween_seconds_per_server_interval", "300" ); // 450 = 7.5 minutes
GCConVar cv_halloween_resend_seconds( "cv_halloween_resend_seconds", "60" );

//-----------------------------------------------------------------------------

typedef CUtlMap< CSteamID, int, int > tVerifiers;
typedef CUtlMap< CSteamID, int, int > tItemClaimants;
typedef CUtlMap< CSteamID, int, int > tClaimReporters;

enum eHalloweenState
{
	kState_WaitingForReservedItem,
	kState_HasReservedItem,
	kState_WaitingForVerifiers,
	kState_WaitingForGrant,
};

struct halloween_server_data_t
{
	eHalloweenState m_eState;
	RTime32 m_rtReservedItemTime;
	RTime32 m_rtNotifyTime;
	RTime32 m_rtClaimTime;
	EHalloweenMap m_eMap;
	int m_aItemPosIdx[kHalloweenMapCount];
	int m_aNumVotesPerMap[kHalloweenMapCount];
	int m_iNumVerifiers;
	int m_iNumVotes_NotCheating;
	int m_iNumVotes_Cheating;
	bool m_bUsedServerCheats;
	CSteamID m_steamIDRecipient;
	tVerifiers m_mapVerifiers;
	tClaimReporters m_mapClaimReporters;
	tItemClaimants m_mapItemClaimants;

	halloween_server_data_t()
		: m_eState( kState_WaitingForReservedItem )
		, m_rtReservedItemTime( 0 )
		, m_rtNotifyTime( 0 )
		, m_eMap( kHalloweenMap_MannManor )
		, m_rtClaimTime( 0 )
		, m_iNumVerifiers( 0 )
		, m_iNumVotes_NotCheating( 0 )
		, m_iNumVotes_Cheating( 0 )
		, m_bUsedServerCheats( false )
		, m_mapVerifiers( DefLessFunc( CSteamID ) )
		, m_mapClaimReporters( DefLessFunc( CSteamID ) )
		, m_mapItemClaimants( DefLessFunc( CSteamID ) )
	{
		for ( int i = 0; i < kHalloweenMapCount; i++ )
		{
			m_aItemPosIdx[i] = 0;
			m_aNumVotesPerMap[i] = 0;
		}
	}

	halloween_server_data_t( const halloween_server_data_t &other )
	{
		*this = other;
	}

	// @note Tom Bui: Only here, because the operator= of CUtlRBTree (which CUtlMap uses) is protected??!?
	halloween_server_data_t& operator=( const halloween_server_data_t &rhs )
	{
		m_eState = rhs.m_eState;
		m_rtReservedItemTime = rhs.m_rtReservedItemTime;
		m_rtNotifyTime = rhs.m_rtNotifyTime;
		m_rtClaimTime = rhs.m_rtClaimTime;
		for ( int i = 0; i < kHalloweenMapCount; i++ )
		{
			m_aItemPosIdx[i] = rhs.m_aItemPosIdx[i];
			m_aNumVotesPerMap[i] = rhs.m_aNumVotesPerMap[i];
		}
		m_iNumVerifiers = rhs.m_iNumVerifiers;
		m_iNumVotes_NotCheating = rhs.m_iNumVotes_NotCheating;
		m_iNumVotes_Cheating = rhs.m_iNumVotes_Cheating;
		m_bUsedServerCheats = rhs.m_bUsedServerCheats;
		m_steamIDRecipient = rhs.m_steamIDRecipient;
		// WHY!?
		m_mapVerifiers.AccessTree()->CopyFrom( *const_cast<halloween_server_data_t&>(rhs).m_mapVerifiers.AccessTree() );
		m_mapClaimReporters.AccessTree()->CopyFrom( *const_cast<halloween_server_data_t&>(rhs).m_mapClaimReporters.AccessTree() );
		m_mapItemClaimants.AccessTree()->CopyFrom( *const_cast<halloween_server_data_t&>(rhs).m_mapItemClaimants.AccessTree() );
		return *this;
	}
};

typedef CUtlMap< uint32, halloween_server_data_t, int > tHalloweenServerDataMap;
typedef CUtlLinkedList< CSteamID, int > tWaitingGameSessions;

class CHalloweenData
{
public:
	CHalloweenData()
		: m_mapHalloweenServerData( DefLessFunc( uint32 ) )
	{
	}

	tHalloweenServerDataMap m_mapHalloweenServerData;
	tWaitingGameSessions m_listPriorityGameSessions;
	
};

CHalloweenData gHalloweenData;

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
static halloween_server_data_t &GetServerData( uint32 nServerAccountID )
{
	Assert( nServerAccountID > 0 );

	int idx = gHalloweenData.m_mapHalloweenServerData.Find( nServerAccountID );
	if ( gHalloweenData.m_mapHalloweenServerData.IsValidIndex( idx ) == false )
	{
		idx = gHalloweenData.m_mapHalloweenServerData.Insert( nServerAccountID );
	}

	halloween_server_data_t &data = gHalloweenData.m_mapHalloweenServerData[idx];
	return data;
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
static bool ReportClaim( halloween_server_data_t &data, const CSteamID &steamIDReporter, const CSteamID &steamIDClaimant )
{
	// has this client already reported?
	if ( data.m_mapClaimReporters.IsValidIndex( data.m_mapClaimReporters.Find( steamIDReporter ) ) == true )
	{
		return false;
	}
	data.m_mapClaimReporters.Insert( steamIDReporter );

	// increment the number of claims for the claimer
	int idx = data.m_mapItemClaimants.Find( steamIDClaimant );
	if ( data.m_mapItemClaimants.IsValidIndex( idx ) == false )
	{
		idx = data.m_mapItemClaimants.Insert( steamIDClaimant, 0 );
	}
	int &iCount = data.m_mapItemClaimants[ idx ];
	++iCount;
	return true;
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
static const valid_item_pos& GetValidItemPosForServer( const halloween_server_data_t &data, unsigned int unMapIndex )
{
	Assert( unMapIndex <= kHalloweenMapCount );
	
	return g_HalloweenMapInfo[ unMapIndex ].m_pPositions[ data.m_aItemPosIdx[ unMapIndex ] ];
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
static int GetValidItemPosCountForServer( const halloween_server_data_t &data, unsigned int unMapIndex )
{
	Assert( unMapIndex <= kHalloweenMapCount );

	return g_HalloweenMapInfo[ unMapIndex ].m_pPositionCount;
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
GCConVar cv_halloween_min_map_agreement_percentage( "cv_halloween_min_map_agreement_percentage", "0.8" );

static int GetVotedMapForServer( const halloween_server_data_t &data )
{
	Assert( kHalloweenMapCount > 0 );

	int iTotalVotes = data.m_aNumVotesPerMap[0];
	int iBestVoteCount = data.m_aNumVotesPerMap[0];
	int iBestVoteIndex = 0;

	for ( int i = 1; i < kHalloweenMapCount; i++ )
	{
		const int iThisVoteCount = data.m_aNumVotesPerMap[i];

		iTotalVotes += iThisVoteCount;
		if ( iThisVoteCount > iBestVoteCount )
		{
			iBestVoteCount = iThisVoteCount;
			iBestVoteIndex = i;
		}
	}

	if ( (float)iBestVoteCount / (float)iTotalVotes < cv_halloween_min_map_agreement_percentage.GetFloat() )
		return -1;

	return iBestVoteIndex;
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
static void NotifyClientsOfReservedItem( halloween_server_data_t &data, CTFGSSession *pGameSession )
{
	GCSDK::CProtoBufMsg<CMsgGC_Halloween_ReservedItem> msg( k_EMsgGC_Halloween_ReservedItem );

	for ( unsigned int iMap = 0; iMap < kHalloweenMapCount; ++iMap )
	{
		const valid_item_pos &pos = GetValidItemPosForServer( data, iMap );

		msg.Body().add_x( pos.x );
		msg.Body().add_y( pos.y );
		msg.Body().add_z( pos.z );
	}

	// Whee hackyhackyhack. Set one extra bit in the message to true to indicate that *if* this happens
	// on Viaduct they should announce the message slightly differently.
	msg.Body().set_spawn_meta_info( kValidPositions_Viaduct[ data.m_aItemPosIdx[ kHalloweenMap_Viaduct ] ].eLootList == kLootList_Halloween2011_CostumePieces_HauntedQuality ? 1 : 0 );

	for ( int iClient = 0; iClient < pGameSession->GetUserCount(); ++iClient )
	{
		const CSteamID &steamID = pGameSession->GetUserID( iClient );
		GGCTF()->BSendGCMsgToClient( steamID, msg );
	}
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
static bool BYieldingAddSpecialEventItemRecord( GCSDK::CSQLAccess &sqlAccess, halloween_server_data_t &data, CEconItem *pItem, eSpecialEventID eventID, CTFGSSession *pTFGameSession, CTFUserSession *pUserSession, RTime32 timeReserved )
{
	CSchSpecialEventItem schSpecialEventItem;
	schSpecialEventItem.m_usEventID = eventID;
	schSpecialEventItem.m_ulItemID = pItem->GetItemID();
	schSpecialEventItem.m_unNumVerifiers = data.m_iNumVerifiers;
	schSpecialEventItem.m_unNumReportedCheats = data.m_iNumVotes_Cheating;
	schSpecialEventItem.m_unUsedServerCheats = data.m_bUsedServerCheats;

	if ( pTFGameSession )
	{
		schSpecialEventItem.m_unServerIP = pTFGameSession->GetAddr();
		schSpecialEventItem.m_unServerPort = pTFGameSession->GetPort();
		schSpecialEventItem.m_unServerAccountID = pTFGameSession->GetAccountID();
	}
	else
	{
		schSpecialEventItem.m_unServerIP = 0;
		schSpecialEventItem.m_unServerPort = 0;
		schSpecialEventItem.m_unServerAccountID = 0;
	}
	if ( pUserSession )
	{
		schSpecialEventItem.m_unClaimerIP = pUserSession->GetIPPublic();
	}
	else
	{
		schSpecialEventItem.m_unClaimerIP = 0;
	}
	schSpecialEventItem.m_timeReserved = timeReserved;
	schSpecialEventItem.m_timeClaimed = CRTime::RTime32TimeCur();

	return sqlAccess.BYieldingInsertRecord( &schSpecialEventItem );
}

//-----------------------------------------------------------------------------
//
//-----------------------------------------------------------------------------
class CGCHalloween_GrantItem : public CGCTFJob
{
public:
	CGCHalloween_GrantItem( CGCTF *pGCTF, const CSteamID &steamIDGameServer ) 
		: CGCTFJob( pGCTF )
		, m_steamIDGameServer( steamIDGameServer )
	{
	}

	bool BYieldingRunGCJob()
	{
		CTFGSSession *pTFGameSession = m_pGCTF->YieldingGetLockedTFGSSession( m_steamIDGameServer );
		if ( pTFGameSession == NULL )
		{
			GCSDK::EmitWarning( GCSDK::SPEW_GC, SPEW_ALWAYS, "CGCHalloween_GrantItem - Couldn't find TF session %s.\n", m_steamIDGameServer.Render() );
			return true;
		}

		if ( !pTFGameSession->GetIsAuthenticated() )
		{
			GCSDK::EmitWarning( GCSDK::SPEW_GC, SPEW_ALWAYS, "CGCHalloween_GrantItem - Session not authenticated %s.\n", m_steamIDGameServer.Render() );
			return true;
		}

		halloween_server_data_t &data = GetServerData( pTFGameSession->GetAccountID() );
		if ( data.m_eState != kState_WaitingForGrant )
			return true;

		RTime32 timeReserved = data.m_rtReservedItemTime;

		// start over giving out items
		data.m_eState = kState_WaitingForReservedItem;
		data.m_rtReservedItemTime = CRTime::RTime32TimeCur();

		CSteamID steamIDRecipient = data.m_steamIDRecipient;

		// user is not logged in anymore?
		CTFUserSession *pUserSession = m_pGCTF->YieldingGetLockedTFUserSession( steamIDRecipient );
		if ( pUserSession == NULL )
		{
			GCSDK::EmitWarning( GCSDK::SPEW_GC, SPEW_ALWAYS, "Halloween - Recipient %s is not in %s game server.\n", steamIDRecipient.Render(), m_steamIDGameServer.Render() );
			return true;			
		}

		// what level did the clients tell us they're playing on?
		int iLevelIndex = GetVotedMapForServer( data );
		if ( iLevelIndex < 0 )
		{
			GCSDK::EmitWarning( GCSDK::SPEW_GC, SPEW_ALWAYS, "Halloween - Disagreement over level for server %s.\n", m_steamIDGameServer.Render() );
			return true;
		}

		// retrieve loot list
		const CEconLootListDefinition *pLootListDef = g_pHalloweenLootLists[ GetValidItemPosForServer( data, iLevelIndex ).eLootList ];
		if ( pLootListDef == NULL )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Halloween - Could not find loot list!\n" );
			return true;
		}

		// create item from loot list
		CEconItem *pItem = pLootListDef->GenerateSingleRollSingleItem( pUserSession->GetEconGameAccount() );
		if ( pItem == NULL )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Halloween - Could not generate an item for %s!\n", steamIDRecipient.Render() );
			return true;
		}
		pItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_DROPPED ) );
		pItem->SetOrigin( kEconItemOrigin_HalloweenDrop );

		GCSDK::CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( "HalloweenGrantItem" );

		// add to transaction and commit to DB
		if ( pUserSession->BYieldingAddItemToTransaction( &sqlAccess, pItem, k_EItemActionHalloweenDrop, steamIDRecipient.GetAccountID() ) == false ||
			 BYieldingAddSpecialEventItemRecord( sqlAccess, data, pItem, kSpecialEventID_Halloween_2011, pTFGameSession, pUserSession, timeReserved ) == false ||
			 sqlAccess.BCommitTransaction() == false )
		{
			delete pItem;
			GCSDK::EmitError( GCSDK::SPEW_GC, "Halloween - Failed to add/commit item for %s!\n", steamIDRecipient.Render() );
			return true;
		}

		// commit to memory
		ADDOBJECT( pUserSession->GetSOCache(), pItem );

		// notify everyone
		if ( pTFGameSession )
		{
			// start building the message
			GCSDK::CProtoBufMsg<CMsgGC_Halloween_GrantItemResponse> msg_response( k_EMsgGC_Halloween_GrantItemResponse );
			msg_response.Body().set_recipient_account_id( steamIDRecipient.GetAccountID() );
			for ( int i = 0; i < pTFGameSession->GetUserCount(); ++i )
			{
				const CSteamID &steamID = pTFGameSession->GetUserID( i );
				m_pGCTF->BSendGCMsgToClient( steamID, msg_response );
			}
		}
		return true;
	}

protected:
	CSteamID m_steamIDGameServer;
};

//-----------------------------------------------------------------------------

void Halloween_ProcessPriorityGameSessions()
{
	int iNext = 0;
	for ( int iCur = gHalloweenData.m_listPriorityGameSessions.Head(); iCur != gHalloweenData.m_listPriorityGameSessions.InvalidIndex(); iCur = iNext )
	{
		iNext = gHalloweenData.m_listPriorityGameSessions.Next( iCur );
		const CSteamID &steamIDGameServer = gHalloweenData.m_listPriorityGameSessions[iCur];
		CTFGSSession *pGameSession = GGCTF()->FindTFGSSession( steamIDGameServer );
		if ( pGameSession == NULL || !pGameSession->GetIsAuthenticated() )
		{
			gHalloweenData.m_listPriorityGameSessions.Remove( iCur );
			continue;
		}
		halloween_server_data_t &data = GetServerData( pGameSession->GetAccountID() );
		if ( data.m_eState == kState_WaitingForReservedItem )
		{
			gHalloweenData.m_listPriorityGameSessions.Remove( iCur );
			continue;
		}
		// run normal halloween logic for this game session
		Halloween_Run( pGameSession );		
	}	
}

//-----------------------------------------------------------------------------

void Halloween_Run( CTFGSSession *pGameSession )
{
	// membership has its priveledges
	if ( !pGameSession->GetIsAuthenticated() )
		return;

	const CSteamID &steamIDGameServer = pGameSession->GetSteamID();
	halloween_server_data_t &data = GetServerData( pGameSession->GetAccountID() );

	const RTime32 rtNow = CRTime::RTime32TimeCur();

	switch ( data.m_eState )
	{
		case kState_WaitingForReservedItem:
		{
			// need a minimum number of players
			if ( pGameSession->GetUserCount() < cv_halloween_min_players.GetInt() )
				return;

			const int reservedItemIntervalSeconds = cv_halloween_seconds_per_server_interval.GetInt();

			// if uninitialized, set the reserve time to "now" so that servers have to wait at least the interval
			// so that they can't rotate ip addresses or whatever
			if ( data.m_rtReservedItemTime == 0 )
			{
				data.m_rtReservedItemTime = rtNow;
			}

			// has this server reserved an item within the interval?
			if ( rtNow > CRTime::RTime32DateAdd( data.m_rtReservedItemTime, reservedItemIntervalSeconds, k_ETimeUnitSecond ) )
			{
				data.m_eState = kState_HasReservedItem;
				data.m_rtReservedItemTime = rtNow;
				data.m_rtNotifyTime = rtNow;
				for ( int i = 0; i < kHalloweenMapCount; i++ )
				{
					data.m_aItemPosIdx[i] = RandomInt( 0, GetValidItemPosCountForServer( data, i ) - 1 );
					data.m_aNumVotesPerMap[i] = 0;
				}
				// reset
				data.m_rtClaimTime = 0;
				data.m_iNumVerifiers = 0;
				data.m_iNumVotes_NotCheating = 0;
				data.m_iNumVotes_Cheating = 0;
				data.m_bUsedServerCheats = 0;
				data.m_mapVerifiers.Purge();
				data.m_mapClaimReporters.Purge();
				data.m_mapItemClaimants.Purge();
				// notify clients that there's an item for them to pickup
				NotifyClientsOfReservedItem( data, pGameSession );
			}
		}
		break;
		case kState_HasReservedItem:
		{
			const int reservedItemResendIntervalSeconds = cv_halloween_resend_seconds.GetInt();
			// has someone claimed this item?  has enough time passed to receive all the claim reports?
			if ( data.m_rtClaimTime != 0 && rtNow > CRTime::RTime32DateAdd( data.m_rtClaimTime, 2, k_ETimeUnitSecond ) )
			{
				// find the best recipient
				CSteamID steamIDRecipient;
				int iBest = -1;
				FOR_EACH_MAP_FAST( data.m_mapItemClaimants, idx )
				{
					int iClaims = data.m_mapItemClaimants[idx];
					if ( iClaims > iBest )
					{
						steamIDRecipient = data.m_mapItemClaimants.Key( idx );
						iBest = iClaims;
					}
				}

				// this should never happen, but it has been...
				if ( steamIDRecipient.GetAccountID() == 0 )
				{
					data.m_eState = kState_WaitingForReservedItem;
					data.m_rtReservedItemTime = 0;
					GCSDK::EmitError( GCSDK::SPEW_GC, "Halloween - Recipient is invalid, starting over... (%d claim time)\n", data.m_rtClaimTime );
					break;
				}

				// notify clients  that the item was claimed--this stops them from reporting and also removes the item
				{
					GCSDK::CProtoBufMsg<CMsgGC_Halloween_ItemClaimed> msg( k_EMsgGC_Halloween_ItemClaimed );
					for ( int i = 0; i < pGameSession->GetUserCount(); ++i )
					{
						const CSteamID &steamID = pGameSession->GetUserID( i );
						GGCTF()->BSendGCMsgToClient( steamID, msg );
					}
				}

				data.m_eState = kState_WaitingForVerifiers;				
				data.m_steamIDRecipient = steamIDRecipient;
				data.m_iNumVerifiers = 0;
				// have everyone who *hasn't* reported tell us if they think the recipient was eligible
				{
					GCSDK::CProtoBufMsg<CMsgGC_PickupItemEligibility_Query> msg( k_EMsgGC_PickupItemEligibility_Query );
					msg.Body().set_account_id( steamIDRecipient.GetAccountID() );
					msg.Body().set_seconds_ago( max( 1, CRTime::RTime32TimeCur() - data.m_rtClaimTime ) );
					for ( int i = 0; i < pGameSession->GetUserCount(); ++i )
					{
						const CSteamID &steamID = pGameSession->GetUserID( i );
						if ( data.m_mapClaimReporters.Find( steamID ) == data.m_mapClaimReporters.InvalidIndex() )
						{
							GGCTF()->BSendGCMsgToClient( steamID, msg );
							++data.m_iNumVerifiers;
						}
					}
				}
			}
			// if no one has picked up the item in a while, then notify again to make sure that everyone knows
			else if ( rtNow > CRTime::RTime32DateAdd( data.m_rtNotifyTime, reservedItemResendIntervalSeconds, k_ETimeUnitSecond ) )
			{
				data.m_rtNotifyTime = rtNow;
				NotifyClientsOfReservedItem( data, pGameSession );
			}
		}
		break;
		case kState_WaitingForVerifiers:
		{
			// wait at least 2 more seconds for all the verifiers to send in their votes
			if ( rtNow > CRTime::RTime32DateAdd( data.m_rtClaimTime, 4, k_ETimeUnitSecond ) )
			{
				data.m_eState = kState_WaitingForGrant;
				// start the job!
				CGCHalloween_GrantItem *pGrantItemJob = new CGCHalloween_GrantItem( GGCTF(), steamIDGameServer );
				pGrantItemJob->StartJob( NULL );
			}
		}
		break;
		case kState_WaitingForGrant:
		{
			// do nothing, the job will reset the state
		}
		break;
	} // switch
}

void Halloween_ServerStopped( CTFGSSession *pGameSession )
{
	gHalloweenData.m_listPriorityGameSessions.FindAndRemove( pGameSession->GetSteamID() );
	if ( pGameSession->GetAccountID() != 0 )
	{
		gHalloweenData.m_mapHalloweenServerData.Remove( pGameSession->GetAccountID() );
	}
}

//-----------------------------------------------------------------------------
// Client notifies GC that someone picked up the item
//-----------------------------------------------------------------------------
class CGCHalloween_GrantItemRequest : public CGCTFJob
{
public:
	CGCHalloween_GrantItemRequest( CGCTF *pGC ) : CGCTFJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg<CMsgGC_Halloween_GrantItem> msg( pNetPacket );
		CSteamID steamIDReporter( msg.Hdr().client_steam_id(), GCSDK::GGCHost()->GetUniverse(), k_EAccountTypeIndividual );

		CTFUserSession *pUserSessionReporter = m_pGCTF->FindTFUserSession( steamIDReporter );
		if ( pUserSessionReporter == NULL )
		{
			return true;
		}
		CSteamID steamIDRecipient( msg.Body().recipient_account_id(), GCSDK::GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		CTFUserSession *pUserSessionRecipient = m_pGCTF->FindTFUserSession( steamIDRecipient );
		if ( pUserSessionRecipient == NULL )
		{
			return true;
		}

		// game server does not exist anymore?
		CSteamID steamIDGameServer = pUserSessionReporter->GetSteamIDGS();
		CTFGSSession *pTFGameSession = m_pGCTF->FindTFGSSession( steamIDGameServer );
		if ( pTFGameSession == NULL )
		{
			return true;
		}
		// claimer is not on the same game server?
		if ( steamIDGameServer != pUserSessionRecipient->GetSteamIDGS() )
		{
			return true;
		}

		if ( !pTFGameSession->GetIsAuthenticated() )
		{
			GCSDK::EmitInfo( GCSDK::SPEW_GC, 4, 4, "Halloween - Client %s is trying to give out an item to %s, but Game Server %s is not authenticated.\n",
							 steamIDReporter.Render(), steamIDRecipient.Render(), steamIDGameServer.Render() );
			return true;
		}

		halloween_server_data_t &data = GetServerData( pTFGameSession->GetAccountID() );

		// some server is trying to grant an item, but they don't have an item reserved anymore
		if ( data.m_eState != kState_HasReservedItem )
		{
			GCSDK::EmitInfo( GCSDK::SPEW_GC, 4, 4, "Halloween - Client %s is trying to give out an item to %s, but Game Server %s is not accepting claims anymore.\n",
							 steamIDReporter.Render(), steamIDRecipient.Render(), steamIDGameServer.Render() );
			return true;
		}

		// has this client already reported?
		if ( ReportClaim( data, steamIDReporter, steamIDRecipient ) == false )
		{
			return true;
		}

		// set first claim time
		if ( data.m_rtClaimTime == 0 )
		{
			data.m_rtClaimTime = CRTime::RTime32TimeCur();
			// add to high priority list so we process it more often than normal
			gHalloweenData.m_listPriorityGameSessions.AddToTail( steamIDGameServer );
		}

		// Track whether or not the recipient had noclip
		data.m_bUsedServerCheats |= msg.Body().flagged();

		// count the reporter's level vote
		uint32 unLevelId = msg.Body().level_id();
		if ( unLevelId < ARRAYSIZE( data.m_aNumVotesPerMap ) )
		{
			data.m_aNumVotesPerMap[unLevelId]++;
		}

		return true;
	}
};
GC_REG_JOB( CGCTF, CGCHalloween_GrantItemRequest, "CGCHalloween_GrantItemRequest", k_EMsgGC_Halloween_GrantItem, GCSDK::k_EServerTypeGC );

class CGCHalloween_CheatQueryResponse : public CGCTFJob
{
public:
	CGCHalloween_CheatQueryResponse( CGCTF *pGC ) : CGCTFJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg<CMsgGC_PickupItemEligibility_QueryResponse> msg( pNetPacket );
		CSteamID steamIDVerifier( msg.Hdr().client_steam_id(), GCSDK::GGCHost()->GetUniverse(), k_EAccountTypeIndividual );

		CTFUserSession *pUserSessionReporter = m_pGCTF->FindTFUserSession( steamIDVerifier );
		if ( pUserSessionReporter == NULL )
		{
			return true;
		}
		CSteamID steamIDRecipient( msg.Body().account_id(), GCSDK::GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		CTFUserSession *pUserSessionRecipient = m_pGCTF->FindTFUserSession( steamIDRecipient );
		if ( pUserSessionRecipient == NULL )
		{
			return true;
		}

		// game server does not exist anymore?
		CSteamID steamIDGameServer = pUserSessionReporter->GetSteamIDGS();
		CTFGSSession *pTFGameSession = m_pGCTF->FindTFGSSession( steamIDGameServer );
		if ( pTFGameSession == NULL )
		{
			return true;
		}
		// claimer is not on the same game server?
		if ( steamIDGameServer != pUserSessionRecipient->GetSteamIDGS() )
		{
			return true;
		}

		if ( !pTFGameSession->GetIsAuthenticated() )
		{
			GCSDK::EmitInfo( GCSDK::SPEW_GC, 4, 4, "Halloween - Client %s is trying to vote on the PVS to give out an item to %s, but Game Server %s is not authenticated.\n",
							 steamIDVerifier.Render(), steamIDRecipient.Render(), steamIDGameServer.Render() );
			return true;
		}

		halloween_server_data_t &data = GetServerData( pTFGameSession->GetAccountID() );

		// some server is trying to grant an item, but they don't have an item reserved anymore
		if ( data.m_eState != kState_WaitingForVerifiers )
		{
			GCSDK::EmitInfo( GCSDK::SPEW_GC, 4, 4, "Halloween - Client %s is trying to vote on the PVS to give out an item to %s, but Game Server %s is not in the right state.\n",
							 steamIDVerifier.Render(), steamIDRecipient.Render(), steamIDGameServer.Render() );
			return true;
		}

		// record that this person voted in the PVS
		if ( data.m_mapVerifiers.IsValidIndex( data.m_mapVerifiers.Find( steamIDVerifier ) ) == true )
		{
			return true;
		}
		data.m_mapVerifiers.Insert( steamIDVerifier );

		if ( msg.Body().was_eligible() )
		{
			++data.m_iNumVotes_NotCheating;
		}
		else
		{
			++data.m_iNumVotes_Cheating;
		}

		// record the map this person voted for
		uint32 unLevelId = msg.Body().level_id();
		if ( unLevelId < ARRAYSIZE( data.m_aNumVotesPerMap ) )
		{
			data.m_aNumVotesPerMap[unLevelId]++;
		}

		return true;
	}
};
GC_REG_JOB( CGCTF, CGCHalloween_CheatQueryResponse, "CGCHalloween_CheatQueryResponse", k_EMsgGC_Halloween_Cheat_QueryResponse, GCSDK::k_EServerTypeGC );
