#ifndef _INCLUDED_BELTPANEL_H
#define _INCLUDED_BELTPANEL_H

#include <vgui_controls/Panel.h>

namespace vgui
{
	class Label;
	class ImagePanel;
};

class CScriptCreatedItem;
class InventoryItemPanel;

// these are now defined in shareddefs
//#define ASW_BELT_SLOTS 8
//#define ASW_BELT_SLOTS_PER_ROW 4

// This panel shows all the items in your persistent inventory for the current marine

class BeltPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( BeltPanel, vgui::Panel );
public:
	BeltPanel(vgui::Panel *parent, const char *name);

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	
	virtual bool FinishedDraggingWorldItem( C_BaseEntity *pEntity );
	virtual bool FinishedDraggingInventoryItem( InventoryItemPanel *pItemPanel );
	virtual bool DraggedItemToWorld( InventoryItemPanel *pItemPanel );
	virtual int GetStartInventorySlot() { return GetStartInventoryBeltSlot(); }
	virtual int GetEndInventorySlot() { return GetEndInventoryBeltSlot(); }

	virtual void UpdateInventoryAnimations( void );

	virtual InventoryItemPanel* GetInventoryPanelUnderCursor();

	void PickedUpNewItem( int iChosenSlot );
	void GetNewItemHudPos( int &x, int &y );

protected:
	virtual void UpdateItems();

	CUtlVector< InventoryItemPanel* > m_ItemPanels;
	bool m_bInventoryMode;
	int m_nItemPickupSlot;
	int m_nLastItemPickupSlot;
	float m_flItemPickupTime;
	float m_flInventoryOpenTime;
	bool m_bLayoutInitialized;

	CPanelAnimationVarAliasType( int, m_iBorder, "Border", "5", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iPadding, "Padding", "3", "proportional_int" );
};

#endif // _INCLUDED_BELTPANEL_H