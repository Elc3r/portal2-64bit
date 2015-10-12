//========= Copyright 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "gcswarm.h"
#include "swarm_gcmessages.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

extern void InitGCSwarmMessageTypes();

CGCSwarm g_GCSwarm;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CGCSwarm, IGameCoordinator, GAMECOORDINATOR_INTERFACE_VERSION, g_GCSwarm );


//-----------------------------------------------------------------------------
// Purpose: A list of global stats we support
//-----------------------------------------------------------------------------
CGCSwarm::GlobalStatDef_t CGCSwarm::ms_GlobalStatDefs[] =
{
	//name				, default,        min, max, updateRate
	{ "search_team_time", ( 5 * 60 ) - 1, 0,   30,  .1f },
};


//-----------------------------------------------------------------------------
// Purpose: Constructor
//-----------------------------------------------------------------------------
CGCSwarm::CGCSwarm( )
{
	m_pKVMasterState = new KeyValues( "xlspdata" );

	// Set up the stats at their defaults
	KeyValues *pKVStats = m_pKVMasterState->FindKey( "stat", true );
	for ( int i = 0; i < ARRAYSIZE( ms_GlobalStatDefs ); i++ )
	{
		pKVStats->SetFloat( ms_GlobalStatDefs[i].m_pszStatName, ms_GlobalStatDefs[i].m_nDefault );
	}

	// Cvars
	m_pKVMasterState->SetString( "cvar/ui_l4d_debug", "1" );			// turn on UI debugging

	// Other data to mirror the XLSP version
	m_pKVMasterState->SetInt( "version", 1 );
	m_pKVMasterState->SetString( "info", "L4D2GC" );
	KeyValues *pKVChunks = m_pKVMasterState->FindKey( "chunks", true );
	pKVChunks->AddSubKey( new KeyValues( "data_chunk", "chunks", 2 ) );
}


CGCSwarm::~CGCSwarm()
{
	m_pKVMasterState->deleteThis();
}


//-----------------------------------------------------------------------------
// Purpose: Performs initialization of stuff that the game-specific GC needs to
//			init
//-----------------------------------------------------------------------------
bool CGCSwarm::BInit( AppId_t unAppID, const char *pchAppPath, IGameCoordinatorHost *pHost )
{
	InitGCSwarmMessageTypes();

	bool bRet = CGCBase::BInit( unAppID, pchAppPath, pHost );
	pHost->StartupComplete( bRet );
	return bRet;
}


//-----------------------------------------------------------------------------
// Purpose: Final step before the DLL is unloaded
//-----------------------------------------------------------------------------
void CGCSwarm::Uninit( )
{
	CGCBase::Uninit();
}


//-----------------------------------------------------------------------------
// Purpose: Perform any post-SQL startup work
//-----------------------------------------------------------------------------
bool CGCSwarm::BYieldingFinishStartup()
{
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Performs all required work for a graceful shutdown
//-----------------------------------------------------------------------------
void CGCSwarm::YieldingGracefulShutdown()
{
	// Nothing to do here yet
}


//-----------------------------------------------------------------------------
// Purpose: send msgOut to the place that msgIn came from
//-----------------------------------------------------------------------------
inline bool CGCSwarm::BReplyToMessage( GCSDK::CGCMsgBase &msgOut, const GCSDK::CGCMsgBase &msgIn )
{
	// Don't reply if the source is not expecting it
	if ( !msgIn.BIsExpectingReply() )
		return true;

	msgOut.Hdr().m_JobIDTarget = msgIn.Hdr().m_JobIDSource;
	return BSendGCMsgToClient( msgIn.Hdr().m_ulSteamID, msgOut );
}


//-----------------------------------------------------------------------------
// Purpose: Updates a global stat
//-----------------------------------------------------------------------------
bool CGCSwarm::BAggregateGlobalStat( const char *pszName, int nValue )
{
	for ( int i = 0; i < ARRAYSIZE( ms_GlobalStatDefs ); i++ )
	{
		if ( !V_strcmp( ms_GlobalStatDefs[i].m_pszStatName, pszName ) )
		{
			if ( nValue < ms_GlobalStatDefs[i].m_nMinVal || nValue > ms_GlobalStatDefs[i].m_nMaxVal )
				return false;

			// Asymptotic update:
			// newValue = rate * update + (1 - rate ) * oldValue
			float flNewVal = m_pKVMasterState->GetFloat( pszName, ms_GlobalStatDefs[i].m_nDefault );
			flNewVal = ( ms_GlobalStatDefs[i].m_flRate * nValue ) + ( ( 1 - ms_GlobalStatDefs[i].m_flRate ) * flNewVal );
			m_pKVMasterState->SetFloat( pszName, flNewVal );

			return true;
		}
	}

	return false;
}


//-----------------------------------------------------------------------------
// Purpose: Processes a KV command
//-----------------------------------------------------------------------------
class CGCJobKVCommand : public CGCSwarmJob
{
public:
	CGCJobKVCommand( CGCSwarm *pGC ) : CGCSwarmJob( pGC ) { }
	bool BYieldingRunJobFromMsg( CNetPacket *pNetPacket );

private:
	void SendReply( CGCMsg<MsgGCGenericKV_t> &msg, bool bSuccess, KeyValues *pKVResponse );


	// Structure that maps command names to functions to handle them
	struct KVCommand_t
	{
		const char *m_pszCommand;
		void (CGCJobKVCommand::*m_CmdFn)( KeyValues *pKVCommand, KeyValues *pKVResponse );
	};
	static KVCommand_t ms_KVCommands[];

	// Command handlers
	void KVCommandHandler_stat_agg( KeyValues *pKVCommand, KeyValues *pKVResponse );
	void KVCommandHandler_datarequest( KeyValues *pKVCommand, KeyValues *pKVResponse );
};

GC_REG_JOB( CGCSwarm, CGCJobKVCommand, "CGCJobKVCommand", k_EMsgGCKVCommand, k_EServerTypeGC );

// Registers a list of commands we can handle.
#define KV_COMMAND_HANDLER( name ) { #name, &CGCJobKVCommand::KVCommandHandler_##name }
CGCJobKVCommand::KVCommand_t CGCJobKVCommand::ms_KVCommands[] =
{
	KV_COMMAND_HANDLER( stat_agg ),
	KV_COMMAND_HANDLER( datarequest ),
};


//-----------------------------------------------------------------------------
// Purpose: Handles an incoming KV command message
//-----------------------------------------------------------------------------
bool CGCJobKVCommand::BYieldingRunJobFromMsg( CNetPacket *pNetPacket )
{
	CGCMsg<MsgGCGenericKV_t> msg( pNetPacket );

	KeyValues::AutoDeleteInline kvCommand( new KeyValues( "command" ) );
	KeyValues::AutoDeleteInline kvResponse( new KeyValues( "response" ) );

	// Read the incoming KV
	CUtlBuffer bufCommand( msg.PubVarData(), msg.CubVarData(), CUtlBuffer::READ_ONLY );
	if ( !kvCommand.Get()->ReadAsBinary( bufCommand ) )
	{
		SendReply( msg, false, kvResponse );
		return false;
	}

	// Dispatch the command
	bool bFound = false;
	for ( int i = 0; i < ARRAYSIZE( ms_KVCommands ); i++ )
	{
		if ( !V_strcmp( ms_KVCommands[i].m_pszCommand, kvCommand.Get()->GetName() ) )
		{
			bFound = true;
			( this->*ms_KVCommands[i].m_CmdFn )( kvCommand, kvResponse );
			break;
		}
	}

	// Send back the result
	SendReply( msg, bFound, kvResponse );
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Serializes the response KV to a message and sends it down to the client
//-----------------------------------------------------------------------------
void CGCJobKVCommand::SendReply( CGCMsg<MsgGCGenericKV_t> &msg, bool bSuccess, KeyValues *pKVResponse )
{
	if ( !msg.BIsExpectingReply() )
		return;

	CGCMsg<MsgGCGenericKVResponse_t> msgReply( k_EMsgGCKVCommandResponse, msg );
	CUtlBuffer bufReply;

	pKVResponse->WriteAsBinary( bufReply );
	msgReply.AddVariableLenData( bufReply.Base(), bufReply.TellPut() );
	msgReply.Body().m_bSuccess = bSuccess;

	m_pGCSwarm->BReplyToMessage( msgReply, msg );
}


//-----------------------------------------------------------------------------
// Purpose: Updates a group of global stat values
//-----------------------------------------------------------------------------
void CGCJobKVCommand::KVCommandHandler_stat_agg( KeyValues *pKVCommand, KeyValues *pKVResponse )
{
	for ( KeyValues *pKVValue = pKVCommand->GetFirstValue(); pKVValue; pKVValue = pKVValue->GetNextValue() )
	{
		if ( !m_pGCSwarm->BAggregateGlobalStat( pKVValue->GetName(), pKVValue->GetInt() ) )
		{
			pKVResponse->FindKey( "invalid", true )->SetInt( pKVValue->GetName(), 1 );
		}
	}
}


//-----------------------------------------------------------------------------
// Purpose: Sends the current set of game stats back to the player
//-----------------------------------------------------------------------------
void CGCJobKVCommand::KVCommandHandler_datarequest( KeyValues *pKVCommand, KeyValues *pKVResponse )
{
	*pKVResponse = *m_pGCSwarm->GetKVGlobalStats();
}
