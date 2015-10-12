//========= Copyright ©, Valve LLC, All rights reserved. ============
//
// Purpose: handles base classes for external tests that are in arranged 
//			into suites as well as test suites themselves
//
// $NoKeywords: $
//=============================================================================

#include "cbase.h"

//-----------------------------------------------------------------------------
// Purpose: Called before each test in the suite is started. If this is the first
//			suite test in a given run OnSetup on the suite fixture will be called.
//-----------------------------------------------------------------------------
bool CTestSuiteFixture::Setup( IExternalTestUtils * pETestUtils ) 
{
	pETestUtils->EmitTestOutput( CFmtStr( "..+%s..", GetName() ) );
	bool bSuccess = true;
	if( m_unSetupCount == 0 )
	{
		Assert( m_unAppId == k_uAppIdInvalid  || !BUsesAppId() );
		m_unAppId = pETestUtils->GetAppId();
		bSuccess = OnSetup( pETestUtils );
	}

	Assert( m_unAppId == pETestUtils->GetAppId()  || !BUsesAppId() );
	m_unSetupCount++;
	return bSuccess;
}


//-----------------------------------------------------------------------------
// Purpose: Called after each test in the suite is finished. If this is the last
//			suite test in a given run OnTeardown on the suite fixture will be called.
//-----------------------------------------------------------------------------
void CTestSuiteFixture::Teardown( IExternalTestUtils * pETestUtils )
{
	pETestUtils->EmitTestOutput( CFmtStr( "..-%s\n", GetName() ) );
	Assert( m_unSetupCount > 0 );
	m_unSetupCount--;
	if( m_unSetupCount == 0 )
	{
		OnTeardown( pETestUtils );
		m_unAppId = k_uAppIdInvalid;
	}
}

#ifdef DBGFLAG_VALIDATE
void CTestSuiteFixture::Validate( CValidator &validator, const char *pchName )
{
	ValidateObj( m_sName );
}
#endif // DBGFLAG_VALIDATE


//-----------------------------------------------------------------------------
// Purpose: construct/destruct the directory
//-----------------------------------------------------------------------------
CTestDirectory::CTestDirectory()
{

}


CTestDirectory::~CTestDirectory()
{
	m_dictSuites.Purge();
	m_vecTests.PurgeAndDeleteElements();
}


//-----------------------------------------------------------------------------
// Purpose: Tracks information about all the registered tests in this DLL
//-----------------------------------------------------------------------------
CTestDirectory & CTestDirectory::GetInstance()
{
	static CTestDirectory s_instance;
	return s_instance;
}


//-----------------------------------------------------------------------------
// Purpose: Registers a test in the directory
//-----------------------------------------------------------------------------
void CTestDirectory::RegisterTest( CTestFactory *pFactory )
{
	m_vecTests.AddToTail( pFactory );
}


//-----------------------------------------------------------------------------
// Purpose: Registers a fixture for a quite in the directory
//-----------------------------------------------------------------------------
void CTestDirectory::RegisterSuite( const char *pchSuiteName, CTestSuiteFixture *pFixture )
{
	CTestSuiteFixture *pOldSuite = GetSuiteFixture( pchSuiteName );
	Assert( !pOldSuite );
	if( pOldSuite )
	{
		return;
	}
	else
	{
		m_dictSuites.Insert( pchSuiteName, pFixture );
	}
}


//-----------------------------------------------------------------------------
// Purpose: Returns the fixture for a test
//-----------------------------------------------------------------------------
CTestSuiteFixture *CTestDirectory::GetSuiteFixture( const char *pchSuiteName )
{
	int nSuite = m_dictSuites.Find( pchSuiteName );
	if( m_dictSuites.IsValidIndex( nSuite  ) )
		return m_dictSuites[ nSuite ];
	else
		return NULL;
}


//-----------------------------------------------------------------------------
// Purpose: Claims the memory in the directory and all the suite fixtures.
//-----------------------------------------------------------------------------
#ifdef DBGFLAG_VALIDATE
void CTestDirectory::Validate( CValidator &validator, const char *pchName )
{
	VALIDATE_SCOPE();

	ValidateObj( m_vecTests );
	FOR_EACH_VEC( m_vecTests, nTest )
	{
		ValidatePtr( m_vecTests[nTest] );
	}
	ValidateObj( m_dictSuites );
	FOR_EACH_DICT_FAST( m_dictSuites, nSuite )
	{
		m_dictSuites[nSuite]->Validate( validator, "m_dictSuites[nSuite]");
	}
}
#endif // DBGFLAG_VALIDATE



