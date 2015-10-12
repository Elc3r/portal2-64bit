#ifndef _INCLUDED_SUITABILITYINVENTORYPANEL_H
#define _INCLUDED_SUITABILITYINVENTORYPANEL_H

#include <vgui_controls/Panel.h>
#include <vgui/ISurface.h>
#include "BeltPanel.h"

namespace vgui
{
	class Label;
	class ImagePanel;
};

// This panel shows all the items in your persistent inventory for the current marine

class SuitAbilityInventoryPanel : public BeltPanel
{
	DECLARE_CLASS_SIMPLE( SuitAbilityInventoryPanel, BeltPanel );
public:
	SuitAbilityInventoryPanel(vgui::Panel *parent, const char *name);

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	
	virtual bool FinishedDraggingWorldItem( C_BaseEntity *pEntity );
	virtual bool FinishedDraggingInventoryItem( InventoryItemPanel *pItemPanel );
	virtual bool DraggedItemToWorld( InventoryItemPanel *pItemPanel );
	virtual int GetStartInventorySlot() { return GetStartAbilitySlot(); }
	virtual int GetEndInventorySlot() { return GetEndAbilitySlot(); }
	
	virtual void UpdateInventoryAnimations( void );

	void LayoutItemPanels( void );

	bool m_bInventoryOpen;
	bool m_bLayoutInitialized;

private:
	virtual void UpdateItems();

/*
	vgui::ProgressBar *m_pSuitPowerBar;
	vgui::ProgressBar *m_pSuitPowerBarBG;
	vgui::ProgressBar *m_pSuitPowerChargingBar;
	vgui::HFont m_fontLargeFloatingText;
	*/
};

#endif // _INCLUDED_SUITABILITYINVENTORYPANEL_H