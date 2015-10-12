//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with things not otherwise categorized.
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "gcsdk/accountdetails.h"
#include "tf_gc.h"
#include "econ_item_tools.h"
#include "tf_shareddefs.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//-----------------------------------------------------------------------------
// Purpose: Client has sent a message telling us that it wants the server to respawn us
//			once our loadout has been updated. We just forward it onto the server, because
//			this way it's guaranteed to arrive after any loadout changes have been sent.
//-----------------------------------------------------------------------------
class CGCRespawnPostLoadoutChange : public CGCTFJob
{
public:
	CGCRespawnPostLoadoutChange( CGCTF *pGC ) : CGCTFJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
};
bool CGCRespawnPostLoadoutChange::BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
{
	GCSDK::CGCMsg<GCSDK::MsgGCEmpty_t> msg( pNetPacket );
	CSteamID steamID( msg.Hdr().m_ulSteamID );

	CTFUserSession *pUserSession = m_pGCTF->YieldingGetLockedTFUserSession( steamID );
	if ( pUserSession == NULL )
		return true;

	// Get the server the player is on
	const CSteamID gameServerID = pUserSession->GetSteamIDGS();
	if ( !gameServerID.IsValid() )
		return true;

	CGCGSSession *pGameSession = m_pGCTF->FindGSSession( gameServerID );
	if ( pGameSession == NULL )
		return true;

	// Tell the server to respawn the player
	GCSDK::CGCMsg<MsgGCRespawnPostLoadoutChange_t> msg_response( k_EMsgGCRespawnPostLoadoutChange );
	msg_response.Body().m_ulInitiatorSteamID = steamID.ConvertToUint64();
	m_pGCTF->BSendGCMsgToClient( gameServerID, msg_response );

	return true;
}
GC_REG_JOB( CGCTF, CGCRespawnPostLoadoutChange, "CGCRespawnPostLoadoutChange", k_EMsgGCRespawnPostLoadoutChange, GCSDK::k_EServerTypeGC );

//-----------------------------------------------------------------------------
// Purpose: Player chose most helpful friend
//-----------------------------------------------------------------------------
class CGCTFFreeTrial_ChooseMostHelpfulFriend : public CGCTFJob
{
public:
	CGCTFFreeTrial_ChooseMostHelpfulFriend( CGCTF *pGCTF ) : CGCTFJob( pGCTF ) { }

	bool BMarkNewUserAccount( CSQLAccess &sqlAccess, CEconSharedObjectCache *pSOCache )
	{
		CEconGameAccount *pGameAccount = pSOCache->GetGameAccount();
		Assert( pGameAccount != NULL );
		
		if ( ( pGameAccount->Obj().m_unFlags & kGameAccountFlags_NeedToChooseMostHelpfulFriend ) == 0 )
			return false;

		pGameAccount->Obj().m_unFlags &= ~kGameAccountFlags_NeedToChooseMostHelpfulFriend;
		pSOCache->DirtyObjectField( pGameAccount, CSchGameAccount::k_iField_unFlags );
		pSOCache->BYieldingAddWriteToTransaction( pGameAccount, sqlAccess );
		return true;
	}

	void UndoChangesToNewUserAccount( const CSteamID &steamID )
	{
		CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache*)m_pGCTF->YieldingGetLockedSOCache( steamID );
		if ( pSOCache != NULL )
		{
			Assert( pSOCache->GetGameAccount() != NULL );
			pSOCache->GetGameAccount()->Obj().m_unFlags |= kGameAccountFlags_NeedToChooseMostHelpfulFriend;
		}
	}

	bool BMarkFriendAccount( CSQLAccess &sqlAccess, const CSteamID &steamIDFriend, CEconSharedObjectCache *pSOCacheFriend, const CSteamID &steamID, CEconItem **out_ppItem )
	{
		*out_ppItem = NULL;

		CEconGameAccount *pGameAccount = pSOCacheFriend->GetGameAccount();
		Assert( pGameAccount != NULL );

		// verify that the friend owns TF2
		CAccountDetails *pAccountDetails = m_pGCTF->YieldingGetAccountDetails( steamIDFriend );
		if ( pAccountDetails == NULL || !pAccountDetails->BIsSubscribed() )
			return false;

		// give item if this is the first time the user has been thanked
		if ( pGameAccount->Obj().m_unNumNewUsersHelped == 0 )
		{
			// try to create the item
			const uint32 kItemDefID_HelpedNewUserHat = 343;
			CEconItem *pItem = GEconManager()->GetItemFactory().CreateSpecificItem( pGameAccount, kItemDefID_HelpedNewUserHat );
			if ( pItem == NULL )
				return false;
			// setup the item
			pItem->SetAccountID( steamIDFriend.GetAccountID() );
			pItem->SetOrigin( kEconItemOrigin_Earned );
			pItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_EARNED ) );
			pItem->BYieldingAddInsertToTransaction( sqlAccess );
			YieldingAddAuditRecord( &sqlAccess, pItem, steamIDFriend.GetAccountID(), k_EItemActionEarnedItem, steamID.GetAccountID() );
			*out_ppItem = pItem;
		}

		// increase number of users helped
		pGameAccount->Obj().m_unNumNewUsersHelped += 1;
		pSOCacheFriend->DirtyObjectField( pGameAccount, CSchGameAccount::k_iField_unNumNewUsersHelped );
		pSOCacheFriend->BYieldingAddWriteToTransaction( pGameAccount, sqlAccess );

		return true;
	}

	void UndoChangesToFriendAccount( const CSteamID &steamID )
	{
		CEconSharedObjectCache *pSOCache = (CEconSharedObjectCache*)m_pGCTF->YieldingGetLockedSOCache( steamID );
		if ( pSOCache != NULL )
		{
			Assert( pSOCache->GetGameAccount() != NULL );
			pSOCache->GetGameAccount()->Obj().m_unNumNewUsersHelped -= 1;
		}
	}

	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgTFFreeTrialChooseMostHelpfulFriend> msg( pNetPacket );
		CSteamID steamID( msg.Hdr().client_steam_id() );
		CSteamID steamIDFriend( steamID );
		steamIDFriend.SetAccountID( msg.Body().account_id_friend() );

		if ( steamID == steamIDFriend )
			return true;

		if ( !m_pGCTF->BYieldingLockSteamIDPair( steamID, steamIDFriend ) )
			return true;

		CEconSharedObjectCache *pSOCache = GGCEcon()->YieldingGetLockedEconSOCache( steamID );
		CTFSharedObjectCache *pSOCacheFriend = GGCTF()->YieldingGetLockedTFSOCache( steamIDFriend );
		if ( pSOCache == NULL || pSOCacheFriend == NULL )
			return true;

		CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( "HelpedNewUser" );
		
		CSchHelpedNewUserAudit audit;
		audit.m_unAccountIDNewUser = steamID.GetAccountID();
		audit.m_unAccountIDHelper = steamIDFriend.GetAccountID();
		audit.m_RTime32Stamp = CRTime::RTime32TimeCur();
		DbgVerify( sqlAccess.BYieldingInsertRecord( &audit ) );
		
		// our new user account has now thanked someone and so should be marked as unable to thank
		// anyone else
		if ( !BMarkNewUserAccount( sqlAccess, pSOCache ) )
		{
			sqlAccess.RollbackTransaction();
			return true;
		}

		// our thanked account should have a hat created for himself if it's his first time and
		// should have his "thanked by N people" count incremented
		CEconItem *pItem = NULL;
		if ( !BMarkFriendAccount( sqlAccess, steamIDFriend, pSOCacheFriend, steamID, &pItem ) )
		{
			UndoChangesToNewUserAccount( steamID );
			sqlAccess.RollbackTransaction();
			return true;
		}

		if ( !sqlAccess.BCommitTransaction() )
		{
			delete pItem;
			UndoChangesToNewUserAccount( steamID );
			UndoChangesToFriendAccount( steamIDFriend );
			return true;
		}

		// send a message to the user who just got thanked so that they know someone out there likes
		// and/or is stalking them
		{
			GCSDK::CProtoBufMsg<CMsgTFThankedBySomeone> msgThankedNotification( k_EMsgGCFreeTrial_ThankedBySomeone );
			msgThankedNotification.Body().set_thanker_steam_id( steamID.ConvertToUint64() );
			m_pGCTF->BSendGCMsgToClient( steamIDFriend, msgThankedNotification );
		}

		// send a message to the user who did the thanking
		{
			GCSDK::CProtoBufMsg<CMsgTFThankedSomeone> msgThankedNotification( k_EMsgGCFreeTrial_ThankedSomeone );
			m_pGCTF->BSendGCMsgToClient( steamID, msgThankedNotification );
		}

		// update our (thanking newbie) SOCache
		CEconGameAccountClient *pGameAccountClient = pSOCache->GetGameAccountClient();
		if ( pGameAccountClient != NULL )
		{
			pGameAccountClient->Obj().set_need_to_choose_most_helpful_friend( false );
			pSOCache->DirtyObjectField( pGameAccountClient, CSOEconGameAccountClient::kNeedToChooseMostHelpfulFriendFieldNumber );
		}
		pSOCache->SendAllNetworkUpdates();

		// update game account for friend, before sending the new item message
		CEconGameAccount *pGameAccount = pSOCacheFriend->GetGameAccount();
		CTFPlayerInfo *pPlayerInfo = pSOCacheFriend->GetPlayerInfo();
		if ( pGameAccount && pPlayerInfo )
		{
			pPlayerInfo->Obj().set_num_new_users_helped( pGameAccount->Obj().m_unNumNewUsersHelped );
			pSOCacheFriend->DirtyObjectField( pPlayerInfo, CSOTFPlayerInfo::kNumNewUsersHelpedFieldNumber );
		}
		pSOCacheFriend->SendAllNetworkUpdates();

		// update thanked friend's SOCache -- we'll only have an item to add if this is the first time
		// we've ever been thanked
		if ( pItem )
		{
			ADDOBJECT( pSOCacheFriend, pItem );
		}

		return true;
	}
};

GC_REG_JOB( CGCTF, CGCTFFreeTrial_ChooseMostHelpfulFriend, "CGCTFFreeTrial_ChooseMostHelpfulFriend", k_EMsgGCFreeTrial_ChooseMostHelpfulFriend, k_EServerTypeGC )

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
class CGCTFRequestTF2Friends : public CGCTFJob
{
public:
	CGCTFRequestTF2Friends( CGCTF *pGCTF ) : CGCTFJob( pGCTF ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgTFRequestTF2Friends> msg( pNetPacket );
		CSteamID steamID( msg.Hdr().client_steam_id() );

		CTFUserSession *pUserSession = m_pGCTF->YieldingGetLockedTFUserSession( steamID );
		if ( pUserSession == NULL )
			return true;

		CSteamID steamIDFriend = steamID;
		CProtoBufMsg<CMsgTFRequestTF2FriendsResponse> msg_response( k_EMsgGCRequestTF2FriendsResponse );
		for ( int i = 0; i < msg.Body().account_ids_size(); ++i )
		{
			uint32 unAccountID = msg.Body().account_ids( i );
			steamIDFriend.SetAccountID( unAccountID );

			CAccountDetails *pAccountDetails = m_pGCTF->YieldingGetAccountDetails( steamIDFriend );
			if ( pAccountDetails == NULL || pAccountDetails->BIsSubscribed() == false || pAccountDetails->BIsFreeTrialAccountOrDemo() || pAccountDetails->BIsVacBanned() || pAccountDetails->BIsCyberCafe() || pAccountDetails->BIsSchoolAccount() )
				continue;
			msg_response.Body().add_account_ids( unAccountID );
		}

		m_pGCTF->BSendGCMsgToClient( steamID, msg_response );
		return true;
	}
};

GC_REG_JOB( CGCTF, CGCTFRequestTF2Friends, "CGCTFRequestTF2Friends", k_EMsgGCRequestTF2Friends, k_EServerTypeGC )


//-----------------------------------------------------------------------------
// Add a custom texture to the item
//-----------------------------------------------------------------------------
class CGCustomizeItemTexture : public CGCToolJob
{
public:
	CGCustomizeItemTexture( CGCEcon *pGC ) : CGCToolJob( pGC ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket );
	EGCMsgResponse PerformCustomizeItemTexture( GCSDK::CGCMsg< MsgGCCustomizeItemTexture_t > *msg );
};

GC_REG_JOB( CGCEcon, CGCustomizeItemTexture, "CGCustomizeItemTexture", k_EMsgGCCustomizeItemTexture, k_EServerTypeGC );

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
bool CGCustomizeItemTexture::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CGCMsg< MsgGCCustomizeItemTexture_t > msg( pNetPacket );

	EGCMsgResponse response = k_EGCMsgResponseInvalid;
	if( InitToolJob( msg.Hdr().m_ulSteamID ) )
	{
		response = PerformCustomizeItemTexture( &msg );
	}

	// Send the response to the crafter
	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCCustomizeItemTextureResponse );
	msg_response.Body().m_nResponseIndex = 0;
	msg_response.Body().m_eResponse = response;
	GGCEcon()->BReplyToMessage( msg_response, msg );

	return true;
}

static int SendSteamRemoteStorageRequest( GCSDK::CSteamAPIRequest &request, KeyValues *pKVResponse )
{
	// if the GC is busy, wait until a reasonable number of outgoing webapi jobs are running before we continue
	GJobCur().BYieldingThrottle( k_EJobThrottleWebAPIOutgoing );

	CHTTPResponse apiResponse;
	if ( !GGCBase()->BYieldingSendHTTPRequest( &request, &apiResponse ) )
	{
		EmitError( SPEW_GC, "Web call to %s did not get a response.\n", request.GetURL() );
		return k_EResultTimeout;
	}

	if ( k_EHTTPStatusCode200OK != apiResponse.GetStatusCode() )
	{
		EmitError( SPEW_GC, "Web call to %s got failure code %d\n", request.GetURL(), apiResponse.GetStatusCode() );

//		if ( k_EResultOK != pKVResponse->GetInt( "result", k_EResultFail ) )
//		{
//			EmitError( SPEW_GC, "Web call to %s failed with error %d: %s\n", 
//					   request.GetURL(),
//					   pKVResponse->GetInt( "error/errorcode", k_EResultFail ), 
//					   pKVResponse->GetString( "error/errordesc" ) );
//			return pKVResponse->GetInt( "error/errorcode", k_EResultFail );
//		}

		return k_EResultFail;
	}

	pKVResponse->UsesEscapeSequences( true );
	if ( !pKVResponse->LoadFromBuffer( "webResponse", *apiResponse.GetBodyBuffer() ) )
	{
		EmitError( SPEW_GC, "Web call to %s failed to parse keyvalues result\n", request.GetURL(), apiResponse.GetStatusCode() );
	}

	return k_EResultOK;
}

//-----------------------------------------------------------------------------
// 
//-----------------------------------------------------------------------------
EGCMsgResponse CGCustomizeItemTexture::PerformCustomizeItemTexture( CGCMsg< MsgGCCustomizeItemTexture_t > *msg )
{
	// Validate that we own the Tool
	CEconItem* pTool = GetValidatedOwnedItem( msg->Body().m_unToolItemID );
	if ( !pTool )
		return k_EGCMsgResponseNoMatch;

	// Validate that we own the subject Item
	CEconItem* pItem = GetValidatedOwnedItem( msg->Body().m_unSubjectItemID );
	if ( !pItem )
		return k_EGCMsgResponseNoMatch;

	Assert( pItem->GetItemDefinition() );

	if ( !CEconSharedToolSupport::ToolCanApplyTo( pTool, pItem ) )
	{
		EmitError( SPEW_GC, "Customize item texture request for %s, but mismatched capabilities.\n", m_ownerID.Render() );
		return k_EGCMsgResponseNoMatch;
	}

	// First, find the definition of the custom_texture
	static CSchemaAttributeDefHandle pAttr_CustomTextureIdLo( "custom texture lo" );
	static CSchemaAttributeDefHandle pAttr_CustomTextureIdHi( "custom texture hi" );

	if ( !pAttr_CustomTextureIdLo || !pAttr_CustomTextureIdHi )
	{
		EmitError( SPEW_GC, "Customize item texture request for %s, but the '%s' or '%s' attributes aren't in our schema.\n", m_ownerID.Render(), pAttr_CustomTextureIdLo.GetName(), pAttr_CustomTextureIdHi.GetName() );
		return k_EGCMsgResponseNoMatch;
	}

	// Cloud ID of UGC file
	UGCHandle_t unImageUGCHandle = msg->Body().m_unImageUGCHandle;

	// Make web API request to verify that this steam user actually owns the file, and that t is the size we expect
	{
		CSteamAPIRequest apiRequest( k_EHTTPMethodGET, "ISteamRemoteStorage", "GetUGCFileDetails", 1 );
		apiRequest.SetGETParamUInt64( "steamid",  m_ownerID.ConvertToUint64() );
		apiRequest.SetGETParamUInt32( "appid", GGCBase()->GetAppID() );
		apiRequest.SetGETParamUInt64( "ugcid", unImageUGCHandle );

		KeyValuesAD kvAPIResponse( "response" );
		const int iResult = SendSteamRemoteStorageRequest( apiRequest, kvAPIResponse );
		if ( k_EResultOK != iResult )
		{
			EmitError( SPEW_GC, "Customize item texture request for %s, but failed to get info from UFS.\n", m_ownerID.Render() );
			return k_EGCMsgResponseNoMatch;
		}

		int nFileSize = kvAPIResponse->GetInt( "size", -1 );
		if ( nFileSize <= 0 || nFileSize > k_nMaxCustomImageFileSize )
		{
			EmitError( SPEW_GC, "Customize item texture request for %s, but cloud file %08X%08X has invalid size %d.\n",
				m_ownerID.Render(), (uint32)(unImageUGCHandle >> 32), (uint32)(unImageUGCHandle), nFileSize );
			return k_EGCMsgResponseNoMatch;
		}
	}

	// Make web API request to mark the file as used by the GC.
	{
		CSteamAPIRequest apiRequest( k_EHTTPMethodPOST, "ISteamRemoteStorage", "SetUGCUsedByGC", 1 );
		apiRequest.SetPOSTParamUInt64( "steamid",  m_ownerID.ConvertToUint64() );
		apiRequest.SetPOSTParamUInt32( "appid", GGCBase()->GetAppID() );
		apiRequest.SetPOSTParamUInt64( "ugcid", unImageUGCHandle );
		apiRequest.SetPOSTParamBool( "used", true );

		KeyValuesAD kvAPIResponse( "response" );
		const int iResult = SendSteamRemoteStorageRequest( apiRequest, kvAPIResponse );
		if ( k_EResultOK != iResult )
		{
			EmitError( SPEW_GC, "Customize item texture request for %s, but failed to mark UFS file %08X%08X as used by GC.\n",
				m_ownerID.Render(), (uint32)(unImageUGCHandle >> 32), (uint32)(unImageUGCHandle) );
			return k_EGCMsgResponseNoMatch;
		}
	}

	CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "CustomizeItemTexture" );

	// Make a new item that's a copy of the original item, with an added RGB attribute
	CEconItem *pNewItem = new CEconItem();
	*pNewItem = *pItem;

	// It needs a new ID
	pNewItem->SetItemID( GEconManager()->GetItemFactory().GetNextID() );

	// set the attribute as the ID of where we can get the custom texture from the CDN
	uint16 iLoAttribDefIndex = pAttr_CustomTextureIdLo->GetDefinitionIndex();
	uint16 iHiAttribDefIndex = pAttr_CustomTextureIdHi->GetDefinitionIndex();
	pNewItem->AddOrSetCustomIntAttribute( iLoAttribDefIndex, (uint32)(unImageUGCHandle) );
	pNewItem->AddOrSetCustomIntAttribute( iHiAttribDefIndex, (uint32)(unImageUGCHandle >> 32) );

	// Now add the new item to the transaction, delete the old item, and delete the tool
	if ( !m_pSession->BYieldingAddItemToTransaction( &sqlAccess, pNewItem, k_EItemActionCustomizeItemTexture_Add, 0 ) ||
		 !m_pSession->BYieldingAddRemoveItemToTransaction( &sqlAccess, pItem, k_EItemActionCustomizeItemTexture_Remove, 0 ) ||
		 !m_pSession->BYieldingAddRemoveItemToTransaction( &sqlAccess, pTool, k_EItemActionCustomizeItemTexture_Remove, 0 ) )
	{
		delete pNewItem;
		return k_EGCMsgResponseNoMatch;
	}

	// Commit this to the db.
	if ( sqlAccess.BCommitTransaction() )
	{
		CEconEquipInstance::TransferEquippedState( m_ownerID.GetAccountID(), m_pSession, pItem, pNewItem );

		m_pSession->GetSOCache()->SendAllNetworkUpdates();
		// destroy first, so that the old item is removed on the client first
		m_pSession->GetSOCache()->BDestroyObject( *pItem, false );
		m_pSession->GetSOCache()->BDestroyObject( *pTool, false );
		ADDOBJECT( m_pSession->GetSOCache(), pNewItem );
	}
	else
	{
		EmitError( SPEW_GC, "Unable to commit customize item texture request for %s to the db.\n", m_ownerID.Render() );
		delete pNewItem;
		return k_EGCMsgResponseNoMatch;
	}

	return k_EGCMsgResponseOK;
}

//-----------------------------------------------------------------------------
// Purpose: 
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobIncrementKillCountAttribute : public CGCEconJob
{
public:
	CGCJobIncrementKillCountAttribute( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobIncrementKillCountAttribute::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgIncrementKillCountAttribute> msg( pNetPacket );

	CSteamID serverSteamID( msg.Hdr().client_steam_id() ),
			 killerSteamID( msg.Body().killer_steam_id() ),
			 victimSteamID( msg.Body().victim_steam_id() );

	// If we're in a non-public universe, allow ourselves to track kills from bots and/or anything
	// else without a valid session.
	bool bRequireVictimSession = (GGCHost()->GetUniverse() == k_EUniversePublic);

	// Make sure the server and both players all have active sessions.
	CEconGSSession	 *pServerSession = m_pGCEcon->FindEconGSSession( serverSteamID );					// non-locked
	CEconUserSession *pKillerSession = m_pGCEcon->YieldingGetLockedEconUserSession( killerSteamID ),	// locked
					 *pVictimSession = m_pGCEcon->FindEconUserSession( victimSteamID );					// non-locked
	if( !pServerSession || !pKillerSession || (bRequireVictimSession && !pVictimSession) )
	{
		EmitWarning( SPEW_GC, 4, "Kill count attribute modification for %s missing some of server/killer/victim session\n", killerSteamID.Render() );
		return true;
	}

	// ignore any requests to upgrade stats based on self-murder -- this is here to catch cases
	// where the client sends information to the GC because we have a bug in the gameplay code
	// somewhere
	if ( killerSteamID == victimSteamID )
		return true;

	// make sure the killer and the victim are on the same server
	if ( pKillerSession->GetSteamIDGS() != serverSteamID ||
		(bRequireVictimSession && pVictimSession->GetSteamIDGS() != serverSteamID) )
	{
		EmitWarning( SPEW_GC, 4, "Kill count attribute modification for %s has mismatched killer/victim server sessions\n", killerSteamID.Render() );
		return true;
	}

	// find this item on the killer account
	const uint64 cunItemID = msg.Body().item_id();
	CEconItem soIndex;
	soIndex.SetItemID( cunItemID );
	CEconItem *pItem = (CEconItem *)pKillerSession->GetSOCache()->FindSharedObject( soIndex );
	if ( !pItem )
	{
		EmitWarning( SPEW_GC, 4, "Kill count attribute modification for %s using item %llu, which he doesn't own.\n", killerSteamID.Render(), cunItemID );
		return true;
	}

	// what type of event are we counting?
	uint32 unEventType = msg.Body().has_event_type() ? msg.Body().event_type() : kKillEaterEvent_PlayerKill;

	// we intentionally ignore the return value here -- we processed the job in any event
	PerformIncrementKillEaterAttributeScore( pKillerSession, pItem, unEventType, 1, false );

	return true;
}

GC_REG_JOB( CGCEcon, CGCJobIncrementKillCountAttribute, "CGCJobIncrementKillCountAttribute", k_EMsgGC_IncrementKillCountAttribute, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: 
// Input  : pNetPacket - received message
//-----------------------------------------------------------------------------
class CGCJobUpdatePeriodicEvent : public CGCEconJob
{
public:
	CGCJobUpdatePeriodicEvent( CGCEcon *pGC ) : CGCEconJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCJobUpdatePeriodicEvent::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg<CMsgUpdatePeriodicEvent> msg( pNetPacket );

	CSteamID serverSteamID( msg.Hdr().client_steam_id() ),
		     playerSteamID( msg.Body().account_id(), GGCHost()->GetUniverse(), k_EAccountTypeIndividual );

	// Make sure the server and player have active sessions.
	CEconGSSession	 *pServerSession = m_pGCEcon->FindEconGSSession( serverSteamID );					// non-locked
	CEconUserSession *pPlayerSession = m_pGCEcon->YieldingGetLockedEconUserSession( playerSteamID );	// locked
	if ( !pServerSession || !pPlayerSession )
	{
		EmitWarning( SPEW_GC, 4, "Update periodic score for %s missing server or player session\n", playerSteamID.Render() );
		return true;
	}

	// what type of event are we processing?
	uint32 unEventType = msg.Body().event_type();
	uint32 unAmount = msg.Body().amount();

	GCSDK::CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "ServerUpdatePeriodicEvent" );
	
	GGCEcon()->BYieldingIncrementPeriodicScore( sqlAccess, playerSteamID.GetAccountID(), (eEconPeriodicScoreEvents)unEventType, unAmount );
	if ( !sqlAccess.BCommitTransaction() )
	{
		EmitWarning( SPEW_GC, 4, "Update periodic score for %s failed to commit\n", playerSteamID.Render() );
	}

	return true;
}

GC_REG_JOB( CGCEcon, CGCJobUpdatePeriodicEvent, "CGCJobUpdatePeriodicEvent", k_EMsgGC_UpdatePeriodicEvent, k_EServerTypeGC );


//-----------------------------------------------------------------------------
// Purpose: Helper function that does the work to adjust the stored attribute values
//			for a kill-eater item and send out appropriate notifications/errors
//			based on state transitions.
// Input  : bGCOrigination - true if this increment event originated from trusted code
//							 on the GC (ie., gift giving); false if this event could
//							 have originated from untrusted client code (ie., in-game
//							 kill); certain event types can only be adjusted from
//							 trusted code for security reasons
//-----------------------------------------------------------------------------
bool PerformIncrementKillEaterAttributeScore( CEconUserSession *pLockedOwnerSession, CEconItem *pItem, uint32 unEventType, uint32 unIncrementCount, bool bGCOrigination )
{
	Assert( pLockedOwnerSession );
	// Assert( pParentJob );
	// Assert( GGCGameBase()->PJobHoldingLock( pLockedOwnerSession->GetSteamID() ) == pParentJob );
	Assert( pItem );

	const uint32 unOwnerAccountID = pItem->GetAccountID();

	// is this event entirely out of our supported range?
	if ( GetItemSchema()->GetKillEaterScoreTypeLocString( unEventType ) == NULL )
	{
		EmitError( SPEW_GC, "Kill count attribute modification for account %i but the schema doesn't understand the score type %i on item %llu.\n", unOwnerAccountID, unEventType, pItem->GetItemID() );
		return true;
	}

	// if this call is coming from somewhere besides the GC (ie., game server, game client), check to make
	// sure that they have permission to do the update
	if ( !bGCOrigination && GetItemSchema()->GetKillEaterScoreTypeGCOnlyUpdate( unEventType ) )
	{
		EmitWarning( SPEW_GC, 4, "Kill count attribute modification for account %i attempting to increment locked stat of type %i on item %llu.\n", unOwnerAccountID, unEventType, pItem->GetItemID() );
		return true;
	}

	for ( int i = 0; i < GetKillEaterAttrPairCount(); i++ )
	{
		// make sure we understand the attributes we're trying to look up -- this doesn't mean "do the objects
		// have these attributes", but instead "does the schema know these attributes exist"?
		const CEconItemAttributeDefinition *pAttribKillEater		  = GetKillEaterAttrPair_Score(i);
		const CEconItemAttributeDefinition *pAttribKillEaterScoreType = GetKillEaterAttrPair_Type(i);

		if ( !pAttribKillEater )
		{
			EmitError( SPEW_GC, "Kill count attribute modification but the schema doesn't understand the score attribute in slot %i'.\n", i );
			return true;
		}

		if ( !pAttribKillEaterScoreType )
		{
			EmitError( SPEW_GC, "Kill count attribute modification but the schema doesn't understand the type attribute in slot %i.\n", i );
			return true;
		}

		// make sure this item even has a kill count attribute we're looking for -- end the search as soon
		// as we find an attribute we don't have at all; this means we won't look for "kill eater 3" if we
		// can't find "kill eater 2"
		uint32 unKillEaterAttrValue;
		if ( !pItem->FindAttribute( pAttribKillEater, &unKillEaterAttrValue ) )
		{
			break;
		}

		// make sure that the event type we're updating corresponds to the event type on the item; note
		// that early kill eater weapons don't have an event type so we assume that corresponds to "track
		// kills".
		uint32 unKillEaterScoreTypeAttrValue = kKillEaterEvent_PlayerKill;
		
		// Kyle says: this an int attribute and it's stored as an int and should be read as an int except
		//			  for when it's a static attribute, which will ignore everything I just mentioned and
		//			  force it to be a float always because why God why
		float fKillEaterScoreTypeAttrValue;
		if ( pItem->FindAttribute( pAttribKillEaterScoreType, &fKillEaterScoreTypeAttrValue ) )
		{
			unKillEaterScoreTypeAttrValue = (uint32)fKillEaterScoreTypeAttrValue;
		}

		// this isn't the attribute we're trying to track
		if ( unEventType != unKillEaterScoreTypeAttrValue )
		{
			continue;
		}

		// set new attribute value and dirty attribute field to resend to client
		const uint32 unNewKillCount = unKillEaterAttrValue + unIncrementCount;
		pItem->AddOrSetCustomIntAttribute( pAttribKillEater->GetDefinitionIndex(), unNewKillCount );

		pLockedOwnerSession->GetSOCache()->DirtyObjectField( pItem, CEconItem::kUpdateFieldIDType_IntAttributeID | pAttribKillEater->GetDefinitionIndex() );
		pLockedOwnerSession->GetSOCache()->SendAllNetworkUpdates();
		GGCEcon()->AddCacheToWritebackQueue( pLockedOwnerSession->GetSOCache() );

		// only send updates for level changes on the base stat we're tracking, not other bonus stats
		if ( i == 0 )
		{
			const char *pszLevelBlockName = GetItemSchema()->GetKillEaterScoreTypeLevelingDataName( unEventType );
			if ( pszLevelBlockName == NULL )
			{
				pszLevelBlockName = KILL_EATER_RANK_LEVEL_BLOCK_NAME;
			}

			const CItemLevelingDefinition *pOldLevel = GetItemSchema()->GetItemLevelForScore( pszLevelBlockName, unKillEaterAttrValue ),
										  *pNewLevel = GetItemSchema()->GetItemLevelForScore( pszLevelBlockName, unNewKillCount );

			// It is possible for whatever reason to get into this code before the item schema has finished intializing. If
			// that's the case, or if we have no level definitions for whatever reason, we won't be able to return a reference
			// so instead we return pointers. A NULL should never be returned unless our array is empty, but if it is we give
			// up temporarily and don't show upgrade messages. The kill count will still update correctly.
			if ( pOldLevel && pNewLevel && pNewLevel->GetLevel() > pOldLevel->GetLevel() )
			{
				// The weapon leveled up!
				const CSteamID gameServerID = pLockedOwnerSession->GetSteamIDGS();
				CGCGSSession *pGameSession = GGCGameBase()->FindGSSession( gameServerID );
				if ( pGameSession )
				{
					for ( int i = 0; i < pGameSession->GetUserCount(); ++i )
					{
						const CSteamID &playerSteamID = pGameSession->GetUserID( i );

						CProtoBufMsg<CMsgTFIncrementKillCountResponse> msg_response( k_EMsgGC_IncrementKillCountResponse );

						msg_response.Body().set_killer_account_id( unOwnerAccountID );
						msg_response.Body().set_num_kills( unNewKillCount );
						msg_response.Body().set_item_def( pItem->GetDefinitionIndex() );
						msg_response.Body().set_level_type( unEventType );

						GGCEcon()->BSendGCMsgToClient( playerSteamID, msg_response );
					}
				}
			}
		}

		// If we got down to here, we've done whatever updates and notifications we need to do, so
		// we're done!
		return true;
	}

	// we couldn't find the specific score type we were looking for above, so we just error out
	// and give up here
	EmitWarning( SPEW_GC, 4, "Kill count attribute modification for account %i, using item %llu, which doesn't track kill stats of type %i.\n",
				 unOwnerAccountID, pItem->GetItemID(), unEventType );
	return false;
}
