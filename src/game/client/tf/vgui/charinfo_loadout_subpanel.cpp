//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose:
//
//=============================================================================//


#include "cbase.h"
#include "charinfo_loadout_subpanel.h"
#include "vgui/isurface.h"
#include "vgui/iinput.h"
#include "vgui/iLocalize.h"
#include "c_tf_player.h"
#include "gamestringpool.h"
#include "item_inventory.h"

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

DECLARE_BUILD_FACTORY( CImageButton );

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CImageButton::CImageButton( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName, "" )
{
	m_pszActiveImageName = NULL;
	m_pszInactiveImageName = NULL;

	m_pActiveImage = NULL;
	m_pInactiveImage = NULL;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CImageButton::ApplySettings( KeyValues *inResourceData )
{
	m_bScaleImage = inResourceData->GetBool( "scaleImage", false );

	// Active Image
	delete [] m_pszActiveImageName;
	m_pszActiveImageName = NULL;

	const char *activeImageName = inResourceData->GetString( "activeimage", "" );
	if ( *activeImageName )
	{
		SetActiveImage( activeImageName );
	}

	// Inactive Image
	delete [] m_pszInactiveImageName;
	m_pszInactiveImageName = NULL;

	const char *inactiveImageName = inResourceData->GetString( "inactiveimage", "" );
	if ( *inactiveImageName )
	{
		SetInactiveImage( inactiveImageName );
	}

	BaseClass::ApplySettings( inResourceData );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CImageButton::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	if ( m_pszActiveImageName && strlen( m_pszActiveImageName ) > 0 )
	{
		SetActiveImage(vgui::scheme()->GetImage( m_pszActiveImageName, m_bScaleImage ) );
	}

	if ( m_pszInactiveImageName && strlen( m_pszInactiveImageName ) > 0 )
	{
		SetInactiveImage(vgui::scheme()->GetImage( m_pszInactiveImageName, m_bScaleImage ) );
	}

	vgui::IBorder *pBorder = pScheme->GetBorder( "NoBorder" );
	SetDefaultBorder( pBorder);
	SetDepressedBorder( pBorder );
	SetKeyFocusBorder( pBorder );

	Color defaultFgColor = GetSchemeColor( "Button.TextColor", Color(255, 255, 255, 255), pScheme );
	Color armedFgColor = GetSchemeColor( "Button.ArmedTextColor", Color(255, 255, 255, 255), pScheme );
	Color depressedFgColor = GetSchemeColor( "Button.DepressedTextColor", Color(255, 255, 255, 255), pScheme );

	Color blank(0,0,0,0);
	SetDefaultColor( defaultFgColor, blank );
	SetArmedColor( armedFgColor, blank );
	SetDepressedColor( depressedFgColor, blank );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CImageButton::SetActiveImage( const char *imagename )
{
	int len = Q_strlen( imagename ) + 1;
	m_pszActiveImageName = new char[ len ];
	Q_strncpy( m_pszActiveImageName, imagename, len );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CImageButton::SetInactiveImage( const char *imagename )
{
	int len = Q_strlen( imagename ) + 1;
	m_pszInactiveImageName = new char[ len ];
	Q_strncpy( m_pszInactiveImageName, imagename, len );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CImageButton::SetActiveImage( vgui::IImage *image )
{
	m_pActiveImage = image;

	if ( m_pActiveImage )
	{
		int wide, tall;
		if ( m_bScaleImage )
		{
			// scaling, force the image size to be our size
			GetSize( wide, tall );
			m_pActiveImage->SetSize( wide, tall );
		}
		else
		{
			// not scaling, so set our size to the image size
			m_pActiveImage->GetSize( wide, tall );
			SetSize( wide, tall );
		}
	}

	Repaint();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CImageButton::SetInactiveImage( vgui::IImage *image )
{
	m_pInactiveImage = image;

	if ( m_pInactiveImage )
	{
		int wide, tall;
		if ( m_bScaleImage)
		{
			// scaling, force the image size to be our size
			GetSize( wide, tall );
			m_pInactiveImage->SetSize( wide, tall );
		}
		else
		{
			// not scaling, so set our size to the image size
			m_pInactiveImage->GetSize( wide, tall );
			SetSize( wide, tall );
		}
	}

	Repaint();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CImageButton::OnSizeChanged( int newWide, int newTall )
{
	if ( m_bScaleImage )
	{
		// scaling, force the image size to be our size
		if ( m_pActiveImage )
			m_pActiveImage->SetSize( newWide, newTall );

		if ( m_pInactiveImage )
			m_pInactiveImage->SetSize( newWide, newTall );
	}
	BaseClass::OnSizeChanged( newWide, newTall );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CImageButton::Paint()
{
	if ( IsArmed() )
	{
		// draw the active image
		if ( m_pActiveImage )
		{
			vgui::surface()->DrawSetColor( 255, 255, 255, 255 );
			m_pActiveImage->SetPos( 0, 0 );
			m_pActiveImage->Paint();
		}
	}
	else 
	{
		// draw the inactive image
		if ( m_pInactiveImage )
		{
			vgui::surface()->DrawSetColor( 255, 255, 255, 255 );
			m_pInactiveImage->SetPos( 0, 0 );
			m_pInactiveImage->Paint();
		}
	}

	BaseClass::Paint();
}




//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CCharInfoLoadoutSubPanel::CCharInfoLoadoutSubPanel(Panel *parent) : vgui::PropertyPage(parent, "CharInfoLoadoutSubPanel")
{
	m_iCurrentClassIndex = TF_CLASS_UNDEFINED;

	m_pClassButtons[TF_CLASS_SCOUT] = new CImageButton( this, "scout" );
	m_pClassButtons[TF_CLASS_SOLDIER] = new CImageButton( this, "soldier" );
	m_pClassButtons[TF_CLASS_PYRO] = new CImageButton( this, "pyro" );
	m_pClassButtons[TF_CLASS_DEMOMAN] = new CImageButton( this, "demoman" );
	m_pClassButtons[TF_CLASS_MEDIC] = new CImageButton( this, "medic" );
	m_pClassButtons[TF_CLASS_HEAVYWEAPONS] = new CImageButton( this, "heavyweapons" );
	m_pClassButtons[TF_CLASS_SNIPER] = new CImageButton( this, "sniper" );
	m_pClassButtons[TF_CLASS_ENGINEER] = new CImageButton( this, "engineer" );
	m_pClassButtons[TF_CLASS_SPY] = new CImageButton( this, "spy" );

	m_pLoadoutPanel = new CFullLoadoutPanel( this );
	m_pSelectLabel = NULL;
	m_pLoadoutChangesLabel = NULL;
	m_pNoSteamLabel = NULL;
	m_pClassLabel = NULL;
	m_pItemsLabel = NULL;
	m_bSnapClassLayout = false;
	m_bClassLayoutDirty = false;

	vgui::ivgui()->AddTickSignal( GetVPanel() );

	REGISTER_COLOR_AS_OVERRIDABLE( m_ItemColorNone, "itemcountcolor_noitems" );
	REGISTER_COLOR_AS_OVERRIDABLE( m_ItemColor, "itemcountcolor" );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CCharInfoLoadoutSubPanel::~CCharInfoLoadoutSubPanel()
{
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CCharInfoLoadoutSubPanel::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "Resource/UI/CharInfoLoadoutSubPanel.res" );

	m_pSelectLabel = dynamic_cast<vgui::Label*>( FindChildByName("SelectLabel") );
	m_pLoadoutChangesLabel = dynamic_cast<vgui::Label*>( FindChildByName("LoadoutChangesLabel") );
	m_pNoSteamLabel = dynamic_cast<vgui::Label*>( FindChildByName("NoSteamLabel") );
	m_pClassLabel = dynamic_cast<vgui::Label*>( FindChildByName("ClassLabel") );
	int ignored;
	m_pClassLabel->GetPos( ignored, m_iClassLabelYPos );
	m_pItemsLabel = dynamic_cast<vgui::Label*>( FindChildByName("ItemsLabel") );
	m_pItemsLabel->GetPos( ignored, m_iItemLabelYPos );

	// Start classes sized as if the mouse is in the middle of the screen
	m_iMouseXPos = -1;
	m_bSnapClassLayout = true;
	RecalculateTargetClassLayout();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CCharInfoLoadoutSubPanel::OnPageShow( void )
{
	BaseClass::OnPageShow();

	UpdateModelPanels();
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CCharInfoLoadoutSubPanel::OnSelectionStarted( void )
{
	PostActionSignal( new KeyValues("SelectionUpdate", "open", 1 ) );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CCharInfoLoadoutSubPanel::OnSelectionEnded( void )
{
	PostActionSignal( new KeyValues("SelectionUpdate", "open", 0 ) );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CCharInfoLoadoutSubPanel::OnCancelSelection( void )
{
	PostMessage( m_pLoadoutPanel, new KeyValues("CancelSelection") );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CCharInfoLoadoutSubPanel::OnCommand( const char *command )
{
	if ( !Q_strnicmp( command, "loadout ", 8 ) )
	{
		// Ignore selection while we don't have a steam connection
		if ( !InventoryManager()->RetrievedInventoryFromSteam() )
			return;

		const char *pszClass = command+8;
		if ( pszClass[0] != '\0' )
		{
			for ( int i = TF_FIRST_NORMAL_CLASS; i <= NUM_CLASSES_IN_LOADOUT_PANEL; i++ )
			{
				if ( !Q_stricmp( g_aPlayerClassNames_NonLocalized[i], pszClass ) )
				{
					if ( m_iCurrentClassIndex != i )
					{
						m_iCurrentClassIndex = i;
						UpdateModelPanels();
					}
					return;
				}
			}
		}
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
void CCharInfoLoadoutSubPanel::UpdateModelPanels( void )
{
	bool bClassSelected = ( m_iCurrentClassIndex != TF_CLASS_UNDEFINED );

	m_pLoadoutPanel->SetClass( m_iCurrentClassIndex );
	m_pLoadoutPanel->ShowPanel( bClassSelected );

	m_iLabelSetToClass = TF_CLASS_UNDEFINED;

	PostActionSignal( new KeyValues("ClassSelected", "class", m_iCurrentClassIndex ) );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CCharInfoLoadoutSubPanel::PerformLayout( void )
{
	BaseClass::PerformLayout();

	// Show our changes label if we're alive, and hence won't get the changes immediately
	bool bChangesLabel = false;
	if ( engine->IsInGame() )
	{
		C_TFPlayer *pLocalPlayer = C_TFPlayer::GetLocalTFPlayer();
		if ( pLocalPlayer && pLocalPlayer->IsAlive() && pLocalPlayer->GetObserverMode() == OBS_MODE_NONE )
		{
			bChangesLabel = true;
		}
	}

	if ( !InventoryManager()->RetrievedInventoryFromSteam() )
	{
		m_pNoSteamLabel->SetVisible( true );
		m_pSelectLabel->SetVisible( false );
		m_pLoadoutChangesLabel->SetVisible( false );
	}
	else
	{
		m_pNoSteamLabel->SetVisible( false );
		m_pSelectLabel->SetVisible( true );
		if ( !bChangesLabel )
		{
			m_pSelectLabel->SetPos( 0, m_iSelectLabelY );
			m_pLoadoutChangesLabel->SetVisible( false );
		}
		else
		{
			m_pSelectLabel->SetPos( 0, m_iSelectLabelOnChangesY );
			m_pLoadoutChangesLabel->SetVisible( true );
		}
	}

	m_pClassLabel->SetVisible( false );
	m_pItemsLabel->SetVisible( false );

	m_bClassLayoutDirty = false;

	// Now Layout the class images. 
	for ( int i = TF_FIRST_NORMAL_CLASS; i <= NUM_CLASSES_IN_LOADOUT_PANEL; i++ )
	{
		int iX = m_iClassLayout[i][0];
		int iY = m_iClassLayout[i][1];
		int iWide = m_iClassLayout[i][2];
		int iTall = m_iClassLayout[i][3];

		if ( m_bSnapClassLayout )
		{
			m_pClassButtons[i]->SetBounds( iX, iY, iWide, iTall );
		}
		else
		{
			// Lerp towards the target
			int iCurX, iCurY, iCurWide, iCurTall;
			m_pClassButtons[i]->GetBounds( iCurX, iCurY, iCurWide, iCurTall );
			int iNewX = Lerp( 0.2, iCurX, iX );
			int iNewY = Lerp( 0.2, iCurY, iY );
			int iNewWide = Lerp( 0.2, iCurWide, iWide );
			int iNewTall = Lerp( 0.2, iCurTall, iTall );
			m_pClassButtons[i]->SetBounds( iNewX, iNewY, iNewWide, iNewTall );
			if ( abs(iNewX-iX) > 5 || abs(iNewY-iY) > 5 || abs(iNewWide-iWide) > 5 || abs(iNewTall-iTall) > 5 )
			{
				m_bClassLayoutDirty = true;
			}
		}
	}

	// We need to do our own management of cursor arming in the buttons, because the curserentered/exited code can't
	// deal with the way we resize the buttons without the cursor moving. 
	int iBestButton = -1;
	int iBestZ = 0;
	int x,y;
	vgui::input()->GetCursorPos(x, y);
	for ( int i = TF_FIRST_NORMAL_CLASS; i <= NUM_CLASSES_IN_LOADOUT_PANEL; i++ )
	{
		m_pClassButtons[i]->SetArmed( false );

		m_pClassButtons[i]->SetEnabled( InventoryManager()->RetrievedInventoryFromSteam() );

		if ( m_pClassButtons[i]->IsWithin( x,y ) && iBestZ < m_pClassButtons[i]->GetZPos() )
		{
			iBestButton = i;
			iBestZ = m_pClassButtons[i]->GetZPos();
		}
	}

	if ( iBestButton >= TF_FIRST_NORMAL_CLASS && iBestButton <= NUM_CLASSES_IN_LOADOUT_PANEL )
	{
		m_pClassButtons[iBestButton]->SetArmed( true );

		if ( m_iLabelSetToClass != iBestButton )
		{
			const wchar_t *wszClassName = g_pVGuiLocalize->Find( g_aPlayerClassNames[iBestButton] );
			m_pClassLabel->SetText( wszClassName );

			// PREITEMHACK: 
			if ( !ClassHasUnlockableWeapons(iBestButton) )
			{
				const wchar_t *wszItemsName = g_pVGuiLocalize->Find( "#NoItemsExistShort" );
				m_pItemsLabel->SetText( wszItemsName );
				m_pItemsLabel->SetFgColor( m_ItemColorNone );
			}
			else
			{
				CUtlVector<CScriptCreatedItem*> pList;
				int iNumItems = InventoryManager()->GetAllUsableItemsForSlot( iBestButton, -1, &pList );

				if ( !iNumItems )
				{
					const wchar_t *wszItemsName = g_pVGuiLocalize->Find( "#NoItemsFoundShort" );
					m_pItemsLabel->SetText( wszItemsName );
					m_pItemsLabel->SetFgColor( m_ItemColorNone );
				}
				else if ( iNumItems == 1 )
				{
					const wchar_t *wszItemsName = g_pVGuiLocalize->Find( "#ItemsFoundShortOne" );
					m_pItemsLabel->SetText( wszItemsName );
					m_pItemsLabel->SetFgColor( m_ItemColor );
				}
				else
				{
					wchar_t wzCount[10];
					_snwprintf( wzCount, ARRAYSIZE( wzCount ), L"%d", iNumItems );
					wchar_t	wTemp[32];
					g_pVGuiLocalize->ConstructString( wTemp, sizeof( wTemp ), g_pVGuiLocalize->Find("ItemsFoundShort"), 1, wzCount );
					m_pItemsLabel->SetText( wTemp );
					m_pItemsLabel->SetFgColor( m_ItemColor );
				}
			}

			m_iLabelSetToClass = iBestButton;
		}

		int iPos = 0;
		for ( int i = TF_FIRST_NORMAL_CLASS; i <= NUM_CLASSES_IN_LOADOUT_PANEL; i++ )
		{
			if ( iRemapIndexToClass[i] == iBestButton )
			{
				iPos = i;
				break;
			}
		}
		Assert(iPos != 0 );
		int iXLeft = (GetWide() - ((m_iClassWideMin * NUM_CLASSES_IN_LOADOUT_PANEL) + (m_iClassXDelta * (NUM_CLASSES_IN_LOADOUT_PANEL-1)))) * 0.5;
		int iBaseX = iXLeft + ((m_iClassWideMin + m_iClassXDelta) * (iPos-1));
		int iCenterX = iBaseX + (m_iClassWideMin * 0.5);

		m_pClassLabel->SetVisible( true );
		m_pClassLabel->SetPos( iCenterX - (m_pClassLabel->GetWide() * 0.5), m_iClassLabelYPos );
		m_pItemsLabel->SetVisible( true );
		m_pItemsLabel->SetPos( iCenterX - (m_pItemsLabel->GetWide() * 0.5), m_iItemLabelYPos );
	}

	m_bSnapClassLayout = false;
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CCharInfoLoadoutSubPanel::OnTick( void )
{
	if ( m_iCurrentClassIndex != TF_CLASS_UNDEFINED )
		return;
	if ( !IsVisible() )
		return;

	// Don't respond to the mouse if we don't have items
	if ( !InventoryManager()->RetrievedInventoryFromSteam() )
		return;

	int x, y;
	vgui::input()->GetCursorPos(x, y);

	// Ignore mouse movement outside the buttons
	bool bWithin = false;
	for ( int i = TF_FIRST_NORMAL_CLASS; i <= NUM_CLASSES_IN_LOADOUT_PANEL; i++ )
	{
		if ( m_pClassButtons[i]->IsWithin(x,y) )
		{
			bWithin = true;
			break;
		}
	}

	if ( bWithin )
	{
		m_iMouseXPos = x;
		RecalculateTargetClassLayout();
		m_bClassLayoutDirty = true;
	}
	else
	{
		// Hide the class label
		if ( m_iMouseXPos != -1 )
		{
			m_iMouseXPos = -1;
			RecalculateTargetClassLayout();
			m_bClassLayoutDirty = true;
		}

		m_iLabelSetToClass = TF_CLASS_UNDEFINED;
		m_pClassLabel->SetVisible( false );
		m_pItemsLabel->SetVisible( false );
	}

	if ( m_bClassLayoutDirty )
	{
		InvalidateLayout();
	}
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CCharInfoLoadoutSubPanel::RecalculateTargetClassLayout( void )
{
	// Now Layout the class images. 
	for ( int i = TF_FIRST_NORMAL_CLASS; i <= NUM_CLASSES_IN_LOADOUT_PANEL; i++ )
	{
		int iIndex = GetRemappedMenuIndexForClass(i);

		// Figure out where we'd be unscaled
		int iXLeft = (GetWide() - ((m_iClassWideMin * NUM_CLASSES_IN_LOADOUT_PANEL) + (m_iClassXDelta * (NUM_CLASSES_IN_LOADOUT_PANEL-1)))) * 0.5;
		int iBaseX = iXLeft + ((m_iClassWideMin + m_iClassXDelta) * (iIndex-1));

		// Scale based on distance from the mouse cursor.
		int iCenterX = iBaseX + (m_iClassWideMin * 0.5);

		float flScale = 0.0;
		if ( m_iMouseXPos >= 0 )
		{
			flScale = RemapValClamped( abs(m_iMouseXPos - iCenterX), m_iClassDistanceMin, m_iClassDistanceMax, 1.0, 0.0 );
		}

		float iWide = RemapValClamped( flScale, 0.0, 1.0, m_iClassWideMin, m_iClassWideMax );
		float iTall = RemapValClamped( flScale, 0.0, 1.0, m_iClassTallMin, m_iClassTallMax );

		int iY = m_iClassYPos - ((iTall - m_iClassTallMin) * 0.5);
		int iX = iBaseX - ((iWide - m_iClassWideMin) * 0.5);

		m_pClassButtons[i]->SetZPos( flScale * 100 );

		// Cache off the target bounds for this class button
		m_iClassLayout[i][0] = iX;
		m_iClassLayout[i][1] = iY;
		m_iClassLayout[i][2] = iWide;
		m_iClassLayout[i][3] = iTall;
	}
}
