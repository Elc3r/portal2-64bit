//============ Copyright Valve Corporation, All rights reserved. ==============//
//
// Purpose: 
//
//=============================================================================//
#include "cbase.h"
#include "dota_gc.h"
#include "dota_gcjob_news.h"
#include "dota_shareddefs.h"
#include "stats_schema.h"
#include "kvpacker.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;


#define AUTHED_NEWS

//-----------------------------------------------------------------------------
// Purpose: Sends user back details about a particular game
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobGetNews : public CGCDOTAJob
{
public:
	CGCJobGetNews( CGCDOTA *pGC ) : CGCDOTAJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CGCMsg<MsgGCGetNews_t> msg( pNetPacket );

		// if the GC is busy, wait until a reasonable number of outgoing webapi jobs are running before we continue
		GJobCur().BYieldingThrottle( k_EJobThrottleWebAPIOutgoing );

#ifdef AUTHED_NEWS
		CSteamAPIRequest apiReq( k_EHTTPMethodGET, "ISteamNews", "GetNewsForAppAuthed", 1 );
		
		apiReq.SetGETParamString( "key", GGCDOTA()->GetSteamAPIKey() );
#else
		CSteamAPIRequest apiReq( k_EHTTPMethodGET, "ISteamNews", "GetNewsForApp", 1 );
#endif
		apiReq.SetGETParamUInt32( "appid", msg.Body().m_unAppID );


		CHTTPResponse apiResponse;
		if ( !GGCDOTA()->BYieldingSendHTTPRequest( &apiReq, &apiResponse ) )
		{
			EmitError( SPEW_GC, "Web call to %s did not get a response.\n", apiReq.GetURL() );
			return false;
		}

		KeyValuesAD pKVResponse( "response" );
		pKVResponse->UsesEscapeSequences( true );
		pKVResponse->LoadFromBuffer( "webResponse", *apiResponse.GetBodyBuffer() );

		
		/*
		EmitInfo( SPEW_GC, SPEW_ALWAYS, 4, "Got news response.\n" );
		RecursiveDumpKV( pKVResponse );
		
		CUtlBuffer *pBuf = apiResponse.GetBodyBuffer();
		pBuf->SeekGet( CUtlBuffer::SEEK_HEAD, 0 );
		EmitInfo( SPEW_GC, SPEW_ALWAYS, 4, "apiResponse buffer size: %d\n", pBuf->Size() );						
		char szBuffer[2048];
		for ( int i = 0; i < pBuf->Size(); i++ )
		{			
			pBuf->GetLine( szBuffer, 2048 );
			EmitInfo( SPEW_GC, SPEW_ALWAYS, 4, "%s", szBuffer );
		}
		*/
/*
		for ( KeyValues *pItems = pKVResponse->GetFirstSubKey(); pItems; pItems = pItems->GetNextKey() )
		{
			if ( !Q_stricmp( pItems->GetName(), "newsitems" ) )
			{
				for ( KeyValues *pItem = pItems->GetFirstSubKey(); pItem; pItem = pItem->GetNextKey() )
				{
					if ( !Q_stricmp( pItem->GetName(), "newsitem" ) )
					{
						for ( KeyValues *pStory = pItem->GetFirstSubKey(); pStory; pStory = pStory->GetNextKey() )
						{
							uint64 unNewsID = pStory->GetUint64( "gid" );
							EmitInfo( SPEW_GC, 4, 4, "%I64d", unNewsID );
						}
					}
				}
			}
		}
		*/

		CUtlBuffer bufResponse;
		KVPacker packer;
		if ( packer.WriteAsBinary( pKVResponse, bufResponse ) )
		{
			GCSDK::CGCMsg<MsgGCNewsReponse_t> msgResponse( k_EMsgGCNewsResponse );
			msgResponse.AddVariableLenData( bufResponse.Base(), bufResponse.TellPut() );
			msgResponse.Body().m_cMsgLen = bufResponse.TellPut();
			GGCDOTA()->BReplyToMessage( msgResponse, msg );
		}

		return true;
	}
};

GC_REG_JOB( CGCDOTA, CGCJobGetNews, "CGCJobGetNews", k_EMsgGCGetNews, k_EServerTypeGC );