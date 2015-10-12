//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef ITEM_MODEL_PANEL_H
#define ITEM_MODEL_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/Panel.h>
#include <vgui_controls/Frame.h>
#include "basemodel_panel.h"
#include "basemodelpanel.h"

#define ITEM_MODEL_IMAGE_CACHE_SIZE		3

class CScriptCreatedItem;
class CItemModelPanel;

class CEmbeddedItemModelPanel : public CBaseModelPanel
{
	DECLARE_CLASS_SIMPLE( CEmbeddedItemModelPanel, CBaseModelPanel );

public:
	CEmbeddedItemModelPanel( vgui::Panel *pParent, const char *pName );

	virtual void	Paint( void );
	void			SetOuterPanel( CItemModelPanel *pOuter ) { m_pOuterPanel = pOuter; }

private:
	CItemModelPanel		*m_pOuterPanel;

	CPanelAnimationVar( bool, m_bUseItemRenderTarget, "use_item_rendertarget", "1" );
};

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CItemModelPanel : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CItemModelPanel, vgui::EditablePanel );
public:
	CItemModelPanel( vgui::Panel *parent, const char *name );

	virtual void	ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void	PerformLayout( void );
	virtual void	OnSizeChanged( int newWide, int newTall );

	void	ResizeLabels( void );
	void	SetItem( CScriptCreatedItem *pItem );
	bool	HasItem( void );
	CScriptCreatedItem *GetItem( void ) { return m_ItemData; }

	vgui::Label	*GetNameLabel( void ) { return m_pItemNameLabel; }

private:
	void	UpdatePanels( void );

private:
	CEmbeddedItemModelPanel	*m_pModelPanel;
	vgui::Label			*m_pItemNameLabel;
	vgui::Label			*m_pItemAttribLabel;
	CScriptCreatedItem	*m_ItemData;
	vgui::HFont			m_pFontNameSmall;
	vgui::HFont			m_pFontNameLarge;
	vgui::HFont			m_pFontAttribSmall;
	vgui::HFont			m_pFontAttribLarge;

	CPanelAnimationVarAliasType( int, m_iModelXPos, "model_xpos", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iModelYPos, "model_ypos", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iModelWide, "model_wide", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iModelTall, "model_tall", "0", "proportional_int" );

	CPanelAnimationVar( bool, m_bTextCenter, "text_center", "0" );
	CPanelAnimationVar( bool, m_bNameOnly, "name_only", "0" );
	CPanelAnimationVarAliasType( int, m_iTextXPos, "text_xpos", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iTextYPos, "text_ypos", "0", "proportional_int" );
	CPanelAnimationVarAliasType( int, m_iTextWide, "text_wide", "0", "proportional_int" );
};

#endif // ITEM_MODEL_PANEL_H
