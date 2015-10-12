#include "cbase.h"
#include "c_asw_objective.h"
#include "hud_element_helper.h"
#include <vgui/ISurface.h>
#include <vgui_controls/Panel.h>
#include "asw_hud_objective.h"
#include "asw_hud_objective_update.h"
#include <vgui/ILocalize.h>
#include "missionchooser/iasw_mission_chooser.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Objective, DT_ASW_Objective, CASW_Objective)
	RecvPropString( RECVINFO( m_ObjectiveTitle ) ),
	RecvPropString( RECVINFO( m_ObjectiveDescription1 ) ),
	RecvPropString( RECVINFO( m_ObjectiveDescription2 ) ),
	RecvPropString( RECVINFO( m_ObjectiveDescription3 ) ),
	RecvPropString( RECVINFO( m_ObjectiveDescription4 ) ),
	RecvPropString( RECVINFO( m_ObjectiveImage ) ),
	RecvPropString( RECVINFO( m_ObjectiveMarkerName ) ),	
	RecvPropString( RECVINFO( m_ObjectiveInfoIcon1 ) ),
	RecvPropString( RECVINFO( m_ObjectiveInfoIcon2 ) ),
	RecvPropString( RECVINFO( m_ObjectiveInfoIcon3 ) ),
	RecvPropString( RECVINFO( m_ObjectiveInfoIcon4 ) ),
	RecvPropString( RECVINFO( m_ObjectiveInfoIcon5 ) ),
	RecvPropString( RECVINFO( m_ObjectiveIcon ) ),
	RecvPropString( RECVINFO( m_MapMarkings ) ),	
	RecvPropBool( RECVINFO( m_bComplete ) ),	
	RecvPropBool( RECVINFO( m_bFailed ) ),
	RecvPropBool( RECVINFO( m_bOptional ) ),
	RecvPropBool( RECVINFO( m_bDummy ) ),
	RecvPropBool( RECVINFO( m_bVisible ) ),
	RecvPropInt( RECVINFO( m_Priority ) ),
	RecvPropInt( RECVINFO( m_nXPReward ) ),
	RecvPropFloat( RECVINFO( m_flVisibleStartTime ) ),
	RecvPropFloat( RECVINFO( m_flRadius ) ),
	RecvPropEHandle( RECVINFO( m_hCompletor ) ),
	RecvPropInt( RECVINFO( m_nObjectiveTextIdx ) ),
END_RECV_TABLE()

C_ASW_Objective::C_ASW_Objective()
{
	m_ObjectiveTitle[0] = NULL;
	m_ObjectiveDescription1[0] = NULL;
	m_ObjectiveDescription2[0] = NULL;
	m_ObjectiveDescription3[0] = NULL;
	m_ObjectiveDescription4[0] = NULL;
	m_nObjectiveTextIdx = IASW_Mission_Text_Database::INVALID_INDEX;
	m_ObjectiveIcon[0] = '\0';
	m_ObjectiveImage[0] = NULL;
	m_ObjectiveMarkerName[0] = NULL;
	m_bComplete = false;
	m_bVisible = false;
	m_bDummy = false;
	m_ObjectiveIconTextureID = -1;
}

C_ASW_Objective::~C_ASW_Objective()
{
}

const wchar_t* C_ASW_Objective::GetObjectiveTitle()
{
	const char *pszObjectiveTitle = GetObjectiveTitleSource();

	static wchar_t wbuffer[255];
	if ( pszObjectiveTitle[0] == '#' )
	{
		wchar_t* pTitle = g_pVGuiLocalize->Find(pszObjectiveTitle);
		if (pTitle)
			return pTitle;
	}

	g_pVGuiLocalize->ConvertANSIToUnicode( pszObjectiveTitle, wbuffer, sizeof(wbuffer) );
	return wbuffer;
}

const char* C_ASW_Objective::GetDescription(int i)
{
	// try the text database from our ID first, if we have one.
	if ( IASW_Mission_Text_Database::IsIDValid( m_nObjectiveTextIdx ) )
	{
		const char *pLongDesc = missionchooser->MissionTextDatabase()->GetLongDescriptionByID( m_nObjectiveTextIdx );
		if ( pLongDesc ) 
			return pLongDesc;
	}
	// else fall back to the old mechanism

	switch (i)
	{
	case 0:
		return m_ObjectiveDescription1;
	case 1:
		return m_ObjectiveDescription2;
	case 2:
		return m_ObjectiveDescription3;
	case 3:
		return m_ObjectiveDescription4;
	}
	return NULL;
}

bool C_ASW_Objective::KeyValue( const char *szKeyName, const char *szValue )
{	
	if ( FStrEq( szKeyName, "objectivetitle" ) )
	{
		Q_strncpy( m_ObjectiveTitle, szValue, 255 );
		return true;
	}
	if ( FStrEq( szKeyName, "objectivedescription1" ) )
	{
		Q_strncpy( m_ObjectiveDescription1, szValue, 255 );
		return true;
	}
	if ( FStrEq( szKeyName, "objectivedescription2" ) )
	{
		Q_strncpy( m_ObjectiveDescription2, szValue, 255 );
		return true;
	}
	if ( FStrEq( szKeyName, "objectivedescription3" ) )
	{
		Q_strncpy( m_ObjectiveDescription3, szValue, 255 );
		return true;
	}
	if ( FStrEq( szKeyName, "objectivedescription4" ) )
	{
		Q_strncpy( m_ObjectiveDescription4, szValue, 255 );
		return true;
	}
	if ( FStrEq( szKeyName, "objectiveimage" ) )
	{
		Q_strncpy( m_ObjectiveImage, szValue, 255 );
		return true;
	}
	if ( FStrEq( szKeyName, "objectivemarkername" ) )
	{
		Q_strncpy( m_ObjectiveMarkerName, szValue, 255 );
		return true;
	}
	if ( FStrEq( szKeyName, "objectiveinfoicon1" ) )
	{
		Q_strncpy( m_ObjectiveInfoIcon1, szValue, 255 );
		return true;
	}
	if ( FStrEq( szKeyName, "objectiveinfoicon2" ) )
	{
		Q_strncpy( m_ObjectiveInfoIcon2, szValue, 255 );
		return true;
	}
	if ( FStrEq( szKeyName, "objectiveinfoicon3" ) )
	{
		Q_strncpy( m_ObjectiveInfoIcon3, szValue, 255 );
		return true;
	}
	if ( FStrEq( szKeyName, "objectiveinfoicon4" ) )
	{
		Q_strncpy( m_ObjectiveInfoIcon4, szValue, 255 );
		return true;
	}
	if ( FStrEq( szKeyName, "objectiveinfoicon5" ) )
	{
		Q_strncpy( m_ObjectiveInfoIcon5, szValue, 255 );
		return true;
	}
	if ( FStrEq( szKeyName, "objectiveicon" ) )
	{
		Q_strncpy( m_ObjectiveIcon, szValue, 255 );
		return true;
	}
	
	return BaseClass::KeyValue( szKeyName, szValue );
}

float C_ASW_Objective::GetXPRewardForObjective( void )
{
	return m_nXPReward;
}

const char* C_ASW_Objective::GetObjectiveIconName()
{
	return m_ObjectiveIcon;
}

int C_ASW_Objective::GetObjectiveIconTextureID()
{
	if (m_ObjectiveIconTextureID == -1)
	{
		if (m_ObjectiveIcon[0] != '\0')
		{
			m_ObjectiveIconTextureID = vgui::surface()->CreateNewTextureID();		
			vgui::surface()->DrawSetTextureFile( m_ObjectiveIconTextureID, m_ObjectiveIcon, true, false);
		}
		else
		{
			return -1;
		}
	}
	return m_ObjectiveIconTextureID;
}

const char* C_ASW_Objective::GetInfoIcon(int i)
{
	switch (i)
	{
	case 0:
		return m_ObjectiveInfoIcon1;
	case 1:
		return m_ObjectiveInfoIcon2;
	case 2:
		return m_ObjectiveInfoIcon3;
	case 3:
		return m_ObjectiveInfoIcon4;
	case 4:
		return m_ObjectiveInfoIcon5;
	}
	return NULL;
}

// allows this objective to paint its status on the HUD
void C_ASW_Objective::PaintObjective(float &current_y)
{

}
