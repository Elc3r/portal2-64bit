#include "cbase.h"
#include "asw_recruit_names.h"
#include "asw_marine_profile.h"
#include "filesystem.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


#define GET_CHOSEN_NAME( _nameType ) ( iChosenName[_nameType] == -1 ? "<noname>" : m_Names[ iChosenName[_nameType] ]->m_pszName )
#define MAX_BIO_CHUNK_TOKEN_SIZE 64


ASW_Gender_t CASW_Recruit_Names::m_DesiredGender = ASW_GENDER_ANY;
ASW_Marine_Class CASW_Recruit_Names::m_DesiredClass = MARINE_CLASS_UNDEFINED;
int CASW_Recruit_Names::m_iMaxBioSize = 0;
const CUtlVector<CASW_BioChunkType*> *CASW_Recruit_Names::m_pBioBlock = NULL;
const char *CASW_Recruit_Names::m_pchProfileShortName = NULL;
const char *CASW_Recruit_Names::m_pchProfileRankName = NULL;


CASW_Recruit_Names::CASW_Recruit_Names()
{
	m_bLoadedNames = false;
	m_bLoadedBios = false;
}

CASW_Recruit_Names::~CASW_Recruit_Names()
{

}

void CASW_Recruit_Names::LoadNames()
{
	KeyValues *pNameKeys = new KeyValues( "NameKeys" );
	if ( !pNameKeys->LoadFromFile( g_pFullFileSystem, "resource/swarm/recruit_names.txt", "GAME" ) )
	{
		Msg( "Failed to load names file (resource/swarm/recruit_names.txt)\n" );
		pNameKeys->deleteThis();
		return;
	}

	KeyValues *pKeyBlock = pNameKeys;
	while ( pKeyBlock )
	{
		if ( !Q_stricmp( pKeyBlock->GetName(), "ANY_CLASS" ) )
		{
			LoadNamesForClass( pKeyBlock, MARINE_CLASS_UNDEFINED );
		}
		else if ( !Q_stricmp( pKeyBlock->GetName(), "MARINE_CLASS_NCO" ) )
		{
			LoadNamesForClass( pKeyBlock, MARINE_CLASS_NCO );
		}
		else if ( !Q_stricmp( pKeyBlock->GetName(), "MARINE_CLASS_SPECIAL_WEAPONS" ) )
		{
			LoadNamesForClass( pKeyBlock, MARINE_CLASS_SPECIAL_WEAPONS );
		}
		else if ( !Q_stricmp( pKeyBlock->GetName(), "MARINE_CLASS_MEDIC" ) )
		{
			LoadNamesForClass( pKeyBlock, MARINE_CLASS_MEDIC );
		}
		else if ( !Q_stricmp( pKeyBlock->GetName(), "MARINE_CLASS_TECH" ) )
		{
			LoadNamesForClass( pKeyBlock, MARINE_CLASS_TECH );
		}

		pKeyBlock = pKeyBlock->GetNextKey();
	}

	pNameKeys->deleteThis();
	m_bLoadedNames = true;
}

void CASW_Recruit_Names::LoadNamesForClass( KeyValues *pKeys, ASW_Marine_Class marineClass )
{
	KeyValues *pNameKey = pKeys->GetFirstSubKey();
	while ( pNameKey )
	{
		const char *pchName = pNameKey->GetName();

		if ( !Q_stricmp( pchName, "FirstName" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_ANY, marineClass, ASW_NT_FIRSTNAME ) );
		}
		else if ( !Q_stricmp( pchName, "FemaleFirstName" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_FEMALE, marineClass, ASW_NT_FIRSTNAME ) );
		}
		else if ( !Q_stricmp( pchName, "MaleFirstName" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_MALE, marineClass, ASW_NT_FIRSTNAME ) );
		}
		else if ( !Q_stricmp( pchName, "Surname" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_ANY, marineClass, ASW_NT_SURNAME ) );
		}
		else if ( !Q_stricmp( pchName, "FemaleSurname" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_FEMALE, marineClass, ASW_NT_SURNAME ) );
		}
		else if ( !Q_stricmp( pchName, "MaleSurname" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_MALE, marineClass, ASW_NT_SURNAME ) );
		}
		else if ( !Q_stricmp( pchName, "Nickname" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_ANY, marineClass, ASW_NT_NICKNAME ) );
		}
		else if ( !Q_stricmp( pchName, "FemaleNickName" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_FEMALE, marineClass, ASW_NT_NICKNAME ) );
		}
		else if ( !Q_stricmp( pchName, "MaleNickName" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_MALE, marineClass, ASW_NT_NICKNAME ) );
		}
		else if ( !Q_stricmp( pchName, "Prefix" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_ANY, marineClass, ASW_NT_PREFIX ) );
		}
		else if ( !Q_stricmp( pchName, "MalePrefix" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_MALE, marineClass, ASW_NT_PREFIX ) );
		}
		else if ( !Q_stricmp( pchName, "FemalePrefix" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_FEMALE, marineClass, ASW_NT_PREFIX ) );
		}
		else if ( !Q_stricmp( pchName, "Suffix" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_ANY, marineClass, ASW_NT_SUFFIX ) );
		}
		else if ( !Q_stricmp( pchName, "MaleSuffix" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_MALE, marineClass, ASW_NT_SUFFIX) );
		}
		else if ( !Q_stricmp( pchName, "FemaleSuffix" ) )
		{
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_FEMALE, marineClass, ASW_NT_SUFFIX ) );
		}
		else if ( StringHasPrefix( pchName, "Rank_" ) )
		{
			const char *pchRankNumber = pchName + Q_strlen( "Rank_" );
			int iRankValue = atoi( pchRankNumber );
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_ANY, marineClass, ASW_NT_RANK, iRankValue ) );
		}
		else if ( StringHasPrefix( pchName, "MaleRank_" ) )
		{
			const char *pchRankNumber = pchName + Q_strlen( "MaleRank_" );
			int iRankValue = atoi( pchRankNumber );
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_MALE, marineClass, ASW_NT_RANK, iRankValue ) );
		}
		else if ( StringHasPrefix( pchName, "FemaleRank_" ) )
		{
			const char *pchRankNumber = pchName + Q_strlen( "FemaleRank_" );
			int iRankValue = atoi( pchRankNumber );
			m_Names.AddToTail( new CASW_Name( pNameKey->GetString(), ASW_GENDER_FEMALE, marineClass, ASW_NT_RANK, iRankValue ) );
		}

		pNameKey = pNameKey->GetNextKey();
	}
}

void CASW_Recruit_Names::LoadBios()
{
	KeyValues *pNameKeys = new KeyValues( "Bios" );
	if ( !pNameKeys->LoadFromFile( g_pFullFileSystem, "resource/swarm/recruit_bios.txt", "GAME" ) )
	{
		Msg( "Failed to load names file (resource/swarm/recruit_bios.txt)\n" );
		pNameKeys->deleteThis();
		return;
	}

	KeyValues *pKeyBlock = pNameKeys;
	while ( pKeyBlock )
	{
		int iBioBlock = m_Bios.AddToTail();
		if ( !LoadBiosBlock( pKeyBlock, m_Bios[iBioBlock] ) )
		{
			m_Bios.Remove( iBioBlock );
		}

		pKeyBlock = pKeyBlock->GetNextKey();
	}

	pNameKeys->deleteThis();
	m_bLoadedBios = true;
}

bool CASW_Recruit_Names::LoadBiosBlock( KeyValues *pKeys, CUtlVector<CASW_BioChunkType*> &bioBlock )
{
	if ( pKeys->GetInt( "disable", 0 ) == 1 || !pKeys->FindKey( "bio" ) )
	{
		return false;
	}

	KeyValues *pBioChunkKey = pKeys->GetFirstSubKey();
	while ( pBioChunkKey )
	{
		char szTextType[ 128 ];
		Q_strcpy( szTextType, pBioChunkKey->GetName() );

		ASW_Gender_t gender = ASW_GENDER_ANY;
		ASW_Marine_Class marineClass = MARINE_CLASS_UNDEFINED;

		char *pchTags = Q_strstr( szTextType, "^" );
		
		if ( pchTags )
		{
			// Figure out what tags we found
			if ( Q_stristr( pchTags, "^MALE" ) )
			{
				gender = ASW_GENDER_MALE;
			}
			
			if ( Q_stristr( pchTags, "^FEMALE" ) )
			{
				gender = ASW_GENDER_FEMALE;
			}

			if ( Q_stristr( pchTags, "^NCO" ) )
			{
				marineClass = MARINE_CLASS_NCO;
			}

			if ( Q_stristr( pchTags, "^SPECIALWEAPONS" ) )
			{
				marineClass = MARINE_CLASS_SPECIAL_WEAPONS;
			}

			if ( Q_stristr( pchTags, "^MEDIC" ) )
			{
				marineClass = MARINE_CLASS_MEDIC;
			}

			if ( Q_stristr( pchTags, "^TECH" ) )
			{
				marineClass = MARINE_CLASS_TECH;
			}

			pchTags[ 0 ] = '\0';	// Mark the end of the actual name
		}

		// See if there's already a matching type
		CASW_BioChunkType *pBioChunkType = NULL;

		for ( int i = 0; i < bioBlock.Count(); ++i )
		{
			CASW_BioChunkType *pTempBioChunkType = bioBlock[ i ];
			if ( Q_stricmp( pTempBioChunkType->m_pszTextType, szTextType ) == 0 )
			{
				pBioChunkType = pTempBioChunkType;
				break;
			}
		}

		if ( !pBioChunkType )
		{
			// Didn't find one, so add this type
			int iNewChunkType = bioBlock.AddToTail( new CASW_BioChunkType( szTextType ) );
			pBioChunkType = bioBlock[ iNewChunkType ];
		}

		pBioChunkType->m_BioChunks.AddToTail( new CASW_BioChunk( pBioChunkKey->GetString(), gender, marineClass ) );

		pBioChunkKey = pBioChunkKey->GetNextKey();
	}

	return true;
}

bool CASW_Recruit_Names::CreateNameFor( CASW_Marine_Profile* pProfile, int iRank, CUniformRandomStream *pRandomStream )
{
	if ( !m_bLoadedNames )
	{
		LoadNames();
	}
	if ( !pProfile || m_Names.Count() <= 0 )
		return false;

	ASW_Gender_t desiredGender = pProfile->IsFemale() ? ASW_GENDER_FEMALE : ASW_GENDER_MALE;
	ASW_Marine_Class desiredClass = pProfile->GetMarineClass();

	// Build a list of potential names
	CUtlVector<int> potentialNames[ ASW_NT_TOTAL_NAME_TYPES ];

	for ( int i = 0 ; i < m_Names.Count(); i++ )
	{
		CASW_Name *pName = m_Names[i];
		if ( ( pName->m_Gender != desiredGender && pName->m_Gender != ASW_GENDER_ANY )
		  || ( pName->m_MarineClass != desiredClass && pName->m_MarineClass != MARINE_CLASS_UNDEFINED ) )
			continue;

		potentialNames[ pName->m_NameType ].AddToTail( i );
	}

	int iChosenName[ ASW_NT_TOTAL_NAME_TYPES ];

	// pick names randomly
	for ( int i = 0; i < ASW_NT_TOTAL_NAME_TYPES; ++i )
	{
		int iNameCount = potentialNames[ i ].Count();

		if ( iNameCount - 1 < 0 )
		{
			// No names to choose from!
			iChosenName[ i ] = -1;
		}
		else
		{
			iChosenName[ i ] = potentialNames[ i ][ pRandomStream->RandomInt( 0, iNameCount - 1 ) ];
		}
	}

	// Get their best available rank name
	int iFoundRankValue = -1;
	int iBestRank = -1;

	for ( int i = 0; i < potentialNames[ ASW_NT_RANK ].Count(); ++i )
	{
		CASW_Name *pName = m_Names[ potentialNames[ ASW_NT_RANK ][ i ] ];

		if ( pName->m_iValue > iFoundRankValue && pName->m_iValue <= iRank )		
		{
			iFoundRankValue = pName->m_iValue;
			iBestRank = potentialNames[ ASW_NT_RANK ][ i ];
		}
	}

	iChosenName[ ASW_NT_RANK ] = iBestRank;

	// Fill out the name profile's name data
	bool bWantsPrefixOrSuffix = ( pRandomStream->RandomFloat() < 0.35f );
	pProfile->m_bNickname = ( pRandomStream->RandomFloat() < 0.3f );
	pProfile->m_bMiddleInitial = ( pRandomStream->RandomFloat() < 0.4f );

	Q_strncpy( pProfile->m_RankName, GET_CHOSEN_NAME( ASW_NT_RANK ), sizeof( pProfile->m_RankName ) );

	Q_strncpy( pProfile->m_FirstName, GET_CHOSEN_NAME( ASW_NT_FIRSTNAME ), sizeof( pProfile->m_FirstName ) );
	Q_strncpy( pProfile->m_LastName, GET_CHOSEN_NAME( ASW_NT_SURNAME ), sizeof( pProfile->m_LastName ) );
	Q_strncpy( pProfile->m_NickName, GET_CHOSEN_NAME( ASW_NT_NICKNAME ), sizeof( pProfile->m_NickName ) );

	if ( pProfile->m_bNickname )
	{
		pProfile->SetShortName( pProfile->m_NickName );
	}
	else
	{
		// last name is their shortname if we don't want a special one
		pProfile->SetShortName( pProfile->m_LastName );
	}

	if ( bWantsPrefixOrSuffix )
	{
		bool bWantsPrefix = true;
		bool bWantsSuffix = true;

		if ( iChosenName[ASW_NT_PREFIX] == -1 )
		{
			bWantsPrefix = false;
		}

		if ( iChosenName[ASW_NT_SUFFIX] == -1 )
		{
			bWantsSuffix = false;
		}

		if ( bWantsPrefix && bWantsSuffix )
		{
			// Randomly choose prefix (more common) or suffix
			bWantsPrefix = ( pRandomStream->RandomFloat() < 0.6f );
			bWantsSuffix = !bWantsPrefix;
		}

		if ( bWantsPrefix )
		{
			// Add the prefix!
			Q_strncpy( pProfile->m_PrefixName, GET_CHOSEN_NAME( ASW_NT_PREFIX ), sizeof( pProfile->m_PrefixName ) );

			// Add it to the front of the short name
			char szBuffer[ 256 ];
			Q_snprintf( szBuffer, sizeof( szBuffer ), "%s %s", pProfile->m_PrefixName, pProfile->GetShortName() );
			pProfile->SetShortName( szBuffer );
		}
		else if ( bWantsSuffix )
		{
			// Add the suffix!
			Q_strncpy( pProfile->m_SuffixName, GET_CHOSEN_NAME( ASW_NT_SUFFIX ), sizeof( pProfile->m_SuffixName ) );
		}
	}

	return true;
}

bool CASW_Recruit_Names::CreateRankFor( CASW_Marine_Profile* pProfile, int iRank, CUniformRandomStream *pRandomStream )
{
	if ( !m_bLoadedNames )
	{
		LoadNames();
	}
	if ( !pProfile || m_Names.Count() <= 0 )
		return false;

	ASW_Gender_t desiredGender = pProfile->IsFemale() ? ASW_GENDER_FEMALE : ASW_GENDER_MALE;
	ASW_Marine_Class desiredClass = pProfile->GetMarineClass();

	// Build a list of potential names
	CUtlVector<int> potentialRankNames;

	for ( int i = 0 ; i < m_Names.Count(); i++ )
	{
		CASW_Name *pName = m_Names[i];
		if ( pName->m_NameType != ASW_NT_RANK || 
			 ( pName->m_Gender != desiredGender && pName->m_Gender != ASW_GENDER_ANY ) || 
			 ( pName->m_MarineClass != desiredClass && pName->m_MarineClass != MARINE_CLASS_UNDEFINED ) )
			continue;

		potentialRankNames.AddToTail( i );
	}

	int iChosenRankName = -1;

	// Get their best available rank name
	int iFoundRankValue = -1;
	int iBestRank = -1;

	for ( int i = 0; i < potentialRankNames.Count(); ++i )
	{
		CASW_Name *pName = m_Names[ potentialRankNames[ i ] ];

		if ( pName->m_iValue > iFoundRankValue && pName->m_iValue <= iRank )		
		{
			iFoundRankValue = pName->m_iValue;
			iBestRank = potentialRankNames[ i ];
		}
	}

	iChosenRankName = iBestRank;

	// Fill out the name profile's name data
	Q_strncpy( pProfile->m_RankName, ( iChosenRankName == -1 ? "<noname>" : m_Names[ iChosenRankName ]->m_pszName ), sizeof( pProfile->m_RankName ) );

	return true;
}

bool CASW_Recruit_Names::CreateBioFor( CASW_Marine_Profile* pProfile, CUniformRandomStream *pRandomStream )
{
	if ( !m_bLoadedBios )
	{
		LoadBios();
	}
	if ( !pProfile || m_Bios.Count() <= 0 )
		return false;

	// Store static data for recursion
	m_DesiredGender = pProfile->IsFemale() ? ASW_GENDER_FEMALE : ASW_GENDER_MALE;
	m_DesiredClass = pProfile->GetMarineClass();
	m_iMaxBioSize = sizeof( pProfile->m_Bio );
	m_pBioBlock = &(m_Bios[ pRandomStream->RandomInt( 0, m_Bios.Count() - 1 ) ]);
	m_pchProfileShortName = pProfile->GetShortName();
	m_pchProfileRankName = pProfile->m_RankName;

	// Clear all the used flags
	ClearChunkUsedFlags();

	// Start with a random block at the "bio" tag
	char *ppchResult = pProfile->m_Bio;
	int iCharCount = 0;
	bool bForceCapital = false;
	InsertBioChunk( "bio", &ppchResult, iCharCount, bForceCapital, pRandomStream );

	return true;
}

void CASW_Recruit_Names::ClearChunkUsedFlags( void )
{
	// Clears out all the used flags in the current bio block
	for ( int i = 0; i < m_pBioBlock->Count(); ++i )
	{
		CASW_BioChunkType *pBioChunkType = (*m_pBioBlock)[ i ];

		for ( int j = 0; j < pBioChunkType->m_BioChunks.Count(); ++j )
		{
			CASW_BioChunk *pBioChunk = pBioChunkType->m_BioChunks[ j ];
			pBioChunk->m_bUsed = false;
		}
	}
}

void CASW_Recruit_Names::InsertBioChunk( const char *pchToken, char **ppchResult, int &iCharCount, bool &bForceCapital, CUniformRandomStream *pRandomStream )
{
	if ( !pchToken )
	{
		// No token!
		return;
	}

	// Find the list of chunks that match out token
	const CUtlVector<CASW_BioChunk*> *pBioChunks = NULL;

	for ( int i = 0; i < m_pBioBlock->Count(); ++i )
	{
		const CASW_BioChunkType *pBioChunkType = (*m_pBioBlock)[ i ];
		if ( Q_stricmp( pBioChunkType->m_pszTextType, pchToken ) == 0 )
		{
			pBioChunks = &(pBioChunkType->m_BioChunks);
			break;
		}
	}

	// Get the text we want to copy
	const char *pchCurrentChar = NULL;

	if ( pBioChunks && pBioChunks->Count() > 0 )
	{
		// Pick a random chunk
		CUtlVector<int> potentialChunks;

		for ( int i = 0; i < pBioChunks->Count(); ++i )
		{
			CASW_BioChunk *pBioChunk = (*pBioChunks)[ i ];

			if ( !pBioChunk->m_bUsed &&
				 ( pBioChunk->m_Gender == ASW_GENDER_ANY || pBioChunk->m_Gender == m_DesiredGender ) &&
				 ( pBioChunk->m_MarineClass == MARINE_CLASS_UNDEFINED || pBioChunk->m_MarineClass == m_DesiredClass ) )
			{
				potentialChunks.AddToTail( i );
			}
		}

		if ( potentialChunks.Count() > 0 )
		{
			CASW_BioChunk *pBioChunk = (*pBioChunks)[ potentialChunks[ pRandomStream->RandomInt( 0, potentialChunks.Count() - 1 ) ] ];
			pchCurrentChar = pBioChunk->m_pszText;
			pBioChunk->m_bUsed = true;

			if ( iCharCount > 1 )
			{
				// Fix up an "A" that should be an "AN"
				char chCurrentChar = pchCurrentChar[ 0 ];

				if ( ( chCurrentChar == 'a' || chCurrentChar == 'e' || chCurrentChar == 'i' || chCurrentChar == 'o' || chCurrentChar == 'u' || 
					   chCurrentChar == 'A' || chCurrentChar == 'E' || chCurrentChar == 'I' || chCurrentChar == 'O' || chCurrentChar == 'U' ) &&
				     ( (*ppchResult)[ -1 ] == ' ' && (*ppchResult)[ -2 ] == 'a' ) && 
					 iCharCount < m_iMaxBioSize - 1 )
				{
					(*ppchResult)[ -1 ] = 'n';
					(*ppchResult)[ 0 ] = ' ';
					(*ppchResult)++;
					iCharCount++;
				}

				// Fix first letter of sentence capitalization
				if ( (*ppchResult)[ -1 ] == ' ' && ( (*ppchResult)[ -2 ] == '.' || (*ppchResult)[ -2 ] == '!' || (*ppchResult)[ -2 ] == '?' ) )
				{
					bForceCapital = true;
				}
			}
			else if ( iCharCount == 0 )
			{
				// Fix first letter of bio capitalization
				bForceCapital = true;
			}
		}
	}

	if ( !pchCurrentChar )
	{
		// Use the token directly!
		pchCurrentChar = pchToken;
	}

	// Copy the text
	while ( *pchCurrentChar && iCharCount < m_iMaxBioSize - 1 )
	{
		if ( *pchCurrentChar == '<' )
		{
			// Chop off the < char
			pchCurrentChar++;

			// Copy the token
			int iTokenChars = 0;
			char szToken[ MAX_BIO_CHUNK_TOKEN_SIZE ];

			while ( *pchCurrentChar != '>' )
			{
				if ( iTokenChars < MAX_BIO_CHUNK_TOKEN_SIZE - 1 )
				{
					szToken[ iTokenChars ] = *pchCurrentChar;
					iTokenChars++;
				}

				pchCurrentChar++;
			}

			// Add the terminator
			szToken[ iTokenChars ] = '\0';

			// Chop off the > char
			pchCurrentChar++;

			if ( StringHasPrefix( szToken, "number^" ) )
			{
				// Insert a random number between the high and low
				char *pchLowToken = szToken + Q_strlen( "number^" );
				char *pchHighToken = Q_strstr( pchLowToken, "^" );

				if ( pchHighToken )
				{
					pchHighToken[ 0 ] = '\0';
					pchHighToken++;

					int iLow = atoi( pchLowToken );
					int iHigh = atoi( pchHighToken );

					int iValue = pRandomStream->RandomInt( iLow, iHigh );

					Q_snprintf( szToken, sizeof( szToken ), "%i", iValue );

					InsertBioChunk( szToken, ppchResult, iCharCount, bForceCapital, pRandomStream );
				}
			}
			else if ( StringHasPrefix( szToken, "gender^" ) )
			{
				// Insert a token based on gender
				char *pchMaleToken = szToken + Q_strlen( "gender^" );
				char *pchFemaleToken = Q_strstr( pchMaleToken, "^" );

				if ( pchFemaleToken )
				{
					pchFemaleToken[ 0 ] = '\0';
					pchFemaleToken++;
				}

				if ( pchFemaleToken && m_DesiredGender == ASW_GENDER_FEMALE )
				{
					InsertBioChunk( pchFemaleToken, ppchResult, iCharCount, bForceCapital, pRandomStream );
				}
				else if ( pchMaleToken )
				{
					InsertBioChunk( pchMaleToken, ppchResult, iCharCount, bForceCapital, pRandomStream );
				}
			}
			else if ( Q_stricmp( szToken, "break" ) == 0 )
			{
				// Insert a line break
				InsertBioChunk( "\n", ppchResult, iCharCount, bForceCapital, pRandomStream );
			}
			else if ( Q_stricmp( szToken, "capital" ) == 0 )
			{
				// Force the next character to capitalize
				bForceCapital = true;
			}
			else if ( Q_stricmp( szToken, "name" ) == 0 )
			{
				// Insert the short name
				InsertBioChunk( m_pchProfileShortName, ppchResult, iCharCount, bForceCapital, pRandomStream );
			}
			else if ( Q_stricmp( szToken, "rank" ) == 0 )
			{
				// Insert the short name
				InsertBioChunk( m_pchProfileRankName, ppchResult, iCharCount, bForceCapital, pRandomStream );
			}
			else
			{
				// Insert a random chunk by token
				InsertBioChunk( szToken, ppchResult, iCharCount, bForceCapital, pRandomStream );
			}
		}
		else if ( *pchCurrentChar == '^' )
		{
			if ( m_DesiredClass != ASW_GENDER_FEMALE )
			{
				pchCurrentChar++;
			}
			else
			{
				pchCurrentChar++;
			}
		}
		else
		{
			// Copy over the character and point to the next one
			(*ppchResult)[ 0 ] = *pchCurrentChar;

			if ( bForceCapital )
			{
				// Force a capital letter
				if ( (*ppchResult)[ 0 ] >= 'a' && (*ppchResult)[ 0 ] <= 'z' )
				{
					(*ppchResult)[ 0 ] += ( 'A' - 'a' );
				}
				bForceCapital = false;
			}

			(*ppchResult)++;
			pchCurrentChar++;
			iCharCount++;
		}
	}

	// Final terminator (may be overwritten by caller)
	(*ppchResult)[ 0 ] = '\0';
}

// ==============================================================================
CASW_Name::CASW_Name( const char *pszName, ASW_Gender_t gender, ASW_Marine_Class marineClass, ASW_NameType nametype, int iValue )
{
	int len = Q_strlen( pszName ) + 1;
	char *name = new char[ len ];
	Q_strncpy( name, pszName, len );
	m_pszName = name;
	m_Gender = gender;
	m_MarineClass = marineClass;
	m_NameType = nametype;
	m_iValue = iValue;
}

CASW_Name::~CASW_Name()
{
	delete m_pszName;
}

// ==============================================================================
CASW_BioChunk::CASW_BioChunk( const char *pszText, ASW_Gender_t gender, ASW_Marine_Class marineClass )
{
	int len = Q_strlen( pszText ) + 1;
	char *text = new char[ len ];
	Q_strncpy( text, pszText, len );
	m_pszText = text;

	m_Gender = gender;
	m_MarineClass = marineClass;

	m_bUsed = false;
}

CASW_BioChunk::~CASW_BioChunk()
{

}

// ==============================================================================
CASW_BioChunkType::CASW_BioChunkType( const char *pszTextType )
{
	int len = Q_strlen( pszTextType ) + 1;
	char *textType = new char[ len ];
	Q_strncpy( textType, pszTextType, len );
	m_pszTextType = textType;
}

CASW_BioChunkType::~CASW_BioChunkType()
{

}