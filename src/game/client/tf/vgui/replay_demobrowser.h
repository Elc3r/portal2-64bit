//========= Copyright (c) 1996-2009, Valve Corporation, All rights reserved. ============//
//
//=======================================================================================//

#ifndef REPLAYDEMOBROWSERDIALOG_H
#define REPLAYDEMOBROWSERDIALOG_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/PropertyDialog.h>

class CDownloadReplayDemosPage;
class CReplayEditorPage;

//-----------------------------------------------------------------------------
// Purpose: dialog for launching a listenserver
//-----------------------------------------------------------------------------
class CReplayDemoBrowserDialog : public vgui::PropertyDialog
{
	DECLARE_CLASS_SIMPLE( CReplayDemoBrowserDialog,  vgui::PropertyDialog );

public:
	CReplayDemoBrowserDialog(vgui::Panel *parent);
	~CReplayDemoBrowserDialog();

protected:
	virtual bool OnOK(bool applyOnly);

private:
	CDownloadReplayDemosPage *m_pDownloadDemosPage;
	CReplayEditorPage *m_pEditorPage;
};


#endif // REPLAYDEMOBROWSERDIALOG_H
