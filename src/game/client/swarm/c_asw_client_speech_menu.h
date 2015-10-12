#ifndef _INCLUDED_C_ASW_CLIENT_SPEECH_MENU_H
#define _INCLUDED_C_ASW_CLIENT_SPEECH_MENU_H
#ifdef _WIN32
#pragma once
#endif

#include "asw_shareddefs.h"
#include "asw_hud_speech.h"

// manages showing/hiding of the client speech menu vgui panel,
//  populating it with speech options for the current marine,
//  and requesting speech to be played

class CASW_Client_Speech_Menu
{
public:	
					CASW_Client_Speech_Menu();
	virtual			~CASW_Client_Speech_Menu();

	void LoadSpeechEntries();
	void PlaySpeechOption(int iOption);
	void ShowSpeechMenu(int iProfile);
	void HideSpeechMenu();
	void SetPage(int iPage);
	bool IsActive() { return m_bActive; }

	bool m_bActive;	
	int m_iCurrentPage;
	int m_iCurrentProfile;
	KeyValues* m_pKeyValues;
	CUtlVector<const char*> m_SoundNames[ASW_NUM_MARINE_PROFILES];
	CUtlVector<const char*> m_Descriptions[ASW_NUM_MARINE_PROFILES];
};

extern CASW_Client_Speech_Menu* ClientSpeechMenu();

#endif /* _INCLUDED_C_ASW_CLIENT_SPEECH_MENU_H */