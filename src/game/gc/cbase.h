//========= Copyright ©, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef CBASE_H
#define CBASE_H
#ifdef _WIN32
#pragma once
#endif

struct studiohdr_t;

#include <stdio.h>
#include <stdlib.h>

#include "tier0/platform.h"
#include "tier0/dbg.h"

#include "tier1/strtools.h"
#include "vstdlib/random.h"
#include "tier1/utlvector.h"
#include "tier1/convar.h"
#include "tier1/keyvalues.h"

#include <const.h>

#include "string_t.h"

#include "gcsdk/gcsdk.h"
#include "gcsdk/gclogger.h"
#include "gcsdk/http.h"
#include "gcsdk/sqlaccess/sqlaccess.h"
#include "gcsdk/sharedobjecttransaction.h"

#include "rtime.h"
#include "gcsdk/gc_convar.h"



// include the schema first so other headers can use it
#ifdef GC_TEST_DLL
#include "gctestschema.h"
#endif

#ifdef TF_GC_DLL
#include "tf_gcschema.h"
#endif

#ifdef PORTAL_GC_DLL
#include "portal_gcschema.h"
#endif

#ifdef PORTAL2_GC_DLL
#include "portal2_gcschema.h"
#endif

#ifdef CSTRIKE_GC_DLL
#include "cstrike_gcschema.h"
#endif

#ifdef DOTA_GC_DLL
#include "dota_gcschema.h"
#endif

#include "stats_schema.h"
#include "base_gcmessages.h"

#include "gcgamebase.h"
#include "econ/econ_gs_session.h"
#include "econ/econ_gc.h"

#ifdef GC_TEST_DLL
#include "gcmessages.h"
#endif

#ifdef DOTA_GC_DLL
#include "dota_gc.h"
#include "dota_gs_session.h"
#include "dota_user_session.h"
#include "dota_game_herodata.h"
#include "dota_shareddefs.h"
#endif

#ifdef INFESTED_DLL
#include "swarm_gcschema.h"
#include "swarm_gc.h"
#include "swarm_gs_session.h"
#include "swarm_user_session.h"
#endif

#ifdef TF_GC_DLL
#include "tf_gc.h"
#include "tf_gs_session.h"
#include "tf_user_session.h"
#endif


#ifdef PORTAL2_GC_DLL
#include "portal2_gc.h"
#include "portal2_gs_session.h"
#include "portal2_user_session.h"
#endif

#ifdef CSTRIKE_GC_DLL
#include "cstrike_gc.h"
#endif


// These need to included after the per-game schema
#ifdef GC_DLL
#include "econ/econ_manager.h"
#include "econ_item.h"
#include "econ_game_account.h"
#include "econ_game_account_client.h"
#include "econ/econ_sharedobjectcache.h"
#include "econ/econ_claimcode.h"
#include "econ/econ_gcmessages.h"
#endif


#endif // CBASE_H
