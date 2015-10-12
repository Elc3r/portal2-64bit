#include "cbase.h"

#include "c_asw_objective_dummy.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


IMPLEMENT_CLIENTCLASS_DT( C_ASW_Objective_Dummy, DT_ASW_Objective_Dummy, CASW_Objective_Dummy )
	RecvPropEHandle( RECVINFO(m_hMaster) ),
END_RECV_TABLE()


C_ASW_Objective_Dummy::C_ASW_Objective_Dummy()
{
}

