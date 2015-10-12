#ifndef _INCLUDED_LOADOUT_DETAILS_PANEL_H
#define _INCLUDED_LOADOUT_DETAILS_PANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include "asw_model_panel.h"

namespace vgui {
	class Label;
	class ImagePanel;
};
class ImageButton;

// shows details on a particular piece of equipment on the loadout screen during briefing

class CLoadoutWeaponDetailLabel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CLoadoutWeaponDetailLabel, vgui::Panel );
public:
	CLoadoutWeaponDetailLabel(vgui::Panel *pParent, const char *szPanelName );

	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void Paint();

	void SetDetails( const wchar *pwchName, float flCurrent, const wchar *pwchValue, bool bHighlightText = false );
	float GetValue( void ) { return m_flCurrentPercent; }

	CPanelAnimationVarAliasType( int, m_nDetailBarFG, "DetailBarFG", "vgui/swarm/hud/WeaponDetailBar", "textureid" );

	vgui::Label *m_pTitleLabel;
	vgui::Label *m_pNumberLabel;
	vgui::Label *m_pDetailsLabel;

	float m_flCurrentPercent;
};

class LoadoutDetailsPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( LoadoutDetailsPanel, vgui::Panel );
public:
	LoadoutDetailsPanel(Panel *parent, const char *name);
	virtual ~LoadoutDetailsPanel();

	virtual void OnThink();	
	virtual int	GetPanelWidth();
	virtual int GetPanelHeight();
	virtual int GetPanelPadding();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	void ShowWeaponInfo(bool bRegular, int iEquipIndex);
	void SlideOutPanel();
	void SlideInPanel();
	void UpdateText();
	virtual void OnCommand( char const *cmd );

	// current item we're showing
	bool m_bRegular;
	bool m_bShowDetails;
	int m_iEquipIndex;

	// queued item to show
	bool m_bQueued;
	bool m_bQueuedRegular;
	int m_iQueuedEquipIndex;

	// first label is name of the weapon, second is ammo type, third and fourth are actual description
	vgui::Label* m_pDescription[4];	
	vgui::ImagePanel* m_pWeaponImage;
	CASW_Model_Panel *m_pItemModelPanel;
	CUtlVector<CLoadoutWeaponDetailLabel*> m_WeaponDetail;
	ImageButton* m_pCloseButton;
	bool m_bSetAlpha;
};

#endif // _INCLUDED_LOADOUT_DETAILS_PANEL_H
