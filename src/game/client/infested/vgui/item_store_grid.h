#ifndef _INCLUDED_ITEM_STORE_GRID_H
#define _INCLUDED_ITEM_STORE_GRID_H
#ifdef _WIN32
#pragma once
#endif

#include "InventoryItemPanel.h"
#include "PersistentLoadoutPanel.h"

class PersistentLoadoutItemPanel;
class PersistentLoadoutPanel;

// shows the items available in the store

class ItemStoreGrid : public vgui::Panel, public IPersistentItemGrid
{
	DECLARE_CLASS_SIMPLE( ItemStoreGrid, vgui::Panel );
public:
	ItemStoreGrid( vgui::Panel *parent, const char *name, PersistentLoadoutPanel *pPersistentLoadoutPanel );
	virtual ~ItemStoreGrid();

	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnThink();
	
	void SetNumSlots( int iNumSlots, int iNumSlotsPerRow ) { m_iNumSlots = iNumSlots; m_iNumSlotsPerRow = iNumSlotsPerRow; }
	virtual PersistentLoadoutItemPanel *GetItemPanelUnderCursor();
	virtual bool FinishedDraggingItem( PersistentLoadoutItemPanel* pPanel );

	int GetNumItemPanels() { return m_pItemPanel.Count(); }
	PersistentLoadoutItemPanel* GetItemPanel( int i );

	void UpdateSlots();
	
	CUtlVector<PersistentLoadoutItemPanel*> m_pItemPanel;

	PersistentLoadoutPanel *m_pPersistentLoadoutPanel;
	
	CPanelAnimationVarAliasType( int, m_iBorder, "Border", "5", "proportional_int" );

	CUtlVector<uint64> m_SoldItems;

private:
	int m_iNumSlots;
	int m_iNumSlotsPerRow;	
};

ItemStoreGrid* ASWItemStoreGrid();

#endif // _INCLUDED_ITEM_STORE_GRID_H
