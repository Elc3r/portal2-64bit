#ifndef _INCLUDED_ASW_HUD_TUTORIAL_H
#define _INCLUDED_ASW_HUD_TUTORIAL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Panel.h>
#include "asw_hudelement.h"

namespace vgui
{
	class IScheme;
	class ImagePanel;
	class Label;
};

#define ASW_NUM_TUTORIAL_SUBMESSAGES 6
#define ASW_NUM_TUTORIAL_MESSAGES 17

extern ConVar asw_draw_hud;
extern ConVar asw_tutorial;

// shows keybindings in a small panel in the corner at various stages throughout the tutorial

class CASWHudTutorial : public CASW_HudElement, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASWHudTutorial, vgui::Panel );

public:
	CASWHudTutorial( const char *pElementName );
	virtual ~CASWHudTutorial();
	virtual void Init( void );
	virtual void VidInit( void );
	virtual void Reset( void );
	virtual void OnThink();
	virtual void Paint();	
	virtual bool ShouldDraw( void ) { return asw_draw_hud.GetBool() && asw_tutorial.GetBool() && CASW_HudElement::ShouldDraw(); }	
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);	
	
	virtual void PerformLayout();
	
	int GetCurrentTutorialMessage();
	void ChangeMessage(int iNewMessage);
	void UpdateTutorialLabel();
	void SetTutorialStage(int i);

	vgui::Label *m_pTutorialLabel;
	vgui::Panel *m_pBackdrop;

	int m_iTutorialStage;
	int m_iCurrentMessage;
	int m_iQueuedMessage;
	float m_fFlashTime;
};

// tutorial stages
enum {
	TUTORIAL_NONE = 0,
	TUTORIAL_START,	// 1
	TUTORIAL_RIFLE_ROOM,	// 2
	TUTORIAL_PANEL_ROOM,	// 3
	TUTORIAL_FLAMER_ROOM,	// 4
	TUTORIAL_MELEE_ROOM,	// 5
	TUTORIAL_CUTTING_ROOM,	// 6
	TUTORIAL_MARINE_ROOM,	// 7
	TUTORIAL_DOOR_HACK,	// 8
	TUTORIAL_FLARE_ROOM,	// 9
	TUTORIAL_TEAM_HACK,	// 10
	TUTORIAL_SEAL_ROOM,	// 11
	TUTORIAL_AMMO_ROOM,	// 12
	TUTORIAL_GATE_ROOM,	// 13
	TUTORIAL_FILES_ROOM,	// 14
	TUTORIAL_FOLLOW_ORDER, // 15

	TUTORIAL_LAST = TUTORIAL_FOLLOW_ORDER
};

#endif // _INCLUDED_ASW_HUD_TUTORIAL_H
