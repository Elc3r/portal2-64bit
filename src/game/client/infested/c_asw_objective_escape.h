#ifndef _INCLUDED_C_ASW_OBJECTIVE_ESCAPE_H
#define _INCLUDED_C_ASW_OBJECTIVE_ESCAPE_H

#include "c_asw_objective.h"
#include "asw_vgui_countdown.h"

class C_ASW_Objective_Escape : public C_ASW_Objective_WithCountdownPanel
{
public:
	DECLARE_CLASS( C_ASW_Objective_Escape, C_ASW_Objective );
	DECLARE_CLIENTCLASS();

					C_ASW_Objective_Escape();
	virtual			~C_ASW_Objective_Escape();

	virtual void OnDataChanged( DataUpdateType_t updateType );
	virtual float GetCountdownFinishTime() { return m_fCountdownFinishTime;  }

	bool m_bLaunchedPanel;
	CASW_VGUI_Countdown_Panel* m_pCountdownPanel[MAX_SPLITSCREEN_CLIENTS];
	CNetworkVar(float, m_fCountdownFinishTime);

private:
	C_ASW_Objective_Escape( const C_ASW_Objective_Escape & ); // not defined, not accessible
};


#endif // _INCLUDED_C_ASW_OBJECTIVE_ESCAPE_H