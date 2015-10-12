//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Provides names for GC system message types
//
//=============================================================================


#include "stdafx.h"
#include "gcsystemmsgs.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

namespace GCSDK
{

//-----------------------------------------------------------------------------
// Purpose: A big array of message types for keeping track of their names
//-----------------------------------------------------------------------------
GCSDK::MsgInfo_t g_MsgInfo[] =
{
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgGenericReply ),

	DECLARE_GC_SYSTEM_MSG( k_EGCMsgAchievementAwarded ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgConCommand ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgStartPlaying ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgStopPlaying ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgStartGameserver ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgStopGameserver ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgWGRequest ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgWGResponse ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgGetUserGameStatsSchema ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgGetUserGameStatsSchemaResponse ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgGetUserStatsDEPRECATED ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgGetUserStatsResponse ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgAppInfoUpdated ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgValidateSession ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgValidateSessionResponse ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgLookupAccountFromInput ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgSendHTTPRequest ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgSendHTTPRequestResponse ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgPreTestSetup ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgRecordSupportAction ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgGetAccountDetails ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgSendInterAppMessage ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgReceiveInterAppMessage ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgFindAccounts ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgPostAlert ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgGetLicenses ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgGetUserStats ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgGetCommands ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgGetCommandsResponse ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgAddFreeLicense ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgAddFreeLicenseResponse ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgGetIPLocation ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgGetIPLocationResponse ),

	DECLARE_GC_SYSTEM_MSG( k_EGCMsgSystemStatsSchema ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgGetSystemStats ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgGetSystemStatsResponse ),

	DECLARE_GC_SYSTEM_MSG( k_EGCMsgWebAPIRegisterInterfaces ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgWebAPIJobRequest ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgWebAPIRegistrationRequested ),

	DECLARE_GC_SYSTEM_MSG( k_EGCMsgMemCachedGet ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgMemCachedGetResponse ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgMemCachedSet ),
	DECLARE_GC_SYSTEM_MSG( k_EGCMsgMemCachedDelete ),
};

void InitGCSystemMessageTypes()
{
	static CMessageListRegistration m_reg( g_MsgInfo, Q_ARRAYSIZE(g_MsgInfo) );
}

} // namespace GCSDK
