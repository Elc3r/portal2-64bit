#include "cbase.h"
#include "c_asw_objective_kill_aliens.h"
#include <vgui/ILocalize.h>
#include <vgui_controls/Panel.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Objective_Kill_Aliens, DT_ASW_Objective_Kill_Aliens, CASW_Objective_Kill_Aliens)
	RecvPropInt		(RECVINFO(m_AlienClassNum)),
	RecvPropInt		(RECVINFO(m_iTargetKills)),
	RecvPropInt		(RECVINFO(m_iCurrentKills)),
END_RECV_TABLE()

C_ASW_Objective_Kill_Aliens::C_ASW_Objective_Kill_Aliens()
{
	m_pKillText = NULL;
	m_pAlienPluralText = NULL;
	m_pAlienSingularText = NULL;
	m_bFoundText = false;
	m_dest_buffer[0] = '\0';
	m_iPrevKills = -1;
}

void C_ASW_Objective_Kill_Aliens::OnDataChanged(DataUpdateType_t updateType)
{
	if ( updateType == DATA_UPDATE_CREATED )
	{
		FindText();
	}
	BaseClass::OnDataChanged(updateType);
}

bool C_ASW_Objective_Kill_Aliens::NeedsTitleUpdate()
{
	return ( m_iPrevKills != m_iCurrentKills );
}

const wchar_t* C_ASW_Objective_Kill_Aliens::GetObjectiveTitle()
{
	if (!m_bFoundText || !m_pKillText || !m_pAlienPluralText || !m_pAlienSingularText)
	{
		return L"";
	}

	if ( m_iPrevKills != m_iCurrentKills )	// update the string
	{		
		m_iPrevKills = m_iCurrentKills;
		char number_buffer[12];
		Q_snprintf( number_buffer, sizeof(number_buffer), "%d", m_iCurrentKills );
		wchar_t wnumber_buffer[24];
		g_pVGuiLocalize->ConvertANSIToUnicode( number_buffer, wnumber_buffer, sizeof( wnumber_buffer ) );

		Q_snprintf( number_buffer, sizeof(number_buffer), "%d", m_iTargetKills );
		wchar_t wnumber_buffer2[24];
		g_pVGuiLocalize->ConvertANSIToUnicode( number_buffer, wnumber_buffer2, sizeof( wnumber_buffer2 ) );
		
		g_pVGuiLocalize->ConstructString( m_dest_buffer, sizeof(m_dest_buffer),
			g_pVGuiLocalize->Find("#asw_kill_objective_format"), 4,
			m_pKillText, m_iTargetKills > 1 ? m_pAlienPluralText : m_pAlienSingularText, wnumber_buffer, wnumber_buffer2 );
	}
	return m_dest_buffer;
}

void C_ASW_Objective_Kill_Aliens::FindText()
{
	m_pKillText = g_pVGuiLocalize->Find("#asw_kill");
	m_pAlienPluralText = GetPluralText();
	m_pAlienSingularText = GetSingularText();
	m_bFoundText = true;
}

wchar_t *C_ASW_Objective_Kill_Aliens::GetPluralText()
{
	switch (m_AlienClassNum)
	{
		case 14: return g_pVGuiLocalize->Find("#asw_swarmopedia_meatbug_large_name");
		case 13: return g_pVGuiLocalize->Find("#asw_swarmopedia_boomer_mini_name");
		case 12: return g_pVGuiLocalize->Find("#asw_swarmopedia_boomer_name");
		case 11: return g_pVGuiLocalize->Find("#asw_swarmopedia_meatbug_fast_name");
		case 10: return g_pVGuiLocalize->Find("#asw_swarmopedia_meatbug_name");
		case 9:	// any alien
			return g_pVGuiLocalize->Find("#asw_aliens");

		case 8:	// any drone
		case 0:
		case 7:
			return g_pVGuiLocalize->Find("#asw_drones");
	
		case 6: return g_pVGuiLocalize->Find("#asw_harvesters");
		case 5: return g_pVGuiLocalize->Find("#asw_drone_jumpers");
		case 4: return g_pVGuiLocalize->Find("#asw_grubs");
		case 3: return g_pVGuiLocalize->Find("#asw_shieldbugs");
		case 2: return g_pVGuiLocalize->Find("#asw_parasites");
		case 1: return g_pVGuiLocalize->Find("#UNKNOWN");
		default: return NULL;
	}
	return NULL;
}

wchar_t *C_ASW_Objective_Kill_Aliens::GetSingularText()
{
	switch (m_AlienClassNum)
	{
		case 9:	// any alien
		case 8:	// any drone
		case 0:
		case 1:
		case 7:
		{
			return g_pVGuiLocalize->Find("#asw_drone");
		}
		break;		
		case 6: return g_pVGuiLocalize->Find("#asw_harvester"); break;
		case 5: return g_pVGuiLocalize->Find("#asw_drone_jumper"); break;
		case 4: return g_pVGuiLocalize->Find("#asw_grub"); break;
		case 3: return g_pVGuiLocalize->Find("#asw_shieldbug"); break;
		case 2: return g_pVGuiLocalize->Find("#asw_parasite"); break;
		default: return NULL;
	}
	return NULL;
}