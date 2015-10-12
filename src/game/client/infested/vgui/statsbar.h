#ifndef _INCLUDED_STATSBAR_H
#define _INCLUDED_STATSBAR_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>

namespace vgui
{
	class Label;
};

// this class shows a number over a bar
//   both number and bar tick up from zero at the specified rate

class StatsBar : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( StatsBar, vgui::Panel );
public:
	StatsBar(vgui::Panel *parent, const char *name);
	
	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void Init(float fCurrent, float fTarget, float fIncreaseRate, float fBarMax, bool bDisplayInteger, bool bDisplayPercentage);
	virtual void SetStartCountingTime(float fTime) { m_fStartTime = fTime; }
	void SetColors(Color text, Color bar, Color background);
	
	vgui::Label *m_pLabel;
	vgui::Panel *m_pBar;
	CSoundPatch		*m_pLoopingSound;

	float m_fTarget;
	float m_fCurrent;
	float m_fIncreaseRate;
	float m_fBarMax;
	bool m_bDisplayInteger;
	bool m_bDisplayPercentage;
	bool m_bDisplayTime;
	
	bool m_bInit;
	float m_fStartTime;

	// colors
	Color m_TextColor;
	Color m_BarColor;
	Color m_BackgroundColor;
};

#endif // _INCLUDED_STATSBAR_H