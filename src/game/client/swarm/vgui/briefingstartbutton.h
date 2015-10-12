#ifndef BRIEFINGSTARTBUTTON_H
#define BRIEFINGSTARTBUTTON_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Label.h>
#include "ImageButton.h"

namespace vgui
{
class IScheme;
}


// a checkbox inside ready button to better communicate ready status
class ReadyCheckBox : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( ReadyCheckBox, vgui::Panel );
public:
	ReadyCheckBox( vgui::Panel *parent, const char *panelname );
	virtual ~ReadyCheckBox();
	virtual void PerformLayout();
	virtual void OnThink();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	vgui::ImagePanel *m_pCheckImage;
	bool m_bReady;
};

// This panel is the button in the top right corner of the briefing and debrief.
//  It has a bunch of different functionality depending on if you're in the briefing/debrief, single mission/campaign,
//  leader/not leader, tutorial/not tutorial.  It gets pretty confusing and should probably be split up.

class BriefingStartButton : public ImageButton
{
	DECLARE_CLASS_SIMPLE( BriefingStartButton, ImageButton );
public:
	BriefingStartButton(vgui::Panel *parent, const char *panelName, const char *text);
	BriefingStartButton(vgui::Panel *parent, const char *panelName, const wchar_t *wszText);
	virtual ~BriefingStartButton();
	virtual void OnMouseReleased(vgui::MouseCode code);
	void OnThink();
	void ApplySchemeSettings(vgui::IScheme *pScheme);

	virtual void OnScreenSizeChanged(int iOldWide, int iOldTall);
	virtual void PerformLayout();
	virtual void OnCommand(char const* command);

	virtual void SetCustomCommand( const char *pchCommand = NULL, const char *pchText = NULL );
	
	bool m_bCanStart;

	enum StartButtonText_t
	{
		ST_SPECTATE = -1,
		ST_READY = 0,
		ST_START,
		ST_CONTINUE,
		ST_RESTART,
		ST_FINISH
	};

	virtual void SetTextNum( StartButtonText_t text );
	StartButtonText_t m_iTextNum;

	// checks for warning and showing dialogue about having too few marines selected
	void ButtonClicked();
	bool DoFullSquadWarning();
	bool m_bSkipFullSquadWarning;	// if true, we won't do any warnings if the players have picked less than 4 marines
	bool DoSkillPointsWarning();
	bool m_bSkipSkillPointsWarning;
	ReadyCheckBox *m_pReadyCheckBox;

private:
	char m_szCustomCommand[ 256 ];
};

#endif // BRIEFINGSTARTBUTTON_H