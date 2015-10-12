#ifndef _INCLUDED_C_ASW_OBJECTIVE_DUMMY_H
#define _INCLUDED_C_ASW_OBJECTIVE_DUMMY_H


#include "c_asw_objective.h"


class C_ASW_Objective_Dummy : public C_ASW_Objective
{
public:
	DECLARE_CLASS( C_ASW_Objective_Dummy, C_ASW_Objective );
	DECLARE_CLIENTCLASS();

	C_ASW_Objective_Dummy();

	C_ASW_Objective *GetMaster( void ) { return m_hMaster; }

private:
	C_ASW_Objective_Dummy( const C_ASW_Objective_Dummy & ); // not defined, not accessible

public:
	CNetworkHandle( C_ASW_Objective, m_hMaster );

};

#endif // _INCLUDED_C_ASW_OBJECTIVE_DUMMY_H