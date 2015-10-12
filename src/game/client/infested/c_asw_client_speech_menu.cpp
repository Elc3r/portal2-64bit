#include "cbase.h"
#include "c_asw_client_speech_menu.h"
#include "c_asw_marine_resource.h"
#include "c_asw_marine.h"
#include "asw_marine_profile.h"
#include "asw_gamerules.h"
#include "c_asw_player.h"
#include <KeyValues.h>
#include <filesystem.h>

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CASW_Client_Speech_Menu* g_pClientSpeechMenu = NULL;

CASW_Client_Speech_Menu* ClientSpeechMenu()
{
	if (g_pClientSpeechMenu == NULL)
	{
		g_pClientSpeechMenu = new CASW_Client_Speech_Menu();
	}
	return g_pClientSpeechMenu;
}

CASW_Client_Speech_Menu::CASW_Client_Speech_Menu()
{
	m_bActive = false;
	m_pKeyValues = NULL;
	m_iCurrentPage = 0;
	m_CurrentVoice = ASW_VOICE_UNDEFINED;
	LoadSpeechEntries();
}

CASW_Client_Speech_Menu::~CASW_Client_Speech_Menu()
{	
	m_pKeyValues->deleteThis();
}

void CASW_Client_Speech_Menu::PlaySpeechOption(int iOption)
{
	if (iOption == 0)
		iOption = 9;
	else
		iOption -= 1;
	int index = m_iCurrentPage * ASW_SPEECH_PER_PAGE + iOption;
	if (index < 0 || index >= m_SoundNames[m_CurrentVoice].Count())
		return;

	const char *sound = m_SoundNames[m_CurrentVoice][index];
	if (!Q_strnicmp(sound, "CHATTER", 7))
	{
		// request server play the selected chatter line
		int iChatter = atoi(sound+7);
		char buffer[20];
		Q_snprintf(buffer, sizeof(buffer), "cl_chatter %d", iChatter);
		engine->ClientCmd(buffer);
		HideSpeechMenu();
	}
	else if (!Q_strnicmp(sound, "SPECIFIC", 8))
	{
		CUtlVector<char*, CUtlMemory<char*> > split;
		Q_SplitString( sound+8, ",", split );
		if (split.Count() == 2)
		{
			// request server play the selected chatter line
			int iChatter = atoi(split[0]);
			int iSubChatter = atoi(split[1]);
			char buffer[20];
			Q_snprintf(buffer, sizeof(buffer), "cl_chatter %d %d", iChatter, iSubChatter);
			engine->ClientCmd(buffer);
			HideSpeechMenu();
		}
	}
	else if (!Q_strnicmp(sound, "cl_emote", 8))
	{
		// fire console command to do this emote
		int iEmote = atoi(sound+9);
		char buffer[20];
		Q_snprintf(buffer, sizeof(buffer), "cl_emote %d", iEmote);
		engine->ClientCmd(buffer);
		HideSpeechMenu();
	}
	else if (!Q_strnicmp(sound, "PAGE", 4))
	{
		int iPage = atoi(sound+4) - 1;
		if (iPage >= 0)
		{
			SetPage(iPage);			
		}
	}
	// todo: handle saying specific speech files	
}

void CASW_Client_Speech_Menu::ShowSpeechMenu( ASW_Voice_Type voice )
{
	if (m_bActive || !ASWGameRules())
		return;

	// can only do speech during the mission
	if (ASWGameRules()->GetGameState() != ASW_GS_INGAME)
		return;
	
	m_bActive = true;
	m_CurrentVoice = voice;
	SetPage(0);
}

void CASW_Client_Speech_Menu::HideSpeechMenu()
{
	if (!m_bActive)
		return;

	// todo: hide the vgui panel?

	m_bActive = false;
}

void CASW_Client_Speech_Menu::LoadSpeechEntries()
{
	m_pKeyValues = new KeyValues( "SpeechMenu" );

	char tempfile[MAX_PATH];
	Q_snprintf( tempfile, sizeof( tempfile ), "resource/swarm/SpeechMenu.txt" );
	
	if ( !m_pKeyValues->LoadFromFile( filesystem, tempfile, "GAME" ) )
	{
		DevMsg( 1, "CASW_Client_Speech_Menu::LoadSpeechEntries: couldn't load file %s.\n", tempfile );
		return;
	}

	// now go through each speec section, adding it
	KeyValues *pkvSpeech = m_pKeyValues->GetFirstSubKey();
	while ( pkvSpeech )
	{		
		if (Q_stricmp(pkvSpeech->GetName(), "SPEECH")==0)
		{
			int iVoiceType = pkvSpeech->GetInt("Profile");
			const char *szDescription = pkvSpeech->GetString("Description");
			const char *szSound = pkvSpeech->GetString("Sound");
			if ( iVoiceType >=0 && iVoiceType < ASW_NUM_VOICE_TYPES )
			{
				m_SoundNames[ iVoiceType ].AddToTail(szSound);
				m_Descriptions[ iVoiceType ].AddToTail(szDescription);
			}			
		}
		pkvSpeech = pkvSpeech->GetNextKey();
	}
}

void CASW_Client_Speech_Menu::SetPage(int iPage)
{
	m_iCurrentPage = iPage;

	// tell HUD to update labels for this new page
	CASWHudSpeech *pSpeech = GET_HUDELEMENT( CASWHudSpeech );
	if (pSpeech)
	{
		pSpeech->UpdateLabels();
	}
}

// concommand to toggle active state of menu

void ASW_Comms_f(const CCommand &args)
{
	if (!ClientSpeechMenu())
		return;

	if (ClientSpeechMenu()->IsActive())
	{
		ClientSpeechMenu()->HideSpeechMenu();
		return;
	}

	C_ASW_Player *player = C_ASW_Player::GetLocalASWPlayer();
	if (player && player->GetMarine() && player->GetMarine()->GetMarineProfile() && player->GetMarine()->GetHealth()>0)
	{
		ClientSpeechMenu()->ShowSpeechMenu( player->GetMarine()->GetMarineProfile()->GetVoiceType() );
		if (args.ArgC() == 2)
		{		
			int iPage = atoi( args[1] );
			if (iPage >= 0)
				ClientSpeechMenu()->SetPage(iPage);
		}
	}	
}

static ConCommand asw_comms("asw_comms", ASW_Comms_f, "Shows communications menu", 0);