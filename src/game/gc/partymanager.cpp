//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================


#include "cbase.h"
#include "gcsdk/gcsdk.h"
#include "base_gcmessages.h"
#include "partymanager.h"
#include "gcsdk/accountdetails.h"

using namespace GCSDK;

CPartyManager *g_pPartyManager = NULL;

CPartyManager::CPartyManager()
{
	Assert( g_pPartyManager == NULL );
	g_pPartyManager = this;
}

CPartyManager::~CPartyManager()
{
	Assert( g_pPartyManager == this );
	g_pPartyManager = NULL;
}

IPlayerGroupInvite* CPartyManager::CreateInvite()
{
	return new CPartyInvite();
}

void CPartyManager::YldRemovePendingInvite( PlayerGroupID_t nPlayerGroupID, const CSteamID &steamIDNewMember )
{
	BaseClass::YldRemovePendingInvite( nPlayerGroupID, steamIDNewMember );

	CGCSharedObjectCache *pCache = GGCBase()->YieldingGetLockedSOCache( steamIDNewMember );
	if ( pCache )
	{
		CPartyInvite searchObject;
		searchObject.Obj().set_group_id( nPlayerGroupID );

		bool bDestroying = true;
		int nDestroyed = 0;
		while ( bDestroying )
		{
			bDestroying = ( pCache->BDestroyObject( searchObject, false ) );
			if ( bDestroying )
			{
				nDestroyed++;
			}
		}
		if ( nDestroyed <= 0 )
		{
			CProtoBufMsg<CMsgGCError> msg( k_EMsgGCError );
			msg.Body().set_error_text( CFmtStr( "Failed to find a pending invite in your SO cache when trying to remove pending invite for party ID %llu.", nPlayerGroupID ) );
			GGCBase()->BSendGCMsgToClient( steamIDNewMember, msg );

			EmitInfo( SPEW_GC, 4, LOG_ALWAYS, "CPartyManager::YldRemovePendingInvite Failed to find a pending invite in SO cache %s, party %016llx   Dump:\n", steamIDNewMember.Render(), nPlayerGroupID );
			pCache->Dump();
		}
	}
	else
	{
		EmitInfo( SPEW_GC, 4, LOG_ALWAYS, "CPartyManager::YldRemovePendingInvite Failed to lock SO cache for player %s, party %016llx\n", steamIDNewMember.Render(), nPlayerGroupID );
	}
	GGCBase()->UnlockSteamID( steamIDNewMember );
}

bool CPartyManager::YldHasGroupInvite( const CSteamID &steamID, const PlayerGroupID_t nPlayerGroupID )
{
	CGCSharedObjectCache *pCache = GGCBase()->YieldingGetLockedSOCache( steamID );
	if ( pCache )
	{
		CPartyInvite iSharedObject;
		iSharedObject.Obj().set_group_id( nPlayerGroupID );
		return pCache->FindSharedObject( iSharedObject ) != NULL;
	}
	return false;
}

void CPartyManager::YieldingSessionStopPlaying( CGCUserSession *pSession )
{
	BaseClass::YieldingSessionStopPlaying( pSession );

	// If we are shutting down, assuming it will come back
	if ( GGCBase()->GetIsShuttingDown())
	{
		return;
	}

	// is this player in a group?
	mapMembersToPlayerGroups_t::IndexType_t index = m_mapMemberToGroup.Find( pSession->GetSteamID() );
	if ( index == m_mapMemberToGroup.InvalidIndex() )
		return;

	IPlayerGroup *pPlayerGroup = m_mapMemberToGroup.Element( index );
	if ( !pPlayerGroup )
		return;

	// check if the group has nobody left online when this player leaves
	int nOtherPlayersOnline = 0;
	for ( int i = 0; i < pPlayerGroup->GetNumMembers(); i++ )
	{
		if ( pPlayerGroup->GetMember( i ) != pSession->GetSteamID() )
		{
			CGCUserSession *pMemberSession = GGCBase()->FindUserSession( pPlayerGroup->GetMember( i ) );
			if ( pMemberSession )
			{
				nOtherPlayersOnline++;
			}
		}
	}

	if ( nOtherPlayersOnline <= 0 )
	{
		GCSDK::CGCJobDestroyGroup *pJob = new GCSDK::CGCJobDestroyGroup( GGCBase(), this, pPlayerGroup->GetGroupID() );
		pJob->StartJob( NULL );
	}
}

//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCInviteToParty message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobInviteToParty : public CGCJob
{
public:
	CGCJobInviteToParty( CGCBase *pGC ) : CGCJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobInviteToParty::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	GCSDK::CProtoBufMsg<CMsgInviteToParty> msg( pNetPacket );

// @FD TF doesn't have this
//	if ( !GGCGameBase()->BYieldingVerifyClientVersion( msg.Body().client_version(), msg.Hdr().client_steam_id() ) )
//		return true;

	PartyManager()->YldInviteToGroup( msg.Hdr().client_steam_id(), msg.Body().steam_id() );

	return true;
}

GC_REG_JOB( CGCBase, CGCJobInviteToParty, "CGCJobInviteToParty", k_EMsgGCInviteToParty, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCPartyInviteResponse message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobPartyInviteResponse : public CGCJob
{
public:
	CGCJobPartyInviteResponse( CGCBase *pGC ) : CGCJob( pGC ) { }

	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg<CMsgPartyInviteResponse> msg( pNetPacket );

// @FD TF doesn't have this
//		if ( !GGCGameBase()->BYieldingVerifyClientVersion( msg.Body().client_version(), msg.Hdr().client_steam_id() ) )
//			return true;

		PartyManager()->YldGroupInviteResponse( msg.Hdr().client_steam_id(), msg.Body().party_id(), msg.Body().accept() );

		return true;
	}
};

GC_REG_JOB( CGCBase, CGCJobPartyInviteResponse, "CGCJobPartyInviteResponse", k_EMsgGCPartyInviteResponse, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCKickFromParty message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobKickFromParty : public CGCJob
{
public:
	CGCJobKickFromParty( CGCBase *pGC ) : CGCJob( pGC ) { }

	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg<CMsgKickFromParty> msg( pNetPacket );

		const CSteamID kicker = msg.Hdr().client_steam_id();
		const CSteamID victim = msg.Body().steam_id();
		PartyManager()->YldRequestKickFromGroup( kicker, victim );

		// Tell the user that they got kicked
		CProtoBufMsg<CMsgGCError> errorMsg( k_EMsgGCError );
		errorMsg.Body().set_error_text( CFmtStr( "You were kicked from the party by the party leader." ) );
		GGCBase()->BSendGCMsgToClient( victim, errorMsg );

		return true;
	}
};

GC_REG_JOB( CGCBase, CGCJobKickFromParty, "CGCJobKickFromParty", k_EMsgGCKickFromParty, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Processes a k_EMsgGCKickFromParty message.
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobLeaveParty : public CGCJob
{
public:
	CGCJobLeaveParty( CGCBase *pGC ) : CGCJob( pGC ) { }

	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg<CMsgLeaveParty> msg( pNetPacket );

		PartyManager()->BYldRequestLeaveGroup( msg.Hdr().client_steam_id() );

		return true;
	}
};

GC_REG_JOB( CGCBase, CGCJobLeaveParty, "CGCJobLeaveParty", k_EMsgGCLeaveParty, k_EServerTypeGC );



GC_CON_COMMAND( dump_parties, "Dumps information about all active parties in the GC" )
{
	if( GGCHost()->GetUniverse() == k_EUniversePublic )
	{
		EmitInfo( SPEW_CONSOLE, SPEW_ALWAYS, LOG_NEVER, "dump_parties is disabled on public because there are too many parties.\n");
		return;
	}

	if ( PartyManager() )
	{
		EmitInfo( SPEW_SHAREDOBJ, SPEW_ALWAYS, LOG_ALWAYS, "Listing all parties:\n" );

		PartyManager()->DumpGroups();
	}
}