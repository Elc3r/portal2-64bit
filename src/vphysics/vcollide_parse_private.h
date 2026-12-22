//========= Copyright Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//

#ifndef VCOLLIDE_PARSE_PRIVATE_H
#define VCOLLIDE_PARSE_PRIVATE_H
#ifdef _WIN32
#pragma once
#endif

#include "vcollide_parse.h"

#define MAX_KEYVALUE	1024

class IVPhysicsKeyParser;
class CPackedPhysicsDescription;

const char			*ParseKeyvalue( const char *pBuffer, char (&key)[MAX_KEYVALUE], char (&value)[MAX_KEYVALUE] );
IVPhysicsKeyParser	*CreateVPhysicsKeyParser( const char *pKeyData, bool isPacked = false );
void				DestroyVPhysicsKeyParser( IVPhysicsKeyParser * );
char				*PackVCollideText( const char *pTextIn, int sizeIn, int *pSizeOut );

#endif // VCOLLIDE_PARSE_PRIVATE_H
