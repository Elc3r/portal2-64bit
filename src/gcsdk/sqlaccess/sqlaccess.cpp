//====== Copyright (c), Valve Corporation, All rights reserved. =======
//
// Purpose: Provides access to SQL at a high level
//
//=============================================================================

#include "stdafx.h"
#include "gcsdk/sqlaccess/sqlaccess.h"
#include "gcsdk/gcsqlquery.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"


namespace GCSDK
{
//------------------------------------------------------------------------------------
// Purpose: Constructor
//------------------------------------------------------------------------------------
CSQLAccess::CSQLAccess( ESchemaCatalog eSchemaCatalog )
: m_eSchemaCatalog( eSchemaCatalog), m_bInTransaction( false ), m_pCurrentQuery( NULL )
{
	m_pQueryGroup = CGCSQLQueryGroup::Alloc();
}


//------------------------------------------------------------------------------------
// Purpose: Destructor
//------------------------------------------------------------------------------------
CSQLAccess::~CSQLAccess( )
{
	SAFE_RELEASE( m_pQueryGroup );
	Assert( !m_pCurrentQuery );
	SAFE_DELETE( m_pCurrentQuery );
	AssertMsg( !m_bInTransaction, "GCSDK::CSQLAccess object being destroyed with a transaction pending. Use BCommitTransaction or RollbackTransaction to match your BBeginTransaction call." );
}


//------------------------------------------------------------------------------------
// Purpose: Perform a query 
//------------------------------------------------------------------------------------
bool CSQLAccess::BYieldingExecute( const char *pchName, const char *pchSQLCommand, uint32 *pcRowsAffected, bool bSpewOnError )
{
	if ( NULL == pchName )
	{
		pchName = pchSQLCommand;
	}

	bool bStandalone = !BInTransaction();
	if( bStandalone )
	{
		BBeginTransaction( pchName );
	}

	CurrentQuery()->SetCommand( pchSQLCommand );
	m_pQueryGroup->AddQuery( m_pCurrentQuery );
	m_pCurrentQuery = NULL;

	bool bSuccess = true;
	if( bStandalone )
	{
		bSuccess = BCommitTransaction();
		if( bSuccess && pcRowsAffected )
		{
			*pcRowsAffected = m_pQueryGroup->GetResults()->GetRowsAffected( 0 );
		}
	}
	return bSuccess;
}


//------------------------------------------------------------------------------------
// Purpose: Starts a transaction 
//------------------------------------------------------------------------------------
bool CSQLAccess::BBeginTransaction( const char *pchName )
{
	Assert( !m_bInTransaction );
	if( m_bInTransaction )
		return false;
	m_pQueryGroup->Clear();
	m_pQueryGroup->SetName( pchName );
	m_bInTransaction = true;
	return true;
}


//------------------------------------------------------------------------------------
// Purpose: Commits a transaction to the database
//------------------------------------------------------------------------------------
bool CSQLAccess::BCommitTransaction( bool bAllowEmpty )
{
	Assert( BInTransaction() );
	if( !BInTransaction() )
		return false;

	if( !m_pCurrentQuery && !m_pQueryGroup->GetStatementCount() )
	{
		if( bAllowEmpty )
		{
			m_bInTransaction = false;
			return true;
		}
		else
		{
			AssertMsg1( false, "BCommitTransaction with empty transaction at %s", m_pQueryGroup->PchName() );
			return false;
		}
	}

	AssertMsg1( !m_pCurrentQuery, "Unexecuted query present in BCommitTransaction: %s", m_pCurrentQuery->PchCommand() );
	if( m_pCurrentQuery )
		return false;

	m_bInTransaction = false;

	if( !GJobCur().BYieldingRunQuery( m_pQueryGroup, m_eSchemaCatalog ) )
		return false;

	if( !m_pQueryGroup->GetResults() )
		return false;

	return true;
}


//------------------------------------------------------------------------------------
// Purpose: Rolls back a transaction and clears any queries 
//------------------------------------------------------------------------------------
void CSQLAccess::RollbackTransaction()
{
	Assert( BInTransaction() );
	SAFE_DELETE( m_pCurrentQuery );
	m_bInTransaction = false;
}


//------------------------------------------------------------------------------------
// Purpose: Perform a query that returns a single string
//------------------------------------------------------------------------------------
CSQLAccess::EReadSingleResultResult CSQLAccess::BYieldingExecuteSingleResultDataInternal( const char *pchName, const char *pchSQLCommand, EGCSQLType eType, uint8 **ppubData, uint32 *punSize, uint32 *pcRowsAffected, bool bHasDefaultValue )
{
	AssertMsg( !BInTransaction(),  "BYieldingExecuteSingleResultData is not supported in a transaction" );
	if( BInTransaction() )
		return eReadSingle_Error;

	bool bRet = BYieldingExecute( pchName, pchSQLCommand, pcRowsAffected );
	if ( !bRet )
		return eReadSingle_Error;

	if( m_pQueryGroup->GetResults()->GetResultSetCount() != 1 )
	{
		AssertMsg1( false, "Expected single result set, found %d", m_pQueryGroup->GetResults()->GetResultSetCount() );
		return eReadSingle_Error;
	}

	IGCSQLResultSet *pResultSet = m_pQueryGroup->GetResults()->GetResultSet( 0 );

	// If we have a default value, getting back zero rows is acceptable.
	if( pResultSet->GetRowCount() == 0 && bHasDefaultValue )
	{
		return eReadSingle_UseDefault;
	}

	// If we either have more than one row or no default value specified, that's an error.
	if( pResultSet->GetRowCount() != 1 )
	{
		AssertMsg1( false, "Expected single result, found %d", pResultSet->GetRowCount() );
		return eReadSingle_Error;
	}

	if( pResultSet->GetColumnCount() != 1 )
	{
		AssertMsg1( false, "Expected single column, found %d", pResultSet->GetColumnCount() );
		return eReadSingle_Error;
	}
	if( pResultSet->GetColumnType( 0 ) != eType )
	{
		AssertMsg2( false, "Expected column of type %s, found %s", PchNameFromEGCSQLType( eType ), PchNameFromEGCSQLType( pResultSet->GetColumnType( 0 ) ) );
		return eReadSingle_Error;
	}

	return pResultSet->GetData( 0, 0, ppubData, punSize )
		 ? eReadSingle_ResultFound
		 : eReadSingle_Error;
}




//------------------------------------------------------------------------------------
// Purpose: Perform a query that returns a single string
//------------------------------------------------------------------------------------
bool CSQLAccess::BYieldingExecuteString( const char *pchName, const char *pchSQLCommand, CFmtStr1024 *psResult, uint32 *pcRowsAffected )
{
	uint8 *pubData;
	uint32 cubData;
	if( CSQLAccess::BYieldingExecuteSingleResultDataInternal( pchName, pchSQLCommand, k_EGCSQLType_String, &pubData, &cubData, pcRowsAffected, false ) != eReadSingle_ResultFound )
		return false;

	*psResult = (char *)pubData;

	return true;
}

//------------------------------------------------------------------------------------
// Purpose: Perform a query that returns a single int
//------------------------------------------------------------------------------------
bool CSQLAccess::BYieldingExecuteScalarInt( const char *pchName, const char *pchSQLCommand, int *pnResult, uint32 *pcRowsAffected )
{
	return BYieldingExecuteSingleResult<int32, uint32>( pchName, pchSQLCommand, k_EGCSQLType_int32, pnResult, pcRowsAffected );
}

bool CSQLAccess::BYieldingExecuteScalarIntWithDefault( const char *pchName, const char *pchSQLCommand, int *pnResult, int iDefaultValue, uint32 *pcRowsAffected )
{
	return BYieldingExecuteSingleResultWithDefault<int32, uint32>( pchName, pchSQLCommand, k_EGCSQLType_int32, pnResult, iDefaultValue, pcRowsAffected );
}

//------------------------------------------------------------------------------------
// Purpose: Perform a query that returns a single uint32
//------------------------------------------------------------------------------------
bool CSQLAccess::BYieldingExecuteScalarUint32( const char *pchName, const char *pchSQLCommand, uint32 *punResult, uint32 *pcRowsAffected )
{
	return BYieldingExecuteSingleResult<uint32, uint32>( pchName, pchSQLCommand, k_EGCSQLType_int32, punResult, pcRowsAffected );
}

bool CSQLAccess::BYieldingExecuteScalarUint32WithDefault( const char *pchName, const char *pchSQLCommand, uint32 *punResult, uint32 unDefaultValue, uint32 *pcRowsAffected )
{
	return BYieldingExecuteSingleResultWithDefault<uint32, uint32>( pchName, pchSQLCommand, k_EGCSQLType_int32, punResult, unDefaultValue, pcRowsAffected );
}

//------------------------------------------------------------------------------------
// Purpose: A bunch of pass throughs to the query itself
//------------------------------------------------------------------------------------
void CSQLAccess::AddBindParam( const char *pchValue )
{
	CurrentQuery()->AddBindParam( pchValue );
}

void CSQLAccess::AddBindParam( const int16 nValue )
{
	CurrentQuery()->AddBindParam( nValue );
}

void CSQLAccess::AddBindParam( const uint16 uValue )
{
	CurrentQuery()->AddBindParam( uValue );
}

void CSQLAccess::AddBindParam( const int32 nValue )
{
	CurrentQuery()->AddBindParam( nValue );
}

void CSQLAccess::AddBindParam( const uint32 uValue )
{
	CurrentQuery()->AddBindParam( uValue );
}

void CSQLAccess::AddBindParam( const uint64 ulValue )
{
	CurrentQuery()->AddBindParam( ulValue );
}

void CSQLAccess::AddBindParam( const uint8 *ubValue, const int cubValue )
{
	CurrentQuery()->AddBindParam( ubValue, cubValue );
}

void CSQLAccess::AddBindParam( const float fValue )
{
	CurrentQuery()->AddBindParam( fValue );
}

void CSQLAccess::AddBindParam( const double dValue )
{
	CurrentQuery()->AddBindParam( dValue );
}

void CSQLAccess::ClearParams()
{
	if( m_pCurrentQuery )
	{
		delete m_pCurrentQuery;
		m_pCurrentQuery = NULL;
	}
}


IGCSQLResultSetList *CSQLAccess::GetResults()
{
	return m_pQueryGroup->GetResults();
}


//------------------------------------------------------------------------------------
// Purpose: Returns the number of result sets
//------------------------------------------------------------------------------------
uint32 CSQLAccess::GetResultSetCount()
{
	if( m_pQueryGroup->GetResults() )
		return m_pQueryGroup->GetResults()->GetResultSetCount();
	else
		return 0;
}


//------------------------------------------------------------------------------------
// Purpose: Returns the number of rows in a result set
//------------------------------------------------------------------------------------
uint32 CSQLAccess::GetResultSetRowCount( uint32 unResultSet )
{
	if( m_pQueryGroup->GetResults() && unResultSet < m_pQueryGroup->GetResults()->GetResultSetCount() )
		return m_pQueryGroup->GetResults()->GetResultSet( unResultSet )->GetRowCount();
	else
		return 0;
}


//------------------------------------------------------------------------------------
// Purpose: Returns a CSQLRecord object that represents a row in a result set
//------------------------------------------------------------------------------------
CSQLRecord CSQLAccess::GetResultRecord( uint32 unResultSet, uint32 unRow )
{
	if( m_pQueryGroup->GetResults() && unResultSet < m_pQueryGroup->GetResults()->GetResultSetCount() )
	{
		IGCSQLResultSet *pResultSet = m_pQueryGroup->GetResults()->GetResultSet( unResultSet );
		if( unRow < pResultSet->GetRowCount() )
			return CSQLRecord( unRow, pResultSet );
	}
	return CSQLRecord(); // if there was a problem return an empty record
}

//-----------------------------------------------------------------------------
// Purpose: Inserts a new record into the DS
// Input:	pRecordBase - record to insert
// Output:	true if successful, false otherwise
//-----------------------------------------------------------------------------
bool CSQLAccess::BYieldingInsertRecord( CRecordBase *pRecordBase )
{
	ClearParams();

	CFmtStr1024 sStatement;
	CRecordInfo *pRecordInfo = pRecordBase->GetPSchema()->GetRecordInfo();
	BuildInsertStatementText( &sStatement, pRecordInfo );

	int cColumns = pRecordInfo->GetNumColumns();
	for ( int nColumn = 0; nColumn < cColumns; nColumn++ )
	{
		const CColumnInfo &columnInfo = pRecordInfo->GetColumnInfo( nColumn );
		if ( !columnInfo.BIsInsertable() )
		{
			continue;
		}

		uint8 *pubData;
		uint32 cubData;
		DbgVerify( pRecordBase->BGetField( nColumn, &pubData, &cubData ) );
		
		CurrentQuery()->AddBindParamRaw( columnInfo.GetType(), pubData, cubData );
	}

	uint32 nRows;
	bool bRet = BYieldingExecute( sStatement, sStatement, &nRows );
	return (nRows == 1 || BInTransaction() ) && bRet;
}


//-----------------------------------------------------------------------------
// Purpose: Inserts a new record into the DB and reads non-insertable fields back
//			into the record.
// Input:	pRecordBase - record to insert
// Output:	true if successful, false otherwise
//-----------------------------------------------------------------------------
bool CSQLAccess::BYieldingInsertWithIdentity( CRecordBase* pRecordBase ) 
{
	AssertMsg( !BInTransaction(),  "BYieldingInsertWithIdentity is not supported in a transaction" );
	if( BInTransaction() )
		return false;
	ClearParams();

	CFmtStr1024 sStatement;
	CUtlVector<int> vecOutputFields;
	CRecordInfo *pRecordInfo = pRecordBase->GetPSchema()->GetRecordInfo();
	BuildInsertAndReadStatementText( &sStatement, &vecOutputFields, pRecordInfo );

	AssertMsg( vecOutputFields.Count() > 0, "BYieldingInsertAndReadRecord called for a record type with no non-insertable columns" );
	if ( vecOutputFields.Count() == 0 )
		return false;

	int cColumns = pRecordInfo->GetNumColumns();
	for ( int nColumn = 0; nColumn < cColumns; nColumn++ )
	{
		const CColumnInfo &columnInfo = pRecordInfo->GetColumnInfo( nColumn );
		if ( !columnInfo.BIsInsertable() )
		{
			continue;
		}

		uint8 *pubData;
		uint32 cubData;
		DbgVerify( pRecordBase->BGetField( nColumn, &pubData, &cubData ) );

		CurrentQuery()->AddBindParamRaw( columnInfo.GetType(), pubData, cubData );
	}

	bool bRet = BYieldingExecute( sStatement, sStatement );
	if( !bRet )
		return false;

	Assert( 1 == GetResultSetCount() );
	if ( 1 != GetResultSetCount() )
		return false;

	IGCSQLResultSet *pResultSet = m_pQueryGroup->GetResults()->GetResultSet( 0 );
	Assert( 1 == pResultSet->GetRowCount() );
	if ( 1 != pResultSet->GetRowCount() )
		return false;

	Assert( (uint32)vecOutputFields.Count() == pResultSet->GetColumnCount() );
	if ( (uint32)vecOutputFields.Count() != pResultSet->GetColumnCount() )
		return false;

	for( uint32 nColumn = 0; nColumn < pResultSet->GetColumnCount(); nColumn++ )
	{
		uint8 *pubData;
		uint32 cubData;
		DbgVerify( pResultSet->GetData( 0, nColumn, &pubData, &cubData ) );

		int nSchColumn = vecOutputFields[nColumn];
		Assert( pResultSet->GetColumnType( nColumn ) == pRecordInfo->GetColumnInfo( nSchColumn ).GetType() );
		DbgVerify( pRecordBase->BSetField( nSchColumn, pubData, cubData ) );
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Reads a list of records from the DB according to the specified where
//			clause
// Input:	pRecordBase - record to read
//			readSet - The set of columns to read
//			whereSet - The set of columns to query on
// Output:	true if successful, false otherwise
//-----------------------------------------------------------------------------
bool CSQLAccess::BYieldingReadRecordWithWhereColumns( CRecordBase *pRecord, const CColumnSet & readSet, const CColumnSet & whereSet )
{
	AssertMsg( !BInTransaction(), "BYieldingReadRecordWithWhereColumns is not supported in a transaction" );
	if( BInTransaction() )
		return false;

	CFmtStr1024 sStatement;
	BuildSelectStatementText( &sStatement, readSet, "TOP 2" );

	// if we actually have some columns for the where clause,
	// append a where clause.
	if( whereSet.GetColumnCount() )
	{
		CFmtStr1024 sWhere;
		sStatement.Append( " WHERE " );
		BuildWhereClauseText( &sWhere, whereSet );
		sStatement.Append( sWhere );

		AddRecordParameters( *pRecord, whereSet );
	}


	Assert(!readSet.IsEmpty() );
	if( !BYieldingExecute( sStatement, sStatement ) )
		return false;

	Assert( GetResultSetCount() == 1 );
	if ( GetResultSetCount() != 1 )
		return false;

	// make sure the types are the same
	IGCSQLResultSet *pResultSet = m_pQueryGroup->GetResults()->GetResultSet( 0 );
	if( pResultSet->GetRowCount() != 1 )
		return false;
	FOR_EACH_COLUMN_IN_SET( readSet, nColumnIndex )
	{
		EGCSQLType eRecordType = readSet.GetColumnInfo( nColumnIndex ).GetType();
		EGCSQLType eResultType = pResultSet->GetColumnType( nColumnIndex );

		Assert( eResultType == eRecordType );
		if( eRecordType != eResultType )
			return false;
	}

	Assert( pResultSet->GetRowCount() == 1 );
	if( pResultSet->GetRowCount() == 0 )
		return 0;

	CSQLRecord sqlRecord = GetResultRecord( 0, 0 );

	FOR_EACH_COLUMN_IN_SET( readSet, nColumnIndex )
	{
		uint8 *pubData;
		uint32 cubData;

		DbgVerify( sqlRecord.BGetColumnData( nColumnIndex, &pubData, (int*)&cubData ) );
		DbgVerify( pRecord->BSetField( readSet.GetColumn( nColumnIndex), pubData, cubData ) );
	}

	return true;
}

//-----------------------------------------------------------------------------
// Purpose: Updates a record in the DB
// Input:	pRecordBase - record to insert
//			pnColumns - The array of columns to update (or NULL for all columns)
//			cnColumns - The number of columns in pnColumns
// Output:	true if successful, false otherwise
//-----------------------------------------------------------------------------
bool CSQLAccess::BYieldingUpdateRecord( const CRecordBase &record, const CColumnSet & whereColumns, const CColumnSet & updateColumns)
{
	ClearParams();

	Assert( whereColumns.GetRecordInfo() == updateColumns.GetRecordInfo() );
	if ( whereColumns.GetRecordInfo() != updateColumns.GetRecordInfo() )
		return false;
	Assert( whereColumns.GetRecordInfo() == record.GetPSchema()->GetRecordInfo() );
	if ( whereColumns.GetRecordInfo() != record.GetPSchema()->GetRecordInfo() )
		return false;

	AssertMsg( !updateColumns.IsEmpty(), "Someone is calling BYieldingUpdateRecord with no columns to update." );
	if ( updateColumns.IsEmpty() )
		return false;

	// add the columns we're updating as bound params
	AddRecordParameters(record, updateColumns );

	// add the columns we're querying on as bound params
	AddRecordParameters(record, whereColumns );

	CFmtStr1024 sStatement, sWhere;
	BuildUpdateStatementText( &sStatement, updateColumns );
	BuildWhereClauseText( &sWhere, whereColumns );
	sStatement.Append( " WHERE " );
	sStatement.Append( sWhere );

	return BYieldingExecute( sStatement, sStatement );
}


//-----------------------------------------------------------------------------
// Purpose: Deletes this record's row in the table
// Input:	record - record to delete
//			whereColumns - columns to use when searching for this record
//-----------------------------------------------------------------------------
bool CSQLAccess::BYieldingDeleteRecord( const CRecordBase & record, const CColumnSet & whereColumns )
{
	Assert( whereColumns.GetRecordInfo() == record.GetPSchema()->GetRecordInfo() );
	if ( whereColumns.GetRecordInfo() != record.GetPSchema()->GetRecordInfo() )
		return false;

	ClearParams();
	AddRecordParameters( record, whereColumns );

	CFmtStr1024 sStatement, sWhere;
	BuildWhereClauseText( &sWhere, whereColumns );
	sStatement.sprintf( "DELETE FROM %s WHERE %s", record.GetPRecordInfo()->GetName(), (const char *)sWhere );

	uint32 unRowsAffected;
	if( !BYieldingExecute( sStatement, sStatement, &unRowsAffected ) )
		return false;

	return unRowsAffected > 0 || BInTransaction();
}


//-----------------------------------------------------------------------------
// Purpose: Adds bind parameters to the list based on a set of fields in a record
// Input:	record - record to insert
//			columnSet - The set of columns to add as params
//-----------------------------------------------------------------------------
void CSQLAccess::AddRecordParameters( const CRecordBase &record, const CColumnSet & columnSet )
{
	Assert( record.GetPSchema()->GetRecordInfo() == columnSet.GetRecordInfo() );
	if ( record.GetPSchema()->GetRecordInfo() != columnSet.GetRecordInfo() )
		return;

	FOR_EACH_COLUMN_IN_SET( columnSet, nColumnIndex )
	{
		const CColumnInfo &columnInfo = columnSet.GetColumnInfo( nColumnIndex );
		uint8 *pubData;
		uint32 cubData;
		DbgVerify( record.BGetField( columnSet.GetColumn( nColumnIndex ), &pubData, &cubData ) );
		EGCSQLType eType = columnInfo.GetType();
		CurrentQuery()->AddBindParamRaw( eType, pubData, cubData );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Deletes all records from a table
// Input:	iTable - table to wipe
// Output:	true if the operation was successful
// Note:	PERFORMANCE WARNING: this is slow on big tables, not intended for use
//				in production
//-----------------------------------------------------------------------------
bool CSQLAccess::BYieldingWipeTable( int iTable )
{
	// make a wipe operation
	CRecordInfo *pRecordInfo = GSchemaFull().GetSchema( iTable ).GetRecordInfo();

	char *pchBuf = GetPchTempTextBuffer();
	Q_snprintf( pchBuf, GetCchTempTextBuffer(), "DELETE FROM %s", pRecordInfo->GetName() );
	return BYieldingExecute( pchBuf, pchBuf );
}


//-----------------------------------------------------------------------------
// Purpose: Returns the current query to add stuff to, creating it if there isn't
//			already a current query
//-----------------------------------------------------------------------------
CGCSQLQuery *CSQLAccess::CurrentQuery()
{
	if( m_pCurrentQuery )
		return m_pCurrentQuery;

	m_pCurrentQuery = new CGCSQLQuery();
	return m_pCurrentQuery;
}


} // namespace GCSDK
