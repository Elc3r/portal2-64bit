#include "cbase.h"
#include "c_asw_objective_escape.h"
#include "asw_vgui_countdown.h"
#include "iclientmode.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Objective_Escape, DT_ASW_Objective_Escape, CASW_Objective_Escape )
	RecvPropFloat		( RECVINFO( m_fCountdownFinishTime ) ),
END_RECV_TABLE()


C_ASW_Objective_Escape::C_ASW_Objective_Escape()
{
	m_bLaunchedPanel = false;

	memset( m_pCountdownPanel, 0, sizeof(m_pCountdownPanel) );
}

C_ASW_Objective_Escape::~C_ASW_Objective_Escape()
{
	for ( int i = 0 ; i < MAX_SPLITSCREEN_CLIENTS ; ++i )
	{
		if ( m_pCountdownPanel[i] != NULL )
		{
			m_pCountdownPanel[i]->MarkForDeletion();
			m_pCountdownPanel[i] = NULL;
		}
	}
}

void C_ASW_Objective_Escape::OnDataChanged( DataUpdateType_t updateType ) RESTRICT
{
	BaseClass::OnDataChanged(updateType);

	if (m_fCountdownFinishTime >= 0 && !m_bLaunchedPanel)
	{
		// create panel to show countdown timer
		m_bLaunchedPanel = true;

		FOR_EACH_VALID_SPLITSCREEN_PLAYER( hh )
		{
			ACTIVE_SPLITSCREEN_PLAYER_GUARD( hh );
			Assert(m_pCountdownPanel[hh] == NULL);

			m_pCountdownPanel[hh] = new CASW_VGUI_Countdown_Panel( GetClientMode()->GetViewport(), "NukeCountdownPanel", this );		
			vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
			m_pCountdownPanel[hh]->SetScheme(scheme);			
			m_pCountdownPanel[hh]->SetVisible(true);
		}
	}
	else if (m_fCountdownFinishTime < 0 && m_bLaunchedPanel)
	{
		for ( int i = 0 ; i < MAX_SPLITSCREEN_CLIENTS ; ++i )
		{
			if ( m_pCountdownPanel[i] != NULL )
			{
				m_pCountdownPanel[i]->MarkForDeletion();
				m_pCountdownPanel[i] = NULL;
			}
		}

		m_bLaunchedPanel = false;
	}
}