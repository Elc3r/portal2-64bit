#ifndef _INCLUDED_PERSISTENT_RECRUITS_DIALOG_H
#define _INCLUDED_PERSISTENT_RECRUITS_DIALOG_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include "vgui_controls/Frame.h"

namespace vgui
{
	class ImagePanel;
	class Label;
	class PanelListPanel;
};
class MarineProfileCard;
class ImageButton;

// This panel is shown on the main menu and allows the player to create and select persistent marines before entering into a game

class PersistentRecruitsDialog : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( PersistentRecruitsDialog, vgui::Frame );
public:
	PersistentRecruitsDialog( vgui::Panel *parent, const char *name );
	virtual ~PersistentRecruitsDialog();

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnCommand( const char *command );
	virtual void OnRecruitCardClicked( int iPanelNum );
	virtual void PopulateRecruitListPanel();

	int m_iSelectedRecruit;

private:
	vgui::PanelListPanel *m_pRecruitListPanel;
	ImageButton *m_pCancelButton;
	ImageButton *m_pOkayButton;	
};

#endif // _INCLUDED_PERSISTENT_RECRUITS_DIALOG_H