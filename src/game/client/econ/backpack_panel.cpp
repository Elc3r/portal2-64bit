//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//


#include "cbase.h"
#include "backpack_panel.h"
#include "item_confirm_delete_dialog.h"
#include "vgui/isurface.h"
#include "gamestringpool.h"
#include "iclientmode.h"
#include "econ_item_inventory.h"
#include "ienginevgui.h"
#include <vgui/ilocalize.h>
#include "vgui_controls/textimage.h"
#include "vgui_controls/checkbutton.h"
#include "vgui_controls/combobox.h"
#include "vgui_controls/scalableimagepanel.h"
#include "vgui/iinput.h"
#include "econ/tool_items/tool_items.h"
#include "econ_gcmessages.h"
#include "item_style_select_dialog.h"
#include "econ_item_system.h"
#include "econ_item_tools.h"
#include "econ_ui.h"
#include "gc_clientsystem.h"
#include "econ_store.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

// Do we want to allow users to delete the "this item crafted by..." string? To disable, #define to 0.
#define ALLOW_REMOVE_MAKERS_MARK		1

// Do we want to allow users to delete the "Fancyhat #1" numbering? To disable, #define to 0.
// People keep getting surprised/screwed over by the ability to remove the craft index, so it's disabled by default.
#define ALLOW_REMOVE_CRAFT_COUNT		0


void UseConsumableItem( CEconItemView *pItem, vgui::Panel* pParent );

const ItemSortTypeData_t g_BackpackSortTypes[] =
{
	{ "#Backpack_SortBy_Header",		kGCItemSort_NoSort },
	{ "#Backpack_SortBy_Rarity",		kGCItemSort_SortByRarity },
	{ "#Backpack_SortBy_Type",			kGCItemSort_SortByType },
	{ "#Backpack_SortBy_Class",			kTFGCItemSort_SortByClass },
	{ "#Backpack_SortBy_Slot",			kTFGCItemSort_SortBySlot },
};

// Array of borders for rarities. Three borders for each rarity: Base, Mouseover, and Selected
const char *g_szItemBorders[][3] =
{
	{ "BackpackItemBorder",				"BackpackItemMouseOverBorder",				"BackpackItemSelectedBorder" },		// AE_NORMAL = 0
	{ "BackpackItemBorder_1",			"BackpackItemMouseOverBorder_1",			"BackpackItemSelectedBorder" },		// AE_RARITY1 = 1
	{ "BackpackItemBorder_2",			"BackpackItemMouseOverBorder_2",			"BackpackItemSelectedBorder" },		// AE_RARITY2 = 2
	{ "BackpackItemBorder_Vintage",		"BackpackItemMouseOverBorder_Vintage",		"BackpackItemSelectedBorder" },		// AE_VINTAGE = 3
	{ "BackpackItemBorder_3",			"BackpackItemMouseOverBorder_3",			"BackpackItemSelectedBorder" },		// AE_RARITY3
	{ "BackpackItemBorder_4",			"BackpackItemMouseOverBorder_4",			"BackpackItemSelectedBorder" },		// AE_RARITY4
	{ "BackpackItemBorder_Unique",		"BackpackItemMouseOverBorder_Unique",		"BackpackItemSelectedBorder" },		// AE_UNIQUE
	{ "BackpackItemBorder_Community",	"BackpackItemMouseOverBorder_Community",	"BackpackItemSelectedBorder" },		// AE_COMMUNITY
	{ "BackpackItemBorder_Developer",	"BackpackItemMouseOverBorder_Developer",	"BackpackItemSelectedBorder" },		// AE_DEVELOPER
	{ "BackpackItemBorder_SelfMade",	"BackpackItemMouseOverBorder_SelfMade",		"BackpackItemSelectedBorder" },		// AE_SELFMADE
	{ "BackpackItemBorder_Customized",	"BackpackItemMouseOverBorder_Customized",	"BackpackItemSelectedBorder" },		// AE_CUSTOMIZED
	{ "BackpackItemBorder_Strange",		"BackpackItemMouseOverBorder_Strange",		"BackpackItemSelectedBorder" },		// AE_STRANGE
	{ "BackpackItemBorder_Completed",	"BackpackItemMouseOverBorder_Completed",	"BackpackItemSelectedBorder" },		// AE_COMPLETED
	{ "BackpackItemBorder_4",			"BackpackItemMouseOverBorder_4",			"BackpackItemSelectedBorder" },		// AE_HAUNTED
};

COMPILE_TIME_ASSERT( ARRAYSIZE(g_szItemBorders) == AE_MAX_TYPES );

typedef bool (* RefurbishablePropertyShouldDisplayFunc_t)( CEconItemAttribute *pEconItemAttr );

#if ALLOW_REMOVE_CRAFT_COUNT
static bool HasDisplayedCraftCountIndex ( CEconItemAttribute *pEconItemAttr )
{
	extern bool ShouldDisplayCraftCounterValue( int iValue );

	return ShouldDisplayCraftCounterValue( pEconItemAttr->GetIntValue() );
}
#endif // ALLOW_REMOVE_CRAFT_COUNT

static bool HasPaint ( CEconItemView *pEconItemView, const char *szAttrName, RefurbishablePropertyShouldDisplayFunc_t pShouldDisplayFunc )
{
	CEconItemAttribute *pEconItemAttr = pEconItemView->GetAttributeByClass( "set_item_tint_rgb" );
	if ( !pEconItemAttr )
	{
		pEconItemAttr = pEconItemView->GetAttributeByClass( "set_item_tint_rgb_2" );
		if ( !pEconItemAttr )
		{
			return false;
		}
	}

	if ( pShouldDisplayFunc && !(*pShouldDisplayFunc)( pEconItemAttr ) )
		return false;

	return true;
}

static bool HasCustomAttribute ( CEconItemView *pEconItemView, const char *szAttrName, RefurbishablePropertyShouldDisplayFunc_t pShouldDisplayFunc )
{
	CEconItemAttribute *pEconItemAttr = pEconItemView->GetAttributeByClass( (const char *)szAttrName );
	if ( !pEconItemAttr )
		return false;

	if ( pShouldDisplayFunc && !(*pShouldDisplayFunc)( pEconItemAttr ) )
		return false;

	return true;
}

static bool HasSOCCustomName ( CEconItemView *pEconItemView, const char *, RefurbishablePropertyShouldDisplayFunc_t )
{
	return pEconItemView->GetSOCData() && pEconItemView->GetSOCData()->GetCustomName();
}

static bool HasSOCCustomDesc ( CEconItemView *pEconItemView, const char *, RefurbishablePropertyShouldDisplayFunc_t )
{
	return pEconItemView->GetSOCData() && pEconItemView->GetSOCData()->GetCustomDesc();
}

typedef bool (* HasRefurbishablePropertyFunc_t)( CEconItemView *pEconItemView, const char *pArg, RefurbishablePropertyShouldDisplayFunc_t pShouldDisplayFunc );

enum EItemCustomizationRemoveType
{
	kCustomizationRemove_Paint,
	kCustomizationRemove_Name,
	kCustomizationRemove_Desc,
	kCustomizationRemove_CustomTexture,
	kCustomizationRemove_MakersMark,
	kCustomizationRemove_UniqueCraftIndex,
};

struct RefurbishableProperty
{
	HasRefurbishablePropertyFunc_t m_pFunc;
	RefurbishablePropertyShouldDisplayFunc_t m_pShouldDisplayFunc;
	const char *m_szArg;
	const char *m_szDialogTitle;
	const char *m_szDialogDesc;
	EItemCustomizationRemoveType m_eRemovalType;
};

static RefurbishableProperty g_szRemoveableAttributes[] =
{
	{ &HasSOCCustomName,	NULL,							NULL,							"#RefurbishItem_RemoveNameTitle",			"#RefurbishItem_RemoveName",			kCustomizationRemove_Name },			// does this item have a custom name?
	{ &HasSOCCustomDesc,	NULL,							NULL,							"#RefurbishItem_RemoveDescTitle",			"#RefurbishItem_RemoveDesc",			kCustomizationRemove_Desc },			// does this item have a custom description?

	{ &HasPaint,			NULL,							"set_item_tint_rgb",			"#RefurbishItem_RemovePaintTitle",			"#RefurbishItem_RemovePaint",			kCustomizationRemove_Paint },			// is this item painted?
	{ &HasCustomAttribute,	NULL,							"custom_texture_hi",			"#RefurbishItem_RemoveCustomTextureTitle",	"#RefurbishItem_RemoveCustomTexture",	kCustomizationRemove_CustomTexture },	// does this have a custom texture applied?

#if ALLOW_REMOVE_CRAFT_COUNT
	{ &HasCustomAttribute,	HasDisplayedCraftCountIndex,	"unique_craft_index",			"#RefurbishItem_RemoveCraftIndexTitle",		"#RefurbishItem_RemoveCraftIndex",		kCustomizationRemove_UniqueCraftIndex },// is this "Craft Bar #100"?
#endif // ALLOW_REMOVE_CRAFT_COUNT

#if ALLOW_REMOVE_MAKERS_MARK
	{ &HasCustomAttribute,	NULL,							"makers_mark_id",				"#RefurbishItem_RemoveMakersMarkTitle",		"#RefurbishItem_RemoveMakersMark",		kCustomizationRemove_MakersMark },		// was this item crafted by a specific dude?
#endif // ALLOW_REMOVE_MAKERS_MARK

	//"gifter account id",		// who gifted us this item? (will also remove "event date")
};

ConVar cl_showbackpackrarities( "cl_showbackpackrarities", "0", FCVAR_ARCHIVE, "Show item rarities within the backpack." );

ConVar tf_explanations_backpackpanel( "tf_explanations_backpackpanel", "0", FCVAR_ARCHIVE, "Whether the user has seen explanations for this panel." );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CBackpackPanel::CBackpackPanel( vgui::Panel *parent, const char *panelName ) : CBaseLoadoutPanel( parent, panelName )
{
	m_pNextPageButton = NULL;
	m_pPrevPageButton = NULL;
	m_pShowExplanationsButton = NULL;
	m_pCurPageLabel = NULL;
	m_pShowRarityCheckBox = NULL;
	m_pShowBaseItemsCheckbox = NULL;
	m_pDragToNextPageButton = NULL;
	m_pDragToPrevPageButton = NULL;
	m_flPreventDragPageSwitchUntil = 0;
	m_flStartExplanationsAt = 0;

	m_flMouseDownTime = 0;
	m_pItemDraggedFromPanel = NULL;
	m_iDraggedFromPage = 0;
	m_bMouseDownOnItemPanel = false;
	m_bDragging = false;
	m_iMouseDownX = m_iMouseDownY = 0;
	m_iCurrentBackpackPage = 0;

	m_pMouseDragItemPanel = vgui::SETUP_PANEL( new CItemModelPanel( this, "mousedragitempanel" ) );
	m_pDeleteButton = NULL;
	m_pCancelToolButton = NULL;
	m_pCraftButton = NULL;
	m_pUseButton = NULL;
	m_pStyleButton = NULL;
	m_pDetailsButton = NULL;
	m_bShowBaseItems = false;
	m_pConfirmDeleteDialog = NULL;
	m_pToolIcon = NULL;
	m_bInToolSelectionMode = false;

	CancelToolSelection();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	LoadControlSettings( GetResFile() );

	BaseClass::ApplySchemeSettings( pScheme );

	m_pDeleteButton = dynamic_cast<CExButton*>( FindChildByName("DeleteButton") );
	m_pCancelToolButton = dynamic_cast<CExButton*>( FindChildByName("CancelApplyToolButton") );
	m_pCraftButton = dynamic_cast<CExButton*>( FindChildByName("CraftButton") );
	m_pUseButton = dynamic_cast<CExButton*>( FindChildByName("UseButton") );
	m_pStyleButton = dynamic_cast<CExButton*>( FindChildByName("StyleButton") );
	m_pDetailsButton = dynamic_cast<CExButton*>( FindChildByName("DetailsButton") );
	m_pToolIcon = dynamic_cast<vgui::ScalableImagePanel*>( FindChildByName("tool_icon") );

	m_pNextPageButton = dynamic_cast<CExButton*>( FindChildByName("NextPageButton") );
	m_pPrevPageButton = dynamic_cast<CExButton*>( FindChildByName("PrevPageButton") );
	m_pShowExplanationsButton = dynamic_cast<CExButton*>( FindChildByName("ShowExplanationsButton") );
	m_pDragToNextPageButton = dynamic_cast<CExButton*>( FindChildByName("DragToNextPageButton") );
	m_pDragToPrevPageButton = dynamic_cast<CExButton*>( FindChildByName("DragToPrevPageButton") );
	m_pCurPageLabel = dynamic_cast<vgui::Label*>( FindChildByName("CurPageLabel") );
	m_pShowRarityCheckBox = dynamic_cast<vgui::CheckButton*>( FindChildByName( "ShowRarityCheckbox" ) );
	if ( m_pShowRarityCheckBox )
	{
		m_pShowRarityCheckBox->AddActionSignalTarget( this );
		m_pShowRarityCheckBox->SetSelected( cl_showbackpackrarities.GetBool() );
	}
	m_pShowBaseItemsCheckbox = dynamic_cast<vgui::CheckButton*>( FindChildByName( "ShowBaseItemsCheckbox" ) );
	if ( m_pShowBaseItemsCheckbox )
	{
		m_pShowBaseItemsCheckbox->AddActionSignalTarget( this );
		m_pShowBaseItemsCheckbox->SetSelected( m_bShowBaseItems );
	}

	m_pMouseDragItemPanel->SetBorder( pScheme->GetBorder("BackpackItemMouseOverBorder") );
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CBackpackPanel::AddNewItemPanel( int iPanelIndex )
{
	BaseClass::AddNewItemPanel( iPanelIndex );

	// Store a position for our new panel
	m_ItemModelPanelPos.AddToTail();
	m_ItemModelPanelPos[iPanelIndex].x = m_ItemModelPanelPos[iPanelIndex].y = 0;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
CItemModelPanel *CBackpackPanel::GetItemPanelAtPos( int x, int y )
{
	if ( !m_pItemModelPanels.Count() )
		return NULL;

	int iW = m_pItemModelPanels[0]->GetWide();
	int iH = m_pItemModelPanels[0]->GetTall();
	for ( int i = 0; i < m_ItemModelPanelPos.Count(); i++ )
	{
		if ( (x < m_ItemModelPanelPos[i].x) || (x > (m_ItemModelPanelPos[i].x + iW)) )
			continue;
		if ( (y < m_ItemModelPanelPos[i].y) || (y > (m_ItemModelPanelPos[i].y + iH)) )
			continue;
		return m_pItemModelPanels[i];
	}

	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CBackpackPanel::PositionItemPanel( CItemModelPanel *pPanel, int iIndex )
{
	int iCenter = GetWide() * 0.5;
	int iButtonX = (iIndex % GetNumColumns());
	int iButtonY = (iIndex / GetNumColumns());
	int iXPos = (iCenter + m_iItemBackpackOffcenterX) + (iButtonX * m_pItemModelPanels[iIndex]->GetWide()) + (m_flItemBackpackXDelta * iButtonX);
	int iYPos = m_iItemYPos + (iButtonY * m_pItemModelPanels[iIndex]->GetTall() ) + (m_flItemBackpackYDelta * iButtonY);

	m_pItemModelPanels[iIndex]->SetPos( iXPos, iYPos );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::PerformLayout( void ) 
{
	BaseClass::PerformLayout();

	for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
	{
		// Viewing the backpack. Layout all the buttons and hide the class image.
		m_pItemModelPanels[i]->SetVisible( true );
		m_pItemModelPanels[i]->SetNoItemText( "#SelectNoItemSlot" );

		PositionItemPanel( m_pItemModelPanels[i], i );

		// Cache off where we put the panel
		m_pItemModelPanels[i]->GetPos( m_ItemModelPanelPos[i].x, m_ItemModelPanelPos[i].y );
	}

	m_pNextPageButton->SetVisible( true );
	m_pPrevPageButton->SetVisible( true );
	m_pCurPageLabel->SetVisible( true );
	if ( m_pShowRarityCheckBox )
	{
		m_pShowRarityCheckBox->SetVisible( true );
	}

	m_pNextPageButton->SetEnabled( m_iCurrentBackpackPage < (GetNumPages()-1) );
	m_pPrevPageButton->SetEnabled( m_iCurrentBackpackPage > 0 );

	if ( !m_bDragging )
	{	
		if ( m_pDragToNextPageButton && m_pDragToPrevPageButton )
		{
			m_pDragToNextPageButton->SetVisible( false );
			m_pDragToPrevPageButton->SetVisible( false );
		}
	}

	if ( m_iDeleteButtonXPos && m_pDeleteButton )
	{
		int x,y;
		m_pDeleteButton->GetPos( x,y );
		m_pDeleteButton->SetPos( (GetWide() * 0.5) + m_iDeleteButtonXPos, y );
	}

	bool bShowActions = (!m_bItemsOnly && !m_bInToolSelectionMode);
	if ( m_pCraftButton )
	{
		m_pCraftButton->SetVisible( bShowActions );
	}
	if ( m_pUseButton )
	{
		m_pUseButton->SetVisible( bShowActions );
	}
	if ( m_pDetailsButton )
	{
		m_pDetailsButton->SetVisible( bShowActions );
	}
	if ( m_pStyleButton )
	{
		m_pStyleButton->SetVisible( bShowActions );
	}
	if ( m_pCancelToolButton )
	{
		m_pCancelToolButton->SetVisible( m_bInToolSelectionMode );
	}

	// Delete shows up in items only as well
	if ( m_pDeleteButton )
	{
		m_pDeleteButton->SetVisible( !m_bInToolSelectionMode && !m_bShowBaseItems );
	}

	if ( m_pShowExplanationsButton )
	{
		m_pShowExplanationsButton->SetVisible( !m_bItemsOnly );
	}
	if ( m_pShowBaseItemsCheckbox )
	{
		m_pShowBaseItemsCheckbox->SetVisible( !m_bItemsOnly );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::OnShowPanel( bool bVisible, bool bReturningFromArmory )
{
	if ( bVisible )
	{
		m_pMouseDragItemPanel->SetVisible( false );

		m_bShowBaseItems = false;
		if ( m_pShowBaseItemsCheckbox )
		{
			m_pShowBaseItemsCheckbox->SetSelected( m_bShowBaseItems );
		}

		if ( !bReturningFromArmory )
		{
			m_iCurrentBackpackPage = 0;
			CancelToolSelection();
		}
		RequestFocus();
	}
	else
	{
		if ( m_bDragging )
		{
			StopDrag( false );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::OnKeyCodeTyped( vgui::KeyCode code )
{
	if ( code == KEY_ESCAPE || code == STEAMCONTROLLER_B || code == STEAMCONTROLLER_START )
	{
		OnCommand( "back" );
	}
	else
	{
		BaseClass::OnKeyCodeTyped( code );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::OnKillFocus()
{
	RequestFocus();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::PostShowPanel( bool bVisible )
{
	if ( bVisible )
	{
		DeSelectAllBackpackItemPanels();
	}

	// If this is the first time we've opened the loadout, start the loadout explanations
	ConVar *pConVar = GetExplanationConVar();
	if ( bVisible && pConVar && !pConVar->GetBool() && ShouldShowExplanations() )
	{
		m_flStartExplanationsAt = Plat_FloatTime() + 0.5;
		vgui::ivgui()->AddTickSignal( GetVPanel() );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CBackpackPanel::GetNumPages( void )
{
	int iMaxItems = InventoryManager()->GetLocalInventory()->GetMaxItemCount();
	return (int)(ceil((float)iMaxItems / (float)BACKPACK_SLOTS_PER_PAGE));
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::AssignItemToPanel( CItemModelPanel *pPanel, int iIndex )
{
	pPanel->SetShowQuantity( true );
	int iBackpackPos = GetBackpackPosForPanelIndex(iIndex);
	if ( m_bShowBaseItems )
	{
		const CEconItemDefinition* pItemDef = NULL;

		int i = -1;
		const CEconItemSchema::ItemDefinitionMap_t& mapItems = GetItemSchema()->GetItemDefinitionMap();
		for ( int it = mapItems.FirstInorder(); it != mapItems.InvalidIndex(); it = mapItems.NextInorder( it ) )
		{
			if ( mapItems[it]->IsBaseItem() && !mapItems[it]->IsHidden() && ++i == iIndex )
			{
				pItemDef = mapItems[it];
				break;
			}
		}		
		if ( pItemDef )
		{
			CEconItemView baseItem;
			baseItem.Init( pItemDef->GetDefinitionIndex(), AE_UNIQUE, AE_USE_SCRIPT_VALUE, true );
			pPanel->SetItem( &baseItem );
		}
		else
		{
			pPanel->SetItem( NULL );
		}
	}
	else
	{		
		CEconItemView *pItemData = InventoryManager()->GetItemByBackpackPosition(iBackpackPos);
		pPanel->SetItem( pItemData );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::UpdateModelPanels( void )
{
	// We're showing the backpack. Show all the items in our inventory
	for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
	{
		m_pItemModelPanels[i]->SetShowEquipped( true );
		m_pItemModelPanels[i]->SetShowGreyedOutTooltip( true );
		AssignItemToPanel( m_pItemModelPanels[i], i );

		if ( !m_pItemModelPanels[i]->HasItem() && m_pItemModelPanels[i]->IsSelected() )
		{
			m_pItemModelPanels[i]->SetSelected( false );
			UpdateActionButtons();
		}

		SetBorderForItem( m_pItemModelPanels[i], false );
	}

	if ( m_bInToolSelectionMode && m_ToolSelectionItem.IsValid() )
	{
		wchar_t	wTemp[256];
		g_pVGuiLocalize->ConstructString( wTemp, sizeof( wTemp ), g_pVGuiLocalize->Find( "BackpackApplyTool" ), 1, m_ToolSelectionItem.GetItemName() );
		SetDialogVariable( "loadoutclass", wTemp );
	}
	else
	{
		SetDialogVariable( "loadoutclass", g_pVGuiLocalize->Find( "BackpackTitle" ) );
	}

	char szTmp[16];
	Q_snprintf(szTmp, 16, "%d/%d", m_iCurrentBackpackPage+1, GetNumPages() );
	SetDialogVariable( "backpackpage", szTmp );

	// Now layout again to position our item buttons 
	InvalidateLayout();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::OnItemPanelMousePressed( vgui::Panel *panel )
{
	CItemModelPanel *pItemPanel = dynamic_cast < CItemModelPanel * > ( panel );

	if ( pItemPanel && IsVisible() && pItemPanel->IsGreyedOut() == false && AllowDragging( pItemPanel ) )
	{
		m_flMouseDownTime = gpGlobals->curtime;
		m_iMouseDownX = m_iMouseDownY = 0;
		m_pItemDraggedFromPanel = pItemPanel;
		m_iDraggedFromPage = m_iCurrentBackpackPage;
		m_bDragging = false;
		m_bMouseDownOnItemPanel = true;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::OnMouseCaptureLost( void )
{
	if ( m_bDragging )
	{
		StopDrag( false );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::OnMouseReleased(vgui::MouseCode code)
{
	if ( code == MOUSE_LEFT )
	{
		if ( m_bDragging )
		{
			// When we're dragging, we have mouse capture, so the item panels aren't getting mouse input.
			// We need to find out what item panel we're over, and let it know.
			if ( m_pPrevDragOverItemPanel )
			{
				OnItemPanelMouseReleased( m_pPrevDragOverItemPanel );
			}
			else
			{
				StopDrag( false );
			}
		}
	}

	BaseClass::OnMouseReleased( code );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::OnConfirmDelete( KeyValues *data )
{
	// Delete all the selected item
	if ( data )
	{
		int iConfirmed = data->GetInt( "confirmed", 0 );
		if ( iConfirmed )
		{
			for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
			{
				if ( m_pItemModelPanels[i]->IsSelected() && m_pItemModelPanels[i]->HasItem() )
				{
					EconUI()->Gamestats_ItemTransaction( IE_ITEM_DELETED, m_pItemModelPanels[i]->GetItem() );
					InventoryManager()->DropItem( m_pItemModelPanels[i]->GetItem()->GetItemID() );
				}
			}
			DeSelectAllBackpackItemPanels();
		}
	}

	m_pConfirmDeleteDialog = NULL;

	// If we're embedded in the discard item panel, it needs to know we made room. Send a message to our parent that it can catch.
	PostMessage( GetParent(), new KeyValues("ConfirmDlgResult", "confirmed", 2 ) );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::OnItemPanelMouseReleased( vgui::Panel *panel )
{
	CItemModelPanel *pItemPanel = dynamic_cast < CItemModelPanel * > ( panel );

	if ( pItemPanel && IsVisible() )
	{
		if ( m_bInToolSelectionMode )
		{
			// They're selecting the item they'd like to apply a tool to
			if ( ApplyTool( this, &m_ToolSelectionItem, pItemPanel->GetItem() ) )
			{
				CancelToolSelection();
				UpdateModelPanels();
			}
		}
		else if ( !m_bDragging )
		{
			// If they're not holding down ctrl, deselect all existing selections
			if ( !vgui::input()->IsKeyDown(KEY_LCONTROL) && !vgui::input()->IsKeyDown(KEY_RCONTROL) )
			{
				DeSelectAllBackpackItemPanels();
			}

			// Quick clicks just select the item
			ToggleSelectBackpackItemPanel( pItemPanel );
		}
		else
		{
			int iPanelIndex = GetBackpackPositionForPanel( pItemPanel );
			if ( !CanDragTo(pItemPanel, iPanelIndex) )
			{
				StopDrag(false);
			}
			else
			{
				StopDrag( true );
				if ( (pItemPanel != m_pItemDraggedFromPanel || m_iDraggedFromPage != m_iCurrentBackpackPage) && m_pMouseDragItemPanel->HasItem() )
				{
					HandleDragTo( pItemPanel, iPanelIndex );
				}
				else if ( m_iDraggedFromPage == m_iCurrentBackpackPage )
				{
					m_pItemDraggedFromPanel->SetItem( m_pMouseDragItemPanel->GetItem() );
				}
			}
		}

		m_pItemDraggedFromPanel = NULL;
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CBackpackPanel::StartDrag( int x, int y )
{
	m_bDragging = true;
	HideMouseOverPanel();

	vgui::ivgui()->AddTickSignal( GetVPanel() );

	m_pMouseDragItemPanel->SetItem( m_pItemDraggedFromPanel->GetItem() );
	m_pMouseDragItemPanel->InvalidateLayout(true);

	m_pItemDraggedFromPanel->Dragged( true );

	// Calculate the mouse offset from the top left of the panel we're going to drag
	int iItemXPos;
	int iItemYPos;
	vgui::ipanel()->GetAbsPos( m_pItemDraggedFromPanel->GetVPanel(), iItemXPos, iItemYPos );
	int iMouseXPos;
	int iMouseYPos;
	vgui::ipanel()->GetAbsPos( GetVPanel(), iMouseXPos, iMouseYPos );
	iMouseXPos += x;
	iMouseYPos += y;
	m_iDragOffsetX = iMouseXPos - iItemXPos;
	m_iDragOffsetY = iMouseYPos - iItemYPos;
	m_flPreventDragPageSwitchUntil = 0;

	// Ensure the image is always under the cursor. Catches cases where they start dragging and whip the mouse at high speed.
	if ( m_iDragOffsetX < 0 )
	{
		m_iDragOffsetX = 0;
	}
	else if ( m_iDragOffsetX > m_pItemDraggedFromPanel->GetWide() )
	{
		m_iDragOffsetX = m_pItemDraggedFromPanel->GetWide();
	}
	if ( m_iDragOffsetY < 0 )
	{
		m_iDragOffsetY = 0;
	}
	else if ( m_iDragOffsetY > m_pItemDraggedFromPanel->GetTall() )
	{
		m_iDragOffsetY = m_pItemDraggedFromPanel->GetTall();
	}

	m_pMouseDragItemPanel->SetVisible( true );

	m_pItemDraggedFromPanel->SetItem( NULL );
	SetBorderForItem( m_pItemDraggedFromPanel, false );
	m_pPrevDragOverItemPanel = NULL;

	vgui::input()->SetMouseCapture( GetVPanel() );

	if ( m_pDragToNextPageButton && m_pDragToPrevPageButton )
	{
		m_pDragToNextPageButton->SetVisible( m_iCurrentBackpackPage < (GetNumPages()-1) );
		m_pDragToPrevPageButton->SetVisible( m_iCurrentBackpackPage > 0 );
	}

	// play pickup sound
	CEconItemView *item = m_pMouseDragItemPanel->GetItem();
	if ( item && item->GetStaticData() && item->GetStaticData()->GetRawDefinition() )
	{
		KeyValues *soundKey = item->GetStaticData()->GetRawDefinition()->FindKey( "pickup_sound" );
		if ( soundKey )
		{
			const char *soundFilename = soundKey->GetString();
			if ( soundFilename )
			{
				vgui::surface()->PlaySound( soundFilename );
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CBackpackPanel::StopDrag( bool bSucceeded )
{
	if ( !m_pItemDraggedFromPanel )
		return;

	if ( !bSucceeded )
	{
		if ( m_iDraggedFromPage == m_iCurrentBackpackPage )
		{
			m_pItemDraggedFromPanel->SetItem( m_pMouseDragItemPanel->GetItem() );
		}
		m_pItemDraggedFromPanel = NULL;
	}

	m_pMouseDragItemPanel->SetVisible( false );
	m_bDragging = false;

	vgui::input()->SetMouseCapture( NULL );

	if ( m_pDragToNextPageButton && m_pDragToPrevPageButton )
	{
		m_pDragToNextPageButton->SetVisible( false );
		m_pDragToPrevPageButton->SetVisible( false );
	}

	// play drop sound
	CEconItemView *item = m_pMouseDragItemPanel->GetItem();
	if ( item && item->GetStaticData() && item->GetStaticData()->GetRawDefinition() )
	{
		KeyValues *soundKey = item->GetStaticData()->GetRawDefinition()->FindKey( "drop_sound" );
		const char *soundFilename = soundKey ? soundKey->GetString() : "ui/item_default_drop.wav";
		vgui::surface()->PlaySound( soundFilename );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
int CBackpackPanel::GetBackpackPositionForPanel( CItemModelPanel *pItemPanel )
{
	for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
	{
		if ( m_pItemModelPanels[i] == pItemPanel  )
			return i;
	}
	return -1;
}



//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CBackpackPanel::HandleDragTo( CItemModelPanel *pItemPanel, int iPanelIndex )
{
	// Find the position based on the panel we're dragging to
	if ( iPanelIndex != -1 )
	{
		// If the current panel is selected, unselect it
		if ( m_pItemModelPanels[iPanelIndex]->IsSelected() )
		{
			ToggleSelectBackpackItemPanel( m_pItemModelPanels[iPanelIndex] );
		}
		if ( m_pItemDraggedFromPanel->IsSelected() )
		{
			ToggleSelectBackpackItemPanel( m_pItemDraggedFromPanel );
		}

		// We "move" the items in the backpack immediately, because when the messages come back 
		// from steam they'll fix the positions if the move fails for some reason.
		CEconItemView *pItem = NULL;
		if ( m_pItemModelPanels[iPanelIndex]->HasItem() )
		{
			// We need to copy it because it's about to get stomped by the other item
			pItem = new CEconItemView( *m_pItemModelPanels[iPanelIndex]->GetItem() );
		}
		m_pItemModelPanels[iPanelIndex]->SetItem( m_pMouseDragItemPanel->GetItem() );

		if ( m_iDraggedFromPage == m_iCurrentBackpackPage )
		{
			m_pItemDraggedFromPanel->SetItem( pItem );
		}

		if ( pItem )
		{
			delete pItem;
		}

		// Tell the inventory to move the item
		// Translate it to the right page
		iPanelIndex = GetBackpackPosForPanelIndex( iPanelIndex );
		InventoryManager()->MoveItemToBackpackPosition( m_pMouseDragItemPanel->GetItem(), iPanelIndex );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CBackpackPanel::OnTick( void )
{
	BaseClass::OnTick();

	bool bNeedsTick = false;
	if ( m_flStartExplanationsAt && m_flStartExplanationsAt < Plat_FloatTime() )
	{
		m_flStartExplanationsAt = 0;

		if ( ShouldShowExplanations() )
		{
			ConVar *pConVar = GetExplanationConVar();
			if ( pConVar )
			{
				pConVar->SetValue( 1 );
			}

			CExplanationPopup *pPopup = dynamic_cast<CExplanationPopup*>( FindChildByName("StartExplanation") );
			if ( pPopup )
			{
				pPopup->Popup();
			}
		}
	}
	else
	{
		bNeedsTick = true;
	}

	// To handle page movement while holding the mouse still over the page buttons, 
	// we need to keep calling OnCursorMoved() whenever we're dragging.
	if ( m_bDragging && m_pMouseDragItemPanel && m_pItemDraggedFromPanel && IsVisible() )
	{
		int mx,my;
		vgui::input()->GetCursorPos( mx, my );
		ScreenToLocal( mx, my );
		OnCursorMoved( mx,my );

		bNeedsTick = true;
	}

	if ( !bNeedsTick && !NeedsDerivedTickSignal() )
	{
		vgui::ivgui()->RemoveTickSignal( GetVPanel() );
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CBackpackPanel::OnCursorMoved( int x, int y )
{
	if ( !m_pItemDraggedFromPanel )
		return;

	if ( m_bDragging && m_pMouseDragItemPanel )
	{
		m_pMouseDragItemPanel->SetPos( x - m_iDragOffsetX, y - m_iDragOffsetY );

		// When we're dragging, we have mouse capture, so the item panels aren't getting mouse input.
		// We need to find out what item panel we're over, and let it know.

		if ( m_flPreventDragPageSwitchUntil < Plat_FloatTime() )
		{
			// First, are we over the page turning areas?
			bool bDragNext = false;
			if ( m_pDragToNextPageButton && m_pDragToNextPageButton->IsVisible() )
			{
				int iDragX, iDragY;
				m_pDragToNextPageButton->GetPos( iDragX, iDragY );
				bDragNext = ( x >= iDragX && x <= (iDragX + m_pDragToNextPageButton->GetWide() ) );
			}
			if ( !bDragNext && m_pNextPageButton && m_pNextPageButton->IsEnabled() )
			{
				int iDragX, iDragY;
				m_pNextPageButton->GetPos( iDragX, iDragY );
				bDragNext = ( x >= iDragX && x <= (iDragX + m_pNextPageButton->GetWide()) && y >= iDragY && y <= (iDragY + m_pNextPageButton->GetTall()) );
			}
			if ( bDragNext )
			{
				OnCommand( "nextpage" );
				m_flPreventDragPageSwitchUntil = Plat_FloatTime() + 0.5;
				if ( m_pDragToNextPageButton && m_pDragToPrevPageButton )
				{
					m_pDragToNextPageButton->SetVisible( m_iCurrentBackpackPage < (GetNumPages()-1) );
					m_pDragToPrevPageButton->SetVisible( m_iCurrentBackpackPage > 0 );
				}
				return;
			}

			bool bDragPrev = false;
			if ( m_pDragToPrevPageButton && m_pDragToPrevPageButton->IsVisible() )
			{
				int iDragX, iDragY;
				m_pDragToPrevPageButton->GetPos( iDragX, iDragY );
				bDragPrev = ( x >= iDragX && x <= (iDragX + m_pDragToPrevPageButton->GetWide() ) );
			}
			if ( !bDragPrev && m_pPrevPageButton && m_pPrevPageButton->IsEnabled() )
			{
				int iDragX, iDragY;
				m_pPrevPageButton->GetPos( iDragX, iDragY );
				bDragPrev = ( x >= iDragX && x <= (iDragX + m_pPrevPageButton->GetWide()) && y >= iDragY && y <= (iDragY + m_pPrevPageButton->GetTall()) );
			}
			if ( bDragPrev )
			{
				OnCommand( "prevpage" );
				m_flPreventDragPageSwitchUntil = Plat_FloatTime() + 0.5;
				if ( m_pDragToNextPageButton && m_pDragToPrevPageButton )
				{
					m_pDragToNextPageButton->SetVisible( m_iCurrentBackpackPage < (GetNumPages()-1) );
					m_pDragToPrevPageButton->SetVisible( m_iCurrentBackpackPage > 0 );
				}
				return;
			}
		}

		CItemModelPanel *pOverPanel = GetItemPanelAtPos( x, y );
		if ( m_pPrevDragOverItemPanel != pOverPanel )
		{
			if ( m_pPrevDragOverItemPanel )
			{
				OnItemPanelExited( m_pPrevDragOverItemPanel );
			}

			m_pPrevDragOverItemPanel = pOverPanel;

			if ( m_pPrevDragOverItemPanel )
			{
				OnItemPanelEntered( m_pPrevDragOverItemPanel );
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CBackpackPanel::OnItemPanelCursorMoved( int x, int y )
{
	if ( !m_pItemDraggedFromPanel )
		return;

	if ( !m_bDragging && m_pItemDraggedFromPanel->HasItem() && !m_bInToolSelectionMode )
	{
		// Don't drag instantly, so it's easy to select
		if ( (gpGlobals->curtime - m_flMouseDownTime) > 0.3 )
		{
			StartDrag( x,y );
		}
		else
		{
			if ( !m_iMouseDownX )
			{
				m_iMouseDownX = x;
				m_iMouseDownY = y;
			}
			else if ( abs(m_iMouseDownX - x) > XRES(10) || abs(m_iMouseDownY - y) > YRES(10) )
			{
				StartDrag( x,y );
			}
		}
	}

	OnCursorMoved( x, y );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::ToggleSelectBackpackItemPanel( CItemModelPanel *pPanel )
{
	if ( !AllowSelection() || pPanel->IsGreyedOut() )
		return;

	if ( pPanel->IsSelected() || !pPanel->HasItem() )
	{
		pPanel->SetSelected( false );
	}
	else
	{
		pPanel->SetSelected( true );
	}
	SetBorderForItem( pPanel, false );

	UpdateActionButtons();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::DeSelectAllBackpackItemPanels( void )
{
	for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
	{
		if ( m_pItemModelPanels[i]->IsSelected() )
		{
			m_pItemModelPanels[i]->SetSelected( false );
			SetBorderForItem( m_pItemModelPanels[i], false );
		}
	}

	UpdateActionButtons();

	if ( m_pUseButton )
	{
		m_pUseButton->SetEnabled( false );
	}

	if ( m_pStyleButton )
	{
		m_pStyleButton->SetEnabled( false );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::UpdateActionButtons( void )
{
	// Recalculate contextual button(s) enabled state
	CEconItemView *pSelectedItem = NULL;
	if ( !m_bShowBaseItems || !m_bInToolSelectionMode )
	{
		for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
		{
			if ( m_pItemModelPanels[i]->IsSelected() && m_pItemModelPanels[i]->HasItem() )
			{
				pSelectedItem = m_pItemModelPanels[i]->GetItem();
				break;
			}
		}
	}

	bool bEnabled = (pSelectedItem != NULL);
	if ( bEnabled )
	{
		CEconItem *pEconItem = pSelectedItem->GetSOCData();
		if ( pEconItem )
		{
			bEnabled = pEconItem->GetInUse() == false && !pEconItem->IsForeign();
		}
	}

	if ( m_pDeleteButton )
	{
		m_pDeleteButton->SetEnabled( bEnabled );

		if ( bEnabled )
		{
			SetXToRed( m_pDeleteButton );
		}
		else
		{
			m_pDeleteButton->GetTextImage()->ClearColorChangeStream();
		}
	}

	if ( m_pDetailsButton )
	{
		m_pDetailsButton->SetEnabled( bEnabled );
	}

	if ( m_pUseButton )
	{
		const char *pszUseButtonLabel = NULL;
		
		if ( pSelectedItem )
		{
			const IEconTool *pEconTool = pSelectedItem->GetItemDefinition()->GetEconTool();

			const bool bIsTool = pSelectedItem->GetStaticData()->IsTool() && (pEconTool != NULL);
			const bool bIsGCConsumable = ( ( pSelectedItem->GetStaticData()->GetCapabilities() & ITEM_CAP_USABLE_GC ) != 0 );

			if ( bIsTool )
			{
				Assert( pEconTool );

				pszUseButtonLabel = pEconTool->GetUseCommandLocalizationToken( pSelectedItem );
			}
			else if ( bIsGCConsumable )
			{
				pszUseButtonLabel = "#ConsumeItem";
			}
			else
			{
				bool bHasRemovableAttributes = false;

				for ( int i = 0; i < ARRAYSIZE( g_szRemoveableAttributes ); i++ )
				{
					if ( g_szRemoveableAttributes[i].m_pFunc( pSelectedItem, g_szRemoveableAttributes[i].m_szArg, g_szRemoveableAttributes[i].m_pShouldDisplayFunc ) )
					{
						bHasRemovableAttributes = true;
						break;
					}
				}

				if ( !bHasRemovableAttributes )
				{
					CEconItem *pSOCData = pSelectedItem->GetSOCData();
					bHasRemovableAttributes = pSOCData && (pSOCData->GetCustomName() != NULL || pSOCData->GetCustomDesc() != NULL);
				}

				if ( bHasRemovableAttributes )
				{
					pszUseButtonLabel = "#RefurbishItem";
				}
			}
		}

		if ( pszUseButtonLabel )
		{
			m_pUseButton->SetEnabled( true );
			m_pUseButton->SetText( g_pVGuiLocalize->Find( pszUseButtonLabel ) );
		}
		else
		{
			m_pUseButton->SetEnabled( false );
			m_pUseButton->SetText( g_pVGuiLocalize->Find( "#NoAction" ) );
		}
	}

	if ( m_pStyleButton )
	{
		if ( pSelectedItem && pSelectedItem->GetStaticData()->GetNumStyles() )
		{
			m_pStyleButton->SetEnabled( true );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: Called when text changes in combo box
//-----------------------------------------------------------------------------
void CBackpackPanel::OnTextChanged( KeyValues *data )
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::OnButtonChecked( KeyValues *pData )
{
	Panel *pPanel = reinterpret_cast<vgui::Panel *>( pData->GetPtr("panel") );
	
	if ( m_pShowBaseItemsCheckbox == pPanel )
	{
		SetShowBaseItems( m_pShowBaseItemsCheckbox->IsSelected() );
	}
	else if ( m_pShowRarityCheckBox == pPanel )
	{
		cl_showbackpackrarities.SetValue( m_pShowRarityCheckBox->IsSelected() );

		// Refresh all item borders
		for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
		{
			SetBorderForItem( m_pItemModelPanels[i], false );
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::OnCancelSelection( void )
{
	if ( m_pConfirmDeleteDialog )
	{
		m_pConfirmDeleteDialog->MarkForDeletion();
		m_pConfirmDeleteDialog = NULL;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const char *CBackpackPanel::GetGreyOutItemPanelReason( CItemModelPanel *pItemPanel )
{
	if ( m_bInToolSelectionMode )
	{
		bool bIsSelectedTool = (m_ToolSelectionItem.IsValid() && pItemPanel->HasItem()) ? (m_ToolSelectionItem == *pItemPanel->GetItem()) : false;
		if ( !bIsSelectedTool && !CEconSharedToolSupport::ToolCanApplyTo( &m_ToolSelectionItem, pItemPanel->GetItem() ) )
			return "#Econ_GreyOutReason_ToolCannotApply";
	}

	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::SetBorderForItem( CItemModelPanel *pItemPanel, bool bMouseOver )
{
	if ( !pItemPanel )
		return;

	const char *pszBorder = NULL;

	bool bIsSelectedTool = (m_ToolSelectionItem.IsValid() && pItemPanel->HasItem()) ? (m_ToolSelectionItem == *pItemPanel->GetItem()) : false;

	// Handle grey out
	const char *pszGreyOutReason = GetGreyOutItemPanelReason( pItemPanel );
	const bool bGreyOut = pszGreyOutReason != NULL;

	pItemPanel->SetGreyedOut( pszGreyOutReason );

	if ( m_bInToolSelectionMode && bIsSelectedTool )
	{
		// We're in tool application mode, and this panel is the tool being used
		pszBorder = "BackpackItemBorder_SelfMade";

		if ( m_pToolIcon )
		{
			int iX, iY;
			pItemPanel->GetPos( iX, iY );
			m_pToolIcon->SetPos( iX, iY );
			m_pToolIcon->SetVisible( true );
		}
	}
	else if ( bGreyOut )
	{
		pszBorder = "BackpackItemGrayedOut";
	}
	else
	{
		int iRarity = 0; //( pItemPanel->HasItem() && ( cl_showbackpackrarities.GetBool() || m_bForceShowBackpackRarities ) ) ? pItemPanel->GetItem()->GetItemQuality() : 0;
		if ( pItemPanel->IsSelected() )
		{
			pszBorder = g_szItemBorders[iRarity][2];
		}
		else if ( bMouseOver )
		{
			pszBorder = g_szItemBorders[iRarity][1];
		}
		else
		{
			pszBorder = g_szItemBorders[iRarity][0];
		}
	}

	vgui::IScheme *pScheme = vgui::scheme()->GetIScheme( GetScheme() );
	pItemPanel->SetBorder( pScheme->GetBorder( pszBorder ) );
}

//-----------------------------------------------------------------------------
class CTFRemoveItemCustomizationConfirmDialog : public CTFGenericConfirmDialog
{
	DECLARE_CLASS_SIMPLE( CTFRemoveItemCustomizationConfirmDialog, CTFGenericConfirmDialog );
public:
	CTFRemoveItemCustomizationConfirmDialog( int iRemovalSlot, CEconItemView *pItem, vgui::Panel *parent )
		: CTFGenericConfirmDialog( g_szRemoveableAttributes[iRemovalSlot].m_szDialogTitle,				// dialog title
								   g_szRemoveableAttributes[iRemovalSlot].m_szDialogDesc,				// dialog text
								   "#RefurbishItem_Yes",									// confirm button text
								   "#RefurbishItem_No",										// cancel button text
								   NULL,													// callback
								   parent )
	{
		m_iRemovalSlot = iRemovalSlot;
		m_pItem = pItem;
		m_type = g_szRemoveableAttributes[iRemovalSlot].m_eRemovalType;
	}

	virtual ~CTFRemoveItemCustomizationConfirmDialog() { }

	virtual void OnCommand( const char *command );

private:
	int m_iRemovalSlot;
	CEconItemView *m_pItem;
	EItemCustomizationRemoveType m_type;
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
template < typename tGCMessageType >
void SendTypedGCRemovalMessage( CEconItemView *pEconItemView, const char *szDesc, EGCItemMsg eItemMsg )
{
	EconUI()->Gamestats_ItemTransaction( IE_ITEM_REMOVED_ATTRIB, pEconItemView, szDesc );
	GCSDK::CGCMsg< tGCMessageType > msg( eItemMsg );
	msg.Body().m_unItemID = pEconItemView->GetItemID();
	GCClientSystem()->BSendMessage( msg );
}

void CTFRemoveItemCustomizationConfirmDialog::OnCommand( const char *command )
{
	BaseClass::OnCommand( command );

	// Did the user say "yes, remove this particular attribute"? If so, notify the GC. We can't
	// remove multiple attributes at a time because each removal will cause a new item to be created,
	// invalidating the item reference we've got in this dialog.
	if ( !Q_strnicmp( command, "confirm", 7 ) )
	{
		// remove the attribute
		switch( m_type )
		{
			case kCustomizationRemove_Paint:
				SendTypedGCRemovalMessage<MsgGCRemoveItemPaint_t>( m_pItem, "paint", k_EMsgGCRemoveItemPaint );
				break;

			case kCustomizationRemove_Name:
			{
				EconUI()->Gamestats_ItemTransaction( IE_ITEM_REMOVED_ATTRIB, m_pItem, "name" );
				GCSDK::CGCMsg< MsgGCRemoveItemName_t > msg( k_EMsgGCRemoveItemName );
				msg.Body().m_unItemID = m_pItem->GetItemID();
				msg.Body().m_bDescription = false;
				GCClientSystem()->BSendMessage( msg );
			}
			break;

			case kCustomizationRemove_Desc:
			{
				EconUI()->Gamestats_ItemTransaction( IE_ITEM_REMOVED_ATTRIB, m_pItem, "description" );
				GCSDK::CGCMsg< MsgGCRemoveItemName_t > msg( k_EMsgGCRemoveItemName );
				msg.Body().m_unItemID = m_pItem->GetItemID();
				msg.Body().m_bDescription = true;
				GCClientSystem()->BSendMessage( msg );
			}
			break;

			case kCustomizationRemove_CustomTexture:
				SendTypedGCRemovalMessage<MsgGCRemoveItemCustomTexture_t>( m_pItem, "custom_texture", k_EMsgGCRemoveCustomTexture );
				break;

#if ALLOW_REMOVE_MAKERS_MARK
			case kCustomizationRemove_MakersMark:
				SendTypedGCRemovalMessage<MsgGCRemoveItemMakersMark_t>( m_pItem, "makers_mark", k_EMsgGCRemoveMakersMark );
				break;
#endif // ALLOW_REMOVE_MAKERS_MARK
			
			case kCustomizationRemove_UniqueCraftIndex:
				SendTypedGCRemovalMessage<MsgGCRemoveItemUniqueCraftIndex_t>( m_pItem, "makers_mark", k_EMsgGCRemoveUniqueCraftIndex );
				break;

			default:
				AssertMsg( false, "Unknown item customization removal type!" );
				break;
		}
	}
	// The user said "no, leave it", so either they don't want to remove anything, or they just didn't
	// want to remove that attribute. If there are other attributes that we can remove, ask about them now.
	// As the original code said: "this is hacky, but otherwise we need to keep state in case they cancel
	// one, but want the other"
	else
	{
		for ( int i = m_iRemovalSlot + 1; i < ARRAYSIZE( g_szRemoveableAttributes ); i++ )
		{
			if ( g_szRemoveableAttributes[i].m_pFunc( m_pItem, g_szRemoveableAttributes[i].m_szArg, g_szRemoveableAttributes[i].m_pShouldDisplayFunc ) )
			{
				CTFGenericConfirmDialog *pDialog =
					vgui::SETUP_PANEL( new CTFRemoveItemCustomizationConfirmDialog( i,
																				    m_pItem,
																				    NULL ) );
				if ( pDialog )
				{
					pDialog->Show();
					break;
				}
			}
		}
	}

	SetVisible( false );
	MarkForDeletion();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::OnCommand( const char *command )
{
	if ( !Q_strnicmp( command, "nextpage", 8 ) )
	{
		if ( m_iCurrentBackpackPage < (GetNumPages()-1) )
		{
			if ( !m_bDragging )
			{
				DeSelectAllBackpackItemPanels();
			}

			if ( m_pToolIcon )
			{
				m_pToolIcon->SetVisible( false );
			}
			m_iCurrentBackpackPage++;
			UpdateModelPanels();
		}
		return;
	}
	else if ( !Q_strnicmp( command, "prevpage", 8 ) )
	{
		if ( m_iCurrentBackpackPage > 0 )
		{
			if ( !m_bDragging )
			{
				DeSelectAllBackpackItemPanels();
			}

			if ( m_pToolIcon )
			{
				m_pToolIcon->SetVisible( false );
			}
			m_iCurrentBackpackPage--;
			UpdateModelPanels();
		}
		return;
	}
	else if ( !Q_strnicmp( command, "deleteitem", 10 ) )
	{
		// Hide the mouseover panel
		HideMouseOverPanel();

		int iItemsToDelete = 0;
		for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
		{
			if ( m_pItemModelPanels[i]->IsSelected() && m_pItemModelPanels[i]->HasItem() )
			{
				iItemsToDelete++;
			}
		}

		// Bring up confirm dialog
		CConfirmDeleteItemDialog *pConfirm = vgui::SETUP_PANEL( new CConfirmDeleteItemDialog( this, ( iItemsToDelete > 1 ) ) );
		if ( pConfirm )
		{
			pConfirm->Show();

			m_pConfirmDeleteDialog = pConfirm;
		}
		return;
	}
	else if ( !Q_strnicmp( command, "showstyles", 10 ) )
	{
		HideMouseOverPanel();

		for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
		{
			if ( m_pItemModelPanels[i]->IsSelected() && m_pItemModelPanels[i]->HasItem() )
			{
				m_StyleSelectionItem = *m_pItemModelPanels[i]->GetItem();
				break;
			}
		}

		// Display the style selection dialog.
		CStyleSelectDialog *pStyle = vgui::SETUP_PANEL( new CStyleSelectDialog( this ) );
		if ( pStyle )
		{
			pStyle->Show();
		}

		return;
	}
	else if ( !Q_strnicmp( command, "useitem", 7 ) )
	{
		for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
		{
			if ( m_pItemModelPanels[i]->IsSelected() && m_pItemModelPanels[i]->HasItem() )
			{
				m_ToolSelectionItem = *m_pItemModelPanels[i]->GetItem();
				break;
			}
		}

		if ( m_ToolSelectionItem.IsValid() )
		{
			if ( m_ToolSelectionItem.GetStaticData()->GetCapabilities() & ITEM_CAP_USABLE_GC )
			{
				// a consumable item - use it directly from the backpack
#ifdef TF_CLIENT_DLL
				UseConsumableItem( &m_ToolSelectionItem, this );
#endif
			}
			else if ( m_ToolSelectionItem.GetStaticData()->IsTool() )
			{
				// Check if we actually have any items we can use this tool on
				bool bHasValidTargetItem = false;
				CPlayerInventory *pInv = InventoryManager()->GetLocalInventory();
				Assert( pInv );
				if ( pInv )
				{
					for ( int i = 0 ; i < pInv->GetItemCount() ; ++i )
					{
						CEconItemView *pItem = pInv->GetItem( i );
						if ( CEconSharedToolSupport::ToolCanApplyTo( &m_ToolSelectionItem, pItem ) )
						{
							bHasValidTargetItem = true;
							break;
						}
					}
				}

				if ( !bHasValidTargetItem )
				{
					ShowMessageBox( NULL, "#ToolNoTargetItems", "#GameUI_OK" );
					return;
				}

				m_bInToolSelectionMode = true;
				UpdateModelPanels();
			}
			else
			{
				for ( int i = 0; i < ARRAYSIZE( g_szRemoveableAttributes ); i++ )
				{
					if ( g_szRemoveableAttributes[i].m_pFunc( &m_ToolSelectionItem, g_szRemoveableAttributes[i].m_szArg, g_szRemoveableAttributes[i].m_pShouldDisplayFunc ) )
					{
						CTFGenericConfirmDialog *pDialog =
							vgui::SETUP_PANEL( new CTFRemoveItemCustomizationConfirmDialog( i,
																							&m_ToolSelectionItem,
																							NULL ) );
						if ( pDialog )
						{
							pDialog->Show();
							break;
						}
					}
				}
			}
		}
		return;
	}
	else if ( !Q_strnicmp( command, "showbackpackitems", 17 ) )
	{
		SetShowBaseItems( false );
		return;
	}
	else if ( !Q_strnicmp( command, "showbaseitems", 13 ) )
	{
		SetShowBaseItems( true );
		return;
	}
	else if ( !Q_strnicmp( command, "canceltool", 10 ) )
	{
		CancelToolSelection();
		UpdateModelPanels();
		return;
	}
	else if ( !Q_stricmp( command, "show_explanations" ) )
	{
		if ( !m_flStartExplanationsAt )
		{
			m_flStartExplanationsAt = Plat_FloatTime();
			vgui::ivgui()->AddTickSignal( GetVPanel() );
		}
		RequestFocus();
	}
	else if ( !Q_stricmp( command, "showdetails" ) )
	{
		for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
		{
			if ( m_pItemModelPanels[i]->IsSelected() && m_pItemModelPanels[i]->HasItem() )
			{
				OpenArmory( m_pItemModelPanels[i]->GetItem() );
				break;
			}
		}
		UpdateModelPanels();
		return;
	}

	BaseClass::OnCommand( command );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::OpenArmory( CEconItemView* item )
{
	PostMessage( GetParent()->GetParent()->GetParent(), new KeyValues("OpenArmoryDirect", "itemdef", item->GetItemIndex() ) );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::CancelToolSelection( void )
{
	m_bInToolSelectionMode = false;
	SetShowBaseItems( false );
	m_ToolSelectionItem.Invalidate();
	if ( m_pToolIcon )
	{
		m_pToolIcon->SetVisible( false );
	}
	DeSelectAllBackpackItemPanels();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CBackpackPanel::SetShowBaseItems( bool bShow )
{
	m_bShowBaseItems = bShow;
	m_iCurrentBackpackPage = 0;
	DeSelectAllBackpackItemPanels();
	if ( m_pToolIcon )
	{
		m_pToolIcon->SetVisible( false );
	}		
	UpdateModelPanels();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
ConVar *CBackpackPanel::GetExplanationConVar( void )
{
	return &tf_explanations_backpackpanel;
}
