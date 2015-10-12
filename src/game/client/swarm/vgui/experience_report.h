#ifndef _INCLUDED_EXPERIENCE_REPORT_H
#define _INCLUDED_EXPERIENCE_REPORT_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/EditablePanel.h>

class ExperienceBar;
class ExperienceStatLine;
class SkillAnimPanel;

// == MANAGED_CLASS_DECLARATIONS_START: Do not edit by hand ==
class vgui::Label;
class WeaponUnlockPanel;
class MedalArea;
// == MANAGED_CLASS_DECLARATIONS_END ==

#define ASW_EXPERIENCE_REPORT_MAX_PLAYERS 4
#define ASW_EXPERIENCE_REPORT_STAT_LINES 7

// shows experience earned breakdown, weapons unlocked, etc.

class CExperienceReport : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CExperienceReport, vgui::EditablePanel );
public:
	CExperienceReport(vgui::Panel *parent, const char *name);
	virtual ~CExperienceReport();

	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);	
	virtual void PerformLayout();
	virtual void OnThink();

	void Init();

	ExperienceBar *m_pExperienceBar[ ASW_EXPERIENCE_REPORT_MAX_PLAYERS ];
	ExperienceStatLine *m_pStatLine[ ASW_EXPERIENCE_REPORT_STAT_LINES ];
	SkillAnimPanel *m_pSkillAnim;
	
	// == MANAGED_MEMBER_POINTERS_START: Do not edit by hand ==
	vgui::Panel *m_pTitleBar;
	vgui::Label *m_pTitle;
	WeaponUnlockPanel *m_pWeaponUnlockPanel;
	vgui::Label *m_pMedalsTitle;
	MedalArea *m_pMedalArea;
	// == MANAGED_MEMBER_POINTERS_END ==

	int m_iPlayerLevel;
	const char* m_pszWeaponUnlockClass;
	float m_flOldBarMin;

	bool m_bDoneAnimating;
};

#endif // _INCLUDED_EXPERIENCE_REPORT_H
