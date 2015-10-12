#include "cbase.h"
#include "asw_persistent_marines.h"
#include "c_asw_player.h"
#include "asw_marine_profile.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "filesystem.h"
#include "asw_recruit_names.h"
#include "steam/isteamremotestorage.h"
#include "engine/IEngineSound.h"
#include "missionchooser/iasw_mission_chooser.h"
#include "asw_inventory_manager.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

static ConVar asw_current_persistent_marine("asw_current_persistent_marine", "-1", FCVAR_ARCHIVE, "Persistent Marine ID of your currently selected marine" );

ConVar asw_xp_base_next_level("asw_xp_base_next_level", "500", FCVAR_CHEAT, "Amount of XP needed to earn their first skill point.");
ConVar asw_xp_next_level_growth("asw_xp_next_level_growth", "1.05", FCVAR_CHEAT, "Amount the next level grows each level.");
ConVar asw_steam_cloud( "asw_steam_cloud", "0", FCVAR_NONE, "Whether persistent marines should be stored on the Steam Cloud" );
ConVar asw_steam_cloud_debug( "asw_steam_cloud_debug", "1", FCVAR_NONE, "Whether persistent marines should be stored on the Steam Cloud" );
extern ConVar asw_money_gamble_free;

CASW_Persistent_Marines g_PersistentMarines;

CASW_Persistent_Marines* ASWPersistentMarines()
{
	return &g_PersistentMarines;
}

CASW_Persistent_Marines::CASW_Persistent_Marines()
{
	m_bLoadedPersistentMarines = false;
	m_iHighestPersistentID = 0;
	m_pRecruitNames = new CASW_Recruit_Names();
}

CASW_Persistent_Marines::~CASW_Persistent_Marines()
{
	m_Recruits.PurgeAndDeleteElements();
	m_PersistentMarines.PurgeAndDeleteElements();
	delete m_pRecruitNames;
}


// -------------------------------------------------------------------------------------------------------------
// Recruiting
// -------------------------------------------------------------------------------------------------------------

ASW_Voice_Type g_maleVoices[] =
{
	ASW_VOICE_SARGE,
	ASW_VOICE_JAEGER,
	ASW_VOICE_WOLFE,
	ASW_VOICE_BASTILLE,
	ASW_VOICE_CRASH,
	ASW_VOICE_FLYNN,
	ASW_VOICE_VEGAS,
};

ASW_Voice_Type g_femaleVoices[] =
{
	ASW_VOICE_WILDCAT,
	ASW_VOICE_FAITH,
};

ASW_Voice_Type PickRandomVoice( bool bFemale )
{
	if ( bFemale )
	{
		return g_femaleVoices[ RandomInt( 0, NELEMS( g_femaleVoices ) - 1 ) ];
	}

	return g_maleVoices[ RandomInt( 0, NELEMS( g_maleVoices ) - 1 ) ];
}

void CASW_Persistent_Marines::GenerateRecruits()
{
	// TODO: check last recruit time and disallow recruiting again so soon

	// delete current recruits
	m_iPersistentMarineVersion = -1;
	m_Recruits.PurgeAndDeleteElements();
	// TODO: What about panels like RosterEntry, etc. that are holding pointers to the old CASW_Marine_Profiles?

	// generate N random recruits
	CUniformRandomStream randomStream;
	int iSeed = (int)( Plat_FloatTime() * 100 );
	Msg( "Set recruit generation seed to %d\n", iSeed );
	randomStream.SetSeed( iSeed );
	int iNumProfiles = 4;

	for ( int i=0;i<iNumProfiles;i++ )
	{
		CASW_Marine_Profile *pProfile = new CASW_Marine_Profile();

		pProfile->m_Age = randomStream.RandomInt( 20, 30 );
		pProfile->m_bNickname = true;
		pProfile->m_bMiddleInitial = true;
		pProfile->SetFemale( false );

		pProfile->SetMarineClass( (ASW_Marine_Class) i );

		if ( pProfile->GetMarineClass() == MARINE_CLASS_TECH )
		{	
			pProfile->SetFemale( true );
		}

		pProfile->SetVoiceType( PickRandomVoice( pProfile->IsFemale() ) );

		int iSkillPoints = 0;

		// clear all skill points
		for ( int k=0;k<ASW_MAX_MARINE_SKILLS;k++ )
		{
			pProfile->SetMarineSkill( k , 0 );
		}
		pProfile->m_iSpareSkillPoints = 1;
		pProfile->SetLevel( 1 );	// all marines start at level 1

		// give default skill points
		for ( int k=0;k<ASW_MAX_MARINE_SKILLS;k++ )
		{
			CASW_Skill_Details* pDetails = MarineSkills()->GetSkillDetails( pProfile->GetMarineClass(), k );
			if ( pDetails )
			{
				pProfile->SetMarineSkill( k , pDetails->m_iDefaultSkillPoints );
			}
		}
		// set healing skill in the 5th skill slot
 		CASW_Skill_Details* pDetails = MarineSkills()->GetSkillDetails( pProfile->GetMarineClass(), "Heal Station" );
 		if ( pDetails )
 		{
 			pProfile->SetSelectedSkill( 4, pDetails->m_iSkillIndex );
 		}

		pProfile->SetXP( 0 );
		pProfile->m_bFreshRecruit = true;

		// clear properties we're not interesting in testing at the moment
		pProfile->m_RankName[0] = 0;
		pProfile->m_FirstName[0] = 0;
		pProfile->m_LastName[0] = 0;
		pProfile->m_PrefixName[0] = 0;
		pProfile->m_SuffixName[0] = 0;
		pProfile->m_Bio[0] = 0;

		m_pRecruitNames->CreateNameFor( pProfile, iSkillPoints, &randomStream );
		m_pRecruitNames->CreateBioFor( pProfile, &randomStream );

		m_Recruits.AddToTail( pProfile );
	}
}

int CASW_Persistent_Marines::GetNumRecruits()
{
	return m_Recruits.Count();
}

CASW_Marine_Profile* CASW_Persistent_Marines::GetRecruit( int iRecruitNum )
{
	if ( iRecruitNum < 0 || iRecruitNum >= m_Recruits.Count() )
		return NULL;

	return m_Recruits[iRecruitNum];
}

bool CASW_Persistent_Marines::HireRecruit( int iRecruitNum )
{
	return HireRecruit( GetRecruit( iRecruitNum ) );
}

bool CASW_Persistent_Marines::HireRecruit( CASW_Marine_Profile* pProfile )
{
	if ( !pProfile )
		return false;

	int iRecruitNum = m_Recruits.Find( pProfile );
	if ( iRecruitNum == m_Recruits.InvalidIndex() )
		return false;

	m_PersistentMarines.AddToTail( pProfile );
	m_Recruits.Remove( iRecruitNum );
	// TODO: Subtract money from the player for this recruit?

	pProfile->m_iPersistentMarineID = ++m_iHighestPersistentID;

	SavePersistentMarines();

	return true;
}

// -------------------------------------------------------------------------------------------------------------
// Player's stored marines
// -------------------------------------------------------------------------------------------------------------

int CASW_Persistent_Marines::GetNumPersistentMarines()
{
	if ( !m_bLoadedPersistentMarines )
	{
		LoadPersistentMarines();
	}
	return m_PersistentMarines.Count();
}

int CASW_Persistent_Marines::GetMaxPersistentMarines()
{
	return 6;
}

CASW_Marine_Profile* CASW_Persistent_Marines::GetPersistentMarine( int iMarineNum )
{
	if ( !m_bLoadedPersistentMarines )
	{
		LoadPersistentMarines();
	}

	if ( iMarineNum < 0 || iMarineNum >= m_PersistentMarines.Count() )
		return NULL;

	return m_PersistentMarines[iMarineNum];
}

void CASW_Persistent_Marines::UpdatePersistentMarine( int iMarineNum, CASW_Marine_Profile *pNewProfile )
{
	CASW_Marine_Profile* pProfile = GetPersistentMarine( iMarineNum );
	if ( !pProfile )
		return;

	// copy profile data across
	KeyValues *pKeys = pNewProfile->GetKeyValuesCopy();
	pProfile->ApplyKeyValues( pKeys );
	pKeys->deleteThis();

	SavePersistentMarines();
}

bool GetFileFromRemoteStorage( ISteamRemoteStorage *pRemoteStorage, const char *pszRemoteFileName, const char *pszLocalFileName )
{
	bool bSuccess = false;

	// check if file exists in Steam Cloud first
	int32 nFileSize = pRemoteStorage->GetFileSize( pszRemoteFileName );

	if ( nFileSize > 0 )
	{
		CUtlMemory<char> buf( 0, nFileSize );
		if ( pRemoteStorage->FileRead( pszRemoteFileName, buf.Base(), nFileSize ) == nFileSize )
		{
			FileHandle_t hFile = g_pFullFileSystem->Open( pszLocalFileName, "wb", "MOD" );
			if( hFile )
			{
				bSuccess = g_pFullFileSystem->Write( buf.Base(), nFileSize, hFile ) == nFileSize;
				g_pFullFileSystem->Close( hFile );

				if ( asw_steam_cloud_debug.GetBool() )
				{
					if ( bSuccess )
					{
						DevMsg( "[Cloud]: SUCCEESS retrieved %s from remote storage into %s\n", pszRemoteFileName, pszLocalFileName );
					}
					else
					{
						DevMsg( "[Cloud]: FAILED retrieved %s from remote storage into %s\n", pszRemoteFileName, pszLocalFileName );
					}
				}
			}
		}
	}

	return bSuccess;
}

bool WriteFileToRemoteStorage( ISteamRemoteStorage *pRemoteStorage, const char *pszRemoteFileName, const char *pszLocalFileName )
{
	bool bSuccess = false;

	if ( g_pFullFileSystem->FileExists( pszLocalFileName, "MOD" ) )
	{
		FileHandle_t hFile = g_pFullFileSystem->Open( pszLocalFileName, "rb", "MOD" );
		if ( FILESYSTEM_INVALID_HANDLE != hFile )
		{
			unsigned int unSize = g_pFullFileSystem->Size( hFile );

			byte *pBuffer = (byte*) malloc( unSize );
			if ( g_pFullFileSystem->Read( pBuffer, unSize, hFile ) == (int) unSize )
			{
				bSuccess = pRemoteStorage->FileWrite( pszRemoteFileName, pBuffer, unSize );
			}
			free( pBuffer );
			g_pFullFileSystem->Close( hFile );
		}
	}

	if ( asw_steam_cloud_debug.GetBool() )
	{
		if ( bSuccess )
		{
			DevMsg( "[Cloud]: SUCCEESS wrote %s from local storage into remote file %s\n", pszLocalFileName, pszRemoteFileName );
		}
		else
		{
			DevMsg( "[Cloud]: FAILED writing %s from local storage into remote file %s\n", pszLocalFileName, pszRemoteFileName );
		}
	}

	return bSuccess;
}

void CASW_Persistent_Marines::LoadPersistentMarines()
{	
	// clear current profiles
	m_PersistentMarines.PurgeAndDeleteElements();

#if defined(NO_STEAM)
	AssertMsg( false, "SteamCloud not available." );
#else
	ISteamRemoteStorage *pRemoteStorage = SteamClient() ? ( ISteamRemoteStorage * )SteamClient()->GetISteamGenericInterface(
		SteamAPI_GetHSteamUser(), SteamAPI_GetHSteamPipe(), STEAMREMOTESTORAGE_INTERFACE_VERSION ) : NULL;

	if ( asw_steam_cloud.GetBool() && pRemoteStorage )
	{
		GetFileFromRemoteStorage( pRemoteStorage, "PersistentMarines.dat", "save/PersistentMarines.dat" );
	}
#endif

	KeyValues *kv = new KeyValues( "save/PersistentMarines.dat" );
	if ( kv->LoadFromFile( filesystem, "save/PersistentMarines.dat" ) )
	{
		// find each section and make a new marine profile, fill in data based on the keys in that section
		KeyValues *pKeys = kv->GetFirstSubKey();
		while ( pKeys )
		{
			if ( !Q_stricmp( pKeys->GetName(), "Marine" ) )
			{
				CASW_Marine_Profile* pProfile = new CASW_Marine_Profile();
				pProfile->m_iPersistentMarineVersion = 0;
				pProfile->ApplyKeyValues( pKeys );
				m_PersistentMarines.AddToTail( pProfile );

				if ( pProfile->GetPersistentMarineID() > m_iHighestPersistentID )
				{
					m_iHighestPersistentID = pProfile->GetPersistentMarineID();
				}
			}

			pKeys = pKeys->GetNextKey();
		}							
	}
	kv->deleteThis();

	m_bLoadedPersistentMarines = true;

	// check if we have any out of date marines
	int iNumMarines = GetNumPersistentMarines();
	bool bOldMarines = false;
	for ( int i = iNumMarines - 1; i >= 0; i-- )
	{
		CASW_Marine_Profile* pProfile = GetPersistentMarine( i );
		if ( pProfile && pProfile->m_iPersistentMarineVersion < m_iPersistentMarineVersion )
		{
			bOldMarines = true;
			break;
		}
	}

	if ( bOldMarines )
	{
		Msg( "Old version marines detected, clearing marines and Steam items\n" );
		for ( int i = iNumMarines - 1; i >= 0; i-- )
		{
			CASW_Marine_Profile* pProfile = GetPersistentMarine( i );
			if ( pProfile )
			{
				TerminateMarine( pProfile->GetPersistentMarineID() );
			}
		}
		engine->ClientCmd( "sv_cheats 1; wait; wait; wait; wait; wait; item_deleteall" );
	}
}

void CASW_Persistent_Marines::SavePersistentMarines()
{
	// save out persistent marine keyvalues
	KeyValues *kv = new KeyValues( "save/PersistentMarines.dat" );
	for ( int i=0;i<m_PersistentMarines.Count();i++ )
	{
		CASW_Marine_Profile* pProfile = m_PersistentMarines[i];
		if ( !pProfile )
			continue;

		KeyValues *pKeys = pProfile->GetKeyValuesCopy();

		kv->AddSubKey( pKeys );
	}

	filesystem->CreateDirHierarchy( "save", "GAME" );
	kv->SaveToFile( filesystem, "save/PersistentMarines.dat", "GAME" );

#if defined(NO_STEAM)
	AssertMsg( false, "SteamCloud not available." );
#else
	ISteamRemoteStorage *pRemoteStorage = SteamClient() ? ( ISteamRemoteStorage * )SteamClient()->GetISteamGenericInterface(
		SteamAPI_GetHSteamUser(), SteamAPI_GetHSteamPipe(), STEAMREMOTESTORAGE_INTERFACE_VERSION ) : NULL;

	if ( asw_steam_cloud.GetBool() && pRemoteStorage )
	{
		WriteFileToRemoteStorage( pRemoteStorage, "PersistentMarines.dat", "save/PersistentMarines.dat" );
	}
#endif
}

void CASW_Persistent_Marines::UploadAndSelectPersistentMarine( CASW_Marine_Profile *pProfile )
{
	Msg( "UploadAndSelectPersistentMarine\n" );
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	if ( !pProfile )
	{
		Warning( "  pProfile is NULL\n" );
		return;
	}

	if ( m_PersistentMarines.Find( pProfile ) == m_PersistentMarines.InvalidIndex() )
	{
		Warning( "  Couldn't find profile %s in persistent marines list!\n", pProfile->GetShortName() );
		return;
	}

	// upload our properties
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "PersistentID",	pProfile->GetPersistentMarineID() ) );

	//engine->ClientCmd( VarArgs( "cl_uploadmarine %s %s", "Rank",			pProfile->m_RankName ) );
	//engine->ClientCmd( VarArgs( "cl_uploadmarine %s %s", "FirstName",		pProfile->m_FirstName ) );
	//engine->ClientCmd( VarArgs( "cl_uploadmarine %s %s", "LastName",		pProfile->m_LastName ) );
	//engine->ClientCmd( VarArgs( "cl_uploadmarine %s %s", "NickName",		pProfile->m_NickName ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s \"%s\"", "ShortName",	pProfile->GetShortName() ) );
	//engine->ClientCmd( VarArgs( "cl_uploadmarine %s %s", "PrefixName",		pProfile->m_PrefixName ) );
	//engine->ClientCmd( VarArgs( "cl_uploadmarine %s %s", "SuffixName",		pProfile->m_SuffixName ) );
	//engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "HasNickname",		( pProfile->m_bNickname ? 1 : 0 ) );
	//engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "HasMiddleInitial",( pProfile->m_bMiddleInitial ? 1 : 0 ) );

	const char *cmd = VarArgs( "cl_uploadmarine %s %d", "Female",			pProfile->IsFemale() );
	engine->ClientCmd( cmd );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %s", "ModelName",		pProfile->GetModelName() ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "Skin",			pProfile->GetSkinNum() ) );

	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "MarineClass",		(int) pProfile->GetMarineClass() ) );

	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "VoiceType",		(int) pProfile->GetVoiceType() ) );

	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %.5f", "XP",			pProfile->GetXP() ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %.5f", "PrevXPLevel",	pProfile->GetPrevXPLevel() ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %.5f", "NextXPLevel",	pProfile->GetNextXPLevel() ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d",   "Money",			pProfile->GetMoney() ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d",   "Level",			pProfile->GetLevel() ) );

	// if we're selecting a fresh recruit, he's not fresh anymore, but tell the server so he can be given his initial weapons
	if ( pProfile->m_bFreshRecruit )
	{
		pProfile->m_bFreshRecruit = false;
		engine->ClientCmd( VarArgs( "cl_uploadmarine %s", "FreshRecruit 1" ) );
	}

	for ( int i = 0;i < ASW_MAX_MARINE_SKILLS; i++ )
	{
		engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d %d", "Skill",	i, pProfile->GetMarineSkill( i ) ) );
	}
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d",   "SpareSkillPoints",	pProfile->GetSpareSkillPoints() ) );
	for ( int i = 0;i < ASW_MAX_SELECTED_SKILLS; i++ )
	{
		engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d %d", "SelectedSkill",	i, pProfile->GetSelectedSkill( i ) ) );
	}
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d",   "SkillSlots",	pProfile->GetNumSkillSlots() ) );

	for ( int nEntry = 0; nEntry < pProfile->m_SwarmopediaEntries.Count(); ++nEntry )
	{
		swarmopedia_entry_t *pEntry = &(pProfile->m_SwarmopediaEntries[ nEntry ]);
		engine->ClientCmd( VarArgs( "cl_uploadmarine %s \"%i %i %i %i\"", "SwarmopediaEntry", pEntry->nType, pEntry->nClass, pEntry->nLevel, pEntry->nCount ) );
	}

	engine->ClientCmd( "cl_finished_upload" );

	SetCurrentPersistentMarine( pProfile->GetPersistentMarineID() );
}

void CASW_Persistent_Marines::AwardMoney( int iNumMoney )
{
	CASW_Marine_Profile *pProfile = GetCurrentPersistentMarine();
	if ( !pProfile )
		return;
	pProfile->SetMoney( pProfile->GetMoney() + iNumMoney );
	SavePersistentMarines();

	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "Money", pProfile->GetMoney() ) );
}

// reduces amount of money in this marine's profile and notifies the server of the new amount
void CASW_Persistent_Marines::SpendMoney( int iNumMoney )
{
	CASW_Marine_Profile *pProfile = GetCurrentPersistentMarine();
	if ( !pProfile )
		return;

	if ( asw_money_gamble_free.GetBool() )
	{
		// Cheating to not lose money
		return;
	}

	pProfile->SetMoney( pProfile->GetMoney() - iNumMoney );
	SavePersistentMarines();

	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d", "Money", pProfile->GetMoney() ) );
}

int CASW_Persistent_Marines::GetMoney( void )
{
	CASW_Marine_Profile *pProfile = GetCurrentPersistentMarine();
	if ( !pProfile )
		return 0;
	return pProfile->GetMoney();
}

int CASW_Persistent_Marines::GetXP( void )
{
	CASW_Marine_Profile *pProfile = GetCurrentPersistentMarine();

	if ( !pProfile )
		return 0;

	return GetXP( pProfile->GetPersistentMarineID() );
}

int CASW_Persistent_Marines::GetXP( int iPersistentMarineID )
{
	CASW_Marine_Profile *pProfile = GetPersistentMarineByID( iPersistentMarineID );

	if ( !pProfile )
		return 0;

	return pProfile->GetXP();
}

void CASW_Persistent_Marines::AwardXP( float flNumXP )
{
	CASW_Marine_Profile *pProfile = GetCurrentPersistentMarine();

	if ( !pProfile )
		return;

	AwardXP( pProfile->GetPersistentMarineID(), flNumXP );
}

void CASW_Persistent_Marines::AwardXP( int iPersistentMarineID, float flNumXP )
{
	CASW_Marine_Profile *pProfile = GetPersistentMarineByID( iPersistentMarineID );
	if ( !pProfile )
		return;

	if ( pProfile->GetPrevXPLevel() < 0 || pProfile->GetNextXPLevel() <= 0 )
	{
		DevMsg( "XP Next Level value is invalid! Delete your old recruits!\n" );
		return;
	}

	pProfile->SetXP( pProfile->GetXP() + flNumXP );

	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %f", "XP", pProfile->GetXP() ) );

	// Reached a new level
	while ( pProfile->GetXP() >= pProfile->GetNextXPLevel() )
	{
		AwardSkillPoints( iPersistentMarineID, 1 );
	}
}

int CASW_Persistent_Marines::GetNextXPLevel( void )
{
	CASW_Marine_Profile *pProfile = GetCurrentPersistentMarine();

	if ( !pProfile )
		return 0;

	return GetNextXPLevel( pProfile->GetPersistentMarineID() );
}

int CASW_Persistent_Marines::GetNextXPLevel( int iPersistentMarineID )
{
	CASW_Marine_Profile *pProfile = GetPersistentMarineByID( iPersistentMarineID );

	if ( !pProfile )
		return 0;

	return pProfile->GetNextXPLevel();
}

void CASW_Persistent_Marines::AwardSkillPoints( int iPersistentMarineID, int iNumSkillPoints )
{
	if ( iNumSkillPoints == 0 )
	{
		// We don't want to do the effects if we're not awarding anything
		return;
	}

	CASW_Marine_Profile *pProfile = GetPersistentMarineByID( iPersistentMarineID );
	if ( !pProfile )
		return;

	pProfile->m_iSpareSkillPoints += iNumSkillPoints;
	// marine level should match total skill points
	pProfile->SetLevel( pProfile->GetTotalSkillPoints() - 1 ); // "- 1" to account for heal beacon, a free skill given to all level 1 players
	if ( pProfile->GetXP() < pProfile->GetPrevXPLevel() )		// stop negative XP
	{
		AwardXP( iPersistentMarineID, pProfile->GetPrevXPLevel() - pProfile->GetXP() );
	}

	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, "ASW_XP.LevelUp" );

	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d %d", "SpareSkillPointsUp",	pProfile->GetSpareSkillPoints() ) );
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d %d", "Level",	pProfile->GetLevel() ) );

	CUniformRandomStream randomStream;
	randomStream.SetSeed( (int)(gpGlobals->realtime * 100) );
	m_pRecruitNames->CreateRankFor( pProfile, pProfile->GetLevel(), &randomStream );

	SavePersistentMarines();
}

CASW_Marine_Profile* CASW_Persistent_Marines::GetPersistentMarineByID( int iPersistentMarineID )
{
	for ( int i=0;i<m_PersistentMarines.Count();i++ )
	{
		if ( m_PersistentMarines[i]->GetPersistentMarineID() == iPersistentMarineID )
		{
			return m_PersistentMarines[i];
		}
	}
	return NULL;
}

bool CASW_Persistent_Marines::TerminateMarine( int iPersistentMarineID )
{
	CASW_Marine_Profile *pProfile = GetPersistentMarineByID( iPersistentMarineID );
	if ( !pProfile )
		return false;
	
	if ( !ASWInventoryManager() )
	{
		Msg( "Can't terminate marine as couldn't find Steam inventory for this marine\n" );
		return false;
	}

	CASW_MarineInventory *pInventory = ASWInventoryManager()->GetMarineInventory( pProfile->GetPersistentMarineID() );
	if ( !pInventory )
	{
		Msg( "Can't terminate marine as couldn't find Steam inventory for this marine\n" );
		return false;
	}

	bool bActive = ( pProfile == GetCurrentPersistentMarine() );
	bool bDeleted = m_PersistentMarines.FindAndRemove( pProfile );
	if ( bActive )
	{
		if ( GetNumPersistentMarines() > 0 && GetPersistentMarine( 0 ) )
		{
			SetCurrentPersistentMarine( GetPersistentMarine( 0 )->GetPersistentMarineID() );			
		}
		else
		{
			SetCurrentPersistentMarine( -1 );
		}
	}
	
	if ( bDeleted )
	{
		pInventory->MoveItemsToBackpack( MTB_ALL );
		SavePersistentMarines();
	}

	return bDeleted;
}

bool CASW_Persistent_Marines::CanSpendPoint( CASW_Marine_Profile *pProfile, int iSkillIndex )
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return false;

	CASW_Marine_Profile *pPersistentProfile = GetPersistentMarineByID( pProfile->GetPersistentMarineID() );
	if ( !pPersistentProfile )
		return false;

	if ( !ASWGameResource() )
		return false;

	CASW_Skill_Details *pDetails = MarineSkills()->GetSkillDetails( pProfile->GetMarineClass(), iSkillIndex );
	if ( !pDetails )
		return false;

	int iCurrentSkillNum = pPersistentProfile->GetMarineSkill( iSkillIndex );
	// SKILL_TODO
	int iMaxSkillNum = pDetails->m_iMaxPoints;
	int iSparePoints = pPersistentProfile->GetSpareSkillPoints();

	// check for prereqs
	for ( int r = 0; r < pDetails->m_PreReqSkills.Count(); r++ )
	{
		if ( !pDetails->m_PreReqSkills[r].m_pSkill )
			continue;

		int iOtherSkillIndex = pDetails->m_PreReqSkills[r].m_pSkill->m_iSkillIndex;
		if ( pPersistentProfile->GetMarineSkill( iOtherSkillIndex ) < pDetails->m_PreReqSkills[r].m_iPointsNeeded )
			return false;
	}

	// check for enough points spent in this skill tree
	if ( pDetails->m_iPreReqOverallPoints > 0 )
	{
		int iTree = iSkillIndex / ASW_MAX_SKILLS_PER_TREE;
		if ( pDetails->m_iPreReqOverallPoints > pPersistentProfile->GetSkillPointsSpentInTree( iTree ) )
			return false;
	}

	return ((iCurrentSkillNum < iMaxSkillNum) && (iSparePoints > 0));
}

bool CASW_Persistent_Marines::SpendSkill( CASW_Marine_Profile *pProfile, int iSkillIndex )
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return false;

	CASW_Marine_Profile *pPersistentProfile = GetPersistentMarineByID( pProfile->GetPersistentMarineID() );
	if ( !pPersistentProfile )
		return false;

	if ( iSkillIndex < 0 || iSkillIndex >= ASW_MAX_MARINE_SKILLS )
		return false;

	if ( !ASWGameResource() )
		return false;

	int iCurrentSkillNum = pProfile->m_iSkills[iSkillIndex];
	// SKILL_TODO
	int iMaxSkillNum = 20;//ASWGameResource()->GetMaxSkillPoints(pPersistentProfile, iSkillIndex);
	int iSparePoints = pPersistentProfile->m_iSpareSkillPoints;

	// skill is maxed out
	if (iCurrentSkillNum >= iMaxSkillNum)
		return false;

	// check we have some spare points
	if (iSparePoints <= 0)
		return false;

	// spend the point
	pPersistentProfile->SetMarineSkill( iSkillIndex, pPersistentProfile->GetMarineSkill( iSkillIndex ) + 1 );
	pPersistentProfile->SetSpareSkillPoints( pPersistentProfile->GetSpareSkillPoints() - 1 );

	// are we currently selected?
	for ( int i=0;i<ASWGameResource()->GetMaxMarineResources();i++ )
	{
		C_ASW_Marine_Resource *pMR = ASWGameResource()->GetMarineResource(i);
		if ( !pMR )
			continue;

		if ( pMR->GetProfile() && pMR->GetProfile()->GetPersistentMarineID() != -1 && pMR->GetProfile()->GetPersistentMarineID() == pPersistentProfile->GetPersistentMarineID() )
		{
			// send the server our new skill point amounts
			engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d %d", "Skill",	iSkillIndex, pPersistentProfile->GetMarineSkill( iSkillIndex ) ) );
			engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d %d", "SpareSkillPoints",	pPersistentProfile->GetSpareSkillPoints() ) );

			// check for auto assigning this skill
			if ( pPersistentProfile->GetMarineSkill( iSkillIndex ) == 1 )
			{
				for ( int k = 0; k < pProfile->GetNumSkillSlots(); k++ )
				{
					if ( pProfile->GetSelectedSkill( k ) == INVALID_SKILL_INDEX )
					{
						SetSelectedSkill( pProfile->GetPersistentMarineID(), k, iSkillIndex );
						break;
					}
				}
			}
			break;
		}
	}
	
	// TODO: trigger an animation for the local player to see	

	SavePersistentMarines();

	return true;
}


CASW_Marine_Profile *CASW_Persistent_Marines::GetCurrentPersistentMarine()
{
	if ( !m_bLoadedPersistentMarines )
	{
		LoadPersistentMarines();
		if ( asw_current_persistent_marine.GetInt() != -1 )
		{
			ASWInventoryManager()->GetMarineInventory( asw_current_persistent_marine.GetInt() );		// download the inventory for this marine
		}
	}
	
	CASW_Marine_Profile *pProfile = GetPersistentMarineByID( asw_current_persistent_marine.GetInt() );
	if ( !pProfile && GetNumPersistentMarines() > 0 )		// autoselect your first persistent marine
	{
		pProfile = GetPersistentMarine( 0 );
		if ( pProfile )
		{
			SetCurrentPersistentMarine( pProfile->GetPersistentMarineID() );
			ASWInventoryManager()->GetMarineInventory( asw_current_persistent_marine.GetInt() );		// download the inventory for this marine
		}
	}
	return pProfile;
}

int CASW_Persistent_Marines::GetMarineVersion()
{
	if ( m_iPersistentMarineVersion == -1 )
	{
		// load version number
		KeyValues *pVersionKeys = new KeyValues( "Version" );
		if ( !pVersionKeys->LoadFromFile( filesystem, "resource/swarm/MarineVersion.txt" ) )
		{
			Warning( "Error loading resource/swarm/MarineVersion.txt\n" );
			return 0;
		}
		m_iPersistentMarineVersion = pVersionKeys->GetInt( "MarineVersion" );
	}
	return m_iPersistentMarineVersion;
}

void CASW_Persistent_Marines::SetLocationComplete( int mission_id )
{
	CASW_Marine_Profile *pProfile = GetCurrentPersistentMarine();
	if ( !pProfile )
	{
		Msg( "Couldn't SetLocationComplete as you don't have a persistent marine selected\n" );
		return;
	}
	// already complete?
	if ( pProfile->m_CompletedMissionIDs.Find( mission_id ) != pProfile->m_CompletedMissionIDs.InvalidIndex() )
		return;
	pProfile->m_CompletedMissionIDs.AddToTail( mission_id );
	SavePersistentMarines();
}

bool CASW_Persistent_Marines::IsLocationComplete( int mission_id )
{
	CASW_Marine_Profile *pProfile = GetCurrentPersistentMarine();
	if ( !pProfile )
		return false;

	if ( pProfile->m_CompletedMissionIDs.Find( mission_id ) != pProfile->m_CompletedMissionIDs.InvalidIndex() )
		return true;

	return false;
}

bool CASW_Persistent_Marines::IsLocationLocked( int mission_id )
{
	CASW_Marine_Profile *pProfile = GetCurrentPersistentMarine();
	if ( !pProfile || !missionchooser || !missionchooser->LocationGrid() )
		return false;

	IASW_Location* pLocation = missionchooser->LocationGrid()->GetLocationByID( mission_id );
	if ( !pLocation )
		return false;

	return pLocation->IsLocationLocked( pProfile->m_CompletedMissionIDs );
}

void CASW_Persistent_Marines::SetCurrentPersistentMarine( int iPersistentID )
{
	asw_current_persistent_marine.SetValue( iPersistentID );
	if ( iPersistentID != -1 )
	{
		ASWInventoryManager()->GetMarineInventory( iPersistentID );		// download the inventory for this marine
	}
}

void CASW_Persistent_Marines::SetSelectedSkill( int iPersistentMarineID, int iSkillSlot, int iSkillID )
{
	CASW_Marine_Profile *pProfile = GetPersistentMarineByID( iPersistentMarineID );
	if ( !pProfile )
		return;

	// Set selected skill for this slot, clear out dupes
	pProfile->SetSelectedSkill( iSkillSlot, iSkillID );
	// notify server of our new selection
	engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d %d", "SelectedSkill",	iSkillSlot, iSkillID ) );

	// check this skill isn't used elsewhere
	for ( int i = 0; i < pProfile->GetNumSkillSlots(); i++ )
	{
		if ( i == iSkillSlot )
			continue;

		if ( pProfile->GetSelectedSkill( i ) == iSkillID )
		{
			pProfile->SetSelectedSkill( i, INVALID_SKILL_INDEX );
			engine->ClientCmd( VarArgs( "cl_uploadmarine %s %d %d", "SelectedSkill",	i, pProfile->GetSelectedSkill( i ) ) );
		}
	}
	SavePersistentMarines();
}

void item_populate_store_f( const CCommand &args )
{
	CBagInventory *pInventory = ASWInventoryManager()->GetLocalStore();
	if ( !pInventory )
		return;

	int iCount = pInventory->GetItemCount();
	for ( int i = 0; i < iCount; i++ )
	{
		CScriptCreatedItem *pItem = pInventory->GetItem(i);
		if ( pItem )
		{
			SteamUserItems()->DeleteItem( pItem->GetGlobalIndex() );
		}
	}

	ASWInventoryManager()->UpdateLocalInventory();

	engine->ClientCmd( VarArgs( "cl_populatestore" ) );
}
ConCommand item_populate_store( "item_populate_store", item_populate_store_f, "Populates the store with items.", FCVAR_CHEAT );