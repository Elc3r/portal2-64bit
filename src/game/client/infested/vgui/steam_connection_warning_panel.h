#ifndef _INCLUDED_STEAM_CONNECTION_WARNING_PANEL_H
#define _INCLUDED_STEAM_CONNECTION_WARNING_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/EditablePanel.h>

namespace vgui
{
	class CircularProgressBar;
	class Label;
};


class CSteam_Connection_Warning_Panel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CSteam_Connection_Warning_Panel, vgui::EditablePanel );
public:
	CSteam_Connection_Warning_Panel( vgui::Panel *parent );
	
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnTick();
	virtual void OnThink();

	virtual bool IsProportional() { return false; }

private:
	vgui::Label *m_pWarningLabel;
	vgui::CircularProgressBar *m_pSpinningCircle;
	vgui::Panel *m_pSteamWarningBackground;
};

#endif // _INCLUDED_STEAM_CONNECTION_WARNING_PANEL_H