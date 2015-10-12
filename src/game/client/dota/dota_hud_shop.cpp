//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"
#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include "ienginevgui.h"
#include "hudelement.h"
#include <vgui/ILocalize.h>
#include <vgui/ISurface.h>
#include <vgui/IVGUI.h>
#include <vgui_controls/EditablePanel.h>
#include <vgui_controls/TextEntry.h>
#include "iclientmode.h"
#include "dota_in_main.h"
#include "in_buttons.h"
#include "c_dota_player.h"
#include "clientmode_dota.h"
#include "c_dota_base_ability.h"
#include "c_dota_npc_base.h"
#include "c_dota_npc_hero.h"
#include "c_dota_item.h"
#include "dota_button.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;

#define DOTA_SHOP_FILENAME			"scripts/shops.txt"
#define DOTA_CATEGORY_BUTTON_MAX	11
#define DOTA_ITEM_BUTTON_MAX		12

enum
{
	DOTA_SHOP_WEAPONSARMOR = 0,
	DOTA_SHOP_ATTRIBUTEBOOST,
	DOTA_SHOP_MISCELLANEOUS,
	DOTA_SHOP_CONSUMABLES,
	DOTA_SHOP_SECRETSHOP,
	DOTA_SHOP_RECIPE_BASIC,
	DOTA_SHOP_RECIPE_SUPPORT,
	DOTA_SHOP_RECIPE_MAGICS,
	DOTA_SHOP_RECIPE_DEFENSE,
	DOTA_SHOP_RECIPE_ANCIENT_WEAPONRY,
	DOTA_SHOP_RECIPE_ENCHANTED_ARTIFACTS,

	// This should be last.
	DOTA_SHOP_COUNT
};

const char *s_szShopNames[DOTA_SHOP_COUNT] = 
{
	"DOTA_SHOP_WEAPONSARMOR",
	"DOTA_SHOP_ATTRIBUTEBOOST",
	"DOTA_SHOP_MISCELLANEOUS",
	"DOTA_SHOP_CONSUMABLES",
	"DOTA_SHOP_SECRETSHOP",
	"DOTA_SHOP_RECIPE_BASIC",
	"DOTA_SHOP_RECIPE_SUPPORT",
	"DOTA_SHOP_RECIPE_MAGICS",
	"DOTA_SHOP_RECIPE_DEFENSE",
	"DOTA_SHOP_RECIPE_ANCIENT_WEAPONRY",
	"DOTA_SHOP_RECIPE_ENCHANTED_ARTIFACTS"
};

//-----------------------------------------------------------------------------
//
// Shop Data.
//
struct DOTAShopItem_t
{
	char m_szName[512];
	char m_szTextureName[512];
	int	m_nPrice;
};

//=============================================================================
//
// DOTA Shop Hud
//
class CHudDOTAShop
{
public:

	// Construction/Destruction.
	CHudDOTAShop();
	~CHudDOTAShop();

	// Init.
	void ParseShopData( KeyValues *pKV );

	// Utility.
	int GetShopItemCount()						{ return m_ShopItem.Count(); }
	DOTAShopItem_t *GetShopItem( int iItem )	{ Assert( iItem >= 0 && iItem < m_ShopItem.Count() );  return &m_ShopItem[iItem]; }
	
private:

	CUtlVector<DOTAShopItem_t> m_ShopItem;
};

//=============================================================================
//
// DOTA Shop Filter
//
class CDOTAShopFilter : public TextEntry
{
	DECLARE_CLASS_SIMPLE( CDOTAShopFilter, TextEntry );

public:
	// constructor
	CDOTAShopFilter(Panel *parent, const char *panelName) : TextEntry( parent, panelName ) 
	{
		AddActionSignalTarget( this );
		m_buf[0] = 0;
	}
	virtual ~CDOTAShopFilter() {};

	const char *GetFilter() { return m_buf; }

private:

	char m_buf[1024];

	MESSAGE_FUNC( OnTextChanged, "TextChanged" );

};

void CDOTAShopFilter::OnTextChanged( )
{
	GetText( m_buf, 1024 );
}

//=============================================================================
//
// DOTA Shop Main Panel (CHudDOTAShopPanel)
//
class CHudDOTAShopPanel : public CHudElement, public EditablePanel
{
	DECLARE_CLASS_SIMPLE( CHudDOTAShopPanel, EditablePanel );

public:

	// Constructor/Destructor.
	CHudDOTAShopPanel( const char *pElementName );
	~CHudDOTAShopPanel();

	// Init.
	virtual void LevelInit( void );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );

	// Enable/Disable.
	void Toggle( bool bEnable );
	virtual bool ShouldDraw( void );

	// Shops.
	void ActivateShop( int nShop, bool bForce = false );
	const char *GetFilter() { return m_pFilter->GetFilter(); }

	// Items.
	void PurchaseItem( int nItem );

	// Commands.
	virtual void OnCommand( const char* command );

private:

	// Init/Shutdown.
	bool InitButtons();
	void ParseAllShopsFromFile( void );
	void ShutdownButtons();

	// Shops.
	int GetShopIndex( const char *szName );

private:

	CDOTAShopFilter *m_pFilter;

	// Buttons.
	CDOTAButton	*m_pCategoryButtons[DOTA_CATEGORY_BUTTON_MAX];
	CDOTAButton *m_pItemButtons[DOTA_ITEM_BUTTON_MAX];

	// Shops.
	int m_nCurrentShop;
	CHudDOTAShop m_ShopList[DOTA_SHOP_COUNT];
};

DECLARE_HUDELEMENT( CHudDOTAShopPanel );

//=============================================================================
//
// DOTA Shop Implementation.
//

//-----------------------------------------------------------------------------
// Purpose: Constructor.
//-----------------------------------------------------------------------------
CHudDOTAShop::CHudDOTAShop()
{
	// Clear shop item data, if any.
	m_ShopItem.Purge();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
CHudDOTAShop::~CHudDOTAShop()
{
	// Clean up.
	m_ShopItem.Purge();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pKV - 
//-----------------------------------------------------------------------------
void CHudDOTAShop::ParseShopData( KeyValues *pKV )
{

	m_ShopItem.Purge();

	// Valid data.
	Assert( pKV );
	if ( !pKV )
		return;

	// Collect data.
	KeyValues *pKey = pKV->GetFirstSubKey(); 
	while ( pKey )
	{
		const char *pszKeyName = pKey->GetName();
		if ( FStrEq( pszKeyName, "empty_space" ) || FStrEq( pszKeyName, "buffer" ) )
		{
			// Get the next key.
			pKey = pKey->GetNextKey();
			continue;
		}

		// Allocate a item.
		int iItem = m_ShopItem.AddToTail();
		if ( !m_ShopItem.IsValidIndex( iItem ) )
		{
			// Get the next key.
			pKey = pKey->GetNextKey();
			continue;
		}

		// Save item name.
		V_strncpy( m_ShopItem[iItem].m_szName, pszKeyName, sizeof ( m_ShopItem[iItem].m_szName ) );

		// Save item button texture name.
		if ( g_pFullFileSystem->FileExists( VarArgs( "materials/vgui/hud/itemicons/%s.vmt", pszKeyName ) ) )
		{
			Q_strncpy( m_ShopItem[iItem].m_szTextureName, VarArgs( "vgui/hud/itemicons/%s", pszKeyName ), sizeof( m_ShopItem[iItem].m_szTextureName ) );
		}
		else
		{
			Q_strncpy( m_ShopItem[iItem].m_szTextureName, "vgui/hud/itemicons/item_empty_space.vmt", sizeof( m_ShopItem[iItem].m_szTextureName ) );
		}

		// Save item price.
		m_ShopItem[iItem].m_nPrice = pKey->GetInt();

		// Get the next key.
		pKey = pKey->GetNextKey();
	}
}


//=============================================================================
//
// DOTA Shop Panel Implementation.
//

//-----------------------------------------------------------------------------
// Purpose:  Constructor.
// Input  : *pElementName - 
//-----------------------------------------------------------------------------
CHudDOTAShopPanel::CHudDOTAShopPanel( const char *pElementName ) : CHudElement( pElementName ), BaseClass( NULL, "HudDOTAShopPanel" )
{
	Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::SETUP_PANEL( this );
	vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );
	
	m_pFilter = new CDOTAShopFilter( this, "ShopFilter" );

	// Buttons.
	InitButtons();

	// Initialize the current shop index.
	m_nCurrentShop = 0;
}


//-----------------------------------------------------------------------------
// Purpose: Destructor.
//-----------------------------------------------------------------------------
CHudDOTAShopPanel::~CHudDOTAShopPanel()
{
	// Buttons.
	ShutdownButtons();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
// Output : Returns true on success, false on failure
//-----------------------------------------------------------------------------
bool CHudDOTAShopPanel::InitButtons()
{
	int iButton = 0;

	// Initialize category buttons.
	for ( iButton = 0; iButton < DOTA_CATEGORY_BUTTON_MAX; ++iButton )
	{
		m_pCategoryButtons[iButton] = new CDOTAButton( this, VarArgs( "ShopCategoryButton_%d", iButton ) );
		if ( !m_pCategoryButtons[iButton] )
			return false;

		// Set command.
		m_pCategoryButtons[iButton]->SetCommand( VarArgs( "ShopCategoryButtonCommand_%d", iButton ) );
		//		m_pItemButtons[iItem]->AddActionSignalTarget( this );
	}

	// Initialize item buttons.
	for ( iButton = 0; iButton < DOTA_ITEM_BUTTON_MAX; ++iButton )
	{
		m_pItemButtons[iButton] = new CDOTAButton( this, VarArgs( "ShopItemButton_%d", iButton ) );
		if ( !m_pItemButtons[iButton] )
			return false;

		// Set command.
		m_pCategoryButtons[iButton]->SetCommand( VarArgs( "ShopItemButtonCommand_%d", iButton ) );
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  :  - 
//-----------------------------------------------------------------------------
void CHudDOTAShopPanel::ShutdownButtons()
{
	int iButton = 0;

	// Destroy category buttons.
	for ( iButton = 0; iButton < DOTA_CATEGORY_BUTTON_MAX; ++iButton )
	{
		if ( m_pCategoryButtons[iButton] )
		{
			delete m_pCategoryButtons[iButton];
			m_pCategoryButtons[iButton] = NULL;
		}
	}

	// Destroy item buttons.
	for ( iButton = 0; iButton < DOTA_ITEM_BUTTON_MAX; ++iButton )
	{
		if ( m_pItemButtons[iButton] )
		{
			delete m_pItemButtons[iButton];
			m_pItemButtons[iButton] = NULL;
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pScheme - 
//-----------------------------------------------------------------------------
void CHudDOTAShopPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	// Base class scheme settings.
	BaseClass::ApplySchemeSettings( pScheme );

	// Load the .res file.
	LoadControlSettings( "resource/UI/HUD_Shop.res" );

	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( false );

	// Setup the filter?
	if ( m_pFilter )
	{
		m_pFilter->SetFgColor( Color( 255, 255, 255, 255 ) );
		m_pFilter->SetBgColor( Color( 80, 80, 80, 255 ) );

		m_pFilter->SetBounds( 240, 790, 300, 30 );

		m_pFilter->SetMouseInputEnabled( true );
		m_pFilter->SetKeyBoardInputEnabled( false );
	}	
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAShopPanel::LevelInit( void )
{
	// Parse shop data.
	ParseAllShopsFromFile();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Output : Returns true if we should draw, false if not
//-----------------------------------------------------------------------------
bool CHudDOTAShopPanel::ShouldDraw( void )
{
	return IsVisible();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CHudDOTAShopPanel::ParseAllShopsFromFile( void )
{
	// Create shop key values.
	KeyValues *pKV = new KeyValues( "DOTA_ShopFile" );
	if ( !pKV )
	{
		Warning( "Shop file keys not allocated!\n" );
		return;
	}
	
	// Load shop key values from file.
	if ( !pKV->LoadFromFile( g_pFullFileSystem, DOTA_SHOP_FILENAME, "MOD" ) )
	{
		Warning( "Unable to load shop file! '%s'\n", DOTA_SHOP_FILENAME );
		return;
	}

	// Parse all the shop data.
	KeyValues *pKey = pKV->GetFirstTrueSubKey();
	while( pKey )	
	{
		// Find the shop and parse its data.
		int iShop = GetShopIndex( pKey->GetName() );
		if ( iShop != -1 )
		{
			m_ShopList[iShop].ParseShopData( pKey );
		}

		// Move to the next key.
		pKey = pKey->GetNextTrueSubKey();
	}

	// Destroy shop key values.
	pKV->deleteThis();
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *szName - 
// Output : int
//-----------------------------------------------------------------------------
int CHudDOTAShopPanel::GetShopIndex( const char *szName )
{
	for ( int iShop = 0; iShop < DOTA_SHOP_COUNT; ++iShop )
	{
		if ( !V_strcmp( szName, s_szShopNames[iShop] ) )
			return iShop;
	}
	
	return -1;
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : iShop - 
//-----------------------------------------------------------------------------
void CHudDOTAShopPanel::ActivateShop( int nShop, bool bForce )
{
	// Activating the current shop?
	if ( m_nCurrentShop == nShop && !bForce )
		return;

	// Save the new current shop.
	m_nCurrentShop = nShop;

	int nItemCount = m_ShopList[nShop].GetShopItemCount();
	Assert( nItemCount <= DOTA_ITEM_BUTTON_MAX );

	// Turn off all the buttons.
	for ( int iButton = 0; iButton < DOTA_ITEM_BUTTON_MAX; ++iButton )
	{
		m_pItemButtons[iButton]->SetVisible( false );
	}

	for ( int iItem = 0; iItem < nItemCount && iItem < DOTA_ITEM_BUTTON_MAX; ++iItem )
	{
		DOTAShopItem_t *pItem = m_ShopList[nShop].GetShopItem( iItem );
		if ( !pItem )
			continue;

		m_pItemButtons[iItem]->SetVisible( true );
		m_pItemButtons[iItem]->SetTexture( pItem->m_szTextureName );

		// Setup the tool tip.
		m_pItemButtons[iItem]->SetTooltipText( GetItemTooltip( pItem->m_szName ) );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : nItem - 
//-----------------------------------------------------------------------------
void CHudDOTAShopPanel::PurchaseItem( int nItem )
{
	// Get the local player.
	C_DOTAPlayer *pPlayer = C_DOTAPlayer::GetLocalDOTAPlayer();
	if ( !pPlayer )
		return;

	// Get the item to purchase.
	DOTAShopItem_t *pItem = m_ShopList[m_nCurrentShop].GetShopItem( nItem );
	if ( !pItem )
		return;

	// This isn't the real "is this player allowed to purchase this item check"
	// because we really need to do that on the server to prevent client-side cheating.
	// But we're going to look at the price and the cost and play the right sound effect
	// so that they'll get some nice immediate non-laggy feedback.

	if ( pItem->m_nPrice > pPlayer->GetGoldInPurse() )
	{
		PlayUISound( "General.Cancel" );
	}
	else
	{
		PlayUISound( "General.Buy" );
	}

	// Send the purchase request to the server
	char szStringToSend[512];
	V_snprintf( szStringToSend, sizeof( szStringToSend ), "dota_request_item_purchase %s %d", pItem->m_szName, m_nCurrentShop );
	engine->ClientCmd( szStringToSend );
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *command - 
//-----------------------------------------------------------------------------
void CHudDOTAShopPanel::OnCommand( const char *command )
{
	// Identify the category button...
	char *pValue = V_strstr( command, "ShopCategoryButtonCommand" );
	if ( pValue )
	{
		pValue += 25;//V_strlen( "ShopCategoryButtonCommand" );
		int iShop = atoi( pValue );
		iShop = clamp( iShop, 0, ( DOTA_CATEGORY_BUTTON_MAX - 1 ) );
		ActivateShop( iShop );
	}

	// Identify the category button...
	pValue = V_strstr( command, "ShopItemButtonCommand" );
	if ( pValue )
	{
		pValue += 21;//V_strlen( "ShopItemButtonCommand" );
		int iItem = atoi( pValue );
		iItem = clamp( iItem, 0, ( DOTA_ITEM_BUTTON_MAX - 1 ) );
		PurchaseItem( iItem );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : bEnable - 
//-----------------------------------------------------------------------------
void CHudDOTAShopPanel::Toggle( bool bEnable )
{
	SetVisible( bEnable );

	if ( bEnable )
	{
		// Activate the last current shop active.
		ActivateShop( m_nCurrentShop, true );

	/*	if ( m_pFilter )
		{
			m_pFilter->RequestFocus();
			m_pFilter->SetText("");
		}*/
	}

//	Panel *pParent = GetClientMode()->GetViewport();
//	pParent->SetKeyBoardInputEnabled( bEnable );
}


//=============================================================================
//
// Commands.
//

bool IsShopVisible( void )
{
	Panel *pViewport = GetClientMode()->GetViewport();
	Panel *pShopPanel = dynamic_cast< Panel* >( pViewport->FindChildByName( "HudDOTAShopPanel" ) );
	return pShopPanel->IsVisible();
}

void HUD_OpenShop( const CCommand &args )
{
	Panel *pViewport = GetClientMode()->GetViewport();

	Panel *pScoreboardPanel = dynamic_cast< Panel* >( pViewport->FindChildByName( "HudDOTAScoreboardPanel" ) );
	pScoreboardPanel->SetVisible( false );

	SetLocalPlayerQueryUnit( NULL );

	Panel *pShopPanel = dynamic_cast< Panel* >( pViewport->FindChildByName( "HudDOTAShopPanel" ) );
	pShopPanel->SetVisible( true );
}

bool SHOP_CheckShopEsc( ButtonCode_t keynum )
{
	if ( keynum == KEY_ESCAPE && IsShopVisible() )
	{
		engine->ClientCmd( "openscoreboard" );
		return true;
	}

	return false;
}

static ConCommand openshop( "openshop", HUD_OpenShop );

