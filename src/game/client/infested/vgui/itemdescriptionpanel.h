#ifndef _INCLUDED_ITEMDESCRIPTIONPANEL_H
#define _INCLUDED_ITEMDESCRIPTIONPANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_BasePanel.h"
#include <vgui_controls/Panel.h>
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/AnimationController.h>
#include "asw_weapon_parse.h"
#include "asw_persistent_items.h"

class C_ASW_Weapon;
class CASW_Model_Panel;

// compare operators
enum
{
	ASW_ATTR_COMPARE_BLANK = 0,
	ASW_ATTR_COMPARE_NONE,
	ASW_ATTR_COMPARE_EQUALS,
	ASW_ATTR_COMPARE_REMOVE,
	ASW_ATTR_COMPARE_LESS,	
	ASW_ATTR_COMPARE_GREATER,		// 
	ASW_ATTR_COMPARE_ADD,			// 
	
	ASW_ATTR_COMPARE_LAST			// 
};

enum
{
	ASW_WEPDAT_WEPTYPE = 0,
	ASW_WEPDAT_DAMAGE,
	ASW_WEPDAT_PROTECTION,
	//ASW_WEPDAT_FIRERATE,
	ASW_WEPDAT_BURN,
	ASW_WEPDAT_FREEZE,
	ASW_WEPDAT_ARC,
	ASW_WEPDAT_PIERCE,
	ASW_WEPDAT_EXPLOSIVE,
	//ASW_WEPDAT_CLIPSIZE,
	//ASW_WEPDAT_RELOADTIME,
	//ASW_WEPDAT_CUSTOM1,
	//ASW_WEPDAT_CUSTOM2,

	ASW_WEPDAT_LAST			// 
};

class CWeaponInfoLineLabel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CWeaponInfoLineLabel, vgui::Panel );
public:
	CWeaponInfoLineLabel(vgui::Panel *pParent, const char *szPanelName );

	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );

	void				SetInfo( CASWScriptCreatedItem* pItem, int iType );

	vgui::Label*		GetStringLabel() { return m_pStringLabel; }
	vgui::Label*		GetNumberLabel() { return m_pNumberLabel; }
	vgui::Label*		GetNumberModLabel() { return m_pNumberModLabel; }
	vgui::ImagePanel*	GetIconImage() { return m_pIconImage; }

	virtual float		GetBaseWeaponData( CASWScriptCreatedItem* pItem, int iType );
	virtual float		GetModifiedWeaponData( CASWScriptCreatedItem* pItem, int iType );

	//float				GetWeaponDPS( float flDamage, float flFireRate, float flReloadTime, float flMaxClip, float flPellets );
	//float				GetBaseWeaponDPS( CASWScriptCreatedItem* pItem );
	//float				GetModifiedWeaponDPS( CASWScriptCreatedItem* pItem );

	const char*			GetIconImageName( CASWScriptCreatedItem* pItem, int iType );
	Color				GetIconColor( CASWScriptCreatedItem* pItem, int iType );

	bool				IsWepType( void ) { return m_bIsWepType; }
	void				SetValue( float flValue ) { m_flValue = flValue; }
	float				GetValue( void ) { return m_flValue; }

	vgui::Label *m_pStringLabel;
	vgui::Label *m_pNumberLabel;
	vgui::Label *m_pNumberModLabel;
	vgui::ImagePanel *m_pIconImage;

	float m_flValue;
	bool m_bModdedValue;
	bool m_bIsWepType;
	bool m_bHasPellets;
	//bool m_bConstantDamage;
};

class CWeaponInfoPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CWeaponInfoPanel, vgui::Panel );
public:
	CWeaponInfoPanel(vgui::Panel *pParent, const char *szPanelName );

	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );

	void				SetInfo( CASWScriptCreatedItem* pItem );

	CUtlVector<CWeaponInfoLineLabel*> m_InfoLines;
};

class CCompareLineLabel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CCompareLineLabel, vgui::Panel );
public:
	CCompareLineLabel(vgui::Panel *pParent, const char *szPanelName );

	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );

	vgui::Label*		GetCompareLabel() { return m_pCompareLabel; }
	vgui::ImagePanel*	GetCompareImage() { return m_pCompareImage; }
	vgui::ImagePanel*	GetAttributeIcon() { return m_pAttribIcon; }
	vgui::ImagePanel*	GetBgImage() { return m_pBgImage; }

	void				SetAttribute( CScriptCreatedAttribute *pAttribute );
	void				SetValue( float flValue ) { m_flValue = flValue; }
	float				GetValue( void ) { return m_flValue; }
	void 				SetCompareType( int iCompare ) { m_iCompareType = iCompare; }
	int					GetCompareType( void ) { return m_iCompareType; }

	void				SetIsDPSPanel( bool bIsDPS ) { m_bIsDPSLabel = bIsDPS; }

	const char *		GetCompareIconName( void );

	// this sets up the position, type and size of this planel and the elements within
	void			SetupCompareLineLayout( bool bIsCompare );
	// this sets up the position and size of the icon and text AFTER the tooltip 
	// has been laid out because we need to right justify the compare image
	void			SetupCompareLineLayoutPost( int max_wide, int max_wide_attr, bool bIsComparingToActive, bool bIsCompareActive );

	vgui::Label *m_pCompareLabel;
	vgui::ImagePanel *m_pCompareImage;
	vgui::ImagePanel *m_pAttribIcon;
	vgui::ImagePanel *m_pBgImage;

	int m_iCompareType;  // whether this line is an increase, add, subtract, etc
	float m_flValue;
	bool m_bIsDPSLabel;
	int m_iCompareMaxWide;
};

class CItemLevelLineLabel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CItemLevelLineLabel, vgui::Panel );
public:
	CItemLevelLineLabel(vgui::Panel *pParent, const char *szPanelName );

	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );

	void SetLevelLineMaxWide( int max_wide );

	void				SetLevel( int iLevel, bool bCanUse, bool bIsLoadoutCompareActive );
	void				SetQuality( int iQuality );
	void				SetClassCanUse( CASWScriptCreatedItem *pScriptCreatedItem );
	void				SetIsAmmo( bool bIsAmmo );

	vgui::Label *m_pLevelLabel;
	vgui::Label *m_pQualityLabel;

	vgui::ImagePanel *m_pMedicIcon;
	vgui::ImagePanel *m_pSWIcon;
	vgui::ImagePanel *m_pNCOIcon;
	vgui::ImagePanel *m_pTechIcon;

	int m_iLabelWidth;
	bool m_bIsAmmo;
	bool m_bMeetsLevel;
	bool m_bIsLoadoutCompareActive;
};

// a particular marine portrait on the hud
class CItemDescriptionPanel : public vgui::Panel
{
	DECLARE_CLASS_SIMPLE( CItemDescriptionPanel, vgui::Panel );
public:
	CItemDescriptionPanel(vgui::Panel *pParent, const char *szPanelName );

	virtual void UpdateLabels( CASWScriptCreatedItem* pScriptCreatedItem );
	virtual void PerformLayout();
	virtual void ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void Paint();

	virtual void OnThink( void );

	virtual void SetItem( CASWScriptCreatedItem* pItem, bool bIsInStore = false );
	virtual void SetWeapon( C_ASW_Weapon* pWeapon );
	virtual void SetItemCompareTo( CASWScriptCreatedItem* pItem, CASWScriptCreatedItem* pCompareItem, bool bIsInStore = false ); //sets the weapon and tells it to compare to the primary weapon
	virtual void SetShowTitle( bool bShowTitle );
	virtual void SetIsComparePanel( CASWScriptCreatedItem* pOtherItem, CASWScriptCreatedItem* pThisItem );
	virtual void SetComparePanelPos( Vector vecPanelPos ) { m_vecComparePanelPos = vecPanelPos; }

	virtual void SetForceIdentified( bool bIdentified );

	virtual const wchar_t		*GetItemName( CASWScriptCreatedItem* pItem ) const ;
	virtual const wchar_t		*GetItemCompanyName( CASWScriptCreatedItem* pItem ) const ;

	// TODO: move these to game code
	//virtual float GetWeaponDPS( CASW_WeaponInfo* pWepData, float flDamage, float flFireRate, float flReloadTime, float flMaxClip, float flPellets );
	//virtual float GetBaseWeaponDPS( CASW_WeaponInfo* pWepData, CASWScriptCreatedItem* pItem );
	//virtual float GetModifiedWeaponDPS( CASW_WeaponInfo* pWepData, CASWScriptCreatedItem* pItem );

	CCompareLineLabel* GetAttributeLine( int nLine );

	vgui::Label *m_pLocationLabel;
	vgui::Label *m_pTitleLabel;
	vgui::Label *m_pTitleLabelGlow;
	vgui::Label *m_pRestrictionLabel;
	vgui::Label *m_pRestrictionLabelGlow;
	vgui::Label *m_pItemLevelLabel;
	vgui::ImagePanel *m_pItemLevelBgImage;
	//m_pItemLevelBgImage
	vgui::Label *m_pCountLabel;
	CItemLevelLineLabel *m_pQualityRequiredLabel;
	//vgui::Label *m_pDescriptionLabel;
	vgui::Label *m_pConsumableLabel;
	//CCompareLineLabel *m_pDPSLabel;
	vgui::ImagePanel *m_pInfoPanelBG_R;
	vgui::ImagePanel *m_pInfoPanelBG_L;
	CWeaponInfoPanel *m_InfoPanel;
	CASW_Model_Panel *m_pItemModelPanel;
	vgui::Label *m_pCompanyNameLabel;
	vgui::Panel *m_pCompareDarkenPanel;
	vgui::Label *m_pValueLabel;

	vgui::HFont		m_hTitleFont;
	vgui::HFont		m_hTitleBlurFont;
	vgui::HFont		m_hRestrictFont;
	vgui::HFont		m_hRestrictBlurFont;
	vgui::HFont		m_hTitleFont_Compare;
	vgui::HFont		m_hTitleBlurFont_Compare;

	//CUtlVector<CCompareLineLabel*> m_DataLines;

	CPanelAnimationVarAliasType( int, m_iBorder, "border", "5", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iTextInset, "text_inset", "1", "proportional_int" );

	void SetAnchor( int x, int y, bool bGrowUpwards = true );
	int m_iAnchorX, m_iAnchorY;
	int m_iWidth, m_iHeight;
	int m_iBGAlpha;
	bool m_bGrowUpwards;

private:
	void SetAttributeLines( CASWScriptCreatedItem* pScriptCreatedItem );
	int CompareAttributes( CScriptCreatedAttribute *pThisAttribute, CScriptCreatedAttribute *pOtherAttribute );

	//void CompareDPSLines( CASWScriptCreatedItem* pScriptCreatedItem );
	//int CompareDPS( float flThisDPS, float flOtherDPS );

	CHandle<C_ASW_Weapon> m_hWeapon;
	//CHandle<C_ASW_Weapon> m_hCompareWeapon;
	bool m_bShowLocation;
	bool m_bShowTitle;
	int m_iQuality;
	bool m_bIsAmmo;
	bool m_bIsSuitUpgrade;
	bool m_bConsumable;
	bool m_bDoesDamage;
	bool m_bCanUseItem;
	bool m_bMeetsLevel;
	bool m_bIsCompareActive;
	bool m_bIsCompareNew;
	bool m_bModdedDPS;
	globalindex_t m_GlobalIndex;
	globalindex_t m_GlobalIndexCompare;
	CUtlVector<CCompareLineLabel*> m_AttributeLines;
	int m_iNumAttributes;
	int m_iNumActiveLines;
	int m_iNumActiveDataLines;
	bool m_bIsIdentified;
	bool m_bForceIdentified;
	bool m_bIsLoadoutCompareActive;
	bool m_bShowCostValue;
	bool m_bShowDropMessage;
	bool m_bIsInStore;
	Vector m_vecComparePanelPos;
};

#endif // _INCLUDED_ITEMDESCRIPTIONPANEL_H