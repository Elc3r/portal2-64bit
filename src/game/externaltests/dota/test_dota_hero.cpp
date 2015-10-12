//========= Copyright 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "steam/isteamgamecoordinator.h"
#include "gcsdk/gcclientsdk.h"
#include "testgcutils.h"
#include "dota_gcschema.h"
#include "dota_gcmessages.h"
#include "dota_shareddefs.h"
#include "dota_game_herodata.h"

using namespace GCSDK;

DEFINE_LOGGING_CHANNEL_NO_TAGS( LOG_CONSOLE, "Console" );

//-----------------------------------------------------------------------------
// Purpose: Makes sure that GCSDK is ready for tests
//-----------------------------------------------------------------------------
class CGCDOTATestHero : public CTestSuiteFixture
{
public:

#ifdef DBGFLAG_VALIDATE
	virtual void Validate( CValidator &validator, const char *pchName )
	{
		CTestSuiteFixture::Validate( validator, pchName );
		GCSDK::CGCClient::ValidateStatics( validator );
	}
#endif // DBGFLAG_VALIDATE

protected:

	virtual bool OnSetup( IExternalTestUtils * pETestUtils )
	{
 		DOTA_GCSCHEMA::GenerateIntrinsicSQLSchema( GCSDK::GSchemaFull() );
 		REG_SCHEMA_SHARED_OBJECT( CSchGameHeroStandingsTable, k_SOFlag_SendToUsers );
		return true;
	}

	virtual void OnTeardown( IExternalTestUtils * pETestUtils)
	{
		GCSDK::GSchemaFull().Uninit();
		GCSDK::UninitTempTextBuffers( );
	}
};

ESUITE_FIXTURE( Hero, CGCDOTATestHero );


//-----------------------------------------------------------------------------
// Purpose:
//-----------------------------------------------------------------------------
ETEST( Hero, Standings, k_unETFlag_ValidForRegression )
{
	// Game session server connecting to GC.
	IExternalTestClient *pGSServer = TestUtils().YieldingCreateGameserverClient( 1234, 567 );
	CTestGCClient gcGSServer( pGSServer, TestUtils() );

	// Game session client(user) connecting to GC.
	IExternalTestClient *pClient = TestUtils().YieldingCreateUserClient( pGSServer );
	CTestGCClient gcClient( pClient, TestUtils() );

	CSharedObjectCache *pClientCache = gcClient.FindSOCache( pClient->GetSteamID() );
	if ( !pClientCache->BIsInitialized() )
	{
		CHECK( gcClient.Test_BYieldingWaitForAndProcessMessages() );
		CHECK( pClientCache->BIsInitialized() );
	}

	// Find or create server cache....
	CSharedObjectTypeCache *pClientTypeCache = pClientCache->GetTypeCache( CSchGameHeroStandingsTable::k_iTable );
	if ( !pClientTypeCache )
		return;

	uint32 unHeroID = RandomInt( 1, DOTA_HEROES_COUNT );

	// Send a new standings message.
	CGCMsg<MsgGCHeroStandingsData_t> msg( k_EMsgGCHeroStandings );
	msg.Body().m_unHeroID = unHeroID;
	msg.Body().m_bWin = true;
	CHECK( gcClient.BSendMessage( msg ) );

	// Process the cache subscribed messages
	CHECK( gcClient.Test_BYieldingWaitForAndProcessMessages() );

	pClientTypeCache = gcClient.FindSOCache( pClient->GetSteamID() )->GetTypeCache( CSchGameHeroStandingsTable::k_iTable );
	if ( pClientTypeCache )
	{
		CDOTAHeroStandingsData *pHeroStandingsData = static_cast<CDOTAHeroStandingsData*>( pClientTypeCache->GetObject( 0 ) );
		if ( pHeroStandingsData )
		{
			CHECK( pHeroStandingsData->GetHeroID() == unHeroID );
			CHECK( pHeroStandingsData->GetWins() == 1 );
			CHECK( pHeroStandingsData->GetLosses() == 0 );
		}
	}

	// Send a new standings message.
	msg.Body().m_unHeroID = unHeroID;
	msg.Body().m_bWin = false;
	CHECK( gcClient.BSendMessage( msg ) );

	// Process the cache subscribed messages
	CHECK( gcClient.Test_BYieldingWaitForAndProcessMessages() );

	// Verify that we don't have a client cache
	pClientTypeCache = gcClient.FindSOCache( pClient->GetSteamID() )->GetTypeCache( CSchGameHeroStandingsTable::k_iTable );
	if ( pClientTypeCache )
	{
		CDOTAHeroStandingsData *pHeroStandingsData = static_cast<CDOTAHeroStandingsData*>( pClientTypeCache->GetObject( 0 ) );
		if ( pHeroStandingsData )
		{
			CHECK( pHeroStandingsData->GetHeroID() == unHeroID );
			CHECK( pHeroStandingsData->GetWins() == 1 );
			CHECK( pHeroStandingsData->GetLosses() == 1 );
		}
	}
}
