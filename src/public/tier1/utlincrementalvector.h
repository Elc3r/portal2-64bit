//====== Copyright © 1996-2009, Valve Corporation, All rights reserved. =======//
#ifndef INCREMENTAL_VECTOR_H
#define INCREMENTAL_VECTOR_H

// this class facilitates an array of pointers that get added and removed frequently;
// it's intrusive: the class that is pointed to must contain and maintain an index
#include "utlvector.h"

template < class CLASS >
struct DefaultIncrementalVectorAccessor_t
{
	static int GetIndex( const CLASS * p ) { return p->m_nIncrementalVectorIndex; }
	static void SetIndex( CLASS * p, int nIndex ) { p->m_nIncrementalVectorIndex = nIndex; }
};


template <class T, class Accessor = DefaultIncrementalVectorAccessor_t< T > , class Allocator = CUtlMemory< T* > >
class CUtlIncrementalVector
{
public:
	typedef CUtlVector< T*, Allocator > Base;
	void SetCount( int nNewCount )
	{
		int nOldCount = Count();
		Base::SetCount( nNewCount );
		for( int i = nOldCount; i < nNewCount; ++i )
		{
			m_data[i] = NULL;
		}
		Validate();
	}

	int Count() const
	{
		return m_data.Count();
	}

	T* operator[]( int i )
	{
		Assert( Accessor::GetIndex( m_data[i] ) == i );
		return m_data[i];
	}

	T* AddToTail( T* p )
	{
		Validate();
		Accessor::SetIndex( p, m_data.Count() );
		m_data.AddToTail( p );
		Validate();
		return p;
	}

	void FastRemove( int elem )	// doesn't preserve order
	{
		Validate();
		T* pDeletable = m_data[elem], *pLast = m_data.Tail(); // Optimization Warning: these pointers are aliased
		m_data[elem] = pLast;
		m_data.RemoveMultipleFromTail( 1 );
		Accessor::SetIndex( pLast, elem );
		Accessor::SetIndex( pDeletable, -1 );   // this is not really necessary, except for debugging
		Validate();
	}
	T* FindAndFastRemove( T* p )   // removes first occurrence of src, doesn't preserve order
	{
		int nIndex = Accessor::GetIndex( p );
		Assert( m_data[nIndex] == p );
		FastRemove( nIndex );
		return p;
	}
	void FastRemoveAndDelete( T* p )
	{
		int nIndex = Accessor::GetIndex( p );
		FastRemove( nIndex );
		delete p;
	}

	void PurgeAndDeleteElements()
	{
		Validate();
		m_data.PurgeAndDeleteElements();
	}
	
	void Validate()
	{
		#ifdef DBGFLAG_ASSERT
		for( int i =0 ;i < Count(); ++i )
		{
			Assert( Accessor::GetIndex( m_data[i] ) == i );
		}
		#endif
	}
protected:
	CUtlVector< T*, Allocator > m_data;	
};

#define DECLARE_INCREMENTAL_VECTOR_TYPE(CLASS, MEMBER)											\
	struct CLASS##_##NAME##_IncrementalVectorAccessor_t											\
	{																							\
		static int GetIndex( const CLASS * p ) { return p->MEMBER; }							\
		static void SetIndex( const CLASS * p, int nIndex ) { p->MEMBER = nIndex; }				\
	};																							\
	typedef CUtlIncrementalVector < CLASS, CLASS##_##NAME##_IncrementalVectorAccessor_t > 

#endif