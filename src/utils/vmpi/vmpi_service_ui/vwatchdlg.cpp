//================ Copyright (c) 1996-2009 Valve Corporation. All Rights Reserved. =================
//
//
//
//==================================================================================================

#include "stdafx.h"
#include "resource.h"
#include "vwatchlib/vwatchclient.h"
#include "consolewnd.h"
#include "simplestringdlg.h"
#include <io.h>


static CVWatchClient g_VWatchClient;


void ClearStatsWindow( HWND hwndDlg )
{
	HWND hEditWnd = GetDlgItem( hwndDlg, IDC_VWATCH_STATS );
	if ( !hEditWnd )
		return;

	ClearEditControl( hEditWnd );
}


void WriteToStatsWindow( HWND hwndDlg, const char *pFormat, ... )
{
	HWND hEditWnd = GetDlgItem( hwndDlg, IDC_VWATCH_STATS );
	if ( !hEditWnd )
		return;

	char msg[2048];
	va_list marker;
	va_start( marker, pFormat );
	V_vsnprintf( msg, sizeof( msg ), pFormat, marker );
	va_end( marker );

	FormatAndSendToEditControl( hEditWnd, msg );
}


void UpdateStats( HWND hwndDlg )
{
	ClearStatsWindow( hwndDlg );

	const CVWatchStats *pStats = g_VWatchClient.GetStats();
	if ( pStats )
	{
		if ( pStats->m_bHasRunOutOfMemory )
		{
			WriteToStatsWindow( hwndDlg, "** Service ran out of memory **\nIt will not do any more scanning until restarted.\n\n" );
		}

		WriteToStatsWindow( hwndDlg, "Memory used : %.2fM\n", (double)pStats->m_nMemoryBytesUsed / (1024*1024) );
		WriteToStatsWindow( hwndDlg, "Memory limit : %.2fM\n", (double)pStats->m_nMemoryBytesLimit / (1024*1024) );
		WriteToStatsWindow( hwndDlg, "\n" );
		WriteToStatsWindow( hwndDlg, "Watched file memory : %.2fM\n", (double)pStats->m_nWatchedFileBytes / (1024*1024) );
		WriteToStatsWindow( hwndDlg, "Watched dir memory : %.2fM\n", (double)pStats->m_nWatchedDirBytes / (1024*1024) );
		WriteToStatsWindow( hwndDlg, "Watched dir long name memory: %.2fM\n", (double)pStats->m_nWatchedDirLongNameBytes / (1024*1024) );
		WriteToStatsWindow( hwndDlg, "\n" );
		WriteToStatsWindow( hwndDlg, "# files iterated : %lu\n", pStats->m_nFilesIterated );
		WriteToStatsWindow( hwndDlg, "# file entries : %lu\n", pStats->m_nFileEntriesCreated );
		WriteToStatsWindow( hwndDlg, "# directory entries : %lu\n", pStats->m_nDirectoryEntriesCreated );
		WriteToStatsWindow( hwndDlg, "\n" );
		WriteToStatsWindow( hwndDlg, "# accesses from CVWatchClient : %lu\n", pStats->m_nDirectoryEntriesCreated );
	}
}


void UpdateDirectoriesList( HWND hwndDlg )
{
	HWND hList = GetDlgItem( hwndDlg, IDC_VWATCH_LIST );
	if ( !hList )
		return;

	// Clear the contents of the listbox.
	SendMessage( hList, LB_RESETCONTENT, 0, 0 );

	BOOL bEnableStuff;
	CUtlVector<CUtlString> dirs;
	if ( g_VWatchClient.GetWatchedDirectories( dirs ) )
	{
		for ( int i=0; i < dirs.Count(); i++ )
		{
			SendMessage( hList, LB_ADDSTRING, 0, (LPARAM)dirs[i].String() );
		}

		bEnableStuff = true;
	}
	else
	{
		SendMessage( hList, LB_ADDSTRING, 0, (LPARAM)"(Can't connect to vwatch service)" );
		bEnableStuff = false;
	}

	EnableWindow( hList, bEnableStuff );
	EnableWindow( GetDlgItem( hwndDlg, IDC_VWATCH_ADD_DIRECTORY ), bEnableStuff );
	EnableWindow( GetDlgItem( hwndDlg, IDC_VWATCH_REMOVE_DIRECTORY ), bEnableStuff );
}


void OnAddDirectory( HWND hwndDlg )
{
	while ( 1 )
	{
		CSimpleStringDlg dlg;
		if ( dlg.Show( hwndDlg, "Enter the directory path", "" ) == IDCANCEL )
			break;

		CUtlString sDir = dlg.m_sValue;
		if ( _access( sDir.String(), 0 ) == 0 )
		{
			StartWatchingDirStatus_t nStatus = g_VWatchClient.StartWatchingDir( sDir.String() );
			if ( nStatus == STARTWATCHINGDIR_STARTED )
			{
				UpdateDirectoriesList( hwndDlg );
			}
			else if ( nStatus == STARTWATCHINGDIR_ALREADYWATCHING )
			{
				MessageBox( hwndDlg, "Already watching that directory.", "Warning", MB_OK );
			}
			else
			{
				MessageBox( hwndDlg, "Error adding the directory.", "Warning", MB_OK );
			}

			return;
		}
		else
		{
			CUtlString sMsg = sDir + " does not exist.";
			MessageBox( hwndDlg, sMsg.String(), "Warning", MB_OK );
		}
	}
}


void OnRemoveDirectory( HWND hwndDlg )
{
	// Get the selected directory.
	HWND hList = GetDlgItem( hwndDlg, IDC_VWATCH_LIST );
	if ( !hList )
		return;

	LRESULT nSel = SendMessage( hList, LB_GETCURSEL, 0, 0 );
	if ( nSel != LB_ERR )
	{
		char str[2048];
		if ( SendMessage( hList, LB_GETTEXT, nSel, (LPARAM)str ) != LB_ERR )
		{
			if ( g_VWatchClient.StopWatchingDir( str ) )
			{
				UpdateDirectoriesList( hwndDlg );
			}
			else
			{
				MessageBoxA( hwndDlg, "Error attempting to remove the specified directory.", "Error", MB_OK );
				UpdateDirectoriesList( hwndDlg );
			}
		}
	}
}


void OnRestart( HWND hwndDlg )
{
	ClearStatsWindow( hwndDlg );

	if ( !g_VWatchClient.SendRestartSignal() )
	{
		MessageBoxA( hwndDlg, "Error sending the restart signal.", "Error", MB_OK );
		return;
	}

	ThreadSleep( 500 );
	UpdateStats( hwndDlg );
	UpdateDirectoriesList( hwndDlg );
}


void CenterDialogOnScreen( HWND hWnd )
{
	HWND hDesktop = GetDesktopWindow();
	RECT rcDesktop;
	GetWindowRect( hDesktop, &rcDesktop );

	RECT rcDialog;
	GetWindowRect( hWnd, &rcDialog );

	int left = ( (rcDesktop.right - rcDesktop.left) - (rcDialog.right - rcDialog.left) ) / 2;
	int top = ( (rcDesktop.bottom - rcDesktop.top) - (rcDialog.bottom - rcDialog.top) ) / 2;

	SetWindowPos( hWnd, NULL, left, top, 0, 0, SWP_NOSIZE | SWP_NOZORDER );
}


int CALLBACK VWatchDlgProc(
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
			CenterDialogOnScreen( hwndDlg );
			if ( g_VWatchClient.Connect( 300 ) )
			{
				// Write stats.
				UpdateStats( hwndDlg );
				SetTimer( hwndDlg, 0, 500, NULL );	// Update stats periodically.
				UpdateDirectoriesList( hwndDlg );
			}
			else
			{
				WriteToStatsWindow( hwndDlg, "Unable to connect to vwatch." );
			}
		}
		break;

		case WM_TIMER:
		{
			UpdateStats( hwndDlg );
		}
		break;

		case WM_COMMAND:
		{
			switch( wParam )
			{
				case IDC_VWATCH_ADD_DIRECTORY:
				{
					OnAddDirectory( hwndDlg );
				}
				break;

				case IDC_VWATCH_REMOVE_DIRECTORY:
				{
					OnRemoveDirectory( hwndDlg );
				}
				break;

				case IDC_VWATCH_REFRESH:
				{
					UpdateDirectoriesList( hwndDlg );
				}
				break;

				case IDC_VWATCH_RESTART:
				{
					OnRestart( hwndDlg );
				}
				break;

				case IDOK:
				case IDCANCEL:
				{
					EndDialog( hwndDlg, 0 );
				}
				break;
			}
		}
		break;
	}

	return FALSE;
}




