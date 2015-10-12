#ifndef _INCLUDED_MAP_GENERATION_PROGRESS_BAR_H
#define _INCLUDED_MAP_GENERATION_PROGRESS_BAR_H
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

class MapGenerationProgressBar : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( MapGenerationProgressBar, vgui::Panel );
public:
	MapGenerationProgressBar(vgui::Panel *parent, const char *name);
	
	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

private:
	void UpdateMapGenerationStatus();
	vgui::Label *m_pStatusLabel;
	vgui::ProgressBar *m_pProgressBar[ASW_MAX_READY_PLAYERS];
	vgui::Label *m_pProgressLabel[ASW_MAX_READY_PLAYERS];
};

#endif // _INCLUDED_MAP_GENERATION_PROGRESS_BAR_H