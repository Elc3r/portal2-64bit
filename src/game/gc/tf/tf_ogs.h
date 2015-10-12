//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Helpers for writing to OGS from dota GC code
//
//=============================================================================//

#ifndef DOTA_OGS_H
#define DOTA_OGS_H
#ifdef _WIN32
#pragma once
#endif

#include "generated_proto\matchmaker_messages.pb.h"

class OGSHelpers
{
public:
	static void LogMatchEvent( const CMatchEvent &event );
};

#endif // DOTA_OGS_H
