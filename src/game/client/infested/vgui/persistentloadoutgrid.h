#ifndef _INCLUDED_PERSISTENT_LOADOUT_GRID_H
#define _INCLUDED_PERSISTENT_LOADOUT_GRID_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Panel.h>
#include "PersistentLoadoutPanel.h"

class PersistentLoadoutItemPanel;
class PersistentLoadoutPanel;
class CASWScriptCreatedItem;

#define PERSISTENT_LOADOUT_GRID_DELETE_SLOT_OFFSET -1


// shows one row of your backpack

class PersistentLoadoutGrid : public vgui::Panel, public IPersistentItemGrid
{
	DECLARE_CLASS_SIMPLE( PersistentLoadoutGrid, vgui::Panel );
public:
	PersistentLoadoutGrid( vgui::Panel *parent, const char *name, PersistentLoadoutPanel *pPersistentLoadoutPanel );
	virtual ~PersistentLoadoutGrid();

	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnThink();
	
	void SetNumSlots( int iNumSlots, int iNumSlotsPerRow, int iSlotOffset ) { m_iNumSlots = iNumSlots; m_iNumSlotsPerRow = iNumSlotsPerRow; m_iSlotOffset = iSlotOffset; }
	void SetBag( int iBag ) { m_iBag = iBag; }
	virtual PersistentLoadoutItemPanel *GetItemPanelUnderCursor();
	virtual bool FinishedDraggingItem( PersistentLoadoutItemPanel* pPanel );

	int GetNumItemPanels() { return m_pItemPanel.Count(); }
	PersistentLoadoutItemPanel* GetItemPanel( int i );

	// called every update with the currently dragged item
	virtual void OnUpdateDraggedItem( CASWScriptCreatedItem *pItem );

	void UpdateSlots();
	
	CUtlVector<PersistentLoadoutItemPanel*> m_pItemPanel;

	PersistentLoadoutPanel *m_pPersistentLoadoutPanel;
	
	CPanelAnimationVarAliasType( int, m_iBorder, "Border", "5", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iSpacing, "Spacing", "2", "proportional_int" );
	CPanelAnimationVarAliasType( bool, m_bSquareSlots, "SquareSlots", "0", "bool" );

	float m_flSlotScale;

private:
	int m_iNumSlots;
	int m_iNumSlotsPerRow;
	int m_iBag;
	int m_iSlotOffset;
};

#endif // _INCLUDED_PERSISTENT_LOADOUT_GRID_H
