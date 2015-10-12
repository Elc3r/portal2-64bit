#ifndef _INCLUDED_SUITINVENTORYPANEL_H
#define _INCLUDED_SUITINVENTORYPANEL_H

#include <vgui_controls/Panel.h>
#include <vgui/ISurface.h>
#include "BeltPanel.h"

namespace vgui
{
	class Label;
	class ImagePanel;
};

// This panel shows all the items in your persistent inventory for the current marine

class SuitInventoryPanel : public BeltPanel
{
	DECLARE_CLASS_SIMPLE( SuitInventoryPanel, BeltPanel );
public:
	SuitInventoryPanel(vgui::Panel *parent, const char *name);

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	
	virtual bool FinishedDraggingWorldItem( C_BaseEntity *pEntity );
	virtual bool FinishedDraggingInventoryItem( InventoryItemPanel *pItemPanel );
	virtual bool DraggedItemToWorld( InventoryItemPanel *pItemPanel );
	virtual int GetStartInventorySlot() { return GetStartInventorySuitUpgradeSlot(); }
	virtual int GetEndInventorySlot() { return GetEndInventorySuitUpgradeSlot(); }
	
	void LayoutItemPanels( void );

	bool m_bInventoryOpen;
	bool m_bLayoutInitialized;

private:
	virtual void UpdateItems();

	vgui::HFont m_fontLargeFloatingText;
};

#endif // _INCLUDED_SUITINVENTORYPANEL_H