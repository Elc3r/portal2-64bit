#include "cbase.h"
#include <KeyValues.h>
#include <filesystem.h>
#include "asw_medal_store.h"
#include "asw_medals_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern IFileSystem *filesystem;

C_ASW_Medal_Store g_ClientMedalStore;

C_ASW_Medal_Store* GetMedalStore() { return &g_ClientMedalStore; }

C_ASW_Medal_Store::C_ASW_Medal_Store()
{	
	for (int i=0;i<ASW_NUM_MARINE_PROFILES;i++)
	{
		m_MarineMedals[i].Purge();
		m_OfflineMarineMedals[i].Purge();
	}
	m_PlayerMedals.Purge();
	m_OfflinePlayerMedals.Purge();
	m_bLoaded = false;

	m_iMissionsCompleted = 0;
	m_iCampaignsCompleted = 0;
	m_iAliensKilled = 0;

	m_iOfflineMissionsCompleted = 0;
	m_iOfflineCampaignsCompleted = 0;
	m_iOfflineAliensKilled = 0;
}

void C_ASW_Medal_Store::LoadMedalStore()
{
	// clear out the currently loaded medals, if any
	for (int i=0;i<ASW_NUM_MARINE_PROFILES;i++)
	{
		m_MarineMedals[i].Purge();
		m_OfflineMarineMedals[i].Purge();
	}
	m_PlayerMedals.Purge();
	m_OfflinePlayerMedals.Purge();

	m_bLoaded = true;

	KeyValues *kv = new KeyValues( "CLIENTDAT" );		
	if ( !kv->LoadFromFile( filesystem, "cfg/client.dat", "GAME" ) )
	{
		// if we get here, it means the player has no client.dat file and therefore no medals
		return;
	}

	// pull out missions/campaigns/kills
	m_iMissionsCompleted = kv->GetInt("MC");
	m_iCampaignsCompleted = kv->GetInt("CC");
	m_iAliensKilled = kv->GetInt("AK");

	m_iOfflineMissionsCompleted = kv->GetInt("OMC");
	m_iOfflineCampaignsCompleted = kv->GetInt("OCC");
	m_iOfflineAliensKilled = kv->GetInt("OAK");
	
	// first subsection is player medals
	//KeyValues *pkvPlayerMedals = kv->GetFirstSubKey();
	KeyValues *pkvPlayerMedals = kv->FindKey("LP");
	int iMedalNum = 0;
	char buffer[64];
	if (pkvPlayerMedals)	
	{
		int iMedal = 0;
		while (iMedal != -1)
		{
			Q_snprintf(buffer, sizeof(buffer), "M%d", iMedalNum);			
			iMedal = pkvPlayerMedals->GetInt(buffer, -1);
			if (iMedal != -1 && IsPlayerMedal(iMedal))
			{
				m_PlayerMedals.AddToTail(iMedal);
			}
			iMedalNum++;
		}
	}

	// now go through each marine
	for (int i=0;i<ASW_NUM_MARINE_PROFILES;i++)
	{
		Q_snprintf(buffer, sizeof(buffer), "LA%d", i);
		KeyValues *pkvMarineMedals = kv->FindKey(buffer);
		if (pkvMarineMedals)
		{
			iMedalNum = 0;
			int iMedal = 0;
			while (iMedal != -1)
			{
				Q_snprintf(buffer, sizeof(buffer), "M%d", iMedalNum);			
				iMedal = pkvMarineMedals->GetInt(buffer, -1);
				if (iMedal != -1 && !IsPlayerMedal(iMedal))
				{
					m_MarineMedals[i].AddToTail(iMedal);
				}
				iMedalNum++;
			}
		}
	}

	// offline medal store
	pkvPlayerMedals = kv->FindKey("FP");
	iMedalNum = 0;
	if (pkvPlayerMedals)	
	{
		int iMedal = 0;
		while (iMedal != -1)
		{
			Q_snprintf(buffer, sizeof(buffer), "M%d", iMedalNum);			
			iMedal = pkvPlayerMedals->GetInt(buffer, -1);
			if (iMedal != -1 && IsPlayerMedal(iMedal))
			{
				m_OfflinePlayerMedals.AddToTail(iMedal);
			}
			iMedalNum++;
		}
	}

	// now go through each marine
	for (int i=0;i<ASW_NUM_MARINE_PROFILES;i++)
	{
		Q_snprintf(buffer, sizeof(buffer), "FA%d", i);
		KeyValues *pkvMarineMedals = kv->FindKey(buffer);
		if (pkvMarineMedals)
		{
			iMedalNum = 0;
			int iMedal = 0;
			while (iMedal != -1)
			{
				Q_snprintf(buffer, sizeof(buffer), "M%d", iMedalNum);			
				iMedal = pkvMarineMedals->GetInt(buffer, -1);
				if (iMedal != -1 && !IsPlayerMedal(iMedal))
				{
					m_OfflineMarineMedals[i].AddToTail(iMedal);
				}
				iMedalNum++;
			}
		}
	}
}

bool C_ASW_Medal_Store::SaveMedalStore()
{
	KeyValues *kv = new KeyValues( "CLIENTDAT" );
	
	// output missions/campaigns/kills
	kv->SetInt("MC", m_iMissionsCompleted);
	kv->SetInt("CC", m_iCampaignsCompleted);
	kv->SetInt("AK", m_iAliensKilled);

	kv->SetInt("OMC", m_iOfflineMissionsCompleted);
	kv->SetInt("OCC", m_iOfflineCampaignsCompleted);
	kv->SetInt("OAK", m_iOfflineAliensKilled);

	// output player medals
	KeyValues *pSubSection = new KeyValues("LP");
	char buffer[64];	
	if (pSubSection)
	{
		for (int i=0;i<m_PlayerMedals.Count();i++)
		{			
			Q_snprintf(buffer, sizeof(buffer), "M%d", i);
			pSubSection->SetInt(buffer, m_PlayerMedals[i]);
		}
		kv->AddSubKey(pSubSection);
	}	

	for (int k=0;k<ASW_NUM_MARINE_PROFILES;k++)
	{
		Q_snprintf(buffer, sizeof(buffer), "LA%d", k);
		pSubSection = new KeyValues(buffer);
		if (pSubSection)
		{			
			for (int i=0;i<m_MarineMedals[k].Count();i++)
			{
				Q_snprintf(buffer, sizeof(buffer), "M%d", i);
				pSubSection->SetInt(buffer, m_MarineMedals[k][i]);				
			}
			kv->AddSubKey(pSubSection);
		}		
	}

	// offline medal store
	pSubSection = new KeyValues("FP");
	if (pSubSection)
	{
		for (int i=0;i<m_OfflinePlayerMedals.Count();i++)
		{			
			Q_snprintf(buffer, sizeof(buffer), "M%d", i);
			pSubSection->SetInt(buffer, m_OfflinePlayerMedals[i]);
		}
		kv->AddSubKey(pSubSection);
	}	

	for (int k=0;k<ASW_NUM_MARINE_PROFILES;k++)
	{
		Q_snprintf(buffer, sizeof(buffer), "FA%d", k);
		pSubSection = new KeyValues(buffer);
		if (pSubSection)
		{			
			for (int i=0;i<m_OfflineMarineMedals[k].Count();i++)
			{
				Q_snprintf(buffer, sizeof(buffer), "M%d", i);
				pSubSection->SetInt(buffer, m_OfflineMarineMedals[k][i]);				
			}
			kv->AddSubKey(pSubSection);
		}		
	}

	return (kv->SaveToFile(filesystem, "cfg/client.dat"));	
}

bool C_ASW_Medal_Store::IsPlayerMedal(int i)
{
	return (i == MEDAL_IAF_TRAINING || i == MEDAL_IAF_COMBAT_HONORS || i == MEDAL_IAF_BATTLE_HONORS
		|| i == MEDAL_IAF_CAMPAIGN_HONORS || i == MEDAL_IAF_WARTIME_SERVICE || i == MEDAL_PROFESSIONAL ||
		i == MEDAL_NEMESIS || i == MEDAL_RETRIBUTION || i == MEDAL_IAF_HERO);
}

// output all the medals in the store
void C_ASW_Medal_Store::DebugInfo()
{
	Msg("Outputting online client medal store:\n");
	Msg("Missions: %d  Campaigns: %d  Kills: %d\n", m_iMissionsCompleted, m_iCampaignsCompleted, m_iAliensKilled);
	Msg("Player Medals:  (%d)\n", m_PlayerMedals.Count());
	for (int i=0;i<m_PlayerMedals.Count();i++)
	{
		Msg("%d ", m_PlayerMedals[i]);
	}
	Msg("\n");

	for (int k=0;k<ASW_NUM_MARINE_PROFILES;k++)
	{
		Msg("Marine %d Medals:  (%d)\n", k, m_MarineMedals[k].Count());
		for (int i=0;i<m_MarineMedals[k].Count();i++)
		{
			Msg("%d ", m_MarineMedals[k][i]);
		}
		Msg("\n");
	}

	Msg("Outputting offline client medal store:\n");
	Msg("Missions: %d  Campaigns: %d  Kills: %d\n", m_iOfflineMissionsCompleted, m_iOfflineCampaignsCompleted, m_iOfflineAliensKilled);
	Msg("Player Medals:  (%d)\n", m_OfflinePlayerMedals.Count());
	for (int i=0;i<m_OfflinePlayerMedals.Count();i++)
	{
		Msg("%d ", m_OfflinePlayerMedals[i]);
	}
	Msg("\n");

	for (int k=0;k<ASW_NUM_MARINE_PROFILES;k++)
	{
		Msg("Marine %d Medals:  (%d)\n", k, m_OfflineMarineMedals[k].Count());
		for (int i=0;i<m_OfflineMarineMedals[k].Count();i++)
		{
			Msg("%d ", m_OfflineMarineMedals[k][i]);
		}
		Msg("\n");
	}
}

// a marine has just been awarded some medals - add to the client store
//    HUMMM - what if the level is cancelled and retried?
// in single mission, this doesn't count, so medals should be awarded there fine.
// in campaign - only matters for outstanding execution and speed run really - but let's only award those if all marines make it there alive
bool C_ASW_Medal_Store::OnAwardedMedals(const char *pszMedalsAwarded, int iProfileIndex, bool bMultiplayer)
{
	if (!m_bLoaded)
	{
		LoadMedalStore();
	}
	
	// break up the medal string into medal numbers
	const char	*p = pszMedalsAwarded;
	char		token[128];
	bool bAddedMedal = false;
	
	p = nexttoken( token, p, ' ' );	
	while ( Q_strlen( token ) > 0 )  
	{
		int iMedalIndex = atoi(token);
		bAddedMedal |= AddMarineMedal(iProfileIndex, iMedalIndex, bMultiplayer);
		if (p)
			p = nexttoken( token, p, ' ' );
		else
			token[0] = '\0';
	}

	if (bAddedMedal)
		SaveMedalStore();

	return bAddedMedal;
}

// the player has been awarded medal(s), save it into our store
bool C_ASW_Medal_Store::OnAwardedPlayerMedals(int iPlayerIndex, const char *pszPlayerMedals, bool bMultiplayer)
{
	if (!m_bLoaded)
	{
		LoadMedalStore();
	}

	if (iPlayerIndex < 0 || iPlayerIndex >= ASW_MAX_READY_PLAYERS)
		return false;

	// NOTE: should only save if the playerindex matches the local player, but we can't check that here?
	//  we'll assume our caller has checked this
	
	// break up the medal string into medal numbers
	const char	*p = pszPlayerMedals;
	char		token[128];
	bool bAddedMedal = false;
	
	p = nexttoken( token, p, ' ' );	
	while ( Q_strlen( token ) > 0 )  
	{
		int iMedalIndex = atoi(token);
		bAddedMedal |= AddPlayerMedal(iMedalIndex, bMultiplayer);
		if (p)
			p = nexttoken( token, p, ' ' );
		else
			token[0] = '\0';		
	}

	if (bAddedMedal)
		SaveMedalStore();

	return bAddedMedal;
}

bool C_ASW_Medal_Store::AddMarineMedal(int iProfileIndex, int iMedal, bool bMultiplayer)
{
	if (iProfileIndex < 0 || iProfileIndex >= ASW_NUM_MARINE_PROFILES)
		return false;

	if (IsPlayerMedal(iMedal))
		return false;

	if (!bMultiplayer)
	{
		// marine already has the medal?
		if (m_OfflineMarineMedals[iProfileIndex].Find(iMedal) != m_OfflineMarineMedals[iProfileIndex].InvalidIndex())
			return false;	

		m_OfflineMarineMedals[iProfileIndex].AddToTail(iMedal);
	}
	else
	{
		// marine already has the medal?
		if (m_MarineMedals[iProfileIndex].Find(iMedal) != m_MarineMedals[iProfileIndex].InvalidIndex())
			return false;	

		m_MarineMedals[iProfileIndex].AddToTail(iMedal);
	}

	return true;
}

bool C_ASW_Medal_Store::AddPlayerMedal(int iMedal, bool bMultiplayer)
{	
	if (!bMultiplayer)
	{
		// player already has the medal?
		if (m_OfflinePlayerMedals.Find(iMedal) != m_OfflinePlayerMedals.InvalidIndex())
			return false;

		if (!IsPlayerMedal(iMedal))
			return false;

		m_OfflinePlayerMedals.AddToTail(iMedal);

		if (iMedal == MEDAL_IAF_TRAINING)	// add to multiplayer listing too, just so the multi collection is completable
		{
			m_PlayerMedals.AddToTail(iMedal);
		}
	}
	else
	{
		// player already has the medal?
		if (m_PlayerMedals.Find(iMedal) != m_PlayerMedals.InvalidIndex())
			return false;

		if (!IsPlayerMedal(iMedal))
			return false;

		m_PlayerMedals.AddToTail(iMedal);
	}

	return true;
}

// clears all the medals this player has found!
void C_ASW_Medal_Store::ClearMedalStore()
{
	for (int i=0;i<ASW_NUM_MARINE_PROFILES;i++)
	{
		m_MarineMedals[i].Purge();
		m_OfflineMarineMedals[i].Purge();
	}
	m_PlayerMedals.Purge();
	m_OfflinePlayerMedals.Purge();
	SaveMedalStore();
}

bool C_ASW_Medal_Store::HasMedal(int iMedalIndex, bool bOffline, int iMarine)
{
	if (!m_bLoaded)
	{
		LoadMedalStore();
	}

	if (!bOffline)
	{
		if (IsPlayerMedal(iMedalIndex))
		{
			if (iMarine != -1)
				return false;
			int i = m_PlayerMedals.Find(iMedalIndex);
			if (i == m_PlayerMedals.InvalidIndex())
				return false;
			return true;
		}
		for (int i=0;i<ASW_NUM_MARINE_PROFILES;i++)
		{
			if (i == iMarine || iMarine == -1)
			{
				int h = m_MarineMedals[i].Find(iMedalIndex);
				if (h != m_MarineMedals[i].InvalidIndex())
					return true;
			}
		}
	}
	else
	{
		if (IsPlayerMedal(iMedalIndex))
		{
			if (iMarine != -1)
				return false;
			int i = m_OfflinePlayerMedals.Find(iMedalIndex);
			if (i == m_OfflinePlayerMedals.InvalidIndex())
				return false;
			return true;
		}
		for (int i=0;i<ASW_NUM_MARINE_PROFILES;i++)
		{
			if (i == iMarine || iMarine == -1)
			{
				int h = m_OfflineMarineMedals[i].Find(iMedalIndex);
				if (h != m_OfflineMarineMedals[i].InvalidIndex())
					return true;
			}
		}
	}
	return false;
}
/*
void ClearMedals_f()
{
	ClientMedalStore()->ClearMedalStore();
}

static ConCommand asw_clear_medals("asw_clear_medals", ClearMedals_f, "Clears all your collected medals.", FCVAR_CHEAT);
*/

void C_ASW_Medal_Store::OnIncreaseCounts(int iAddMission, int iAddCampaign, int iAddKills, bool bOffline)
{
	if (!m_bLoaded)
	{
		LoadMedalStore();
	}

	if (bOffline)
	{
		m_iOfflineMissionsCompleted += iAddMission;
		m_iOfflineCampaignsCompleted += iAddCampaign;
		m_iOfflineAliensKilled += iAddKills;
	}
	else
	{
		m_iMissionsCompleted += iAddMission;
		m_iCampaignsCompleted += iAddCampaign;
		m_iAliensKilled += iAddKills;
	}
	SaveMedalStore();
}

void C_ASW_Medal_Store::GetCounts(int &iMissions, int &iCampaigns, int &iKills, bool bOffline)
{
	if (!m_bLoaded)
	{
		LoadMedalStore();
	}

	if (bOffline)
	{
		iMissions = m_iOfflineMissionsCompleted;
		iCampaigns = m_iOfflineCampaignsCompleted;
		iKills = m_iOfflineAliensKilled;
	}
	else
	{
		iMissions = m_iMissionsCompleted;
		iCampaigns = m_iCampaignsCompleted;
		iKills = m_iAliensKilled;
	}
}