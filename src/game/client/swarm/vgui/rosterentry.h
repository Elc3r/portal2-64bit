#ifndef ROSTERENTRYPANEL_H
#define ROSTERENTRYPANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include "RosterPanel.h"
#include <vgui/IImage.h>

class C_ASW_Player;
class CASW_Marine_Profile;

namespace vgui
{
	class Label;
	class ImagePanel;
};

class RosterDetailsPanel;

// this panel is a particular marine portrait + name combo shown in the roster list
// can be clicked to view the marine's details, double clicked to select the marine, etc.

class RosterEntryPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( RosterEntryPanel, vgui::Panel );
public:
	RosterEntryPanel(vgui::Panel *parent, const char *name);
	virtual ~RosterEntryPanel();
	virtual void MarkForDeletion();

	virtual void OnMouseReleased(vgui::MouseCode code);
	virtual void OnMouseDoublePressed(vgui::MouseCode code);
	virtual void OnCursorEntered();
	virtual void PerformLayout();
	void InitFor(CASW_Marine_Profile* profile);
	virtual void OnThink();
	virtual void Paint();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	vgui::Label* m_MarineNameLabel;
	vgui::ImagePanel* m_MarineImagePanel;
	vgui::ImagePanel* m_pWoundedImage;
	vgui::ImagePanel* m_pReservedImage;
	vgui::ImagePanel* m_pPlusImage;
	float m_fPlusAlpha;
	RosterPanel* m_RosterPanel;

	void SetRosterDetailsPanel(RosterDetailsPanel* pPanel) { m_RosterDetailsPanel = pPanel; }
	RosterDetailsPanel* m_RosterDetailsPanel;

	bool m_bImageSet, m_bTextSet;
	float m_fSlideIn;
	int m_LastWide;
	int m_Index;
	vgui::HTexture m_TextureID;
	char		*_filename;
	CASW_Marine_Profile* m_Profile;

	float m_fNextPlaySoundTime;
	float m_fPlayViewSoundTime;

	bool m_bShowingWounded;	// true if the wounded image is showing wounding, false if it's showing fully dead marine
};

#endif // ROSTERENTRYPANEL_H
