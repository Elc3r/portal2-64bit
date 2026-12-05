//========= Copyright (c) 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Native-width values carried by AI senses' opaque iterator handles.
#ifndef AI_SENSES_ITERATORS_H
#define AI_SENSES_ITERATORS_H

#include "tier0/platform.h"
#include <string.h>

namespace AISensesIterator
{
#pragma pack(push, 1)
struct SightState
{
	char array;
	short iNext;
	char SeenArray;
};
#pragma pack(pop)

inline uintp EncodeSight( const SightState &state )
{
	static_assert( sizeof(SightState) <= sizeof(uintp), "Sight state must fit its opaque handle" );
	uintp value = 0;
	memcpy( &value, &state, sizeof(state) );
	return value;
}

inline SightState DecodeSight( uintp value )
{
	SightState state;
	memcpy( &state, &value, sizeof(state) );
	return state;
}

inline uintp EncodeSound( int index )
{
	return (uintp)(intp)index;
}

inline int DecodeSound( uintp value )
{
	return (int)(intp)value;
}
}

#endif // AI_SENSES_ITERATORS_H
