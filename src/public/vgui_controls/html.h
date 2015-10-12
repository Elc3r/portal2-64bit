//========= Copyright (c) 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: Creates a HTML control
//
// $NoKeywords: $
//=============================================================================//

#ifndef HTML_H
#define HTML_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/vgui.h>
#include <vgui/ihtml.h>
#include <vgui/iimage.h>
#include <vgui_controls/panel.h>
#include <vgui_controls/phandle.h>
#include <vgui_controls/fileopendialog.h>

class PopupMenuHost;
namespace vgui
{
typedef bool (*HTMLOnCreateNewWindowCallback_t)( void **ppIDispatch );

//-----------------------------------------------------------------------------
// Purpose: Control to display HTML content
//			This control utilises a hidden IE window to render a HTML page for you.
//			It can load any valid URL (i.e local files or web pages), you cannot dynamically change the
//			content however (internally to the control that is).
//-----------------------------------------------------------------------------
class HTML: public Panel, public IHTMLEvents
{
	DECLARE_CLASS_SIMPLE( HTML, Panel );
public:

	HTML(Panel *parent,const char *name, bool allowJavaScript = false, bool bPopupWindow = false);
	~HTML();

	// start and stop the HTML control repainting itself periodically
	void StartAnimate(int time);
	void StopAnimate();

	// IHTML pass through functions
	virtual void OpenURL( const char *URL, const char *pchPostData, bool bForce = false );
	virtual bool StopLoading();
	virtual bool Refresh();
	virtual void Clear();
	virtual void AddText(const char *text);
	virtual void SetVisible( bool state );
	virtual void OnMove();
	virtual void RunJavascript( const char *pchScript );

	// IHTMLEvents operations
	virtual bool OnStartRequest( const char *url, const char *target, const char *pchPostData, bool bIsRedirect );
	virtual void ShowPopup( int x, int y, int wide, int tall );
	virtual void HidePopup();
	virtual bool OnPopupHTMLWindow( const char *pchURL, int x, int y, int wide, int tall );
	virtual void SetHTMLTitle( const char *pchTitle );
	virtual void OnFileLoadDialog( const char *pchTitle, const char *pchInitialFile );
	virtual void OnShowToolTip( const char *pchText );
	virtual void OnUpdateToolTip( const char *pchText );
	virtual void OnHideToolTip();

	virtual bool Obsolete_OnStartURL(const char *url, const char *target, bool first) { return false; }
	virtual void Obsolete_OnFinishURL(const char *url) {}
	virtual void Obsolete_OnProgressURL(long current, long maximum) {}
	virtual void Obsolete_OnSetStatusText(const char *text) {}
	virtual void Obsolete_OnUpdate() {}
	virtual void Obsolete_OnLink() {}
	virtual void Obsolete_OffLink() {}

	// configuration
	virtual void SetScrollbarsEnabled(bool state);
	virtual void SetContextMenuEnabled(bool state);
	virtual void SetViewSourceEnabled( bool state );
	virtual void NewWindowsOnly( bool state );

	bool IsScrolledToBottom();
	bool IsScrollbarVisible();

	// events callbacks
	virtual void OnURLChanged( const char *url, const char *target, bool bIsRedirect );
	// Called when a page has finished loading an is being render. If you derive from this make SURE to
	// call this method also (i.e call Baseclass::OnFinishRequest(url) in your derived version).
	virtual void OnFinishRequest(const char *url, const char *pageTitle );
	virtual void OnSetCursor( vgui::CursorCode cursor );
	// Called as a page is loading. Maximum is the total number of "tick" events in the progress count, 
	// current is the current amount you are into the progress. This can be used to update another 
	// on screen control to show that the browser is active.
	virtual void OnProgressRequest(long current, long maximum);
	// Called when IE has some status text it wishes to display. You can use this to provide status information
	// in another control.
	virtual void OnSetStatusText(const char *text);
	virtual void OnUpdate();
	virtual void OnLink();
	virtual void OffLink();
	virtual void OnLoadingResource( const char *pchURL );

	// url handlers, lets you have web page links fire vgui events
	// use to have custom web page links, eg. "steam://open/subscriptionpage"
	// everything after the "://" is sent to the watcher in a message "CustomURL", "url", "protocol"
	virtual void AddCustomURLHandler(const char *customProtocolName, vgui::Panel *target);

	// overridden to paint our special web browser texture
	virtual void Paint();
	
	// pass messages to the texture component to tell it about resizes
	virtual void OnSizeChanged(int wide,int tall);
	// for animation task
	virtual void OnTick();

	// pass mouse clicks through
	virtual void OnMousePressed(MouseCode code);
	virtual void OnMouseReleased(MouseCode code);
	virtual void OnCursorMoved(int x,int y);
	virtual void OnMouseDoublePressed(MouseCode code);
	virtual void OnKeyTyped(wchar_t unichar);
	virtual void OnKeyCodeTyped(KeyCode code);
	virtual void OnKeyCodeReleased(KeyCode code);
	virtual void PerformLayout();
	virtual void OnMouseWheeled(int delta);
	virtual void PostChildPaint();
	virtual void OnThink();
	virtual void OnCloseWindow();
	virtual bool BOnCreateNewWindow( void **ppDispatch );

	/* message posting:

		"HTMLSliderMoved"	- indicates the scrollbar has moved

		"OnURLChanged"		- indicates a new URL is being loaded
		    "url"
			"postdata"

		"OnFinishRequest"		- indicates all url loaded has completed

		"HTMLBackRequested"		- mouse4 has been pressed on the dialog
		"HTMLForwardRequested"  - mouse5 has been pressed on the dialog
	*/

	MESSAGE_FUNC_INT( OnSetCursorVGUI, "SetCursor", cursor );

	virtual void OnCommand( const char *pchCommand );

	void GetIDispatchPtr( void **pIDispatch );

	void SetOnCreateNewWindowCallback( vgui::HTMLOnCreateNewWindowCallback_t pFunc ) { m_OnCreateNewWindowCallback = pFunc; }

	void SetUserAgentInfo( const wchar_t *pwchUserAgentInfo );
	void AddHeader( const char *pchHeader, const char *pchValue );
	void OnKillFocus();
	void OnSetFocus();
	
	IHTML *GetIHTML() { return m_HtmlWindow; }
	void SetFirstContentLoaded( bool bState ) { m_bDoneFirstContentLoad = bState; }

	void SetAllowPopupHTMLWindows( bool state ) { m_bAllowPopupHTMLWindows = state; }
#ifdef DBGFLAG_VALIDATE
	virtual void Validate( CValidator &validator, const char *pchName )
	{
		ValidateObj( m_CustomURLHandlers );
		BaseClass::Validate( validator, pchName );
	}
#endif
	virtual const char *GetOpenedPage();
	
	vgui::ScrollBar *GetVerticalScrollBar( void ) { return _vbar; }
	vgui::ScrollBar *GetHorizontalScrollBar( void ) { return _hbar; }
	
protected:
	virtual void ApplySchemeSettings( IScheme *pScheme );

	IHTML *m_HtmlWindow; // the interface to the browser itself

	bool OnStartRequestInternal(const char *url, const char *target, const char *pchPostData, bool bIsRedirect );


private:
	void PostURL(const char *URL, const char *pchPostData, bool force);
	virtual void BrowserResize();
	virtual void CalcScrollBars(int w,int h);
	MESSAGE_FUNC( OnSliderMoved, "ScrollBarSliderMoved" );
	MESSAGE_FUNC_CHARPTR( OnFileSelected, "FileSelected", fullpath );

	IImage *picture;
	vgui::Panel *m_pInteriorPanel;
	vgui::ScrollBar *_hbar,*_vbar;
	vgui::Menu *m_pContextMenu;
	vgui::DHANDLE<vgui::FileOpenDialog> m_hFileOpenDialog;

	friend class PopupMenuHost;
	PopupMenuHost *m_pPopupMenuHost;

	int m_iMouseX,m_iMouseY; // where the mouse is on the control
	long m_iNextFrameTime; // next time (in milliseconds) to repaint
	int m_iAnimTime; // the time between repaints (in milliseconds)
	int m_iLastScrollX, m_iLastScrollY;
	int m_iScrollBorderX,m_iScrollBorderY;
	int m_iWideLastHTMLSize, m_iTalLastHTMLSize;

	bool m_bScrollBarEnabled;
	bool m_bContextMenuEnabled;
	int	m_iScrollbarSize;
	bool m_bNewWindowsOnly;
	bool m_bSetVisibleOnPerformLayout;
	double m_flNextScrollBarsCalc;
	bool m_bDoneFirstContentLoad;
	int m_nViewSourceAllowedIndex;
	bool m_bLoadingNewPage;
	bool m_bAllowPopupHTMLWindows;

	struct CustomURLHandler_t
	{
		PHandle hPanel;
		char url[32];
	};
	CUtlVector<CustomURLHandler_t> m_CustomURLHandlers;

	vgui::HTMLOnCreateNewWindowCallback_t m_OnCreateNewWindowCallback;
	bool m_bSizeDirty;
};

} // namespace vgui

#endif // HTML_H
