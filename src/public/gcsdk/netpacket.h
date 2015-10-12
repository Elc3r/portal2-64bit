//====== Copyright (c), Valve Corporation, All rights reserved. =======
//
// Purpose: Holds the CNetPacket class
//
//=============================================================================

#ifndef GCNETPACKET_H
#define GCNETPACKET_H

namespace GCSDK
{

// Handle for a network connection (TCP or UDP).  Handles are guaranteed not to be reused until we run through all 32 bits.
typedef uint32 HCONNECTION;

//-----------------------------------------------------------------------------
// Purpose: reference-counted received network packet
//-----------------------------------------------------------------------------
class CNetPacket
{
public:
	CNetPacket();
	~CNetPacket();
	void Init( uint8 *pubData, int cubData, uint8 *pubNetworkBuffer = NULL );

	// data
	uint8 *PubData() const				{ return m_pubData; }
	uint CubData() const 				{ return m_cubData; }

	// ownership
	void AddRef();
	void Release();

	// list utility
	void SetNext( CNetPacket *pNetPacket )	{ m_pNext = pNetPacket; }
	CNetPacket *GetNext()					{ return m_pNext; }

private:
	friend class CNetFilterEncryption;
	friend class CWorkItemNetFilterDecrypt;

	uint8 *m_pubData;
	uint m_cubData;

	int m_cRef;					// reference count, deletes self when 0
	uint8 *m_pubNetworkBuffer;	// data to free when we're done

	CNetPacket *m_pNext;		// user list of packets
};



} // namespace GCSDK

#endif // GCNETPACKET_H
