#include "cbase.h"
#include "InventoryItemPanel.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/ProgressBar.h>
#include <vgui_controls/AnimationController.h>
#include <vgui_controls/CircularProgressBar.h>
#include "vgui/ILocalize.h"
#include "hud.h"
#include "iclientmode.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "asw_persistent_items.h"
#include "c_asw_weapon.h"
#include "asw_input.h"
#include "asw_hud_inventory_mode.h"
#include "asw_hud_objective.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "c_asw_ammo.h"
#include "asw_gamerules.h"
#include "asw_ammodef.h"
#include "asw_persistent_marines.h"
#include "controller_focus.h"
#include "asw_model_panel.h"
#include "asw_marine_skills.h"
#include "asw_marine_profile.h"
#include "asw_weapon_ability_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

extern ConVar asw_item_hotbar_hud;
extern ConVar asw_use_item_identification;
ConVar asw_inventory_use_models("asw_inventory_use_models", "0", 0, "Draw the models of inventory items in your inventory.  Set to 0 to use the icons instead.");

#define ASW_ITEM_PANEL_HEIGHT	30
//#define ASW_ITEM_PANEL_WIDTH	(ASW_ITEM_PANEL_HEIGHT + (ASW_ITEM_PANEL_HEIGHT/2) + 10)
#define ASW_ITEM_PANEL_WIDTH	ASW_ITEM_PANEL_HEIGHT*2

InventoryItemPanel::InventoryItemPanel(vgui::Panel *parent, const char *name) : BaseClass( parent, name ), CASW_VGUI_Ingame_Panel()
{
	m_flScale = 1.0f;
	m_bZoomSquare = false;

	m_pBackgroundImagePanel = new vgui::ImagePanel( this, "BackgroundImagePanel" );
	m_pBackgroundImagePanel->SetShouldScaleImage( true );

	m_pItemImagePanel = new vgui::ImagePanel( this, "ItemImagePanel" );
	m_pItemImagePanel->SetShouldScaleImage( true );

	m_pItemModelPanel = new CASW_Model_Panel( this, "ItemModelPanel" );
	//m_pItemModelPanel->SetMDL( "models/swarm/ammo/ammoassaultrifle.mdl" );

	m_pItemModelPanel->SetMDL( MDLHANDLE_INVALID );
	m_pItemModelPanel->m_bShouldPaint = false;

	m_pSuitSlotLabel = new vgui::Label( this, "SuitSlotLabel", "" );

	m_pAmmoBGLabel = new vgui::Label( this, "AmmoBGLabel", "" );
	m_pAmmoImage1Panel = new vgui::ImagePanel( this, "AmmoImage1Panel" );
	m_pAmmoImage1Panel->SetShouldScaleImage( true );
	m_pAmmoImage2Panel = new vgui::ImagePanel( this, "AmmoImage2Panel" );
	m_pAmmoImage2Panel->SetShouldScaleImage( true );

	for ( int i=0; i<ASW_MAX_ATTRIBUTES_ON_ITEM; i++ )
	{
		m_pAttribDots[i] = new vgui::ImagePanel( this, "AttribDot" );
		m_pAttribDots[i]->SetShouldScaleImage( true );
		m_pAttribDots[i]->SetImage("hud/tooltip/attrib_icon_item_dot");
	}

	m_pItemLevelLabel = new vgui::Label( this, "ItemLevelLabel", "" );
	m_pItemLevelBgImage = new vgui::ImagePanel( this, "ItemLevelBgImage" );
	m_pItemLevelBgImage->SetShouldScaleImage( true );
	m_pItemLevelBgImage->SetMouseInputEnabled( false );

	m_pRefireCircle = new vgui::CircularProgressBar( this, "SpinningCircle" );

	m_pKeyBindLabel = new vgui::Label( this, "KeyBindLabel", "" );
	m_bInitdKeybinds = false;

	m_pAmmoCount1Label = new vgui::Label( this, "AmmoCount1Label", "" );
	m_pAmmoCount2Label = new vgui::Label( this, "AmmoCount2Label", "" );
	m_bDragable = true;
	m_bExtraItem = false;
	m_bIsAmmo = false;
	m_bIsQuestItem = false;
	m_bIsActiveWeapon = false;
	m_bIsInEquipPanel = false;
	m_bRequiresEntity = false;
	m_bIsConsumable = false;
	m_bIsIdentified = true;

	m_bForceIdentified = false;
	m_iSuitUpgradeSlot = -1;

	m_hVerySmallFont = vgui::INVALID_FONT;	
	m_hKeyBindFont = vgui::INVALID_FONT;	

	//m_pItemBorder_Normal =	NULL;
	m_pItemBorder_Common =	NULL;
	m_pItemBorder_Rare =	NULL;
	m_pItemBorder_Unique =	NULL;
	m_pItemBorder_Common_S =	NULL;
	m_pItemBorder_Rare_S =	NULL;
	m_pItemBorder_Unique_S =	NULL;
	m_pItemBorder_SelectWep = NULL;
	m_pItemBorder_SelectOff = NULL;

	m_szUseKeyText[0] = '\0';
	m_szItemClass[0] = 0;

	m_pBackgroundImagePanel->SetMouseInputEnabled( false );
	m_pItemImagePanel->SetMouseInputEnabled( false );
	m_pItemModelPanel->SetMouseInputEnabled( false );
	m_pAmmoBGLabel->SetMouseInputEnabled( false );
	m_pAmmoImage1Panel->SetMouseInputEnabled( false );
	m_pAmmoImage2Panel->SetMouseInputEnabled( false );
	m_pAmmoCount1Label->SetMouseInputEnabled( false );
	m_pAmmoCount2Label->SetMouseInputEnabled( false );
	m_pKeyBindLabel->SetMouseInputEnabled( false );
	m_pSuitSlotLabel->SetMouseInputEnabled( false );

	for ( int i=0; i<ASW_MAX_ATTRIBUTES_ON_ITEM; i++ )
	{
		m_pAttribDots[i]->SetMouseInputEnabled( false );
	}

	m_GlobalIndex = INVALID_ITEM_ID;

	m_iLastCount = -1;

	if ( GetControllerFocus() )
	{
		//GetControllerFocus()->AddToFocusList( this );
	}
}

InventoryItemPanel::~InventoryItemPanel()
{
	if ( GetControllerFocus() )
	{
		//GetControllerFocus()->RemoveFromFocusList( this );
	}
}

void InventoryItemPanel::SetItemEntity( C_BaseEntity *pEntity )
{
	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( pEntity );
	if ( !pWeapon  || !pWeapon->GetAttributeContainer() )
	{
		SetItem( NULL );
		return;
	}

	if ( (pEntity && !m_bInitdKeybinds) || (m_hEntity && m_hEntity.Get() != pEntity) )
	{
		m_bInitdKeybinds = true;
		m_hEntity = pEntity;
		UpdateKeyBindings();
	}

	CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>(pWeapon->GetAttributeContainer()->GetItem());
	if ( pItem )
	{
		// set whether the item is identified or not
		m_bIsIdentified = pWeapon->IsIdentified();

		SetItem( pItem, pWeapon->GetEquipIconName() );
	}
	
	m_bRequiresEntity = true;
	if ( m_hEntity != pEntity )
	{
		m_hEntity = pEntity;
		m_iLastCount = pWeapon->Clip1();
	}

	UpdateColors( pItem );
	UpdateIconsAndInfo( pItem );
	UpdateAttributes( pItem );
}

void InventoryItemPanel::ResetBackgroundImagePanel()
{
	if ( m_iSuitUpgradeSlot != -1 )
	{
		switch ( m_iSuitUpgradeSlot )
		{
		case SLOT_OFFSET_HELMET:
			m_pBackgroundImagePanel->SetImage( "inventory/armor/armor_head_icon" );
			m_pSuitSlotLabel->SetText( "#asw_suit_slot_helmet" );
			break;
		case SLOT_OFFSET_ACCESSORY:
			m_pBackgroundImagePanel->SetImage( "inventory/accessories/sunglasses" );
			m_pSuitSlotLabel->SetText( "#asw_suit_slot_accessory" );
			break;
		case SLOT_OFFSET_SHOULDERS:
			m_pBackgroundImagePanel->SetImage( "inventory/armor/armor_shoulder_icon" );
			m_pSuitSlotLabel->SetText( "#asw_suit_slot_shoulders" );
			break;
		case SLOT_OFFSET_BACK:
			m_pBackgroundImagePanel->SetImage( "inventory/armor/armor_back_icon" );
			m_pSuitSlotLabel->SetText( "#asw_suit_slot_back" );
			break;
		case SLOT_OFFSET_LEGS:
			m_pBackgroundImagePanel->SetImage( "inventory/armor/armor_leg_icon" );
			m_pSuitSlotLabel->SetText( "#asw_suit_slot_legs" );
			break;
		case SLOT_OFFSET_FEET:
			m_pBackgroundImagePanel->SetImage( "inventory/armor/armor_feet_icon" );
			m_pSuitSlotLabel->SetText( "#asw_suit_slot_feet" );
			break;
		case SLOT_OFFSET_ARMS:
			m_pBackgroundImagePanel->SetImage( "inventory/armor/armor_arm_icon" );
			m_pSuitSlotLabel->SetText( "#asw_suit_slot_arms" );
			break;
		case SLOT_OFFSET_TORSO:
			m_pBackgroundImagePanel->SetImage( "inventory/armor/armor_chest_icon" );
			m_pSuitSlotLabel->SetText( "#asw_suit_slot_torso" );
			break;
		}
		m_pBackgroundImagePanel->SetDrawColor( Color( 64, 64, 64, 255 ) );
		m_pBackgroundImagePanel->SetAlpha( 128 );
		m_pBackgroundImagePanel->SetVisible( true );
		m_pSuitSlotLabel->SetVisible( true );
	}
	else
	{
		if ( !( m_bIsIdentified || m_bForceIdentified ) )
		{
			m_pBackgroundImagePanel->SetImage( "hud/attributes/attrib_icon_unknown" );
			m_pBackgroundImagePanel->SetDrawColor( Color( 128, 128, 128, 128 ) );
			m_pBackgroundImagePanel->SetAlpha( 128.0f );
			m_pBackgroundImagePanel->SetVisible(true);
		}
		else
		{
			m_pBackgroundImagePanel->SetVisible( false );
		}
		m_pSuitSlotLabel->SetVisible( false );
	}
}

void InventoryItemPanel::SetItem( CASWScriptCreatedItem *pItem, const char *pszIcon )
{
	if ( !pItem || !pItem->IsValid() )
	{
		m_hEntity = NULL;
		m_bRequiresEntity = false;
		m_GlobalIndex = INVALID_ITEM_ID;
		m_szItemClass[0] = 0;
		m_pItemModelPanel->SetMDL( MDLHANDLE_INVALID );
		m_pItemModelPanel->m_bShouldPaint = false;
		ResetBackgroundImagePanel();
		m_pItemImagePanel->SetVisible( false );
		m_pItemModelPanel->SetVisible( false );
		m_pAmmoBGLabel->SetVisible( false );
		m_pAmmoImage1Panel->SetVisible( false );
		m_pAmmoImage2Panel->SetVisible( false );
		for ( int i=0; i<ASW_MAX_ATTRIBUTES_ON_ITEM; i++ )
		{
			m_pAttribDots[i]->SetVisible( false );
		}
		m_pItemLevelLabel->SetVisible( false );
		m_pItemLevelBgImage->SetVisible( false );

		m_pAmmoCount1Label->SetVisible( false );
		m_pAmmoCount2Label->SetVisible( false );
		m_pKeyBindLabel->SetVisible( false );
		m_pRefireCircle->SetVisible(false);
		SetPaintBorderEnabled( false );
		m_bIsAmmo = false;
		m_bIsQuestItem = false;
		m_bIsActiveWeapon = false;
		m_bIsConsumable = false;
		m_bIsIdentified = true;
		m_bForceIdentified = false;
		m_iLastCount = -1;

		SetBgColor( Color( 0, 0, 0, 80 ) );
		return;
	}

	asw_item_scriptfile_data *pStaticData = pItem->GetASWStaticData();
	if ( !pStaticData )
		return;

	CASW_WeaponInfo* pWeaponData = ASWEquipmentList()->GetWeaponDataFor( pStaticData->m_pszItemClassname );
	if ( !pWeaponData )
		return;

	// ICON IMAGE
	const char *pszIconImage = "";
	bool bUsingSkillsInfo = false;

	if ( bUsingSkillsInfo == false )
	{
		pszIconImage = ( pszIcon ) ? ( pszIcon ) : ( pWeaponData->szEquipIcon );
		// We already append vgui dir, so throw this away
		if ( pszIconImage && StringHasPrefix( pszIconImage, "vgui/" ) )
		{
			pszIconImage += Q_strlen( "vgui/" );
		}
		else if ( pszIconImage && StringHasPrefix( pszIconImage, "vgui\\" ) )
		{
			pszIconImage += Q_strlen( "vgui\\" );
		}
	}
	
	m_pItemImagePanel->SetImage( pszIconImage );
	m_pRefireCircle->SetFgImage( pszIconImage );

	if ( pItem->GetGlobalIndex() == m_GlobalIndex )
	{
		UpdateColors( pItem );
		UpdateIconsAndInfo( pItem );
		return;
	}

	m_bExtraItem = pWeaponData->m_bExtra;
	m_GlobalIndex = pItem->GetGlobalIndex();
	m_hEntity = NULL;
	m_bRequiresEntity = false;
	
	m_bIsAmmo		= pItem->IsAmmo();
	m_bIsQuestItem	= pItem->IsQuestItem();
	asw_item_scriptfile_data *pScriptData = pItem->GetASWStaticData();
	if ( pScriptData )
	{
		Q_snprintf( m_szItemClass, sizeof( m_szItemClass ), "%s", pScriptData->m_pszItemClassname );
	}

	// MODELS
	if ( asw_inventory_use_models.GetBool() )
	{
		m_pItemModelPanel->SetMDL( pItem->GetInventoryModel() );
		m_pItemModelPanel->SetModelAnim( m_pItemModelPanel->FindAnimByName( "idle" ) );
	}

	m_pAmmoCount1Label->SetVisible( m_bIsIdentified );
	m_pItemImagePanel->SetVisible( !asw_inventory_use_models.GetBool() );
	m_pItemModelPanel->m_bShouldPaint = asw_inventory_use_models.GetBool();
	m_pItemModelPanel->SetVisible( asw_inventory_use_models.GetBool());

	InvalidateLayout();
	UpdateColors( pItem );
	UpdateIconsAndInfo( pItem );
	UpdateAttributes( pItem );
}

void InventoryItemPanel::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	KeyValues *pKV = new KeyValues( "ItemModelPanel" );
	pKV->SetInt( "fov", 45 );
	pKV->SetInt( "start_framed", 1 );
	m_pItemModelPanel->ApplySettings( pKV );

	SetPaintBackgroundEnabled( true );
	SetPaintBackgroundType( 0 );

	//m_pItemBorder_Normal =	pScheme->GetBorder("ASWItemInventoryQualityBorderNormal");
	m_pItemBorder_Common =	pScheme->GetBorder("ASWItemInventoryQualityBorderCommon");
	m_pItemBorder_Rare =	pScheme->GetBorder("ASWItemInventoryQualityBorderRare");
	m_pItemBorder_Unique =	pScheme->GetBorder("ASWItemInventoryQualityBorderUnique");

	m_pItemBorder_Common_S =	pScheme->GetBorder("ASWItemInventoryQualityBorderCommon_Selected");
	m_pItemBorder_Rare_S =		pScheme->GetBorder("ASWItemInventoryQualityBorderRare_Selected");
	m_pItemBorder_Unique_S =	pScheme->GetBorder("ASWItemInventoryQualityBorderUnique_Selected");

	m_pItemBorder_SelectWep =	pScheme->GetBorder("ASWInventorySelectWeapon");
	m_pItemBorder_SelectOff =	pScheme->GetBorder("ASWInventorySelectOffhand");

	m_hVerySmallFont = pScheme->GetFont("Sansman8", true);
	m_hKeyBindFont = pScheme->GetFont("ItemKeybindFont", true);
	vgui::HFont smallSuitFont = pScheme->GetFont( "VerdanaVerySmall", true );

	m_pItemLevelLabel->SetFgColor( Color( 255, 255, 255, 255 ) );
	m_pItemLevelLabel->SetFont( pScheme->GetFont("ItemInventoryPanel_Level", IsProportional()) );
	m_pItemLevelLabel->SetContentAlignment( vgui::Label::a_center );

	SetBorder(m_pItemBorder_SelectWep);
	SetPaintBorderEnabled(false);

	m_pSuitSlotLabel->SetFont( smallSuitFont );
	m_pSuitSlotLabel->SetContentAlignment( vgui::Label::a_northeast );
	m_pSuitSlotLabel->SetFgColor(Color(220,220,220,255));

	SetBgColor( Color( 0, 0, 0, 80 ) );

	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( m_hEntity.Get() );
	if ( pWeapon )
	{
		CASWScriptCreatedItem *pItem = static_cast<CASWScriptCreatedItem*>(pWeapon->GetAttributeContainer()->GetItem());
		UpdateColors( pItem );
		UpdateIconsAndInfo( pItem );
	}	
}

void InventoryItemPanel::UpdateColors( CASWScriptCreatedItem *pItem )
{
	int height;
	int width;
	GetSize( width, height );

	SetPaintBorderEnabled(false);
	ResetBackgroundImagePanel();

	m_pItemImagePanel->SetDrawColor( Color( 64, 128, 255, 255 ) );
	m_pAmmoCount1Label->SetFgColor(Color(228, 222, 202, 255) );
	m_pAmmoCount2Label->SetFgColor(Color(228, 222, 202, 255) );
	m_pAmmoImage1Panel->SetDrawColor( Color( 67, 115, 152, 255 ) );
	m_pAmmoImage2Panel->SetDrawColor( Color( 67, 115, 152, 255 ) );	
	
	m_pKeyBindLabel->SetFgColor(Color(180,180,140,255));
	m_pKeyBindLabel->SetFont(m_hKeyBindFont);
	m_pAmmoCount1Label->SetFont(m_hVerySmallFont);

	SetBgColor( Color( 0, 0, 0, 160 ) );
	
	bool bCanUseItem = true;
	int iSuitPower = 0;

	if ( GetItemEntity() )
	{
		C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
		if ( pPlayer && pPlayer->GetMarine() )
		{
			if ( m_bIsInEquipPanel )
			{
				SetBgColor( Color( 0, 0, 0, 0 ) );
				m_pItemImagePanel->SetDrawColor( Color( 67, 115, 152, 255 ) );
			}
			
			C_ASW_Marine *pMarine = pPlayer->GetMarine();
			if ( !pItem->IsUsableByMarineClass( pMarine ) )
			{
				m_bIsActiveWeapon = false;
				bCanUseItem = false;
			}
			else if ( pMarine->GetActiveWeapon() == GetItemEntity() )
			{
				m_pItemImagePanel->SetDrawColor( Color( 228, 222, 202, 255 ) );
				//SetBorder(m_pItemBorder_SelectWep);
				//SetPaintBorderEnabled(true);
				if ( !m_bIsActiveWeapon )
				{
					m_bIsActiveWeapon = true;
					GetParent()->InvalidateLayout();
				}	
			}
			else
			{
				m_bIsActiveWeapon = false;
			}
			
			iSuitPower = pMarine->GetSuitPower();
		}	
	}
	else if ( !m_bRequiresEntity )  // this should only get called during the loadout screen - we don't have real entities at that point, only script items
	{
		if ( asw_persistent_marines.GetBool() && pItem && pItem->IsValid() && pItem->GetASWStaticData() )
		{
			CASW_Marine_Profile *pProfile = ASWPersistentMarines()->GetCurrentPersistentMarine();
			if ( pProfile )
			{
				bCanUseItem = pItem->IsUsableByMarineClass( pProfile );
			}
		}
	}

	int iQuality = -1;
	// do this on both the loadout screen and in the game inventory
	if ( pItem && pItem->IsValid() && pItem->GetASWStaticData() )
	{
		CASW_WeaponInfo* pWepData = ASWEquipmentList()->GetWeaponDataFor( pItem->GetASWStaticData()->m_pszItemClassname );
		if ( pWepData )
		{
			m_bIsConsumable = pWepData->m_bIsConsumable;
			// if it is not a primary selectable weapon, color the icon differently
			if ( m_bIsConsumable )
			{
				//m_pItemImagePanel->SetDrawColor( Color( 128, 200, 255, 255 ) );
				m_pBackgroundImagePanel->SetImage( "inventory/item_double_stencil_ring" );
				m_pBackgroundImagePanel->SetDrawColor( Color( 64, 128, 255, 90 ) );
				m_pBackgroundImagePanel->SetAlpha( 128.0f );
				m_pBackgroundImagePanel->SetVisible(true);
			}			

			if ( m_bIsConsumable )
			{
				SetBgColor( Color( 0, 0, 90, 160 ) );
			}
		}

		m_pItemLevelBgImage->SetDrawColor(Color(160,160,160,90));
		iQuality = pItem->GetItemQuality();
		// color some things based on their QUALITY
		if ( !m_bIsInEquipPanel && iQuality > 0 && !m_bIsAmmo )
		{	
			if ( iQuality == AE_RARITY1 )
			{
				m_pItemLevelBgImage->SetDrawColor(Color(35,214,250,90)); 

				if ( m_bIsActiveWeapon )
					SetBorder(m_pItemBorder_Common_S);
				else
					SetBorder(m_pItemBorder_Common);
				//m_pItemImagePanel->SetDrawColor(Color(35,214,250,255));
			}
			else if ( iQuality == AE_RARITY2 )
			{
				m_pItemLevelBgImage->SetDrawColor(Color(0,255,0,100)); 

				if ( m_bIsActiveWeapon )
					SetBorder(m_pItemBorder_Rare_S);
				else
					SetBorder(m_pItemBorder_Rare);
				//m_pItemImagePanel->SetDrawColor(Color(0,255,0,255));
			}
			else if ( iQuality == AE_UNIQUE )
			{
				m_pItemLevelBgImage->SetDrawColor(Color(255,255,0,100)); 

				if ( m_bIsActiveWeapon )
					SetBorder(m_pItemBorder_Unique_S);
				else
					SetBorder(m_pItemBorder_Unique);
				//m_pItemImagePanel->SetDrawColor(Color(255,255,0,255));
			}

			SetPaintBorderEnabled(true);
		}
	
		// for items that we can't use, color some things red
		if ( !bCanUseItem )
		{
			m_pAmmoImage1Panel->SetDrawColor( Color( 255, 0, 0, 255 ) );
			m_pAmmoImage2Panel->SetDrawColor( Color( 255, 0, 0, 255 ) );
			m_pItemImagePanel->SetDrawColor( Color( 255, 0, 0, 255 ) );
		}
	}
}

void InventoryItemPanel::UpdateIconsAndInfo( CASWScriptCreatedItem *pItem )
{
	m_pAmmoImage1Panel->SetVisible( false );
	m_pAmmoImage2Panel->SetVisible( false );
	m_pAmmoCount1Label->SetVisible( false );
	m_pAmmoCount2Label->SetVisible( false );
	m_pRefireCircle->SetVisible( false );
	m_pItemLevelLabel->SetVisible( false );
	m_pItemLevelBgImage->SetVisible( false );

	int height;
	int width;
	GetSize( width, height );

	if ( m_bIsAmmo || m_bIsQuestItem )
	{
		C_ASW_Ammo *pAmmo = dynamic_cast<C_ASW_Ammo*>( GetItemEntity() );
		if ( pAmmo )
		{
			if ( pAmmo->GetClipCount() >= pAmmo->GetMaxClipCount() )
			{
				m_pAmmoCount1Label->SetText( VarArgs( "[%d]", pAmmo->GetClipCount() ) );
			}
			else
			{
				m_pAmmoCount1Label->SetText( VarArgs( "%d ", pAmmo->GetClipCount() ) );
			}
			m_pAmmoCount1Label->SizeToContents();
			m_pAmmoCount1Label->SetPos( width - m_pAmmoCount1Label->GetWide() - YRES(2) * m_flScale,
										height - YRES(10) );
			//m_pAmmoCount1Label->SetBounds( width-YRES(12), height-YRES(12), YRES(12), YRES(12) );
			m_pAmmoCount1Label->SetVisible(true);
			return;
		}
	}

	if ( pItem )
	{
		m_pItemLevelLabel->SetVisible( !m_bIsInEquipPanel );
		m_pItemLevelBgImage->SetVisible( !m_bIsInEquipPanel );
		m_pItemLevelLabel->SetText( VarArgs( "%d", pItem->GetItemLevel() ) );
	}

	if ( m_bIsIdentified == false )
		return;

	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( GetItemEntity() );
	if ( !pWeapon )
	{
		//check if we just used an offhand weapon up
		//DisplaySelectOverlay( 0 );
		return;
	}

	int	nClip1 = pWeapon->Clip1();
	if ( nClip1 < 0 )
		return;

	//DisplaySelectOverlay( nClip1 );

	// if there is a weapon entity here, we always show the ammo count background
	m_pAmmoBGLabel->SetPaintBackgroundEnabled( true );
	m_pAmmoBGLabel->SetBgColor( Color( 0, 0, 0, 210 ) );
	m_pAmmoBGLabel->SetPaintBackgroundType( 2 );
	m_pAmmoBGLabel->SetVisible(true);

	// set the ammo image panel to what is defined in the weapon script file
	CASW_AmmoDef*	pAmmoDef	= GetASWAmmoDef();
	const char* szAmmoClass = pAmmoDef->GetAmmoClassname( pWeapon->GetPrimaryAmmoType() );
	if ( szAmmoClass )
	{
		CASW_WeaponInfo* pAmmoData = ASWEquipmentList()->GetWeaponDataFor( szAmmoClass );
		if ( pAmmoData && pAmmoData->szAmmoIcon )
		{
			m_pAmmoImage1Panel->SetImage( pAmmoData->szAmmoIcon );
			m_pAmmoImage1Panel->SetVisible( !m_bIsConsumable );
		}
	}

	int nBGWidth = YRES(18);
	if ( m_bIsConsumable )
		nBGWidth -= YRES(8);

	if ( nClip1 > 99 )
		nBGWidth += YRES(8);
	else if ( nClip1 > 9 )
		nBGWidth += YRES(4);


	nBGWidth *= m_flScale;

	// if it's not the active weapon and the inventory is open show the clip icon with the # of clips in inventory
	if ( !m_bIsActiveWeapon && ASWInput() && ASWInput()->InventoryModeActive() )
	{
		// set the ammo count based on the amount int he clip
		m_pAmmoCount1Label->SetText( VarArgs( "%d", nClip1 ) );
		m_pAmmoCount1Label->SetVisible(true);

		if ( !m_bIsConsumable )
		{
			m_pAmmoImage1Panel->SetBounds( YRES(2) * m_flScale, height-YRES(9), YRES(7), YRES(7) );
			m_pAmmoCount1Label->SetBounds( YRES(9) * m_flScale, height-YRES(10), YRES(18), YRES(10) );

			m_pAmmoImage2Panel->SetImage( "inventory/ammo/DefaultClipIcon" );
			m_pAmmoImage2Panel->SetVisible(true);
			// OLD AMMO
			int iClips = pWeapon->GetMarine()->GetAmmoCount(pWeapon->GetPrimaryAmmoType());

			m_pAmmoCount2Label->SetText( VarArgs( "%d", iClips ) );
			
			m_pAmmoCount2Label->SetFont(m_hVerySmallFont);
			m_pAmmoCount2Label->SetVisible(true);

			m_pAmmoImage2Panel->SetBounds( YRES(2) * m_flScale, height-YRES(17), YRES(7), YRES(7) );
			m_pAmmoCount2Label->SetBounds( YRES(9) * m_flScale, height-YRES(18), YRES(18), YRES(10) );
			m_pAmmoBGLabel->SetBounds( 0, height-YRES(20), nBGWidth, height-YRES(8) );
		}
		else
		{
			m_pAmmoCount1Label->SetBounds( YRES(2) * m_flScale, height-YRES(11), YRES(16), YRES(10) );
			m_pAmmoBGLabel->SetBounds( 0, height-YRES(12), nBGWidth, height-YRES(12) );
		}
	}
	else
	{
		m_pAmmoBGLabel->SetVisible( false );
		m_pAmmoImage1Panel->SetVisible( false );
	}
}

void InventoryItemPanel::UpdateAttributes( CASWScriptCreatedItem *pItem )
{
	if ( !pItem )
		return;

	int iNumAttrib = ( ( m_bIsIdentified || m_bForceIdentified ) ? pItem->GetNumAttributes() : 0 );
	m_nNumActiveAttrib = 0;

	for ( int i = 0; i < iNumAttrib; i++ )
	{
		CScriptCreatedAttribute *pAttribute = pItem->GetAttribute(i);

		if ( !pAttribute )
			continue;

		// Don't include hidden attributes in the description
		if ( pAttribute->GetStaticData()->m_bHidden )
			continue;

		m_pAttribDots[m_nNumActiveAttrib]->SetDrawColor( ASWGameRules()->GetAttributeColoring( pAttribute ) );
		m_pAttribDots[m_nNumActiveAttrib]->SetVisible( true );

		m_nNumActiveAttrib++;
	}

	for ( int i = m_nNumActiveAttrib; i < ASW_MAX_ATTRIBUTES_ON_ITEM; i++ )
	{
		m_pAttribDots[i]->SetVisible( false );
	}
}

void InventoryItemPanel::PerformLayout()
{
	BaseClass::PerformLayout();

	UpdateKeyBindings();

	int height = YRES( ASW_ITEM_PANEL_HEIGHT );
	int width = YRES( ASW_ITEM_PANEL_WIDTH );

	if ( m_bZoomSquare )
	{
		width = height;
	}

	int y_pos = -YRES(2);
	if ( ASWInput() && !ASWInput()->InventoryModeActive() && m_bIsInEquipPanel )
	{
		C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
		if ( pPlayer )
		{
			C_ASW_Marine *pMarine = pPlayer->GetMarine();
			if ( pMarine )
			{
				C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();
				if ( pWeapon )
				{
					if ( m_bIsActiveWeapon )
					{
						height *= 1.2;
						width *= 1.2;
						y_pos = -YRES(3);
					}
					else
					{
						// if there is an active weapon, scale the other slots down
						width = ( ( ((GetEndInventoryEquipSlot()+1)*width) - (width*1.25) ) / GetEndInventoryEquipSlot() );
						//width *= mult;
					}
				}
			}
		}
	}

	height *= m_flScale;
	width *= m_flScale;
	y_pos *= m_flScale;

	SetSize( width, height );

	if ( m_bZoomSquare )
	{
		m_pItemImagePanel->SetBounds( -YRES(1) * m_flScale - width * 0.5f, y_pos, width * 2 + YRES(2) * m_flScale, -YRES(1) * m_flScale - height * 0.5f );
	}
	else if ( m_bExtraItem || m_bIsAmmo )
	{
		m_pItemImagePanel->SetBounds( (width * 0.5f)-(height * 0.5f), 0, height, height );
	}
	else
	{
		m_pItemImagePanel->SetBounds( -YRES(1) * m_flScale, y_pos, width + YRES(2) * m_flScale, height + YRES(2) * m_flScale );
		//m_pItemImagePanel->SetBounds( YRES( 20 ), YRES(2), (height * 2)-YRES(1), height-YRES(1) );
	}

	if ( m_pItemModelPanel )
	{
		m_pItemModelPanel->SetBounds( 0, 0, width, height );
	}

	m_pSuitSlotLabel->SetBounds( 0, height - YRES(9) * m_flScale, width - YRES(2) * m_flScale, height );

	if ( m_pBackgroundImagePanel )
	{
		int bgsize = width - YRES(10) * m_flScale;
		if ( m_iSuitUpgradeSlot != -1 )
		{
			if ( m_bZoomSquare )
			{
				m_pBackgroundImagePanel->SetBounds( -YRES(2) * m_flScale - width * 0.5f, y_pos, width * 2 + YRES(4) * m_flScale, (width * 2 + YRES(4) * m_flScale)*0.6 );
			}
			else
			{
				m_pBackgroundImagePanel->SetBounds( -YRES(2) * m_flScale, y_pos, width + YRES(4) * m_flScale, (width + YRES(4) * m_flScale)*0.6 );
			}
		}
		else if ( !( m_bIsIdentified || m_bForceIdentified ) )
		{
			m_pBackgroundImagePanel->SetBounds( ((width-height)/2)-YRES(2) * m_flScale, 0, height+YRES(4) * m_flScale, height );
		}
		else
		{
			m_pBackgroundImagePanel->SetBounds( (width/2)-(bgsize/2)-YRES(2) * m_flScale, (height/2)-(bgsize/2)-YRES(2) * m_flScale, bgsize+YRES(4) * m_flScale, bgsize+YRES(4) * m_flScale );
		}
	}

	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( m_hEntity.Get() );
	if ( pWeapon )
	{
		UpdateIconsAndInfo( static_cast<CASWScriptCreatedItem*>( pWeapon->GetAttributeContainer()->GetItem() ) );
	}

	int dotwidth = width / (ASW_MAX_ATTRIBUTES_ON_ITEM + 3);
	for ( int i=0; i<ASW_MAX_ATTRIBUTES_ON_ITEM; i++ )
	{
		m_pAttribDots[i]->SetBounds( YRES(1) + (dotwidth * i), YRES(1), dotwidth, dotwidth );
	}

	m_pItemLevelLabel->SetBounds( YRES(0), height - YRES(10) * m_flScale, YRES(10) * m_flScale, YRES(10) * m_flScale );
	m_pItemLevelBgImage->SetBounds( -YRES(3), height - YRES(11.5) * m_flScale, YRES(16) * m_flScale, YRES(16) * m_flScale );
	m_pItemLevelBgImage->SetImage( "hud/tooltip/icon_level_bg.vmt" );
}

void InventoryItemPanel::OnThink()
{
	BaseClass::OnThink();

	if ( m_pItemModelPanel && asw_inventory_use_models.GetBool() )
	{
		QAngle angRot = vec3_angle;
		Vector vecPos = vec3_origin;
		matrix3x4_t cameraMatrix;

		if ( m_pItemModelPanel->GetAttachment( "camera", cameraMatrix ) )
		{
			MatrixAngles( cameraMatrix, angRot, vecPos );		
			//angRot[PITCH] += 90;
			//angRot[ROLL] -= 90;
			angRot[PITCH] += 90;
			angRot[ROLL] -= 90;

			m_pItemModelPanel->SetCameraPositionAndAngles( vecPos, angRot );
			m_pItemModelPanel->SetModelAnglesAndPosition( vec3_angle, vec3_origin );
		}
		//else
		//{
		//	vecPos = Vector( 20.0, -60.0, 0.0 );
		//	angRot = QAngle( 0.0, 108.0, 0.0 );
		//}
	}

	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( m_hEntity.Get() );
	if ( pWeapon )
	{
		UpdateColors( static_cast<CASWScriptCreatedItem*>(pWeapon->GetAttributeContainer()->GetItem()) );
	}

}

bool InventoryItemPanel::MouseClick( int x, int y, bool bRightClick, bool bDown )
{
	if ( m_bDragable )
	{
		if ( ASWInput() && ASWInput()->InventoryModeActive() && bDown )
		{		
			CASWHudInventoryMode *pInventoryMode = GET_HUDELEMENT( CASWHudInventoryMode );
			if ( pInventoryMode )
			{
				if ( bRightClick) 
				{
					pInventoryMode->AutoUseInventoryItem( dynamic_cast<C_ASW_Weapon*>( GetItemEntity() ) );
				}
				else
				{
					pInventoryMode->StartedDraggingInventoryItem( this );
				}
				UpdateKeyBindings();
				return true;
			}
		}
	}
	else
	{
		if ( bRightClick )
		{
			CASWHudInventoryMode *pInventoryMode = GET_HUDELEMENT( CASWHudInventoryMode );
			if ( pInventoryMode )
			{
				// Drop weapon
				pInventoryMode->DraggedItemToWorld( this );
			}
		}
	}
	return false;
}

void InventoryItemPanel::OnMouseReleased( vgui::MouseCode code )
{
	// detect 360 controller presses
	if ( ASWInput() && ASWInput()->InventoryModeActive() && ASWInput()->ControllerModeActive() )
	{		
		CASWHudInventoryMode *pInventoryMode = GET_HUDELEMENT( CASWHudInventoryMode );
		if ( pInventoryMode )
		{
			if ( code == MOUSE_RIGHT )	// B button
			{
				// Drop weapon
				pInventoryMode->DraggedItemToWorld( this );
			}
			else			// A button
			{
				// if already dragging something around
				if ( pInventoryMode->m_pDraggingFromInventoryPanel )
				{
					pInventoryMode->FinishedDraggingItem( -1, -1 );
				}
				else
				{
					pInventoryMode->StartedDraggingInventoryItem( this );
				}
			}
			UpdateKeyBindings();
		}
	}
}

void InventoryItemPanel::UpdateKeyBindings()
{
	m_pKeyBindLabel->SetVisible(false);

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;
	C_ASW_Marine *pMarine = pPlayer->GetMarine();
	if ( !pMarine )
		return;
	C_ASW_Weapon *pWeapon = dynamic_cast<C_ASW_Weapon*>( GetItemEntity() );
	if ( !pWeapon )
		return;

	// bind the active weapon key to the key that you swap with
	if ( pWeapon == pMarine->GetActiveWeapon() )
	{
		Q_snprintf(m_szUseKeyText, sizeof(m_szUseKeyText), "%s", ASW_FindKeyBoundTo("asw_lastinv"));
		// copy the found key into wchar_t format (localize it if it's a token rather than a normal keyname)
		wchar_t keybuffer[24];
		if (m_szUseKeyText[0] == '#')
		{
			const wchar_t *pLocal = g_pVGuiLocalize->Find(m_szUseKeyText);
			if (pLocal)
				wcsncpy(keybuffer, pLocal, 24);
			else
				g_pVGuiLocalize->ConvertANSIToUnicode(m_szUseKeyText, keybuffer, sizeof(keybuffer));
		}
		else
			g_pVGuiLocalize->ConvertANSIToUnicode(m_szUseKeyText, keybuffer, sizeof(keybuffer));

		m_pKeyBindLabel->SetText( keybuffer );			
		// size and set visible the keybinding labels
		m_pKeyBindLabel->SetBounds( GetWide()-YRES(7) * m_flScale, 0, YRES(7) * m_flScale, YRES(7) * m_flScale );
		m_pKeyBindLabel->SetVisible(true);
		return;
	}
}

bool InventoryItemPanel::IsEmptyPanel( void )
{
	return ( m_GlobalIndex == INVALID_ITEM_ID );
}

void InventoryItemPanel::SetForceIdentified( bool bIdentified )
{
	m_bForceIdentified = bIdentified;
}


void InventoryItemPanel::DisplaySelectOverlay( void )
{
	new CASWSelectOverlayPulse( this );
}


//-----------------------------------------------------------------------------
//	CASWSelectOverlayPulse
// 
//	creates a highlight pulse over the panel of an offhand item that has just been used
//
//-----------------------------------------------------------------------------
CASWSelectOverlayPulse::CASWSelectOverlayPulse( vgui::Panel* pParent )
{
	SetPaintBackgroundEnabled( false );
	m_pParent = NULL;
	m_bStarted = false;
	m_fScale = 1.1;

	if ( pParent )
	{
		m_pParent = pParent;
		SetParent( pParent->GetParent() );
		Initialize();
	}
	else
	{
		MarkForDeletion();
		SetVisible( false );
	}
}

CASWSelectOverlayPulse::~CASWSelectOverlayPulse()
{
}

void CASWSelectOverlayPulse::Initialize()
{
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);	

	m_pOverlayLabel = new vgui::ImagePanel( this, "SelectOverlayImage" );

	m_fStartTime = gpGlobals->curtime;

	int x, y;
	m_pParent->GetPos( x, y );

	int w, h;
	m_pParent->GetSize( w, h );

	SetSize( w * m_fScale, h * m_fScale );
	SetPos( x - ( GetWide() - w ) / 2, y - ( GetTall() - h ) / 2 );
	SetZPos( 100 );

	if ( m_pOverlayLabel )
	{
		m_pOverlayLabel->SetImage( "inventory/item_select_glow" );
		//m_pOverlayLabel->SetImage( "circle" );
		m_pOverlayLabel->SetShouldScaleImage( true );
		m_pOverlayLabel->SetAlpha( 255 );
		//m_pOverlayLabel->SetPos( ((w*m_fScale)*0.25), ((h*m_fScale)*0.25) );
		//m_pOverlayLabel->SetSize( w, h );
		m_pOverlayLabel->SetPos( 0, 0 );
		m_pOverlayLabel->SetSize( w * m_fScale, h * m_fScale );

		m_bStarted = true;
	}
}

//-----------------------------------------------------------------------------
// Purpose: Delete panel when highlight has faded out
//-----------------------------------------------------------------------------
void CASWSelectOverlayPulse::OnThink()
{
	if ( m_pOverlayLabel && gpGlobals->curtime > m_fStartTime )
	{
		if ( m_bStarted )
		{
			//int x, y;
			//m_pOverlayLabel->GetPos( x, y );
			//int w, h;
			//m_pOverlayLabel->GetSize( w, h );
			//int wp, hp;
			//m_pOverlayLabel->GetParent()->GetSize( wp, hp );

			m_bStarted = false;
			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "alpha", 255,		0.0, 0.2f, vgui::AnimationController::INTERPOLATOR_ACCEL );
			vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "alpha",	0,		0.21, 1.0f, vgui::AnimationController::INTERPOLATOR_DEACCEL );

			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "xpos",	0,			0,		0.3f, vgui::AnimationController::INTERPOLATOR_ACCEL );
			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "wide",	wp,			0,		0.3f, vgui::AnimationController::INTERPOLATOR_ACCEL );
			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "ypos",	0,			0,		0.3f, vgui::AnimationController::INTERPOLATOR_LINEAR );
			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "tall",	hp,			0,		0.3f, vgui::AnimationController::INTERPOLATOR_LINEAR );

			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "xpos",	x,			0.32,	0.6f, vgui::AnimationController::INTERPOLATOR_DEACCEL );
			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "wide",	w,			0.32,	0.6f, vgui::AnimationController::INTERPOLATOR_DEACCEL );
			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "ypos",	y,			0.32,	0.6f, vgui::AnimationController::INTERPOLATOR_LINEAR );
			//vgui::GetAnimationController()->RunAnimationCommand( m_pOverlayLabel, "tall",	h,			0.32,	0.6f, vgui::AnimationController::INTERPOLATOR_LINEAR );

		}
		else if ( m_pOverlayLabel->GetAlpha() <= 0 )
		{
			MarkForDeletion();
			SetVisible( false );
		}
	}
}