//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef CHARINFO_LOADOUT_SUBPANEL_H
#define CHARINFO_LOADOUT_SUBPANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <game/client/iviewport.h>
#include "vgui_controls/PropertyPage.h"
#include <vgui_controls/Button.h>
#include "tf_controls.h"
#include "tf_shareddefs.h"
#include "item_pickup_panel.h"
#include "full_loadout_panel.h"

#define NUM_CLASSES_IN_LOADOUT_PANEL		(TF_LAST_NORMAL_CLASS-1)		// We don't allow unlockables for the civilian

class CImageButton : public vgui::Button
{
private:
	DECLARE_CLASS_SIMPLE( CImageButton, vgui::Button );

public:
	CImageButton( vgui::Panel *parent, const char *panelName );

	virtual void ApplySettings( KeyValues *inResourceData );
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnSizeChanged( int newWide, int newTall );

	void SetActiveImage( const char *imagename );
	void SetInactiveImage( const char *imagename );
	void SetActiveImage( vgui::IImage *image );
	void SetInactiveImage( vgui::IImage *image );

public:
	virtual void Paint();

private:
	vgui::IImage *m_pActiveImage;	
	char *m_pszActiveImageName;

	vgui::IImage *m_pInactiveImage;
	char *m_pszInactiveImageName;

	bool m_bScaleImage;
};

#define NUM_ITEM_PANELS_IN_LOADOUT		3


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CCharInfoLoadoutSubPanel : public vgui::PropertyPage
{
	DECLARE_CLASS_SIMPLE( CCharInfoLoadoutSubPanel, vgui::PropertyPage );
public:
	CCharInfoLoadoutSubPanel(Panel *parent);
	virtual ~CCharInfoLoadoutSubPanel();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void OnCommand( const char *command );
	virtual void PerformLayout( void );

	void		 SetClassIndex( int iClassIndex ) { Assert(iClassIndex >= TF_CLASS_UNDEFINED && iClassIndex < NUM_CLASSES_IN_LOADOUT_PANEL); m_iCurrentClassIndex = iClassIndex; UpdateModelPanels(); }
	void		 UpdateModelPanels( void );

	virtual void OnTick( void );
	void		 RecalculateTargetClassLayout( void );

	MESSAGE_FUNC( OnPageShow, "PageShow" );
	MESSAGE_FUNC( OnSelectionStarted, "SelectionStarted" );
	MESSAGE_FUNC( OnSelectionEnded, "SelectionEnded" );
	MESSAGE_FUNC( OnCancelSelection, "CancelSelection" );

private:
	CImageButton		*m_pClassButtons[NUM_CLASSES_IN_LOADOUT_PANEL+1];
	int					m_iClassLayout[NUM_CLASSES_IN_LOADOUT_PANEL+1][4];
	bool				m_bClassLayoutDirty;
	bool				m_bSnapClassLayout;
	int					m_iCurrentClassIndex;
	CFullLoadoutPanel	*m_pLoadoutPanel;
	vgui::Label			*m_pSelectLabel;
	vgui::Label			*m_pLoadoutChangesLabel;
	vgui::Label			*m_pNoSteamLabel;
	vgui::Label			*m_pClassLabel;
	vgui::Label			*m_pItemsLabel;
	int					m_iMouseXPos;
	int					m_iLabelSetToClass;
	int					m_iClassLabelYPos;
	int					m_iItemLabelYPos;
	Color				m_ItemColorNone;
	Color				m_ItemColor;

	CPanelAnimationVarAliasType( int, m_iSelectLabelY, "selectlabely_default", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iSelectLabelOnChangesY, "selectlabely_onchanges", "0", "proportional_int" );

	CPanelAnimationVarAliasType( int, m_iClassYPos,	"class_ypos", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iClassXDelta,  "class_xdelta", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iClassWideMin, "class_wide_min", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iClassWideMax, "class_wide_max", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iClassTallMin, "class_tall_min", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iClassTallMax, "class_tall_max", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iClassDistanceMin,	"class_distance_min", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iClassDistanceMax,	"class_distance_max", "0", "proportional_int" );
};

#endif // CHARINFO_LOADOUT_SUBPANEL_H
