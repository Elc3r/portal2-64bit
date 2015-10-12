#ifndef _INCLUDED_EXPERIENCE_BAR_H
#define _INCLUDED_EXPERIENCE_BAR_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/EditablePanel.h>

namespace vgui
{
	class Label;
	class ImagePanel;
};
class StatsBar;
class C_ASW_Player;

// this class shows the player's name, level and experience
// also handles animating the experience bar at the end of a mission

class ExperienceBar : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( ExperienceBar, vgui::EditablePanel );
public:
	ExperienceBar( vgui::Panel *parent, const char *name );
	
	virtual void OnTick();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	void InitFor( C_ASW_Player *pPlayer );
	void UpdateLevelLabel();

	CHandle<C_ASW_Player> m_hPlayer;

	vgui::Label* m_pPlayerNameLabel;
	vgui::Label* m_pPlayerLevelLabel;
	vgui::ImagePanel* m_pLevelIcon;
	StatsBar* m_pExperienceBar;
	vgui::Label* m_pExperienceCounter;
	vgui::Label* m_pLevelUpLabel;

	float m_flOldBarMin;
	int m_iPlayerLevel;
	int m_nOldPlayerXP;
};

class ExperienceBarSmall : public ExperienceBar
{
	DECLARE_CLASS_SIMPLE( ExperienceBarSmall, ExperienceBar );
public:
	ExperienceBarSmall( vgui::Panel *parent, const char *name );

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
};

#endif // _INCLUDED_EXPERIENCE_BAR_H