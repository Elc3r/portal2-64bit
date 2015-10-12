//========= Copyright ©, Valve LLC, All rights reserved. ============
//
// Purpose: Sets of columns in SQL queries
//
// $NoKeywords: $
//=============================================================================

#include "stdafx.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace GCSDK
{

//-----------------------------------------------------------------------------
// Purpose: Constructs a column set with no columns in it
//-----------------------------------------------------------------------------
CColumnSet::CColumnSet( const CRecordInfo *pRecordInfo )
: m_pRecordInfo( pRecordInfo )
{
}


//-----------------------------------------------------------------------------
// Purpose: Constructs a column set with a single column in it
// Inputs:	nColumn - the column to add
//-----------------------------------------------------------------------------
CColumnSet::CColumnSet( const CRecordInfo *pRecordInfo, int nColumn )
: m_pRecordInfo( pRecordInfo )
{
	BAddColumn( nColumn );
}


//-----------------------------------------------------------------------------
// Purpose: Copy constructor
//-----------------------------------------------------------------------------
CColumnSet::CColumnSet( const CColumnSet & rhs )
{
	m_vecColumns.CopyArray( rhs.m_vecColumns.Base(), rhs.m_vecColumns.Count() );
	m_pRecordInfo = rhs.m_pRecordInfo;
}


//-----------------------------------------------------------------------------
// Purpose: Assignment operator
//-----------------------------------------------------------------------------
CColumnSet & CColumnSet::operator=( const CColumnSet & rhs )
{
	m_vecColumns.CopyArray( rhs.m_vecColumns.Base(), rhs.m_vecColumns.Count() );
	m_pRecordInfo = rhs.m_pRecordInfo;
	return *this;
}


//-----------------------------------------------------------------------------
// Purpose: Addition operator. lhs ColumnSet will be a union of the two
//	ColumnSets
//-----------------------------------------------------------------------------
CColumnSet & CColumnSet::operator+=( const CColumnSet & rhs )
{
	Assert( this->GetRecordInfo() == rhs.GetRecordInfo() );
	FOR_EACH_COLUMN_IN_SET( rhs, i )
	{
		BAddColumn( rhs.GetColumn( i ) );
	}

	return *this;
}


//-----------------------------------------------------------------------------
// Purpose: Addition operator. Returns a union of lhs and rhs
//-----------------------------------------------------------------------------
const CColumnSet CColumnSet::operator+( const CColumnSet & rhs ) const
{
	return CColumnSet( *this ) += rhs;
}


//-----------------------------------------------------------------------------
// Purpose: Adds a column to the set if it is 
// Inputs:	nColumn - THe column to add
//-----------------------------------------------------------------------------
bool CColumnSet::BAddColumn( int nColumn )
{
	Assert( nColumn >= 0 && nColumn < m_pRecordInfo->GetNumColumns() );
	if( !IsSet( nColumn ) && nColumn >= 0 && nColumn < m_pRecordInfo->GetNumColumns() )
	{
		m_vecColumns.AddToTail( nColumn );
		return true;
	}
	else
	{
		return false;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Removes a column from the set
// Inputs:	nColumn - THe column to remove
//-----------------------------------------------------------------------------
bool CColumnSet::BRemoveColumn( int nColumn )
{
	int nIndex = m_vecColumns.Find( nColumn );
	if( m_vecColumns.IsValidIndex( nIndex ) )
	{
		m_vecColumns.Remove( nIndex );
		return true;
	}
	else
	{
		return false;
	}
}


//-----------------------------------------------------------------------------
// Purpose: Returns true if a column is in the set
// Inputs:	nColumn - THe column to test
//-----------------------------------------------------------------------------
bool CColumnSet::IsSet( int nColumn ) const
{
	int nIndex = m_vecColumns.Find( nColumn );
	return m_vecColumns.IsValidIndex( nIndex );
}


//-----------------------------------------------------------------------------
// Purpose: Returns the number of columns in the set
//-----------------------------------------------------------------------------
uint32 CColumnSet::GetColumnCount() const
{
	return m_vecColumns.Count();
}


//-----------------------------------------------------------------------------
// Purpose: Returns the column index of the Nth column in the set
// Inputs:	nIndex - the position in the set to return a column index for.
//-----------------------------------------------------------------------------
int CColumnSet::GetColumn( int nIndex ) const
{
	Assert( m_vecColumns.IsValidIndex( nIndex ) );
	return m_vecColumns[nIndex];
}


//-----------------------------------------------------------------------------
// Purpose: Returns a CColumnInfo object for the nth column in the set
// Inputs:	nIndex - the position in the set to return a column info for.
//-----------------------------------------------------------------------------
const CColumnInfo & CColumnSet::GetColumnInfo( int nIndex ) const
{
	return m_pRecordInfo->GetColumnInfo( GetColumn( nIndex ) );
}


//-----------------------------------------------------------------------------
// Purpose: Empties the column set
//-----------------------------------------------------------------------------
void CColumnSet::MakeEmpty()
{
	m_vecColumns.RemoveAll();
}


//-----------------------------------------------------------------------------
// Purpose: Makes the column set be the full set of all columns in the record info
//-----------------------------------------------------------------------------
void CColumnSet::MakeFull()
{
	MakeEmpty();
	for( int nColumn = 0; nColumn < m_pRecordInfo->GetNumColumns(); nColumn++ )
	{
		BAddColumn( nColumn );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Makes the column set be the full set of all insertable columns in 
//			the record info
//-----------------------------------------------------------------------------
void CColumnSet::MakeInsertable()
{
	MakeEmpty();
	for( int nColumn = 0; nColumn < m_pRecordInfo->GetNumColumns(); nColumn++ )
	{
		const CColumnInfo & columnInfo = m_pRecordInfo->GetColumnInfo( nColumn );
		if( columnInfo.BIsInsertable() )
		{
			BAddColumn( nColumn );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Makes the column set be the full set of all noninsertable columns in 
//			the record info
//-----------------------------------------------------------------------------
void CColumnSet::MakeNoninsertable()
{
	MakeEmpty();
	for( int nColumn = 0; nColumn < m_pRecordInfo->GetNumColumns(); nColumn++ )
	{
		const CColumnInfo & columnInfo = m_pRecordInfo->GetColumnInfo( nColumn );
		if( !columnInfo.BIsInsertable() )
		{
			BAddColumn( nColumn );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Makes the column set be the full set of all primary key columns in 
//			the record info
//-----------------------------------------------------------------------------
void CColumnSet::MakePrimaryKey()
{
	MakeEmpty();
	for( int nColumn = 0; nColumn < m_pRecordInfo->GetNumColumns(); nColumn++ )
	{
		const CColumnInfo & columnInfo = m_pRecordInfo->GetColumnInfo( nColumn );
		if( columnInfo.BIsPrimaryKey() )
		{
			BAddColumn( nColumn );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Makes the column set be the full set of all primary key columns in 
//			the record info
//-----------------------------------------------------------------------------
void CColumnSet::MakeInverse( const CColumnSet & columnSet )
{
	MakeEmpty();
	for( int nColumn = 0; nColumn < m_pRecordInfo->GetNumColumns(); nColumn++ )
	{
		if( !columnSet.IsSet( nColumn ) )
			BAddColumn( nColumn );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Returns a Column Set which is the inverse of the given column set
// STATIC - Difference from MakeInverse is that it has a return value
//-----------------------------------------------------------------------------
CColumnSet CColumnSet::Inverse( const CColumnSet & columnSet )
{
	CColumnSet set( columnSet.GetRecordInfo() );
	set.MakeInverse( columnSet );
	return set;
}


//-----------------------------------------------------------------------------
// Purpose: Adds all the columns in the set to the message as additional data
//-----------------------------------------------------------------------------
void CColumnSet::AddToMessage( CGCMsgBase *pMsg ) const
{
	pMsg->AddUint8Data( (uint8)m_vecColumns.Count() );
	FOR_EACH_VEC( m_vecColumns, nColumn )
	{
		pMsg->AddUint8Data( (uint8)m_vecColumns[nColumn] );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Parses all the columns in the columnset from the additional data
//			in the message
//-----------------------------------------------------------------------------
bool CColumnSet::BParseFromMessage( CGCMsgBase *pMsg )
{
	uint8 ubCount = 0;
	if( !pMsg->BReadUint8Data( &ubCount ) )
		return false;

	m_vecColumns.RemoveAll();
	for( uint8 ubColumn = 0; ubColumn < ubCount; ubColumn++ )
	{
		uint8 ubEntry;
		if( !pMsg->BReadUint8Data( &ubEntry ) )
			return false;
		m_vecColumns.AddToTail( ubEntry );
	}
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Claims the memory for CColumnSet
//-----------------------------------------------------------------------------
#ifdef DBGFLAG_VALIDATE
void CColumnSet::Validate( CValidator &validator, const char *pchName )
{
	// these are INSIDE the function instead of outside so the interface 
	// doesn't change
	VALIDATE_SCOPE();

	ValidateObj( m_vecColumns );
}
#endif


} // namespace GCSDK
