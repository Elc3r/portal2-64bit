//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================


#include "cbase.h"
#include "gcsdk/gcsdk.h"
#include "base_gcmessages.h"
#include "lobbymanager.h"

using namespace GCSDK;

CLobbyManager *g_pLobbyManager = NULL;

CLobbyManager::CLobbyManager()
{
	Assert( g_pLobbyManager == NULL );
	g_pLobbyManager = this;
}

CLobbyManager::~CLobbyManager()
{
	Assert( g_pLobbyManager == this );
	g_pLobbyManager = NULL;
}

void CLobbyManager::YieldingSessionStartPlaying( CGCUserSession *pSession )
{
	BaseClass::YieldingSessionStartPlaying( pSession );
}

void CLobbyManager::YieldingSessionStopPlaying( CGCUserSession *pSession )
{
	BaseClass::YieldingSessionStopPlaying( pSession );
}

void CLobbyManager::DestroyAllLobbies()
{
	while ( m_mapGroups.Count() > 0 )
	{
		FOR_EACH_MAP_FAST( m_mapGroups, i )
		{
			PlayerGroupID_t nGroupID = m_mapGroups[i]->GetGroupID();
			YldDestroyGroup( nGroupID );
			UnlockGroupID( nGroupID );
		}
	}
}

IPlayerGroupInvite* CLobbyManager::CreateInvite()
{
	return new CLobbyInvite();
}

void CLobbyManager::YldRemovePendingInvite( PlayerGroupID_t nPlayerGroupID, const CSteamID &steamIDNewMember )
{
	BaseClass::YldRemovePendingInvite( nPlayerGroupID, steamIDNewMember );

	CGCSharedObjectCache *pCache = GGCBase()->YieldingGetLockedSOCache( steamIDNewMember );
	if ( pCache )
	{
		CLobbyInvite searchObject;
		searchObject.Obj().set_group_id( nPlayerGroupID );
		pCache->BDestroyObject( searchObject, false );
	}
	GGCBase()->UnlockSteamID( steamIDNewMember );
}

bool CLobbyManager::YldHasGroupInvite( const CSteamID &steamID, const PlayerGroupID_t nPlayerGroupID )
{
	CGCSharedObjectCache *pCache = GGCBase()->YieldingGetLockedSOCache( steamID );
	if ( pCache )
	{
		CLobbyInvite iSharedObject;
		iSharedObject.Obj().set_group_id( nPlayerGroupID );
		return pCache->FindSharedObject( iSharedObject ) != NULL;
	}
	return false;
}

//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCServerAvailable message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobServerAvailable : public CGCJob
{
public:
	CGCJobServerAvailable( CGCBase *pGC ) : CGCJob( pGC ) { }

	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg<CMsgServerAvailable> msg( pNetPacket );

		CSteamID serverSteamId = msg.Hdr().client_steam_id();

		if ( serverSteamId.BGameServerAccount() )
		{
			LobbyManager()->ServerAvailable( msg.Hdr().client_steam_id() );
		}

		return true;
	}
};

GC_REG_JOB( CGCBase, CGCJobServerAvailable, "CGCJobServerAvailable", k_EMsgGCServerAvailable, k_EServerTypeGC );


GC_CON_COMMAND( dump_lobbies, "Dumps information about all active lobbies in the GC" )
{
	if( GGCHost()->GetUniverse() == k_EUniversePublic )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_NEVER, "dump_lobbies is disabled on public because there are too many lobbies.\n");
		return;
	}

	if ( LobbyManager() )
	{
		EmitInfo( SPEW_SHAREDOBJ, SPEW_ALWAYS, LOG_ALWAYS, "Listing all lobbies:\n" );

		LobbyManager()->DumpGroups();
	}
}

GC_CON_COMMAND( dump_lobby, "Dumps information about a specific lobby" )
{
	if ( args.ArgC() != 2 )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Usage: dump_lobby <lobbyID>.  For hex lobby IDs, use the 0x prefix.\n" );
		return;
	}

	if ( !LobbyManager() )
		return;
		
	uint64 ulLobbyID = Q_atoui64( args[1] );
	IPlayerGroup *pGroup = LobbyManager()->FindGroup( ulLobbyID );
	if ( !pGroup )
	{
		EmitInfo( SPEW_SHAREDOBJ, SPEW_ALWAYS, LOG_ALWAYS, "Lobby not found.  For hex lobby IDs, use the 0x prefix.\n" );
		return;
	}

	pGroup->GetSharedObject()->Dump();
}

GC_CON_COMMAND( destroy_lobbies, "Destroys currently loaded lobbies in the GC" )
{
	if( GGCHost()->GetUniverse() == k_EUniversePublic )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_NEVER, "destroy_lobbies is disabled on public because there are too many lobbies.\n");
		return;
	}

	if ( LobbyManager() )
	{
		EmitInfo( SPEW_SHAREDOBJ, SPEW_ALWAYS, LOG_ALWAYS, "Destroying currently loaded lobbies\n" );

		LobbyManager()->DestroyAllLobbies();
	}
}