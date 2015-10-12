//========= Copyright © 1996-2006, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef CHARACTER_INFO_PANEL_H
#define CHARACTER_INFO_PANEL_H
#ifdef _WIN32
#pragma once
#endif

#include "vgui_controls/PropertyDialog.h"
#include "tf_shareddefs.h"
#include "gameeventlistener.h"

class CCharInfoLoadoutSubPanel;

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CCharacterInfoPanel : public vgui::PropertyDialog, public CGameEventListener
{
	DECLARE_CLASS_SIMPLE( CCharacterInfoPanel, vgui::PropertyDialog );
public:
	CCharacterInfoPanel( Panel *parent );
	virtual ~CCharacterInfoPanel();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void PerformLayout( void );
	virtual void OnCommand( const char *command );
	virtual void ShowPanel( bool bShow );
	virtual void OnKeyCodeTyped(vgui::KeyCode code);

	void		 OpenLoadoutToClass( int iClassIndex );

	void		 FireGameEvent( IGameEvent *event );

	MESSAGE_FUNC_PARAMS( OnClassUnselected, "ClassUnselected", data );

private:
	CCharInfoLoadoutSubPanel	*m_pLoadoutPanel;
};

CCharacterInfoPanel *OpenCharInfoPanel( void );
CCharacterInfoPanel *GetCharInfoPanel( void );

#endif // CHARACTER_INFO_PANEL_H
