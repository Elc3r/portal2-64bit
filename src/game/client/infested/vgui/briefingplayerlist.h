#ifndef _INCLUDED_BRIEFING_PLAYER_LIST_H
#define _INCLUDED_BRIEFING_PLAYER_LIST_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/EditablePanel.h>
#include "asw_marine_profile.h"

class BriefingPlayerListEntry;

class BriefingPlayerList : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( BriefingPlayerList, vgui::EditablePanel );
public:
	BriefingPlayerList( vgui::Panel *parent, const char *name );
	virtual ~BriefingPlayerList();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout();
	virtual void OnThink();

	BriefingPlayerListEntry* m_pPlayerEntry[ NUM_MARINE_CLASSES ];
};

#endif //_INCLUDED_BRIEFING_PLAYER_LIST_H