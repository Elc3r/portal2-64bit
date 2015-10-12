//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Contains code for scheduled system messages in the GC
//
//=============================================================================
#include "cbase.h"

#include "base_scheduledmessages.h"
// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

// ------------------------------------------------------
// Purpose: constructor
// ------------------------------------------------------
CScheduledMessages::CScheduledMessages()
{

}

// ------------------------------------------------------
// Purpose: destructor
// ------------------------------------------------------
CScheduledMessages::~CScheduledMessages()
{
}

// ------------------------------------------------------
// Purpose: Reads the list of scheduled messages that are 
//			still in the future from the DB
// ------------------------------------------------------
bool CScheduledMessages::BYieldingInit( )
{
	CUtlVector< CSchScheduledSystemMessage > vecMessages;

	const char *pchWhereClause = "DisplayTime > ? ORDER BY DisplayTime ASC";

	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( CRTime::RTime32TimeCur() );
	if( !sqlAccess.BYieldingReadRecordsWithWhereClause( &vecMessages, pchWhereClause, CSET_FULL( CSchScheduledSystemMessage) ) )
	{
		EmitError( SPEW_GC, "Unable to read promo counts\n" );
		return false;
	}

	FOR_EACH_VEC( vecMessages, nMessage )
	{
		CSchScheduledSystemMessage & schMessage = vecMessages[ nMessage ];

		Message_t msg;
		msg.m_rtDisplayTime = schMessage.m_unDisplayTime;
		msg.m_sMessage = READ_VAR_CHAR_FIELD( schMessage, m_Message );
		msg.m_unAccountID = schMessage.m_unAccountID;

		m_llMessages.AddToTail( msg );
	}

	return true;
}


// -----------------------------------------------------------------------------
// Purpose: Called once per frame to allow scheduled messages to be broadcast
// -----------------------------------------------------------------------------
void CScheduledMessages::OnMainLoopOncePerFrame()
{
	VPROF_BUDGET( "Scheduled Messages", VPROF_BUDGETGROUP_STEAM );

	int nMessage = m_llMessages.Head();
	if( !m_llMessages.IsValidIndex( nMessage ) )
		return;

	const Message_t & msg = m_llMessages[ nMessage ];
	if( msg.m_rtDisplayTime > CRTime::RTime32TimeCur() )
		return;

	GGCGameBase()->SendSystemMessage( msg.m_sMessage );
	m_llMessages.Remove( nMessage );
}


// -----------------------------------------------------------------------------
// Purpose: Gets a list of all pending system messages
// -----------------------------------------------------------------------------
EResult CScheduledMessages::YieldingAddMessage( const CSteamID & csrID, RTime32 unDisplayTime, const char *pchMessage )
{
	CSchScheduledSystemMessage schMessage;
	schMessage.m_unDisplayTime = unDisplayTime;
	schMessage.m_unAccountID = csrID.GetAccountID();
	WRITE_VAR_CHAR_FIELD( schMessage, m_Message, pchMessage );

	CSQLAccess sqlAccess;
	if( !sqlAccess.BYieldingInsertRecord( &schMessage ) )
	{
		return k_EResultFail;
	}

	Message_t msg;
	msg.m_rtDisplayTime = unDisplayTime;
	msg.m_unAccountID = csrID.GetAccountID();
	msg.m_sMessage = pchMessage;

	int nInsertBefore = m_llMessages.InvalidIndex();
	FOR_EACH_LL( m_llMessages, nMsg )
	{
		if( m_llMessages[nMsg].m_rtDisplayTime > unDisplayTime )
		{
			nInsertBefore = nMsg;
			break;
		}
	}

	if( m_llMessages.IsValidIndex( nInsertBefore ) )
	{
		m_llMessages.InsertBefore( nInsertBefore, msg );
	}
	else
	{
		m_llMessages.AddToTail( msg );
	}
	return k_EResultOK;
}


// -----------------------------------------------------------------------------
// Purpose: Delete a message by its timestamp
// -----------------------------------------------------------------------------
EResult CScheduledMessages::YieldingDeleteMessage( RTime32 rtDisplayTime )
{
	CSQLAccess sqlAccess;
	sqlAccess.AddBindParam( rtDisplayTime );
	if( !sqlAccess.BYieldingExecute( "Delete scheduled message", "DELETE FROM ScheduledSystemMessage WHERE DisplayTime = ?" ) )
	{
		return k_EResultFail;
	}

	FOR_EACH_LL( m_llMessages, nMsg )
	{
		if( m_llMessages[nMsg].m_rtDisplayTime == rtDisplayTime )
		{
			m_llMessages.Remove( nMsg );
			break;
		}
	}

	return k_EResultOK;
}


// -----------------------------------------------------------------------------
// Purpose: Gets a list of all pending system messages
// -----------------------------------------------------------------------------
class CJobWG_GetScheduledMessages : public CGCGameBaseWGJob
{
public:
	CJobWG_GetScheduledMessages( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};


bool CJobWG_GetScheduledMessages::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	KeyValues *pkvMessages = pkvResponse->FindKey( "messages", true );
	FOR_EACH_LL( m_pGCGameBase->GetScheduledMessages().GetMessages(), nMessage )
	{
		const CScheduledMessages::Message_t & msg = m_pGCGameBase->GetScheduledMessages().GetMessages()[nMessage];

		KeyValues *pkvMessage = pkvMessages->CreateNewKey();

		pkvMessage->SetInt( "account_id", msg.m_unAccountID );
		pkvMessage->SetString( "message", msg.m_sMessage );
		pkvMessage->SetInt( "display_time", msg.m_rtDisplayTime );
	}

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_GetScheduledMessages, "GetScheduledMessages", k_EGCWebApiPriv_Support )
END_DECLARE_GCWG_JOB( CJobWG_GetScheduledMessages);


// -----------------------------------------------------------------------------
// Purpose: adds a new scheduled system message
// -----------------------------------------------------------------------------
class CJobWG_AddScheduledMessage : public CGCGameBaseWGJob
{
public:
	CJobWG_AddScheduledMessage( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};


bool CJobWG_AddScheduledMessage::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	CSteamID csrID( pkvRequest->GetUint64( "token/steamid" ) );
	const char *pchMessage = pkvRequest->GetString( "message", NULL );
	const char *pchDisplayTime = pkvRequest->GetString( "time", NULL );

	if( !pchMessage )
	{
		SetErrorMessage( pkvResponse, "message param was missing", k_EResultInvalidParam );
		return false;
	}
	if( !pchDisplayTime )
	{
		SetErrorMessage( pkvResponse, "time param was missing", k_EResultInvalidParam );
		return false;
	}
	RTime32 rtDisplayTime = CRTime::RTime32FromFmtString( "YYYY/MM/DD hh:mm", pchDisplayTime );
	if( !rtDisplayTime )
	{
		SetErrorMessage( pkvResponse, CFmtStr( "Unable to parse time param %s", pchDisplayTime), k_EResultInvalidParam );
		return false;
	}

	EResult eResult = GGCGameBase()->GetScheduledMessages().YieldingAddMessage( csrID, rtDisplayTime, pchMessage );
	if( eResult != k_EResultOK )
	{
		SetErrorMessage( pkvResponse, "Failed to add scheduled message", eResult );
		return false;
	}

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_AddScheduledMessage, "AddScheduledMessage", k_EGCWebApiPriv_Support )
END_DECLARE_GCWG_JOB( CJobWG_AddScheduledMessage);

// -----------------------------------------------------------------------------
// Purpose: deletes a scheduled system message
// -----------------------------------------------------------------------------
class CJobWG_DeleteScheduledMessage : public CGCGameBaseWGJob
{
public:
	CJobWG_DeleteScheduledMessage ( CGCGameBase *pGC ) : CGCGameBaseWGJob( pGC ) {}

	virtual bool BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse );

private:
};


bool CJobWG_DeleteScheduledMessage ::BYieldingRunJobFromRequest( KeyValues *pkvRequest, KeyValues *pkvResponse )
{
	RTime32 rtDisplayTime = pkvRequest->GetInt( "time", 0 );

	if( !rtDisplayTime )
	{
		SetErrorMessage( pkvResponse, "No time param set", k_EResultInvalidParam );
		return false;
	}

	EResult eResult = GGCGameBase()->GetScheduledMessages().YieldingDeleteMessage( rtDisplayTime );
	if( eResult != k_EResultOK )
	{
		SetErrorMessage( pkvResponse, "Failed to delete scheduled message", eResult );
		return false;
	}

	return true;
}

DECLARE_GCWG_JOB( CGCGameBase, CJobWG_DeleteScheduledMessage , "DeleteScheduledMessage", k_EGCWebApiPriv_Support )
END_DECLARE_GCWG_JOB( CJobWG_DeleteScheduledMessage );

