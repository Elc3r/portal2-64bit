//========= Copyright 1996-2000, Valve Corporation, All rights reserved. ============//
//
// Purpose: Creates a HTML control
//
// $NoKeywords: $
//=============================================================================//

#ifdef ENABLE_CHROMEHTMLWINDOW
#include "tier0/basetypes.h"
#include "winlite.h"
#ifdef OSX
#undef fopen
#endif
#include "cef/include/cef.h"
#include "cef/include/cef_capi.h"
#include "vgui/chromehtmlwindow.h"
#include "vgui/IInputInternal.h"
#include "tier0/vprof.h"
#include "vgui/ILocalize.h"
#include "vstdlib/vstrtools.h"
#ifdef OSX
#include <Carbon/Carbon.h>
#include <wchar.h>
#endif

#include "vpanel.h"

#define HTML_WINDOW_USER_AGENT  "Mozilla/5.0 (%s; U; %s; en-US; Valve Source Client; %s) AppleWebKit/532.1 (KHTML, like Gecko) Chrome/3.0.195.24 Safari/532.1"

#pragma warning( disable: 4355 )	// disables 'this' : used in base member initializer list

void InitSteamScheme();

bool s_bPaintingGuard = false;

//-----------------------------------------------------------------------------
// Purpose: static helper to check for plugin support in webkit
//-----------------------------------------------------------------------------
bool ChromeBSupportsMimeType( const char *pchMimeType )
{
	return CefBSupportsMimeType( pchMimeType );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::InitializeBrowserConfig( const char *pchHTMLCacheDir, const char *pchCookieSaveFolder )
{
	// Initialize the CEF with messages processed using the current application's message loop.
#ifdef WIN32
	CefInitialize(false, (const unsigned short *)CStrAutoEncode( pchHTMLCacheDir ).ToWString(), (const unsigned short *)CStrAutoEncode( pchCookieSaveFolder ).ToWString(), (const unsigned short *)L"vgui2.dll" );
#else
	unsigned short empty[4] = {0};
	CStrAutoEncode cookiePath( pchCookieSaveFolder );
	CStrAutoEncode htmlPath( pchHTMLCacheDir );
	CefInitialize(false, htmlPath.ToUCS2String(), cookiePath.ToUCS2String(), empty );	
#endif
	InitSteamScheme();
}



//-----------------------------------------------------------------------------
// Purpose: Sets a cookie directly
//-----------------------------------------------------------------------------
bool CChromeHTMLWindow::SetCookie( const char *pchHostname, const char *pchCookie )
{
	return CefSetCookie( pchHostname, pchCookie );
}
	

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::RunFrame()
{
	VPROF_BUDGET( "CChromeHTMLWindow::RunFrame()", VPROF_BUDGETGROUP_OTHER_VGUI );
	// Allow the CEF to do its message loop processing.

	// Commented out until the 2 second perf spike can be addressed (MSB 6/8/2010)
	// CefDoMessageLoopWork();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::CleanupBrowserConfig()
{
	CefShutdown();
}


//-----------------------------------------------------------------------------
// Purpose: Client implementation of the browser handler class
//-----------------------------------------------------------------------------
class ClientHandler : public CefThreadSafeBase<CefHandler>
{
public:
	ClientHandler( vgui::IHTMLEvents *pEvents, vgui::VPANEL vcontext )
	{
		m_pEvents = pEvents;
		m_chromeInputHandler = NULL;
		m_chromePopupInputHandler = NULL;
		m_bPopupVisible = false;
		m_vcontext = vcontext;
		m_szUserAgentExtras[0] = 0;
		m_Browser = NULL;
		m_bShowingToolTip = false;
		Assert( m_pEvents );
	}


	~ClientHandler()
	{
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Event called before a new window is created. The |parentBrowser| parameter
	// will point to the parent browser window, if any. The |popup| parameter
	// will be true if the new window is a popup window. If you create the window
	// yourself you should populate the window handle member of |createInfo| and
	// return RV_HANDLED.  Otherwise, return RV_CONTINUE and the framework will
	// create the window.  By default, a newly created window will recieve the
	// same handler as the parent window.  To change the handler for the new
	// window modify the object that |handler| points to.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleBeforeCreated(CefRefPtr<CefBrowser> parentBrowser,
		CefWindowInfo& createInfo, bool popup,
		CefRefPtr<CefHandler>& handler,
		std::wstring& url)
	{
		if ( popup )
		{
			CStrAutoEncode urlString( url.c_str() );
			static bool bInPopup = false;
			// if we get an empty url string when loading a new popup page just don't load it, we don't support the make a
			// new popup and .write() into the buffer to make the contents because we want to make a whole new VGUI HTML object
			// that contains the webkit widget for that popup, not allow this inline one
			if ( urlString.ToString() && Q_strlen( urlString.ToString() ) > 0 )
			{
				if ( m_pEvents && !bInPopup  )
				{
					bInPopup = true;
					m_pEvents->OnPopupHTMLWindow( urlString.ToString(), createInfo.m_x, createInfo.m_y, createInfo.m_nWidth, createInfo.m_nHeight );
					bInPopup = false;
				}
			}
			if ( !bInPopup )
			{
				handler = NULL;
				return RV_HANDLED;
			}
		}

		return RV_CONTINUE;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Event called after a new window is created. The return value is currently
	// ignored.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleAfterCreated(CefRefPtr<CefBrowser> browser)
	{
		Lock();
		if ( !m_Browser )
		{
			// We need to keep the main child window, but not popup windows
			m_Browser = browser;
			browser->SetShowScrollBars( false );
			m_chromeInputHandler = browser->GetInputHandlers();
			browser->SupportsHWNDPainting( false );
			SetBrowserAgent( browser );
			return RV_CONTINUE;
		}
		Unlock();
		return RV_HANDLED;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Event called when the address bar changes. The return value is currently
	// ignored.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleAddressChange(CefRefPtr<CefBrowser> browser,
		CefRefPtr<CefFrame> frame,
		const std::wstring& url)
	{
		return RV_CONTINUE;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Event called when the page title changes. The return value is currently
	// ignored.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleTitleChange(CefRefPtr<CefBrowser> browser,
		const std::wstring& title)
	{
		if ( m_pEvents )
			m_pEvents->SetHTMLTitle( CStrAutoEncode( title.c_str() ).ToString() );
		return RV_CONTINUE;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Event called before browser navigation. The client has an opportunity to
	// modify the |request| object if desired.  Return RV_HANDLED to cancel
	// navigation.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleBeforeBrowse(CefRefPtr<CefBrowser> browser,
		CefRefPtr<CefFrame> frame,
		CefRefPtr<CefRequest> request,
		NavType navType, bool isRedirect)
	{
		// We only care about these on the main frame
		if( !frame.get() || !frame->IsMain() )
			return RV_CONTINUE;

		if ( request->GetPostData() )
		{
			CefPostData::ElementVector elements;
			request->GetPostData()->GetElements( elements );
			CefPostData::ElementVector::const_iterator it = elements.begin();
			m_strPostData = "";
			CUtlVector<char> vecPostBytes;
			while ( it != elements.end() )
			{
				if ( it->get()->GetType() == PDE_TYPE_BYTES )
				{
					size_t nBytes = it->get()->GetBytesCount();
					int curInsertPos = vecPostBytes.Count();
					vecPostBytes.EnsureCount( curInsertPos + nBytes + 1 );
					it->get()->GetBytes( nBytes, vecPostBytes.Base() + curInsertPos );
					vecPostBytes[ curInsertPos + nBytes ] = 0;
				}
				it++;
			}

			m_strPostData = vecPostBytes.Base();
		}
		else
			m_strPostData = "";

		std::wstring sURL = request->GetURL();
		CStrAutoEncode strURL( sURL.c_str() );
		if ( isRedirect )
			m_strLastRedirectURL = strURL.ToString();

		if ( m_pEvents && m_pEvents->OnStartRequestInternal( strURL.ToString(),
									CStrAutoEncode( frame->GetName().c_str() ).ToString(), m_strPostData, isRedirect ) )
			return RV_CONTINUE;
		else
			return RV_HANDLED;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Event called when the browser begins loading a page.  The |frame| pointer
	// will be empty if the event represents the overall load status and not the
	// load status for a particular frame.  The return value is currently ignored.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleLoadStart(CefRefPtr<CefBrowser> browser,
		CefRefPtr<CefFrame> frame)
	{
		if ( !frame.get() )
			return RV_CONTINUE;
		std::wstring sURL = frame->GetURL();
		CStrAutoEncode url( sURL.c_str() );
		m_strCurrentUrl = url.ToString();

		bool bIsRedirect = false;
		if ( m_strCurrentUrl == m_strLastRedirectURL )
			bIsRedirect = true;

		if ( m_pEvents )
		{
			// Chrome returns this on errors at time, filter it out.
			m_pEvents->OnURLChanged( url.ToString(), m_strPostData, bIsRedirect );
		}
		return RV_CONTINUE;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Event called when the browser is done loading a page. The |frame| pointer
	// will be empty if the event represents the overall load status and not the
	// load status for a particular frame. This event will be generated
	// irrespective of whether the request completes successfully. The return
	// value is currently ignored.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleLoadEnd(CefRefPtr<CefBrowser> browser,
		CefRefPtr<CefFrame> frame)
	{
		// We only care about these on the main frame
		if( !frame.get() || !frame->IsMain() )
			return RV_CONTINUE;

		if ( m_pEvents )
			m_pEvents->OnFinishRequest( CStrAutoEncode( browser->GetMainFrame()->GetURL().c_str() ).ToString(),
								CStrAutoEncode( browser->GetMainFrame()->GetName().c_str() ).ToString() );
		return RV_CONTINUE;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Called when the browser fails to load a resource.  |errorCode| is the
	// error code number and |failedUrl| is the URL that failed to load.  To
	// provide custom error text assign the text to |errorText| and return
	// RV_HANDLED.  Otherwise, return RV_CONTINUE for the default error text.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleLoadError(CefRefPtr<CefBrowser> browser,
		CefRefPtr<CefFrame> frame,
		ErrorCode errorCode,
		const std::wstring& failedUrl,
		std::wstring& errorText)
	{
		// If it's a steam:// url we always get an error, but we handle it ok internally already, just ignore
		if ( failedUrl.size() > 0 &&  failedUrl.find( L"steam://" ) != std::wstring::npos || failedUrl.find( L"steambeta://" ) != std::wstring::npos  )
			return RV_CONTINUE; 

		const char *pchTitle = NULL;
		const char *pchHeader = NULL;
		const char *pchDetail = NULL;

		vgui::IVGUILocalize *pLocalize = NULL;

		pLocalize = g_pVGuiLocalize;

		pchTitle = pLocalize->FindAsUTF8( "#vgui_Webkit_error_title");
		pchHeader = pLocalize->FindAsUTF8( "#vgui_Webkit_error_header" );
		switch ( errorCode )
		{
			case ERR_ABORTED:
				// We'll get this in cases where we just start another URL before finishing a previous and such, don't show it.
				return RV_CONTINUE;
				break;
			case ERR_CACHE_MISS:
				pchDetail = pLocalize->FindAsUTF8( "#vgui_Webkit_cachemiss");
				break;
			case ERR_UNKNOWN_URL_SCHEME:
			case ERR_INVALID_URL:
				pchDetail = pLocalize->FindAsUTF8( "#vgui_Webkit_badurl");
				break;
			case ERR_CONNECTION_CLOSED:
			case ERR_CONNECTION_RESET:
			case ERR_CONNECTION_REFUSED:
			case ERR_CONNECTION_ABORTED:
			case ERR_CONNECTION_FAILED:
			case ERR_NAME_NOT_RESOLVED:
			case ERR_INTERNET_DISCONNECTED:
				pchDetail = pLocalize->FindAsUTF8( "#vgui_Webkit_connectionproblem");
				break;
			case ERR_UNEXPECTED_PROXY_AUTH:
			case ERR_EMPTY_PROXY_LIST:
				pchDetail = pLocalize->FindAsUTF8( "#vgui_Webkit_proxyconnectionproblem");
				break;
			default:
				pchDetail = pLocalize->FindAsUTF8( "#vgui_Webkit_unknown");
				break;
		}

		char rgchError[4096];
		Q_snprintf( rgchError, Q_ARRAYSIZE( rgchError ),
		"<html>"
			"<head>"
				"<title>%s</title>"
			"</head>"
			"<body style=\"background-color:#2D2D2B; color=#939393; font-family: Arial,Helvetica; margin:20px;\">"
			"<h1 style=\"color: #E1E1E1; font-size: 26px; font-weight: normal\">%s%d</h1>"
			"<p style=\"line-height: 17px; margin-top:10px; color: #939393;\">"
				"%s"
			"</p>"
			"</body>"
		"</html>",
			pchTitle ? pchTitle : "Error", 
			pchHeader ? pchHeader : "Error Code: ", 
			errorCode,
			pchDetail ? pchDetail : "An unknown error has occurred." );

		errorText = CStrAutoEncode( rgchError ).ToWString();
		return RV_HANDLED;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Event called before a resource is loaded.  To allow the resource to load
	// normally return RV_CONTINUE. To redirect the resource to a new url
	// populate the |redirectUrl| value and return RV_CONTINUE.  To specify
	// data for the resource return a CefStream object in |resourceStream|, set
	// 'mimeType| to the resource stream's mime type, and return RV_CONTINUE.
	// To cancel loading of the resource return RV_HANDLED.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleBeforeResourceLoad(CefRefPtr<CefBrowser> browser,
		CefRefPtr<CefRequest> request,
		std::wstring& redirectUrl,
		CefRefPtr<CefStreamReader>& resourceStream,
		std::wstring& mimeType,
		int loadFlags)
	{
		if ( m_pEvents )
			m_pEvents->OnLoadingResource( CStrAutoEncode( request->GetURL().c_str() ).ToString() );
		/*if(wcsstr(url.c_str(), L"logo.gif") != NULL) {
			// Any time we find "logo.gif" in the URL substitute in our own image
			DWORD dwSize;
			LPBYTE pBytes;
			if(LoadBinaryResource(IDS_LOGO, dwSize, pBytes)) {
				resourceStream = CefStreamReader::CreateForData(pBytes, dwSize);
				mimeType = L"image/jpg";
			}
		}*/

		// insert custom headers
		CefRequest::HeaderMap headerMap;
		request->GetHeaderMap( headerMap );
		FOR_EACH_VEC( m_vecHeaders, i )
		{
			headerMap.insert( m_vecHeaders[i] );
		}

		request->SetHeaderMap( headerMap );

		return RV_CONTINUE;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Event called before a context menu is displayed.  To cancel display of the
	// default context menu return RV_HANDLED.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleBeforeMenu(CefRefPtr<CefBrowser> browser,
		const MenuInfo& menuInfo)
	{
		return RV_HANDLED;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Event called to optionally override the default text for a context menu
	// item.  |label| contains the default text and may be modified to substitute
	// alternate text.  The return value is currently ignored.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleGetMenuLabel(CefRefPtr<CefBrowser> browser,
		MenuId menuId, std::wstring& label)
	{
		return RV_HANDLED;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Event called when an option is selected from the default context menu.
	// Return RV_HANDLED to cancel default handling of the action.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleMenuAction(CefRefPtr<CefBrowser> browser,
		MenuId menuId)
	{
		return RV_HANDLED;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Event called to format print headers and footers.  |printInfo| contains
	// platform-specific information about the printer context.  |url| is the
	// URL if the currently printing page, |title| is the title of the currently
	// printing page, |currentPage| is the current page number and |maxPages| is
	// the total number of pages.  Six default header locations are provided
	// by the implementation: top left, top center, top right, bottom left,
	// bottom center and bottom right.  To use one of these default locations
	// just assign a string to the appropriate variable.  To draw the header
	// and footer yourself return RV_HANDLED.  Otherwise, populate the approprate
	// variables and return RV_CONTINUE.
	//-----------------------------------------------------------------------------
	virtual RetVal HandlePrintHeaderFooter(CefRefPtr<CefBrowser> browser,
		CefRefPtr<CefFrame> frame,
		CefPrintInfo& printInfo,
		const std::wstring& url,
		const std::wstring& title,
		int currentPage, int maxPages,
		std::wstring& topLeft,
		std::wstring& topCenter,
		std::wstring& topRight,
		std::wstring& bottomLeft,
		std::wstring& bottomCenter,
		std::wstring& bottomRight)
	{
		/*// Place the page title at top left
		topLeft = title;
		// Place the page URL at top right
		topRight = url;

		// Place "Page X of Y" at bottom center
		std::wstringstream strstream;
		strstream << L"Page " << currentPage << L" of " << maxPages;
		bottomCenter = strstream.str();*/

		return RV_CONTINUE;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Run a JS alert message.  Return RV_CONTINUE to display the default alert
	// or RV_HANDLED if you displayed a custom alert.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleJSAlert(CefRefPtr<CefBrowser> browser,
		CefRefPtr<CefFrame> frame,
		const std::wstring& message)
	{
		static bool bAlreadyRunning = false;
/*
		if ( !bAlreadyRunning )
		{
			bAlreadyRunning = true;
			if ( vgui::g_pVGUIApplication )
			{
				vgui::HPanel hPanel = vgui::g_pVGUIApplication->ShowModalMessageBox( frame->GetURL().c_str(), message.c_str() );
				while( vgui::g_pIVgui->HandleToPanel( hPanel ) )
				{
					vgui::g_pVGUIApplication->RunFrame();
				}
			}
			bAlreadyRunning = false;
			return RV_HANDLED;
		}*/

		// We don't allow two alert boxes at once, second one is just ignored, shouldn't happen since the boxes are modal.
		return RV_HANDLED;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Run a JS confirm request.  Return RV_CONTINUE to display the default alert
	// or RV_HANDLED if you displayed a custom alert.  If you handled the alert
	// set |retval| to true if the user accepted the confirmation.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleJSConfirm(CefRefPtr<CefBrowser> browser,
		CefRefPtr<CefFrame> frame,
		const std::wstring& message, bool& retval)
	{
		static bool bAlreadyRunning = false;
		retval = false;
/*
		if ( !bAlreadyRunning )
		{
			bAlreadyRunning = true;
			if ( vgui::g_pVGUIApplication )
			{
				vgui::HPanel hPanel = vgui::g_pVGUIApplication->ShowModalQueryBox( frame->GetURL().c_str(), message.c_str() );
				while( vgui::g_pVGUIApplication->GetModalQueryBoxState( hPanel ) == vgui::k_EModalQueryBoxRunning )
				{
					vgui::g_pVGUIApplication->RunFrame();
				}

				if ( vgui::g_pVGUIApplication->GetModalQueryBoxState( hPanel ) == vgui::k_EModalQueryBoxOK )
					retval = true;

				vgui::g_pVGUIApplication->ReleaseModalQueryBoxResults( hPanel );
			}
			bAlreadyRunning = false;
			return RV_HANDLED;
		}*/

		// We don't allow two confirm boxes at once, second one is just automatically a cancel.  
		// Shouldn't happen since the dialogs are modal.
		return RV_HANDLED;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Run a JS prompt request.  Return RV_CONTINUE to display the default prompt
	// or RV_HANDLED if you displayed a custom prompt.  If you handled the prompt
	// set |retval| to true if the user accepted the prompt and request and
	// |result| to the resulting value.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleJSPrompt(CefRefPtr<CefBrowser> browser,
		CefRefPtr<CefFrame> frame,
		const std::wstring& message,
		const std::wstring& defaultValue,
		bool& retval,
		std::wstring& result)
	{
		retval = false; // just don't pop JS prompts for now
		result = defaultValue;
		return RV_HANDLED;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Called just before a window is closed. The return value is currently
	// ignored.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleBeforeWindowClose(CefRefPtr<CefBrowser> browser)
	{
		if ( m_Browser && m_Browser->GetInputHandlers() == m_chromeInputHandler )
		{
			// Free the browser pointer so that the browser can be destroyed
			m_Browser = NULL;
			if ( m_pEvents )
				m_pEvents->OnCloseWindow();
			m_pEvents = NULL;
		}
		return RV_CONTINUE;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Called when the browser component is about to loose focus. For instance,
	// if focus was on the last HTML element and the user pressed the TAB key.
	// The return value is currently ignored.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleTakeFocus(CefRefPtr<CefBrowser> browser, bool reverse)
	{
		return RV_CONTINUE;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Event called for binding to a frame's JavaScript global object. The
	// return value is currently ignored.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleJSBinding(CefRefPtr<CefBrowser> browser,
		CefRefPtr<CefFrame> frame,
		CefRefPtr<CefV8Value> object)
	{
		// Create the new V8 object.
		/*CefRefPtr<CefV8Value> testObjPtr = CefV8Value::CreateObject(NULL);
		// Add the new V8 object to the global window object with the name
		// "cef_test".
		object->SetValue(L"cef_test", testObjPtr);

		// Create an instance of ClientV8FunctionHandler as the V8 handler.
		CefRefPtr<CefV8Handler> handlerPtr = new ClientV8FunctionHandler();

		// Add a new V8 function to the cef_test object with the name "Dump".
		testObjPtr->SetValue(L"Dump",
			CefV8Value::CreateFunction(L"Dump", handlerPtr));
		// Add a new V8 function to the cef_test object with the name "Call".
		testObjPtr->SetValue(L"Call",
			CefV8Value::CreateFunction(L"Call", handlerPtr));
*/
		return RV_HANDLED;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Called when the browser component is requesting focus. |isWidget| will be
	// true if the focus is requested for a child widget of the browser window.
	// Return RV_CONTINUE to allow the focus to be set or RV_HANDLED to cancel
	// setting the focus.
	//-----------------------------------------------------------------------------
	virtual RetVal HandleSetFocus(CefRefPtr<CefBrowser> browser,
		bool isWidget)
	{
		return RV_HANDLED;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	//-----------------------------------------------------------------------------
	virtual RetVal HandleShowPopup( CefRefPtr<CefBrowser> browser, IInputEventHTML *handler )
	{
		m_bPopupVisible = true;
		m_chromePopupInputHandler = handler;
		return RV_HANDLED;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Called when the browser is going to hide the current popup
	//-----------------------------------------------------------------------------
	virtual RetVal HandleHidePopup( CefRefPtr<CefBrowser> browser )
	{
		m_bPopupVisible = false;
		if ( m_pEvents )
			m_pEvents->HidePopup();
		m_chromePopupInputHandler = NULL;
		return RV_HANDLED;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	//-----------------------------------------------------------------------------
	virtual RetVal HandleSizePopup( CefRefPtr<CefBrowser> browser, 	int x, int y, int wide, int tall )
	{
		m_bPopupVisible = true;
		m_PopupX = x;
		m_PopupWide = wide;
		m_PopupY = y;
		m_PopupTall = tall;
		s_bPaintingGuard = true;
		if ( m_pEvents )
			m_pEvents->ShowPopup( x, y, wide, tall );
		s_bPaintingGuard = false;
		return RV_HANDLED;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	//-----------------------------------------------------------------------------
	virtual RetVal HandleStatusText( CefRefPtr<CefBrowser> browser, const std::wstring text )
	{
		if ( m_pEvents )
			m_pEvents->OnSetStatusText( CStrAutoEncode( text.c_str() ).ToString() );
		return RV_CONTINUE;
	}


	virtual RetVal HandleToolTip( CefRefPtr<CefBrowser> browser,  const char *pchText )
	{
		if ( !m_bShowingToolTip && pchText && pchText[0] )
		{
			m_bShowingToolTip = true;
			if ( m_pEvents )
				m_pEvents->OnShowToolTip( pchText );
		}
		else if ( m_bShowingToolTip && pchText && pchText[0] )
		{
			if ( m_pEvents )
				m_pEvents->OnUpdateToolTip( pchText );
		}
		else if ( m_bShowingToolTip )
		{
			if ( m_pEvents )
				m_pEvents->OnHideToolTip();
			m_bShowingToolTip = false;
		}

		return RV_HANDLED;
	}

	//-----------------------------------------------------------------------------
	// Purpose: 
	//-----------------------------------------------------------------------------
	virtual RetVal HandleSetCursor( CefRefPtr<CefBrowser> browser, const CefHandler::CursorType type )
	{
		vgui::CursorCode cursor;
		switch( type )
		{
		case TypePointer:
		case TypeCustom:
			cursor = vgui::dc_arrow;
			break;
		case TypeCross:
			cursor = vgui::dc_crosshair;
			break;
		case TypeHand:
			cursor = vgui::dc_hand;
			break;
		case TypeIBeam:
			cursor = vgui::dc_ibeam;
			break;
		case TypeWait:
			cursor = vgui::dc_hourglass;
			break;
		case TypeEastResize:
			cursor = vgui::dc_sizewe;
			break;
		case TypeNorthResize:
			cursor = vgui::dc_sizens;
			break;
		case TypeNorthEastResize:
			cursor = vgui::dc_sizenesw;
			break;
		case TypeNorthWestResize:
			cursor = vgui::dc_sizenwse;
			break;
		case TypeSouthResize:
			cursor = vgui::dc_sizens;
			break;
		case TypeSouthEastResize:
			cursor = vgui::dc_sizenesw;
			break;
		case TypeSouthWestResize:
			cursor = vgui::dc_sizenwse;
			break;
		case TypeNorthSouthResize:
			cursor = vgui::dc_sizens;
			break;
		case TypeEastWestResize:
			cursor = vgui::dc_sizewe;
			break;
		case TypeNorthEastSouthWestResize:
			cursor = vgui::dc_sizeall;
			break;
		case TypeMove:
			cursor = vgui::dc_sizeall;
			break;
			/*
		case TypeHelp:
			cursor = vgui::dc_help;
			break;
		case TypeColumnResize:
			cursor = vgui::dc_colresize;
			break;
		case TypeRowResize:
			cursor = vgui::dc_rowresize;
			break;
		case TypeMiddlePanning:
			cursor = vgui::dc_middle_pan;
			break;
		case TypeEastPanning:
			cursor = vgui::dc_east_pan;
			break;
		case TypeNorthPanning:
			cursor = vgui::dc_north_pan;
			break;
		case TypeNorthEastPanning:
			cursor = vgui::dc_north_east_pan;
			break;
		case TypeNorthWestPanning:
			cursor = vgui::dc_north_west_pan;
			break;
		case TypeSouthPanning:
			cursor = vgui::dc_south_pan;
			break;
		case TypeSouthEastPanning:
			cursor = vgui::dc_south_east_pan;
			break;
		case TypeSouthWestPanning:
			cursor = vgui::dc_south_west_pan;
			break;
		case TypeWestPanning:
			cursor = vgui::dc_west_pan;
			break;
		case TypeVerticalText:
			cursor = vgui::dc_verticaltext;
			break;
		case TypeCell:
			cursor = vgui::dc_cell;
			break;
		case TypeAlias:
			cursor = vgui::dc_alias;
			break;
		case TypeCopy:
			cursor = vgui::dc_copycur;
			break;
		case TypeZoomIn:
			cursor = vgui::dc_zoomin;
			break;
		case TypeZoomOut:
			cursor = vgui::dc_zoomout;
			break;*/
		case TypeContextMenu:
			cursor = vgui::dc_none;
			break;
		case TypeProgress:
			cursor = vgui::dc_waitarrow;
			break;
		case TypeNoDrop:
			cursor = vgui::dc_no;
			break;
		case TypeNone:
			cursor = vgui::dc_none;
			break;
		case TypeNotAllowed:
			cursor = vgui::dc_no;
			break;
		default:
			cursor = vgui::dc_none;
			break;
		}
		if ( m_pEvents )
			m_pEvents->OnSetCursor( cursor );
		return RV_HANDLED;
	}


	virtual RetVal HandleFileOpenDialog( CefRefPtr<CefBrowser> browser, bool multiselect, 
		const std::wstring& title, 
		const std::wstring& initial_filename,
		CefWebFileChooserCallback *pCallback )
	{
		m_pOpenFileCallback = pCallback;
		if ( m_pEvents )
			m_pEvents->OnFileLoadDialog( CStrAutoEncode( title.c_str() ).ToString(), 
								   CStrAutoEncode( initial_filename.c_str() ).ToString() );
		return RV_HANDLED;
	}


	void FileOpenDialogResult( const char *pchFileName )
	{
		Assert( m_pOpenFileCallback );
		if ( m_pOpenFileCallback )
		{
			std::vector<std::wstring> files;
			CStrAutoEncode str( pchFileName );
			files.push_back( str.ToWString() ? str.ToWString() : L"" );
			// if you have a DEBUG build and are crashing here it is because
			// Chrome is a release library and the std::vector iterator isn't crossing
			// the interface happyily. Build release and you will run fine. 
#if defined(DEBUG) && defined(WIN32)
			Assert( !"File select dialog not available in debug due to STL debug/release issues\n" );
#else
			m_pOpenFileCallback->OnFileChoose( files );
#endif
			m_pOpenFileCallback = NULL;
		}
	}

	//-----------------------------------------------------------------------------
	// Purpose: 
	//-----------------------------------------------------------------------------
	CefRefPtr<CefBrowser> GetBrowser()
	{
		return m_Browser;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	//-----------------------------------------------------------------------------
	IInputEventHTML *GetInputHandler()
	{
		return m_chromeInputHandler;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	//-----------------------------------------------------------------------------
	IInputEventHTML *GetPopupInputHandler()
	{
		return m_chromePopupInputHandler;
	}


	bool BPopupVisible() { return m_bPopupVisible; }
	void PopupRect( int &x, int &y, int &wide, int &tall ) { x = m_PopupX; y = m_PopupY; wide = m_PopupWide; tall = m_PopupTall; }
	void SetUserAgent( const char *pchAgent ) { Q_strncpy( m_szUserAgentExtras, pchAgent, sizeof(m_szUserAgentExtras) ); }
	const char *PchCurrentURL() { return m_strCurrentUrl.String(); }

	//-----------------------------------------------------------------------------
	// Purpose: Adds a custom header to all requests
	//-----------------------------------------------------------------------------
	void AddHeader( const char *pchHeader, const char *pchValue )
	{
		m_vecHeaders.AddToTail( std::make_pair( CStrAutoEncode( pchHeader ).ToWString(), CStrAutoEncode( pchValue ).ToWString() ) );
	}

#ifdef DBGFLAG_VALIDATE
	virtual void Validate( CValidator &validator, const char *pchName )
	{
		VALIDATE_SCOPE();
		ValidateObj( m_strCurrentUrl );
		ValidateObj( m_strPostData );
		ValidateObj( m_strLastRedirectURL );
		ValidateObj( m_vecHeaders );
	}
#endif

protected:

	//-----------------------------------------------------------------------------
	// Purpose: 
	//-----------------------------------------------------------------------------
	void SetBrowserAgent( 	CefRefPtr<CefBrowser> browser )
	{
		static bool bGotIEVersion = false;
		static char rgchWindowsVersion[64] = "Windows NT 5.1"; // XP SP1
		static char *rgchOS = "";

		if ( !bGotIEVersion )
		{
#ifdef WIN32
			rgchOS = "Windows";
			// First get windows version
			OSVERSIONINFO verInfo;
			memset( &verInfo, 0, sizeof(OSVERSIONINFO) );
			verInfo.dwOSVersionInfoSize = sizeof(OSVERSIONINFO);

			if ( ::GetVersionEx( &verInfo ) )
			{
				// We only run on "Windows NT" os's, so we just need to append the major/minor version dynamically
				Q_snprintf( rgchWindowsVersion, sizeof(rgchWindowsVersion), "Windows NT %u.%u", verInfo.dwMajorVersion, verInfo.dwMinorVersion );
				//Log( "Windows Version is: %u.%u\n", verInfo.dwMajorVersion, verInfo.dwMinorVersion );
			}
	
#elif defined(OSX)
			Q_snprintf( rgchWindowsVersion, sizeof(rgchWindowsVersion), "Macintosh" );
			rgchOS = "Macintosh";
#elif defined(LINUX)
			Q_snprintf( rgchWindowsVersion, sizeof(rgchWindowsVersion), "X11" );// strange, but that's what Firefox uses
			rgchOS = "X11";
#endif
		}

		static bool bSetUserAgent = false;
		// user agent is process wide for Chrome so you can only set it once and it appplies to everything you open
		if ( !bSetUserAgent )
		{
			char szAgent[ 2048 ];
			Q_snprintf( szAgent, sizeof(szAgent), HTML_WINDOW_USER_AGENT, rgchOS, rgchWindowsVersion, m_szUserAgentExtras );
			browser->SetUserAgent( szAgent );
			bSetUserAgent = true;
		}
	}

	// The child browser window
	CefRefPtr<CefBrowser> m_Browser;

	IInputEventHTML *m_chromeInputHandler;
	IInputEventHTML *m_chromePopupInputHandler;
	CefWebFileChooserCallback *m_pOpenFileCallback;

	vgui::IHTMLEvents *m_pEvents;
	bool m_bPopupVisible;
	int m_PopupX, m_PopupY, m_PopupWide, m_PopupTall;
	vgui::VPANEL m_vcontext; // the vpanel of our frame, used to find out the abs pos of the panel
	char m_szUserAgentExtras[ 256 ];
	CUtlString m_strCurrentUrl;
	CUtlString m_strPostData;
	CUtlString m_strLastRedirectURL;
	bool m_bShowingToolTip;
	CUtlVector< std::pair< std::wstring, std::wstring > > m_vecHeaders;
};


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CChromeHTMLWindow::CChromeHTMLWindow(vgui::IHTMLEvents *events, vgui::VPANEL c, void *parent, bool AllowJavaScript, bool bPopupMenu )
: m_nPainter( this )
{
	m_events = events;
	m_vcontext = c;
	html_w = html_h = 0;

	// Create the single static handler class instance
	m_ClientHandler = new ClientHandler( events, c );

	CefWindowInfo info;
	int x, y, wide, tall;
	vgui::ipanel()->GetAbsPos( c, x, y );
	vgui::ipanel()->GetSize( c, wide, tall );


	m_dwLastLeftClick = 0;
	m_unLeftClickCount = 0;
	m_dwLastMiddleClick = 0;
	m_unMiddleClickCount = 0;
	m_dwLastRightClick = 0;
	m_unRightClickCount = 0;
#ifdef WIN32
	RECT rect;
	rect.top = y;
	rect.bottom = y + tall;
	rect.left = x;
	rect.right = x + wide;
	// Initialize window info to the defaults for a child window
	info.SetAsChild( (HWND)parent, rect);
	
	const wchar_t *pchURL = L"";
#elif defined(OSX)
	CGRect rect;
	rect.origin.y = y;
	rect.size.height = tall;
	rect.origin.x = x;
	rect.size.width =  wide;
	// Initialize window info to the defaults for a child window
	info.SetAsChild(rect);
	
	const ucs2 *pchURL = (ucs2 *)L"";
#endif

	CefBrowser::CreateBrowserSync(info, bPopupMenu,
		static_cast<CefRefPtr<CefHandler> >(m_ClientHandler),
		(const unsigned short *)pchURL );
	CChromeHTMLWindow::RunFrame();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
CChromeHTMLWindow::~CChromeHTMLWindow()
{
	Shutdown();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::Shutdown()
{
	CChromeHTMLWindow::RunFrame();

	if ( m_ClientHandler && m_ClientHandler->GetBrowser() )
		m_ClientHandler->GetBrowser()->RemoveBrowser();
	m_ClientHandler = NULL;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::OpenURL(const char *pchURL)
{
	if ( m_ClientHandler->GetBrowser() && m_ClientHandler->GetBrowser()->GetMainFrame() )
	{
		m_ClientHandler->GetBrowser()->GetMainFrame()->LoadURL( std::wstring( CStrAutoEncode( pchURL ).ToWString() ) );
		CChromeHTMLWindow::RunFrame();
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CChromeHTMLWindow::StopLoading()
{
	if ( m_ClientHandler->GetBrowser() )
		m_ClientHandler->GetBrowser()->StopLoad();
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CChromeHTMLWindow::Refresh()
{
	if ( m_ClientHandler->GetBrowser() )
		m_ClientHandler->GetBrowser()->Reload();
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::SetVisible(bool state)
{
	m_bVisible = state;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CChromeHTMLWindow::Show( bool state )
{
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::SetSize( int w,int h)
{
	m_nWindowWide = w;
	m_nWindowTall = h;
	if( m_ClientHandler && m_ClientHandler->GetBrowser() )
	{
		m_ClientHandler->GetBrowser()->SetBrowserSize( w, h );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::ScrollHTML(int x,int y)
{
	Assert( !"Don't call me" );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::OnMouse(vgui::MouseCode code,MOUSE_STATE s,int x,int y, bool bPopupMenu)
{
	IInputEventHTML *handler = m_ClientHandler->GetInputHandler();
	if ( bPopupMenu )
		handler = m_ClientHandler->GetPopupInputHandler();

	if ( !handler )
		return;

	// Triple click support here, single is select char, double word, triple paragraph, need to track and
	// pass to libcef correctly.
	unsigned long unDblClickTime = 500;

#ifdef _WIN32
	// Use user's double click time setting
	unDblClickTime = ::GetDoubleClickTime();
#endif

	unsigned long unNow = Plat_MSTime();
	int nClickCount = 1;
	if ( s == IHTML::DOWN || s == IHTML::DBLCLICK )
	{
		switch( code )
		{
		case MOUSE_LEFT:
			if ( unNow - m_dwLastLeftClick < unDblClickTime )
				nClickCount = ++m_unLeftClickCount;
			else
				m_unLeftClickCount = 1;
			
			m_dwLastLeftClick = unNow;
			if ( m_unLeftClickCount >= 3 )
				m_unLeftClickCount  = 0;

			break;
		case MOUSE_MIDDLE:
			if ( unNow - m_dwLastMiddleClick < unDblClickTime )
				nClickCount = ++m_unMiddleClickCount;
			else
				m_unMiddleClickCount = 1;

			m_dwLastMiddleClick = unNow;
			if ( m_unMiddleClickCount >= 3 )
				m_unMiddleClickCount  = 0;
			break;
		case MOUSE_RIGHT:
			if ( unNow - m_dwLastRightClick < unDblClickTime )
				nClickCount = ++m_unRightClickCount;
			else
				m_unRightClickCount = 1;

			m_dwLastRightClick = unNow;
			if ( m_unRightClickCount >= 3 )
				m_unRightClickCount  = 0;
			break;
		default:
			Assert( false );
			break;
		}
	}

	handler->ChromeHandleMouseMove( x, y );
	switch( code )
	{
	case MOUSE_LEFT:
		handler->ChromeHandleMouseClick( IInputEventHTML::eButtonLeft, s==IHTML::UP, nClickCount );
		break;
	case MOUSE_RIGHT:
		handler->ChromeHandleMouseClick( IInputEventHTML::eButtonRight, s==IHTML::UP, nClickCount );
		break;
	case MOUSE_MIDDLE:
		if ( s != IHTML::DBLCLICK )
			handler->ChromeHandleMouseClick( IInputEventHTML::eButtonMiddle, s==IHTML::UP, nClickCount );
		break;
	default:
		break;
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::OnMouseWheeled( int delta, bool bPopupMenu )
{
	IInputEventHTML *handler = m_ClientHandler->GetInputHandler();
	if ( bPopupMenu )
		handler = m_ClientHandler->GetPopupInputHandler();

	if ( !handler )
		return;
	handler->ChromeHandleMouseWheel( delta );
	
}


void CChromeHTMLWindow::Copy()
{
	if ( m_ClientHandler && m_ClientHandler->GetBrowser() && m_ClientHandler->GetBrowser()->GetMainFrame() )
		m_ClientHandler->GetBrowser()->GetMainFrame()->Copy();
}


void CChromeHTMLWindow::Paste()
{
	if ( m_ClientHandler && m_ClientHandler->GetBrowser() && m_ClientHandler->GetBrowser()->GetMainFrame() )
		m_ClientHandler->GetBrowser()->GetMainFrame()->Paste();
}

//-----------------------------------------------------------------------------
// Purpose: return the bitmask of any modifier keys that are currently down
//-----------------------------------------------------------------------------
int CChromeHTMLWindow::GetKeyModifiers()
{
	// Any time a key is pressed reset modifier list as well
	int nModifierCodes = 0;
	if( vgui::input()->IsKeyDown( KEY_LCONTROL ) || vgui::input()->IsKeyDown( KEY_RCONTROL ) )
		nModifierCodes |= IInputEventHTML::CrtlDown;

	if( vgui::input()->IsKeyDown( KEY_LALT ) || vgui::input()->IsKeyDown( KEY_RALT ) )
		nModifierCodes |= IInputEventHTML::AltDown;

	if( vgui::input()->IsKeyDown( KEY_LSHIFT ) || vgui::input()->IsKeyDown( KEY_RSHIFT ) )
		nModifierCodes |= IInputEventHTML::ShiftDown;
	
#ifdef OSX
	// for now pipe through the cmd-key to be like the control key so we get copy/paste
	if( vgui::input()->IsKeyDown( KEY_LWIN ) || vgui::input()->IsKeyDown( KEY_RWIN ) )
		nModifierCodes |= IInputEventHTML::CrtlDown;
#endif
	
	return nModifierCodes;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::OnChar(wchar_t unichar, bool bPopupMenu)
{
	IInputEventHTML *handler = m_ClientHandler->GetInputHandler();
	if ( bPopupMenu )
		handler = m_ClientHandler->GetPopupInputHandler();

	if ( !handler )
		return;
	handler->ChromeHandleKeyEvent( IInputEventHTML::Char, unichar, GetKeyModifiers(), false );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int32 KeyCode_VGUIToVirtualKey( vgui::KeyCode keyCode );
void CChromeHTMLWindow::OnKeyDown(vgui::KeyCode code, bool bPopupMenu)
{
	IInputEventHTML *handler = m_ClientHandler->GetInputHandler();
	if ( bPopupMenu )
		handler = m_ClientHandler->GetPopupInputHandler();

	if ( !handler )
		return;
	handler->ChromeHandleKeyEvent( IInputEventHTML::KeyDown, KeyCode_VGUIToVirtualKey(code), GetKeyModifiers(), false );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::OnKeyUp(vgui::KeyCode code, bool bPopupMenu)
{
	IInputEventHTML *handler = m_ClientHandler->GetInputHandler();
	if ( bPopupMenu )
		handler = m_ClientHandler->GetPopupInputHandler();

	if ( !handler )
		return;
	handler->ChromeHandleKeyEvent( IInputEventHTML::KeyUp, KeyCode_VGUIToVirtualKey(code), GetKeyModifiers(), true );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::AddText(const char *text)
{
	Assert( !"Not implemented" );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::Clear()
{
	Assert( !"Not implemented" );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::RunJavascript( const char *pchScript )
{
	if ( m_ClientHandler->GetBrowser() )
	{
		m_ClientHandler->GetBrowser()->GetMainFrame()->ExecuteJavaScript( CStrAutoEncode( pchScript ).ToWString(), L"", 0 );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::GetHTMLScroll( int &top, int &left )
 { 
	 top = 0;
	 left = 0;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
const char *CChromeHTMLWindow::GetOpenedPage()
{ 
	return m_ClientHandler->PchCurrentURL(); 
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::PostURL( const char *pchURL, const char *pchPostData )
{
	// Create a new request
	CefRefPtr<CefRequest> request(CefRequest::CreateRequest());

	// Set the request URL
	request->SetURL( CStrAutoEncode( pchURL ).ToWString() );

	// Add post data to the request.  The correct method and content-
	// type headers will be set by CEF.
	CefRefPtr<CefPostDataElement> postDataElement(
		CefPostDataElement::CreatePostDataElement());
	std::string data = pchPostData;
	postDataElement->SetToBytes(data.length(), data.c_str());
	CefRefPtr<CefPostData> postData(CefPostData::CreatePostData());
	postData->AddElement(postDataElement);
	request->SetPostData(postData);

/*	// Add a custom header
	CefRequest::HeaderMap headerMap;
	headerMap.insert(
		std::make_pair(L"X-My-Header", L"My Header Value"));
	request->SetHeaderMap(headerMap);
*/
	if ( m_ClientHandler->GetBrowser() )
	{
		m_ClientHandler->GetBrowser()->GetMainFrame()->LoadRequest( request );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::ScrollV( int nPixels )
{
	SetVerticalScroll( nPixels );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::ScrollH( int nPixels )
{
	SetHorizontalScroll( nPixels );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::OnCloseWindow()
{
	if( m_events )
	{
		m_events->OnCloseWindow();
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::SetUserAgentInfo( const wchar_t *pwchUserAgentInfo )
{
	if ( m_ClientHandler )
	{
		m_ClientHandler->SetUserAgent( CStrAutoEncode( pwchUserAgentInfo ).ToString() );
	}

}


//-----------------------------------------------------------------------------
// Purpose: Adds a custom header to all requests
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::AddHeader( const char *pchHeader, const char *pchValue )
{
	if ( m_ClientHandler )
		m_ClientHandler->AddHeader( pchHeader, pchValue );
}


//-----------------------------------------------------------------------------
// Purpose: the user has selected a filename from a file open dialog
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::SetFileDialogChoice( const char *pchFileName )
{
	if ( m_ClientHandler )
	{
		m_ClientHandler->FileOpenDialogResult( pchFileName );
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CChromeHTMLWindow::CChromePainter::DrawSubTextureRGBA( IPaintHTML::EPaintTarget eTarget, int textureID, int x, int y, const unsigned char *pRGBA, int wide, int tall )
{
	if ( wide == 0 || tall == 0 )
		return textureID;
	if ( textureID == -1 )
	{
		// Delete old texture before recreating if already set
		if ( m_rgTextureID[eTarget] )
			vgui::surface()->DestroyTextureID( m_rgTextureID[eTarget] );

		textureID = vgui::surface()->CreateNewTextureID( true );
		m_rgTextureID[eTarget] = textureID;
		vgui::surface()->DrawSetTextureRGBAEx( textureID, pRGBA, wide, tall, IMAGE_FORMAT_BGRA8888 ); 
	}
	else
		vgui::surface()->DrawUpdateRegionTextureRGBA( textureID, x, y, pRGBA, wide, tall, IMAGE_FORMAT_BGRA8888 );

	m_bUpdated = true;
	return textureID;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::OnPaint( vgui::ISurface *pSurface )
{
	if ( s_bPaintingGuard )
		return;
	if ( !m_ClientHandler )
		return;
	CefBrowser *browser = m_ClientHandler->GetBrowser();
	if ( browser )
	{
		int wide, tall;
		int panel_x, panel_y;

		vgui::ipanel()->GetSize( m_vcontext, wide, tall );		
		vgui::ipanel()->GetAbsPos( m_vcontext,panel_x, panel_y );

		browser->SetBrowserGlobalPosition( panel_x, panel_y );

		// update the underlying html bitmap
		browser->Paint( &m_nPainter );
		vgui::surface()->DrawSetColor( Color( 255, 255, 255, 255 ) );
		vgui::surface()->DrawSetTexture( m_nPainter.m_rgTextureID[IPaintHTML::ePaintBrowser] );
		// draw using the size of the texture, not the window, it can take a frame for window resizes to make it to webkit
		// and using the control size would cause the image to stretch and then pop back, ugly
		vgui::surface()->DrawTexturedRect( 0, 0, m_nWindowWide, m_nWindowTall);
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CChromeHTMLWindow::BNeedsPaint( vgui::ISurface *pSurface )
{
	if ( s_bPaintingGuard )
		return false;
	CefBrowser *browser = m_ClientHandler->GetBrowser();
	if ( browser )
	{
		m_nPainter.SetUpdated( false );
		// update the underlying html bitmap
		browser->Paint( &m_nPainter );
		return m_nPainter.BUpdated();
	}
	return false;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::OnPaintPopup( vgui::ISurface *pSurface )
{
	if ( s_bPaintingGuard )
		return;
	CefBrowser *browser = m_ClientHandler->GetBrowser();
	if ( browser && m_ClientHandler && m_ClientHandler->BPopupVisible() )
	{
		int x, y, wide, tall;
		m_ClientHandler->PopupRect( x, y, wide, tall );
		if ( wide == 0 || tall == 0 )
		{
			return;
		}

		vgui::surface()->DrawSetColor( 255, 255, 255, 255 );
		vgui::surface()->DrawFilledRect( 0, 0, wide, tall);
		vgui::surface()->DrawSetTexture( m_nPainter.m_rgTextureID[IPaintHTML::ePaintPopup] );
		vgui::surface()->DrawTexturedRect( 0, 0, wide, tall);
	}
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::HidePopup()
{
	m_ClientHandler->GetBrowser()->HidePopup();
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::SetHTMLFocus()
{
	if ( m_ClientHandler->GetBrowser() )
		m_ClientHandler->GetBrowser()->SetFocus( true );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::KillHTMLFocus()
{
	if ( m_ClientHandler->GetBrowser() )
		m_ClientHandler->GetBrowser()->SetFocus( false );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::HorizontalScrollBarSize( int &x, int &y, int &wide, int &tall)
{
	if ( m_ClientHandler->GetBrowser() )
		m_ClientHandler->GetBrowser()->HorizontalScrollBarSize( x,y,wide,tall );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::VerticalScrollBarSize( int &x, int &y, int &wide, int &tall)
{
	if ( m_ClientHandler->GetBrowser() )
		m_ClientHandler->GetBrowser()->VerticalScrollBarSize( x,y,wide,tall );
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CChromeHTMLWindow::HorizontalScroll()
{
	if ( m_ClientHandler->GetBrowser() )
		return m_ClientHandler->GetBrowser()->HorizontalScroll();
	return 0;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CChromeHTMLWindow::VerticalScroll()
{
	if ( m_ClientHandler->GetBrowser() )
		return m_ClientHandler->GetBrowser()->VerticalScroll();
	return 0;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CChromeHTMLWindow::HorizontalScrollMax()
{
	if ( m_ClientHandler->GetBrowser() )
		return m_ClientHandler->GetBrowser()->HorizontalScrollMax();
	return 0;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
int CChromeHTMLWindow::VerticalScrollMax()
{
	if ( m_ClientHandler->GetBrowser() )
		return m_ClientHandler->GetBrowser()->VerticalScrollMax();
	return 0;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CChromeHTMLWindow::IsHorizontalScrollBarVisible()
{
	if ( m_ClientHandler->GetBrowser() )
		return m_ClientHandler->GetBrowser()->IsHorizontalScrollBarVisible();
	return 0;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
bool CChromeHTMLWindow::IsVeritcalScrollBarVisible()
{
	if ( m_ClientHandler->GetBrowser() )
		return m_ClientHandler->GetBrowser()->IsVeritcalScrollBarVisible();
	return 0;
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::SetHorizontalScroll( int scroll )
{
	if ( m_ClientHandler->GetBrowser() )
		m_ClientHandler->GetBrowser()->SetHorizontalScroll( scroll);
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::SetVerticalScroll( int scroll )
{
	if ( m_ClientHandler->GetBrowser() )
		m_ClientHandler->GetBrowser()->SetVerticalScroll( scroll);
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void CChromeHTMLWindow::ViewSource()
{
	if ( m_ClientHandler->GetBrowser() )
		m_ClientHandler->GetBrowser()->GetMainFrame()->ViewSource();
}

#ifdef DBGFLAG_VALIDATE
void CChromeHTMLWindow::Validate( CValidator &validator, const char *pchName )
{
	VALIDATE_SCOPE();
	ValidatePtr( m_ClientHandler );
}
#endif


//-----------------------------------------------------------------------------
// Purpose: 
// Implementation of the schema handler for client:// requests.
//-----------------------------------------------------------------------------
class ClientSchemeHandler : public CefThreadSafeBase<CefSchemeHandler>
{
public:
	ClientSchemeHandler() {}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Process the request. All response generation should take place in this
	// method. If there is no response set |response_length| to zero and
	// ReadResponse() will not be called. If the response length is not known then
	// set |response_length| to -1 and ReadResponse() will be called until it
	// returns false or until the value of |bytes_read| is set to 0. Otherwise,
	// set |response_length| to a positive value and ReadResponse() will be called
	// until it returns false, the value of |bytes_read| is set to 0 or the
	// specified number of bytes have been read. If there is a response set
	// |mime_type| to the mime type for the response.
	//-----------------------------------------------------------------------------
	virtual bool ProcessRequest(CefRefPtr<CefRequest> request,
		std::wstring& mime_type, int* response_length)
	{

		Lock();

#if defined ( GAMEUI_EXPORTS ) || defined( GAMEOVERLAYUI_EXPORTS )
		vgui::ivgui()->PostMessage( vgui::surface()->GetEmbeddedPanel(), 
			new KeyValues( "OpenSteamDialog", "cmd", CStrAutoEncode( request->GetURL().c_str() ).ToString() ), NULL, 0.3f );
#else
		vgui::g_pIVgui->PostMessage( vgui::surface()->GetEmbeddedPanel(), 
								new KeyValues( "OpenSteamDialog", "cmd", CStrAutoEncode( request->GetURL().c_str() ).ToString() ), NULL, 0.3f );
#endif
		*response_length = 0; // no response to give
		Unlock();

		return true;
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Cancel processing of the request.
	//-----------------------------------------------------------------------------
	virtual void Cancel()
	{
	}


	//-----------------------------------------------------------------------------
	// Purpose: 
	// Copy up to |bytes_to_read| bytes into |data_out|. If the copy succeeds
	// set |bytes_read| to the number of bytes copied and return true. If the
	// copy fails return false and ReadResponse() will not be called again.
	//-----------------------------------------------------------------------------
	virtual bool ReadResponse(void* data_out, int bytes_to_read,
		int* bytes_read)
	{
		return false;
	}
};


//-----------------------------------------------------------------------------
// Purpose: 
// Implementation of the factory for for creating schema handlers.
//-----------------------------------------------------------------------------
class ClientSchemeHandlerFactory :
	public CefThreadSafeBase<CefSchemeHandlerFactory>
{
public:
	//-----------------------------------------------------------------------------
	// Purpose: 
	// Return a new scheme handler instance to handle the request.
	//-----------------------------------------------------------------------------
	virtual CefRefPtr<CefSchemeHandler> Create()
	{
		return new ClientSchemeHandler();
	}
};


CUtlVector<ClientSchemeHandlerFactory *> s_vecAllocedSchemes;
//-----------------------------------------------------------------------------
// Purpose: register the steam URL to work with webkit
//-----------------------------------------------------------------------------
void InitSteamScheme()
{
	ClientSchemeHandlerFactory *p = new ClientSchemeHandlerFactory();
	s_vecAllocedSchemes.AddToTail( p );
	CefRegisterScheme("steam", "", p );
	CefRegisterScheme("steambeta", "", p );
}


#ifdef DBGFLAG_VALIDATE
void ChromeStaticValidate( CValidator &validator, const char *pchName )
{
	FOR_EACH_VEC( s_vecAllocedSchemes, i )
	{
		validator.ClaimMemory( s_vecAllocedSchemes[i] );
	}
	ValidateObj(s_vecAllocedSchemes);
}
#endif

#endif