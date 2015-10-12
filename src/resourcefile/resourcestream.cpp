//===== Copyright c 1996-2008, Valve Corporation, All rights reserved. ======//
//
// Purpose:
//
// $NoKeywords: $
//===========================================================================//

#if defined( _WIN32 ) && !defined( _X360 )
#include <windows.h>
#endif
#include "resourcefile/resourcestream.h"
#include "dbg.h"
#include "memalloc.h"

										   
CResourceStream::CResourceStream( uint nReserveSize )
{
	m_nReserved = MAX( nReserveSize, COMMIT_STEP );
#ifdef _WIN32
	for ( ;; )
	{
		m_pData = ( uint8* )VirtualAlloc( NULL, m_nReserved, MEM_RESERVE, PAGE_READWRITE );
		if ( !m_pData )
		{
			m_nReserved /= 2;
			if ( m_nReserved < COMMIT_STEP )
			{
				Error( "Cannot allocate virtual address space in CResourceStream constructor, error %d\n", GetLastError() );
			}
		}
		else
		{
			break; // reserved
		}
	}
#endif
	m_nAlignBits = 3; // alignment 4 is default
	m_nMaxAlignment = 4;
	m_nUsed = 0;
	m_nCommitted = 0;
}

CResourceStream::~CResourceStream()
{
#ifdef _WIN32
#ifdef _DEBUG
	BOOL bOk = 
#endif
		VirtualFree( m_pData, 0, MEM_RELEASE );
	Assert( bOk );
#endif
}

void* CResourceStream::AllocateBytes( uint numBytes )
{
	EnsureAvailable( numBytes );
	void *pBlock = m_pData + m_nUsed;
	m_nUsed += numBytes;
	return pBlock;
}


void CResourceStream::EnsureAvailable( uint addCapacity )
{
#ifdef _WIN32
	Assert( addCapacity < 0x10000000 ); // we don't support >1Gb of data yet
	uint nNewCommit = m_nUsed + addCapacity;
	if ( nNewCommit > m_nReserved )
	{
		Error( "trying to add %u bytes, used %u bytes, reserved %u bytes\n", addCapacity, m_nUsed, m_nReserved );
	}
	else if ( nNewCommit > m_nCommitted )
	{
		nNewCommit = ( nNewCommit + COMMIT_STEP - 1 ) & ~( COMMIT_STEP - 1 );
		VirtualAlloc( m_pData + m_nCommitted, nNewCommit - m_nCommitted, MEM_COMMIT, PAGE_READWRITE );
		m_nCommitted = nNewCommit;
	}
#endif
}


void CResourceStream::Align( uint nAlignment, int nOffset )
{
	m_nMaxAlignment = MAX( m_nMaxAlignment, nAlignment );
	if ( nAlignment & ( nAlignment - 1 ) )
	{
		Error( "Wrong alignment %d\n", nAlignment );
	}
	else
	{
		AllocateBytes( ( nOffset - m_nUsed ) & ( nAlignment - 1 ) );
	}
}



void CResourceStream::PrintStats()
{
	Msg( "ResourceFile: %d/%d/%d @%p align %u\n", m_nUsed, m_nCommitted, m_nReserved, m_pData, m_nAlignBits );
}

void CResourceStream::ClearStats()
{
}

