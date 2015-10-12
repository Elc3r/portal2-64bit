#ifndef _INCLUDED_PERSISTENT_MARINE_LIST_DIALOG_H
#define _INCLUDED_PERSISTENT_MARINE_LIST_DIALOG_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include "vgui_controls/Frame.h"

namespace vgui
{
	class ImagePanel;
	class Label;
	class Button;
};
class MarineProfileCard;
class ImageButton;

#define NUM_PERSISTENT_PROFILE_CARDS 6

// This panel is shown on the main menu and allows the player to create and select persistent marines before entering into a game

class PersistentMarineListDialog : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( PersistentMarineListDialog, vgui::Frame );
public:
	PersistentMarineListDialog( vgui::Panel *parent, const char *name );
	virtual ~PersistentMarineListDialog();

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnCommand( const char *command );
	virtual void OnMarineCardClicked( int iPanelNum );

private:
	MarineProfileCard *m_pProfileCard[NUM_PERSISTENT_PROFILE_CARDS];
	vgui::Panel *m_pDarkeningPanel[NUM_PERSISTENT_PROFILE_CARDS];
	ImageButton *m_pCreateMarineButton;
	ImageButton *m_pCancelButton;
	ImageButton *m_pOkayButton;

	int m_iPreviouslySelectedMarine;
	bool m_bMadeModal;
};

#endif // _INCLUDED_PERSISTENT_MARINE_LIST_DIALOG_H