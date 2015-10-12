//================ Copyright (c) 1996-2010 Valve Corporation. All Rights Reserved. =================
//
#ifndef SPU_UTLVECTOR_HDR
#define SPU_UTLVECTOR_HDR

#include "ps3/spu_job_shared.h"

template <class T, uint CAPACITY>
class CUtlSpuVectorFixed
{
public:
	CUtlSpuVectorFixed(): m_nCount( 0 )
	{
	
	}
	
	T & operator []( uint i )
	{
		Assert( i < m_nCount );
		return m_data[i];
	}
	
	T & Tail()
	{
		Assert( m_nCount > 0 );
		return m_data[m_nCount-1];
	}
	
	void RemoveAll()
	{
		m_nCount = 0;
	}
	
	void Assign( const CUtlSpuVectorFixed<T,CAPACITY>& that )
	{
		m_nCount = that.m_nCount;
		for( uint i = 0; i < m_nCount; ++i )
			m_data[i] = that.m_data[i];
	}
	
	uint Count() const
	{
		return m_nCount;
	}
	
	void EnsureCapacity( uint nMinCapacity )
	{
		Assert( nMinCapacity <= CAPACITY );
	}
	
	void AddToTail( const T & x )
	{
		Assert( m_nCount < CAPACITY-1 );
		m_data[m_nCount++] = x;
	}
	
	uint GetCapacity()const	{ return CAPACITY; }

protected:
	uint m_nCount;
	T m_data[CAPACITY];
};


#endif