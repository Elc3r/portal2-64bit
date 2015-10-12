#ifndef _INCLUDED_INVENTORY_ITEM_PANEL_H
#define _INCLUDED_INVENTORY_ITEM_PANEL_H

#include "asw_vgui_ingame_panel.h"
#include <vgui_controls/Panel.h>
#include <vgui_controls/ImagePanel.h>
#include "asw_persistent_items.h"

namespace vgui
{
	class Label;
	class ImagePanel;
};

class CScriptCreatedItem;
class CASW_Model_Panel;

// This panel draws a single item in the marine's inventory

class InventoryItemPanel : public vgui::Panel, public CASW_VGUI_Ingame_Panel
{
	DECLARE_CLASS_SIMPLE( InventoryItemPanel, vgui::Panel );
public:
	InventoryItemPanel(vgui::Panel *parent, const char *name);
	virtual ~InventoryItemPanel();

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual bool MouseClick(int x, int y, bool bRightClick, bool bDown);
	virtual void OnMouseReleased( vgui::MouseCode code );
	virtual void UpdateColors( CASWScriptCreatedItem *pItem );
	virtual void UpdateIconsAndInfo( CASWScriptCreatedItem *pItem );
	virtual void UpdateAttributes( CASWScriptCreatedItem *pItem  );
	virtual void UpdateKeyBindings();

	virtual void SetItemEntity( C_BaseEntity *pEntity );
	virtual C_BaseEntity* GetItemEntity() { return m_hEntity.Get(); }
	virtual void SetItem( CASWScriptCreatedItem *pItem, const char *pszIcon = NULL );
	bool IsActiveWeapon() { return m_bIsActiveWeapon; }
	void SetIsInEquipPanel() { m_bIsInEquipPanel = true; }
	void DisplaySelectOverlay();
	const char *GetItemClass() { return m_szItemClass; }

	bool IsEmptyPanel( void );

	void SetForceIdentified( bool bIdentified );

	void SetSuitUpgradeSlot( int iSuitSlot ) { m_iSuitUpgradeSlot = iSuitSlot; }
	void ResetBackgroundImagePanel();

	vgui::Label *m_pAmmoBGLabel;
	vgui::Label *m_pKeyBindLabel;
	vgui::Label *m_pAmmoCount1Label;
	vgui::Label *m_pAmmoCount2Label;
	vgui::Label *m_pSuitSlotLabel;
	vgui::ImagePanel *m_pBackgroundImagePanel;
	vgui::ImagePanel *m_pItemImagePanel;
	vgui::ImagePanel *m_pAmmoImage1Panel;
	vgui::ImagePanel *m_pAmmoImage2Panel;
	vgui::ImagePanel *m_pAttribDots[10];

	CASW_Model_Panel *m_pItemModelPanel;

	//vgui::IBorder *m_pItemBorder_Normal;
	vgui::IBorder *m_pItemBorder_Common;
	vgui::IBorder *m_pItemBorder_Rare;
	vgui::IBorder *m_pItemBorder_Unique;
	vgui::IBorder *m_pItemBorder_Common_S;
	vgui::IBorder *m_pItemBorder_Rare_S;
	vgui::IBorder *m_pItemBorder_Unique_S;
	vgui::IBorder *m_pItemBorder_SelectWep;
	vgui::IBorder *m_pItemBorder_SelectOff;

	vgui::Label *m_pItemLevelLabel;
	vgui::ImagePanel *m_pItemLevelBgImage;

	vgui::CircularProgressBar *m_pRefireCircle;

	vgui::HFont m_hVerySmallFont;	
	vgui::HFont m_hKeyBindFont;

	EHANDLE	m_hEntity;
	globalindex_t m_GlobalIndex;
	bool m_bDragable;
	bool m_bExtraItem;
	bool m_bIsAmmo;
	bool m_bIsQuestItem;
	bool m_bInitdKeybinds;
	bool m_bIsActiveWeapon;
	bool m_bIsConsumable;
	bool m_bIsIdentified;
	bool m_bForceIdentified;
	float m_flScale;

	// this sets whether the item entity should exist before we assume that the script item is valid (should only be false if in the loadout mode)
	bool m_bRequiresEntity;

	bool m_bIsInEquipPanel;
	int m_nNumActiveAttrib;

	int m_iLastCount;

	char m_szUseKeyText[12];
	char m_szItemClass[128];

	int m_iSuitUpgradeSlot;
	bool m_bZoomSquare;		// make this panel square and zoom to the center part of the image
};

//-----------------------------------------------------------------------------
//	CASWSelectOverlayPulse
// 
//	creates a highlight pulse over the panel of an offhand item that has just been used
//
//-----------------------------------------------------------------------------
class CASWSelectOverlayPulse : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASWSelectOverlayPulse, vgui::Label );
public:
	CASWSelectOverlayPulse( vgui::Panel* pParent );
	~CASWSelectOverlayPulse( void );

	void	Initialize();
	void	OnThink();


private:
	vgui::ImagePanel	*m_pOverlayLabel;
	vgui::Panel			*m_pParent;

	float				m_fStartTime;
	float				m_fScale;
	bool				m_bStarted;

};

#endif // _INCLUDED_INVENTORY_ITEM_PANEL_H
