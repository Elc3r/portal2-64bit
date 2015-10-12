//========== Copyright © Valve Corporation, All rights reserved. ========
#include "tier0/platform.h"
#include "tier0/vjobmanager.h"
#include "icommandline.h"

#ifdef _PS3
#include <cell/spurs/system_workload.h>
#endif

// Must be last header...
#include "tier0/memdbgon.h"

#ifdef _PS3

CellSpurs ALIGN128 g_spurs ALIGN128_POST;

#define CELL_VERIFY( ERROR ) do{ int nSpursError = ( ERROR ); if( nSpursError ) { fprintf( stderr, "Failed SPURS initializaztion, error %d: " #ERROR "\n", nSpursError ); } } while( 0 )

void VjobManager_Init()
{
	if ( CommandLine()->CheckParm( "-spursDisable" ) )
		return;

	CellSpursAttribute attr;
	// take all SPUs; use high priority
	CELL_VERIFY( cellSpursAttributeInitialize( &attr, 6, 100,100, false ) );
	
	// enable
	uint8_t nSystemWorkloadPriority[8] = {
		0, 15, 15, 15, 15, 1, 0, 0 // The system workload uses the 6th SPU, but can use others, too, except SPU(s) designated realtime (critical)
	};
	bool nSystemWorkloadPreemptHint[8] = {
		false, true, true, true, true, true, false, false
	};
	CELL_VERIFY( cellSpursAttributeEnableSystemWorkload(
		&attr,
		nSystemWorkloadPriority,
		6, // Maximum number of SPUs used by the system workload
		nSystemWorkloadPreemptHint
		) );
		
	CELL_VERIFY( cellSpursInitializeWithAttribute( &g_spurs, &attr ) );
}
		

void VjobManager_Shutdown()
{
/*
	cellSpursFinalize( &g_spurs );
*/
}

void VjobManager_QueueJob( VjobDesc * pVjobDesc )
{
	;
}


#else

void VjobManager_Init()
{
}

void VjobManager_Shutdown()
{
}

void VjobManager_QueueJob( VjobDesc * pVjobDesc )
{
	;
}

#endif