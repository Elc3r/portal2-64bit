//================ Copyright (c) 1996-2009 Valve Corporation. All Rights Reserved. =================
//
//
//
//==================================================================================================

#include "stdafx.h"
#include "simplestringdlg.h"
#include "resource.h"


extern HINSTANCE g_hInstance;


CSimpleStringDlg::CSimpleStringDlg()
{
	m_hWnd = NULL;
}

int CSimpleStringDlg::Show( HWND hParent, CUtlString sTitle, CUtlString sInitialValue )
{
	m_sTitle = sTitle;
	m_sValue = sInitialValue;
	return DialogBoxParam( g_hInstance, MAKEINTRESOURCE( IDD_SIMPLE_STRING ), hParent, &CSimpleStringDlg::StaticSimpleStringDlgProc, (LPARAM)this );
}

int CALLBACK CSimpleStringDlg::StaticSimpleStringDlgProc(
  HWND hwndDlg,  // handle to dialog box
  UINT uMsg,     // message
  WPARAM wParam, // first message parameter
  LPARAM lParam  // second message parameter
)
{
	if ( uMsg == WM_INITDIALOG )
	{
		CSimpleStringDlg *pDlg = (CSimpleStringDlg*)lParam;
		return pDlg->DlgProc( hwndDlg, uMsg, wParam, lParam );
	}
	else
	{
		CSimpleStringDlg *pDlg = (CSimpleStringDlg*)GetWindowLong( hwndDlg, GWL_USERDATA );
		if ( pDlg )
			return pDlg->DlgProc( hwndDlg, uMsg, wParam, lParam );
		else
			return FALSE;
	}
}

int CSimpleStringDlg::DlgProc(
  HWND hwndDlg,  // handle to dialog box
  UINT uMsg,     // message
  WPARAM wParam, // first message parameter
  LPARAM lParam  // second message parameter
)
{
	switch( uMsg )
	{
		case WM_INITDIALOG:
		{
			m_hWnd = hwndDlg;
			SetWindowLong( m_hWnd, GWL_USERDATA, (LONG)this );

			SetWindowText( m_hWnd, m_sTitle.String() );
			SetWindowText( GetDlgItem( hwndDlg, IDC_STRING ), m_sValue.String() );
		}
		break;

		case WM_COMMAND:
		{
			switch( wParam )
			{
				case IDOK:
				{
					OnOk();
				}
				break;
			
				case IDCANCEL:
				{
					OnCancel();
				}
				break;
			}
		}
		break;
	}

	return FALSE;
}

void CSimpleStringDlg::OnOk()
{
	char text[256] = {0};
	GetWindowText( GetDlgItem( m_hWnd, IDC_STRING ), text, sizeof( text ) );
	m_sValue = text;

	EndDialog( m_hWnd, IDOK );
}

void CSimpleStringDlg::OnCancel()
{
	EndDialog( m_hWnd, IDCANCEL );
}
