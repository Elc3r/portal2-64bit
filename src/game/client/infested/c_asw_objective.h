#ifndef CASW_OBJECTIVEINFO_H
#define CASW_OBJECTIVEINFO_H
#pragma once

#include "c_baseentity.h"	

class CASW_Marine_Profile;

// This class holds information about a particular objective

class C_ASW_Objective : public C_BaseEntity
{
public:
	DECLARE_CLASS( C_ASW_Objective, C_BaseEntity );
	DECLARE_CLIENTCLASS();

					C_ASW_Objective();
	virtual			~C_ASW_Objective();

	virtual bool KeyValue( const char *szKeyName, const char *szValue );

	virtual const wchar_t* GetObjectiveTitle();
	const char* GetObjectiveImage() { return m_ObjectiveImage; }
	const char* GetDescription(int i);
	const char* GetMapMarkings() { return m_MapMarkings; }
	const char* GetInfoIcon(int i);
	const char* GetObjectiveIconName();
	virtual float	GetXPRewardForObjective( void );

	// allows this objective to paint its status on the HUD
	virtual void PaintObjective(float &current_y);

	virtual bool IsObjectiveComplete() { return m_bComplete; }
	virtual bool IsObjectiveFailed() { return m_bFailed; }
	virtual bool IsObjectiveOptional() { return m_bOptional; }
	virtual bool IsObjectiveDummy() { return m_bDummy; }
	virtual bool IsObjectiveHidden() { return !m_bVisible; }
	virtual bool NeedsTitleUpdate() { return false; }	// most objectives don't have constantly changing titles, they can just be set once

	char		m_ObjectiveTitle[255];
	char		m_ObjectiveDescription1[255];
	char		m_ObjectiveDescription2[255];
	char		m_ObjectiveDescription3[255];
	char		m_ObjectiveDescription4[255];
	char		m_ObjectiveImage[255];
	char		m_ObjectiveMarkerName[255];
	char		m_ObjectiveInfoIcon1[255];
	char		m_ObjectiveInfoIcon2[255];
	char		m_ObjectiveInfoIcon3[255];
	char		m_ObjectiveInfoIcon4[255];
	char		m_ObjectiveInfoIcon5[255];
	char		m_ObjectiveIcon[255];
	char		m_MapMarkings[255];	
	int			m_Priority;
	int			m_nXPReward;
	uint16		m_nObjectiveTextIdx;
	bool		m_bComplete, m_bFailed, m_bOptional, m_bDummy, m_bVisible;
	float		m_flVisibleStartTime;
	float		m_flRadius;

	EHANDLE		m_hCompletor;

	int m_ObjectiveIconTextureID;
	int GetObjectiveIconTextureID();

protected:

	/// return a pointer to m_ObjectiveTitle or a database string as appropriate
	const char *GetObjectiveTitleSource() ;

private:
	bool m_bWarnedAboutMissingText : 1;

	C_ASW_Objective( const C_ASW_Objective & ); // not defined, not accessible, not possible, not permissible
};

#endif /* CASW_OBJECTIVEINFO_H */
