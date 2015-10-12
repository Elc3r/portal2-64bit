#ifndef _INCLUDED_FULL_SQUAD_DIALOG_H
#define _INCLUDED_FULL_SQUAD_DIALOG_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui_controls/Label.h>

class ImageButton;
class BriefingTooltip;
class BriefingStartButton;

// this dialog warns the player that he's about to start a mission without taking a full squad of marines

class FullSquadDialog : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( FullSquadDialog, vgui::Panel );
public:
	FullSquadDialog(vgui::Panel *parent, BriefingStartButton* pStartButton, const char *name, const char *message,
		const char *oktext, const char *canceltext);
	virtual ~FullSquadDialog();

	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void PerformLayout();
	virtual void OnCommand(const char *command);
	
	vgui::Panel *m_pMessageBox;
	vgui::Label *m_pMessage;
	BriefingStartButton *m_pStartButton;
	ImageButton* m_pOkayButton;
	ImageButton* m_pCancelButton;
};

#endif // _INCLUDED_FULL_SQUAD_DIALOG_H
