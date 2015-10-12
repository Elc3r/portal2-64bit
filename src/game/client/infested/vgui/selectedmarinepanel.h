#ifndef SELECTEDMARINEPANEL_H
#define SELECTEDMARINEPANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/EditablePanel.h>
#include <vgui/IImage.h>

class C_ASW_Player;
class CASW_Marine_Profile;
class ClassIcon;
class CASW_Portrait_Model_Panel;
class C_ASW_Marine_Resource;

namespace vgui
{
	class Label;
	class ImagePanel;
};

// shows an image of a marine in an icon
	// used on the right to show selected marines
	// double clicking the icon will deselect the marine
class SelectedMarinePanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( SelectedMarinePanel, vgui::EditablePanel );
public:
	SelectedMarinePanel(vgui::Panel *parent, const char *name);
	virtual ~SelectedMarinePanel();

	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	void InitFor( CASW_Marine_Profile* profile );		// sets image up for this profile	
	virtual void UpdateReadyCheck( C_ASW_Marine_Resource *pMR );

	vgui::Label* m_MarineNameLabel;
	vgui::Label* m_pRankLabel;
	vgui::Label* m_pClassLabel;
	vgui::Label* m_pMoneyLabel;
	ClassIcon *m_pClassIcon;

	vgui::ImagePanel *m_pCheckImage;
	CASW_Portrait_Model_Panel *m_pFaceModelPanel;
	vgui::ImagePanel* m_pPlusImage;
	float m_fPlusAlpha;
	
	CASW_Marine_Profile* m_Profile;
};

#endif // SELECTEDMARINEPANEL_H
