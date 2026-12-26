//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $Workfile:     $
// $Date:         $
// $NoKeywords: $
//=============================================================================//
#include "server_pch.h"
#include "server.h"
#include "master.h"
#include "proto_oob.h"
#include "sv_main.h" // SV_GetFakeClientCount()
#include "tier0/icommandline.h"
#include "findsteamservers.h"
#include "filesystem_engine.h"
#include "sv_steamauth.h"
#include "hltvserver.h"
#include "sv_master_legacy.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


bool g_bEnableMasterServerUpdater = true;


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void Heartbeat_f()
{
	if ( g_nForkID != FORK_ID_PARENT_PROCESS )								// if we are the process parent, we won't advertise ourself to steam / xlsp
	{

		if ( IsUsingMasterLegacyMode() )
		{
			g_pMaster->Heartbeat_Legacy_f();
			return;
		}

		// Steamworks schedules heartbeats automatically when advertising.
		Steam3Server().SendUpdatedServerDetails();
	}
}


static ConCommand heartbeat( "heartbeat", Heartbeat_f, "Force heartbeat of master servers", 0 );

