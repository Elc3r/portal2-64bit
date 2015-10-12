//====== Copyright © 1996-2010, Valve Corporation, All rights reserved. =======
//
// Purpose: HTTP related enums and objects, stuff that both clients and server use should go here
//
//=============================================================================

#include "stdafx.h"
#include <time.h>

#include "msgprotobuf.h"
#include "rtime.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//-----------------------------------------------------------------------------
// Purpose: Check if the given status code is one that by spec allows a body, or is
//          one that "MUST NOT" include an entity body
//-----------------------------------------------------------------------------
bool CHTTPUtil::BStatusCodeAllowsBody( EHTTPStatusCode eHTTPStatus )
{
	switch( eHTTPStatus )
	{
	case k_EHTTPStatusCode100Continue:
	case k_EHTTPStatusCode101SwitchingProtocols:
	case k_EHTTPStatusCode204NoContent:
	case k_EHTTPStatusCode205ResetContent:
	case k_EHTTPStatusCode304NotModified:
		return false;

	default:
		break;
	}

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Wrapper to ease use of Steam Web APIs
//-----------------------------------------------------------------------------
CSteamAPIRequest::CSteamAPIRequest( EHTTPMethod eMethod, const char *pchInterface, const char *pchMethod, int nVersion ) :
	CHTTPRequest( eMethod, "api.steampowered.com", CFmtStr( "/%s/%s/v%04d/", pchInterface, pchMethod, nVersion ) )
{
	if ( k_EHTTPMethodPOST == eMethod )
	{
		SetPOSTParamString( "format", "vdf" );
		SetPOSTParamString( "key", GGCBase()->GetSteamAPIKey() );
	}
	else
	{
		SetGETParamString( "format", "vdf" );
		SetGETParamString( "key", GGCBase()->GetSteamAPIKey() );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Construct a request object, it's invalid until data is setup
//-----------------------------------------------------------------------------
CHTTPRequest::CHTTPRequest() :
m_eRequestMethod( k_EHTTPMethodInvalid )
{
	Init();
}


//-----------------------------------------------------------------------------
// Purpose: Common init code
//-----------------------------------------------------------------------------
void CHTTPRequest::Init()
{
	m_pkvRequestHeaders = new KeyValues( "RequestHeaders" );
	m_eRequestMethod = k_EHTTPMethodInvalid;

	// Default URL
	m_strURL = "/";
}


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CHTTPRequest::CHTTPRequest( EHTTPMethod eMethod, const char *pchHost, const char *pchRelativeURL )
{
	Init();

	SetEHTTPMethod( eMethod );
	SetHostname( pchHost );
	SetURL( pchRelativeURL );
}


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CHTTPRequest::CHTTPRequest( EHTTPMethod eMethod, const char *pchAbsoluteURL )
{
	Init();

	SetEHTTPMethod( eMethod );

	// We need to break the URL down into host + relativeURL
	const char *pchHost = Q_strstr( pchAbsoluteURL, "://" );
	if ( pchHost )
	{
		// Skip past protocol
		pchHost += 3;

		// Find the next /, that is the beginning of the actual URL
		char *pchURL = Q_strstr( pchHost, "/");
		if ( !pchURL )
		{
			// No URL specified after host? just default to / then.
			SetURL( "/" );
		}
		else
		{
			SetURL( pchURL );
		}

		// If we found a URL only set upto that, otherwise set everything as host
		if ( pchURL )
			SetHostnameDirect( pchHost, pchURL-pchHost );
		else
			SetHostname( pchHost );
	}
	else
	{
		AssertMsg( false, "Bad absolute URL to CHTTPRequest constructor, must start with protocol://" );
		EmitError( SPEW_GC, "Bad absolute URL to CHTTPRequest constructor, must start with protocol://" );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CHTTPRequest::~CHTTPRequest()
{
	if ( m_pkvRequestHeaders )
		m_pkvRequestHeaders->deleteThis();

	m_pkvRequestHeaders = NULL;
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a GET parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
const CHTTPRequestParam *CHTTPRequest::GetGETParam( const char *pchGetParamName, bool bMatchCase ) const
{
	FOR_EACH_VEC( m_vecGetParams, i )
	{
		const CHTTPRequestParam &param = m_vecGetParams[i];
		if ( bMatchCase )
		{
			if ( Q_strcmp( param.GetName(), pchGetParamName ) == 0 )
				return &param;
		}
		else
		{
			if ( Q_stricmp( param.GetName(), pchGetParamName ) == 0 )
				return &param;
		}
	}

	return NULL;
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a GET parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
const char *CHTTPRequest::GetGETParamString( const char *pchGetParamName, const char *pchDefault, bool bMatchCase ) const
{
	const CHTTPRequestParam *pParam = GetGETParam( pchGetParamName, bMatchCase );
	if ( !pParam )
		return pchDefault;

	return pParam->ToString();
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a GET parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
bool CHTTPRequest::GetGETParamBool( const char *pchGetParamName, bool bDefault, bool bMatchCase ) const
{
	const CHTTPRequestParam *pParam = GetGETParam( pchGetParamName, bMatchCase );
	if ( !pParam )
		return bDefault;

	return (pParam->ToInt32() != 0);
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a GET parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
int32 CHTTPRequest::GetGETParamInt32( const char *pchGetParamName, int32 nDefault, bool bMatchCase ) const
{
	const CHTTPRequestParam *pParam = GetGETParam( pchGetParamName, bMatchCase );
	if ( !pParam )
		return nDefault;

	return pParam->ToInt32();
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a GET parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
uint32 CHTTPRequest::GetGETParamUInt32( const char *pchGetParamName, uint32 unDefault, bool bMatchCase ) const
{
	const CHTTPRequestParam *pParam = GetGETParam( pchGetParamName, bMatchCase );
	if ( !pParam )
		return unDefault;

	return pParam->ToUInt32();
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a GET parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
int64 CHTTPRequest::GetGETParamInt64( const char *pchGetParamName, int64 nDefault, bool bMatchCase ) const
{
	const CHTTPRequestParam *pParam = GetGETParam( pchGetParamName, bMatchCase );
	if ( !pParam )
		return nDefault;

	return pParam->ToInt64();
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a GET parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
uint64 CHTTPRequest::GetGETParamUInt64( const char *pchGetParamName, uint64 unDefault, bool bMatchCase ) const
{
	const CHTTPRequestParam *pParam = GetGETParam( pchGetParamName, bMatchCase );
	if ( !pParam )
		return unDefault;

	return pParam->ToUInt64();
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a GET parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
float CHTTPRequest::GetGETParamFloat( const char *pchGetParamName, float fDefault, bool bMatchCase ) const
{
	const CHTTPRequestParam *pParam = GetGETParam( pchGetParamName, bMatchCase );
	if ( !pParam )
		return fDefault;

	return pParam->ToFloat();
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a POST parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
const CHTTPRequestParam *CHTTPRequest::GetPOSTParam( const char *pchPostParamName, bool bMatchCase ) const
{
	FOR_EACH_VEC( m_vecPostParams, i )
	{
		const CHTTPRequestParam &param = m_vecPostParams[i];
		if ( bMatchCase )
		{
			if ( Q_strcmp( param.GetName(), pchPostParamName ) == 0 )
				return &param;
		}
		else
		{
			if ( Q_stricmp( param.GetName(), pchPostParamName ) == 0 )
				return &param;
		}
	}

	return NULL;
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a POST parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
const char *CHTTPRequest::GetPOSTParamString( const char *pchGetParamName, const char *pchDefault, bool bMatchCase ) const
{
	const CHTTPRequestParam *pParam = GetPOSTParam( pchGetParamName, bMatchCase );
	if ( !pParam )
		return pchDefault;

	return pParam->ToString();
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a POST parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
bool CHTTPRequest::GetPOSTParamBool( const char *pchGetParamName, bool bDefault, bool bMatchCase ) const
{
	const CHTTPRequestParam *pParam = GetPOSTParam( pchGetParamName, bMatchCase );
	if ( !pParam )
		return bDefault;

	return (pParam->ToInt32() != 0);
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a POST parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
int32 CHTTPRequest::GetPOSTParamInt32( const char *pchGetParamName, int32 nDefault, bool bMatchCase ) const
{
	const CHTTPRequestParam *pParam = GetPOSTParam( pchGetParamName, bMatchCase );
	if ( !pParam )
		return nDefault;

	return pParam->ToInt32();
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a POST parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
uint32 CHTTPRequest::GetPOSTParamUInt32( const char *pchGetParamName, uint32 unDefault, bool bMatchCase ) const
{
	const CHTTPRequestParam *pParam = GetPOSTParam( pchGetParamName, bMatchCase );
	if ( !pParam )
		return unDefault;

	return pParam->ToUInt32();
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a POST parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
int64 CHTTPRequest::GetPOSTParamInt64( const char *pchGetParamName, int64 nDefault, bool bMatchCase ) const
{
	const CHTTPRequestParam *pParam = GetPOSTParam( pchGetParamName, bMatchCase );
	if ( !pParam )
		return nDefault;

	return pParam->ToInt64();
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a POST parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
uint64 CHTTPRequest::GetPOSTParamUInt64( const char *pchGetParamName, uint64 unDefault, bool bMatchCase ) const
{
	const CHTTPRequestParam *pParam = GetPOSTParam( pchGetParamName, bMatchCase );
	if ( !pParam )
		return unDefault;

	return pParam->ToUInt64();
}


//-----------------------------------------------------------------------------
// Purpose: Get the value of a POST parameter, this is case-insensitive by default.
//-----------------------------------------------------------------------------
float CHTTPRequest::GetPOSTParamFloat( const char *pchGetParamName, float fDefault, bool bMatchCase ) const
{
	const CHTTPRequestParam *pParam = GetPOSTParam( pchGetParamName, bMatchCase );
	if ( !pParam )
		return fDefault;

	return pParam->ToFloat();
}


//-----------------------------------------------------------------------------
// Purpose: Add a GET param to the request
//-----------------------------------------------------------------------------
void CHTTPRequest::SetGETParamRaw( const char *pchGetParamName, uint8 *pData, uint32 cubDataLen )
{
	// See if it already exists, and overwrite then (case sensitive!)
	CHTTPRequestParam *pParam = (CHTTPRequestParam *)GetGETParam( pchGetParamName, true );
	if ( !pParam )
	{
		// Add a new one then
		int iIndex = m_vecGetParams.AddToTail();
		pParam = &m_vecGetParams[iIndex];
	}

	pParam->SetName( pchGetParamName );
	pParam->SetRawData( pData, cubDataLen );
}


//-----------------------------------------------------------------------------
// Purpose: Add a POST param to the request given a string for the name and value
//-----------------------------------------------------------------------------
void CHTTPRequest::SetPOSTParamRaw( const char *pchPostParamName, uint8 *pData, uint32 cubDataLen )
{
	// See if it already exists, and overwrite then (case sensitive!)
	CHTTPRequestParam *pParam = (CHTTPRequestParam *)GetPOSTParam( pchPostParamName, true );
	if ( !pParam )
	{
		// Add a new one then
		int iIndex = m_vecPostParams.AddToTail();
		pParam = &m_vecPostParams[iIndex];
	}

	pParam->SetName( pchPostParamName );
	pParam->SetRawData( pData, cubDataLen );
}


//-----------------------------------------------------------------------------
// Purpose: Fetch a request header by header name and convert it to a time value
// This is just a helpful wrapper of GetRequestHeaderValue that deals with
// parsing the time value
//-----------------------------------------------------------------------------
RTime32 CHTTPRequest::GetRequestHeaderTimeValue( const char *pchRequestHeaderName, RTime32 rtDefault )
{
	const char *pchValue = GetRequestHeaderValue( pchRequestHeaderName );
	if( !pchValue )
		return rtDefault;

	return CRTime::RTime32FromHTTPDateString( pchValue );
}


//-----------------------------------------------------------------------------
// Purpose: Set the body data for the request
//-----------------------------------------------------------------------------
bool CHTTPRequest::BSetBodyData( uint8 *pubData, int cubData ) 
{ 
	m_bufBody.Clear(); 
	m_bufBody.Put( pubData, cubData ); 
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: writes the request into a protobuf for use in messages
//-----------------------------------------------------------------------------
void CHTTPRequest::SerializeIntoProtoBuf( CMsgHttpRequest & request ) const
{
	request.set_request_method( m_eRequestMethod );
	request.set_hostname( m_strHostname );
	request.set_url( m_strURL );

	KeyValues *pkvRequestHeader = m_pkvRequestHeaders->GetFirstSubKey();
	while( pkvRequestHeader )
	{
		const char *pchName = pkvRequestHeader->GetName();
		const char *pchValue = pkvRequestHeader->GetString();

		if ( pchName && pchValue )
		{
			CMsgHttpRequest_RequestHeader *pHeader = request.add_headers();
			pHeader->set_name( pchName );
			pHeader->set_value( pchValue );
		}
		pkvRequestHeader = pkvRequestHeader->GetNextKey();
	}

	// Add the query string on the end of the URI
	FOR_EACH_VEC( m_vecGetParams, i )
	{
		CMsgHttpRequest_QueryParam *pParam = request.add_get_params();
		pParam->set_name( m_vecGetParams[i].GetName() );
		pParam->set_value( m_vecGetParams[i].GetPubData(), m_vecGetParams[i].GetCubData() );
	}

	// Not add the POST params
	FOR_EACH_VEC( m_vecPostParams, i )
	{
		CMsgHttpRequest_QueryParam *pParam = request.add_post_params();
		pParam->set_name( m_vecPostParams[i].GetName() );
		pParam->set_value( m_vecPostParams[i].GetPubData(), m_vecPostParams[i].GetCubData() );
	}

	if( m_bufBody.TellPut() > 0 )
	{
		request.set_body( m_bufBody.Base(), m_bufBody.TellPut() );
	}
}



//-----------------------------------------------------------------------------
// Purpose: reads the request out of a protobuf from a message
//-----------------------------------------------------------------------------
void CHTTPRequest::DeserializeFromProtoBuf( const CMsgHttpRequest & request )
{
	m_eRequestMethod = (EHTTPMethod)request.request_method();
	m_strHostname = request.hostname().c_str();
	m_strURL = request.url().c_str();
	
	for( int i=0; i < request.headers_size(); ++i )
	{
		m_pkvRequestHeaders->SetString( request.headers( i ).name().c_str(), request.headers( i ).value().c_str() );
	}

	for( int i=0; i < request.get_params_size(); ++i )
	{
		int iVec = m_vecGetParams.AddToTail();
		m_vecGetParams[iVec].SetName( request.get_params( i ).name().c_str() );
		m_vecGetParams[iVec].SetRawData( (uint8*)request.get_params( i ).value().data(), request.get_params( i ).value().size() );
	}

	for( int i=0; i < request.post_params_size(); ++i )
	{
		int iVec = m_vecPostParams.AddToTail();
		m_vecPostParams[iVec].SetName( request.post_params( i ).name().c_str() );
		m_vecPostParams[iVec].SetRawData( (uint8*)request.post_params( i ).value().data(), request.post_params( i ).value().size() );
	}

	if( request.has_body() )
	{
		m_bufBody.Put( request.body().data(), request.body().size() );
	}
}


#ifdef DBGFLAG_VALIDATE
//-----------------------------------------------------------------------------
// Purpose: Run a global validation pass on all of our data structures and memory
//			allocations.
//-----------------------------------------------------------------------------
void CHTTPRequest::Validate( CValidator &validator, const char *pchName )
{
	VALIDATE_SCOPE();

	ValidatePtr( m_pkvRequestHeaders );
	ValidateObj( m_vecGetParams );
	FOR_EACH_VEC( m_vecGetParams, i )
	{
		ValidateObj( m_vecGetParams[i] );
	}
	ValidateObj( m_vecPostParams );
	FOR_EACH_VEC( m_vecPostParams, i )
	{
		ValidateObj( m_vecPostParams[i] );
	}
	ValidateObj( m_strURL );
	ValidateObj( m_bufBody );
	ValidateObj( m_strHostname );

	// We don't validate m_pClientConnection because it will get itself as it's above us in the hierarchy for validation
}
#endif // DBGFLAG_VALIDATE


//-----------------------------------------------------------------------------
// Purpose: Construct a response object, it defaults to being a 500 internal server error response
//-----------------------------------------------------------------------------
CHTTPResponse::CHTTPResponse() : 
m_bufBody( 1024, 0, CUtlBuffer::TEXT_BUFFER | CUtlBuffer::CONTAINS_CRLF ), // grow in 1k increments, but 0 default since many responses have no body
m_eStatusCode( k_EHTTPStatusCode500InternalServerError )
{
	m_pkvResponseHeaders = new KeyValues( "ResponseHeaders" );
}


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CHTTPResponse::~CHTTPResponse() 
{
	if ( m_pkvResponseHeaders )
		m_pkvResponseHeaders->deleteThis();

	m_pkvResponseHeaders = NULL;
}

//-----------------------------------------------------------------------------
// Purpose: Sets the "expiration" response header to a given number of seconds 
// ahead or behind the current time.  You can set the Expires header directly as well,
// this is just a helper so you don't have to deal with time formatting.
//-----------------------------------------------------------------------------
void CHTTPResponse::SetExpirationHeaderDeltaFromNow( int32 nSecondsFromNow )
{
	time_t rawtime;
	time( &rawtime );
	rawtime += nSecondsFromNow;
	SetHeaderTimeValue( "expires", rawtime );
}


//-----------------------------------------------------------------------------
// Purpose: Formats a time value and sets it as a header. This is a helper so
// you don't have to deal with time formatting
//-----------------------------------------------------------------------------
void CHTTPResponse::SetHeaderTimeValue( const char *pchHeaderName, RTime32 rtTimestamp )
{
	char rgchDate[128];
	struct tm tmStruct;
	Plat_gmtime( rtTimestamp, &tmStruct );
	DbgVerify( strftime( rgchDate, 128, "%a, %d %b %Y %H:%M:%S GMT", &tmStruct ) );
	SetResponseHeaderValue( pchHeaderName, rgchDate );
}


//-----------------------------------------------------------------------------
// Purpose: Serializes the response into a message object (for proxying between
// back-end Steam servers).
//-----------------------------------------------------------------------------
void CHTTPResponse::SerializeIntoProtoBuf( CMsgHttpResponse & response ) const
{
	MEM_ALLOC_CREDIT();
	response.set_status_code( m_eStatusCode );

	FOR_EACH_VALUE( m_pkvResponseHeaders, pkvRequestHeader )
	{
		const char *pchName = pkvRequestHeader->GetName();
		const char *pchValue = pkvRequestHeader->GetString();

		if ( pchName && pchValue )
		{
			CMsgHttpResponse_ResponseHeader *pHeader = response.add_headers();
			pHeader->set_name( pchName );
			pHeader->set_value( pchValue );
		}
	}

	if( m_bufBody.TellPut() > 0 )
		response.set_body( m_bufBody.Base(), m_bufBody.TellPut() );
}


//-----------------------------------------------------------------------------
// Purpose: Deserializes the response from a message object (for proxying between
// back-end Steam servers).
//-----------------------------------------------------------------------------
void CHTTPResponse::DeserializeFromProtoBuf( const CMsgHttpResponse & response )
{
	m_eStatusCode = (EHTTPStatusCode)response.status_code();

	for( int i=0; i<response.headers_size(); i++ )
	{
		m_pkvResponseHeaders->SetString( response.headers(i).name().c_str(), response.headers(i).value().c_str() );
	}

	if( response.has_body() )
		m_bufBody.Put( response.body().data(), response.body().size() );
}


#ifdef DBGFLAG_VALIDATE
//-----------------------------------------------------------------------------
// Purpose: Run a global validation pass on all of our data structures and memory
//			allocations.
//-----------------------------------------------------------------------------
void CHTTPResponse::Validate( CValidator &validator, const char *pchName )
{
	VALIDATE_SCOPE();

	ValidatePtr( m_pkvResponseHeaders );
	ValidateObj( m_bufBody );
}
#endif // DBGFLAG_VALIDATE
