//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "stdafx.h"


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace GCSDK
{
//----------------------------------------------------------------------------
// Purpose: Constructor. 
//----------------------------------------------------------------------------
// create queries on the heap with Alloc
CGCSQLQuery::CGCSQLQuery()
{

}

//----------------------------------------------------------------------------
// Purpose: Destructor. 
//----------------------------------------------------------------------------
CGCSQLQuery::~CGCSQLQuery()
{
	// free all the data
	ClearParams();
}


//----------------------------------------------------------------------------
// Purpose: Allocates a bit of memory for the parameter and adds it to the list
//----------------------------------------------------------------------------
void CGCSQLQuery::AddBindParamRaw( EGCSQLType eType, const byte *pubData, uint32 cubData )
{
	Assert( m_vecParams.Count() < k_cMaxBindParams );
	if( m_vecParams.Count() >= k_cMaxBindParams )
		return;

	GCSQLBindParam_t param;
	param.m_eType = eType;
	param.m_cubData = cubData;
	if ( cubData )
	{
		param.m_pubData = (byte *)PvAlloc( cubData );
		memcpy( param.m_pubData, pubData, cubData );
	}
	else 
		param.m_pubData = NULL;

	m_vecParams.AddToTail( param );
}


//----------------------------------------------------------------------------
// Purpose: frees all the bind params
//----------------------------------------------------------------------------
void CGCSQLQuery::ClearParams()
{
	FOR_EACH_VEC( m_vecParams, i )
	{
		if( m_vecParams[i].m_pubData )
			FreePv( m_vecParams[i].m_pubData );
	}
	m_vecParams.RemoveAll();
}


//----------------------------------------------------------------------------
// Purpose: Constructor. 
//----------------------------------------------------------------------------
// create queries on the heap with Alloc
CGCSQLQueryGroup::CGCSQLQueryGroup()
: m_pResults( NULL ) 
{

}


//----------------------------------------------------------------------------
// Purpose: Sets the result pointer
//----------------------------------------------------------------------------
CGCSQLQueryGroup::~CGCSQLQueryGroup()
{
	// free all the data
	Clear();

	if( m_pResults )
		m_pResults->Destroy();
}


//----------------------------------------------------------------------------
// Purpose: Adds a new query to the group
//----------------------------------------------------------------------------
void CGCSQLQueryGroup::AddQuery( CGCSQLQuery *pQuery )
{
	m_vecQueries.AddToTail( pQuery );
}


//----------------------------------------------------------------------------
// Purpose: Sets the name (file and line) for the group
//----------------------------------------------------------------------------
void CGCSQLQueryGroup::SetName( const char *sName )
{
	m_sName = sName;
}


//----------------------------------------------------------------------------
// Purpose: clears all the queries in the query group and resets its name
//----------------------------------------------------------------------------
void CGCSQLQueryGroup::Clear()
{
	m_vecQueries.PurgeAndDeleteElements();
	m_sName = "";
}


//----------------------------------------------------------------------------
// Purpose: Sets the result pointer
//----------------------------------------------------------------------------
void CGCSQLQueryGroup::SetResults( IGCSQLResultSetList *pResults ) 
{ 
	if( m_pResults )
		m_pResults->Destroy();
	m_pResults = pResults; 
}



} // namespace GCSDK

