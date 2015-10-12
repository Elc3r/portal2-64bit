#ifndef _INCLUDED_ASW_HUD_MONEY
#define _INCLUDED_ASW_HUD_MONEY
#ifdef _WIN32
#pragma once
#endif

#include "asw_hudelement.h"
#include "vgui_BasePanel.h"
#include <vgui_controls/Panel.h>
#include <vgui_controls/EditablePanel.h>
#include "c_asw_marine.h"

using namespace vgui;

class CASWHudMoney : public CASW_HudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CASWHudMoney, vgui::EditablePanel );

public:
	CASWHudMoney( const char *pElementName );
	virtual void Init( void );
	virtual void VidInit( void );
	virtual void Reset( void );
	virtual void OnThink();
	virtual bool ShouldDraw();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	vgui::Label *m_pMoneyLabel;
	vgui::Label *m_pMoneyBonusLabel;
	vgui::Label *m_pIncrementLabel;

	vgui::HFont m_fontLargeFloatingText;

	C_ASW_Marine *m_pPrevMarine;
	int m_iMoneyCounter;
	int m_iPrevMoney;
	int m_iLastFloatingNumberX;

	float m_fDelayTillNextPing;

	float m_fDelayTillMoneyDraining;
	bool m_bMoneyDraining;
	float m_fMoneyDrainEndTime;

private:

	void CountUp( float flGoal, bool bPitchUp = false );
};	

#endif // _INCLUDED_ASW_HUD_MONEY