#ifndef _INCLUDED_ASW_PERSISTENT_MARINES_H
#define _INCLUDED_ASW_PERSISTENT_MARINES_H


#include "asw_shareddefs.h"

class CASW_Marine_Profile;
class CASW_Recruit_Names;

class CASW_Persistent_Marines
{
public:
	CASW_Persistent_Marines();
	virtual ~CASW_Persistent_Marines();

	// recruiting
	void GenerateRecruits();
	int GetNumRecruits();
	CASW_Marine_Profile* GetRecruit( int iRecruitNum );
	bool HireRecruit( int iRecruitNum );
	bool HireRecruit( CASW_Marine_Profile* pProfile );

	// player's stored marines
	int GetNumPersistentMarines();
	int GetMaxPersistentMarines();
	CASW_Marine_Profile* GetPersistentMarine( int iMarineNum );
	CASW_Marine_Profile* GetPersistentMarineByID( int iPersistentMarineID );
	bool TerminateMarine( int iPersistentMarineID );
	
	void UpdatePersistentMarine( int iPersistentMarineID, CASW_Marine_Profile *pNewProfile );

	// skill points
	void AwardMoney( int iNumMoney );
	void SpendMoney( int iNumMoney );
	int GetMoney( void );
	int GetXP( void );
	int GetXP( int iPersistentMarineID );
	void AwardXP( float flNumXP );
	void AwardXP( int iPersistentMarineID, float flNumXP );
	int GetNextXPLevel( void );
	int GetNextXPLevel( int iPersistentMarineID );
	void AwardSkillPoints( int iPersistentMarineID, int iNumSkillPoints );
	bool SpendSkill( CASW_Marine_Profile *pProfile, int iSkillIndex );
	bool CanSpendPoint( CASW_Marine_Profile *pProfile, int iSkillIndex );

	// selecting skills
	void SetSelectedSkill( int iPersistentMarineID, int iSkillSlot, int iSkillID );

	// this returns the persistent marine we selected at the main menu
	CASW_Marine_Profile *GetCurrentPersistentMarine();
	void SetCurrentPersistentMarine( int iPersistentID );

	// temp:  Eventually, the server would get the persistent marine from Steam instead of relying on the insecure client
	void UploadAndSelectPersistentMarine( CASW_Marine_Profile *pProfile );
	int GetMarineVersion();

	// sets the current location complete for the currently selected persistent marine
	void SetLocationComplete( int mission_id );
	bool IsLocationComplete( int mission_id );
	bool IsLocationLocked( int mission_id );

private:
	void SavePersistentMarines();
	void LoadPersistentMarines();	

	CUtlVector<CASW_Marine_Profile*> m_Recruits;
	CUtlVector<CASW_Marine_Profile*> m_PersistentMarines;

	CASW_Recruit_Names *m_pRecruitNames;

	bool m_bLoadedPersistentMarines;

	int m_iHighestPersistentID;
	int m_iPersistentMarineVersion;		// Increasing this version number will result in all client deleting their marines and Steam inventory on startup
};

CASW_Persistent_Marines* ASWPersistentMarines();

extern ConVar asw_persistent_marines;

#endif // _INCLUDED_ASW_PERSISTENT_MARINES_H
