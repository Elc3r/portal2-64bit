#ifndef _INCLUDED_INVENTORY_ABILITY_PANEL_H
#define _INCLUDED_INVENTORY_ABILITY_PANEL_H

#include "InventoryItemPanel.h"
#include "asw_persistent_items.h"

namespace vgui
{
	class Label;
	class ImagePanel;
};

class CScriptCreatedItem;
class CASW_Model_Panel;

// This panel draws a single ability in the player's hotbar

class InventoryAbilityPanel : public InventoryItemPanel
{
	DECLARE_CLASS_SIMPLE( InventoryAbilityPanel, InventoryItemPanel );
public:
	InventoryAbilityPanel(vgui::Panel *parent, const char *name);
	virtual ~InventoryAbilityPanel();

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual bool MouseClick(int x, int y, bool bRightClick, bool bDown);
	virtual void UpdateColors( CASWScriptCreatedItem *pItem );
	virtual void UpdateIconsAndInfo( CASWScriptCreatedItem *pItem );
	virtual void UpdateKeyBindings();

	virtual void SetItemEntity( C_BaseEntity *pEntity );
	virtual C_BaseEntity* GetItemEntity() { return m_hEntity.Get(); }
	virtual void SetItem( CASWScriptCreatedItem *pItem, const char *pszIcon = NULL );

	void SetSuitUpgradeSlot( int iSuitSlot ) { m_iSuitUpgradeSlot = iSuitSlot; }
	void ResetBackgroundImagePanel();

	int m_iAbilityCost;
	vgui::IBorder *m_pAbility_Selected;
};

#endif // _INCLUDED_INVENTORY_ABILITY_PANEL_H
