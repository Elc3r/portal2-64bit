//========= Copyright © 1996-2002, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================

#ifndef TF_ARENATEAMMENU_H
#define TF_ARENATEAMMENU_H
#ifdef _WIN32
#pragma once
#endif

#include "tf_controls.h"
#include <teammenu.h>
#include "tf_teammenu.h"


//-----------------------------------------------------------------------------
// Purpose: Displays the team menu
//-----------------------------------------------------------------------------
class CTFArenaTeamMenu : public CTeamMenu
{
private:
	DECLARE_CLASS_SIMPLE( CTFArenaTeamMenu, CTeamMenu );
		
public:
	CTFArenaTeamMenu( IViewPort *pViewPort );
	~CTFArenaTeamMenu();

	void Update();
	void ShowPanel( bool bShow );
	virtual bool WantsBackgroundBlurred( void ) { return false; }

#ifdef _GAMECONSOLE
	CON_COMMAND_MEMBER_F( CTFTeamMenu, "join_team", Join_Team, "Send a jointeam command", 0 );
#endif

protected:
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);
	virtual void OnKeyCodePressed( vgui::KeyCode code );

	// command callbacks
	virtual void OnCommand( const char *command );

	virtual void LoadMapPage( const char *mapName );

	virtual void OnTick( void );

	virtual const char *GetName( void ) { return PANEL_ARENA_TEAM; }

private:
	
	CTFTeamButton	*m_pAutoTeamButton;
	CTFTeamButton	*m_pSpecTeamButton;
	CTFLabel		*m_pSpecLabel;

#ifdef _GAMECONSOLE
	CTFFooter		*m_pFooter;
#else
	CTFButton		*m_pCancelButton;
#endif

	bool m_bRedDisabled;
	bool m_bBlueDisabled;


private:
	enum { NUM_TEAMS = 3 };

	ButtonCode_t m_iTeamMenuKey;
};

#endif // TF_ARENATEAMMENU_H
