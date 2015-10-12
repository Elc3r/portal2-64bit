//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Misc string helpers
//
//=============================================================================

#include "stdafx.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace GCSDK
{

CThreadMutex g_mutexTempTextBuffer;
CUtlVector<char *> g_vecTempTextBuffer;
bool g_bTextBuffersFreed = false;

//-----------------------------------------------------------------------------
// Purpose: Returns an pointer to a short-lived text buffer to be used
//			for temporary rendering.  This will cycle through a short set of
//			buffers, so that you can use several in a single printf.
//-----------------------------------------------------------------------------
const int k_crgchTempTextBuffer = 5;		// How many buffers to cycle through
char *GetPchTempTextBuffer()
{
	static CTHREADLOCAL( intp ) s_irgchBuffer; // this may be some random number
	static CTHREADLOCALPTR( char ) s_rgtlsBuffers[k_crgchTempTextBuffer];

	// Increment the buffer index - do this NOW because it may not have been initialized at all
	s_irgchBuffer = ( GETLOCAL( s_irgchBuffer ) + 1 ) % k_crgchTempTextBuffer;

	int iBuf = GETLOCAL( s_irgchBuffer );

	if ( !s_rgtlsBuffers[iBuf] )
	{
		AUTO_LOCK( g_mutexTempTextBuffer );
		if ( g_bTextBuffersFreed )
		{
			Error( "GetPchTempTextBuffer() called after UninitTempTextBuffers()" );
		}
		s_rgtlsBuffers[iBuf] = reinterpret_cast<char *>( PvAlloc( k_nKiloByte ) );
		g_vecTempTextBuffer.AddToTail( s_rgtlsBuffers[iBuf] );
	}

	// Return the appropriate buffer
	return s_rgtlsBuffers[iBuf];
}


//-----------------------------------------------------------------------------
// Purpose: Returns the size of a buffer allocated by GetPchTempTextBuffer
// Output : Size of the buffer
//-----------------------------------------------------------------------------
size_t GetCchTempTextBuffer()
{
	return k_nKiloByte;
}


//-----------------------------------------------------------------------------
// Purpose: Claims all the memory held by the temp text buffers
//-----------------------------------------------------------------------------
#ifdef DBGFLAG_VALIDATE
void ValidateTempTextBuffers( CValidator & validator )
{
	AUTO_LOCK( g_mutexTempTextBuffer );
	FOR_EACH_VEC( g_vecTempTextBuffer, i )
	{
		validator.ClaimMemory( g_vecTempTextBuffer[i] );
	}
	ValidateObj( g_vecTempTextBuffer );
}
#endif

//-----------------------------------------------------------------------------
// Purpose: Frees all memory for temp text buffers
//-----------------------------------------------------------------------------
void UninitTempTextBuffers( )
{
	AUTO_LOCK( g_mutexTempTextBuffer );
	g_bTextBuffersFreed = true;
	FOR_EACH_VEC( g_vecTempTextBuffer, i )
	{
		FreePv( g_vecTempTextBuffer[i] );
	}
	g_vecTempTextBuffer.Purge();
}

} // namespace GCSDK
