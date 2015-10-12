#ifndef _INCLUDED_ASW_HUD_INVENTORY_MODE
#define _INCLUDED_ASW_HUD_INVENTORY_MODE
#ifdef _WIN32
#pragma once
#endif

#include "asw_hudelement.h"
#include <vgui_controls/Panel.h>
#include "WorldItemPanel.h"

class CItemDescriptionPanel;
class CAbilityDescriptionPanel;
class BeltPanel;
class EquippedPanel;
class SuitInventoryPanel;
class SuitAbilityInventoryPanel;
class InventoryItemPanel;
class C_ASW_Weapon;
class C_ASW_Ammo;

// handles inventory mode displays and interactions (dragging items to backpack, etc.)
class CASWHudInventoryMode : public CASW_HudElement, public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASWHudInventoryMode, vgui::Panel );

public:
	CASWHudInventoryMode( const char *pElementName );
	virtual ~CASWHudInventoryMode();

	virtual void Init( void );
	virtual void VidInit( void );
	virtual void Reset( void );

	virtual void OnThink();	
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout();

	virtual void Paint();
	virtual bool ShouldDraw();

	EquippedPanel*					GetEquippedPanel() { return m_pEquippedPanel; }
	BeltPanel*						GetBeltPanel() { return m_pBeltPanel; }
	SuitAbilityInventoryPanel*		GetAbilityPanel() { return m_pSuitAbilityPanel; }

	void StartedDraggingWorldItem( WorldItemPanel *pItemPanel );
	void StartedDraggingInventoryItem( InventoryItemPanel *pItemPanel );
	void UpdateDraggingItems();
	void FinishedDraggingItem( int mx, int my );
	void DraggedItemToWorld( InventoryItemPanel* pDraggingPanel );

	void UpdateWorldItemPanels();
	void UpdateWorldItemPanelUnderCursor();
	void UpdateInventoryPanelUnderCursor();
	bool IsCursorOverEquippedInventoryPanel();
	C_BaseEntity* GetWorldItem( void );		// returns the item under the cursor
	bool AutoTakeWorldItem( C_BaseEntity *pWorldItem = NULL );		// puts the item under the cursor in the first available free slot
	bool AutoTakeAmmoPickup( C_ASW_Ammo* pAmmo );
	bool AutoUseInventoryItem( C_ASW_Weapon *pWeapon );		// equips or offhand activates the weapon
	
	bool GetScreenSpaceBounds( C_BaseEntity *pEnt, int iPadding, Vector &topLeft, Vector &bottomRight );

	//typedef vgui::DHANDLE< WorldItemPanel > WorldItemPanelHandle_t;
	//CUtlVector<WorldItemPanelHandle_t> m_WorldItemPanel;
	CUtlVector<WorldItemPanel*> m_WorldItemPanel;

	WorldItemPanel* m_pCursorPanel;		// the world item panel our cursor is over
	CItemDescriptionPanel *m_pItemDescriptionPanel;
	CItemDescriptionPanel *m_pCompareItemDescriptionPanel;
	CAbilityDescriptionPanel *m_pAbilityDescriptionPanel;
	BeltPanel* m_pBeltPanel;
	EquippedPanel* m_pEquippedPanel;
	SuitInventoryPanel			*m_pSuitInventoryPanel;
	SuitAbilityInventoryPanel	*m_pSuitAbilityPanel;
	InventoryItemPanel* m_pDraggingItemDisplay;

	EHANDLE m_hMouseOverWorldItem;

	// currently dragging from:
	EHANDLE m_hDraggingWorldItem;
	InventoryItemPanel* m_pDraggingFromInventoryPanel;
	InventoryItemPanel* m_pInventoryPanelUnderCursor;

	CPanelAnimationVar( vgui::HFont, m_hNotifyFont, "NotifyFont", "DefaultLarge" );
};

#endif // _INCLUDED_ASW_HUD_INVENTORY_MODE