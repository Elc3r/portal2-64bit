#ifndef _INCLUDED_ASW_HUD_MONEY
#define _INCLUDED_ASW_HUD_MONEY
#ifdef _WIN32
#pragma once
#endif

#include "asw_hudelement.h"
#include "vgui_BasePanel.h"
#include <vgui_controls/Panel.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/EditablePanel.h>
#include "c_asw_marine.h"

using namespace vgui;

class CASWTargetInfo : public CASW_HudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CASWTargetInfo, vgui::EditablePanel );

public:
	CASWTargetInfo( const char *pElementName );
	virtual void OnThink();
	virtual bool ShouldDraw();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	vgui::ImagePanel *m_pTargetImage;
	vgui::Label *m_pTargetNameLabel;
	vgui::Panel *m_pHealthBG;
	vgui::Panel *m_pHealth;
	vgui::Label *m_pTargetLevelLabel;
	vgui::Label *m_pTargetDescriptionLabel;

	EHANDLE m_hTarget;

	float m_flTargetFadeTime;
	float m_flHealth;
};	

#endif // _INCLUDED_ASW_HUD_MONEY