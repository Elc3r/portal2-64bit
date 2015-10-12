#ifndef _INCLUDED_ASW_HUD_USE_ICON
#define _INCLUDED_ASW_HUD_USE_ICON
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Panel.h>
#include "iasw_client_usable_entity.h"

namespace vgui
{
	class Label;
	class ImagePanel;
};

// shows the use icon in the middle of the screen when the player can interact with something in the game world

class CASW_HUD_Use_Icon : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASW_HUD_Use_Icon, vgui::Panel );
public:
	CASW_HUD_Use_Icon(vgui::Panel *pParent, const char *szPanelName);
	
	virtual void OnThink();
	virtual void Paint();	
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void PerformLayout();

	void ClearUseAction();
	void SetUseAction(ASWUseAction &action);	
	ASWUseAction* GetCurrentUseAction() { return &m_CurrentAction; }
	void PositionIcon();
	void SetCurrentToQueuedAction();

	vgui::Label* m_pUseText;
	vgui::Label* m_pUseGlowText;

	vgui::Label* m_pHoldUseText;
	vgui::Label* m_pHoldUseGlowText;

	ASWUseAction m_CurrentAction;
	ASWUseAction m_QueuedAction;
	bool m_bHasQueued;

	int m_iImageSize;
	int m_iImageX;
	int m_iImageY;

	CPanelAnimationVar( vgui::HFont, m_hFont, "UseIconFont", "Default" );
	CPanelAnimationVar( vgui::HFont, m_hGlowFont, "UseIconGlowFont", "DefaultBlur" );
	CPanelAnimationVarAliasType( int, m_nBlackBarTexture, "BlackBarTexture", "vgui/swarm/HUD/ASWHUDBlackBar", "textureid" );
	CPanelAnimationVarAliasType( int, m_nProgressBar, "HorizProgressBarTexture", "vgui/swarm/HUD/HorizProgressBar", "textureid" );

	// finding the current use key
	void FindUseKeyBind();
	char m_szUseKeyText[12];

	bool m_bHacking;
};

#endif // _INCLUDED_ASW_HUD_USE_ICON