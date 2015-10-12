#ifndef _INCLUDED_ASW_RECRUIT_NAMES_H
#define _INCLUDED_ASW_RECRUIT_NAMES_H

#include "asw_marine_profile.h"

// this class generates recruit names for new marines

enum ASW_Gender_t
{
	ASW_GENDER_ANY,
	ASW_GENDER_MALE,
	ASW_GENDER_FEMALE
};

enum ASW_NameType
{
	ASW_NT_FIRSTNAME,
	ASW_NT_SURNAME,
	ASW_NT_NICKNAME,
	ASW_NT_PREFIX,
	ASW_NT_SUFFIX,
	ASW_NT_RANK,

	ASW_NT_TOTAL_NAME_TYPES
};

class CASW_Name
{
public:
	CASW_Name( const char *pszName, ASW_Gender_t gender, ASW_Marine_Class marineClass, ASW_NameType nametype, int iValue = 0 );
	~CASW_Name();

	const char			*m_pszName;
	ASW_Gender_t		m_Gender;
	ASW_Marine_Class	m_MarineClass;
	ASW_NameType		m_NameType;
	int					m_iValue;
};

class CASW_BioChunk
{
public:
	CASW_BioChunk( const char *pszText, ASW_Gender_t gender, ASW_Marine_Class marineClass );
	~CASW_BioChunk();

	const char			*m_pszText;
	ASW_Gender_t		m_Gender;
	ASW_Marine_Class	m_MarineClass;

	bool				m_bUsed;
};

class CASW_BioChunkType
{
public:
	CASW_BioChunkType( const char *pszTextType );
	~CASW_BioChunkType();

	const char					*m_pszTextType;
	CUtlVector<CASW_BioChunk*>	m_BioChunks;
};

class CASW_Recruit_Names
{
public:
	CASW_Recruit_Names();
	virtual ~CASW_Recruit_Names();

	// sets the names for a particular marine profile, based on his gender and class
	bool CreateNameFor( CASW_Marine_Profile* pProfile, int iRank, CUniformRandomStream *pRandomStream );
	bool CreateRankFor( CASW_Marine_Profile* pProfile, int iRank, CUniformRandomStream *pRandomStream );

	bool CreateBioFor( CASW_Marine_Profile* pProfile, CUniformRandomStream *pRandomStream );

private:
	void LoadNames();
	void LoadNamesForClass( KeyValues *pKeys, ASW_Marine_Class marineClass );

	void LoadBios();
	bool LoadBiosBlock( KeyValues *pKeys,CUtlVector<CASW_BioChunkType*> &bioChunks );

	void ClearChunkUsedFlags( void );
	void InsertBioChunk( const char *pchToken, char **ppchResult, int &iCharCount, bool &bForceCapital, CUniformRandomStream *pRandomStream );

	CUtlVector<CASW_Name*> m_Names;
	CUtlVector<CUtlVector<CASW_BioChunkType*>> m_Bios;
	bool m_bLoadedNames;
	bool m_bLoadedBios;

	// Static data for recursive functions
	static ASW_Gender_t m_DesiredGender;
	static ASW_Marine_Class m_DesiredClass;
	static int m_iMaxBioSize;
	static const CUtlVector<CASW_BioChunkType*> *m_pBioBlock;
	static const char *m_pchProfileShortName;
	static const char *m_pchProfileRankName;
};

#endif // _INCLUDED_ASW_RECRUIT_NAMES_H