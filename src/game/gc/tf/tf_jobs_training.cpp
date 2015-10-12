//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: Holds the jobs that deal with training
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"

#include "tf_gc.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace GCSDK;

//-----------------------------------------------------------------------------
// Purpose: Player started training
//-----------------------------------------------------------------------------
class CGCTFPlayerStartedTraining : public CGCTFJob
{
public:
	CGCTFPlayerStartedTraining( CGCTF *pGCTF ) : CGCTFJob( pGCTF ) { }
	bool BYieldingRunJobFromMsg( GCSDK::IMsgNetPacket *pNetPacket )
	{
		CProtoBufMsg<CMsgTFStartedTraining> msg( pNetPacket );
		CSteamID steamID( msg.Hdr().client_steam_id() );

		CTFUserSession *pUserSession = m_pGCTF->YieldingGetLockedTFUserSession( steamID );
		if ( pUserSession )
		{
			CEconGameAccount *pGameAccount = pUserSession->GetEconGameAccount();
			if ( pGameAccount )
			{
				if ( pGameAccount->Obj().m_rtime32StartedTraining == 0 )
				{
					pGameAccount->Obj().m_rtime32StartedTraining = CRTime::RTime32TimeCur();
					pUserSession->GetSOCache()->DirtyObjectField( pGameAccount, CSchGameAccount::k_iField_rtime32StartedTraining );
					CSQLAccess sqlAccess;
					sqlAccess.BBeginTransaction( "UpdateStartedTraining" );
					pUserSession->GetSOCache()->BYieldingAddWriteToTransaction( pGameAccount, sqlAccess );
					sqlAccess.BCommitTransaction();
				}
			}
		}

		return true;
	}
};

GC_REG_JOB( CGCTF, CGCTFPlayerStartedTraining, "CGCTFPlayerStartedTraining", k_EMsgGCStartedTraining, k_EServerTypeGC )