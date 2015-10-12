#ifndef _INCLUDED_PERSISTENT_LOADOUT_ITEM_PANEL_H
#define _INCLUDED_PERSISTENT_LOADOUT_ITEM_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "InventoryItemPanel.h"

class PersistentLoadoutPanel;
class PersistentLoadoutGrid;

// Shows an icon and numbers for a particular item in your persistent inventory
// Used in the loadout tab of briefing

class PersistentLoadoutItemPanel : public InventoryItemPanel
{
	DECLARE_CLASS_SIMPLE( PersistentLoadoutItemPanel, InventoryItemPanel );
public:
	PersistentLoadoutItemPanel(vgui::Panel *parent, const char *name);
	virtual ~PersistentLoadoutItemPanel();

	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual bool MouseClick(int x, int y, bool bRightClick, bool bDown);
	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void FlashNewItem();
	virtual void HighlightAsDragTarget( bool bHighlight );

	void SetBackendPosition( uint32 iBackendPosition ) { m_iBackendPosition = iBackendPosition; }

	float m_flNextBlink;

	PersistentLoadoutPanel *m_pPersistentLoadoutPanel;
	bool m_bStoreItem;
	uint32 m_iBackendPosition;
};

//-----------------------------------------------------------------------------
//	PersistentItemHighlight
// 
//	creates a highlight pulse over the panel of a persistent item
//
//-----------------------------------------------------------------------------
class PersistentItemHighlight : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( PersistentItemHighlight, vgui::Label );
public:
	PersistentItemHighlight( vgui::Panel* pItemPanel );

	void	Initialize();
	void	OnThink();

private:
	vgui::ImagePanel	*m_pOverlayLabel;
	vgui::Panel			*m_pItemPanel;

	float				m_fStartTime;
	float				m_fScale;
	bool				m_bStarted;

};

#endif // _INCLUDED_PERSISTENT_LOADOUT_ITEM_PANEL_H
