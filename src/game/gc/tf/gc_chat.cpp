//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "convar.h"
#include "gc_chat.h"
#include "tf_gcmessages.h"

using namespace GCSDK;

GCConVar dota_chat_default_channel_size( "dota_chat_default_channel_size", "100" );			// once a default channel has this many users, new users are redirected to a new channel
GCConVar dota_chat_default_channel( "dota_chat_default_channel", "North America" );
GCConVar dota_chat_max_users_per_channel( "dota_chat_max_users_per_channel", "500" );

CGCChat::CGCChat()
{
}

CGCChat::~CGCChat()
{

}

//class CGCChatJobRequestDefaultChatChannel : public CGCTFJob
//{
//public:
//	CGCChatJobRequestDefaultChatChannel( CGCTF *pGC ) : CGCTFJob( pGC ) {}
//
//	virtual bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
//	{
//		GCSDK::CProtoBufMsg<CMsgTFRequestDefaultChatChannel> msg( pNetPacket );
//		CSteamID steamIDUser( msg.Hdr().client_steam_id() );
//
//		CUtlVector<CSteamID> vecSteamIDs;
//		vecSteamIDs.AddToTail( steamIDUser );
//		GGCTF()->BYieldingUpdateGeoLocation( vecSteamIDs );
//
//		const char *pChannelName = dota_chat_default_channel.GetString();
//
//		// find user location
//		int nBestRegion = 0;
//		
//		CTFUserSession *pUserSession = GGCTF()->FindTFUserSession( steamIDUser );
//		if ( pUserSession )
//		{			
//			float latitude = 0.0f;
//			float longitude = 0.0f;
//			
//			if ( pUserSession->GetGeoLocation( latitude, longitude ) && ( latitude != 0.0f || longitude != 0.0f ) )
//			{
//				// find nearest server region
//				float flShortestDist = FLT_MAX;
//				for ( int region = 0; region < GGCTF()->GetRegionVec().Count(); ++region )
//				{
//					if ( GGCTF()->GetRegionVec()[ region ].m_region == 0 )		// skip 'unspecified' entry
//						continue;
//
//					float regionLat = GGCTF()->GetRegionVec()[region].m_flLatitude;
//					float regionLong = GGCTF()->GetRegionVec()[region].m_flLongitude;
//
//					float dist = CalcDistanceBetweenLatLongs( regionLat, regionLong, latitude, longitude );
//
//					if ( dist < flShortestDist )
//					{
//						flShortestDist = dist;
//						nBestRegion = region;
//					}
//				}
//
//				// Find the match group assiocated to that region
//				const CTFMatchGroup *pMatchGroup = GGCTF()->GetMatchGroupByValue( GGCTF()->GetRegionVec()[ nBestRegion ].m_matchgroup );
//				if ( pMatchGroup )
//				{
//					pChannelName = pMatchGroup->m_channel.Get();
//				}
//			}
//		}
//
//		// find first channel in that region that's less than 100 people
//		int nChannel = 1;
//		CGCChatChannel* pTestChannel = m_pGCTF->GetGCChat()->FindChannel( CFmtStr( "%s %d", pChannelName, nChannel ) );
//		while ( pTestChannel && pTestChannel->GetUserCount() > dota_chat_default_channel_size.GetInt() )
//		{
//			nChannel++;
//			pTestChannel = m_pGCTF->GetGCChat()->FindChannel( CFmtStr( "%s %d", pChannelName, nChannel ) );
//		}
//
//		// send a reply with the chat room details
//		GCSDK::CProtoBufMsg<CMsgTFRequestDefaultChatChannelResponse> msgResponse( k_EMsgGCRequestDefaultChatChannelResponse );
//		msgResponse.Body().set_channel_name( CFmtStr( "%s %d", pChannelName, nChannel ) );
//		msgResponse.Body().set_channel_id( pTestChannel ? pTestChannel->GetChatID() : 0 );
//
//		m_pGCTF->BSendGCMsgToClient( steamIDUser, msgResponse );
//
//		return true;
//	}
//};
//
//GC_REG_JOB( CGCTF, CGCChatJobRequestDefaultChatChannel, "CGCChatJobRequestDefaultChatChannel", k_EMsgGCRequestDefaultChatChannel, k_EServerTypeGC );


class CGCChatJobJoinChannel : public CGCTFJob
{
public:
	CGCChatJobJoinChannel( CGCTF *pGC ) : CGCTFJob( pGC ) {}

	virtual bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg<CMsgTFJoinChatChannel> msg( pNetPacket );
		CSteamID steamIDUser( msg.Hdr().client_steam_id() );

		// disallow semi-colons in channel names
		if ( strchr( msg.Body().channel_name().c_str(), ';' ) )
			return true;

		// start building the reply
		GCSDK::CProtoBufMsg<CMsgTFJoinChatChannelResponse> msgResponse( k_EMsgGCJoinChatChannelResponse );

		CGCChatChannel* pChannel = m_pGCTF->GetGCChat()->BYldJoinChannel( steamIDUser,
			msg.Body().channel_name().c_str(),
			msg.Body().password().c_str(),
			msg.Body().channel_type() );
		if ( !pChannel )
		{
			// reply with an error message
			msgResponse.Body().set_response( k_EGCMsgFailedToCreate );
			m_pGCTF->BReplyToMessage( msgResponse, msg );
			//Msg( "Failed to join channel %s\n", sChannelName.Get() );
			return true;
		}

		// send a reply with the chat room details
		msgResponse.Body().set_response( k_EGCMsgResponseOK );
		msgResponse.Body().set_channel_id( pChannel->GetChatID() );
		msgResponse.Body().set_max_members( dota_chat_max_users_per_channel.GetInt() );
		msgResponse.Body().set_channel_name( msg.Body().channel_name().c_str() );

		// take a copy of the user list
		CUtlVector<uint32> vecUsers;
		vecUsers.AddMultipleToTail( pChannel->m_vecUsers.Count(), pChannel->m_vecUsers.Base() );
		
		// look up persona names
		// NOTE: This yields, so pChannel is invalid after this point
		FOR_EACH_VEC( vecUsers, i )
		{
			CMsgTFJoinChatChannelResponse_ChatMember *pMember = msgResponse.Body().add_members();
			CSteamID steamID( vecUsers[i], GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
			pMember->set_steam_id( steamID.ConvertToUint64() );

			CAccountDetails *pAccountDetails = GGCBase()->YieldingGetAccountDetails( steamID );
			const char *szPersonaName = "[unknown]";
			if ( pAccountDetails )
			{
				szPersonaName = pAccountDetails->GetPersonaName();
			}

			pMember->set_persona_name( szPersonaName );
		}

		m_pGCTF->BSendGCMsgToClient( steamIDUser, msgResponse );

		return true;
	}
};

GC_REG_JOB( CGCTF, CGCChatJobJoinChannel, "CGCChatJobJoinChannel", k_EMsgGCJoinChatChannel, k_EServerTypeGC );


CGCChatChannel* CGCChat::BYldJoinChannel( const CSteamID &steamIDUser, const char *pszChannelName, const char *pszPassword, ChatChannelType_t nChannelType )
{
	CAccountDetails *pAccountDetails = GGCBase()->YieldingGetAccountDetails( steamIDUser );
	const char *szPersonaName = "[unknown]";
	if ( pAccountDetails )
	{
		szPersonaName = pAccountDetails->GetPersonaName();
	}

	// do we need to create the channel?
	int index = m_dictChannels.Find( pszChannelName );
	if ( index == m_dictChannels.InvalidIndex() )
	{
		index = CreateChannel( pszChannelName, pszPassword, nChannelType );
	}
	
	// TODO: Verify password
	// TODO: Set starting permissions

	CGCChatChannel *pChannel = m_dictChannels[ index ];
	if ( !pChannel->BAddUser( steamIDUser, szPersonaName, 0 ) )
		return NULL;

	return pChannel;
}

bool CanManuallyJoinChannel( ChatChannelType_t nChannelType )
{
	return ( nChannelType == ChatChannelType_Custom || nChannelType == ChatChannelType_Regional );
}

int CGCChat::CreateChannel( const char *szChannelName, const char *szPassword, ChatChannelType_t nChannelType )
{
	CGCChatChannel* pChannel = new CGCChatChannel();
	pChannel->SetPassword( szPassword );
	pChannel->SetChatID( GetNextChatChannelID() );
	pChannel->SetChannelType( nChannelType );
	int index = m_dictChannels.Insert( szChannelName, pChannel );
	if ( CanManuallyJoinChannel( nChannelType ) )
	{
		m_dictJoinableChannels.Insert( szChannelName, pChannel );
	}
	return index;
}

class CGCChatJobLeaveChannel : public CGCTFJob
{
public:
	CGCChatJobLeaveChannel( CGCTF *pGC ) : CGCTFJob( pGC ) {}

	virtual bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg<CMsgTFLeaveChatChannel> msg( pNetPacket );
		CSteamID steamIDUser( msg.Hdr().client_steam_id() );

		if ( !m_pGCTF->GetGCChat()->BLeaveChannel( steamIDUser, msg.Body().channel_name().c_str() ) )
		{
			//Msg( "User %lld failed to leave channel %s.\n", steamIDUser.ConvertToUint64(), sChannelName.Get() );
		}
		else
		{
			//Msg( "User %lld left channel %s.\n", steamIDUser.ConvertToUint64(), sChannelName.Get() );
		}
		
		return true;
	}
};

GC_REG_JOB( CGCTF, CGCChatJobLeaveChannel, "CGCChatJobLeaveChannel", k_EMsgGCLeaveChatChannel, k_EServerTypeGC );

void CGCChat::SendChannelList( const CSteamID &steamIDRecipient )
{
	GCSDK::CProtoBufMsg<CMsgTFRequestChatChannelListResponse> msg( k_EMsgGCRequestChatChannelListResponse );

	FOR_EACH_DICT_FAST( m_dictJoinableChannels, i )
	{
		CGCChatChannel *pChannel = m_dictJoinableChannels.Element( i );
		Assert( pChannel != NULL );
		if ( !pChannel )
			continue;

		const char *pszChannelName = m_dictJoinableChannels.GetElementName( i );

		CMsgTFRequestChatChannelListResponse_ChatChannel *pChannelEntry = msg.Body().add_channels();
		pChannelEntry->set_channel_name( pszChannelName );
		pChannelEntry->set_num_members( pChannel->GetUserCount() );
		pChannelEntry->set_channel_type( pChannel->GetChannelType() );
	}

	GGCTF()->BSendGCMsgToClient( steamIDRecipient, msg );
}

class CGCChatJobRequestChannelList : public CGCTFJob
{
public:
	CGCChatJobRequestChannelList( CGCTF *pGC ) : CGCTFJob( pGC ) {}

	virtual bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		GCSDK::CProtoBufMsg<CMsgTFRequestChatChannelList> msg( pNetPacket );
		CSteamID steamIDUser( msg.Hdr().client_steam_id() );

		m_pGCTF->GetGCChat()->SendChannelList( steamIDUser );

		return true;
	}
};

GC_REG_JOB( CGCTF, CGCChatJobRequestChannelList, "CGCChatJobRequestChannelList", k_EMsgGCRequestChatChannelList, k_EServerTypeGC );



void CGCChat::OnUserStoppedPlaying( const CSteamID &steamIDUser )
{
	// leave all channels we're in
	// TODO: Instead of a brute force search through all channels, store a list of channels each user is in
	FOR_EACH_DICT_FAST( m_dictChannels, i )
	{
		CGCChatChannel *pChannel = m_dictChannels.Element( i );
		if ( !pChannel )
			continue;

		if ( pChannel->BRemoveUser( steamIDUser ) )
		{
			if ( pChannel->GetUserCount() == 0 )
			{
				// no more members; kill the channel
				m_dictJoinableChannels.Remove( m_dictChannels.GetElementName( i ) );
				m_dictChannels.RemoveAt( i );
				delete pChannel;
			}
		}
	}
}

class CGCChatJobChatMessage : public CGCTFJob
{
public:
	CGCChatJobChatMessage( CGCTF *pGC ) : CGCTFJob( pGC ) {}

	virtual bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CGCMsg<MsgGCChatMessage_t> msg( pNetPacket );
		CSteamID steamIDUser( msg.Hdr().m_ulSteamID );

		// if the message is too long, just discard it
		if ( msg.Body().m_cMsgLen > 2048 )
			return true;

		CUtlString sChannelName;
		msg.BReadStr( &sChannelName );
		CUtlString sPersonaName;
		msg.BReadStr( &sPersonaName );		// TODO: remove this and convert this message to protobuf

		CAccountDetails *pAccountDetails = GGCBase()->YieldingGetAccountDetails( steamIDUser );
		const char *szPersonaName = "[unknown]";
		if ( pAccountDetails )
		{
			szPersonaName = pAccountDetails->GetPersonaName();
		}

		CGCChatChannel *pChannel = m_pGCTF->GetGCChat()->FindChannel( sChannelName.Get() );
		if ( !pChannel || pChannel->m_vecUsers.Count() < 1 )
			return true;

// @FD
//		if ( pChannel->GetChannelType() != ChatChannelType_Party )
//		{
//			// early out if we are chat banned
//			CGCSharedObjectCache *pSOCache = GGCTF()->FindSOCache( steamIDUser );
//			if ( pSOCache != NULL )
//			{
//				CTFGameAccountClient iSharedObject;
//				iSharedObject.Obj().set_account_id( steamIDUser.GetAccountID() );
//				CTFGameAccountClient *pGameAccountClient = static_cast<CTFGameAccountClient*>( pSOCache->FindSharedObject( iSharedObject ) );
//				if ( pGameAccountClient && pGameAccountClient->GetPreventTextChatUntilDate() > CRTime::RTime32TimeCur() )
//				{
//					return true;
//				}
//			}
//		}

		uint8 *pvBuff = new uint8[ msg.Body().m_cMsgLen ];
		msg.BReadVariableLenData( pvBuff, msg.Body().m_cMsgLen );

		// message to send out
		CGCMsg<MsgGCChatMessage_t> msgSend( k_EMsgGCChatMessage );
		msgSend.AddStrData( sChannelName.Get() );
		msgSend.AddStrData( szPersonaName );
		msgSend.Body().m_cMsgLen = msg.Body().m_cMsgLen;
		msgSend.AddVariableLenData( pvBuff, msg.Body().m_cMsgLen );

		delete[] pvBuff;

		// broadcast message to all channel members
		FOR_EACH_VEC( pChannel->m_vecUsers, i )
		{
			// don't send chat messages back to the originator
			if ( pChannel->m_vecUsers[i] == steamIDUser.GetAccountID() )
				continue;

			m_pGCTF->BSendGCMsgToClient( CSteamID( pChannel->m_vecUsers[i], GGCHost()->GetUniverse(), k_EAccountTypeIndividual ), msgSend );
		}

// @FD
//		if ( sChannelName == "DotA" )
//		{
//			CUtlBuffer buf( pvBuff, msg.Body().m_cMsgLen, CUtlBuffer::READ_ONLY );
//			buf.ActivateByteSwapping( !CByteswap::IsMachineBigEndian() );
//
//			buf.GetInt();
//
//			KeyValues *pKV = new KeyValues( "" );
//			KeyValues::AutoDelete autodelete( pKV );
//			if ( pKV->ReadAsBinary( buf ) )
//			{
//				const wchar_t *pText = pKV->GetWString( "chat" );
//				CSchChatLog schChatLog;
//				CSQLAccess sqlAccess;
//				schChatLog.m_unAccountID = CSteamID( msg.Hdr().m_ulSteamID ).GetAccountID();
//				schChatLog.m_unTime = CRTime::RTime32TimeCur();
//				WRITE_VAR_CHAR_FIELD( schChatLog, m_szChatMessage, CFmtStr( "%ws", pText ) );
//				sqlAccess.BYieldingInsertRecord( &schChatLog );
//			}
//		}

		return true;
	}
};

GC_REG_JOB( CGCTF, CGCChatJobChatMessage, "CGCChatJobChatMessage", k_EMsgGCChatMessage, k_EServerTypeGC );

bool CGCChat::BLeaveChannel( const CSteamID &steamIDUser, const char *pszChannelName )
{
	int index = m_dictChannels.Find( pszChannelName );
	if ( index == m_dictChannels.InvalidIndex() )
		return false;

	CGCChatChannel *pChannel = m_dictChannels[ index ];
	pChannel->BRemoveUser( steamIDUser );

	if ( pChannel->GetUserCount() == 0 )
	{
		// no more members; kill the channel
		m_dictChannels.Remove( pszChannelName );
		m_dictJoinableChannels.Remove( pszChannelName );
		delete pChannel;
	}
	else
	{

	}
	return true;
}

CGCChatChannel* CGCChat::FindChannel( const char *pszChannelName )
{
	int index = m_dictChannels.Find( pszChannelName );
	if ( index == m_dictChannels.InvalidIndex() )
		return NULL;

	return m_dictChannels[ index ];
}

// ==============================================================================

CGCChatChannel::CGCChatChannel()
{
}

CGCChatChannel::~CGCChatChannel()
{

}

bool CGCChatChannel::BAddUser( const CSteamID &steamIDUser, const char *szPersonaName, const int nPermissions )
{
	// chat room full?
	if ( m_vecUsers.Count() >= dota_chat_max_users_per_channel.GetInt() )
		return false;

	// user already in the channel?  this still counts as success
	if ( m_vecUsers.Find( steamIDUser.GetAccountID() ) != m_vecUsers.InvalidIndex() )
		return true;

	m_vecUsers.Insert( steamIDUser.GetAccountID() );

	CProtoBufMsg<CMsgTFOtherJoinedChatChannel> msgSend( k_EMsgGCOtherJoinedChannel );
	msgSend.Body().set_channel_id( GetChatID() );
	msgSend.Body().set_persona_name( szPersonaName );
	msgSend.Body().set_steam_id( steamIDUser.ConvertToUint64() );

	// notify each channel member of the new user
	FOR_EACH_VEC( m_vecUsers, i )
	{
		if ( m_vecUsers[i] == steamIDUser.GetAccountID() )
			continue;

		GGCTF()->BSendGCMsgToClient( CSteamID( m_vecUsers[i], GGCHost()->GetUniverse(), k_EAccountTypeIndividual ), msgSend );
	}

	return true;
}

bool CGCChatChannel::BRemoveUser( const CSteamID &steamIDUser )
{
	int index = m_vecUsers.Find( steamIDUser.GetAccountID() );
	if ( index == m_vecUsers.InvalidIndex() )
		return false;

	m_vecUsers.Remove( index );

	CProtoBufMsg<CMsgTFOtherLeftChatChannel> msgSend( k_EMsgGCOtherLeftChannel );
	msgSend.Body().set_channel_id( GetChatID() );
	msgSend.Body().set_steam_id( steamIDUser.ConvertToUint64() );

	// broadcast message to all channel members telling them this player has left the channel
	FOR_EACH_VEC( m_vecUsers, i )
	{
		GGCTF()->BSendGCMsgToClient( CSteamID( m_vecUsers[i], GGCHost()->GetUniverse(), k_EAccountTypeIndividual ), msgSend );
	}

	return true;
}

class CGCJobDumpChatChannel : public CGCTFJob
{
public:

	CGCJobDumpChatChannel( CGCTF *pGC, const char* szChannelName ) : CGCTFJob( pGC ), sChannelName( szChannelName ) { }

	bool BYieldingRunGCJob()
	{
		CGCChat *pChat = GGCTF()->GetGCChat();
		if ( !pChat )
			return true;

		CGCChatChannel *pChannel = pChat->FindChannel( sChannelName.Get() );
		if ( !pChannel )
		{
			EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Chat channel %s not found\n", sChannelName.Get() );	
			return true;
		}

		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Dumping users in chat channel %s\n", sChannelName.Get() );	

		// take a copy of the user list
		CUtlVector<uint32> vecUsers;
		vecUsers.AddMultipleToTail( pChannel->m_vecUsers.Count(), pChannel->m_vecUsers.Base() );

		// look up persona names
		// NOTE: This yields, so pChannel is invalid after this point
		FOR_EACH_VEC( vecUsers, i )
		{
			CSteamID steamID( vecUsers[i], GGCHost()->GetUniverse(), k_EAccountTypeIndividual );

			CAccountDetails *pAccountDetails = GGCBase()->YieldingGetAccountDetails( steamID );
			const char *szPersonaName = "[unknown]";
			if ( pAccountDetails )
			{
				szPersonaName = pAccountDetails->GetPersonaName();
			}

			EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "User[%u] ID = %s Name = %s\n", i, steamID.Render(), szPersonaName );
		}

		return true;
	}
	CUtlString sChannelName;
};

GC_CON_COMMAND( dump_chat_channel, "Dumps information about specified chat channel" )
{
	if ( args.ArgC() < 2 )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_NEVER, "Usage: dump_chat_channel <channel name>\n" );	
		return;
	}

	CGCJobDumpChatChannel *pJob = new CGCJobDumpChatChannel( GGCTF(), args[1] );
	pJob->StartJob( NULL );
}
