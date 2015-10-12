#include "cbase.h"
#include "nb_horiz_list.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/ScrollBar.h"
#include "vgui_bitmapbutton.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CNB_Horiz_List::CNB_Horiz_List( vgui::Panel *parent, const char *name ) : BaseClass( parent, name )
{
	// == MANAGED_MEMBER_CREATION_START: Do not edit by hand ==
	m_pBackgroundImage = new vgui::ImagePanel( this, "BackgroundImage" );
	m_pForegroundImage = new vgui::ImagePanel( this, "ForegroundImage" );
	m_pLeftArrowButton = new CBitmapButton( this, "LeftArrowButton", "" );
	m_pRightArrowButton = new CBitmapButton( this, "RightArrowButton", "" );	
	// == MANAGED_MEMBER_CREATION_END ==
	m_pHorizScrollBar = new vgui::ScrollBar( this, "HorizScrollBar", false );
	m_pHorizScrollBar->AddActionSignalTarget( this );
	m_pLeftArrowButton->AddActionSignalTarget( this );
	m_pRightArrowButton->AddActionSignalTarget( this );
	m_pLeftArrowButton->SetCommand( "LeftArrow" );
	m_pRightArrowButton->SetCommand( "RightArrow" );

	m_pForegroundImage->SetMouseInputEnabled( false );

	m_pChildContainer = new vgui::Panel( this, "ChildContainer" );

	m_nHighlightedEntry = -1;

	m_flContainerPos = 0;
	m_flContainerTargetPos = 0;
	m_bShowScrollBar = true;
	m_bShowArrows = false;
	m_bHighlightOnMouseOver = true;
	m_nEntryWide = 10;
}

CNB_Horiz_List::~CNB_Horiz_List()
{

}

void CNB_Horiz_List::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	
	LoadControlSettings( "resource/ui/nb_horiz_list.res" );

	color32 regular;
	regular.r = 224;
	regular.g = 224;
	regular.b = 224;
	regular.a = 224;

	color32 white;
	white.r = 255;
	white.g = 255;
	white.b = 255;
	white.a = 255;

	color32 dark;
	dark.r = 128;
	dark.g = 128;
	dark.b = 128;
	dark.a = 128;

	m_pLeftArrowButton->SetImage( CBitmapButton::BUTTON_ENABLED, "vgui/arrow_left", regular );
	m_pLeftArrowButton->SetImage( CBitmapButton::BUTTON_ENABLED_MOUSE_OVER, "vgui/arrow_left", white );
	m_pLeftArrowButton->SetImage( CBitmapButton::BUTTON_PRESSED, "vgui/arrow_left", regular );
	m_pLeftArrowButton->SetImage( CBitmapButton::BUTTON_DISABLED, "vgui/arrow_left", dark );

	m_pRightArrowButton->SetImage( CBitmapButton::BUTTON_ENABLED, "vgui/arrow_right", regular );
	m_pRightArrowButton->SetImage( CBitmapButton::BUTTON_ENABLED_MOUSE_OVER, "vgui/arrow_right", white );
	m_pRightArrowButton->SetImage( CBitmapButton::BUTTON_PRESSED, "vgui/arrow_right", regular );
	m_pRightArrowButton->SetImage( CBitmapButton::BUTTON_DISABLED, "vgui/arrow_right", dark );

	m_bInitialPlacement = true;

	m_pLeftArrowButton->SetVisible( m_bShowArrows );
	m_pRightArrowButton->SetVisible( m_bShowArrows );
}

void CNB_Horiz_List::PerformLayout()
{
	BaseClass::PerformLayout();

	// stack up children side by side
	int curx = 0;
	int padding = 0;
	int maxh = 0;
	int entry_tall;
	for ( int i = 0; i < m_Entries.Count(); i++ )
	{
		int x, y;
		m_Entries[i]->GetPos( x, y );
		
		x = curx;
		m_Entries[i]->SetPos( x, y );
		m_Entries[i]->InvalidateLayout( true );

		m_Entries[i]->GetSize( m_nEntryWide, entry_tall );
		maxh = MAX( maxh, entry_tall );

		curx += m_nEntryWide + padding;
	}
	m_pChildContainer->SetSize( curx - padding, maxh );		// stretch container to fit all children
	
	// set our height from the tallest entry
	int sw, sh;
	GetSize( sw, sh );	
	m_pBackgroundImage->SetSize( sw, maxh );
	m_pForegroundImage->SetSize( sw, maxh );

	int ax, ay, aw, ah;
	m_pLeftArrowButton->InvalidateLayout( true );
	m_pLeftArrowButton->GetSize( aw, ah );
	m_pLeftArrowButton->GetPos( ax, ay );
	m_pLeftArrowButton->SetPos( ax, maxh * 0.5f - ah * 0.5f );

	m_pRightArrowButton->InvalidateLayout( true );
	m_pRightArrowButton->GetSize( aw, ah );
	m_pRightArrowButton->GetPos( ax, ay );
	m_pRightArrowButton->SetPos( ax, maxh * 0.5f - ah * 0.5f );

	if ( m_bShowScrollBar )
	{
		int sbx, sby, sbw, sbt;
		m_pHorizScrollBar->GetBounds( sbx, sby, sbw, sbt );
		m_pHorizScrollBar->SetPos( sbx, maxh );
		//maxh = MAX( maxh, sby + sbt );
		maxh += sbt;

		int cw = m_pChildContainer->GetWide();
		cw += m_nEntryWide * 2;	// pad by 2 entries - assumes all entries are the same size
		int xrange = MAX( 0, cw - GetWide() );
		m_pHorizScrollBar->SetRange( 0, xrange + GetWide() );
		m_pHorizScrollBar->SetRangeWindow( GetWide() );
		m_pChildContainer->SetPos( m_nEntryWide - m_pHorizScrollBar->GetValue(), 0 );
	}

	SetSize( sw, maxh );
}

#define SCROLL_SPEED 1200.0f

void CNB_Horiz_List::OnThink()
{
	BaseClass::OnThink();

	if ( m_bHighlightOnMouseOver )
	{
		for ( int i = 0; i < m_Entries.Count(); i++ )
		{
			if ( m_Entries[i]->IsCursorOver() )
			{
				SetHighlight( i );
				break;
			}
		}
	}

	vgui::Panel *pHighlighted = GetHighlightedEntry();
	if ( !pHighlighted )
		return;

	int x, y;
	pHighlighted->GetPos( x, y );
	m_flContainerTargetPos = YRES( 154 ) - x;

	if ( m_bInitialPlacement )
	{
		m_bInitialPlacement = false;
		m_flContainerPos = m_flContainerTargetPos;
	}
	else
	{
		if ( m_flContainerPos < m_flContainerTargetPos )
		{
			m_flContainerPos = MIN( m_flContainerPos + gpGlobals->frametime * SCROLL_SPEED, m_flContainerTargetPos );
		}
		else if ( m_flContainerPos > m_flContainerTargetPos )
		{
			m_flContainerPos = MAX( m_flContainerPos - gpGlobals->frametime * SCROLL_SPEED, m_flContainerTargetPos );
		}
	}
	//Msg( "m_flContainerPos = %f target = %f\n", m_flContainerPos, m_flContainerTargetPos );
	if ( !m_bShowScrollBar )
	{
		m_pChildContainer->SetPos( m_flContainerPos, 0 );
	}

	m_pLeftArrowButton->SetEnabled( m_nHighlightedEntry > 0 );
	m_pRightArrowButton->SetEnabled( m_nHighlightedEntry < m_Entries.Count() - 1 );
}

void CNB_Horiz_List::OnCommand( const char *command )
{
	if ( !Q_stricmp( command, "LeftArrow" ) )
	{
		if ( m_nHighlightedEntry > 0 )
		{
			m_nHighlightedEntry--;
		}
		return;
	}
	else if ( !Q_stricmp( command, "RightArrow" ) )
	{
		if ( m_nHighlightedEntry < m_Entries.Count() - 1 )
		{
			m_nHighlightedEntry++;
		}
		return;
	}
	BaseClass::OnCommand( command );
}

void CNB_Horiz_List::AddEntry( vgui::Panel *pPanel )
{
	pPanel->SetParent( m_pChildContainer );
	vgui::PHandle handle;
	handle = pPanel;
	m_Entries.AddToTail( handle );

	if ( m_nHighlightedEntry == -1 && m_Entries.Count() == 2 )
	{
		m_nHighlightedEntry = 1;	// always select the 2nd entry in the list at the start
	}
	InvalidateLayout();
}

vgui::Panel* CNB_Horiz_List::GetHighlightedEntry()
{
	if ( m_nHighlightedEntry < 0 || m_nHighlightedEntry >= m_Entries.Count() )
		return NULL;

	return m_Entries[ m_nHighlightedEntry ].Get();
}

void CNB_Horiz_List::SetHighlight( int nEntryIndex )
{
	if ( nEntryIndex < 0 || nEntryIndex >= m_Entries.Count() )
		return;

	m_nHighlightedEntry = nEntryIndex;
}

void CNB_Horiz_List::OnSliderMoved( int position )
{
	InvalidateLayout();
	Repaint();

	// figure out which item is in the middle and highlight it
	int nChildOffset = m_nEntryWide - m_pHorizScrollBar->GetValue();
	int nClosestEntry = -1;
	int nClosestDist = INT_MAX;
	for ( int i = 0; i < m_Entries.Count(); i++ )
	{
		int x, y;
		m_Entries[i]->GetPos( x, y );
		int nDist = abs( ( ( GetWide() * 0.5f ) - nChildOffset ) - x );
		if ( nDist < nClosestDist )
		{
			nClosestDist = nDist;
			nClosestEntry = i;
		}
	}
	if ( nClosestEntry != -1 )
	{
		SetHighlight( nClosestEntry );
	}
}