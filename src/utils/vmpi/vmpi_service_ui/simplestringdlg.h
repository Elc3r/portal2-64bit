//================ Copyright (c) 1996-2009 Valve Corporation. All Rights Reserved. =================
//
//
//
//==================================================================================================

#ifndef SIMPLESTRINGDLG_H
#define SIMPLESTRINGDLG_H
#ifdef _WIN32
#pragma once
#endif


#include "tier1/utlstring.h"


class CSimpleStringDlg
{
public:

	CSimpleStringDlg();

	// Returns IDOK or IDCANCEL.
	int Show( HWND hParent, CUtlString sTitle, CUtlString sInitialValue );

	// You can hook these. Call through to the base class and it'll EndDialog() with IDOK or IDCANCEL.
	virtual void OnOk();
	virtual void OnCancel();

protected:

	static int CALLBACK StaticSimpleStringDlgProc(
	  HWND hwndDlg,  // handle to dialog box
	  UINT uMsg,     // message
	  WPARAM wParam, // first message parameter
	  LPARAM lParam  // second message parameter
	  );

	int DlgProc(
	  HWND hwndDlg,  // handle to dialog box
	  UINT uMsg,     // message
	  WPARAM wParam, // first message parameter
	  LPARAM lParam  // second message parameter
	  );


public:
	HWND m_hWnd;
	CUtlString m_sTitle;
	CUtlString m_sValue;
};


#endif // SIMPLESTRINGDLG_H
