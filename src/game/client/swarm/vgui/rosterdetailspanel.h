#ifndef _INCLUDED_ROSTERDETAILSPANEL_H
#define _INCLUDED_ROSTERDETAILSPANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui_controls/Label.h>
#include "WrappedLabel.h"

class C_ASW_Player;
class CASW_Marine_Profile;
class RosterSkillTreePanel;
class RosterSelectMarineButton;
class RosterBioPage;
class RosterMedalsPage;
class RosterHistoryPage;
class RosterBioPropertySheet;
class RosterMarineStatusPanel;
namespace vgui
{
	class ImagePanel;
};

// this panel shows details about the current marine, used in the roster of briefing

class RosterDetailsPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( RosterDetailsPanel, vgui::Panel );
public:
	RosterDetailsPanel(vgui::Panel *parent, const char *name);
	virtual ~RosterDetailsPanel();

	virtual void OnThink();							// called every frame before painting, but only if panel is visible
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	
	virtual void PerformLayout();
	void UpdateBigPicLabel();
	
	vgui::Label *m_MarineRankLabel;
	vgui::Label *m_MarineNameLabel;	
	RosterMarineStatusPanel *m_pMarineStatus;
	vgui::ImagePanel* m_MarineBigPic;
	RosterSelectMarineButton* m_pSelectMarineButton;
	RosterSkillTreePanel* m_pSkillsPanel;
	
	CASW_Marine_Profile *m_pCurrentProfile;
	CASW_Marine_Profile *m_pQueuedProfile;
	virtual void ShowMarineProfile(CASW_Marine_Profile *pProfile) { m_pQueuedProfile = pProfile; }

	// bio/medals/hitsory
	RosterBioPropertySheet *m_pBioPropertySheet;
	RosterBioPage *m_pRosterBioPage;
	RosterMedalsPage *m_pRosterMedalsPage;
	//RosterHistoryPage *m_pRosterHistoryPage;
	bool m_bShowingWounded;
};

#endif // _INCLUDED_ROSTERDETAILSPANEL_H
