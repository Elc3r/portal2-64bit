//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: Contains code for the TF2 promo system
//
//=============================================================================

#ifndef BASE_SCHEDULEDMESSAGES_H
#define BASE_SCHEDULEDMESSAGES_H
#ifdef _WIN32
#pragma once
#endif

class CScheduledMessages
{
public:
	CScheduledMessages();
	~CScheduledMessages();

	bool BYieldingInit( );
	void OnMainLoopOncePerFrame();
	EResult YieldingAddMessage( const CSteamID & csrID, RTime32 unDisplayTime, const char *pchMessage );
	EResult YieldingDeleteMessage( RTime32 rtDisplayTime );

	struct Message_t
	{
		CUtlString m_sMessage;
		RTime32 m_rtDisplayTime;
		uint32 m_unAccountID;
	};

	const CUtlLinkedList< Message_t > & GetMessages() const { return m_llMessages; }

private:
	CUtlLinkedList< Message_t > m_llMessages;
};

#endif // BASE_SCHEDULEDMESSAGES_H
