//========= Copyright © 1996-2007, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef TF_HUD_ESCORT_H
#define TF_HUD_ESCORT_H
#ifdef _WIN32
#pragma once
#endif

#include <vgui_controls/EditablePanel.h>
#include <vgui_controls/ImagePanel.h>
#include "tf_controls.h"
#include "GameEventListener.h"
#include "c_tf_objective_resource.h"
#include "IconPanel.h"
#include "hud_controlpointicons.h"

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CEscortStatusTeardrop : public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CEscortStatusTeardrop, vgui::EditablePanel );
public:
	CEscortStatusTeardrop(Panel *parent);

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual bool IsVisible( void );

	void SetupForPoint( int iCPIndex );
	void UpdateBarText( int iCPIndex );

private:
	vgui::Label					*m_pBarText;
	CIconPanel					*m_pTeardrop;
	CIconPanel					*m_pBlocked;
	vgui::ImagePanel			*m_pCapping;
	int							m_iOrgHeight;
	int							m_iMidGroupIndex;
};

class CSimpleControlPoint : public vgui::ImagePanel
{
	DECLARE_CLASS_SIMPLE( CSimpleControlPoint, vgui::ImagePanel );
public:

	CSimpleControlPoint(Panel *parent, const char *name, int index) : vgui::ImagePanel( parent, name )
	{
		SetShouldScaleImage( true );
		m_iCPIndex = index;
		m_bHome = false;
	}

	virtual bool IsVisible( void )
	{
		if ( IsInFreezeCam() == true )
			return false;

		return BaseClass::IsVisible();
	}

	void SetCPIndex( int index )
	{
		m_iCPIndex = index;
	}

	void UpdateImage( void )
	{
		int iOwner = ObjectiveResource()->GetOwningTeam( m_iCPIndex );

		const char *szMatName = "";
		switch ( iOwner )
		{
		case TF_TEAM_BLUE:
			if ( m_bHome )
			{
				szMatName = "hud/cart_home_blue";
			}
			else
			{
				szMatName = "hud/cart_point_blue";
			}
			break;
		case TF_TEAM_RED:
			if ( m_bHome )
			{
				szMatName = "hud/cart_home_red";
			}
			else
			{
				szMatName = "hud/cart_point_red";
			}
			break;

		default:
			break;
		}

		SetImage( VarArgs("..\\%s", szMatName ) );
	}

	int	GetCapIndex( void ) { return m_iCPIndex; }
	void SetAsHome( void ) { m_bHome = true; }

private:
	int					m_iCPIndex;
	bool				m_bHome;
};

//-----------------------------------------------------------------------------
// Purpose:  
//-----------------------------------------------------------------------------
class CTFHudEscort : public vgui::EditablePanel, public CGameEventListener
{
	DECLARE_CLASS_SIMPLE( CTFHudEscort, vgui::EditablePanel );

public:

	CTFHudEscort( vgui::Panel *parent, const char *name );
	~CTFHudEscort();

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual bool IsVisible( void );
	virtual void Reset();
	void OnTick();

	void UpdateCPImages( void );
	void UpdateStatusTeardropFor( int iIndex );

public: // CGameEventListener:
	virtual void FireGameEvent( IGameEvent *event );

private:
	int m_iSpeedLevel;	// how fast is the escorted object moving
	float m_flProgress;	// left to right progress percent
	CInterpolatedVar<float> m_flProgressHistory;

	vgui::EditablePanel *m_pEscortItemPanel;

	CUtlVector<CSimpleControlPoint *>		m_Icons;
	bool m_bHaveValidPointPositions;

	vgui::ImagePanel *m_pSpeedBackwards;

	vgui::ImagePanel *m_pCapPlayerImage;
	CTFLabel	     *m_pCapNumPlayers;
	vgui::ImagePanel *m_pBlocked;

	vgui::ImagePanel *m_pCPTemplate;

	vgui::ImagePanel *m_pLevelBar;

	CEscortStatusTeardrop *m_pStatus;
	int m_iCurrentCP;

	CControlPointIconSwoop *m_pHilightSwoop;	
	bool m_bShowSwoop;

	float m_flRecedeTime;
};

#endif	// TF_HUD_ESCORT_H
