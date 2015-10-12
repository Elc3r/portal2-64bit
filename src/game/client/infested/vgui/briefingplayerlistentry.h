#ifndef _INCLUDED_BRIEFING_PLAYER_LIST_ENTRY_H
#define _INCLUDED_BRIEFING_PLAYER_LIST_ENTRY_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/EditablePanel.h>
#include "asw_marine_profile.h"

namespace vgui
{
	class Label;
	class ImagePanel;
};
class ClassIcon;
class CASW_Marine_Resource;
class CASW_Portrait_Model_Panel;

class BriefingPlayerListEntry : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( BriefingPlayerListEntry, vgui::EditablePanel );
public:
	BriefingPlayerListEntry( vgui::Panel *parent, const char *name );
	virtual ~BriefingPlayerListEntry();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout();
	virtual void OnThink();

	void SetPlayerSlot( int iSlot ) { m_iPlayerSlot = iSlot; }

private:
	void UpdateCheck( C_ASW_Marine_Resource *pMR );

	int m_iPlayerSlot;

	ASW_Marine_Class m_MarineClass;

	vgui::Label *m_pClassLabel;
	vgui::Label *m_pPlayerLabel;
	vgui::Label *m_pRankLabel;
	vgui::Label *m_pMoneyLabel;
	CASW_Portrait_Model_Panel *m_pFaceModelPanel;
	ClassIcon *m_pClassIcon;
	vgui::ImagePanel* m_pPlusImage;
	vgui::ImagePanel *m_pCheckImage;
};

#endif //_INCLUDED_BRIEFING_PLAYER_LIST_ENTRY_H