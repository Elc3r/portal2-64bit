//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: WG handlers for the TF GC
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "tf_gc.h"
#include "gcsdk/string_misc.h"
#include "rtime.h"
#include "tier1/netadr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;



//-----------------------------------------------------------------------------
// Purpose: Processes a ServerBrowser_BlacklistServer message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobServerBrowser_BlacklistServer : public CGCTFJob
{
public:
	CGCJobServerBrowser_BlacklistServer( CGCTF *pGC ) : CGCTFJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobServerBrowser_BlacklistServer::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg< MsgGCServerBrowser_Server_t > msg( pNetPacket );

	CSteamID steamID( msg.Hdr().m_ulSteamID );
	if ( !steamID.BIndividualAccount() )
	{
		return false;
	}

	const char *pchQuery = "IF( NOT EXISTS( SELECT * from BlacklistServer WHERE AccountID = ? AND IP = ? AND Port = ? ) ) "
		"BEGIN "
		"  INSERT INTO BlacklistServer ( AccountID, IP, Port, Source, Timestamp ) "
		"      VALUES( ?, ?, ?, ?, ? ) "
		"END ";

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( steamID.GetAccountID() );
	sqlAccess.AddBindParam( (int32)msg.Body().m_unIP ); // int32 because SQL doesn't have unsigned types
	sqlAccess.AddBindParam( (int16)msg.Body().m_usPort ); // int16 because SQL doesn't have unsigned types
	sqlAccess.AddBindParam( steamID.GetAccountID() );
	sqlAccess.AddBindParam( (int32)msg.Body().m_unIP ); // int32 because SQL doesn't have unsigned types
	sqlAccess.AddBindParam( (int16)msg.Body().m_usPort ); // int16 because SQL doesn't have unsigned types
	sqlAccess.AddBindParam( msg.Body().m_ubSource );
	sqlAccess.AddBindParam( CRTime::RTime32TimeCur() );

	sqlAccess.BYieldingExecute( "Upsert Blacklist", pchQuery );

	return true;
}

GC_REG_JOB( CGCTF, CGCJobServerBrowser_BlacklistServer, "CGCJobServerBrowser_BlacklistServer", k_EMsgGCServerBrowser_BlacklistServer, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Processes a ServerBrowser_FavoriteServer message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobServerBrowser_FavoriteServer : public CGCTFJob
{
public:
	CGCJobServerBrowser_FavoriteServer( CGCTF *pGC ) : CGCTFJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobServerBrowser_FavoriteServer::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg< MsgGCServerBrowser_Server_t > msg( pNetPacket );

	CSteamID steamID( msg.Hdr().m_ulSteamID );
	if ( !steamID.BIndividualAccount() )
	{
		return false;
	}

	const char *pchQuery = "IF( NOT EXISTS( SELECT * from FavoriteServer WHERE AccountID = ? AND IP = ? AND Port = ? ) ) "
		"BEGIN "
		"  INSERT INTO FavoriteServer ( AccountID, IP, Port, Source, Timestamp ) "
		"      VALUES( ?, ?, ?, ?, ? ) "
		"END ";

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( steamID.GetAccountID() );
	sqlAccess.AddBindParam( (int32)msg.Body().m_unIP ); // int32 because SQL doesn't have unsigned types
	sqlAccess.AddBindParam( (int16)msg.Body().m_usPort ); // int16 because SQL doesn't have unsigned types
	sqlAccess.AddBindParam( steamID.GetAccountID() );
	sqlAccess.AddBindParam( (int32)msg.Body().m_unIP ); // int32 because SQL doesn't have unsigned types
	sqlAccess.AddBindParam( (int16)msg.Body().m_usPort ); // int16 because SQL doesn't have unsigned types
	sqlAccess.AddBindParam( msg.Body().m_ubSource );
	sqlAccess.AddBindParam( CRTime::RTime32TimeCur() );

	sqlAccess.BYieldingExecute( "Upsert Favorite", pchQuery );

	return true;
}

GC_REG_JOB( CGCTF, CGCJobServerBrowser_FavoriteServer, "CGCJobServerBrowser_FavoriteServer", k_EMsgGCServerBrowser_FavoriteServer, k_EServerTypeGC );

