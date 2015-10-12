#ifndef _INCLUDED_BRIEFING_OPTIONS_PANEL_H
#define _INCLUDED_BRIEFING_OPTIONS_PANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui_controls/Label.h>

class ImageButton;

#define ASW_NUM_GAME_STYLES 4

// this panel is used in the briefing to offer some difficulty/special mode options

class BriefingOptionsPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( BriefingOptionsPanel, vgui::Panel );
public:
	BriefingOptionsPanel(vgui::Panel *parent, const char *name);
	virtual ~BriefingOptionsPanel();

	virtual void OnThink();							// called every frame before painting, but only if panel is visible
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);	
	virtual void PerformLayout();
	virtual void OnCommand(const char* command);

	void CheckTooltip();
	void SetTooltip(vgui::Panel *pPanel, const char* pText, const char *pSubText);
	
	ImageButton* m_pDifficultyUpButton;
	ImageButton* m_pDifficultyDownButton;
	vgui::Label* m_pDifficultyLabel;
	vgui::Label* m_pSkillLevelLabel;
	vgui::Label* m_pSkillDescriptionLabel;

	vgui::Label* m_pStyleLabel;
	ImageButton* m_pGameStyle[ASW_NUM_GAME_STYLES];
	ImageButton* m_pReviveButton;

	int m_iLastSkillLevel;
};

#endif // _INCLUDED_BRIEFING_OPTIONS_PANEL_H
