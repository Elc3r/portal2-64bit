//========= Copyright © 1996-2004, Valve LLC, All rights reserved. ============
//
// Purpose:
//
// $NoKeywords: $
//=============================================================================

#ifndef TESTGCUTILS_H
#define TESTGCUTILS_H
#ifdef _WIN32
#pragma once
#endif

#include "gcsdk/gcclientsdk.h"

class IExternalTestClient;

class CTestGCClient : public GCSDK::CGCClient
{
public:
	struct TestClientEvent
	{
		int m_nType;
		uint32 m_unParam;
	};

	CTestGCClient( IExternalTestClient *pClient, IExternalTestUtils & testUtils );

	virtual void Test_AddEvent( int nType, uint32 unParam );

	bool Test_BYieldingWaitForNextEvent( int nType, uint32 *punParam );
	bool Test_BYieldingWaitForEvent( int nType, uint32 unParam );
	bool Test_BYieldingWaitForAndProcessMessages( );

	IExternalTestUtils & TestUtils() { return m_testUtils; }

private:
	CUtlVector< TestClientEvent > m_vecEvents;
	IExternalTestUtils &m_testUtils;
	IExternalTestClient *m_pTestClient;
};


//-----------------------------------------------------------------------------
// Purpose: These are the event IDs used in the GC event list
//-----------------------------------------------------------------------------
enum EGCTestEvents
{
	k_EGCTestEvent_Error = -1,
	k_EGCTestEvent_BroadcastReceived,
	k_EGCTestEvent_JobReplyReceived,
};


//-----------------------------------------------------------------------------
// Purpose: Keeps track of listener events so tests can ensure they work
//-----------------------------------------------------------------------------
class CCacheSubscribeFixture : public GCSDK::ISharedObjectListener
{
public:
	virtual void SOCreated( const CSteamID & steamIDOwner, const GCSDK::CSharedObject *pObject );
	virtual void SOUpdated( const CSteamID & steamIDOwner, const GCSDK::CSharedObject *pObject );
	virtual void SODestroyed( const CSteamID & steamIDOwner, const GCSDK::CSharedObject *pObject );
	virtual void SOCacheSubscribed( const CSteamID & steamIDOwner );
	virtual void SOCacheUnsubscribed( const CSteamID & steamIDOwner );

protected:
	struct SOCall_t
	{
		SOCall_t( const CSteamID & steamIDOwner, const GCSDK::CSharedObject *pObject ) : m_steamIDOwner( steamIDOwner ), m_pObject( pObject ) {}
		CSteamID m_steamIDOwner;
		const GCSDK::CSharedObject *m_pObject;
	};

	CUtlVector<SOCall_t> m_vecCreates;
	CUtlVector<SOCall_t> m_vecUpdates;
	CUtlVector<SOCall_t> m_vecDestroys;
	CUtlVector<CSteamID> m_vecSubscribes;
	CUtlVector<CSteamID> m_vecUnsubscribes;
};


#endif //TESTGCUTILS_H