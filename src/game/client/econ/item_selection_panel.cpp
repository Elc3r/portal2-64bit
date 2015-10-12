//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//


#include "cbase.h"
#include "item_selection_panel.h"
#include "vgui/isurface.h"
#include "c_tf_player.h"
#include "gamestringpool.h"
#include "iclientmode.h"
#include "tf_item_inventory.h"
#include "ienginevgui.h"
#include <vgui/ILocalize.h>
#include "vgui_controls/TextImage.h"
#include "vgui_controls/CheckButton.h"
#include "vgui_controls/ComboBox.h"
#include "vgui/IInput.h"
#include "item_model_panel.h"
#include "econ_item_constants.h"
#include "econ_item_system.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

const char *g_szEquipSlotHeader[LOADOUT_POSITION_COUNT] = 
{
	"#ItemSel_PRIMARY",		// LOADOUT_POSITION_PRIMARY = 0,
	"#ItemSel_SECONDARY",	// LOADOUT_POSITION_SECONDARY,
	"#ItemSel_MELEE",		// LOADOUT_POSITION_MELEE,
	"#ItemSel_PDA",			// LOADOUT_POSITION_GRENADE,	// Obsolete
	"#ItemSel_PDA",			// LOADOUT_POSITION_BUILDING,
	"#ItemSel_PDA",			// LOADOUT_POSITION_PDA,
	"#ItemSel_PDA",			// LOADOUT_POSITION_PDA2
	"#ItemSel_HEAD",		// LOADOUT_POSITION_HEAD
	"#ItemSel_MISC",		// LOADOUT_POSITION_MISC
	"#ItemSel_ACTION",		// LOADOUT_POSITION_ACTION
};

bool ItemHasBeenCustomized( CEconItemView *pItemData )
{
	int iRGB = pItemData->GetModifiedRGBValue();
	bool bHasCustomTexture = pItemData->GetCustomUserTextureID() != 0;

	CEconItem *pSOCData = pItemData->GetSOCData();
	bool bHasCustomName = pSOCData && pSOCData->GetCustomName() != NULL;
	bool bHasCustomDesc = pSOCData && pSOCData->GetCustomDesc() != NULL;

	return ( iRGB != 0 || bHasCustomTexture || bHasCustomName || bHasCustomDesc );
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CItemSelectionPanel::CItemSelectionPanel(Panel *parent) : CBaseLoadoutPanel(parent, "ItemSelectionPanel")
{
	m_iCurrentBackpackPage = 0;
	m_pSelectionItemModelPanelKVs = NULL;
	m_pDuplicateLabelKVs = NULL;
	m_bShowingEntireBackpack = false;
	m_iItemsInSelection = 0;

	m_bShowDuplicates = false;
	m_bForceBackpack = false;
	m_pShowBackpack = NULL;
	m_pShowSelection = NULL;
	m_pNextPageButton = NULL;
	m_pPrevPageButton = NULL;
	m_pCurPageLabel = NULL;
	m_pNoItemsInSelectionLabel = NULL;
	m_bGotMousePressed = false;

	m_DuplicateCounts.SetLessFunc( DefLessFunc( DuplicateCountsMap_t::KeyType_t ) );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CItemSelectionPanel::~CItemSelectionPanel()
{
	if ( m_pSelectionItemModelPanelKVs )
	{
		m_pSelectionItemModelPanelKVs->deleteThis();
		m_pSelectionItemModelPanelKVs = NULL;
	}
	if ( m_pDuplicateLabelKVs )
	{
		m_pDuplicateLabelKVs->deleteThis();
		m_pDuplicateLabelKVs = NULL;
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( GetSchemeFile() );

	m_pNoItemsInSelectionLabel = dynamic_cast<vgui::Label*>( FindChildByName("NoItemsLabel") );
	m_pShowBackpack = dynamic_cast<CExButton*>( FindChildByName("ShowBackpack") );
	m_pShowSelection = dynamic_cast<CExButton*>( FindChildByName("ShowSelection") );
	m_pNextPageButton = dynamic_cast<CExButton*>( FindChildByName("NextPageButton") );
	m_pPrevPageButton = dynamic_cast<CExButton*>( FindChildByName("PrevPageButton") );
	m_pCurPageLabel = dynamic_cast<vgui::Label*>( FindChildByName("CurPageLabel") );

	UpdateModelPanels();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::ApplySettings( KeyValues *inResourceData )
{
	BaseClass::ApplySettings( inResourceData );

	KeyValues *pItemKV = inResourceData->FindKey( "modelpanels_selection_kv" );
	if ( pItemKV )
	{
		if ( m_pSelectionItemModelPanelKVs )
		{
			m_pSelectionItemModelPanelKVs->deleteThis();
		}
		m_pSelectionItemModelPanelKVs = new KeyValues("modelpanels_selection_kv");
		pItemKV->CopySubkeys( m_pSelectionItemModelPanelKVs );
	}

	KeyValues *pLabelKV = inResourceData->FindKey( "duplicatelabels_kv" );
	if ( pLabelKV )
	{
		if ( m_pDuplicateLabelKVs )
		{
			m_pDuplicateLabelKVs->deleteThis();
		}
		m_pDuplicateLabelKVs = new KeyValues("duplicatelabels_kv");
		pLabelKV->CopySubkeys( m_pDuplicateLabelKVs );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::ApplyKVsToItemPanels( void )
{
	BaseClass::ApplyKVsToItemPanels();

	if ( !m_bShowingEntireBackpack )
	{
		if ( m_pSelectionItemModelPanelKVs )
		{
			for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
			{
				m_pItemModelPanels[i]->ApplySettings( m_pSelectionItemModelPanelKVs );
				m_pItemModelPanels[i]->UpdatePanels();
			}
		}

		if ( m_pDuplicateLabelKVs )
		{
			FOR_EACH_VEC( m_pDuplicateCountLabels, i )
			{
				if ( !m_pDuplicateCountLabels[i]->IsVisible() )
					continue;

				m_pDuplicateCountLabels[i]->ApplySettings( m_pDuplicateLabelKVs );
				m_pDuplicateCountLabels[i]->SetMouseInputEnabled( false );
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::PerformLayout( void ) 
{
	BaseClass::PerformLayout();

	for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
	{
		// In backpack mode we show empty slots. Otherwise we don't.
		bool bVisible = m_bShowingEntireBackpack;
		if ( !bVisible )
		{
			bVisible = (i < GetNumSlotsPerPage()) && ShouldItemPanelBeVisible( m_pItemModelPanels[i], i );
		}
		m_pItemModelPanels[i]->SetVisible( bVisible );

		if ( bVisible )
		{
			PositionItemPanel( m_pItemModelPanels[i], i );
		}

		UpdateDuplicateCounts();
	}

	FOR_EACH_VEC( m_pDuplicateCountLabels, i )
	{
		if ( m_pDuplicateCountLabels[i]->IsVisible() )
		{
			int iXPos, iYPos;
			m_pItemModelPanels[i]->GetPos( iXPos, iYPos );
			m_pDuplicateCountLabels[i]->SetPos( iXPos, iYPos );
		}
	}

	m_pShowBackpack->SetVisible( !m_bShowingEntireBackpack && !m_bForceBackpack );
	m_pShowSelection->SetVisible( m_bShowingEntireBackpack && !m_bForceBackpack );

	m_pNextPageButton->SetVisible( true );
	m_pPrevPageButton->SetVisible( true );
	m_pCurPageLabel->SetVisible( true );
	m_pNextPageButton->SetEnabled( m_iCurrentBackpackPage < (GetNumPages()-1) );
	m_pPrevPageButton->SetEnabled( m_iCurrentBackpackPage > 0 );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "vguicancel" ) )
	{
		PostMessage( GetParent(), new KeyValues("SelectionReturned", "itemindex", -1 ) );

		OnClose();
		return;
	}
	else if ( !Q_strnicmp( command, "nextpage", 8 ) )
	{
		if ( m_iCurrentBackpackPage < (GetNumPages()-1) )
		{
			HideMouseOverPanel();
			m_iCurrentBackpackPage++;
			UpdateModelPanels();
		}
		return;
	}
	else if ( !Q_strnicmp( command, "prevpage", 8 ) )
	{
		if ( m_iCurrentBackpackPage > 0 )
		{
			HideMouseOverPanel();
			m_iCurrentBackpackPage--;
			UpdateModelPanels();
		}
		return;
	}
	else if ( !Q_strnicmp( command, "show_backpack", 8 ) )
	{
		m_bReapplyItemKVs = true;
		m_bShowingEntireBackpack = true;
		UpdateModelPanels();
		//Repaint();
		return;
	}
	else if ( !Q_strnicmp( command, "show_selection", 8 ) )
	{
		m_bReapplyItemKVs = true;
		m_bShowingEntireBackpack = false;
		UpdateModelPanels();
		//Repaint();
		return;
	}
	else
	{
		engine->ClientCmd( const_cast<char *>( command ) );
	}

	BaseClass::OnCommand( command );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::OnClose( void )
{
	BaseClass::OnClose();

	if ( ShouldDeleteOnClose() )
	{
		// Delete ourself now that we're done
		MarkForDeletion();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::OnItemPanelMousePressed( vgui::Panel *panel )
{
	// This is annoying. Why do I get mouse released events for releases that started with a push before I was visible?
	m_bGotMousePressed = true;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::OnItemPanelMouseReleased( vgui::Panel *panel )
{
	if ( !m_bGotMousePressed )
		return;
	m_bGotMousePressed = false;

	CItemModelPanel *pItemPanel = dynamic_cast < CItemModelPanel * > ( panel );

	if ( pItemPanel && IsVisible() )
	{
		CEconItemView *pItemData = pItemPanel->GetItem();
		if ( GetItemNotSelectableReason( pItemData ) != NULL )
			return;

		if ( DisableItemSelectionFromGrayedOutPanels() && pItemPanel->IsGreyedOut() )
			return;

		if ( pItemData && pItemData->IsValid() )
		{
			PostMessage( GetParent(), new KeyValues("SelectionReturned", "itemindexhigh", pItemData->GetItemIDHigh(), "itemindexlow", pItemData->GetItemIDLow() ) );
		}
		else
		{
			PostMessage( GetParent(), new KeyValues("SelectionReturned", "itemindex", 0 ) );
		}
	}

	OnClose();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::UpdateModelPanels( void )
{
	// If we're showing the whole backpack, go through the inventory like the backpack does.
	if ( m_bShowingEntireBackpack )
	{
		for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
		{
			int iBackpackPos = i + 1 + (m_iCurrentBackpackPage * GetNumSlotsPerPage());
			CEconItemView *pItemData = InventoryManager()->GetItemByBackpackPosition(iBackpackPos);
			m_pItemModelPanels[i]->SetItem( pItemData );
			m_pItemModelPanels[i]->SetShowEquipped( true );
			m_pItemModelPanels[i]->SetForceShowEquipped( false );

			const char *pszNotSelectableReason = GetItemNotSelectableReason( pItemData );
			m_pItemModelPanels[i]->SetGreyedOut( pszNotSelectableReason );

			SetBorderForItem( m_pItemModelPanels[i], false );
		}

		if ( m_pNoItemsInSelectionLabel )
		{
			m_pNoItemsInSelectionLabel->SetVisible( false );
		}
	}
	else
	{
		// Clear the dupe counts.
		m_DuplicateCounts.Purge();
		UpdateModelPanelsForSelection();

		if ( m_pNoItemsInSelectionLabel )
		{
			m_pNoItemsInSelectionLabel->SetVisible( m_iItemsInSelection == 0 );
		}
	}

	// Update the current backpack page
	char szTmp[16];
	Q_snprintf(szTmp, 16, "%d/%d", m_iCurrentBackpackPage+1, GetNumPages() );
	SetDialogVariable( "backpackpage", szTmp );

	// And we're done!
	InvalidateLayout();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::UpdateDuplicateCounts( void )
{
	bool bShow = (m_bShowDuplicates && !m_bShowingEntireBackpack);
	if ( !bShow )
	{
		FOR_EACH_VEC( m_pDuplicateCountLabels, i )
		{
			m_pDuplicateCountLabels[i]->SetVisible( false );
		}
		return;
	}

	FOR_EACH_VEC( m_pItemModelPanels, i )
	{
		if ( i >= GetNumSlotsPerPage() )
			break;

		if ( !m_pItemModelPanels[i]->IsVisible() )
		{
			m_pDuplicateCountLabels[i]->SetVisible( false );
			continue;
		}

		if ( m_pDuplicateCountLabels.Count() <= i )
		{
			CExLabel *pLabel = new CExLabel( this, "", "x1" );
			m_pDuplicateCountLabels.AddToTail( pLabel );

			if ( m_pDuplicateLabelKVs )
			{
				pLabel->ApplySettings( m_pDuplicateLabelKVs );
			}
			pLabel->MakeReadyForUse();
			pLabel->InvalidateLayout( true );
			pLabel->SetMouseInputEnabled( false );
		}

		CEconItemView *pItem = m_pItemModelPanels[i]->GetItem();
		if ( !pItem || !pItem->IsValid() || ItemHasBeenCustomized( pItem ) )
		{
			m_pDuplicateCountLabels[i]->SetVisible( false );
			continue;
		}

		int iIndex = m_DuplicateCounts.Find( item_stack_type_t( pItem->GetItemIndex(), pItem->GetQuality() ) );
		if ( iIndex == m_DuplicateCounts.InvalidIndex() || m_DuplicateCounts[iIndex] <= 1 )
		{
			m_pDuplicateCountLabels[i]->SetVisible( false );
			continue;
		}

		wchar_t wzCost[10];
		_snwprintf( wzCost, ARRAYSIZE( wzCost ), L"x%d", m_DuplicateCounts[iIndex] );
		m_pDuplicateCountLabels[i]->SetText( wzCost );
		m_pDuplicateCountLabels[i]->SetVisible( true );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemSelectionPanel::CreateItemPanels( void )
{
	// Always create the maximum number of panels
	int iNumPanels = BACKPACK_SLOTS_PER_PAGE;
	if ( m_pItemModelPanels.Count() < iNumPanels )
	{
		for ( int i = m_pItemModelPanels.Count(); i < iNumPanels; i++ )
		{
			AddNewItemPanel(i);
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CItemSelectionPanel::GetNumPages( void )
{
	int iNumItems = 0;
	if ( m_bShowingEntireBackpack )
	{
		iNumItems = InventoryManager()->GetLocalInventory()->GetMaxItemCount();
	}
	else
	{
		iNumItems = m_iItemsInSelection;
	}

	return (int)(ceil((float)iNumItems / (float)GetNumItemPanels()));
}

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
void CItemSelectionPanel::PositionItemPanel( CItemModelPanel *pPanel, int iIndex )
{
	int iCenter = GetWide() * 0.5;
	int iButtonX = (iIndex % GetNumColumns());
	int iButtonY = (iIndex / GetNumColumns());
	int iXPos = (iCenter + m_iItemBackpackOffcenterX) + (iButtonX * m_pItemModelPanels[iIndex]->GetWide()) + (m_iItemBackpackXDelta * iButtonX);
	int iYPos = m_iItemYPos + (iButtonY * m_pItemModelPanels[iIndex]->GetTall() ) + (m_iItemBackpackYDelta * iButtonY);

	m_pItemModelPanels[iIndex]->SetPos( iXPos, iYPos );
}

//=====================================================================================================================
// EQUIP SLOT ITEM SELECTION PANEL
//=====================================================================================================================
//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CEquipSlotItemSelectionPanel::CEquipSlotItemSelectionPanel(Panel *parent, int iClass, int iSlot) : CItemSelectionPanel( parent )
{
	m_iClass = iClass;
	m_iSlot = iSlot;

	m_pWeaponLabel = NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEquipSlotItemSelectionPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	m_pWeaponLabel = dynamic_cast<vgui::Label*>( FindChildByName("ItemSlotLabel") );

	TFPlayerClassData_t *pData = GetPlayerClassData( m_iClass );
	SetDialogVariable( "loadoutclass", g_pVGuiLocalize->Find( pData->m_szLocalizableName ) );

	if ( m_pWeaponLabel )
	{
		m_pWeaponLabel->SetText( g_szEquipSlotHeader[m_iSlot] );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEquipSlotItemSelectionPanel::PerformLayout( void ) 
{
	BaseClass::PerformLayout();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CEquipSlotItemSelectionPanel::ShouldItemPanelBeVisible( CItemModelPanel *pPanel, int iPanelIndex )
{
	// If we don't have an item, but we're the first model panel on a slot
	// that has no base item, we still want to be visible because we're the 
	// panel that allows players to select "Empty" for the slot.
	return ( pPanel->HasItem() || (iPanelIndex == 0 && !SlotContainsBaseItems( m_iSlot )) );
}

//-----------------------------------------------------------------------------
// Helper classes/functions for CItemSelectionPanel::UpdateModelPanels().
//-----------------------------------------------------------------------------
// Used to sort/verify uniqueness of user-facing items.
struct RarityEconIdKey
{
	int m_iQualitySort;
	item_definition_index_t m_defIndex;
	uint32 m_unKillEaterScore;

	RarityEconIdKey ( )
		: m_iQualitySort( -1 )
		, m_defIndex( (item_definition_index_t)-1 )
		, m_unKillEaterScore( 0 )
	{
		//
	}

	RarityEconIdKey ( int iQuality, item_definition_index_t defIndex, uint32 unKillEaterScore )
		: m_iQualitySort( EconQuality_GetRarityScore( (EEconItemQuality)iQuality ) )
		, m_defIndex( defIndex )
		, m_unKillEaterScore( unKillEaterScore )
	{
		//
	}

	bool operator< ( const RarityEconIdKey& rhs ) const
	{
		return m_defIndex < rhs.m_defIndex
			|| m_iQualitySort < rhs.m_iQualitySort
			|| m_unKillEaterScore < rhs.m_unKillEaterScore;
	}
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
static int SortRarityEconIdKeysBackpack ( CEconItemView *const *a, CEconItemView *const *b )
{
	Assert( a );
	Assert( *a );
	Assert( b );
	Assert( *b );

	// Sorting by the backpack order doesn't need to check any subproperties like level because
	// every item should have a unique backpack slot already/
	return ExtractBackpackPositionFromBackend( (*a)->GetInventoryPosition() ) < ExtractBackpackPositionFromBackend( (*b)->GetInventoryPosition() )
		? -1
		: 1;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
static int SortRarityEconIdKeysAlphabetical_Views ( CEconItemView *const *a, CEconItemView *const *b )
{
	Assert( a );
	Assert( *a );
	Assert( b );
	Assert( *b );

	// First pass -- sort backpack items by user-visible display name.
	// Note: locale-savvy string sorting uses wcscoll, not wcscmp
	int iStrCmpRes = wcscoll( (*a)->GetItemName(), (*b)->GetItemName() );
	if ( iStrCmpRes != 0 )
		return iStrCmpRes;

	// Sort by kill eater score as a last-ditch ordering attempt.
	static CSchemaAttributeDefHandle pAttrDef_KillEaterScore( "kill eater" );

	uint32 unKillEaterScoreA = 0,
		   unKillEaterScoreB = 0;

	(*a)->FindAttribute( pAttrDef_KillEaterScore, &unKillEaterScoreA );
	(*b)->FindAttribute( pAttrDef_KillEaterScore, &unKillEaterScoreB );

	// Our names match so sort by quality for similarly-named items.
	if ( EconQuality_GetRarityScore( (EEconItemQuality)(*a)->GetItemQuality() ) < EconQuality_GetRarityScore( (EEconItemQuality)(*b)->GetItemQuality() ) ||
		 unKillEaterScoreA < unKillEaterScoreB ||
		(*a)->GetItemLevel() < (*b)->GetItemLevel() )
	{
		return -1;
	}

	return 1;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
static int SortRarityEconIdKeysAlphabetical ( const CEquippableItemsForSlotGenerator::CEquippableResult *a, const CEquippableItemsForSlotGenerator::CEquippableResult *b )
{
	return SortRarityEconIdKeysAlphabetical_Views( &a->m_pEconItemView, &b->m_pEconItemView );
}

//-----------------------------------------------------------------------------
// Purpose: figure out what items should be displayed to the user for a specific
//			loadout and what order they should appear in.
//-----------------------------------------------------------------------------
CEquippableItemsForSlotGenerator::CEquippableItemsForSlotGenerator( int iClass, int iSlot, equip_region_mask_t unUsedEquipRegionMask, unsigned int unFlags )
	: m_pEquippedItemView( NULL )
{
	m_DuplicateCountsMap.SetLessFunc( DefLessFunc( DuplicateCountMap_t::KeyType_t ) );

	// Misc slot items have multiple positions they can be assigned to in the loadout screen but
	// internally they're all tagged as "misc slot" items so that's what we search for.
	int iSearchSlot = iSlot;
	if ( iSearchSlot == LOADOUT_POSITION_MISC2 /*|| iSearchSlot == LOADOUT_POSITION_MISC3*/ )
		iSearchSlot = LOADOUT_POSITION_MISC;

	// To start with, generate a list of all potentially-useable items that we want to consider for
	// the UI. We'll strip this down based on duplicates/gameplay restrictions and sort it at the end.
	CUtlVector<CEconItemView*> vecItems;
	int iNumItems = TFInventoryManager()->GetAllUsableItemsForSlot( iClass, iSearchSlot, &vecItems );

	CEconItemView *pEquippedItem = NULL;
	
	typedef CUtlMap<RarityEconIdKey, CEquippableItemsForSlotGenerator::CEquippableResult> HighestLevelMap_t;
	HighestLevelMap_t mapHighestLevel;
	SetDefLessFunc( mapHighestLevel );

	// We also prevent items with different kill eater scores from stacking.
	static CSchemaAttributeDefHandle pAttrDef_KillEaterScore( "kill eater" );

	// Iterate over the list of all the items that we consider as potential display candidates.
	for ( int i = 0; i < iNumItems; i++ )
	{
		CEconItemView *pItem = vecItems[i];

		// Before doing any sort of culling, count the number of unique instances of this particular
		// definition.
		{
			const item_stack_type_t stackType( pItem->GetItemIndex(), pItem->GetQuality() );
			DuplicateCountMap_t::IndexType_t iIndex = m_DuplicateCountsMap.Find( stackType );
			if ( iIndex == m_DuplicateCountsMap.InvalidIndex() )
			{
				m_DuplicateCountsMap.Insert( stackType, 1 );
			}
			else
			{
				m_DuplicateCountsMap[ iIndex ]++;
			}
		}

		// Track whether this is our currently-equipped item.
		CEconItemView *pCurItemData = TFInventoryManager()->GetItemInLoadoutForClass( iClass, iSlot );
		if ( pCurItemData->GetItemID() && pCurItemData->GetItemID() == pItem->GetItemID() )
		{
			pEquippedItem = pItem;
		}


		// If this item conflicts with items we already have equipped, we note that so that it shows up
		// differently.
		CEquippableItemsForSlotGenerator::EItemDisplayType eDisplayType = kSlotDisplay_Normal;

		if ( pItem->GetItemDefinition()->GetEquipRegionMask() & unUsedEquipRegionMask )
		{
			eDisplayType = kSlotDisplay_Disabled_EquipRegionConflict;
		}

		// If we're listing *all* items, including duplicates, we just add everything to the list at once and
		// move on. We still do the above equipped-item specialcasing.
		if ( unFlags & kSlotGenerator_ShowDuplicates )
		{
			m_vecDisplayItems.AddToTail( CEquippableItemsForSlotGenerator::CEquippableResult( pItem, eDisplayType ) );
			continue;
		}

		// Has this item been modified by the user in some way? If so, always list.
		if ( ItemHasBeenCustomized( pItem ) )
		{
			m_vecDisplayItems.AddToTail( CEquippableItemsForSlotGenerator::CEquippableResult( pItem, eDisplayType ) );
			continue;
		}

		// Throw this item into the running map of the highest level item of this type we've seen so far.
		// "Of this type" means "has a matching rarity and item definition index", so uniques will be sorted
		// differently from unusuals, but both will show their highest-level item.
		//
		// This code does make the assumption that nothing in the key will be able to affect the display type.
		// (ie., a higher-level item will never be equippable where a lower-level item is not)
		{
			uint32 unKillEaterScore = 0;
			pItem->FindAttribute( pAttrDef_KillEaterScore, &unKillEaterScore );

			RarityEconIdKey keyEconId( pItem->GetItemQuality(), pItem->GetItemIndex(), unKillEaterScore );
			HighestLevelMap_t::IndexType_t iIndex = mapHighestLevel.Find( keyEconId );
			if ( iIndex == mapHighestLevel.InvalidIndex() || pItem->GetItemLevel() > mapHighestLevel[iIndex].m_pEconItemView->GetItemLevel() )
			{
				mapHighestLevel.InsertOrReplace( keyEconId, CEquippableItemsForSlotGenerator::CEquippableResult( pItem, eDisplayType ) );
			}
		}
	}

	// Take the resulting list of items we've force-added and items we've taken the highest-level representative
	// from and put them all into our unsorted display list.
	FOR_EACH_MAP( mapHighestLevel, i )
	{
		m_vecDisplayItems.AddToTail( mapHighestLevel[i] );
	}

	// Always leave a base item in the list. We don't have to worry about level changes or other weird overlaps
	// for base weapons. If we don't have an equipped item, this must be the equipped item.
	CEconItemView *pBaseItem = TFInventoryManager()->GetBaseItemForClass( iClass, iSlot );
	if ( pBaseItem && pBaseItem->IsValid() )
	{
		if ( !pEquippedItem )
		{
			pEquippedItem = pBaseItem;
		}
		m_vecDisplayItems.AddToTail( pBaseItem );
	}

	// If the equipped item is in the list, remove it if we're going to manually add it at the top of the display
	// list later. We add it to the list above and remove it here to make sure that we don't get weird effects
	// when the equipped item would be the highest level example of an item, etc.
	if ( pEquippedItem )
	{
		if ( unFlags & kSlotGenerator_EquippedSpecialHandling )
		{
			m_vecDisplayItems.FindAndFastRemove( pEquippedItem );
			m_pEquippedItemView = pEquippedItem;
		}
		// Special case adding our equipped item even if it doesn't meet the ordinary display criteria. It might
		// not be the highest level or rarity, but the user equipped it somehow so make sure it shows up.
		else if ( m_vecDisplayItems.Find( pEquippedItem ) == -1 )
		{
			m_vecDisplayItems.AddToTail( pEquippedItem );
		}
	}

	// Remove duplicates and sort to put it into the order they'll be displayed to the user.
	m_vecDisplayItems.Sort( &SortRarityEconIdKeysAlphabetical );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
equip_region_mask_t GenerateEquipRegionConflictMask( int iClass, int iUpToSlot, int iIgnoreSlot )
{
	Assert( iUpToSlot <= LOADOUT_POSITION_COUNT );

	equip_region_mask_t unEquippedRegionMask = 0;
	for ( int i = 0; i < iUpToSlot; i++ )
	{
		if ( i == iIgnoreSlot )
			continue;

		const CEconItemView *pEquippedItemView = TFInventoryManager()->GetItemInLoadoutForClass( iClass, i );
		if ( !pEquippedItemView )
			continue;

		unEquippedRegionMask |= pEquippedItemView->GetItemDefinition()->GetEquipRegionConflictMask();
	}

	return unEquippedRegionMask;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEquipSlotItemSelectionPanel::UpdateModelPanelsForSelection( void )
{
	const bool bShowEquippedItemFirst = true;

	// Generate a mask that is "every equip region we're using except for whatever is in this current slot" and use
	// that to generate a list of everything we could possibly equip for this current slot.
	const equip_region_mask_t unUsedEquipRegionMask = GenerateEquipRegionConflictMask( m_iClass, LOADOUT_POSITION_COUNT, m_iSlot );

	CEquippableItemsForSlotGenerator equippableItems( m_iClass,
													  m_iSlot,
													  unUsedEquipRegionMask,
													  bShowEquippedItemFirst ? CEquippableItemsForSlotGenerator::kSlotGenerator_EquippedSpecialHandling : CEquippableItemsForSlotGenerator::kSlotGenerator_None );

	// Copy the generated data back into our local structures.
	DeepCopyMap( equippableItems.GetDuplicateCountMap(), &m_DuplicateCounts );

	CUtlVector<CEquippableItemsForSlotGenerator::CEquippableResult> vecDisplayItems;
	vecDisplayItems = equippableItems.GetDisplayItems();

	CEconItemView *pEquippedItem = equippableItems.GetEquippedItem();
	if ( pEquippedItem && bShowEquippedItemFirst )
	{
		vecDisplayItems.AddToHead( pEquippedItem );
	}

	// If the loadout slot is one that players can have empty, put a "nothing" entry at the end of the list. 
	if ( !SlotContainsBaseItems( m_iSlot ) )
	{
		vecDisplayItems.AddToHead( NULL );
	}

	m_iItemsInSelection = vecDisplayItems.Count();

	// Make sure we're not on an invalid page.
	if ( m_iCurrentBackpackPage >= GetNumPages() )
	{
		m_iCurrentBackpackPage = 0;
	}

	for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
	{
		// We only show the equipped state for the equipped items, below
		m_pItemModelPanels[i]->SetShowEquipped( false );
		m_pItemModelPanels[i]->SetShowGreyedOutTooltip( true );
		m_pItemModelPanels[i]->SetGreyedOut( NULL );
		m_pItemModelPanels[i]->SetNoItemText( "#SelectNoItemSlot" );

		int iItemIndex = i + (m_iCurrentBackpackPage * GetNumSlotsPerPage());
		bool bShowEquipped = false;
		if ( vecDisplayItems.Count() > iItemIndex )
		{
			// Show equipped state on base items too
			bShowEquipped = (pEquippedItem ? (pEquippedItem == vecDisplayItems[iItemIndex].m_pEconItemView) : i == 0);
			m_pItemModelPanels[i]->SetForceShowEquipped( bShowEquipped );
			m_pItemModelPanels[i]->SetItem( vecDisplayItems[iItemIndex].m_pEconItemView );
			m_pItemModelPanels[i]->SetGreyedOut( vecDisplayItems[iItemIndex].m_eDisplayType == CEquippableItemsForSlotGenerator::kSlotDisplay_Normal ? NULL : "#Econ_GreyOutReason_EquipRegionConflict" );
		}
		else
		{
			m_pItemModelPanels[i]->SetItem( NULL );
		}

		SetBorderForItem( m_pItemModelPanels[i], false );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const char *CEquipSlotItemSelectionPanel::GetItemNotSelectableReason( const CEconItemView *pItem ) const
{
	if ( !pItem )
		return NULL;

	CTFItemDefinition *pItemData = pItem->GetStaticData();

	if ( !pItemData->CanBeUsedByClass(m_iClass) )
		return "#Econ_GreyOutReason_CannotBeUsedByThisClass";

	extern bool AreSlotsConsideredIdentical( int iBaseSlot, int iTestSlot );
	if ( !AreSlotsConsideredIdentical( pItemData->GetLoadoutSlot(m_iClass), m_iSlot ) )
		return "#Econ_GreyOutReason_CannotBeUsedInThisSlot";

	// Should we gray out this item? This will happen if we're coming from the loadout and we have equip region
	// conflicts of some kind.
	const equip_region_mask_t unUsedEquipRegionMask = GenerateEquipRegionConflictMask( m_iClass, LOADOUT_POSITION_COUNT, m_iSlot );
	if ( pItemData->GetEquipRegionMask() & unUsedEquipRegionMask )
		return "#Econ_GreyOutReason_EquipRegionConflict";

	return NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CEquipSlotItemSelectionPanel::OnBackPressed()
{
	PostMessage( GetParent(), new KeyValues("SelectionReturned", "itemindex", -1 ) );
	OnClose();
}

//=====================================================================================================================
// ITEM CRITERIA BASED SELECTION PANEL
//=====================================================================================================================
//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CItemCriteriaSelectionPanel::CItemCriteriaSelectionPanel(Panel *parent, const CItemSelectionCriteria *pCriteria, itemid_t pExceptions[], int iNumExceptions ) : CItemSelectionPanel( parent )
{
	m_pCriteria = pCriteria;

	UpdateExceptions( pExceptions, iNumExceptions );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemCriteriaSelectionPanel::UpdateExceptions( itemid_t pExceptions[], int iNumExceptions )
{
	m_Exceptions.Purge();

	for ( int i = 0; i < iNumExceptions; i++ )
	{
		m_Exceptions.AddToTail( pExceptions[i] );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemCriteriaSelectionPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	vgui::Label *pLabel = dynamic_cast<vgui::Label*>( FindChildByName("ItemSlotLabel") );
	if ( pLabel )
	{
		pLabel->SetVisible( false );
	}
	SetDialogVariable( "loadoutclass", g_pVGuiLocalize->Find( "#Craft_SelectItemPanel" ) );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CItemCriteriaSelectionPanel::ShouldItemPanelBeVisible( CItemModelPanel *pPanel, int iPanelIndex )
{
	// First "Empty" panel is always visible.
	return ( pPanel->HasItem() || iPanelIndex == 0 );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CItemCriteriaSelectionPanel::UpdateModelPanelsForSelection( void )
{
	CUtlVector<CEconItemView*> vecDisplayItems;

	CUtlVector<item_stack_type_t> vecDefsFound;
	
	int iNumItems = TFInventoryManager()->GetLocalTFInventory()->GetMaxItemCount();
	for ( int i = 1; i <= iNumItems; i++ )
	{
		CEconItemView *pItemData = TFInventoryManager()->GetItemByBackpackPosition(i);
		if ( pItemData && pItemData->IsValid() )
		{
			if ( GetItemNotSelectableReason( pItemData ) != NULL )
				continue;

			// Has this item been modified by the user in some way? If so, always list,
			// but don't add it to our duplicate count, or our "found indices" list.
			item_definition_index_t iDefIndex = pItemData->GetItemIndex();
			if ( ItemHasBeenCustomized( pItemData ) )
			{
				vecDisplayItems.AddToTail( pItemData );
				continue;
			}

			item_stack_type_t stackType( iDefIndex, pItemData->GetQuality() );
			int iIndex = m_DuplicateCounts.Find( stackType );
			if ( iIndex == m_DuplicateCounts.InvalidIndex() )
			{
				m_DuplicateCounts.Insert( stackType, 1 );
			}
			else
			{
				m_DuplicateCounts[ iIndex ]++;
			}

			if ( vecDefsFound.Find( stackType ) != vecDefsFound.InvalidIndex() )
				continue;

			vecDefsFound.AddToTail( stackType );
			vecDisplayItems.AddToTail( pItemData );
		}
	}

	// Sort them alphabetically
	vecDisplayItems.Sort( &SortRarityEconIdKeysAlphabetical_Views );

	// Add an "Empty" item to the start
	vecDisplayItems.AddToHead( NULL );

	m_iItemsInSelection = vecDisplayItems.Count();

	// Make sure we're not on an invalid page.
	if ( m_iCurrentBackpackPage >= GetNumPages() )
	{
		m_iCurrentBackpackPage = 0;
	}

	for ( int i = 0; i < m_pItemModelPanels.Count(); i++ )
	{
		// We only show the equipped state for the equipped items, below
		m_pItemModelPanels[i]->SetShowEquipped( true );
		m_pItemModelPanels[i]->SetShowGreyedOutTooltip( true );
		m_pItemModelPanels[i]->SetGreyedOut( NULL );
		m_pItemModelPanels[i]->SetNoItemText( "#SelectNoItemSlot" );

		int iItemIndex = i + (m_iCurrentBackpackPage * GetNumSlotsPerPage());
		if ( vecDisplayItems.Count() > iItemIndex )
		{
			m_pItemModelPanels[i]->SetItem( vecDisplayItems[iItemIndex] );
		}
		else
		{
			m_pItemModelPanels[i]->SetItem( NULL );
		}

		SetBorderForItem( m_pItemModelPanels[i], false );
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const char *CItemCriteriaSelectionPanel::GetItemNotSelectableReason( const CEconItemView *pItem ) const
{
	if ( !pItem )
		return NULL;

	// Ignore it if it's in our exceptions list
	if ( m_Exceptions.Find( pItem->GetItemID() ) != m_Exceptions.InvalidIndex() )
		return "";

	// Matching all items?
	if ( !m_pCriteria )
		return NULL;

	CTFItemDefinition *pItemData = pItem->GetStaticData();
	return m_pCriteria->BEvaluate( pItemData, *ItemSystem()->GetItemSchema() ) ? NULL : "";
}

//=====================================================================================================================
// CRAFTING SELECTION PANEL
//=====================================================================================================================
//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CCraftingItemSelectionPanel::CCraftingItemSelectionPanel(Panel *parent ) 
	: CItemCriteriaSelectionPanel( parent, NULL, NULL, 0 )
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CCraftingItemSelectionPanel::UpdateOnShow( const CItemSelectionCriteria *pCriteria, bool bForceBackpack, itemid_t pExceptions[], int iNumExceptions )
{
	m_pCriteria = pCriteria;
	UpdateExceptions( pExceptions, iNumExceptions );

	if ( m_bShowingEntireBackpack != bForceBackpack )
	{
		m_iCurrentBackpackPage = 0;
		m_bShowingEntireBackpack = bForceBackpack;
		m_bReapplyItemKVs = true;
	}
	m_bForceBackpack = bForceBackpack;

	if ( !m_bForceBackpack )
	{
		m_iCurrentBackpackPage = 0;
	}

	UpdateModelPanels();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const char *CCraftingItemSelectionPanel::GetItemNotSelectableReason( const CEconItemView *pItem ) const
{
	if ( !pItem )
		return NULL;

	// Must not be marked no-craft
	if ( !pItem->IsUsableInCrafting() )
		return "#Econ_GreyOutReason_ItemNotCraftable";

	return BaseClass::GetItemNotSelectableReason( pItem );
}
