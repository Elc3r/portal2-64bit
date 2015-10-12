//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "convar.h"
#include "gc_chat.h"
#include "dota_gcmessages.h"

using namespace GCSDK;

#define MAX_USERS_PER_CHANNEL 250

CUtlSymbolTable g_ChatSymbols;

CGCChat::CGCChat()
{
	SetDefLessFunc( m_mapChannels );
}

CGCChat::~CGCChat()
{

}

class CGCChatJobJoinChannel : public CGCDOTAJob
{
public:
	CGCChatJobJoinChannel( CGCDOTA *pGC ) : CGCDOTAJob( pGC ) {}

	virtual bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CGCMsg<MsgGCJoinChatChannel_t> msg( pNetPacket );
		CSteamID steamIDUser( msg.Hdr().m_ulSteamID );

		// start building the reply
		CGCMsg<MsgGCJoinChatChannelResponse_t> msgResponse( k_EMsgGCJoinChatChannelResponse, msg );

		CUtlString sPersonaName;
		msg.BReadStr( &sPersonaName );

		CUtlString sChannelName;
		msg.BReadStr( &sChannelName );
		CUtlString sPassword;
		msg.BReadStr( &sPassword );

		CGCChatChannel* pChannel = m_pGCDOTA->GetGCChat()->BJoinChannel( steamIDUser, sPersonaName.Get(), sChannelName.Get(), sPassword.Get() );
		if ( !pChannel )
		{
			// reply with an error message
			msgResponse.Body().m_eChatRoomEnterResponse = k_EGCMsgFailedToCreate;
			m_pGCDOTA->BReplyToMessage( msgResponse, msg );
			//Msg( "Failed to join channel %s\n", sChannelName.Get() );
			return true;
		}

		// send a reply with the chat room details
		msgResponse.Body().m_eChatRoomEnterResponse = k_EGCMsgResponseOK;
		msgResponse.Body().m_unChatChannelID = pChannel->GetChatID();
		msgResponse.Body().m_cMembers = pChannel->m_mapUsers.Count();
		msgResponse.Body().m_cMaxMembers = pChannel->GetMaxUsers();

		// add in all the members and their details
		for ( unsigned int iMap = 0; iMap < pChannel->m_mapUsers.MaxElement(); ++iMap )
		{
			if ( !pChannel->m_mapUsers.IsValidIndex( iMap ) )
				continue;

			msgResponse.AddUint64Data( pChannel->m_mapUsers.Key(iMap).ConvertToUint64() );
			msgResponse.AddStrData( g_ChatSymbols.String( pChannel->m_mapUsers[iMap].m_sPersonaName ) );
		}

		m_pGCDOTA->BReplyToMessage( msgResponse, msg );

		//Msg( "[GC chat] User joined channel members = %d\n", pChannel->m_mapUsers.Count() );

		return true;
	}
};

GC_REG_JOB( CGCDOTA, CGCChatJobJoinChannel, "CGCChatJobJoinChannel", k_EMsgGCJoinChatChannel, k_EServerTypeGC );

CGCChatChannel* CGCChat::BJoinChannel( const CSteamID &steamIDUser, const char *pszPersonaName, const char *pszChannelName, const char *pszPassword )
{
	CUtlSymbol sChannelName = g_ChatSymbols.AddString( pszChannelName );
	CUtlSymbol sPassword = g_ChatSymbols.AddString( pszPassword );
	CUtlSymbol sPersonaName = g_ChatSymbols.AddString( pszPersonaName );

	// do we need to create the channel?
	unsigned int index = m_mapChannels.Find( sChannelName );
	if ( index == m_mapChannels.InvalidIndex() )
	{
		index = CreateChannel( sChannelName, sPassword );
	}
	
	// TODO: Verify password
	// TODO: Set starting permissions

	CGCChatChannel *pChannel = m_mapChannels[ index ];
	if ( !pChannel->BAddUser( steamIDUser, sPersonaName, 0 ) )
		return NULL;

	return pChannel;
}

unsigned int CGCChat::CreateChannel( CUtlSymbol sChannelName, CUtlSymbol sPassword )
{
	CGCChatChannel* pChannel = new CGCChatChannel();
	pChannel->SetChannelName( sChannelName );
	pChannel->SetPassword( sPassword );
	pChannel->SetChatID( GetNextChatChannelID() );
	return m_mapChannels.Insert( sChannelName, pChannel );
}

class CGCChatJobLeaveChannel : public CGCDOTAJob
{
public:
	CGCChatJobLeaveChannel( CGCDOTA *pGC ) : CGCDOTAJob( pGC ) {}

	virtual bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CGCMsg<MsgGCJoinChatChannel_t> msg( pNetPacket );
		CSteamID steamIDUser( msg.Hdr().m_ulSteamID );

		CUtlString sChannelName;
		msg.BReadStr( &sChannelName );

		if ( !m_pGCDOTA->GetGCChat()->BLeaveChannel( steamIDUser, sChannelName.Get() ) )
		{
			//Msg( "User %I64d failed to leave channel %s.\n", steamIDUser.ConvertToUint64(), sChannelName.Get() );
		}
		else
		{
			//Msg( "User %I64d left channel %s.\n", steamIDUser.ConvertToUint64(), sChannelName.Get() );
		}
		
		return true;
	}
};

GC_REG_JOB( CGCDOTA, CGCChatJobLeaveChannel, "CGCChatJobLeaveChannel", k_EMsgGCLeaveChatChannel, k_EServerTypeGC );

void CGCChat::OnUserStoppedPlaying( const CSteamID &steamIDUser )
{
	// leave all channels we're in
	// TODO: Instead of a brute force search through all channels, store a list of channels each user is in
	for ( unsigned int iMap = 0; iMap < m_mapChannels.MaxElement(); ++iMap )
	{
		if ( !m_mapChannels.IsValidIndex( iMap ) )
			continue;

		CGCChatChannel *pChannel = m_mapChannels.Element( iMap );
		if ( !pChannel )
			continue;

		pChannel->BRemoveUser( steamIDUser );
	}
}

class CGCChatJobChatMessage : public CGCDOTAJob
{
public:
	CGCChatJobChatMessage( CGCDOTA *pGC ) : CGCDOTAJob( pGC ) {}

	virtual bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
	{
		CGCMsg<MsgGCChatMessage_t> msg( pNetPacket );
		CSteamID steamIDUser( msg.Hdr().m_ulSteamID );

		CUtlString sChannelName;
		msg.BReadStr( &sChannelName );
		CUtlString sPersonaName;
		msg.BReadStr( &sPersonaName );

		CGCChatChannel *pChannel = m_pGCDOTA->GetGCChat()->FindChannel(sChannelName.Get() );
		if ( !pChannel || pChannel->m_mapUsers.Count() < 1 )
			return true;

		void *pvBuff = stackalloc( msg.Body().m_cMsgLen );
		msg.BReadVariableLenData( pvBuff, msg.Body().m_cMsgLen );

		// message to send out
		CGCMsg<MsgGCChatMessage_t> msgSend( k_EMsgGCChatMessage );
		msgSend.AddStrData( sChannelName.Get() );
		msgSend.AddStrData( sPersonaName.Get() );
		msgSend.Body().m_cMsgLen = msg.Body().m_cMsgLen;
		msgSend.AddVariableLenData( pvBuff, msg.Body().m_cMsgLen );

		// broadcast message to all channel members
		for ( unsigned int iMap = 0; iMap < pChannel->m_mapUsers.MaxElement(); ++iMap )
		{
			if ( !pChannel->m_mapUsers.IsValidIndex( iMap ) )
				continue;

			// don't send chat messages back to the originator
			if ( pChannel->m_mapUsers.Key( iMap ) == steamIDUser )
				continue;

			m_pGCDOTA->BSendGCMsgToClient( pChannel->m_mapUsers.Key( iMap ), msgSend );
		}

		return true;
	}
};

GC_REG_JOB( CGCDOTA, CGCChatJobChatMessage, "CGCChatJobChatMessage", k_EMsgGCChatMessage, k_EServerTypeGC );

bool CGCChat::BLeaveChannel( const CSteamID &steamIDUser, const char *pszChannelName )
{
	CUtlSymbol sChannelName = g_ChatSymbols.Find( pszChannelName );
	if ( !sChannelName.IsValid() )
		return false;

	unsigned int index = m_mapChannels.Find( sChannelName );
	if ( index == m_mapChannels.InvalidIndex() )
		return false;

	CGCChatChannel *pChannel = m_mapChannels[ index ];
	pChannel->BRemoveUser( steamIDUser );

	if ( pChannel->GetUserCount() == 0 )
	{
		// no more members; kill the channel
		m_mapChannels.Remove( sChannelName );
		delete pChannel;
	}
	else
	{

	}
	return true;
}

CGCChatChannel* CGCChat::FindChannel( const char *pszChannelName )
{
	CUtlSymbol sChannelName = g_ChatSymbols.Find( pszChannelName );
	if ( !sChannelName.IsValid() )
		return NULL;

	unsigned int index = m_mapChannels.Find( sChannelName );
	if ( index == m_mapChannels.InvalidIndex() )
		return NULL;

	return m_mapChannels[ index ];
}

// ==============================================================================

CGCChatChannel::CGCChatChannel()
{
	m_unMaxUsers = MAX_USERS_PER_CHANNEL;
	SetDefLessFunc( m_mapUsers );
}

CGCChatChannel::~CGCChatChannel()
{

}

bool CGCChatChannel::BAddUser( const CSteamID &steamIDUser, CUtlSymbol sPersonaName, const int nPermissions )
{
	// chat room full?
	if ( m_mapUsers.Count() >= m_unMaxUsers )
		return false;

	// user already in the channel?  this still counts as success
	if ( m_mapUsers.Find( steamIDUser ) != m_mapUsers.InvalidIndex() )
		return true;

	CGCChatUser user;
	user.m_sPersonaName = sPersonaName;
	user.m_nPermissions = nPermissions;
	m_mapUsers.Insert( steamIDUser, user );

	CGCMsg<MsgGCOtherJoinedChannel_t> msgSend( k_EMsgGCOtherJoinedChannel );
	msgSend.Body().m_unChatChannelID = GetChatID();
	msgSend.AddStrData( g_ChatSymbols.String( sPersonaName ) );
	msgSend.AddUint64Data( steamIDUser.ConvertToUint64() );

	// notify each channel member of the new user
	for ( unsigned int iMap = 0; iMap < m_mapUsers.MaxElement(); ++iMap )
	{
		if ( !m_mapUsers.IsValidIndex( iMap ) )
			continue;

		if ( m_mapUsers.Key(iMap) == steamIDUser )
			continue;

		GGCDOTA()->BSendGCMsgToClient( m_mapUsers.Key( iMap ), msgSend );
	}

	return true;
}

bool CGCChatChannel::BRemoveUser( const CSteamID &steamIDUser )
{
	unsigned int index = m_mapUsers.Find( steamIDUser );
	if ( index == m_mapUsers.InvalidIndex() )
		return false;

	m_mapUsers.RemoveAt( index );

	CGCMsg<MsgGCOtherLeftChannel_t> msgSend( k_EMsgGCOtherLeftChannel );
	msgSend.Body().m_unChatChannelID = GetChatID();
	msgSend.AddUint64Data( steamIDUser.ConvertToUint64() );

	// broadcast message to all channel members telling them this player has left the channel
	for ( unsigned int iMap = 0; iMap < m_mapUsers.MaxElement(); ++iMap )
	{
		if ( !m_mapUsers.IsValidIndex( iMap ) )
			continue;

		GGCDOTA()->BSendGCMsgToClient( m_mapUsers.Key( iMap ), msgSend );
	}

	return true;
}

GC_CON_COMMAND( dump_chat_channel, "Dumps information about specified chat channel" )
{
	if ( args.ArgC() < 2 )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_NEVER, "Usage: dump_chat_channel <channel name>\n" );	
		return;
	}

	CGCChat *pChat = GGCDOTA()->GetGCChat();
	if ( !pChat )
		return;

	CGCChatChannel *pChannel = pChat->FindChannel( args[1] );
	if ( !pChannel )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Chat channel %s not found\n", args[1] );	
		return;
	}

	EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "Dumping users in chat channel %s\n", args[1] );	
	for ( unsigned int i = pChannel->m_mapUsers.FirstInorder(); i != pChannel->m_mapUsers.InvalidIndex(); i = pChannel->m_mapUsers.NextInorder( i ) )
	{
		EmitInfo( SPEW_GC, SPEW_ALWAYS, LOG_ALWAYS, "User[%u] ID = %s Name = %s\n", i, pChannel->m_mapUsers.Key( i ).Render(), g_ChatSymbols.String( pChannel->m_mapUsers.Element( i ).m_sPersonaName ) );
	}
}