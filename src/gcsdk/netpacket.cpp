//====== Copyright (c), Valve Corporation, All rights reserved. =======
//
// Purpose: Holds the CNetPacket class
//
//=============================================================================


#include "stdafx.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


namespace GCSDK
{

//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CNetPacket::CNetPacket()
{
	m_cRef = 0;
	m_pNext = NULL;
}


//-----------------------------------------------------------------------------
// Purpose: Destructor, validates refcount
//-----------------------------------------------------------------------------
CNetPacket::~CNetPacket()
{
	Assert( m_cRef == 0 );
}


//-----------------------------------------------------------------------------
// Purpose: Inits all members
// Input  : hConnection - connection we're from
//			pubData - message data
//			cubData - message size
//			*pubNetworkBuffer - network buffer that contains the message
//								assumes control of this memory
//-----------------------------------------------------------------------------
void CNetPacket::Init( uint8 *pubData, int cubData, uint8 *pubNetworkBuffer )
{
	Assert( pubData );
	Assert( cubData );

	m_pubData = pubData;
	m_cubData = cubData;
	m_pubNetworkBuffer = pubNetworkBuffer;

	AddRef();
}


//-----------------------------------------------------------------------------
// Purpose: adds to refcount
//-----------------------------------------------------------------------------
void CNetPacket::AddRef()		
{ 
	++m_cRef;

	// see if we need to take our own copy of the buffer
	if ( m_cRef > 1 && m_pubNetworkBuffer == NULL )
	{
		// allocate a good-sized memblock
		m_pubNetworkBuffer = (uint8 *)g_MemPoolMsg.Alloc( m_cubData );
		// copy in
		memcpy( m_pubNetworkBuffer, m_pubData, m_cubData ); 
		// reset our data pointer
		m_pubData = m_pubNetworkBuffer;
	}
}


//-----------------------------------------------------------------------------
// Purpose: decrements refcount 
//-----------------------------------------------------------------------------
void CNetPacket::Release()	
{ 
	Assert( m_cRef > 0 );
	if ( --m_cRef == 0 ) 
	{
		// delete the network buffer we're associated with, if we have one
		if ( m_pubNetworkBuffer )
		{
			g_MemPoolMsg.Free( m_pubNetworkBuffer );
		}
		// delete ourselves
		g_cNetPacket--;
		CNetPacketPool::sm_MemPoolNetPacket.Free( this );
	}
}

} // namespace GCSDK
