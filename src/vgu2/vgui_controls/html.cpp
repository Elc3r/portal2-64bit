//========= Copyright 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
// This class is a message box that has two buttons, ok and cancel instead of
// just the ok button of a message box. We use a message box class for the ok button
// and implement another button here.
//
// $NoKeywords: $
//=============================================================================//

#include "vgui_controls/pch_vgui_controls.h"
#include <vgui_controls/EditablePanel.h>
#include <vgui_controls/Menu.h>
#include "tier0/vprof.h"

#include "offlinemode.h"

// memdbgon must be the last include file in a .cpp file
#include "tier0/memdbgon.h"

using namespace vgui;


//-----------------------------------------------------------------------------
// Purpose: A simple passthrough panel to render the border onto the HTML widget
//-----------------------------------------------------------------------------
class HTMLInterior : public Panel
{
	DECLARE_CLASS_SIMPLE( HTMLInterior, Panel );
public:
	HTMLInterior( HTML *parent ) : BaseClass( parent, "HTMLInterior" ) 
	{ 	
		m_pHTML = parent; 
		SetPaintBackgroundEnabled( false );
		SetKeyBoardInputEnabled( false );
		SetMouseInputEnabled( false );
	}


	/*virtual void Paint()
	{
		// super-hacky paint
		PaintAppearanceBackground();
		PaintAppearance();
	}*/

private:
	HTML *m_pHTML;
};


//-----------------------------------------------------------------------------
// Purpose: a vgui container for popup menus displayed by a control, only 1 menu for any control can be visible at a time
//-----------------------------------------------------------------------------
class PopupMenuHost : public vgui::Menu
{
	DECLARE_CLASS_SIMPLE( PopupMenuHost, Menu );
public:
	PopupMenuHost( HTML *parent, const char *panelName ) : Menu( parent, panelName ) { m_pParent = parent; m_bIgnoreKillFocusForNextFrame = true; }
	~PopupMenuHost() {} 

	virtual void PaintBackground();

	virtual void OnMousePressed(MouseCode code);
	virtual void OnMouseReleased(MouseCode code);
	virtual void OnCursorMoved(int x,int y);
	virtual void OnMouseDoublePressed(MouseCode code);
	virtual void OnKeyTyped(wchar_t unichar);
	virtual void OnKeyCodeTyped(KeyCode code);
	virtual void OnKeyCodeReleased(KeyCode code);
	virtual void OnMouseWheeled(int delta);

	virtual void OnKillFocus()
	{
		if ( !m_bIgnoreKillFocusForNextFrame )
		{
			BaseClass::OnKillFocus();
			if ( m_pParent->GetIHTML() )
				m_pParent->GetIHTML()->HidePopup();
		}
	}

	virtual void SetVisible( bool bState )
	{
		if ( bState )
			m_bIgnoreKillFocusForNextFrame = true;
		BaseClass::SetVisible( bState );
	}

	virtual void OnThink()
	{
		VPROF_BUDGET( "PopupMenuHost::OnThink()", VPROF_BUDGETGROUP_OTHER_VGUI );
		BaseClass::OnThink();
		if ( m_bIgnoreKillFocusForNextFrame )
			m_bIgnoreKillFocusForNextFrame = false;
	}

	virtual void PerformLayout()
	{
		// no op the perform layout as we just render the html controls popup texture into it
		// we don't want the menu logic trying to play with its size
	}


private:
	HTML *m_pParent;
	IImage *picture;
	int m_iMouseX;
	int m_iMouseY;
	bool m_bIgnoreKillFocusForNextFrame;
};


//-----------------------------------------------------------------------------
// Purpose: container class for any external popup windows the browser requests
//-----------------------------------------------------------------------------
class HTMLPopup : public vgui::Frame
{
	DECLARE_CLASS_SIMPLE( HTMLPopup, vgui::Frame );
	class PopupHTML : public vgui::HTML
	{
		DECLARE_CLASS_SIMPLE( PopupHTML, vgui::HTML );
	public:
		PopupHTML( Frame *parent, const char *pchName, bool allowJavaScript , bool bPopupWindow  ) : HTML( parent, pchName, allowJavaScript, bPopupWindow ) { m_pParent = parent; }

		virtual void SetHTMLTitle( const char *pchTitle )
		{
			BaseClass::SetHTMLTitle( pchTitle );
			m_pParent->SetTitle( pchTitle, true );
		}

	private:
		Frame *m_pParent;
	};
public:
	HTMLPopup( Panel *parent, const char *pchURL, const char *pchTitle ) : Frame( NULL, "HtmlPopup", true )
	{
		m_pHTML = new PopupHTML( this, "htmlpopupchild", true, true );
		m_pHTML->OpenURL( pchURL, NULL, false );
		SetTitle( pchTitle, true );
	}

	~HTMLPopup()
	{
	}

	enum
	{
		vert_inset = 40,
		horiz_inset = 6
	};

	void PerformLayout()
	{
		BaseClass::PerformLayout();
		int wide, tall;
		GetSize( wide, tall );
		m_pHTML->SetPos( horiz_inset, vert_inset );
		m_pHTML->SetSize( wide - horiz_inset*2, tall - vert_inset*2 );
	}

	void SetBounds( int x, int y, int wide, int tall )
	{
		BaseClass::SetBounds( x, y, wide + horiz_inset*2, tall + vert_inset*2 );
	}

	MESSAGE_FUNC( OnCloseWindow, "OnCloseWindow" )
	{
		Close();
	}
private:
	PopupHTML *m_pHTML;
};


vgui::Panel *HTML_NoJavascript_Factory()
{
	return new HTML( NULL, NULL, false );
}

vgui::Panel *HTML_Javascript_Factory()
{
	return new HTML( NULL, NULL, true );
}

//DECLARE_BUILD_FACTORY_CUSTOM_ALIAS( HTML, HTML_NoJavascript, HTML_NoJavascript_Factory );
//DECLARE_BUILD_FACTORY_CUSTOM_ALIAS( HTML, HTML_Javascript, HTML_Javascript_Factory );

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
HTML::HTML(Panel *parent, const char *name, bool allowJavaScript, bool bPopupWindow) : Panel(parent, name)
{
	m_pInteriorPanel = new HTMLInterior( this );
	SetPostChildPaintEnabled( true );
	m_HtmlWindow = surface()->CreateHTMLWindow( this, GetVPanel() );
	Assert(m_HtmlWindow != NULL);
	m_iNextFrameTime=0;
	m_iAnimTime=0;
	m_iScrollBorderX=m_iScrollBorderY=0;
	m_iLastScrollX = m_iLastScrollY = 0;
	m_bScrollBarEnabled = true;
	m_bContextMenuEnabled = false; // context menu off by default 
	m_bNewWindowsOnly = false;
	m_bSetVisibleOnPerformLayout = false;
	m_OnCreateNewWindowCallback = NULL;
	m_flNextScrollBarsCalc = 0;
	m_iMouseX = m_iMouseY = 0;
	m_bSizeDirty = false;
	m_bDoneFirstContentLoad = false;
	m_nViewSourceAllowedIndex = -1;
	m_iWideLastHTMLSize = m_iTalLastHTMLSize = 0;
	m_bLoadingNewPage = false;
	m_bAllowPopupHTMLWindows = false;
	if ( surface()->SupportsFeature( ISurface::DIRECT_HWND_RENDER ) )
	{
		SetCursor( dc_blank );
	}

	_hbar = new ScrollBar(this, "HorizScrollBar", false);
	_hbar->SetVisible(false);
	_hbar->AddActionSignalTarget(this);

	_vbar = new ScrollBar(this, "VertScrollBar", true);
	_vbar->SetVisible(false);
	_vbar->AddActionSignalTarget(this);

	m_pPopupMenuHost = new PopupMenuHost( this, "PopupMenuHost" );
	m_pPopupMenuHost->SetPaintBackgroundEnabled( true );
	m_pPopupMenuHost->SetVisible( false );

	m_pContextMenu = new Menu( this, "contextmenu" );
	m_pContextMenu->AddMenuItem( "#vgui_HTMLBack", new KeyValues( "Command", "command", "back" ), this );
	m_pContextMenu->AddMenuItem( "#vgui_HTMLForward", new KeyValues( "Command", "command", "forward" ), this );
	m_pContextMenu->AddMenuItem( "#vgui_HTMLReload", new KeyValues( "Command", "command", "reload" ), this );
	m_pContextMenu->AddMenuItem( "#vgui_HTMLStop", new KeyValues( "Command", "command", "stop" ), this );
	m_pContextMenu->AddSeparator();
	m_pContextMenu->AddMenuItem( "#TextEntry_Copy", new KeyValues( "Command", "command", "copy" ), this );
	m_pContextMenu->AddMenuItem( "#TextEntry_Paste", new KeyValues( "Command", "command", "paste" ), this );
	m_pContextMenu->AddSeparator();
	m_nViewSourceAllowedIndex = m_pContextMenu->AddMenuItem( "#vgui_HTMLViewSource", new KeyValues( "Command", "command", "viewsource" ), this );
}


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
HTML::~HTML()
{
	m_pContextMenu->MarkForDeletion();

	if ( m_HtmlWindow )
	{
		surface()->DeleteHTMLWindow(m_HtmlWindow);
		m_HtmlWindow = NULL;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Handle message to change our cursor
//-----------------------------------------------------------------------------
void HTML::OnSetCursorVGUI( int cursor )
{
	SetCursor( (HCursor)cursor );
}

//-----------------------------------------------------------------------------
// Purpose: sets up colors/fonts/borders
//-----------------------------------------------------------------------------
void HTML::ApplySchemeSettings(IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);
	BrowserResize();
	ivgui()->AddTickSignal(GetVPanel(), 16 ); // tickle ourselves every 20msec so we can animate properly, only actually draws if the control changes
}


//-----------------------------------------------------------------------------
// Purpose: Causes the HTML window to repaint itself every n ms, to allow animaited gifs and the like
//-----------------------------------------------------------------------------
void HTML::StartAnimate(int time)
{
	// a tick signal to let the web page re-render itself, in case of animated images
	ivgui()->AddTickSignal(GetVPanel());
	m_iAnimTime=time;

}


//-----------------------------------------------------------------------------
// Purpose: stops the repainting
//-----------------------------------------------------------------------------
void HTML::StopAnimate()
{
	m_iNextFrameTime=0xffffffff; // next update is at infinity :)
	m_iAnimTime=0;

}


const char *HTML::GetOpenedPage()
{
	if ( m_HtmlWindow )
		return m_HtmlWindow->GetOpenedPage();

	return NULL;
}


//-----------------------------------------------------------------------------
// Purpose: overrides panel class, paints a texture of the HTML window as a background
//-----------------------------------------------------------------------------
void HTML::Paint()
{
	VPROF_BUDGET( "HTML::Paint()", VPROF_BUDGETGROUP_OTHER_VGUI );

	if ( m_bSizeDirty )
	{
		m_bSizeDirty = false;
		// Tell IE
		BrowserResize();

		// Do this after we tell IE!
		int w,h;
		GetSize( w, h );
		CalcScrollBars(w,h);
	}


	BaseClass::Paint();
	if ( !m_HtmlWindow )
		return;

	if ( m_HtmlWindow->IsIERender() && surface()->SupportsFeature( ISurface::DIRECT_HWND_RENDER ) )
	{
	}
	else
	{
		if ( m_HtmlWindow )
		{
			int w, h;
			GetSize(w, h);
			if ( m_HtmlWindow->IsIERender() )
				CalcScrollBars(w, h);

			if ( ( m_HtmlWindow->IsIERender() || m_bDoneFirstContentLoad ) && !m_bLoadingNewPage )
				surface()->PaintHTMLWindow(m_HtmlWindow);
			if ( m_HtmlWindow->IsIERender() )
			{
				// the window is a textured background
				picture = m_HtmlWindow->GetBitmap();	
				if (picture)
				{
					surface()->DrawSetColor( GetBgColor() );

					picture->SetPos( 0, 0 );


					picture->Paint();
				}
			}
		}

		// If we have scrollbars, we need to draw the bg color under them, since the browser
		// bitmap is a checkerboard under them, and they are transparent in the in-game client
		if ( m_iScrollBorderX > 0 || m_iScrollBorderY > 0 )
		{
			int w, h;
			GetSize( w, h );
			IBorder *border = GetBorder();
			int left = 0, top = 0, right = 0, bottom = 0;
			if ( border )
			{
				border->GetInset( left, top, right, bottom );
			}
			surface()->DrawSetColor( GetBgColor() );
			if ( m_iScrollBorderX )
			{
				surface()->DrawFilledRect( w-m_iScrollBorderX - right, top, w, h - bottom );
			}
			if ( m_iScrollBorderY )
			{
				surface()->DrawFilledRect( left, h-m_iScrollBorderY - bottom, w-m_iScrollBorderX - right, h );
			}
		}

	}
}

void PopupMenuHost::PaintBackground()
{
	BaseClass::PaintBackground();

	if ( m_pParent->GetIHTML() )
	{
		//surface()->PaintHTMLWindowPopup( m_pParent->GetIHTML() );
	}
	Repaint();
}


//-----------------------------------------------------------------------------
// Purpose: causes a repaint when the layout changes
//-----------------------------------------------------------------------------
void HTML::PerformLayout()
{
	BaseClass::PerformLayout();
	Repaint();
	if ( m_bSetVisibleOnPerformLayout )
	{
		if ( m_HtmlWindow )
			m_HtmlWindow->SetVisible( true );
		m_bSetVisibleOnPerformLayout= false;
	}

	int vbarInset = _vbar->IsVisible() ? _vbar->GetWide() : 0;
	int maxw = GetWide() - vbarInset;
	m_pInteriorPanel->SetBounds( 0, 0, maxw, GetTall() );
}


//-----------------------------------------------------------------------------
// Purpose: passthru to the HTML surface widget
//-----------------------------------------------------------------------------
void HTML::SetVisible( bool state )
{
	BaseClass::SetVisible( state );
	int w, h;
	GetSize(w, h);
	CalcScrollBars(w, h);
	BrowserResize();

	if ( !state ) // allow the visibleonlayout flag to be turned off
	{
		m_bSetVisibleOnPerformLayout = false;
	}

	if ( IsLayoutInvalid() && state ) // only set visible on performlayout IF you are setting it visible
	{
		m_bSetVisibleOnPerformLayout = true;
	}
	else if ( m_HtmlWindow )
	{
		m_HtmlWindow->SetVisible( state );
	}
}


//-----------------------------------------------------------------------------
// Purpose: updates the underlying HTML surface widgets position
//-----------------------------------------------------------------------------
void HTML::OnMove()
{
	BaseClass::OnMove();
	BrowserResize();
	if ( m_pPopupMenuHost && m_pPopupMenuHost->IsVisible() )
	{
		m_pPopupMenuHost->SetVisible( false );
	}
}


//-----------------------------------------------------------------------------
// Purpose: calculates the need for and position of both horizontal and vertical scroll bars
//-----------------------------------------------------------------------------
void HTML::CalcScrollBars(int w, int h)
{
	if ( !m_HtmlWindow || ( m_HtmlWindow && m_HtmlWindow->IsIERender() && system()->GetCurrentTime() < m_flNextScrollBarsCalc ) )
		return;
	m_flNextScrollBarsCalc = system()->GetCurrentTime() + 0.1;

	bool bScrollbarVisible = _vbar->IsVisible();

	if ( m_HtmlWindow && m_HtmlWindow->IsIERender() )
	{
		int img_w, img_h;
		if ( m_bScrollBarEnabled && m_HtmlWindow)
		{
			m_HtmlWindow->GetHTMLSize(img_w, img_h);

			if ( img_w < 0 || img_h < 0 )
			{
				m_iScrollBorderX = 0;
				m_iScrollBorderY=0;
				_vbar->SetVisible(false);
				_hbar->SetVisible(false);
				BrowserResize();
				if ( bScrollbarVisible )
					InvalidateLayout();
				return;
			}

			if (img_h > h)
			{
				if (!_vbar->IsVisible())
				{
					InvalidateLayout();
					_vbar->SetVisible(true);
					// displayable area has changed, need to force an update
					PostMessage(this, new KeyValues("ScrollBarSliderMoved"), 0.02f);
				}

				_vbar->SetEnabled(false);
				_vbar->SetRangeWindow( h/2 );
				_vbar->SetRange( 0, img_h - h/2); // we want the range [0.. (img_h - h)], but the scrollbar actually returns [0..(range-rangeWindow)] so make sure -h gets deducted from the max range value	
				_vbar->SetButtonPressedScrollValue( 5 );

				_vbar->SetPos(w - (_vbar->GetWide()), 0);
				if (img_w > w)
				{
					_vbar->SetSize(_vbar->GetWide(), h-_hbar->GetTall());
				}
				else
				{
					_vbar->SetSize(_vbar->GetWide(), h);
				}
				m_iScrollBorderX=_vbar->GetWide();
			}
			else
			{
				m_iScrollBorderX=0;
				_vbar->SetVisible(false);
				BrowserResize();
			}

			if (img_w > w)
			{
				if (!_hbar->IsVisible())
				{
					_hbar->SetVisible(true);
					_vbar->InvalidateLayout();
					InvalidateLayout();
					// displayable area has changed, need to force an update
					PostMessage(this, new KeyValues("ScrollBarSliderMoved"), 0.02f);
				}

				_hbar->SetEnabled(false);
				_hbar->SetRangeWindow( w/2 );
				_hbar->SetRange( 0, img_w - w/2);	
				_hbar->SetButtonPressedScrollValue( 5 );

				_hbar->SetPos( 0, h - (_vbar->GetWide()) - 1);
				if(img_h>h)
				{
					_hbar->SetSize(w-_vbar->GetWide(),_vbar->GetWide());
				}
				else
				{
					_hbar->SetSize(w,_vbar->GetWide());	
				}

				m_iScrollBorderY=_vbar->GetWide();

			}
			else
			{
				m_iScrollBorderY=0;
				if ( _hbar->IsVisible() )
				{
					_hbar->SetVisible(false);
					InvalidateLayout();
					PostMessage(this, new KeyValues("ScrollBarSliderMoved"), 0.02f);
				}
				BrowserResize();
			}
		}
		else
		{
			m_iScrollBorderX = 0;
			m_iScrollBorderY=0;
			if ( _vbar->IsVisible() )
			{
				_vbar->SetVisible(false);
				InvalidateLayout();
			}

			if ( _hbar->IsVisible() )
			{
				_hbar->SetVisible(false);
				InvalidateLayout();
			}
			BrowserResize();
		}
	}
	else if ( m_HtmlWindow )
	{
		if ( m_bScrollBarEnabled && m_HtmlWindow)
		{
			for ( int i = 0; i < 2; i++ )
			{
				int scrollx, scrolly, scrollwide, scrolltall;
				bool bVisible = false;
				if ( i==0 )
				{
					m_HtmlWindow->HorizontalScrollBarSize( scrollx, scrolly, scrollwide, scrolltall );
					bVisible = m_HtmlWindow->IsHorizontalScrollBarVisible();

					// scrollbar positioning tweaks - should be moved into a resource file
					scrollwide += 14;
					scrolltall += 5;
				}
				else
				{
					m_HtmlWindow->VerticalScrollBarSize( scrollx, scrolly, scrollwide, scrolltall );
					bVisible = m_HtmlWindow->IsVeritcalScrollBarVisible();

					// scrollbar positioning tweaks - should be moved into a resource file
					//scrollx -= 3;
					if ( m_HtmlWindow->IsHorizontalScrollBarVisible() )
						scrolltall += 16;
					else
						scrolltall -= 2;

					scrollwide += 5;
				}

				if ( bVisible && scrollwide && scrolltall )
				{
					int panelWide, panelTall;
					GetSize( panelWide, panelTall );

					vgui::ScrollBar *bar = _vbar; 
					if ( i == 0 )
						bar = _hbar;

					if (!bar->IsVisible())
					{
						bar->SetVisible(true);
						// displayable area has changed, need to force an update
						PostMessage(this, new KeyValues("OnSliderMoved"), 0.02f);
					}

					int rangeWindow = panelTall - scrollwide;
					if ( i==0 )
						rangeWindow = panelWide - scrolltall;
					int range = m_HtmlWindow->VerticalScrollMax();
					if ( i == 0 )
						range = m_HtmlWindow->HorizontalScrollMax();
					int curValue = m_HtmlWindow->VerticalScroll();
					if ( i == 0 )
						curValue = m_HtmlWindow->HorizontalScroll();

					bar->SetEnabled(false);
					bar->SetRangeWindow( rangeWindow );
					bar->SetRange( 0, range ); // we want the range [0.. (img_h - h)], but the scrollbar actually returns [0..(range-rangeWindow)] so make sure -h gets deducted from the max range value	
					bar->SetButtonPressedScrollValue( 5 );
					if ( curValue > ( bar->GetValue() + 5 ) || curValue < (bar->GetValue() - 5 ) )
						bar->SetValue( curValue );

					if ( i == 0 )
					{
						bar->SetPos( 0, h - scrolltall - 1 );
						bar->SetWide( scrollwide );
					}
					else
					{
						bar->SetPos( w - scrollwide + 1, 0 );
						bar->SetTall( scrolltall );
					}

					if ( i == 0 )
						m_iScrollBorderY=scrolltall;
					else
						m_iScrollBorderX=scrollwide;
				}
				else
				{
					if ( i == 0 )
					{
						m_iScrollBorderY=0;
						_hbar->SetVisible( false );
					}
					else
					{
						m_iScrollBorderX=0;
						_vbar->SetVisible( false );

					}
				}
			}
		}
		else
		{
			m_iScrollBorderX = 0;
			m_iScrollBorderY=0;
			_vbar->SetVisible(false);
			_hbar->SetVisible(false);
			BrowserResize();
		}
	}

	if ( bScrollbarVisible != _vbar->IsVisible() )
		InvalidateLayout();
}


//-----------------------------------------------------------------------------
// Purpose: opens the URL, will accept any URL that IE accepts
//-----------------------------------------------------------------------------
void HTML::OpenURL( const char *URL, const char *postData, bool force /* = false */ )
{
	PostURL( URL, postData, force );
}

//-----------------------------------------------------------------------------
// Purpose: opens the URL, will accept any URL that IE accepts
//-----------------------------------------------------------------------------
void HTML::PostURL(const char *URL, const char *pchPostData, bool force)
{
	if ( !m_HtmlWindow )
		return;

#ifndef _GAMECONSOLE
	if ( IsSteamInOfflineMode() && !force )
	{
		const char *baseDir = getenv("HTML_OFFLINE_DIR");
		if ( baseDir )
		{
			// get the app we need to run
			char htmlLocation[_MAX_PATH];
			char otherName[128];
			char fileLocation[_MAX_PATH];

			if ( ! g_pFullFileSystem->FileExists( baseDir ) ) 
			{
				Q_snprintf( otherName, sizeof(otherName), "%senglish.html", OFFLINE_FILE );
				baseDir = otherName;
			}
			g_pFullFileSystem->GetLocalCopy( baseDir ); // put this file on disk for IE to load

			g_pFullFileSystem->GetLocalPath( baseDir, fileLocation, sizeof(fileLocation) );
			Q_snprintf(htmlLocation, sizeof(htmlLocation), "file://%s", fileLocation);
			m_HtmlWindow->OpenURL( htmlLocation );
		}
		else
		{
			m_HtmlWindow->OpenURL(URL);
		}
	}
	else
#endif
	{
		if ( pchPostData && Q_strlen(pchPostData) > 0 )
		{
			m_HtmlWindow->PostURL( URL, pchPostData );
		}
		else
			m_HtmlWindow->OpenURL( URL );
	}
}


//-----------------------------------------------------------------------------
// Purpose: opens the URL, will accept any URL that IE accepts
//-----------------------------------------------------------------------------
bool HTML::StopLoading()
{
	return m_HtmlWindow && m_HtmlWindow->StopLoading();
}


//-----------------------------------------------------------------------------
// Purpose: refreshes the current page
//-----------------------------------------------------------------------------
bool HTML::Refresh()
{
	return m_HtmlWindow && m_HtmlWindow->Refresh();
}

//-----------------------------------------------------------------------------
// Purpose: empties the current HTML container of any HTML text (used in conjunction with AddText)
//-----------------------------------------------------------------------------
void HTML::Clear()
{
	if ( m_HtmlWindow )
		m_HtmlWindow->Clear();
}


//-----------------------------------------------------------------------------
// Purpose: appends "text" to the end of the current page. "text" should be a HTML formatted string
//-----------------------------------------------------------------------------
void HTML::AddText(const char *text)
{
	if ( m_HtmlWindow )
		m_HtmlWindow->AddText(text);
}


//-----------------------------------------------------------------------------
// Purpose: handle resizing
//-----------------------------------------------------------------------------
void HTML::OnSizeChanged(int wide,int tall)
{
	BaseClass::OnSizeChanged(wide,tall);

	m_bSizeDirty = true;
}


//-----------------------------------------------------------------------------
// Purpose: Run javascript in the page
//-----------------------------------------------------------------------------
void HTML::RunJavascript( const char *pchScript )
{
	if ( m_HtmlWindow )
		m_HtmlWindow->RunJavascript( pchScript );
}


//-----------------------------------------------------------------------------
// Purpose: On tick
//-----------------------------------------------------------------------------
void HTML::OnTick()
{
	VPROF_BUDGET( "HTML::OnTick", VPROF_BUDGETGROUP_OTHER_VGUI );
	if ( m_HtmlWindow && ipanel() && ipanel()->IsFullyVisible( GetVPanel() ) )
	{
		if ( m_HtmlWindow->IsIERender() )
		{
			// Get the scroll size and make sure we recalc doc size in IE
			int left, top;
			m_HtmlWindow->GetHTMLScroll( top, left );

			// Get our internal size, see if we need to toggle scroll bars
			int w, h;
			GetSize(w, h);
			CalcScrollBars( w, h );

			if ( _vbar->IsVisible() && abs( _vbar->GetValue() - top ) > 2 )
			{
				_vbar->SetValue( top );
				m_iLastScrollY = top;
			}
			if ( _hbar->IsVisible() && abs( _hbar->GetValue() - left ) > 2 )
			{
				_hbar->SetValue( left );
				m_iLastScrollX = left;
			}
		}
		else
		{
			if ( surface()->BHTMLWindowNeedsPaint( m_HtmlWindow ) )
			{
				m_bSizeDirty = true;
				Repaint();
			}
		}
	}
}

//-----------------------------------------------------------------------------
// Purpose: On think, every frame, but only when visible
//-----------------------------------------------------------------------------
void HTML::OnThink()
{
	VPROF_BUDGET( "HTML::OnThink()", VPROF_BUDGETGROUP_OTHER_VGUI );
	if ( IsVisible() && m_HtmlWindow && m_HtmlWindow->IsIERender() )
	{
		// only let it redraw every m_iAnimTime milliseconds, so stop it sucking up all the CPU time
		if (m_iAnimTime && system()->GetTimeMillis() >= m_iNextFrameTime)
		{
			m_iNextFrameTime = system()->GetTimeMillis() + m_iAnimTime;
			Repaint();
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: passes mouse clicks to the control
//-----------------------------------------------------------------------------
void HTML::OnMousePressed(MouseCode code)
{
	// mouse4 = back button
	if ( code == MOUSE_4 )
	{
		PostActionSignal( new KeyValues( "HTMLBackRequested" ) );
		return;
	}
	if ( code == MOUSE_5 )
	{
		PostActionSignal( new KeyValues( "HTMLForwardRequested" ) );
		return;
	}


	if ( code == MOUSE_RIGHT && m_bContextMenuEnabled )
	{
		// Show the context menu
		Menu::PlaceContextMenu( this, m_pContextMenu );
		return;

	}

	// ask for the focus to come to this window
	RequestFocus();

	// now tell the browser about the click
	// ignore right clicks if context menu has been disabled
	if (code != MOUSE_RIGHT )
	{
		if (m_HtmlWindow) 
		{
			m_HtmlWindow->OnMouse(code,IHTML::DOWN,m_iMouseX,m_iMouseY, false);
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: passes mouse up events
//-----------------------------------------------------------------------------
void HTML::OnMouseReleased(MouseCode code)
{
	if (m_HtmlWindow) 
	{
		m_HtmlWindow->OnMouse(code, IHTML::UP, m_iMouseX, m_iMouseY, false);
	}
}


//-----------------------------------------------------------------------------
// Purpose: keeps track of where the cursor is
//-----------------------------------------------------------------------------
void HTML::OnCursorMoved(int x,int y)
{
	if( m_HtmlWindow && ( !m_HtmlWindow->IsIERender() || !surface()->SupportsFeature( ISurface::DIRECT_HWND_RENDER ) ) )
	{
		// Only do this when we are over the current panel
		if ( vgui::input()->GetMouseOver() == GetVPanel() )
		{
			m_iMouseX = x;
			m_iMouseY = y;
			m_HtmlWindow->SetMousePosition( x, y, false );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: passes double click events to the browser
//-----------------------------------------------------------------------------
void HTML::OnMouseDoublePressed(MouseCode code)
{
	if (m_HtmlWindow)
	{
		m_HtmlWindow->OnMouse(code, IHTML::DBLCLICK, m_iMouseX, m_iMouseY, false);
	}
}


//-----------------------------------------------------------------------------
// Purpose: passes key presses to the browser (we don't current do this)
//-----------------------------------------------------------------------------
void HTML::OnKeyTyped(wchar_t unichar)
{
	// the OnKeyCodeDown member handles this
	if(m_HtmlWindow && !m_HtmlWindow->IsIERender() ) m_HtmlWindow->OnChar(unichar, false);
}


//-----------------------------------------------------------------------------
// Purpose: passes key presses to the browser 
//-----------------------------------------------------------------------------
void HTML::OnKeyCodeTyped(KeyCode code)
{
	switch( code )
	{
	case KEY_PAGEDOWN:
		{
			int val = _vbar->GetValue();
			val += 200;
			_vbar->SetValue(val);
			break;
		}
	case KEY_PAGEUP:
		{
			int val = _vbar->GetValue();
			val -= 200;
			_vbar->SetValue(val);
			break;	
		}
	case KEY_F5:
		{
			Refresh();
			break;
		}

	}

	if(m_HtmlWindow) m_HtmlWindow->OnKeyDown(code, false);
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void HTML::OnKeyCodeReleased(KeyCode code)
{
	if(m_HtmlWindow && !m_HtmlWindow->IsIERender()) m_HtmlWindow->OnKeyUp(code, false);
}


//-----------------------------------------------------------------------------
// Purpose: scrolls the vertical scroll bar on a web page
//-----------------------------------------------------------------------------
void HTML::OnMouseWheeled(int delta)
{	
	if (_vbar && ( ( m_HtmlWindow && m_HtmlWindow->IsIERender()) || ( m_pPopupMenuHost && !m_pPopupMenuHost->IsVisible() ) ) )
	{
		int val = _vbar->GetValue();
		val -= (delta * 100.0/3.0 ); // 100 for every 3 lines matches chromes code
		_vbar->SetValue(val);
	}

	if( m_HtmlWindow && ( m_HtmlWindow->IsIERender() || ( m_pPopupMenuHost && !m_pPopupMenuHost->IsVisible() ) ) )
		m_HtmlWindow->OnMouseWheeled( delta, false );
}



//-----------------------------------------------------------------------------
// Purpose: Inserts a custom URL handler
//-----------------------------------------------------------------------------
void HTML::AddCustomURLHandler(const char *customProtocolName, vgui::Panel *target)
{
	int index = m_CustomURLHandlers.AddToTail();
	m_CustomURLHandlers[index].hPanel = target;
	Q_strncpy(m_CustomURLHandlers[index].url, customProtocolName, sizeof(m_CustomURLHandlers[index].url));
}


//-----------------------------------------------------------------------------
// Purpose: gets called when script is trying to close a window
//-----------------------------------------------------------------------------
void HTML::OnCloseWindow()
{
	PostActionSignal( new KeyValues( "OnCloseWindow" ) );
}


//-----------------------------------------------------------------------------
// Purpose: gets called when the IE window wants to create a new window (overlay only)
//-----------------------------------------------------------------------------
bool HTML::BOnCreateNewWindow( void **ppDispatch )
{
	if ( !m_OnCreateNewWindowCallback )
	{
		*ppDispatch = NULL;
		return false;
	}
	else
	{
		return m_OnCreateNewWindowCallback( ppDispatch );
	}
}


//-----------------------------------------------------------------------------
// Purpose: gets called when a URL is first being loaded
// Return: return TRUE to continue loading, FALSE to stop this URL loading.
//-----------------------------------------------------------------------------
bool HTML::OnStartRequest(const char *url, const char *target, const char *pchPostData, bool bIsRedirect )
{
	if ( !url || !Q_stricmp( url, "about:blank") )
		return true; // this is just webkit loading a new frames contents inside an existing page

	// see if we have a custom handler for this
	bool bURLHandled = false;
	for (int i = 0; i < m_CustomURLHandlers.Count(); i++)
	{
		if (!Q_strnicmp(m_CustomURLHandlers[i].url, url, Q_strlen(m_CustomURLHandlers[i].url)))
		{
			// we have a custom handler
			Panel *targetPanel = m_CustomURLHandlers[i].hPanel;
			if (targetPanel)
			{
				PostMessage(targetPanel, new KeyValues("CustomURL", "url", url + Q_strlen(m_CustomURLHandlers[i].url) + 3, "protocol", m_CustomURLHandlers[i].url));
			}

			bURLHandled = true;
		}
	}

	if (bURLHandled)
		return false;

	if ( m_bNewWindowsOnly )
	{
		if ( target && ( !Q_stricmp( target, "_blank" ) || !Q_stricmp( target, "_new" ) )  ) // only allow NEW windows (_blank ones)
		{
			return true;
		}
		else
		{
			return false;
		}
	}

	if ( target && !Q_strlen( target ) )
		OnURLChanged( url, pchPostData, bIsRedirect ); // only tell wrapping controls when the whole page is changing, not sub-frames

	if ( GetVParent() )
	{
		KeyValues *msg = new KeyValues("OpenURL");
		msg->SetString("URL", url );

		ivgui()->PostMessage(GetVParent(), msg, GetVPanel());
	}

	return true;
}



//-----------------------------------------------------------------------------
// Purpose: gets called when a URL is first being loaded, lets us internally manage the scrollbars as people override OnStartRequest
// Return: return TRUE to continue loading, FALSE to stop this URL loading.
//-----------------------------------------------------------------------------
bool HTML::OnStartRequestInternal(const char *url, const char *target, const char *pchPostData, bool bIsRedirect )
{
	bool bLoad = OnStartRequest( url, target, pchPostData, bIsRedirect );
	m_bLoadingNewPage = bLoad;
	if ( !Q_strnicmp( url, "steam://", 8 ) || !Q_strnicmp( url, "steambeta://", 12 ) )
	{
		m_bLoadingNewPage = false; // if its a steam url we handle it internally so it actually won't cause a page load
	}
	else if ( bLoad )
	{
		// reset the scroll bar positions
		_vbar->SetValue(0);
		_hbar->SetValue(0);
		if ( m_HtmlWindow )
		{
			// also tell the html widget to reset, so we don't move our own bars when we ask the html 
			// control where it has scrolled too in CalcScrollBars
			m_HtmlWindow->ScrollV( 0 );
			m_HtmlWindow->ScrollH( 0 );
		}
	}
	return bLoad;
}


//-----------------------------------------------------------------------------
// Purpose: called when the browser is loading a url
//-----------------------------------------------------------------------------
void HTML::OnURLChanged( const char *url, const char *pchPostData, bool bIsRedirect )
{
	KeyValues *pMessage = new KeyValues( "OnURLChanged" );
	pMessage->SetString( "url", url );
	pMessage->SetString( "postdata", pchPostData );
	pMessage->SetInt( "isredirect", bIsRedirect ? 1 : 0 );

	PostActionSignal( pMessage );
}


//-----------------------------------------------------------------------------
// Purpose: shared code for sizing the HTML surface window
//-----------------------------------------------------------------------------
void HTML::BrowserResize()
{
	int w,h;
	GetSize( w, h );
	int right = 0, bottom = 0;

	if ( m_HtmlWindow )
	{
		if ( m_HtmlWindow->IsIERender() ) 
			m_HtmlWindow->SetSize( w - m_iScrollBorderX - right, h - m_iScrollBorderY - bottom );
		else
		{
			if ( m_iWideLastHTMLSize != (  w - m_iScrollBorderX - right ) || m_iTalLastHTMLSize != ( h - m_iScrollBorderY - bottom ) )
			{
				m_iWideLastHTMLSize = w - m_iScrollBorderX - right;
				m_iTalLastHTMLSize = h - m_iScrollBorderY - bottom;
				if ( m_iTalLastHTMLSize <= 0 )
				{
					SetTall( 64 );
					m_iTalLastHTMLSize = 64 - bottom;
				}

				m_HtmlWindow->SetSize( m_iWideLastHTMLSize, m_iTalLastHTMLSize );

				// webkit forgets the scroll offset when you resize (it saves the scroll in a DC and a resize throws away the DC)
				// so just tell it after the resize
				int scrollV = _vbar->GetValue();
				int scrollH = _hbar->GetValue();
				m_HtmlWindow->SetHorizontalScroll( scrollH );
				m_HtmlWindow->SetVerticalScroll( scrollV );
			}
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: gets called when a URL is finished loading
//-----------------------------------------------------------------------------
void HTML::OnFinishRequest(const char *url, const char *pageTitle)
{
	int w, h;
	GetSize(w, h);
	CalcScrollBars(w, h);
	BrowserResize();
	m_bDoneFirstContentLoad = true;
	m_bLoadingNewPage = false;

	PostActionSignal( new KeyValues( "OnFinishRequest", "url", url ) );
	if ( pageTitle && Q_strlen( pageTitle ) > 0 )
		PostActionSignal( new KeyValues( "PageTitleChange", "title", pageTitle ) );
}


//-----------------------------------------------------------------------------
// Purpose: gets called while a URL is loading
//-----------------------------------------------------------------------------
void HTML::OnProgressRequest(long current, long maximum)
{

}


//-----------------------------------------------------------------------------
// Purpose: gets called with status text from IE as the page loads
//-----------------------------------------------------------------------------
void HTML::OnSetStatusText(const char *text)
{
	PostActionSignal( new KeyValues( "OnSetStatusText", "status", text ) );
}

//-----------------------------------------------------------------------------
// Purpose: get called when IE wants us to redraw
//-----------------------------------------------------------------------------
void HTML::OnUpdate()
{

}


//-----------------------------------------------------------------------------
// Purpose: get called when the cursor moved over a valid URL on the page
//-----------------------------------------------------------------------------
void HTML::OnLink()
{
}


//-----------------------------------------------------------------------------
// Purpose: get called when the cursor leaves a valid URL
//-----------------------------------------------------------------------------
void HTML::OffLink()
{
}


//-----------------------------------------------------------------------------
// Purpose: when a slider moves causes the IE images to re-render itself
//-----------------------------------------------------------------------------
void HTML::OnSliderMoved()
{
	if(_hbar->IsVisible())
	{
		int scrollX =_hbar->GetValue();
		if ( m_HtmlWindow->IsIERender() ) 
			m_HtmlWindow->ScrollH( scrollX - m_iLastScrollX );
		else
			m_HtmlWindow->ScrollH( scrollX );

		m_iLastScrollX = scrollX;
	}
	else
	{
		m_iLastScrollX=0;
	}

	if(_vbar->IsVisible())
	{
		int scrollY=_vbar->GetValue();
		if ( m_HtmlWindow->IsIERender() ) 
			m_HtmlWindow->ScrollV( scrollY - m_iLastScrollY );
		else
			m_HtmlWindow->ScrollV( scrollY );
		m_iLastScrollY = scrollY;
	}
	else
	{
		m_iLastScrollY = 0;
	}

	// post a message that the slider has moved
	PostActionSignal( new KeyValues( "HTMLSliderMoved" ) );
}


//-----------------------------------------------------------------------------
// Purpose: data accessor
//-----------------------------------------------------------------------------
bool HTML::IsScrolledToBottom()
{
	if ( !_vbar->IsVisible() )
		return true;

	int img_w, img_h;
	m_HtmlWindow->GetHTMLSize(img_w, img_h);
	int scrollY=_vbar->GetValue();

	return ( scrollY + GetTall() >= img_h );
}


//-----------------------------------------------------------------------------
// Purpose: data accessor
//-----------------------------------------------------------------------------
bool HTML::IsScrollbarVisible()
{
	return _vbar->IsVisible();
}


//-----------------------------------------------------------------------------
// Purpose: data accessor
//-----------------------------------------------------------------------------
void HTML::SetScrollbarsEnabled(bool state)
{
	m_bScrollBarEnabled = state;
}


//-----------------------------------------------------------------------------
// Purpose: data accessor
//-----------------------------------------------------------------------------
void HTML::SetContextMenuEnabled(bool state)
{
	m_bContextMenuEnabled = state;
}


//-----------------------------------------------------------------------------
// Purpose: data accessor
//-----------------------------------------------------------------------------
void HTML::SetViewSourceEnabled(bool state)
{
	m_pContextMenu->SetItemVisible( m_nViewSourceAllowedIndex, state );
}


//-----------------------------------------------------------------------------
// Purpose: data accessor
//-----------------------------------------------------------------------------
void HTML::NewWindowsOnly( bool state )
{
	m_bNewWindowsOnly = state;
}


//-----------------------------------------------------------------------------
// Purpose: called when our children have finished painting
//-----------------------------------------------------------------------------
void HTML::PostChildPaint()
{
	BaseClass::PostChildPaint();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void HTML::GetIDispatchPtr( void **pIDispatch )
{
	*pIDispatch = NULL;
	if ( m_HtmlWindow && m_HtmlWindow->IsIERender() )
		m_HtmlWindow->GetIDispatchPtr( pIDispatch );
}


//-----------------------------------------------------------------------------
// Purpose: Sets user agent info
//-----------------------------------------------------------------------------
void HTML::SetUserAgentInfo( const wchar_t *pwchUserAgentInfo )
{
	if ( m_HtmlWindow )
		m_HtmlWindow->SetUserAgentInfo( pwchUserAgentInfo );
}


//-----------------------------------------------------------------------------
// Purpose: Adds a custom header to all requests
//-----------------------------------------------------------------------------
void HTML::AddHeader( const char *pchHeader, const char *pchValue )
{
	if ( m_HtmlWindow )
		m_HtmlWindow->AddHeader( pchHeader, pchValue );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void HTML::ShowPopup( int x, int y, int wide, int tall )
{
	m_pPopupMenuHost->SetBounds( x + 1, y, wide, tall );
	m_pPopupMenuHost->SetVisible( true );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void HTML::HidePopup()
{
	m_pPopupMenuHost->SetVisible( false );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void HTML::OnSetFocus()
{
	BaseClass::OnSetFocus();
	if ( m_HtmlWindow )
		m_HtmlWindow->SetHTMLFocus();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void HTML::OnKillFocus()
{
	BaseClass::OnKillFocus();

	// Don't clear the actual html focus if a context menu is what took focus
	if ( m_pContextMenu->HasFocus() )
		return;

	if ( m_HtmlWindow )
		m_HtmlWindow->KillHTMLFocus();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool HTML::OnPopupHTMLWindow( const char *pchURL,  int x, int y, int wide, int tall  )
{
	if ( m_bAllowPopupHTMLWindows )
	{
		HTMLPopup *p = new HTMLPopup( this, pchURL, "" );
		if ( wide == 0 || tall == 0 )
		{
			wide = MAX( 640, GetWide() );
			tall = MAX( 480, GetTall() );
		}

		p->SetBounds( x, y, wide, tall  );
		p->SetDeleteSelfOnClose( true );
		if ( x == 0 || y == 0 )
			p->MoveToCenterOfScreen();
		p->Activate();
	}
	return true; // we handled the popup
}


//-----------------------------------------------------------------------------
// Purpose: the browser has a title we could use
//-----------------------------------------------------------------------------
void HTML::SetHTMLTitle( const char *pchTitle )
{
}


//-----------------------------------------------------------------------------
// Purpose: the browser is loading some content
//-----------------------------------------------------------------------------
void HTML::OnLoadingResource( const char *pchURL )
{
	if ( ( m_bLoadingNewPage || !m_bDoneFirstContentLoad ) && ( Q_stristr( pchURL, ".gif" ) || Q_stristr( pchURL, ".jpg" )  || Q_stristr( pchURL, ".png" ) ) )
	{
		m_bLoadingNewPage = false;
		if ( !m_bDoneFirstContentLoad )
			m_bDoneFirstContentLoad = true;
	}
}


//-----------------------------------------------------------------------------
// Purpose: webkit is telling us to use this cursor type
//-----------------------------------------------------------------------------
void HTML::OnSetCursor( CursorCode cursor )
{
	SetCursor( cursor );
}


//-----------------------------------------------------------------------------
// Purpose: webkit is telling us to use this cursor type
//-----------------------------------------------------------------------------
void HTML::OnCommand( const char *pchCommand )
{
	if ( !Q_stricmp( pchCommand, "back" ) )
	{
		PostActionSignal( new KeyValues( "HTMLBackRequested" ) );
	}
	else if ( !Q_stricmp( pchCommand, "forward" ) )
	{
		PostActionSignal( new KeyValues( "HTMLForwardRequested" ) );
	}
	else if ( !Q_stricmp( pchCommand, "reload" ) )
	{
		m_HtmlWindow->Refresh();
	}
	else if ( !Q_stricmp( pchCommand, "stop" ) )
	{
		m_HtmlWindow->StopLoading();
	}
	else if ( !Q_stricmp( pchCommand, "viewsource" ) )
	{
		m_HtmlWindow->ViewSource();
	}
	else if ( !Q_stricmp( pchCommand, "copy" ) )
	{
		m_HtmlWindow->Copy();
	}
	else if ( !Q_stricmp( pchCommand, "paste" ) )
	{
		m_HtmlWindow->Paste();
	}
	else
		BaseClass::OnCommand( pchCommand );

}


//-----------------------------------------------------------------------------
// Purpose: the control wants us to ask the user what file to load
//-----------------------------------------------------------------------------
void HTML::OnFileLoadDialog( const char *pchTitle, const char *pchInitialFile )
{
	// try and use the OS-specific file dialog first
	/*char rgchFileName[MAX_UNICODE_PATH_IN_UTF8];
	if ( surface()->OpenOSFileOpenDialog( pchTitle, pchInitialFile, NULL, rgchFileName, sizeof(rgchFileName) ) )
	{
		m_HtmlWindow->SetFileDialogChoice( rgchFileName );		
	}
	else
	{*/
		// couldn't access an OS-specific dialog, use the internal one
		if ( m_hFileOpenDialog.Get() )
		{
			delete m_hFileOpenDialog.Get();
			m_hFileOpenDialog = NULL;
		}
		m_hFileOpenDialog = new FileOpenDialog( this, pchTitle, true );
		m_hFileOpenDialog->SetStartDirectory( pchInitialFile );
		m_hFileOpenDialog->AddActionSignalTarget( this );
		m_hFileOpenDialog->SetAutoDelete( true );
		m_hFileOpenDialog->DoModal(false);
//	}
}


//-----------------------------------------------------------------------------
// Purpose: the control wants us to ask the user what file to load
//-----------------------------------------------------------------------------
void HTML::OnFileSelected( const char *pchSelectedFile )
{
	m_HtmlWindow->SetFileDialogChoice( pchSelectedFile );
	m_hFileOpenDialog->Close();
}


//-----------------------------------------------------------------------------
// Purpose: show a tooltip
//-----------------------------------------------------------------------------
void HTML::OnShowToolTip( const char *pchText )
{
/*	Tooltip *tip = GetTooltip();
	tip->SetText( pchText );
	tip->SetTooltipFormatToMultiLine();
	tip->SetTooltipDelayMS( 250 );
	tip->SetMaxToolTipWidth( MAX( 200, GetWide()/2 ) );
	tip->ShowTooltip( this );*/
}


//-----------------------------------------------------------------------------
// Purpose: update the text in a tooltip
//-----------------------------------------------------------------------------
void HTML::OnUpdateToolTip( const char *pchText )
{
	OnShowToolTip( pchText );
}


//-----------------------------------------------------------------------------
// Purpose: hide any showing tooltip popup
//-----------------------------------------------------------------------------
void HTML::OnHideToolTip()
{
	GetTooltip()->HideTooltip();
	//DeleteToolTip();
}


//-----------------------------------------------------------------------------
// Purpose: passes mouse clicks to the control
//-----------------------------------------------------------------------------
void PopupMenuHost::OnMousePressed(MouseCode code)
{
	if (m_pParent->GetIHTML()) 
	{
		m_pParent->GetIHTML()->OnMouse(code,IHTML::DOWN,m_iMouseX,m_iMouseY, true);
	}
}


//-----------------------------------------------------------------------------
// Purpose: passes mouse up events
//-----------------------------------------------------------------------------
void PopupMenuHost::OnMouseReleased(MouseCode code)
{
	if (m_pParent->GetIHTML()) 
	{
		m_pParent->GetIHTML()->OnMouse(code, IHTML::UP, m_iMouseX, m_iMouseY, true);
	}
}


//-----------------------------------------------------------------------------
// Purpose: keeps track of where the cursor is
//-----------------------------------------------------------------------------
void PopupMenuHost::OnCursorMoved(int x,int y)
{
	if( m_pParent->GetIHTML() )
	{
		// Only do this when we are over the current panel
		if ( vgui::input()->GetMouseOver() == GetVPanel() )
		{
			m_iMouseX = x;
			m_iMouseY = y;
			m_pParent->GetIHTML()->SetMousePosition( x, y, true );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: passes double click events to the browser
//-----------------------------------------------------------------------------
void PopupMenuHost::OnMouseDoublePressed(MouseCode code)
{
	if (m_pParent->GetIHTML())
	{
		m_pParent->GetIHTML()->OnMouse(code, IHTML::DBLCLICK, m_iMouseX, m_iMouseY, true);
	}
}


//-----------------------------------------------------------------------------
// Purpose: passes key presses to the browser (we don't current do this)
//-----------------------------------------------------------------------------
void PopupMenuHost::OnKeyTyped(wchar_t unichar)
{
	// the OnKeyCodeDown member handles this
	if(m_pParent->GetIHTML()) m_pParent->GetIHTML()->OnChar(unichar, true);
}


//-----------------------------------------------------------------------------
// Purpose: passes key presses to the browser 
//-----------------------------------------------------------------------------
void PopupMenuHost::OnKeyCodeTyped(KeyCode code)
{
	if(m_pParent->GetIHTML()) m_pParent->GetIHTML()->OnKeyDown(code, true);
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void PopupMenuHost::OnKeyCodeReleased(KeyCode code)
{
	if(m_pParent->GetIHTML()) m_pParent->GetIHTML()->OnKeyUp(code, true);
}


//-----------------------------------------------------------------------------
// Purpose: scrolls the vertical scroll bar on a web page
//-----------------------------------------------------------------------------
void PopupMenuHost::OnMouseWheeled(int delta)
{	
	if(m_pParent->GetIHTML()) m_pParent->GetIHTML()->OnMouseWheeled( delta, true );
}

