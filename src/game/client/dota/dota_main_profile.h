#ifndef DOTA_MAIN_PROFILE_H
#define DOTA_MAIN_PROFILE_H
#ifdef _WIN32
#pragma once
#endif

#include "hud.h"
#include "hudelement.h"
#include "dota_model_panel.h"
#include "vgui_avatarimage.h"

class CDOTAProfilePanel : public vgui::EditablePanel
{
public:
	DECLARE_CLASS_SIMPLE( CDOTAProfilePanel, vgui::EditablePanel );

	CDOTAProfilePanel();

	void ApplySchemeSettings( vgui::IScheme *pScheme );
	void UpdateModel( void );

	CDOTA_Model_Panel *m_pModel;
	CAvatarImagePanel* m_pAvatarImagePanel;
};


#endif //DOTA_MAIN_PROFILE_H