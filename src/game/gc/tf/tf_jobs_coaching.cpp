//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with coaching
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "gcsdk/accountdetails.h"
#include "gcsdk/sharedobjecttransaction.h"
#include "tf_gc.h"
#include "tf_coach_rating.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

GCConVar cv_search_for_coach_max_time( "cv_search_for_coach_max_time", "10" );
GCConVar cv_wait_for_coach_max_time( "cv_wait_for_coach_max_time", "10" );

//-----------------------------------------------------------------------------

enum eCoachVolunteerAction
{
	kCoachVolunteerAction_Add,
	kCoachVolunteerAction_Remove,
};

static bool BYielding_Audit_CoachVolunteer( const CSteamID &coachSteamID, eCoachVolunteerAction eAction )
{
	CSchCoachVolunteer audit;
	audit.m_RTime32Stamp = CRTime::RTime32TimeCur();
	audit.m_unAccountID = coachSteamID.GetAccountID();
	audit.m_eAction = eAction;
	GCSDK::CSQLAccess sqlAccess;
	return sqlAccess.BYieldingInsertRecord( &audit );
}

static bool BYielding_Audit_CoachRequest( const CSteamID &studentSteamID, const CSteamID &coachSteamID, bool bCoachIsFriend )
{
	CSchCoachRequest audit;
	audit.m_RTime32Stamp = CRTime::RTime32TimeCur();
	audit.m_unAccountIDStudent = studentSteamID.GetAccountID();
	audit.m_unAccountIDCoach = coachSteamID.GetAccountID();
	audit.m_unCoachIsFriend = bCoachIsFriend ? 1 : 0;
	GCSDK::CSQLAccess sqlAccess;
	return sqlAccess.BYieldingInsertRecord( &audit );
}

static bool BYielding_Audit_CoachHistory( const CSteamID &studentSteamID, const CSteamID &coachSteamID )
{
	CSchCoachHistory audit;
	audit.m_RTime32Stamp = CRTime::RTime32TimeCur();
	audit.m_unAccountIDStudent = studentSteamID.GetAccountID();
	audit.m_unAccountIDCoach = coachSteamID.GetAccountID();
	GCSDK::CSQLAccess sqlAccess;
	return sqlAccess.BYieldingInsertRecord( &audit );
}

static bool BYielding_Audit_CoachKick( const CSteamID &studentSteamID, const CSteamID &coachSteamID )
{
	CSchCoachKick audit;
	audit.m_RTime32Stamp = CRTime::RTime32TimeCur();
	audit.m_unAccountIDStudent = studentSteamID.GetAccountID();
	audit.m_unAccountIDCoach = coachSteamID.GetAccountID();
	GCSDK::CSQLAccess sqlAccess;
	return sqlAccess.BYieldingInsertRecord( &audit );
}

//-----------------------------------------------------------------------------

class CGCCoaching_AddToCoaches : public CGCTFJob
{
public:
	CGCCoaching_AddToCoaches( CGCTF *pGC ) : CGCTFJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCCoaching_AddToCoaches::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg< CMsgTFCoaching_AddToCoaches > msg( pNetPacket );

	CSteamID steamID( msg.Hdr().client_steam_id() );
	if( !steamID.BIndividualAccount() )
	{
		return false;
	}

	CTFUserSession *pCoachSession = (CTFUserSession*)m_pGCTF->YieldingGetLockedUserSession( steamID );
	if ( pCoachSession == NULL )
	{
		return false;
	}

	// allowed to coach?
	if ( pCoachSession->GetEconSOCache()->BAllowedToCoach() == false )
	{
		GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCCoaching_AddToCoachesResponse );
		msg_response.Body().m_nResponseIndex = 0;
		msg_response.Body().m_eResponse = k_EGCMsgResponseDenied;
		GGCTF()->BSendGCMsgToClient( msg.Hdr().client_steam_id(), msg_response );
		return false;
	}

	m_pGCTF->AddToCoaches( *pCoachSession );

	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCCoaching_AddToCoachesResponse );
	msg_response.Body().m_nResponseIndex = 0;
	msg_response.Body().m_eResponse = k_EGCMsgResponseOK;
	GGCTF()->BSendGCMsgToClient( msg.Hdr().client_steam_id(), msg_response );

	BYielding_Audit_CoachVolunteer( steamID, kCoachVolunteerAction_Add );

	return true;
}
GC_REG_JOB( CGCTF, CGCCoaching_AddToCoaches, "CGCCoaching_AddToCoaches", k_EMsgGCCoaching_AddToCoaches, k_EServerTypeGC );

//-----------------------------------------------------------------------------

class CGCCoaching_RemoveFromCoaches : public CGCTFJob
{
public:
	CGCCoaching_RemoveFromCoaches( CGCTF *pGC ) : CGCTFJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};
bool CGCCoaching_RemoveFromCoaches::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg< CMsgTFCoaching_RemoveFromCoaches > msg( pNetPacket );

	CSteamID steamID( msg.Hdr().client_steam_id() );
	if( !steamID.BIndividualAccount() )
	{
		return false;
	}

	CTFUserSession *pCoachSession = (CTFUserSession*)m_pGCTF->YieldingGetLockedUserSession( steamID );
	if ( pCoachSession == NULL )
	{
		return false;
	}

	m_pGCTF->RemoveFromCoaches( *pCoachSession );

	GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCCoaching_RemoveFromCoachesResponse );
	msg_response.Body().m_nResponseIndex = 0;
	msg_response.Body().m_eResponse = k_EGCMsgResponseOK;
	GGCTF()->BSendGCMsgToClient( msg.Hdr().client_steam_id(), msg_response );

	BYielding_Audit_CoachVolunteer( steamID, kCoachVolunteerAction_Remove );

	return true;
}
GC_REG_JOB( CGCTF, CGCCoaching_RemoveFromCoaches, "CGCCoaching_RemoveFromCoaches", k_EMsgGCCoaching_RemoveFromCoaches, k_EServerTypeGC );

//-----------------------------------------------------------------------------

class CGCCoaching_FindCoach : public CGCTFJob
{
public:
	CGCCoaching_FindCoach( CGCTF *pGC ) : CGCTFJob( pGC ) { }

	void SendResponseMessage( uint64 ulSteamID, bool bSuccess, const CSteamID coachSteamID );
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

void CGCCoaching_FindCoach::SendResponseMessage( uint64 ulSteamID, bool bSuccess, const CSteamID coachSteamID = CSteamID() )
{
	GCSDK::CProtoBufMsg< CMsgTFCoaching_FindCoachResponse > msg_response( k_EMsgGCCoaching_FindCoachResponse );
	msg_response.Body().set_found_coach( bSuccess );
	if ( bSuccess )
	{
		CTFUserSession *pCoachSession = (CTFUserSession*)m_pGCTF->FindUserSession( coachSteamID );
		CEconGameAccount *pCoachGameAccount = pCoachSession ? pCoachSession->GetEconGameAccount() : NULL;
		msg_response.Body().set_num_likes( pCoachGameAccount ? pCoachGameAccount->Obj().m_unNumLikesAsCoach : 0 );
		CAccountDetails *pAccountDetails = m_pGCTF->YieldingGetAccountDetails( coachSteamID );
		if ( pAccountDetails )
		{
			const char* pPlayerName = pAccountDetails->GetPersonaName();
			msg_response.Body().set_coach_name( pPlayerName );
		}
	}
	GGCTF()->BSendGCMsgToClient( ulSteamID, msg_response );
}

bool CGCCoaching_FindCoach::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg< CMsgTFCoaching_FindCoach > msg( pNetPacket );

	CSteamID studentSteamID( msg.Hdr().client_steam_id() );
	if( !studentSteamID.BIndividualAccount() )
	{
		return false;
	}

	CTFUserSession *pStudentSession = (CTFUserSession*)m_pGCTF->FindUserSession( studentSteamID );
	if ( pStudentSession == NULL )
	{
		return false;
	}

	// cannot find coach if VAC banned
	CAccountDetails *pAccountDetails = m_pGCTF->YieldingGetAccountDetails( studentSteamID );
	if ( pAccountDetails == NULL || pAccountDetails->BIsVacBanned() )
	{
		SendResponseMessage( msg.Hdr().client_steam_id(), false );
		return false;
	}

	// find a coach
	CSteamID coachSteamID;

	// was a friend explicitly requested?
	bool bStudentIsFriend = msg.Body().has_account_id_friend_as_coach();
	if ( bStudentIsFriend )
	{
		coachSteamID = studentSteamID;
		coachSteamID.SetAccountID( msg.Body().account_id_friend_as_coach() );
	}
	// otherwise, find anyone
	else
	{
		int64 time = (int64)cv_search_for_coach_max_time.GetInt() * k_nMillion;
		int64 numTimesToWait = 10;
		int64 waitInterval = time / numTimesToWait;
		for ( int64 i = 0; i < numTimesToWait; ++i )
		{
			if ( m_pGCTF->FindCoach( *pStudentSession, &coachSteamID ) )
			{
				break;
			}
			// otherwise wait
			if ( BYieldingWaitTime( waitInterval ) == false )
			{
				SendResponseMessage( msg.Hdr().client_steam_id(), false );
				return true;
			}
			// make sure the player is still logged in 
			pStudentSession = (CTFUserSession*)m_pGCTF->FindUserSession( studentSteamID );
			if ( pStudentSession == NULL )
			{
				return true;
			}
			// make sure the player is still in a game
			if ( pStudentSession->GetSteamIDGS().IsValid() == false )
			{
				return true;
			}
		}
	}

	// add audit
	BYielding_Audit_CoachRequest( studentSteamID, coachSteamID, bStudentIsFriend );

	// at this point the coach should be available, ask them if they want to start coaching
	CTFUserSession *pCoachSession = (CTFUserSession*)m_pGCTF->FindUserSession( coachSteamID );
	if ( pCoachSession == NULL )
	{
		SendResponseMessage( studentSteamID.ConvertToUint64(), false );
		return true;
	}

	// tell the student that a match has been found
	SendResponseMessage( studentSteamID.ConvertToUint64(), true, coachSteamID );

	// update the student session, then unlock it so we can lock & update the coach session
	m_pGCTF->BYieldingLockSteamID( studentSteamID );
	pStudentSession->SetCanLikeCoach( bStudentIsFriend == false );
	pStudentSession->SetCoachSteamID( coachSteamID );
	m_pGCTF->UnlockSteamID( studentSteamID );

	// now re-get & lock the coach session so we can update it
	pCoachSession = (CTFUserSession*)m_pGCTF->YieldingGetLockedUserSession( coachSteamID );
	if ( pCoachSession )
	{
		pCoachSession->SetStudentSteamID( studentSteamID );
		// ask coach
		GCSDK::CProtoBufMsg< CMsgTFCoaching_AskCoach > msg_coach( k_EMsgGCCoaching_AskCoach );
		msg_coach.Body().set_account_id_student( studentSteamID.GetAccountID() );
		msg_coach.Body().set_student_is_friend( bStudentIsFriend );
		m_pGCTF->BSendGCMsgToClient( pCoachSession->GetSteamID().ConvertToUint64(), msg_coach );
	}

	return true;
}
GC_REG_JOB( CGCTF, CGCCoaching_FindCoach, "CGCCoaching_FindCoach", k_EMsgGCCoaching_FindCoach, k_EServerTypeGC );

//-----------------------------------------------------------------------------

class CGCCoaching_AskCoachResponse : public CGCTFJob
{
public:
	CGCCoaching_AskCoachResponse( CGCTF *pGC ) : CGCTFJob( pGC ) { }

	void SendResponseMessage( const CSteamID &steamIDCoach, bool bSuccess, CSteamID steamIDStudent = CSteamID(), CGCGSSession *pGameSession = 0 );
	void YieldingCancelCoachingSession( const CSteamID& coachSteamID, const CSteamID& studentSteamID );
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

void CGCCoaching_AskCoachResponse::SendResponseMessage( const CSteamID &steamIDCoach, bool bSuccess, CSteamID steamIDStudent, CGCGSSession *pGameSession )
{
	CTFUserSession *pStudentSession = m_pGCTF->FindTFUserSession( steamIDStudent );
	CTFUserSession *pCoachSession = m_pGCTF->FindTFUserSession( steamIDCoach );
	// first tell the game session that the coach is going to join
	if ( bSuccess && pGameSession )
	{
		GCSDK::CProtoBufMsg< CMsgTFCoaching_CoachJoining > msg_gamesession( k_EMsgGCCoaching_CoachJoining );
		msg_gamesession.Body().set_account_id_coach( steamIDCoach.GetAccountID() );
		msg_gamesession.Body().set_account_id_student( steamIDStudent.GetAccountID() );
		m_pGCTF->BSendGCMsgToClient( pGameSession->GetSteamID().ConvertToUint64(), msg_gamesession );
		// set the steamd id of the game session, so we know when we can clean up data
		if ( pStudentSession )
		{
			pStudentSession->SetCoachGameSessionID( pGameSession->GetSteamID() );
		}
		if ( pCoachSession )
		{
			pCoachSession->SetCoachGameSessionID( pGameSession->GetSteamID() );
		}
	}

	// next tell the coach to join the game or not
	{
		GCSDK::CProtoBufMsg< CMsgTFCoaching_CoachJoinGame > msg_response( k_EMsgGCCoaching_CoachJoinGame );
		msg_response.Body().set_join_game( bSuccess );
		if ( bSuccess && pGameSession )
		{
			// is the coach already on the game server session?
			if ( pGameSession->GetSteamID() != pCoachSession->GetSteamIDGS() )
			{
				msg_response.Body().set_server_address( pGameSession->GetAddr() );
				msg_response.Body().set_server_port( pGameSession->GetPort() );
				msg_response.Body().set_account_id_student( steamIDStudent.GetAccountID() );
			}
		}
		m_pGCTF->BSendGCMsgToClient( steamIDCoach, msg_response );
	}
}

void CGCCoaching_AskCoachResponse::YieldingCancelCoachingSession( const CSteamID& coachSteamID, const CSteamID& studentSteamID )
{
	if ( studentSteamID.IsValid() )
	{
		// unlock the steam id just in case
		if ( m_pGCTF->IsSteamIDLockedByJob( studentSteamID, this ) )
		{
			m_pGCTF->UnlockSteamID( studentSteamID );
		}
		CTFUserSession *pStudentSession = (CTFUserSession*)m_pGCTF->YieldingGetLockedUserSession( studentSteamID );
		if ( pStudentSession )
		{
			pStudentSession->ClearCoachingData();
			m_pGCTF->UnlockSteamID( studentSteamID );
		}
	}
	if ( coachSteamID.IsValid() )
	{
		// unlock the steam id just in case
		if ( m_pGCTF->IsSteamIDLockedByJob( coachSteamID, this ) )
		{
			m_pGCTF->UnlockSteamID( coachSteamID );
		}
		CTFUserSession *pCoachSession = (CTFUserSession*)m_pGCTF->YieldingGetLockedUserSession( coachSteamID );
		if ( pCoachSession )
		{
			pCoachSession->ClearCoachingData();
			m_pGCTF->UnlockSteamID( coachSteamID );
		}
	}
}

bool CGCCoaching_AskCoachResponse::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg< CMsgTFCoaching_AskCoachResponse > msg( pNetPacket );

	CSteamID coachSteamID( msg.Hdr().client_steam_id() );
	if( !coachSteamID.BIndividualAccount() )
	{
		return false;
	}

	CTFUserSession *pCoachSession = (CTFUserSession*)m_pGCTF->FindUserSession( coachSteamID );
	if ( pCoachSession == NULL )
	{
		return false;
	}

	// make sure the student is still playing
	// copy steam ids so we can pass them around without worrying about the session going away
	const CSteamID studentSteamID = pCoachSession->GetStudentSteamID();
	CTFUserSession *pStudentSession = (CTFUserSession*)m_pGCTF->FindUserSession( studentSteamID );
	if ( pStudentSession == NULL )
	{
		YieldingCancelCoachingSession( coachSteamID, studentSteamID );
		return false;
	}

	// coach said no, clear
	if ( msg.Body().accept_coaching_assignment() == false )
	{
		YieldingCancelCoachingSession( coachSteamID, studentSteamID );
		return false;
	}

	// is the student still playing?
	const CSteamID gameServerID = pStudentSession->GetSteamIDGS();
	CGCGSSession *pGameSession = m_pGCTF->FindGSSession( gameServerID );
	if ( pGameSession == NULL )
	{
		YieldingCancelCoachingSession( coachSteamID, studentSteamID );
		SendResponseMessage( coachSteamID, false );
		return false;
	}

	// tell the coach to join the student's server (and game)
	SendResponseMessage( coachSteamID, true, studentSteamID, pGameSession );

	// lock and remove from the list so other students won't find me
	pCoachSession = (CTFUserSession*)m_pGCTF->YieldingGetLockedUserSession( coachSteamID );
	if ( pCoachSession != NULL )
	{
		m_pGCTF->RemoveFromCoaches( *pCoachSession );
	}

	return true;
}

GC_REG_JOB( CGCTF, CGCCoaching_AskCoachResponse, "CGCCoaching_AskCoachResponse", k_EMsgGCCoaching_AskCoachResponse, k_EServerTypeGC );

//-----------------------------------------------------------------------------

class CGCCoaching_CoachJoined : public CGCTFJob
{
public:
	CGCCoaching_CoachJoined( CGCTF *pGC ) : CGCTFJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCCoaching_CoachJoined::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg< CMsgTFCoaching_CoachJoined > msg( pNetPacket );

	CSteamID steamID( msg.Hdr().client_steam_id() );

	// make sure the game is still running
	CTFUserSession *pGameSession = (CTFUserSession*)m_pGCTF->FindGSSession( steamID );
	if ( pGameSession == NULL )
	{
		EmitInfo( SPEW_GC, 4, 4, "Unable to find game session %s when processing the \"coach joined game\" message.\n", steamID.Render() );
		return false;
	}

	// retrieve the coach's session and game account and update it
	// note that we require that coach be logged in at least as long as when we receive this message
	CSteamID coachSteamID( msg.Body().account_id_coach(), GGCHost()->GetUniverse(), k_EAccountTypeIndividual );
	CTFUserSession *pCoachSession = (CTFUserSession*)m_pGCTF->YieldingGetLockedUserSession( coachSteamID );
	if ( pCoachSession == NULL )
	{
		EmitInfo( SPEW_GC, 4, 4, "Unable to find coach session %s when processing the \"coach joined game\" message.\n",coachSteamID.Render() );
		return false;
	}
	// make sure the student is still playing too
	const CSteamID studentSteamID = pCoachSession->GetStudentSteamID();
	CTFUserSession *pStudentSession = (CTFUserSession *) m_pGCTF->FindUserSession( studentSteamID );
	if ( pStudentSession == NULL)
	{
		EmitInfo( SPEW_GC, 4, 4, "Unable to find student session %s when processing the \"coach joined game\" message.\n", studentSteamID.Render() );
		return false;
	}
	CGCSharedObjectCache *pSOCache = pCoachSession->GetSOCache();
	if ( pSOCache == NULL )
	{
		EmitInfo( SPEW_GC, 4, 4, "Could not find SOCache for %s\n", coachSteamID.Render() );
		return false;
	}
	// Increment the number of times this player has coached
	CEconGameAccount *pCoachGameAccount = pCoachSession->GetEconGameAccount();
	++pCoachGameAccount->Obj().m_unNumTimesCoaching;
	pSOCache->DirtyObjectField( pCoachGameAccount, CSchGameAccount::k_iField_unNumTimesCoaching );
	GGCTF()->AddCacheToWritebackQueue( pSOCache );

	// add audit
	BYielding_Audit_CoachHistory( studentSteamID, coachSteamID );

	return true;
}

GC_REG_JOB( CGCTF, CGCCoaching_CoachJoined, "CGCCoaching_CoachJoined", k_EMsgGCCoaching_CoachJoined, k_EServerTypeGC );

//-----------------------------------------------------------------------------

class CGCCoaching_LikeCurrentCoach : public CGCTFJob
{
public:
	CGCCoaching_LikeCurrentCoach( CGCTF *pGC ) : CGCTFJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCCoaching_LikeCurrentCoach::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg< CMsgTFCoaching_LikeCurrentCoach > msg( pNetPacket );

	CSteamID studentSteamID( msg.Hdr().client_steam_id() );
	if( !studentSteamID.BIndividualAccount() )
	{
		return true;
	}

	// can we like the current coach? (i.e. already did so or not matched up through match-making)
	CTFUserSession *pStudentSession = (CTFUserSession*)m_pGCTF->YieldingGetLockedUserSession( studentSteamID );
	if ( pStudentSession == NULL )
	{
		return true;
	}
	if ( pStudentSession->GetCanLikeCoach() == false )
	{
		EmitInfo( SPEW_GC, 4, 4, "Already received a message from %s that they like their current coach\n", studentSteamID.Render() );
		return true;
	}
	// can't like the coach again
	pStudentSession->SetCanLikeCoach( false );
	const CSteamID coachSteamID = pStudentSession->GetCoachSteamID();
	if ( coachSteamID.IsValid() == false )
	{
		EmitInfo( SPEW_GC, 4, 4, "Student %s doesn't have a valid coach id\n", studentSteamID.Render() );
		return true;
	}
	// unlock so we can lock the coach's info
	m_pGCTF->UnlockSteamID( studentSteamID );

	// retrieve the coach's game account and update it
	// note that they may not be logged in, so we do this the hard way
	CGCSharedObjectCache *pSOCache = m_pGCTF->YieldingGetLockedSOCache( coachSteamID );
	if ( !pSOCache )
	{
		EmitInfo( SPEW_GC, 4, 4, "Could not find SOCache for %s\n", coachSteamID.Render() );
		return true;
	}
	if ( pSOCache->GetTypeCache( CEconGameAccount::k_nTypeID, true )->GetCount() < 1 )
	{
		EmitInfo( SPEW_GC, 4, 4, "Could not find GameAccount for %s\n", coachSteamID.Render() );
		return true;
	}
	
	// has this player already liked this coach?
	CGCSharedObjectTypeCache *pTypeCache = pSOCache->GetTypeCache( CTFCoachRating::k_nTypeID, false );
	if ( pTypeCache )
	{
		CTFCoachRating soIndex;
		soIndex.Obj().m_unAccountIDCoach = coachSteamID.GetAccountID();
		soIndex.Obj().m_unAccountIDStudent = studentSteamID.GetAccountID();
		if ( pSOCache->FindSharedObject( soIndex ) != NULL )
		{
			GCSDK::CGCMsg<MsgGCStandardResponse_t> msg_response( k_EMsgGCCoaching_AlreadyRatedCoach );
			msg_response.Body().m_nResponseIndex = 0;
			msg_response.Body().m_eResponse = k_EGCMsgResponseDenied;
			GGCTF()->BSendGCMsgToClient( msg.Hdr().client_steam_id(), msg_response );
			return true;
		}
	}

	GCSDK::CSQLAccess sqlAccess;
	sqlAccess.BBeginTransaction( "RateCoach" );
	GCSDK::CSharedObjectTransaction transaction( sqlAccess, "RateCoach" );

	CTFCoachRating *pCoachRating = new CTFCoachRating();
	pCoachRating->Obj().m_unAccountIDCoach = coachSteamID.GetAccountID();
	pCoachRating->Obj().m_unAccountIDStudent = studentSteamID.GetAccountID();
	pCoachRating->Obj().m_RTime32Stamp = CRTime::RTime32TimeCur();
	pCoachRating->Obj().m_eRating = msg.Body().like_coach() ? 1 : 0;
	transaction.BAddNewObject( pSOCache, pCoachRating );

	// Finally update the cache
	CEconGameAccount *pCoachGameAccount = (CEconGameAccount *)pSOCache->GetTypeCache( CEconGameAccount::k_nTypeID )->GetObject( 0 );
	transaction.AddManagedObject( pSOCache, pCoachGameAccount );
	if ( msg.Body().like_coach() )
	{
		++pCoachGameAccount->Obj().m_unNumLikesAsCoach;
		transaction.BModifiedObject( pCoachGameAccount, CSchGameAccount::k_iField_unNumLikesAsCoach );
	}
	else
	{
		++pCoachGameAccount->Obj().m_unNumDislikesAsCoach;
		transaction.BModifiedObject( pCoachGameAccount, CSchGameAccount::k_iField_unNumDislikesAsCoach );
	}

	if ( !transaction.BYieldingCommit() )
	{
		EmitError( SPEW_GC, "Unable to add a coach rating for %s by %s!\n", coachSteamID.Render(), studentSteamID.Render() );
	}

	return true;
}

GC_REG_JOB( CGCTF, CGCCoaching_LikeCurrentCoach, "CGCCoaching_LikeCurrentCoach", k_EMsgGCCoaching_LikeCurrentCoach, k_EServerTypeGC );

//-----------------------------------------------------------------------------

class CGCCoaching_RemoveCurrentCoach : public CGCTFJob
{
public:
	CGCCoaching_RemoveCurrentCoach( CGCTF *pGC ) : CGCTFJob( pGC ) { }
	bool BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket );
};

bool CGCCoaching_RemoveCurrentCoach::BYieldingRunJobFromMsg( IMsgNetPacket *pNetPacket )
{
	CProtoBufMsg< CMsgTFCoaching_LikeCurrentCoach > msg( pNetPacket );

	CSteamID studentSteamID( msg.Hdr().client_steam_id() );
	if( !studentSteamID.BIndividualAccount() )
	{
		return false;
	}

	// can we remove the current coach? (i.e. already did so or not matched up through match-making)
	CTFUserSession *pStudentSession = (CTFUserSession*)m_pGCTF->YieldingGetLockedUserSession( studentSteamID );
	if ( pStudentSession == NULL )
	{
		return false;
	}
	const CSteamID coachSteamID = pStudentSession->GetCoachSteamID();
	if ( coachSteamID.IsValid() == false )
	{
		EmitInfo( SPEW_GC, 4, 4, "Student %s doesn't have a valid coach id\n", studentSteamID.Render() );
		return false;
	}
	pStudentSession->ClearCoachingData();
	m_pGCTF->UnlockSteamID( studentSteamID );

	// clear coaching data
	CTFUserSession *pCoachSession = (CTFUserSession*)m_pGCTF->YieldingGetLockedUserSession( coachSteamID );
	if ( pCoachSession )
	{
		pCoachSession->ClearCoachingData();
	}
	m_pGCTF->UnlockSteamID( coachSteamID );

	// send message to game server to remove the coach
	GCSDK::CProtoBufMsg< CMsgTFCoaching_RemoveCurrentCoach > msg_response( k_EMsgGCCoaching_RemoveCurrentCoach );
	msg_response.Body().set_account_id_coach( coachSteamID.GetAccountID() );
	GGCTF()->BSendGCMsgToClient( pStudentSession->GetSteamIDGS(), msg_response );

	// send message to the coach to let them know
	GGCTF()->BSendGCMsgToClient( coachSteamID, msg_response );

	// audit
	BYielding_Audit_CoachKick( studentSteamID, coachSteamID );

	return true;
}

GC_REG_JOB( CGCTF, CGCCoaching_RemoveCurrentCoach, "CGCCoaching_RemoveCurrentCoach", k_EMsgGCCoaching_RemoveCurrentCoach, k_EServerTypeGC );
