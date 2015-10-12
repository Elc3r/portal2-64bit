#ifndef _INCLUDED_PERSISTENT_LOADOUT_PANEL_H
#define _INCLUDED_PERSISTENT_LOADOUT_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/EditablePanel.h>


#define PERSISTENT_LOADOUT_NUM_DICE 5
#define ASW_SUIT_UPGRADE_GRIDS 2

class SelectedMarineListPanel;
class PersistentLoadoutGrid;
class RosterEntryPanel;
class CItemDescriptionPanel;
class PersistentLoadoutItemPanel;
class BriefingPlayerList;
class SelectedMarineListPanel;
class ImageButton;
class SkillLoadoutPanel;
class ItemStoreGrid;
class CASW_Doll_Model_Panel;
class ClassIcon;
namespace vgui
{
	class PanelListPanel;
	class Label;
	class Button;
	class ImagePanel;
	class PropertySheet;
}

class IPersistentItemGrid
{
public:
	virtual PersistentLoadoutItemPanel *GetItemPanelUnderCursor() = 0;
	virtual bool FinishedDraggingItem( PersistentLoadoutItemPanel* pPanel ) = 0;
};

// Loadout tab in the briefing.  Shows your stash/loadout,etc

class PersistentLoadoutPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( PersistentLoadoutPanel, vgui::EditablePanel );
public:
	PersistentLoadoutPanel(vgui::Panel *parent, const char *name);
	virtual ~PersistentLoadoutPanel();

	virtual void SetVisible(bool state);

	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnTick();
	virtual void OnThink();
	virtual void OnCommand(const char* command);

	void InitBackpack();
	void StartedDraggingLoadoutPanel( PersistentLoadoutItemPanel* pPanel );
	void UpdateDraggingItems();
	void UpdateReadyButton();
	void ReadyButtonClicked();
	void PlayInventoryEffect( int iBag, int iSlot, int iEffect );

private:

	void UpdateStoreVisibility();
	void AutoReady( bool bReady );

	void WagerUpdate( void );
	void DiceRoll( bool bReal );

	// panels to group other panels, to easily move them all around at once while tweaking layouts
	vgui::Panel *m_pStashGroup;
	vgui::Panel *m_pLoadoutGroup;
	vgui::Panel *m_pStoreGroup;
	vgui::Panel *m_pGamblingGroup;
	vgui::Panel *m_pSkillsGroup;

	CItemDescriptionPanel *m_pItemDescriptionPanel;	
	CItemDescriptionPanel *m_pCompareItemDescriptionPanel;
	BriefingPlayerList *m_pBriefingPlayerList;
	//SelectedMarineListPanel *m_pSelectedMarineListPanel;
	
	vgui::Label *m_pStashLabel;
	CUtlVector<IPersistentItemGrid*> m_pInteractiveItemGrids;		// this is a list of all the PersistentLoadoutGrids in this panel, each will receive mouseover/dragging checks

	// loadout
	PersistentLoadoutGrid* m_pEquippedWeaponSlot[ ASW_EQUIPPED_SLOTS ];
	PersistentLoadoutGrid *m_pPersistentSuitUpgrades[ ASW_SUIT_UPGRADE_GRIDS ];
	CASW_Doll_Model_Panel *m_pDollModelPanel;
	vgui::Label *m_pMoneyLabel;
	vgui::ImagePanel *m_pMoneyImage;
	SkillLoadoutPanel *m_pSkillLoadoutPanel;
	vgui::Label *m_pSelectedSkillsLabel;
	vgui::Label *m_pPlayerNameLabel;
	vgui::Label *m_pMarineRankLabel;
	ClassIcon *m_pMarineClassIcon;
	vgui::Label *m_pHealthLabel;
	vgui::Label *m_pHealthNumberLabel;
	vgui::Label *m_pProtectionLabel;
	vgui::Label *m_pProtectionNumberLabel;

	// stash
	vgui::PropertySheet *m_pStashPropertySheet;
	vgui::PanelListPanel *m_pBackpackPanelList;
	PersistentLoadoutGrid *m_pPersistentBackpack;

	// store
	vgui::PanelListPanel *m_pStorePanelList;
	ItemStoreGrid *m_pPersistentStore;
	vgui::Label *m_pStoreLabel;
	
	// gambling
	vgui::Button *m_pRollButton;
	vgui::Button *m_pKeepButton;
	vgui::Button *m_pHold[ PERSISTENT_LOADOUT_NUM_DICE ];
	vgui::ImagePanel *m_pDiceImage[ PERSISTENT_LOADOUT_NUM_DICE ];
	bool m_bHold[ PERSISTENT_LOADOUT_NUM_DICE ];
	int m_iDiceValue[ PERSISTENT_LOADOUT_NUM_DICE ];
	vgui::Label *m_pArmorEarnLabel;
	vgui::Label *m_pWeaponEarnLabel;
	vgui::Label *m_pRandomEarnLabel;
	vgui::Label *m_pDiceValueLabel;
	vgui::ImagePanel *m_pGamblePointer;
	vgui::ImagePanel *m_pGambleAwardBar;
	int m_iWager;
	int m_iNumHeld;
	bool m_bRolled;
	int m_iDiceTotal;
	float m_flRollCompleteTime;

	vgui::Label *m_pBeltLabel;
	PersistentLoadoutItemPanel* m_pDraggingLoadoutPanel;
	PersistentLoadoutItemPanel* m_pDraggingItemDisplay;
	float m_flNextTimeToSpendMoney;
	float m_flAutoReadyTime;
	bool m_bAllPlayersReady;

	vgui::Label* m_pTitle;
	vgui::Button* m_pNextButton;
	vgui::ImagePanel *m_pCheckImage;
	vgui::Button* m_pBackButton;

	bool m_bSkipSkillPointsWarning;
};

PersistentLoadoutPanel* GetPersistentLoadoutPanel();

#endif // _INCLUDED_PERSISTENT_LOADOUT_PANEL_H
