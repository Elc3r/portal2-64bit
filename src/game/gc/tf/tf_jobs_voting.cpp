//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with voting
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "tf_gc.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//-----------------------------------------------------------------------------
// Purpose: Handles kick/ban messages from clients
//-----------------------------------------------------------------------------
class CGCTFVoteKickBanPlayer : public CGCTFJob
{
public:
	CGCTFVoteKickBanPlayer( CGCTF *pGCTF ) : CGCTFJob( pGCTF ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgTFVoteKickBanPlayer> msg( pNetPacket );

		CSteamID steamIDInitiator( msg.Hdr().client_steam_id() );
		CSteamID steamIDSubject = steamIDInitiator;
		steamIDSubject.SetAccountID( msg.Body().account_id_subject() );

		// verify that both players are on the same game server
		CTFUserSession *pSessionInitiator = (CTFUserSession *) m_pGCTF->FindUserSession( steamIDInitiator );
		CTFUserSession *pSessionSubject = (CTFUserSession *) m_pGCTF->FindUserSession( steamIDSubject );
		if ( pSessionInitiator == NULL || pSessionSubject == NULL )
			return true;

		if ( pSessionInitiator->GetSteamIDGS() != pSessionSubject->GetSteamIDGS() )
			return true;

		CTFGSSession *pGameSession = m_pGCTF->FindTFGSSession( pSessionInitiator->GetSteamIDGS() );
		if ( pGameSession == NULL )
			return true;

		// finally, insert the record
		CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( "VoteKickBanPlayer" );
		CSchVoteToBan vote;
		vote.m_RTime32Stamp = CRTime::RTime32TimeCur();
		vote.m_unAccountIDInitiator = steamIDInitiator.GetAccountID();
		vote.m_unAccountIDSubject = steamIDSubject.GetAccountID();
		vote.m_eReason = msg.Body().kick_reason();

		sqlAccess.BYieldingInsertRecord( &vote );

		sqlAccess.BCommitTransaction();

		return true;
	}
};

GC_REG_JOB( CGCTF, CGCTFVoteKickBanPlayer, "CGCTFVoteKickBanPlayer", k_EMsgGCVoteKickBanPlayer, k_EServerTypeGC )

//-----------------------------------------------------------------------------
// Purpose: Handles kick/ban messages from game servers
//-----------------------------------------------------------------------------
class CGCTFVoteKickBanPlayerResult : public CGCTFJob
{
public:
	CGCTFVoteKickBanPlayerResult( CGCTF *pGCTF ) : CGCTFJob( pGCTF ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgTFVoteKickBanPlayerResult> msg( pNetPacket );
		CSteamID steamIDGameServer( msg.Hdr().client_steam_id() );

		CTFGSSession *pGameSession = m_pGCTF->FindTFGSSession( steamIDGameServer );
		if ( pGameSession == NULL )
			return true;

		// calculate "confidence" value of whether this is a good vote or not
		uint8 usConfidence = 0;
		CSteamID steamIDInitiator( msg.Body().account_id_initiator(), GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		CSteamID steamIDSubject( msg.Body().account_id_subject(), GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
		CTFUserSession *pSessionInitiator = (CTFUserSession *) m_pGCTF->FindUserSession( steamIDInitiator );
		CTFUserSession *pSessionSubject = (CTFUserSession *) m_pGCTF->FindUserSession( steamIDSubject );
		if ( pSessionInitiator != NULL && pSessionSubject != NULL )
		{
			usConfidence = 1;
			if ( pSessionInitiator->GetSteamIDGS() == pSessionInitiator->GetSteamIDGS() && pSessionInitiator->GetSteamIDGS() == steamIDGameServer )
			{
				usConfidence = 2;
			}
		}

		CSQLAccess sqlAccess;
		sqlAccess.BBeginTransaction( "VoteKickBanPlayerResult" );
		CSchVoteToBanResult voteResult;
		voteResult.m_RTime32Stamp = CRTime::RTime32TimeCur();
		voteResult.m_unAccountIDInitiator = msg.Body().account_id_initiator();
		voteResult.m_unAccountIDSubject = msg.Body().account_id_subject();
		voteResult.m_unIP = pGameSession->GetAddr();
		voteResult.m_usPort = pGameSession->GetPort();
		voteResult.m_eReason = msg.Body().kick_reason();
		voteResult.m_bKickSuccessful = msg.Body().kick_successful() ? 1 : 0;
		voteResult.m_usNumYesVotes = msg.Body().num_yes_votes();
		voteResult.m_usNumNoVotes = msg.Body().num_no_votes();
		voteResult.m_usNumPossibleVotes = msg.Body().num_possible_votes();
		voteResult.m_usConfidence = usConfidence;

		sqlAccess.BYieldingInsertRecord( &voteResult );

		sqlAccess.BCommitTransaction();

		return true;
	}
};

GC_REG_JOB( CGCTF, CGCTFVoteKickBanPlayerResult, "CGCTFVoteKickBanPlayerResult", k_EMsgGCVoteKickBanPlayerResult, k_EServerTypeGC )