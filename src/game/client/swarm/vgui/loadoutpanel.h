#ifndef _INCLUDED_LOADOUTPANEL_H
#define _INCLUDED_LOADOUTPANEL_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/VGUI.h>
#include <vgui_controls/Panel.h>
#include <vgui_controls/Label.h>
#include "vgui_controls\PanelListPanel.h"
#include "WrappedLabel.h"

class C_ASW_Player;
class C_ASW_Marine_Resource;
class LoadoutImagePanel;
class LoadoutCancelButton;
class LoadoutDetailsPanel;
class CASW_EquipItem;

namespace vgui
{
	class ImagePanel;
};

// this shows a single piece of equipment on the loadout screen during briefing

class LoadoutPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( LoadoutPanel, vgui::Panel );
public:
	LoadoutPanel(vgui::Panel *parent, const char *name);
	virtual ~LoadoutPanel();

	virtual void OnThink();							// called every frame before painting, but only if panel is visible
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	virtual void PerformLayout();
	void PopulateMyList();
	void PopulateOtherList();
	void PopulateEquipmentLists();
	void UpdateLoadoutPanelImages();
	void SlideOutEquipPanel();
	void CheckMouseOverEquipmentList();
	void RepositionLists();
	void FinishedSelectQueue();

	// called when the player switch tabs away from loadout page
	void OnLeftLoadoutPage();

	void EquipClicked(vgui::MouseCode code, LoadoutImagePanel* pEquipPanel);

	// for lighting up the currently selected piece of equipment
	void HighlightEquip(LoadoutImagePanel* pPanel);
	// causes the equipment list to pop up for selecting something
	void SelectingEquip(int slot, C_ASW_Marine_Resource* pMarineResource);
	// highlights things in the list according to whether you're allowed it or not
	bool IsAllowedEquip( int nInventorySlot, int i );
	bool IsWeaponUnlocked( CASW_EquipItem *pItem );

	// pop up the detailed weapon info panel
	void ShowWeaponInfo(bool bRegular, int iEquipIndex);

	const char* GetListTooltipText(bool bRegular, int iIndex);

	void ReturnJoypadCursorToLoadoutRow();
	float m_fLastMouseCheckTime;
	
	vgui::PanelListPanel *m_pMyLoadoutPanel;
	vgui::PanelListPanel *m_pOtherLoadoutPanel;
	vgui::Label *m_pSelectLabel;
	vgui::Label *m_pMyNameLabel;

	vgui::PanelListPanel *m_pRegularList;
	vgui::PanelListPanel *m_pExtraList;
	LoadoutCancelButton* m_pCancelButton;
	float m_fLastRegularListValue;
	float m_fLastExtraListValue;
	
	CHandle<C_ASW_Marine_Resource> m_hSelectingMarineResource;
	int m_iSelectingSlot;

	CHandle<C_ASW_Marine_Resource> m_hQueuedMarineResource;
	int m_iQueuedSlot;

	LoadoutImagePanel* m_pCurrentlySelectingPanel;
	Color m_EquipBackgroundNormalColor;
	Color m_EquipBackgroundLitColor;
	Color m_EquipNormalColor;
	Color m_EquipRestrictedColor, m_EquipRestrictedFillColor;

	int m_iNumMyRows;
	int m_iNumOtherRows;

	vgui::Label *m_pNoMarinesSelectedLabel;

	LoadoutDetailsPanel* m_pDetailsPanel;
};


#endif // _INCLUDED_LOADOUTPANEL_H
