#ifndef _INCLUDED_EquippedPanel_H
#define _INCLUDED_EquippedPanel_H

#include <vgui_controls/Panel.h>
#include <vgui/ISurface.h>
#include "BeltPanel.h"

typedef unsigned long HFont;

namespace vgui
{
	class Label;
	class ImagePanel;
};

// This panel shows all the items in your persistent inventory for the current marine

class EquippedPanel : public BeltPanel
{
	DECLARE_CLASS_SIMPLE( EquippedPanel,BeltPanel );
public:
	EquippedPanel(vgui::Panel *parent, const char *name);

	virtual void OnThink();
	virtual void PerformLayout();
	virtual void Paint();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	
	virtual bool FinishedDraggingWorldItem( C_BaseEntity *pEntity );
	virtual bool FinishedDraggingInventoryItem( InventoryItemPanel *pItemPanel );
	virtual bool DraggedItemToWorld( InventoryItemPanel *pItemPanel );
	virtual int GetStartInventorySlot() { return 0; }
	virtual int GetEndInventorySlot() { return GetInventoryEquipSlots() - 1; }
	
	virtual void UpdateInventoryAnimations( void );

	void GetWeaponHudPos( int iWep, int &x, int &y );

	void LayoutItemPanels( void );

	void DisplayUseHighlight( int slot );

	void UpdateAmmoDisplay( void );
	void UpdateCritDisplay( void );

	void DisplayCritIconFlash( void );

	bool m_bInventoryOpen;
	bool m_bLayoutInitialized;
	bool m_bLowAmmo;

	int m_nNumStoredCrits;
	bool m_bSupressCritFX;

	float m_flLastReloadProgress;
	float m_flLastNextAttack;
	float m_flLastActiveReloadStart;
	float m_flLastActiveReloadEnd;

	CPanelAnimationVarAliasType( int, m_nActiveReloadBarBG, "ActiveReloadBarBG", "vgui/hud/healthbar_bg", "textureid" );

private:
	virtual void UpdateItems();

	EHANDLE	m_hSelectedWeapon;

	vgui::Label *m_pBackgroundLabel;

	vgui::Label *m_pAmmoCount1Label;
	vgui::Label *m_pAmmoCount2Label;
	vgui::ImagePanel *m_pAmmoImage1Panel;
	vgui::ImagePanel *m_pAmmoImage2Panel;
	//vgui::ProgressBar *m_pAmmoProgressBar;

	vgui::ImagePanel *m_pStoredCrits[ASW_MAX_STORED_CRITS];
};

//-----------------------------------------------------------------------------
//	CASWCritIconFlash
// 
//	creates a highlight pulse over the panel of an offhand item that has just been used
//
//-----------------------------------------------------------------------------
class CASWCritIconFlash : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CASWCritIconFlash, vgui::Label );
public:
	CASWCritIconFlash( vgui::Panel* pParent );
	~CASWCritIconFlash( void );

	void	Initialize();
	void	OnThink();


private:
	vgui::ImagePanel	*m_pOverlayLabel;
	vgui::Panel			*m_pParent;

	float				m_fStartTime;
	float				m_fScale;
	bool				m_bStarted;

};

#endif // _INCLUDED_EquippedPanel_H