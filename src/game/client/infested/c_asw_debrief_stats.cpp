#include "cbase.h"
#include "c_asw_debrief_stats.h"
#include "iclientmode.h"
#include "c_asw_player.h"
#include <vgui_controls/Frame.h>
#include "asw_medal_store.h"
#include "asw_gamerules.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "asw_persistent_marines.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_persistent_marines;

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Debrief_Stats, DT_ASW_Debrief_Stats, CASW_Debrief_Stats)
	RecvPropArray3		( RECVINFO_ARRAY(m_iKills), RecvPropInt( RECVINFO(m_iKills[0])) ),
	RecvPropArray3		( RECVINFO_ARRAY(m_fAccuracy), RecvPropFloat( RECVINFO(m_fAccuracy[0])) ),
	RecvPropArray3		( RECVINFO_ARRAY(m_iFF), RecvPropInt( RECVINFO(m_iFF[0])) ),
	RecvPropArray3		( RECVINFO_ARRAY(m_iDamage), RecvPropInt( RECVINFO(m_iDamage[0])) ),
	RecvPropArray3		( RECVINFO_ARRAY(m_iShotsFired), RecvPropInt( RECVINFO(m_iShotsFired[0])) ),
	RecvPropArray3		( RECVINFO_ARRAY(m_iWounded), RecvPropInt( RECVINFO(m_iWounded[0])) ),
	RecvPropArray3		( RECVINFO_ARRAY(m_iAliensBurned), RecvPropInt( RECVINFO(m_iAliensBurned[0])) ),
	RecvPropArray3		( RECVINFO_ARRAY(m_iHealthHealed), RecvPropInt( RECVINFO(m_iHealthHealed[0])) ),
	RecvPropArray3		( RECVINFO_ARRAY(m_iFastHacks), RecvPropInt( RECVINFO(m_iFastHacks[0])) ),
	RecvPropArray3		( RECVINFO_ARRAY(m_bSurvived), RecvPropBool( RECVINFO(m_bSurvived[0])) ),
	RecvPropArray3		( RECVINFO_ARRAY(m_iAwardedMoney), RecvPropInt( RECVINFO(m_iAwardedMoney[0])) ),
	RecvPropArray3		( RECVINFO_ARRAY(m_iMoneyRank), RecvPropInt( RECVINFO(m_iMoneyRank[0])) ),
	RecvPropArray3		( RECVINFO_ARRAY(m_iSkillPointsAwarded), RecvPropInt( RECVINFO(m_iSkillPointsAwarded[0])) ),

	RecvPropInt(RECVINFO(m_iNumSurvivors)),
	RecvPropFloat(RECVINFO(m_fTimeTaken)),
	RecvPropInt(RECVINFO(m_iTotalKills)),
	RecvPropInt(RECVINFO(m_iEggKills)),
	RecvPropInt(RECVINFO(m_iParasiteKills)),
	RecvPropInt(RECVINFO(m_iDroneKills)),
	RecvPropInt(RECVINFO(m_iShieldbugKills)),

	RecvPropString( RECVINFO( m_DebriefText1 ) ),
	RecvPropString( RECVINFO( m_DebriefText2 ) ),
	RecvPropString( RECVINFO( m_DebriefText3 ) ),

	RecvPropBool( RECVINFO( m_bJustUnlockedCarnage ) ),
	RecvPropBool( RECVINFO( m_bJustUnlockedUber ) ),
	RecvPropBool( RECVINFO( m_bJustUnlockedHardcore ) ),
	RecvPropBool( RECVINFO( m_bBeatSpeedrunTime ) ),

	RecvPropFloat(RECVINFO(m_fBestTimeTaken)),
	RecvPropInt(RECVINFO(m_iBestKills)),
	RecvPropInt(RECVINFO(m_iSpeedrunTime)),
END_RECV_TABLE()


C_ASW_Debrief_Stats::C_ASW_Debrief_Stats()
{
	m_bCreated = false;
}

C_ASW_Debrief_Stats::~C_ASW_Debrief_Stats()
{
}


void C_ASW_Debrief_Stats::OnDataChanged( DataUpdateType_t type )
{
	BaseClass::OnDataChanged( type );
	if ( type == DATA_UPDATE_CREATED )
	{
		m_bCreated = true;

		// notify the debrief stats page that all data is here and it should start counting numbers/bars up		
		HACK_GETLOCALPLAYER_GUARD( "MissionCompleteFrame needs to be a child of the main client .dll viewport (now a parent to both client mode viewports)" );
		
		// TODO: Fix exploit where requesting a full update during debriefing would add these counts again
		if (ASWGameRules() && ASWGameResource() && !ASWGameRules()->m_bCheated
			&& !engine->IsPlayingDemo())
		{
			// update our kill counts			
			C_ASW_Game_Resource *pGR = ASWGameResource();
			C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
			if ( GetMedalStore() && pPlayer )
			{
				int iMissions = ASWGameRules()->GetMissionSuccess() ? 1 : 0;		// award 1 extra mission if it was a success
				int iKills = 0;
				// go through each marine belonging to the local player and increment kills
				for (int i=0;i<pGR->GetMaxMarineResources();i++)
				{
					C_ASW_Marine_Resource *pMR = pGR->GetMarineResource(i);
					if (pMR && pMR->GetCommanderIndex() == pPlayer->entindex())
						iKills += m_iKills[i];
				}
				if (iKills > 0)	// only increment their counts if they actually killed something
					GetMedalStore()->OnIncreaseCounts(iMissions, iKills, (gpGlobals->maxClients <= 1));
			}
		}

		if (ASWGameRules() && ASWGameResource() && !engine->IsPlayingDemo())		// TODO: don't give SP if cheats were turned on
		{
			C_ASW_Game_Resource *pGR = ASWGameResource();
			C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
			if ( asw_persistent_marines.GetBool() && pPlayer )
			{
				// award skill points to our persistent marines
				for (int i=0;i<pGR->GetMaxMarineResources();i++)
				{
					C_ASW_Marine_Resource *pMR = pGR->GetMarineResource(i);
					if (pMR && pMR->GetCommanderIndex() == pPlayer->entindex())
					{
						ASWPersistentMarines()->AwardSkillPoints( pMR->GetProfile()->GetPersistentMarineID(), GetSkillPointsAwarded( i ) );
					}
				}
			}
		}
	}
}



int C_ASW_Debrief_Stats::GetHighestKills()
{
	int best = 0;
	for (int i=0;i<ASW_MAX_MARINE_RESOURCES;i++)
	{
		int k = GetKills(i);
		if (k > best)
		{
			best = k;
		}
	}
	return best;
}

float C_ASW_Debrief_Stats::GetHighestAccuracy()
{
	float best = 0;
	for (int i=0;i<ASW_MAX_MARINE_RESOURCES;i++)
	{
		float k = GetAccuracy(i);
		if (k > best)
		{
			best = k;
		}
	}
	return best;
}

int C_ASW_Debrief_Stats::GetHighestFriendlyFire()
{
	int best = 0;
	for (int i=0;i<ASW_MAX_MARINE_RESOURCES;i++)
	{
		int k = GetFriendlyFire(i);
		if (k != 0 && (k > best || best == 0))
		{
			best = k;
		}
	}
	return best;
}

int C_ASW_Debrief_Stats::GetHighestDamageTaken()
{
	int best = 0;
	for (int i=0;i<ASW_MAX_MARINE_RESOURCES;i++)
	{
		int k = GetDamageTaken(i);
		if (k != 0 && (k > best || best == 0))
		{
			best = k;
		}
	}
	return best;
}

int C_ASW_Debrief_Stats::GetHighestShotsFired()
{
	int best = 0;
	for (int i=0;i<ASW_MAX_MARINE_RESOURCES;i++)
	{
		int k = GetShotsFired(i);
		if (k != 0 && (k > best || best == 0))
		{
			best = k;
		}
	}
	return best;
}

int C_ASW_Debrief_Stats::GetHighestAliensBurned()
{
	int best = 0;
	for (int i=0;i<ASW_MAX_MARINE_RESOURCES;i++)
	{
		int k = GetAliensBurned(i);
		if (k != 0 && (k > best || best == 0))
		{
			best = k;
		}
	}
	return best;
}

int C_ASW_Debrief_Stats::GetHighestHealthHealed()
{
	int best = 0;
	for (int i=0;i<ASW_MAX_MARINE_RESOURCES;i++)
	{
		int k = GetHealthHealed(i);
		if (k != 0 && (k > best || best == 0))
		{
			best = k;
		}
	}
	return best;
}

int C_ASW_Debrief_Stats::GetHighestFastHacks()
{
	int best = 0;
	for (int i=0;i<ASW_MAX_MARINE_RESOURCES;i++)
	{
		int k = GetFastHacks(i);
		if (k != 0 && (k > best || best == 0))
		{
			best = k;
		}
	}
	return best;
}

int C_ASW_Debrief_Stats::GetHighestSkillPointsAwarded()
{
	int best = 0;
	for (int i=0;i<ASW_MAX_MARINE_RESOURCES;i++)
	{
		int k = GetSkillPointsAwarded(i);
		if (k != 0 && (k > best || best == 0))
		{
			best = k;
		}
	}
	return best;
}

int C_ASW_Debrief_Stats::GetLowestFriendlyFire()
{
	int best = 0;
	for (int i=0;i<ASW_MAX_MARINE_RESOURCES;i++)
	{
		int k = GetFriendlyFire(i);
		if (k != 0 && (k < best || best == 0))
		{
			best = k;
		}
	}
	return best;
}

int C_ASW_Debrief_Stats::GetLowestDamageTaken()
{
	int best = 0;
	for (int i=0;i<ASW_MAX_MARINE_RESOURCES;i++)
	{
		int k = GetDamageTaken(i);
		if (k != 0 && (k < best || best == 0))
		{
			best = k;
		}
	}
	return best;
}
