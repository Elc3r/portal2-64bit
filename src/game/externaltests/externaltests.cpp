//========= Copyright (c), Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "externaltests.h"
#include "tier1/interface.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CExternalTests g_ExternalTests;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CGCTest, IExternalTest, EXTERNALTEST_INTERFACE_VERSION, g_ExternalTests );

CExternalTests::CExternalTests( )
{

}


CExternalTests::~CExternalTests()
{

}


// returns the number of tests present in this DLL
uint32 CExternalTests::GetTestCount()
{
	return CTestDirectory::GetInstance().GetTestCount();
}


// returns the name of the specified test
const char *CExternalTests::GetTestName( uint32 unTest )
{
	return CTestDirectory::GetInstance().GetTest( unTest )->GetFullName();
}


// returns the name of the specified test
const char *CExternalTests::GetTestShortName( uint32 unTest )
{
	return CTestDirectory::GetInstance().GetTest( unTest )->GetShortName();
}


// returns the suite of the specified test
const char *CExternalTests::GetTestSuite( uint32 unTest )
{
	return CTestDirectory::GetInstance().GetTest( unTest )->GetSuite();
}


// returns the flags for the specified test
uint32 CExternalTests::GetTestFlags( uint32 unTest )
{
	return CTestDirectory::GetInstance().GetTest( unTest )->GetFlags();
}


struct TestToRun_t
{
	CTestFactory *m_pTestFactory;
	CTestSuiteFixture *m_pTestSuite;
};

//----------------------------------------------------------------------------
// Purpose: Compare two tests we're going to run by suite so the suites are 
//			grouped together. We just need them grouped, not in any particular
//			order, so comparing suite pointers if fine (and fast).
//----------------------------------------------------------------------------
int SuiteSortFn( const TestToRun_t *pLHS, const TestToRun_t *pRHS )
{
	if( pLHS->m_pTestSuite == pRHS->m_pTestSuite )
	{
		return 0;
	}
	else if( pLHS->m_pTestSuite < pRHS->m_pTestSuite )
	{
		return -1;
	}
	else
	{
		return 1;
	}
}


// runs the specified test. The test should run to completion 
// (yielding on a regular basis) and return true for success
// or false for failure.
void CExternalTests::BRunTests( uint32 *punTests, uint32 unTestCount, IExternalTestUtils * pETestUtils )
{
	CUtlVector< TestToRun_t > vecTests( 0, unTestCount );

	// fetch all the test factories and suites
	for( uint32 unTest = 0; unTest < unTestCount; unTest++ )
	{
		uint32 unTestIndex = punTests[unTest];
		Assert( unTestIndex < CTestDirectory::GetInstance().GetTestCount() );
		if( unTestIndex >= CTestDirectory::GetInstance().GetTestCount() )
		{
			pETestUtils->BCheck( false );
			return;
		}

		TestToRun_t testRun;
		testRun.m_pTestFactory = CTestDirectory::GetInstance().GetTest( unTestIndex );
		testRun.m_pTestSuite = CTestDirectory::GetInstance().GetSuiteFixture( testRun.m_pTestFactory->GetSuite() );

		vecTests.AddToTail( testRun );
	}
	vecTests.Sort( SuiteSortFn );

	// run all the tests
	CTestSuiteFixture *pSuite = NULL;
	FOR_EACH_VEC( vecTests, nTest )
	{
		// startup a suite if necessary
		if( pSuite != vecTests[nTest].m_pTestSuite )
		{
			// shut down the old suite if there was one
			if( pSuite )
			{
				pSuite->Teardown( pETestUtils );
			}

			pSuite = vecTests[nTest].m_pTestSuite;
			if( pSuite )
			{
				pSuite->Setup( pETestUtils );
			}
		}

		pETestUtils->EmitTestOutput( vecTests[nTest].m_pTestFactory->GetShortName() );
		pETestUtils->UpdateProgressFile( vecTests[nTest].m_pTestFactory->GetFullName(), "STARTED" );
		vecTests[nTest].m_pTestFactory->RunTest( pETestUtils );
		bool bPassed = pETestUtils->BLastTestPassed();
		pETestUtils->UpdateProgressFile( vecTests[nTest].m_pTestFactory->GetFullName(), bPassed ? "PASSED" : "FAILED" );
		pETestUtils->DrawProgressDot();

		pETestUtils->YieldingResetBetweenTests();
	}

	// shut down the last suite if there was one
	if( pSuite )
	{
		pSuite->Teardown( pETestUtils );
	}
}


#ifdef DBGFLAG_VALIDATE
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CExternalTests, IExternalTestValidation, EXTERNALTEST_VALIDATION_INTERFACE_VERSION, g_ExternalTests );

// ---------------------------------------------------------------
// Purpose: Claims all the memory associated with the external test mgr
// ---------------------------------------------------------------
void CExternalTests::Validate( CValidator &validator, const char *pchName )
{
	VALIDATE_SCOPE();

	ValidateObj( CTestDirectory::GetInstance() );
}
#endif // DBGFLAG_VALIDATE

