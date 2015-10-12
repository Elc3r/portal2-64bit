#ifndef _INCLUDED_DEBRIEF_TEXT_PAGE_H
#define _INCLUDED_DEBRIEF_TEXT_PAGE_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui_controls/Label.h>

#define ASW_NUM_DEBRIEF_PARAS 3

class C_ASW_Debrief_Stats;

// shows debrief text after successfully completing a mission

class DebriefTextPage : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( DebriefTextPage, vgui::Panel );
public:
	DebriefTextPage(vgui::Panel *parent, const char *name);
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);	
	virtual void PerformLayout();
	virtual void OnThink();
	void UpdateStrings();
	void LayoutStrings();
	
	vgui::Label* m_pTitle;
	vgui::Label* m_pPara[ASW_NUM_DEBRIEF_PARAS];	
	CHandle<C_ASW_Debrief_Stats> m_hDebriefStats;
	float m_fNextStringUpdateTime;

	bool m_bMissionSuccess;
};

#endif // _INCLUDED_DEBRIEF_TEXT_PAGE_H
