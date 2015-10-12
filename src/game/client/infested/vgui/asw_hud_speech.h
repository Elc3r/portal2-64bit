#ifndef _INCLUDED_ASW_HUD_SPEECH_H
#define _INCLUDED_ASW_HUD_SPEECH_H
#ifdef _WIN32
#pragma once
#endif

#include "asw_hudelement.h"
#include <vgui_controls/Panel.h>

namespace vgui
{
	class IScheme;
	class ImagePanel;
	class Label;
};
class ImageButton;

#define ASW_SPEECH_PER_PAGE 10

extern ConVar asw_draw_hud;

// menu for making your marine say something
class CASWHudSpeech : public CASW_HudElement, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASWHudSpeech, vgui::Panel );
public:
	CASWHudSpeech( const char *pElementName );
	virtual ~CASWHudSpeech();
	virtual void OnThink();
	virtual void PerformLayout();		
	void LayoutSpeech();
	//virtual void LevelShutdown();
	virtual bool ShouldDraw( void ) { return asw_draw_hud.GetBool() && CASW_HudElement::ShouldDraw(); }
	void UpdateLabels();
	
protected:
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void Paint();

	vgui::HFont m_font;

	vgui::Label* m_pHeaderLabel;
	vgui::Label* m_pHeaderGlowLabel;
	
	// show a list of objectives	
	ImageButton* m_pSpeechLabel[ASW_SPEECH_PER_PAGE];	

	CPanelAnimationVarAliasType( int, m_nBlackBarTexture, "BlackBarTexture", "vgui/swarm/HUD/ASWHUDBlackBar", "textureid" );
};


#endif // _INCLUDED_ASW_HUD_SPEECH_H
