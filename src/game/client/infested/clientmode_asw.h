#ifndef _INCLUDED_CLIENTMODE_ASW_H
#define _INCLUDED_CLIENTMODE_ASW_H
#ifdef _WIN32
#pragma once
#endif

#include "clientmode_shared.h"
#include <vgui_controls/EditablePanel.h>
#include <vgui/Cursor.h>
#include "GameUI/igameui.h"

class CHudViewport;

namespace vgui
{
	typedef unsigned long HScheme;
	class Panel;
	class Frame;
}
class C_ASW_Info_Message;

class ClientModeASW : public ClientModeShared
{
public:
	DECLARE_CLASS( ClientModeASW, ClientModeShared );

	ClientModeASW();
	~ClientModeASW();

	virtual void	Init();
	virtual void	InitWeaponSelectionHudElement() { return; }
	virtual void	InitViewport();
	virtual void	Shutdown();
	virtual void	OverrideView( CViewSetup *pSetup );
	virtual void	OverrideAudioState( AudioState_t *pAudioState );

	virtual void	LevelInit( const char *newmap );
	virtual void	LevelShutdown( void );

	virtual void	DoPostScreenSpaceEffects( const CViewSetup *pSetup );

	virtual void	Update( void );
	virtual void	FireGameEvent( IGameEvent *event );

	virtual int		KeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding );
	virtual void	OnColorCorrectionWeightsReset();
	
	virtual void ASW_CloseAllWindows();
	virtual void ASW_CloseAllWindowsFrom(vgui::Panel* pPanel);	

	void ApplyCameraTestSettings();

	bool m_bLaunchedBriefing, m_bLaunchedDebrief, m_bLaunchedCampaignMap, m_bLaunchedOutro;
	vgui::DHANDLE<vgui::Frame> m_hMissionCompleteFrame;
	vgui::DHANDLE<vgui::Frame> m_hCampaignFrame;
	vgui::DHANDLE<vgui::Frame> m_hOutroFrame;
	vgui::DHANDLE<vgui::Frame> m_hInGameBriefingFrame;
	
	CHandle<C_ASW_Info_Message> m_hLastInfoMessage;
	typedef CHandle<C_ASW_Info_Message> InfoMessageHandle_t;
	CUtlVector<InfoMessageHandle_t> m_InfoMessageLog;

	void StartBriefingMusic();
	void StopBriefingMusic(bool bInstantly = false);
	CSoundPatch		*m_pBriefingMusic;

	bool m_bSpectator;	// client wants to spectate and will auto-ready at various stages of the game

	float m_fNextProgressUpdate;

	ClientCCHandle_t	m_CCSnatchedHandle;	// handle to death cc effect
	float				m_flSnatchedCCWeight;	// for fading in cc effect

	ClientCCHandle_t	m_CCFearHandle;
	float				m_flFearCCWeight;
};

extern IClientMode *GetClientModeNormal();
extern vgui::HScheme g_hVGuiCombineScheme;

extern ClientModeASW* GetClientModeASW();

#endif // _INCLUDED_CLIENTMODE_ASW_H
