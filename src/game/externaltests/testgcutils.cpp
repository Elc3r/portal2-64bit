//========= Copyright © 1996-2004, Valve LLC, All rights reserved. ============
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================
#include "cbase.h"
#include "gcclient.h"
#include "testgcutils.h"

using namespace GCSDK;


// ----------------------------------------------------------------------------
// Purpose: Constructor
// ----------------------------------------------------------------------------
CTestGCClient::CTestGCClient( IExternalTestClient *pClient, IExternalTestUtils & testUtils )
	: CGCClient( (ISteamGameCoordinator *)pClient->GetISteamGenericInterface( STEAMGAMECOORDINATOR_INTERFACE_VERSION ) ), 
	m_testUtils( testUtils ),
	m_pTestClient( pClient )
{

}


// ----------------------------------------------------------------------------
// Purpose: Adds an event to the list of received events for this client
// ----------------------------------------------------------------------------
void CTestGCClient::Test_AddEvent( int nType, uint32 unParam )
{
	TestClientEvent e;
	e.m_nType = nType;
	e.m_unParam = unParam;
	m_vecEvents.AddToTail( e );
}


// ----------------------------------------------------------------------------
// Purpost: Waits for the next event and confirms it is of the specified type,
//			then returns the param for the received event
// ----------------------------------------------------------------------------
bool CTestGCClient::Test_BYieldingWaitForNextEvent( int nType, uint32 *punParam )
{
	if( m_vecEvents.Count() == 0 )
	{
		CHECK( Test_BYieldingWaitForAndProcessMessages() );
	}

	if( m_vecEvents.Count() == 0 )
		return false;

	if( m_vecEvents[0].m_nType != nType )
		return false;

	*punParam = m_vecEvents[0].m_unParam;
	return true;
}


// ----------------------------------------------------------------------------
// Purpose: Waits for the next event and confirms that the type and param
//			match what was expected.
// ----------------------------------------------------------------------------
bool CTestGCClient::Test_BYieldingWaitForEvent( int nType, uint32 unParam )
{
	uint32 unParamReceived;
	if( !Test_BYieldingWaitForNextEvent( nType, &unParamReceived ) )
		return false;

	if( unParamReceived != unParam )
		return false;

	// remove the event we've processed
	m_vecEvents.Remove( 0 );
	return true;
}


// ----------------------------------------------------------------------------
// Purpose: Waits for the next GC messages and processes whatever messages arrive
// ----------------------------------------------------------------------------
bool CTestGCClient::Test_BYieldingWaitForAndProcessMessages( )
{
	uint32 unMsgSize;
	if( !GetSteamGameCoordinator()->IsMessageAvailable( &unMsgSize ) )
	{
		GCMessageAvailable_t msgAvailableCallback;
		if( !m_pTestClient->BYieldingAwaitNewCallback( &msgAvailableCallback, sizeof( msgAvailableCallback ), GCMessageAvailable_t::k_iCallback ) )
			return false;
	}
	OnGCMessageAvailable( NULL );
	BMainLoop( k_cMicroSecPerShellFrame );
	return true;
}


//-----------------------------------------------------------------------------
// Purpose: Checks to make sure the item doesn't exist in the DB
//-----------------------------------------------------------------------------
void CCacheSubscribeFixture::SOCreated( const CSteamID & steamIDOwner, const CSharedObject *pObject )
{
	m_vecCreates.AddToTail( SOCall_t(steamIDOwner, pObject ) );
}

void CCacheSubscribeFixture::SOUpdated( const CSteamID & steamIDOwner, const CSharedObject *pObject )
{
	m_vecUpdates.AddToTail( SOCall_t(steamIDOwner, pObject ) );
}

void CCacheSubscribeFixture::SODestroyed( const CSteamID & steamIDOwner, const CSharedObject *pObject )
{
	m_vecDestroys.AddToTail( SOCall_t(steamIDOwner, pObject ) );
}

void CCacheSubscribeFixture::SOCacheSubscribed( const CSteamID & steamIDOwner )
{
	m_vecSubscribes.AddToTail( steamIDOwner );
}

void CCacheSubscribeFixture::SOCacheUnsubscribed( const CSteamID & steamIDOwner )
{
	m_vecUnsubscribes.AddToTail( steamIDOwner );
}
