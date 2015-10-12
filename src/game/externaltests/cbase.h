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
#include "tier1/KeyValues.h"

#include <const.h>

#include "string_t.h"

#include "gcsdk/gcsdk.h"
#include "gcsdk/gclogger.h"

#include "iexternaltest.h"
#include "testdirectory.h"
#include "testgcutils.h"

#endif // CBASE_H
