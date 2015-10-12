//============ Copyright Valve Corporation, All rights reserved. ==============//
//
// Purpose: 
//
//=============================================================================//
#include "cbase.h"
#include "dota_gc.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//=============================================================================
//
// Job - Simple reply to check the gc client is connected to the GC okay
//
class CGCJobStatus : public CGCDOTAJob
{
public:

	CGCJobStatus( CGCDOTA *pGC ) : CGCDOTAJob( pGC )	{}
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

GC_REG_JOB( CGCDOTA, CGCJobStatus, "CGCJobStatus", k_EMsgGCStatus, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : *pNetPacket - 
// Output : Returns true on success, false on failure
//-----------------------------------------------------------------------------
bool CGCJobStatus::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	// Get the GC message from the packet.
	CGCMsg<MsgGCStatus_t> msg( pNetPacket );

	// Send the response.
	GCSDK::CGCMsg<MsgGCGeneralResponse_t> msgResponse( k_EMsgGCGeneralResponse );
	msgResponse.Body().m_nResponse = k_EGCMsgResponseOK;

	GGCDOTA()->BReplyToMessage( msgResponse, msg );

	// Return success or failure.
	return true;
}
