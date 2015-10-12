#include "cbase.h"
#include <KeyValues.h>
#include "RosterSelectMarineButton.h"
#include "C_ASW_Player.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "asw_marine_profile.h"
#include "controller_focus.h"
#include "c_asw_campaign_save.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

using namespace vgui;

RosterSelectMarineButton::RosterSelectMarineButton(vgui::Panel *parent, const char *panelName, const char *text) :
	ImageButton(parent, panelName, text)
{
	m_iRosterIndex = -1;
	m_pMarineProfile = NULL;
	SetButtonTexture("swarm/Briefing/ShadedButton");
	SetButtonOverTexture("swarm/Briefing/ShadedButton_over");

	if (GetControllerFocus())
		GetControllerFocus()->AddToFocusList(this);	
}

RosterSelectMarineButton::RosterSelectMarineButton(vgui::Panel *parent, const char *panelName, const wchar_t *wszText) :
	ImageButton(parent, panelName, wszText)
{
	m_iRosterIndex = -1;
	m_pMarineProfile = NULL;
	SetButtonTexture("swarm/Briefing/ShadedButton");
	SetButtonOverTexture("swarm/Briefing/ShadedButton_over");

	if (GetControllerFocus())
		GetControllerFocus()->AddToFocusList(this);
}


RosterSelectMarineButton::~RosterSelectMarineButton()
{
	if (GetControllerFocus())
		GetControllerFocus()->RemoveFromFocusList(this);
}


void RosterSelectMarineButton::OnMouseReleased(vgui::MouseCode code)
{
	BaseClass::OnMouseReleased(code);
	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player || !m_pMarineProfile)
		return;

	if ( code != MOUSE_LEFT )
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	if (m_iRosterIndex == -1)
		return;

	if (!IsFullyVisible())
		return;

	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );

	if (!pGameResource->IsRosterSelected(m_iRosterIndex))
		player->RosterSelectMarine(m_iRosterIndex);
	else
		player->RosterDeselectMarine(m_iRosterIndex);
}

void RosterSelectMarineButton::SetMarineProfile(CASW_Marine_Profile* pProfile)
{
	if (!pProfile)
		return;
	m_pMarineProfile = pProfile;

	if (!MarineProfileList())
		return;

	// find the index of the current profile in the profile list

	m_iRosterIndex = -1;
	for (int i=0;i<MarineProfileList()->m_NumProfiles;i++)
	{
		if (MarineProfileList()->m_Profiles[i] == m_pMarineProfile)
		{
			m_iRosterIndex = i;
			break;
		}
	}
	UpdateSelectText();
}

void RosterSelectMarineButton::OnThink()
{
	BaseClass::OnThink();

	UpdateSelectText();
}

void RosterSelectMarineButton::UpdateSelectText()
{
	C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
	if (!player || !m_pMarineProfile)
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameResource();
	if (!pGameResource)
		return;

	if (m_iRosterIndex == -1)
		return;

	bool bSelectedByMe = false;
	int iMyMarines = 0;
	int iNumMarines = 0;
	for (int i=0; i<pGameResource->GetMaxMarineResources();i++)
	{
		C_ASW_Marine_Resource *pMarineResource = pGameResource->GetMarineResource(i);
		if (pMarineResource)
		{
			iNumMarines++;
			if (pMarineResource->GetProfile() == m_pMarineProfile)
			{
				bSelectedByMe = (pMarineResource->GetCommander() == player);				
			}
			if (pMarineResource->GetCommander() == player)
			{
				iMyMarines++;
			}
		}
	}

	bool bFullSelection = ( (iMyMarines > 0 && pGameResource->m_bOneMarineEach)
							|| (iNumMarines >= pGameResource->m_iMaxMarines) );
	

	// check for dead/wounded/reserved marines
	bool bDead = false;	
	if (pGameResource->IsCampaignGame() && pGameResource->GetCampaignSave())
	{
		bDead = !pGameResource->GetCampaignSave()->IsMarineAlive(m_iRosterIndex);
	}

	if (bDead)
	{
		SetText("#asw_button_marinedead");
		SetButtonEnabled(false);
	}
	else if (bSelectedByMe)
	{
		SetText("#asw_button_deselectm");
		SetButtonEnabled(true);
	}
	else if (bFullSelection)
	{
		SetText("#asw_button_missionfull");
		SetButtonEnabled(false);
	}
	else if (pGameResource->IsRosterReserved(m_iRosterIndex))
	{
		// NOTE: currently clients aren't told who a marine is reserved for, so we better enable the button in case someone wants to select their own marines
		SetText("#asw_button_reserved");
		//SetButtonEnabled(false);
	}
	else if (!pGameResource->IsRosterSelected(m_iRosterIndex))
	{
		SetText("#asw_button_selectm");
		SetButtonEnabled(true);
	}		
	else
	{
		SetText("#asw_button_alreadysel");
		SetButtonEnabled(false);
	}
}



void RosterSelectMarineButton::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	/*
	SetDefaultColor(Color(68,140,203,255), Color(255,255,255,255));
	// Set armed button colors
	SetArmedColor(Color(255,255,255,255), Color(255,255,255,255));
	// Set depressed button colors
	SetDepressedColor(Color(255,255,255,255), Color(255,255,255,255));

	//SetDefaultColor(Color(68,140,203,255), Color(0,0,0,255));
	// Set armed button colors
	//SetArmedColor(Color(255,255,255,255), Color(65,74,96,255));
	// Set depressed button colors
	//SetDepressedColor(Color(255,255,255,255), Color(65,74,96,255));
	SetDefaultBorder(pScheme->GetBorder("ASWBriefingButtonBorder"));
	SetDepressedBorder(pScheme->GetBorder("ASWBriefingButtonBorder"));
	SetKeyFocusBorder(pScheme->GetBorder("ASWBriefingButtonBorder"));
	*/
	//SetBorder(pScheme->GetBorder("ASWBriefingButtonBorder"));
	//SetPaintBackgroundType(1);
	//KeyValues *kv = new KeyValues("RosterSelectMarineButton");
	//kv->SetString( "Texture1", "swarm/Briefing/ShadedButton" );
	//ApplySettings(kv);
}