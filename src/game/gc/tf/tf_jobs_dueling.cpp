//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with dueling
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "gcsdk/accountdetails.h"
#include "gcsdk/gcleaderboardapi.h"
#include "gcsdk/gcmsg.h"
#include "gcsdk/sqlaccess/sqlaccess.h"
#include "gcsdk/sharedobjecttransaction.h"
#include "tf_gcmessages.h"
#include "tf_gc.h"
#include "tf_duel_summary.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

//-----------------------------------------------------------------------------

using namespace GCSDK;

const uint32 kMaxDuelingMedalLevel = 100;

GCConVar cv_duel_ban_minutes( "duel_ban_minutes", "10" );

static CSchemaItemDefHandle g_DuelingMedals[] =
{
	CSchemaItemDefHandle( "Duel Medal Bronze" ),
	CSchemaItemDefHandle( "Duel Medal Silver" ),
	CSchemaItemDefHandle( "Duel Medal Gold" ),
	CSchemaItemDefHandle( "Duel Medal Plat" ),
};

static bool IsDuelingMedal( const CEconItemDefinition *pItemDef )
{
	for ( int i = 0; i < ARRAYSIZE( g_DuelingMedals ); ++i )
	{
		if ( g_DuelingMedals[i] == pItemDef )
		{
			return true;
		}
	}
	return false;
}


static const CEconItemDefinition *GetDuelingMedalDefinitionForLevel( uint32 unLevel )
{
	const uint32 kDuelingMedalCount = (ARRAYSIZE( g_DuelingMedals ) );

	const uint32 kNumDivisions = kMaxDuelingMedalLevel / kDuelingMedalCount;
	uint32 idx = min ( unLevel / kNumDivisions, kDuelingMedalCount - 1 );
	return g_DuelingMedals[idx];
}


//-----------------------------------------------------------------------------
// Send a duel canceled message to the message recipient
//-----------------------------------------------------------------------------
static void SendDuelStatusCancelled( const CSteamID &steamIDInitiator, const CSteamID &steamIDTarget, const CSteamID &steamIDMessageRecipient )
{
	GCSDK::CGCMsg<MsgGC_Duel_Status_t> msg( k_EMsgGC_Duel_Status );
	msg.Body().m_usStatus = kDuel_Status_Cancelled;
	msg.Body().m_ulInitiatorSteamID = steamIDInitiator.ConvertToUint64();
	msg.Body().m_ulTargetSteamID = steamIDTarget.ConvertToUint64();
	GGCEcon()->BSendGCMsgToClient( steamIDMessageRecipient, msg );
}


//-----------------------------------------------------------------------------
// Duel Mini-Game Response
// Target of duel responding to challenge
//-----------------------------------------------------------------------------
class CGC_Duel_Response : public CGCTFJob
{
public:
	CGC_Duel_Response( CGCTF *pGC ) : CGCTFJob( pGC ) { }

	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CGCMsg<MsgGC_Duel_Response_t> msg( pNetPacket );
		CSteamID steamIDTarget( msg.Hdr().m_ulSteamID );

		// still logged in?
		CTFUserSession *pUserSessionTarget = m_pGCTF->FindTFUserSession( steamIDTarget );
		if ( pUserSessionTarget == NULL )
		{
			return true;
		}

		// must still be playing
		const CSteamID gameServerID = pUserSessionTarget->GetSteamIDGS();
		CTFGSSession *pTFGameSession = m_pGCTF->FindTFGSSession( gameServerID );		
		if ( pTFGameSession == NULL )
		{
			return true;
		}

		// initiator must still be playing
		CSteamID steamIDInitiator( msg.Body().m_ulInitiatorSteamID );
		CTFUserSession *pUserSessionInitiator = m_pGCTF->YieldingGetLockedTFUserSession( steamIDInitiator );
		if ( pUserSessionInitiator == NULL )
		{
			return true;
		}

		// initiator must still be in the same game
		if ( pUserSessionInitiator->GetSteamIDGS() != gameServerID )
		{
			return true;
		}

		// check to see if the duel request still exists and hasn't been started
		const duel_minigame_t *pDuel = pTFGameSession->Duel_GetExisting( steamIDInitiator, steamIDTarget );
		if ( pDuel == NULL )
		{
			SendDuelStatusCancelled( steamIDInitiator, steamIDTarget, steamIDTarget );
			return true;
		}

		// someone is sending a bad message...
		if ( pDuel->m_bStarted == true )
		{
			GCSDK::EmitError( GCSDK::SPEW_GC, "Received message from %s to accept a duel that has already been started!\n",
							  steamIDTarget.Render() );
			return true;
		}

		// check to see if either party is already in a duel
		// and if so, remove this request (should've already been cancelled, but just in case)
		// and send a message that the duel has been cancelled
		if ( pTFGameSession->Duel_IsInADuel( steamIDTarget ) ||
			 pTFGameSession->Duel_IsInADuel( steamIDInitiator ) )
		{
			SendDuelStatusCancelled( steamIDInitiator, steamIDTarget, steamIDTarget );
			pTFGameSession->Duel_Remove( steamIDInitiator, steamIDTarget );
			return true;
		}

		extern bool BYieldingHandleDuelResponse( CTFGSSession *pTFGameSession, const CSteamID &steamIDInitiator, const CSteamID &steamIDTarget, bool bAccepted, uint8 usPlayerClass );
		if ( BYieldingHandleDuelResponse( pTFGameSession, steamIDInitiator, steamIDTarget, msg.Body().m_bAccepted, pDuel->m_usAsPlayerClass ) == false )
		{
			SendDuelStatusCancelled( steamIDInitiator, steamIDTarget, steamIDTarget );
			pTFGameSession->Duel_Remove( steamIDInitiator, steamIDTarget );
			return true;
		}

		return true;
	}
};
GC_REG_JOB( CGCTF, CGC_Duel_Response, "CGC_Duel_Response", k_EMsgGC_Duel_Response, GCSDK::k_EServerTypeGC );

//-----------------------------------------------------------------------------
// gameserver => GC
//-----------------------------------------------------------------------------

extern bool BYieldingDecrementQuantityAndRemoveIfNonpositive( GCSDK::CSharedObjectTransaction &transaction, CEconUserSession *pOwnerSession, CEconItem *pItem, EItemAction itemAction, uint32 unData );

class CGC_Duel_Results : public CGCGameBaseJob
{
public:
	CGC_Duel_Results( CGCEcon *pGC ) : CGCGameBaseJob( pGC ) { }

	bool BYieldingAddDuelHistory( GCSDK::CSQLAccess &sqlAccess, const CSteamID &steamIDInitiator, const CSteamID &steamIDTarget, uint32 unScoreInitiator, uint32 unScoreTarget, eDuelEndReason reason, uint32 rtTimestamp )
	{
		CSchDuelHistory history;
		history.m_RTime32Stamp = rtTimestamp;
		history.m_unAccountIDInitiator = steamIDInitiator.GetAccountID();
		history.m_unAccountIDTarget = steamIDTarget.GetAccountID();
		history.m_unScoreInitiator = unScoreInitiator;
		history.m_unScoreTarget = unScoreTarget;
		history.m_eDuelEndReason = reason;
		// and finally insert it
		return sqlAccess.BYieldingInsertRecord( &history );
	}

	/**
	 * Give out a dueling medal if the user doesn't already have a dueling medal
	 */
	bool BYieldingGiveDuelingMedal( GCSDK::CSharedObjectTransaction& transaction, CEconUserSession *pEconUserSession, GCSDK::CGCSharedObjectCache *pSOCache, const CSteamID &steamIDInitiator, uint32 rtTimestamp, uint32 unNumWins, uint32 unNumWinsPrevious )
	{
		Assert( pEconUserSession );
		Assert( pSOCache );
		Assert( pSOCache == pEconUserSession->GetSOCache() );

		static CSchemaAttributeDefHandle pAttr_EventDate( "event date" );

		const CSteamID steamID = pSOCache->GetOwner();

		bool bHasDuelingMedal = false;
		
		const uint32 unMaxLevel = GetItemSchema()->GetMaxLevel();
		const uint32 unOldLevel_Uncapped = 1 + ( unNumWinsPrevious / kWinsPerLevel );
		const uint32 unNewLevel_Uncapped = 1 + ( unNumWins / kWinsPerLevel );
		const uint32 unNewLevel = min( unNewLevel_Uncapped, unMaxLevel );

		CEconItem *pExistingMedal = NULL;
		GCSDK::CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CEconItem::k_nTypeID, true );
		if ( pTypeCache )
		{
			// remove any dueling badges that are not the right level
			for ( uint32 i = 0; i < pTypeCache->GetCount(); ++i )
			{
				CEconItem *pItem = (CEconItem*)( pTypeCache->GetObject( i ) );
				if ( IsDuelingMedal( pItem->GetItemDefinition() ) )
				{
					// if we have a different level, then remove the old item
					if ( unNewLevel != pItem->GetItemLevel() )
					{
						if ( !transaction.BRemoveObject( pSOCache, pItem ) )
							return false;

						pExistingMedal = pItem;
					}
					else
					{
						bHasDuelingMedal = true;
					}
				}
			}
		}
		if ( bHasDuelingMedal == false )
		{
			const CEconItemDefinition *pDuelingMedalDef = GetDuelingMedalDefinitionForLevel( unNewLevel );
			Assert( pDuelingMedalDef );

			CEconItem *pItem = GEconManager()->GetItemFactory().CreateSpecificItem( pSOCache, pDuelingMedalDef->GetDefinitionIndex() );
			if ( !pItem )
			{
				GCSDK::EmitError( GCSDK::SPEW_GC, "Could not create duel medal for user %s", steamID.Render() );
			}
			else 
			{
				if ( pExistingMedal )
				{
					// keep same inventory spot
					pItem->SetInventoryToken( pExistingMedal->GetInventoryToken() );
					// and same receive date
					pExistingMedal->HasAttribute( pAttr_EventDate->GetDefinitionIndex(), *GEconManager()->GetItemSchema(), (float*)&rtTimestamp );
					pItem->AddOrSetCustomIntAttribute( pAttr_EventDate->GetDefinitionIndex(), rtTimestamp );
				}
				else
				{
					pItem->AddOrSetCustomIntAttribute( pAttr_EventDate->GetDefinitionIndex(), rtTimestamp );
					pItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_EARNED ) );
					pItem->SetOrigin( kEconItemOrigin_Earned );
				}					
				pItem->SetItemLevel( unNewLevel );
				pItem->SetFlags( kEconItemFlag_CannotTrade );

				if ( !transaction.BAddNewObject( pSOCache, pItem ) )
					return false;
			}
		}
		// leveled up? give rewards
		if ( unNewLevel_Uncapped > unOldLevel_Uncapped )
		{
			return AddLevelUpRewards( transaction, pEconUserSession, steamIDInitiator );
		}

		return true;
	}

	bool AddLevelUpRewards( GCSDK::CSharedObjectTransaction& transaction, CEconUserSession *pSession, const CSteamID &steamIDInitiator  )
	{
		static CSchemaItemDefHandle pItemDef_DuelingMiniGame( "Duel MiniGame" );

		GCSDK::CGCSharedObjectCache *pSOCache = pSession->GetSOCache();
		// first, give them another dueling mini-game
		{
			CEconItem *pItem = GEconManager()->GetItemFactory().CreateSpecificItem( pSOCache, pItemDef_DuelingMiniGame->GetDefinitionIndex() );
			if ( pItem )
			{
				// mark as earned
				pItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_EARNED ) );
				pItem->SetOrigin( kEconItemOrigin_Earned );

				if ( !transaction.BAddNewObject( pSOCache, pItem ) )
					return false;
			}
			else
			{
				GCSDK::EmitError( GCSDK::SPEW_GC, "Could not create duel minigame for user %s", pSession->GetSteamID().Render() );
			}
		}

		// now drop stuff from the loot list
		static CSchemaLootListDefHandle pLootListDef_MiniGame( "dueling_minigame_loot_list" );
		static CSchemaLootListDefHandle pLootListDef_MiniGame_FreeTrial( "dueling_minigame_free_trial_loot_list" );
		
		const CEconLootListDefinition *pLootListDef = pSession->GetEconSOCache()->GetIsFreeAccount() ? pLootListDef_MiniGame_FreeTrial : pLootListDef_MiniGame;
		if ( pLootListDef )
		{
			CEconItem *pItem = pLootListDef->GenerateSingleRollSingleItem( pSession->GetEconGameAccount() );
			if ( pItem )
			{
				// mark as earned
				pItem->SetInventoryToken( GetUnacknowledgedPositionFor( UNACK_ITEM_EARNED ) );
				pItem->SetOrigin( kEconItemOrigin_Earned );

				if ( !transaction.BAddNewObject( pSOCache, pItem ) )
					return false;
			}
			else
			{
				GCSDK::EmitError( GCSDK::SPEW_GC, "Could not item from dueling_minigame_loot_list %s", pSession->GetSteamID().Render() );
			}
		}

		return true;
	}

	uint32 YieldingGetNumWins( GCSDK::CGCSharedObjectCache *pSOCache )
	{
		Assert( pSOCache );

		GCSDK::CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CTFDuelSummary::k_nTypeID, true );
		CTFDuelSummary *pDuelSummary = (CTFDuelSummary*)pTypeCache->GetObject( 0 );

		if ( pDuelSummary )
		{
			return pDuelSummary->Obj().duel_wins();
		}
		return 0;
	}

	bool BYieldingUpdateDuelSummary( GCSDK::CSharedObjectTransaction& transaction, GCSDK::CGCSharedObjectCache *pSOCache, const CSteamID &steamIDOpponent, eDuelStatus duelStatus, uint32 rtTimestamp )
	{
		Assert( pSOCache );

		CTFDuelSummary *pDuelSummary = pSOCache->GetSingleton<CTFDuelSummary>();
		if ( !pDuelSummary )
			return true;

		// note that we'll be updating the properties of this duel summary object
		transaction.AddManagedObject( pSOCache, pDuelSummary );

		bool bSuccess = true;

		// update last opponent
		if ( pDuelSummary->Obj().last_duel_account_id() != steamIDOpponent.GetAccountID() )
		{
			pDuelSummary->Obj().set_last_duel_account_id( steamIDOpponent.GetAccountID() );
			bSuccess &= transaction.BModifiedObject( pDuelSummary, CSOTFDuelSummary::kLastDuelAccountIdFieldNumber );
		}
		// update timestamp
		pDuelSummary->Obj().set_last_duel_timestamp( rtTimestamp );
		pSOCache->DirtyObjectField( pDuelSummary, CSOTFDuelSummary::kLastDuelTimestampFieldNumber );
		// update duel status
		if ( (eDuelStatus)pDuelSummary->Obj().last_duel_status() != duelStatus )
		{
			pDuelSummary->Obj().set_last_duel_status( duelStatus );
			bSuccess &= transaction.BModifiedObject( pDuelSummary, CSOTFDuelSummary::kLastDuelStatusFieldNumber );
		}
		// update wins/losses
		switch ( duelStatus )
		{
		case kDuelStatus_Loss:
			pDuelSummary->Obj().set_duel_losses( pDuelSummary->Obj().duel_losses() + 1 );
			bSuccess &= transaction.BModifiedObject( pDuelSummary, CSOTFDuelSummary::kDuelLossesFieldNumber );
			break;
		case kDuelStatus_Tie:
			break;
		case kDuelStatus_Win:
			pDuelSummary->Obj().set_duel_wins( pDuelSummary->Obj().duel_wins() + 1 );
			bSuccess &= transaction.BModifiedObject( pDuelSummary, CSOTFDuelSummary::kDuelWinsFieldNumber );
			break;
		}

		return bSuccess;
	}

	void UpdateDuelBanExpirationAndSendUpdates( CEconSharedObjectCache *pCache, bool bApplyDuelBan )
	{
		Assert( pCache );

		// set duel ban on the initiator if the target won, because of team switching or what not
		if ( bApplyDuelBan ) 
		{
			pCache->GetGameAccountClient()->Obj().set_duel_ban_expiration( CRTime::RTime32DateAdd( CRTime::RTime32TimeCur(), cv_duel_ban_minutes.GetInt(), k_ETimeUnitMinute ) );
			pCache->DirtyObjectField( pCache->GetGameAccountClient(), CSOEconGameAccountClient::kDuelBanExpirationFieldNumber );
		}
		pCache->SendAllNetworkUpdates();
	}

	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		GCSDK::CGCMsg<MsgGC_Duel_Results_t> msg( pNetPacket );
		CSteamID gameServerID( msg.Hdr().m_ulSteamID );
		CTFGSSession *pTFGameSession = GGCTF()->FindTFGSSession( gameServerID );
		if ( pTFGameSession == NULL )
		{
			return true;
		}

		CSteamID steamIDInitiator( msg.Body().m_ulInitiatorSteamID );
		CSteamID steamIDTarget( msg.Body().m_ulTargetSteamID );

		// Lock both accounts.
		if ( !m_pGCGameBase->BYieldingLockSteamIDPair( steamIDInitiator, steamIDTarget ) )
		{
			// This is bad, but overwhelmingly unlikely. If we fail to lock it probably means something
			// else is going wrong on Steam.
			return true;
		}

		CEconSharedObjectCache *pSOCacheInitiator = GGCEcon()->YieldingFindOrLoadEconSOCache( steamIDInitiator ),
							   *pSOCacheTarget	  = GGCEcon()->YieldingFindOrLoadEconSOCache( steamIDTarget );
		if ( pSOCacheInitiator == NULL || pSOCacheTarget == NULL )
		{
			return true;
		}

		const duel_minigame_t *pDuel = pTFGameSession->Duel_GetExisting( steamIDInitiator, steamIDTarget );
		if ( pDuel == NULL )
		{
			// @note Tom Bui: we should probably check to see if these two players are in the same game
			// to prevent people from spoofing this message
			SendDuelStatusCancelled( steamIDInitiator, steamIDTarget, steamIDInitiator );
			SendDuelStatusCancelled( steamIDInitiator, steamIDTarget, steamIDTarget );
			return true;
		}
		if ( pDuel->m_bStarted == false )
		{
			pTFGameSession->Duel_Remove( steamIDInitiator, steamIDTarget );
			return true;
		}

		CEconUserSession *pEconUserSessionInitiator = m_pGCGameBase->FindEconUserSession( steamIDInitiator ),
						 *pEconUserSessionTarget	= m_pGCGameBase->FindEconUserSession( steamIDTarget );
		if ( pEconUserSessionInitiator == NULL || pEconUserSessionTarget == NULL )
		{
			return true;
		}

		// initiator must still own the duel item so we decrement quantity/use count or remove it
		CEconItem soIndex;
		soIndex.SetItemID( pDuel->m_iAssociatedItemID );
		CEconItem *pItem = (CEconItem *)pSOCacheInitiator->FindSharedObject( soIndex );
		if ( pItem == NULL )
		{
			SendDuelStatusCancelled( steamIDInitiator, steamIDTarget, steamIDInitiator );
			SendDuelStatusCancelled( steamIDInitiator, steamIDTarget, steamIDTarget );
			pTFGameSession->Duel_Remove( steamIDInitiator, steamIDTarget );
			return true;
		}

		// remove in-use flag
		pItem->SetInUse( false );
		pSOCacheInitiator->SendNetworkUpdates( pItem );

		pTFGameSession->Duel_Remove( steamIDInitiator, steamIDTarget );

		// forward the message to everyone
		GCSDK::CGCMsg<MsgGC_Duel_Results_t> msg_response( k_EMsgGC_Duel_Results );
		msg_response.Body().m_ulInitiatorSteamID = steamIDInitiator.ConvertToUint64();
		msg_response.Body().m_ulTargetSteamID = steamIDTarget.ConvertToUint64();
		msg_response.Body().m_ulWinnerSteamID = msg.Body().m_ulWinnerSteamID;
		msg_response.Body().m_usScoreInitiator = msg.Body().m_usScoreInitiator;
		msg_response.Body().m_usScoreTarget = msg.Body().m_usScoreTarget;
		msg_response.Body().m_usEndReason = msg.Body().m_usEndReason;
		for ( int i = 0; i < pTFGameSession->GetUserCount(); ++i )
		{
			const CSteamID &steamID = pTFGameSession->GetUserID( i );
			m_pGCGameBase->BSendGCMsgToClient( steamID, msg_response );
		}

		uint32 unScoreInitiator = msg.Body().m_usScoreInitiator;
		uint32 unScoreTarget = msg.Body().m_usScoreTarget;
		bool bTie = unScoreInitiator == unScoreTarget;
		bool bInitiatorWon = false;
		bool bTargetWon = false;
		bool bRefund = false;
		bool bApplyDuelBan = false;
		switch ( msg.Body().m_usEndReason )
		{
		case kDuelEndReason_DuelOver:
			bInitiatorWon = unScoreInitiator > unScoreTarget;
			bTargetWon = unScoreInitiator < unScoreTarget;
			break;
		case kDuelEndReason_PlayerDisconnected:
		case kDuelEndReason_PlayerSwappedTeams:
			bTie = false;
			bInitiatorWon = msg.Body().m_ulWinnerSteamID == msg.Body().m_ulInitiatorSteamID;
			bTargetWon = msg.Body().m_ulWinnerSteamID == msg.Body().m_ulTargetSteamID;
			bApplyDuelBan = true;
			break;
		case kDuelEndReason_LevelShutdown:
		case kDuelEndReason_ScoreTiedAtZero:
		case kDuelEndReason_PlayerKicked:
		case kDuelEndReason_PlayerForceSwappedTeams:
			bTie = true;
			bRefund = true;
			break;
		}

		if ( bRefund )
		{
			return true;
		}

		GCSDK::CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( "DuelResults" );
		GCSDK::CSharedObjectTransaction transaction( sqlAccess, "DuelResults" );

		uint32 rtTimestamp = CRTime::RTime32TimeCur();
		uint32 unUserCount = pTFGameSession->GetUserCount();

		// decrement item quantity and/or remove item
		if ( BYieldingDecrementQuantityAndRemoveIfNonpositive( transaction, pEconUserSessionInitiator, pItem, k_EItemActionUseItem, unUserCount ) == false )
		{
			return true;
		}
		
		bool bSuccess = true;
		// add entry to history log
		bSuccess &= BYieldingAddDuelHistory( sqlAccess, steamIDInitiator, steamIDTarget, unScoreInitiator, unScoreTarget, (eDuelEndReason)msg.Body().m_usEndReason, rtTimestamp );

		// give dueling medals
		uint32 unNumWinsInitiator = 0;
		uint32 unNumWinsTarget = 0;
		if ( bSuccess )
		{
			uint32 unNumWinsInitiator_Previous = YieldingGetNumWins( pSOCacheInitiator );
			uint32 unNumWinsTarget_Previous = YieldingGetNumWins( pSOCacheTarget );
			unNumWinsInitiator = unNumWinsInitiator_Previous + ( bInitiatorWon ? 1 : 0 );
			unNumWinsTarget = unNumWinsTarget_Previous + ( bTargetWon ? 1 : 0 );

			// give out medals to both if necessary
			bSuccess &= BYieldingGiveDuelingMedal( transaction, pEconUserSessionInitiator, pSOCacheInitiator, steamIDInitiator, rtTimestamp, unNumWinsInitiator, unNumWinsInitiator_Previous );
			bSuccess &= BYieldingGiveDuelingMedal( transaction, pEconUserSessionTarget, pSOCacheTarget, steamIDInitiator, rtTimestamp, unNumWinsTarget, unNumWinsTarget_Previous );
		}

		// update both accounts
		bSuccess &= BYieldingUpdateDuelSummary( transaction, pSOCacheInitiator, steamIDTarget, bTie ? kDuelStatus_Tie : ( bInitiatorWon ? kDuelStatus_Win : kDuelStatus_Loss ), rtTimestamp );
		bSuccess &= BYieldingUpdateDuelSummary( transaction, pSOCacheTarget, steamIDInitiator, bTie ? kDuelStatus_Tie : ( bTargetWon ? kDuelStatus_Win : kDuelStatus_Loss ), rtTimestamp );
	   
		CEconItem *pDuelingMiniGameItem = (CEconItem *)pSOCacheInitiator->FindSharedObject( soIndex );
		bSuccess &= pDuelingMiniGameItem != NULL;

		if ( bTie == false )
		{
			GGCEcon()->BYieldingIncrementPeriodicScore( sqlAccess,
														bInitiatorWon ? steamIDInitiator.GetAccountID() : steamIDTarget.GetAccountID(),
														kPeriodicScoreEvent_DuelsWon,
														1 );
		}
		
		// Commit this to the db and send updates 
		if ( !bSuccess || !transaction.BYieldingCommit() )
		{
			transaction.Rollback();

			GCSDK::EmitError( GCSDK::SPEW_GC, "Could not commit transaction for duel between %s and %s\n", steamIDInitiator.Render(), steamIDTarget.Render() );
			return true;
		}

		// send our updates to the clients
		UpdateDuelBanExpirationAndSendUpdates( pSOCacheInitiator, bApplyDuelBan && bTargetWon );
		UpdateDuelBanExpirationAndSendUpdates( pSOCacheTarget, bApplyDuelBan && bInitiatorWon );

		// upload score
		if ( bTie == false )
		{
			uint32 unLeaderboardID = GGCTF()->Leaderboard_GetDuelWins();
			if ( unLeaderboardID != 0 )
			{
				if ( bInitiatorWon )
				{
					GCSDK::Leaderboard_YieldingSetScore( unLeaderboardID, steamIDInitiator, k_ELeaderboardUploadScoreMethodKeepBest, unNumWinsInitiator );
				}
				else if ( bTargetWon )
				{
					GCSDK::Leaderboard_YieldingSetScore( unLeaderboardID, steamIDTarget, k_ELeaderboardUploadScoreMethodKeepBest, unNumWinsTarget );
				}
			}
		}

		return true;
	}
};
GC_REG_JOB( CGCEcon, CGC_Duel_Results, "CGC_Duel_Results", k_EMsgGC_Duel_Results, GCSDK::k_EServerTypeGC );
