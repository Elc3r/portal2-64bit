#include "stdafx.h"

#include "msgprotobuf.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace GCSDK
{
#ifdef GC
	GCConVar cv_webapi_result_size_limit( "webapi_result_size_limit", "50000000" );
#endif

//-----------------------------------------------------------------------------
// Purpose: Sends a message and waits for a response
// Input:	steamIDTarget - The entity this message is going to
//			msgOut - The message to send
//			nTimeoutSec - Number of seconds to wait for a response
//			pMsgIn - Pointer to the message that will contain the response
//			eMsg - The type of message the response should be
// Returns:	True is the response was received, false otherwise. The contents
//	of pMsgIn will be valid only if the function returns true.
//-----------------------------------------------------------------------------
bool CGCJob::BYldSendMessageAndGetReply( CSteamID &steamIDTarget, CGCMsgBase &msgOut, uint nTimeoutSec, CGCMsgBase *pMsgIn, MsgType_t eMsg )
{
	IMsgNetPacket *pNetPacket = NULL;

	if ( !BYldSendMessageAndGetReply( steamIDTarget, msgOut, nTimeoutSec, &pNetPacket ) )
		return false;

	pMsgIn->SetPacket( pNetPacket );

	if ( pMsgIn->Hdr().m_eMsg != eMsg )
		return false;

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Sends a message and waits for a response
// Input:	steamIDTarget - The entity this message is going to
//			msgOut - The message to send
//			nTimeoutSec - Number of seconds to wait for a response
//			ppNetPackets - Pointer to a IMsgNetPacket pointer which will contain
//				the response
// Returns:	True is the response was received, false otherwise. *ppNetPacket
//	will point to a valid packet only if the function returns true.
//-----------------------------------------------------------------------------
bool CGCJob::BYldSendMessageAndGetReply( CSteamID &steamIDTarget, CGCMsgBase &msgOut, uint nTimeoutSec, IMsgNetPacket **ppNetPacket )
{
	msgOut.ExpectingReply( GetJobID() );

	if ( !m_pGC->BSendGCMsgToClient( steamIDTarget, msgOut ) )
		return false;

	SetJobTimeout( nTimeoutSec );
	return BYieldingWaitForMsg( ppNetPacket );
}

//-----------------------------------------------------------------------------
// Purpose: BYldSendMessageAndGetReply, ProtoBuf edition
//-----------------------------------------------------------------------------
bool CGCJob::BYldSendMessageAndGetReply( CSteamID &steamIDTarget, IProtoBufMsg &msgOut, uint nTimeoutSec, IProtoBufMsg *pMsgIn, MsgType_t eMsg )
{
	IMsgNetPacket *pNetPacket = NULL;

	if ( !BYldSendMessageAndGetReply( steamIDTarget, msgOut, nTimeoutSec, &pNetPacket ) )
		return false;

	pMsgIn->InitFromPacket( pNetPacket );

	if ( pMsgIn->GetEMsg() != eMsg )
		return false;

	return true;
}

bool CGCJob::BYldSendMessageAndGetReply( CSteamID &steamIDTarget, IProtoBufMsg &msgOut, uint nTimeoutSec, IMsgNetPacket **ppNetPacket )
{
	msgOut.ExpectingReply( GetJobID() );

	if ( !m_pGC->BSendGCMsgToClient( steamIDTarget, msgOut ) )
		return false;

	SetJobTimeout( nTimeoutSec );
	return BYieldingWaitForMsg( ppNetPacket );
}


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CGCWGJob::CGCWGJob( CGCBase *pGCBase ) 
: CGCJob( pGCBase ), 
	m_steamID( k_steamIDNil ),
	m_pWebApiFunc( NULL )
{
}


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CGCWGJob::~CGCWGJob()
{

}


//-----------------------------------------------------------------------------
// Purpose: Receive a k_EMsgWGRequest and manage keyvalues serialization/deserialization
//-----------------------------------------------------------------------------
bool CGCWGJob::BYieldingRunGCJob( IMsgNetPacket * pNetPacket )
{
	CGCMsg<MsgGCWGRequest_t> msg( pNetPacket );

	CUtlString strRequestName;
	KeyValuesAD pkvRequest( "request" );
	KeyValuesAD pkvResponse( "response" );

	m_steamID = CSteamID( msg.Body().m_ulSteamID );

	msg.BReadStr( &strRequestName );

	//deserialize KV
	m_bufRequest.Clear();
	m_bufRequest.Put( msg.PubReadCur(), msg.Body().m_cubKeyValues );
	KVPacker packer;
	if ( !packer.ReadAsBinary( pkvRequest, m_bufRequest ) )
	{
		AssertMsg( false, "Failed to deserialize key values from WG request" );
		CGCWGJobMgr::SendErrorMessage( msg, "Failed to deserialize key values from WG request", k_EResultInvalidParam );
		return false;
	}

	if( !BVerifyParams( msg, pkvRequest, m_pWebApiFunc ) )
		return false;

	bool bRet = BYieldingRunJobFromRequest( pkvRequest, pkvResponse );


	// request failed, set success for wg
	if ( pkvResponse->IsEmpty( "success" ) )
	{
		pkvResponse->SetInt( "success", bRet ? k_EResultOK : k_EResultFail );
	}

	// send response msg
	CGCWGJobMgr::SendResponse( msg, pkvResponse, bRet );

	return true;
}

bool CGCWGJob::BVerifyParams( const CGCMsg<MsgGCWGRequest_t> & msg, KeyValues *pkvRequest, const WebApiFunc_t * pWebApiFunc )
{
	// we've found the function; now validate the call
	for ( int i = 0; i < Q_ARRAYSIZE( pWebApiFunc->m_rgParams ); i++ )
	{
		if ( !pWebApiFunc->m_rgParams[i].m_pchParam )
			break;

		// just simple validation for now; make sure the key exists
		if ( !pWebApiFunc->m_rgParams[i].m_bOptional && !pkvRequest->FindKey( pWebApiFunc->m_rgParams[i].m_pchParam ) )
		{
			CGCWGJobMgr::SendErrorMessage( msg,
				CFmtStr( "Error: Missing parameter '%s' from web request '%s'\n", pWebApiFunc->m_rgParams[i].m_pchParam, pWebApiFunc->m_pchRequestName ),
				k_EResultInvalidParam	);
			EmitWarning( SPEW_GC, 2, "Error: Missing parameter '%s' from web request '%s'\n", pWebApiFunc->m_rgParams[i].m_pchParam, pWebApiFunc->m_pchRequestName );
			return false;
		}
	}

	return true;
}


void CGCWGJob::SetErrorMessage( KeyValues *pkvErr, const char *pchErrorMsg, int32 nResult )
{
	CGCWGJobMgr::SetErrorMessage( pkvErr, pchErrorMsg, nResult );
}


//-----------------------------------------------------------------------------
// CGCJobVerifySession - A job that asks steam if a given user is still connected
//  and cleans up the session if the user is gone
//-----------------------------------------------------------------------------
bool CGCJobVerifySession::BYieldingRunGCJob()
{
 	if ( !m_pGC->BYieldingLockSteamID( m_steamID ) )
		return false;

	m_pGC->YieldingRequestSession( m_steamID );

	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CWebAPIJob::CWebAPIJob( CGCBase *pGC, EWebAPIOutputFormat eDefaultOutputFormat ) 
: CGCJob( pGC ), m_eDefaultOutputFormat( eDefaultOutputFormat )
{
	m_pRequest = NULL;
	m_pResponse = NULL;
}


//-----------------------------------------------------------------------------
// Purpose: Destructor
//-----------------------------------------------------------------------------
CWebAPIJob::~CWebAPIJob()
{
	SAFE_DELETE( m_pRequest );
	SAFE_DELETE( m_pResponse );
}


//-----------------------------------------------------------------------------
// Purpose: Receive a k_EMsgWebAPIJobRequest and manage serialization/deserialization to 
// web request/response objects
//-----------------------------------------------------------------------------
bool CWebAPIJob::BYieldingRunJobFromMsg( IMsgNetPacket * pNetPacket )
{
	CProtoBufMsg<CMsgWebAPIRequest> msg( pNetPacket );

	m_pRequest = new CHTTPRequest();
	m_pResponse = new CHTTPResponse();

	bool bMsgParsedOK = msg.Body().has_api_key()
		&& msg.Body().has_interface_name()
		&& msg.Body().has_method_name()
		&& msg.Body().has_request()
		&& msg.Body().has_version();

	m_pRequest->DeserializeFromProtoBuf( msg.Body().request() );
	m_webAPIKey.DeserializeFromProtoBuf( msg.Body().api_key() );

	if ( bMsgParsedOK )
	{
		// parse the output type
		EWebAPIOutputFormat eOutputFormat = m_eDefaultOutputFormat; 
		const CHTTPRequestParam *pParamOutput = m_pRequest->GetGETParam( "format" ); 
		if ( !pParamOutput ) 
			pParamOutput = m_pRequest->GetPOSTParam( "format" ); 

		if  ( pParamOutput ) 
		{ 
			if ( Q_stricmp( pParamOutput->ToString(), "xml" ) == 0 ) 
				eOutputFormat = k_EWebAPIOutputFormat_XML; 
			else if ( Q_stricmp( pParamOutput->ToString(), "vdf" ) == 0 ) 
				eOutputFormat = k_EWebAPIOutputFormat_VDF; 
			else if ( Q_stricmp( pParamOutput->ToString(), "json" ) == 0 ) 
				eOutputFormat = k_EWebAPIOutputFormat_JSON; 
		} 

		CWebAPIResponse webAPIResponse;
		bool bSuccess = BYieldingRunJobFromAPIRequest( msg.Body().interface_name().c_str(), msg.Body().method_name().c_str(), msg.Body().version(), m_pRequest, m_pResponse, &webAPIResponse );

		if ( bSuccess ) 
		{ 
			VPROF_BUDGET( "WebAPI - Emitting result", VPROF_BUDGETGROUP_STEAM );
			m_pResponse->SetStatusCode( webAPIResponse.GetStatusCode() ); 
			m_pResponse->SetExpirationHeaderDeltaFromNow( webAPIResponse.GetExpirationSeconds() ); 
			if( webAPIResponse.GetLastModified() )
				m_pResponse->SetHeaderTimeValue( "last-modified", webAPIResponse.GetLastModified() );

			// only emit the body if this response code is allowed to have a body
			if( CHTTPUtil::BStatusCodeAllowsBody( webAPIResponse.GetStatusCode() ) )
			{
				if( !webAPIResponse.BEmitFormattedOutput( eOutputFormat, *m_pResponse->GetBodyBuffer(), (size_t)cv_webapi_result_size_limit.GetInt() ) )
				{
					// see if we ran out of space
					if( m_pResponse->GetBodyBuffer()->TellMaxPut() > cv_webapi_result_size_limit.GetInt() ) 
					{
						CUtlVector< CUtlString > vecParams;

						switch( m_pRequest->GetEHTTPMethod() )
						{
						case k_EHTTPMethodGET:
							FOR_EACH_VEC( m_pRequest->GetGETParamVector(), nParam )
							{
								vecParams.AddToTail( CFmtStr( "%s=%s", m_pRequest->GetGETParamVector()[nParam].GetName(), m_pRequest->GetGETParamVector()[nParam].GetPubData() ).Access() );
							}
							break;
						case k_EHTTPMethodPOST:
							FOR_EACH_VEC( m_pRequest->GetPOSTParamVector(), nParam )
							{
								vecParams.AddToTail( CFmtStr( "%s=%s", m_pRequest->GetPOSTParamVector()[nParam].GetName(), m_pRequest->GetPOSTParamVector()[nParam].GetPubData() ).Access() );
							}
							break;

						}

						GGCBase()->PostAlert( k_EAlertTypeInfo, false, CFmtStr( "WebAPI request %s failed to emit because it exceeded %d characters", m_pRequest->GetURL(), cv_webapi_result_size_limit.GetInt() ), &vecParams );
					}
					else
					{
						EmitWarning( SPEW_GC, LOG_ALWAYS, "WebAPI request %s failed to emit for unknown reason\n", m_pRequest->GetURL() );
					}
				}
				switch( eOutputFormat ) 
				{ 
				case k_EWebAPIOutputFormat_JSON: 
					m_pResponse->SetResponseHeaderValue( "content-type",  "application/json; charset=UTF-8" ); 
					break; 
				case k_EWebAPIOutputFormat_XML: 
					m_pResponse->SetResponseHeaderValue( "content-type", "text/xml; charset=UTF-8" ); 
					break; 
				case k_EWebAPIOutputFormat_VDF: 
					m_pResponse->SetResponseHeaderValue( "content-type", "text/vdf; charset=UTF-8" ); 
					break; 
				default: 
					break; 
				} 
			}
			else
			{
				AssertMsg1( webAPIResponse.GetRootValue() == NULL, "Response HTTP status code %s doesn't allow a body, but one was present", webAPIResponse.GetStatusCode() );
			}
		} 
		else
		{
			// Response may have been partially filled in, but is invalid, through it out and recreate for error response.
			SAFE_DELETE( m_pResponse );
			m_pResponse = new CHTTPResponse();
			m_pResponse->SetStatusCode( k_EHTTPStatusCode500InternalServerError );
		}
	}
	else
	{
		m_pResponse->SetStatusCode( k_EHTTPStatusCode500InternalServerError );
	}

	{
		VPROF_BUDGET( "WebAPI - sending result", VPROF_BUDGETGROUP_STEAM );
		CProtoBufMsg<CMsgHttpResponse> msgResponse( k_EGCMsgGenericReply, msg );
		m_pResponse->SerializeIntoProtoBuf( msgResponse.Body() );
		m_pGC->BSendSystemMessage( msgResponse );
	}

	return true;
}

void CWebAPIJob::AddLocalizedString( CWebAPIValues *pOutDefn, const char *pchFieldName, const char *pchKeyName, ELanguage eLang, bool bReturnTokenIfNotFound )
{
	// NULL keys we just skip
	if( !pchKeyName )
		return;

	const char *pchValue;
	if( eLang == k_Lang_None )
	{
		pchValue = pchKeyName;
	}
	else
	{
		pchValue = GGCBase()->LocalizeToken( pchKeyName, eLang, bReturnTokenIfNotFound );
	}

	if( pchValue )
	{
		pOutDefn->CreateChildObject( pchFieldName )->SetStringValue( pchValue );
	}
}





} // namespace GCSDK
