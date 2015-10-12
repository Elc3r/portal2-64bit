//========= Copyright (c) 1996-2009, Valve Corporation, All rights reserved. ============//
//
//=======================================================================================//

#include "cbase.h"

#if defined( REPLAY_ENABLED )
#include <stdio.h>

using namespace vgui;
#include "replay_demobrowser.h"
#include "FileSystem.h"
#include "engine/ireplayhistorymanager.h"
#include "vgui_controls/PropertyPage.h"
#include "vgui_controls/ListPanel.h"
#include "vgui_controls/Label.h"
#include "vgui/ILocalize.h"
#include "vgui/IVGui.h"
#include "vstdlib/jobthread.h"
#include "toolframework_client.h"
#include <KeyValues.h>

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

//-----------------------------------------------------------------------------

class CDownloadReplayDemosPage : public vgui::PropertyPage
{
	DECLARE_CLASS_SIMPLE( CDownloadReplayDemosPage, vgui::PropertyPage );

	inline void PrintTime( const DmeTime_t &time, char *pString, int nLength )
	{
		V_snprintf( pString, nLength, "%2i:%2i:%2i",
			(int)time.GetSeconds() / 3600,
			(int)time.GetSeconds() % 3600 / 60,
			(int)time.GetSeconds() % 60
		);
	}

	inline void GetDeletionTime( const CClientReplayHistoryEntryData *pEntry, char *pOut, int nBufSize )
	{
		time_t endtime = pEntry->m_nRecordTime + pEntry->m_nLifeSpan;
		
		time_t now = time( NULL );
		int delta = (int)difftime( endtime, now );
		if ( delta < 0 )
		{
			V_strncpy( pOut, "EXPIRED", nBufSize );
			return;
		}

		const int nSecondsInAnHour = 3600;
		const int nSecondsInADay = 86400;
		V_snprintf( pOut, nBufSize,
			"%02i:%02i:%02i",
			delta / nSecondsInADay,
			( delta % nSecondsInADay ) / nSecondsInAnHour,
			( ( delta % nSecondsInADay ) % nSecondsInAnHour ) / 60
		);
	}

public:
	CDownloadReplayDemosPage(vgui::Panel *parent, const char *name)
	:	PropertyPage( parent, name )
	{
		m_pDemoListPanel = new vgui::ListPanel(this, "Demo list");

		m_pDemoListPanel->AddColumnHeader( 0, "downloaded" , "#ReplayDemosDlg_Downloaded",  70 );
		m_pDemoListPanel->AddColumnHeader( 1, "deletion"   , "#ReplayDemosDlg_Deletion"  , 100 );
		m_pDemoListPanel->AddColumnHeader( 2, "filename"   , "#ReplayDemosDlg_Filename"  , 310 );//, ListPanel::COLUMN_RESIZEWITHWINDOW );
		m_pDemoListPanel->AddColumnHeader( 3, "map"        , "#ReplayDemosDlg_Map"       , 150 );
		m_pDemoListPanel->AddColumnHeader( 4, "server"     , "#ReplayDemosDlg_Server"    , 100 );
		m_pDemoListPanel->AddColumnHeader( 5, "record time", "#ReplayDemosDlg_RecordTime", 150 );
		m_pDemoListPanel->AddColumnHeader( 6, "length"     , "#ReplayDemosDlg_Length"    ,  45 );
		m_pDemoListPanel->AddColumnHeader( 7, "size"       , "#ReplayDemosDlg_Size"      ,  75 );
		m_pDemoListPanel->AddColumnHeader( 8, "rendered"   , "#ReplayDemosDlg_Rendered"  ,  60 );

		m_pDemoListPanel->SetEmptyListText( "#ReplayDemosDlg_NoDemos" );
		m_pDemoListPanel->SetSortColumn( 1 );	// sort by deletion time

		LoadControlSettings( "resource/ReplayDemosDlg.res" );

		AddEntries();

		ivgui()->AddTickSignal( GetVPanel(), 100 );
	}

	~CDownloadReplayDemosPage()
	{

	}

	void AddEntries()
	{
		// Clear the list
		m_pDemoListPanel->RemoveAll();

		// Load history
		extern IReplayHistoryManager *g_pReplayHistoryManager;		Assert( g_pReplayHistoryManager );
		char szDeletionTime[64], szRecordTime[64], szLength[64], szSize[64], szDownload[64], szMapName[64];

		for ( int i = 0; i < g_pReplayHistoryManager->GetNumEntries(); ++i )
		{
			const CClientReplayHistoryEntryData *pEntry = static_cast< const CClientReplayHistoryEntryData *>( g_pReplayHistoryManager ->GetEntryAtIndex( i ) );

			GetDeletionTime( pEntry, szDeletionTime, sizeof( szDeletionTime ) );

			// Print record time
			int64 nRecordTime64 = static_cast< int64 >( pEntry->m_nRecordTime );
			tm RecordTime;
			Plat_ConvertToLocalTime( nRecordTime64, &RecordTime );
			Plat_GetTimeString( &RecordTime, szRecordTime, sizeof( szRecordTime ) );

			// Demo length
			PrintTime( pEntry->m_DemoLength, szLength, sizeof( szLength ) );

			// Size
			V_snprintf( szSize, sizeof( szSize ), "%.2f", pEntry->m_nSize / 1048576.0f );

			// Transfer complete?
			if ( pEntry->m_bTransferComplete )
			{
				V_strncpy( szDownload, "100%", sizeof( szDownload ) );
			}
			else if ( pEntry->m_bTransferring )
			{
				V_snprintf( szDownload, sizeof( szDownload ), "%.2f%%", 100.0f * pEntry->m_nBytesTransferred / pEntry->m_nSize );
			}
			else
			{
				V_strncpy( szDownload, "0%", sizeof( szDownload ) );
			}

			// Map name
			V_StripExtension( pEntry->m_szMapName, szMapName, sizeof( szMapName ) );

			KeyValues *pItemData = new KeyValues("demo");

			pItemData->SetString( "downloaded", szDownload );
			pItemData->SetString( "deletion", szDeletionTime );
			pItemData->SetString( "filename", pEntry->m_szFilename );
			pItemData->SetString( "map", V_UnqualifiedFileName( szMapName ) );
			pItemData->SetString( "server", pEntry->m_szServerAddress );
			pItemData->SetString( "record time", szRecordTime );
			pItemData->SetString( "length", "?" );	// TODO
			pItemData->SetString( "size", szSize );
			pItemData->SetString( "rendered", "no" );	// TODO

			int iItemIndex = m_pDemoListPanel->AddItem( pItemData, 0, false, true );

			m_pDemoListPanel->GetItem( iItemIndex )->SetInt( "entryindex", iItemIndex );

			pItemData->deleteThis();
		}

		// Update entry count
		m_nLastEntryCount = g_pReplayHistoryManager->GetNumEntries();

		// TODO: Make sure we maintain any sorting that the user's done
		// TODO: Select previously selected item
	}

	MESSAGE_FUNC( OnTick, "Tick" )
	{
		if ( m_nLastEntryCount != g_pReplayHistoryManager->GetNumEntries() )
		{
			AddEntries();
		}

		extern IReplayHistoryManager *g_pReplayHistoryManager;		Assert( g_pReplayHistoryManager );
		char szDownload[64];
		for ( int i = 0; i < m_pDemoListPanel->GetItemCount(); ++i )
		{
			KeyValues *pItemData = m_pDemoListPanel->GetItem( i );		Assert( pItemData );

			int iLookupIndex = pItemData->GetInt( "entryindex" );	Assert( iLookupIndex >= 0 && iLookupIndex < g_pReplayHistoryManager->GetNumEntries() );
			const CClientReplayHistoryEntryData *pEntry = static_cast< const CClientReplayHistoryEntryData *>( g_pReplayHistoryManager ->GetEntryAtIndex( iLookupIndex ) );
			if ( !pEntry )
				continue;

			if ( pEntry->m_bTransferComplete )
			{
				V_strncpy( szDownload, "100%", sizeof( szDownload ) );
			}
			else if ( pEntry->m_bTransferring )
			{
				V_snprintf( szDownload, sizeof( szDownload ), "%.2f%%", 100.0f * pEntry->m_nBytesTransferred / pEntry->m_nSize );
			}
			else
			{
				V_strncpy( szDownload, "0%", sizeof( szDownload ) );
			}

			// Copy updated string
			pItemData->SetString( "downloaded", szDownload );

			// Compute how much time left before deletion if necessary
			if ( pEntry->m_bTransferComplete )
			{
				pItemData->SetString( "deletion", "" );
			}
			else
			{
				char szBuf[32];
				GetDeletionTime( pEntry, szBuf, sizeof( szBuf ) );
				pItemData->SetString( "deletion", szBuf );
			}
		}
	}

protected:
	virtual void OnApplyChanges()
	{
	}

private:
	vgui::ListPanel *m_pDemoListPanel;
	int m_nLastEntryCount;

	enum { DATA_STR_LENGTH = 64 };
	char m_szMapName[DATA_STR_LENGTH];
};

//-----------------------------------------------------------------------------

class CReplayEditorPage : public vgui::PropertyPage
{
	DECLARE_CLASS_SIMPLE( CReplayEditorPage, vgui::PropertyPage );

public:
	bool m_bFirstShow;

	CReplayEditorPage(vgui::Panel *parent, const char *name)
	:	PropertyPage( parent, name ),
		m_bFirstShow( true )
	{
//		LoadControlSettings( "resource/ReplayDemosDlg.res" );

		ivgui()->AddTickSignal( GetVPanel(), 100 );
	}

	~CReplayEditorPage()
	{
	}

	MESSAGE_FUNC( OnPageShow, "PageShow" )
	{
		engine->LoadFilmmaker();

		if ( m_bFirstShow )
		{
			// Notify tool that this dialog is active
			KeyValues *pMsg = new KeyValues( "replay_dlg" );
			pMsg->SetInt( "create", 1 );
//			pMsg->SetInt( "hDlg", GetParent()->ToHandle() );
			pMsg->SetInt( "hDlg", GetParent()->GetVPanel() );
			ToolFramework_PostToolMessage( HTOOLHANDLE_INVALID, pMsg );
			pMsg->deleteThis();
			m_bFirstShow = false;
		}
	}

	MESSAGE_FUNC( OnPageHide, "PageHide" )
	{
//		engine->UnloadFilmmaker();
	}

protected:
	virtual void OnApplyChanges()
	{
	}
};

//-----------------------------------------------------------------------------

CReplayDemoBrowserDialog::CReplayDemoBrowserDialog(vgui::Panel *parent) : PropertyDialog(parent, "CreateMultiplayerGameDialog")
{
	SetDeleteSelfOnClose(true);
	SetSize(1100, 690);
	
	SetTitle("#GameUI_ReplayDemoBrowser", true);
	SetOKButtonText("#GameUI_OK");

	m_pDownloadDemosPage = new CDownloadReplayDemosPage( this, "DownloadPage" );
	m_pEditorPage = new CReplayEditorPage( this, "EditorPage" );

	AddPage( m_pDownloadDemosPage, "#GameUI_ReplayDemoBrowser_Demos" );
	AddPage( m_pEditorPage, "#GameUI_ReplayDemoBrowser_Editor" );

	// NOTE: Can't notify SFM of this dialog here because tool is not loaded until editor page is shown
}

CReplayDemoBrowserDialog::~CReplayDemoBrowserDialog()
{
	// Notify tool that this dialog is shutting down
	KeyValues *pMsg = new KeyValues( "replay_dlg" );
	pMsg->SetInt( "create", 0 );
	ToolFramework_PostToolMessage( HTOOLHANDLE_INVALID, pMsg );
	pMsg->deleteThis();
}

bool CReplayDemoBrowserDialog::OnOK(bool applyOnly)
{
	// reset server enforced cvars
	g_pCVar->RevertFlaggedConVars( FCVAR_REPLICATED );	

	// Cheats were disabled; revert all cheat cvars to their default values.
	// This must be done heading into multiplayer games because people can play
	// demos etc and set cheat cvars with sv_cheats 0.
	g_pCVar->RevertFlaggedConVars( FCVAR_CHEAT );

	DevMsg( "FCVAR_CHEAT cvars reverted to defaults.\n" );

	BaseClass::OnOK(applyOnly);

	return true;
}

//-----------------------------------------------------------------------------

vgui::DHANDLE< vgui::Frame > g_hReplayDemoBrowser;

//-----------------------------------------------------------------------------

void OpenReplayBrowser( void )
{
	if ( !g_hReplayDemoBrowser )
	{
		g_hReplayDemoBrowser = new CReplayDemoBrowserDialog( NULL );
		g_hReplayDemoBrowser->SetPos( 200, 200 );
	}
	g_hReplayDemoBrowser->Activate();
}

//-----------------------------------------------------------------------------

void Replay_OpenBrowser( const CCommand &args )
{
	if ( g_pReplayHistoryManager )
	{
		OpenReplayBrowser();	
	}
}

ConCommand replay_openbrowser( "replay_openbrowser", Replay_OpenBrowser, "Open the Replay demo browser", FCVAR_NONE );

#endif