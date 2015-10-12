//========= Copyright 1996-2000, Valve Corporation, All rights reserved. ============//
//
// Purpose: Creates a HTML control
//
// $NoKeywords: $
//=============================================================================//

#ifndef CHROMEHTMLWINDOW_H
#define CHROMEHTMLWINDOW_H

#ifdef _WIN32
#pragma once
#endif

#include <vgui/vgui.h>
#include <vgui/ihtml.h>
#include <vgui/isurface.h>
#include <vgui/isystem.h>
#include <vgui/ivgui.h>
#include <vgui_controls/controls.h>
#include "../vguimatsurface/memorybitmap.h"
#include "tier1/utlstring.h"
#include "tier1/keyvalues.h"
#include "vgui/ipainthtml.h"

struct IHTMLElement;
class ClientHandler;

#ifdef DBGFLAG_VALIDATE
void ChromeStaticValidate( CValidator &validator, const char *pchName );
#endif

//-----------------------------------------------------------------------------
// Purpose: surface wrapper around chrome/webkit API
//-----------------------------------------------------------------------------
class CChromeHTMLWindow : public vgui::IHTML
{
public:
	CChromeHTMLWindow(vgui::IHTMLEvents *events, vgui::VPANEL c, void *parent, bool AllowJavaScript, bool bPopupMenu );
	virtual ~CChromeHTMLWindow();

	static void InitializeBrowserConfig( const char *pchHTMLCacheDir, const char *pchCookieSaveFolder );
	static void CleanupBrowserConfig();
	static void RunFrame();

	static bool SetCookie( const char *pchHostname, const char *pchCookie );

	virtual void OpenURL(const char *);
	virtual bool StopLoading();
	virtual bool Refresh();
	virtual void SetVisible(bool state);
	virtual bool Show( bool state );

	vgui::IHTMLEvents *GetEvents() {return m_events;}

	virtual void OnPaint( vgui::ISurface *pSurface );
	virtual void OnPaintPopup( vgui::ISurface *pSurface );

	// Deprecated function from IE, kill later
	virtual vgui::IImage *GetBitmap() { return NULL; }

	virtual bool BNeedsPaint( vgui::ISurface *pSurface );

	virtual void SetSize( int w,int h);
	virtual void ScrollHTML(int x,int y);

	virtual void OnMouse(vgui::MouseCode code,MOUSE_STATE s,int x,int y, bool bPopupMenu);
	virtual void OnMouseWheeled( int delta,  bool bPopupMenu );
	virtual void OnChar(wchar_t unichar,  bool bPopupMenu);
	virtual void OnKeyDown(vgui::KeyCode code,  bool bPopupMenu);
	virtual void OnKeyUp(vgui::KeyCode code,  bool bPopupMenu);
	virtual void AddText(const char *text);
	virtual void Clear();
	virtual void RunJavascript( const char *pchScript );
	virtual void HidePopup();
	virtual void SetHTMLFocus();
	virtual void KillHTMLFocus();

	virtual void HorizontalScrollBarSize( int &x, int &y, int &wide, int &tall);
	virtual void VerticalScrollBarSize( int &x, int &y, int &wide, int &tall);
	virtual int HorizontalScroll();
	virtual int VerticalScroll();
	virtual int HorizontalScrollMax();
	virtual int VerticalScrollMax();
	virtual bool IsHorizontalScrollBarVisible();
	virtual bool IsVeritcalScrollBarVisible();
	virtual void SetHorizontalScroll( int scroll );
	virtual void SetVerticalScroll( int scroll );
	virtual bool IsIERender() { return false; }
	virtual void ViewSource();
	virtual void Copy();
	virtual void Paste();


	virtual void GetHTMLSize(int &wide,int &tall) {wide=html_w ; tall=html_h;}

	const char *GetOpenedPage();
	void GetHTMLScroll( int &top, int &left );

	bool IsVisible() { return m_bVisible; }

	virtual void PostURL( const char *pchURL, const char *pchPostData );

	void ScrollV( int nPixels );
	void ScrollH( int nPixels );

	void OnCloseWindow();

	virtual void SetUserAgentInfo( const wchar_t *pwchUserAgentInfo );	
	virtual void AddHeader( const char *pchHeader, const char *pchValue );

	virtual void SetFileDialogChoice( const char *pchFileName );

	virtual void SetMousePosition( int x, int y,  bool bPopupMenu ) { OnMouse( MOUSE_LAST, IHTML::UP, x, y, bPopupMenu  ); }
	virtual void GetIDispatchPtr( void **pIDispatch ) {}

	class CChromePainter : public IPaintHTML
	{
	public:
		CChromePainter( CChromeHTMLWindow *pParent ) 
		{
			m_pParent = pParent;
			m_bUpdated = false;
			for ( int i = 0; i < IPaintHTML::ePaintMAX; i++ )
				m_rgTextureID[i] = -1;
		}

		int DrawSubTextureRGBA( IPaintHTML::EPaintTarget eTarget, int textureID, int x, int y, const unsigned char *pRGBA, int wide, int tall );

		void DeleteTexture(  IPaintHTML::EPaintTarget eTarget, int textureID )
		{
			m_bUpdated = true;
			if ( textureID != -1 )
			{
				vgui::surface()->DestroyTextureID( textureID );
				textureID = -1;
			}

			for( int i=0; i < IPaintHTML::ePaintMAX; ++i )
			{
				if ( m_rgTextureID[i] == textureID )
					m_rgTextureID[i] = -1;
			}
		}

		~CChromePainter()
		{
			for( int i=0; i < IPaintHTML::ePaintMAX; ++i )
			{
				if ( m_rgTextureID[i] != -1 )
				{
					vgui::surface()->DestroyTextureID( m_rgTextureID[i] );
					m_rgTextureID[i] = -1;
				}
			}
		}

		bool BUpdated() { return m_bUpdated;} 
		void SetUpdated( bool state )
		{
			m_bUpdated = state;
		}

		int m_rgTextureID[IPaintHTML::ePaintMAX];
		CChromeHTMLWindow *m_pParent;
		bool m_bUpdated;
	};

	friend class CChromePainter;

	void Shutdown();

	virtual void Obsolete_OnMouse(vgui::MouseCode code,MOUSE_STATE s,int x,int y) {}
	virtual void Obsolete_OnChar(wchar_t unichar) {}
	virtual void Obsolete_OnKeyDown(vgui::KeyCode code) {}
	virtual void Obsolete_OnSize(int x,int y, int w,int h) {} 

#ifdef DBGFLAG_VALIDATE
	virtual void Validate( CValidator &validator, const char *pchName );
#endif

private:
	int GetKeyModifiers();

	unsigned long m_dwLastLeftClick;
	uint32 m_unLeftClickCount;
	unsigned long m_dwLastMiddleClick;
	uint32 m_unMiddleClickCount;
	unsigned long m_dwLastRightClick;
	uint32 m_unRightClickCount;

	ClientHandler *m_ClientHandler;
	vgui::VPANEL m_vcontext; // the vpanel of our frame, used to find out the abs pos of the panel
	vgui::IHTMLEvents *m_events; // place to send events to

	bool m_bVisible;

	int m_nWindowWide, m_nWindowTall;
	long html_w,html_h; // html page size
	CChromePainter m_nPainter;
};


#endif // CHROMEHTMLWINDOW_H