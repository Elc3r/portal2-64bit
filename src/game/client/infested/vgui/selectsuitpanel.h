#ifndef _INCLUDED_SELECTSUITPANEL_H
#define _INCLUDED_SELECTSUITPANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/EditablePanel.h>
#include "asw_marine_profile.h"

namespace vgui
{
	class Button;
};
class CASW_Portrait_Model_Panel;

// this allows you to select your suit

class SelectSuitPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( SelectSuitPanel, vgui::EditablePanel );
public:
	SelectSuitPanel( vgui::Panel *parent, const char *name );
	virtual ~SelectSuitPanel();

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnCommand( const char *command );

	vgui::Button* GetFirstAvailableSuitButton();

private:	
	vgui::Label* m_pTitle;
	CASW_Portrait_Model_Panel *m_pFaceModelPanel;
	vgui::Button* m_pSelectSuitButton[NUM_MARINE_CLASSES];
	vgui::Button* m_pCancelSuitButton[NUM_MARINE_CLASSES];
	vgui::ImagePanel* m_pSuitImage[NUM_MARINE_CLASSES];
	vgui::Panel* m_pSuitAlreadySelectedPanel[NUM_MARINE_CLASSES];
	//vgui::Panel* m_pSuitBackgroundPanel[NUM_MARINE_CLASSES];
	vgui::Label* m_pPlayerLabel[NUM_MARINE_CLASSES];
	vgui::Label* m_pGreySuitLabel[NUM_MARINE_CLASSES];
	vgui::Button* m_pNextButton;

	vgui::Panel *m_pLocationBackground;
	vgui::Label *m_pLocationNameLabel;
	vgui::Label *m_pLocationDescriptionLabel;
};

#endif // _INCLUDED_SELECTSUITPANEL_H
