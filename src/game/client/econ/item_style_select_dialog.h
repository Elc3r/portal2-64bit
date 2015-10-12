//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef ITEM_STYLE_SELECT_DIALOG_H
#define ITEM_STYLE_SELECT_DIALOG_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/editablepanel.h"
#include "vgui_controls/combobox.h"
#include "econ_controls.h"
#include "item_pickup_panel.h"
#include "vgui_controls/scrollableeditablepanel.h"
#include "gameeventlistener.h"

//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
class CStyleSelectDialog : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CStyleSelectDialog, vgui::EditablePanel );

public:
	CStyleSelectDialog( vgui::Panel *pParent );

	virtual void	ApplySchemeSettings( vgui::IScheme *scheme );
	virtual void	PerformLayout();
	virtual void	OnCommand( const char *command );
	void			Show();

	virtual const char* GetResFile();

	virtual void	Apply( void ) { return; }

	MESSAGE_FUNC_PARAMS( OnTextChanged, "TextChanged", data );

private:
	CItemModelPanel			*m_pPaintModelPanel;
	vgui::ComboBox			*m_pStylesComboBox;
};

#endif // ITEM_STYLE_SELECT_DIALOG_H
