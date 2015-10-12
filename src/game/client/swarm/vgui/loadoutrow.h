#ifndef _INCLUDED_LOADOUTROW_H
#define _INCLUDED_LOADOUTROW_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include "RosterPanel.h"
#include <vgui/IImage.h>
#include <vgui_controls/ImagePanel.h>
#include "asw_shareddefs.h"

class C_ASW_Player;
class vgui::Label;
class vgui::ImagePanel;
class CASW_Marine_Profile;
class C_ASW_Marine_Resource;

class LoadoutPanel;
class LoadoutImagePanel;

// this is a single row on the loadout screen part of briefing.

class LoadoutRow : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( LoadoutRow, vgui::Panel );
public:
	LoadoutRow(vgui::Panel *parent, const char *name);
	virtual ~LoadoutRow();

	virtual void OnMouseReleased(vgui::MouseCode code);
	virtual void OnCursorEntered();

	virtual void PerformLayout();
	virtual void OnThink();
	void SetMarineResource(C_ASW_Marine_Resource* pMarineResource);
	void UpdateEquipPanels();
	void UpdateMarineResource();
	void UpdatePlayerName();
	void ApplySchemeSettings(vgui::IScheme *pScheme);
	const char* GetTooltipSubText();
	void OnCommand(char const * command);
	bool IsPlayerRow();		// is this a row owned by the local player

	vgui::ImagePanel* m_MarineImagePanel;
	LoadoutImagePanel* m_WeaponsImagePanel[ASW_MAX_EQUIP_SLOTS];

	vgui::ImagePanel* m_pWoundedImage;
	vgui::ImagePanel* m_pPlusImage;
	bool m_bShowingWounded;
	float m_fPlusAlpha;

	vgui::Label* m_MarineNameLabel;
	vgui::Label* m_PlayerNameLabel;

	CHandle<C_ASW_Marine_Resource> m_hMarineResource;	
	LoadoutPanel* m_pLoadoutPanel;

	void SetPlayer(int iPlayerIndex);
	int m_iPlayerIndex;
	//void SetPlayer(C_ASW_Player *pPlayer);
	//C_ASW_Player *m_pPlayer;	// only valid for the first loadout row a player has

	int m_iWeaponsInSlotsEquipIndex[ASW_MAX_EQUIP_SLOTS];	// index into the equip array for our item

	Color m_LitColor;
	Color m_NormalColor;	
};

class LoadoutImagePanel : public vgui::ImagePanel
{
	DECLARE_CLASS_SIMPLE( LoadoutImagePanel, vgui::ImagePanel );

	LoadoutImagePanel(vgui::Panel *parent, const char *name, vgui::Panel* pClickTarget=NULL,
		int iIndex=-1, bool bRegular=true);
	virtual ~LoadoutImagePanel();
	void OnMouseReleased(vgui::MouseCode code);

	vgui::Panel* m_pClickTarget;
	int m_iIndex;
	bool m_bRegular;
	bool m_bSelected;
};

#endif // _INCLUDED_LOADOUTROW_H
