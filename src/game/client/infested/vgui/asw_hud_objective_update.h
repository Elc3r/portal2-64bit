#ifndef _ASW_HUD_OBJECTIVE_UPDATE_H
#define _ASW_HUD_OBJECTIVE_UPDATE_H
#ifdef _WIN32
#pragma once
#endif

#include "asw_hudelement.h"
#include <vgui_controls/Panel.h>
#include "asw_shareddefs.h"

namespace vgui
{
	class IScheme;
	class ImagePanel;
	class Label;
};
class C_ASW_Objective;


// Stores what we want to display in a pending update
struct ObjectiveUpdateMessage_t
{
	int nType;
	CHandle<C_ASW_Objective> hObjective;
	float fShowTime;
};


extern ConVar asw_draw_hud;
// shows the summary of the objectives in the top left of the screen during the mission
class CASWHudObjectiveUpdate : public CASW_HudElement, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASWHudObjectiveUpdate, vgui::Panel );
public:
	CASWHudObjectiveUpdate( const char *pElementName );
	virtual void OnThink();
	virtual void OnTick();
	virtual void Init( void );
	virtual void PerformLayout();		
	virtual void LevelShutdown();
	virtual bool ShouldDraw( void ) { return asw_draw_hud.GetBool() && CASW_HudElement::ShouldDraw(); }
	void ShowObjectivesMessage( int nMessage );
	void CreateObjectiveMessage( int nType, C_ASW_Objective *pObjective );

	void SetDefaultHUDFonts();
	vgui::HFont m_hLargeFont;
	vgui::HFont m_hLargeGlowFont;
	vgui::HFont m_hDefaultFont;
	vgui::HFont m_hDefaultGlowFont;
	vgui::HFont m_hSmallFont;	
	vgui::HFont m_hSmallGlowFont;
	int m_iLastHeight;

protected:
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void Paint();

	int m_iNumLetters, m_iLastNumLetters;
	float m_fNextLetterTime;
	int m_iPlayMissionCompleteSequence;
	vgui::Label *m_pCompleteLabel;
	vgui::Label *m_pCompleteLabelBD;
	vgui::Label *m_pObjectiveLabel;
	vgui::Label *m_pObjectiveLabelBD;
	vgui::Label *m_pRewardLabel;
	vgui::Label *m_pRewardLabelBD;
	vgui::Label *m_pCompletorLabel;
	vgui::Label *m_pCompletorLabelBD;

	vgui::HFont m_font;
	vgui::HFont m_hExtraLargeFont;

	wchar_t m_wszCompleteLabelBuffer[ 128 ];

	// show a list of objectives
	CHandle<C_ASW_Objective> m_hObjectiveComplete;		// the objective we're currently highlighting as complete

	CUtlVector<ObjectiveUpdateMessage_t> m_PendingMessages;
};

#endif // _ASW_HUD_OBJECTIVE_UPDATE_H
