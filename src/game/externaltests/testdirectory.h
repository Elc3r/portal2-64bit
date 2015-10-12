//========= Copyright ©, Valve LLC, All rights reserved. ============
//
// Purpose: handles base classes for external tests that are in arranged 
//			into suites as well as test suites themselves
//
// $NoKeywords: $
//=============================================================================

#ifndef EXTERNALTESTSUITE_H
#define EXTERNALTESTSUITE_H
#ifdef _WIN32
#pragma once
#endif

class IExternalTestUtils;

//-----------------------------------------------------------------------------
// Purpose: Runs a specific test or returns information about that test. 
//-----------------------------------------------------------------------------
class CTestFactory
{
public:
	virtual void RunTest( IExternalTestUtils * pETestUtils ) const = 0;
	virtual const char *GetShortName() const = 0;
	virtual const char *GetFullName() const = 0;
	virtual const char *GetSuite() const = 0;
	virtual uint32 GetFlags() const = 0;
#ifdef DBGFLAG_VALIDATE
	void Validate( CValidator &validator, const char *pchName )
	{
		VALIDATE_SCOPE();
	}
#endif // DBGFLAG_VALIDATE
};

template< typename T >
class CTestFactoryBase : public CTestFactory
{
public:
	virtual void RunTest( IExternalTestUtils * pETestUtils ) const
	{
		T testClass( pETestUtils );
		testClass.RunTest( );
	}
	virtual const char *GetShortName() const { return T::GetShortName(); }
	virtual const char *GetFullName() const { return T::GetFullName(); }
	virtual const char *GetSuite() const { return T::GetSuite(); }
	virtual uint32 GetFlags() const { return T::GetFlags(); }
};


//-----------------------------------------------------------------------------
// Purpose: Runs a specific test or returns information about that test. 
//-----------------------------------------------------------------------------
class CTestSuiteFixture
{
public:
	CTestSuiteFixture() : m_unSetupCount( 0 ) {}
	virtual ~CTestSuiteFixture() {}

	bool Setup( IExternalTestUtils * pETestUtils );
	void Teardown( IExternalTestUtils * pETestUtils );

	const char *GetName() const { return m_sName; }
	void SetName( const char *pchName ) { m_sName = pchName; }

#ifdef DBGFLAG_VALIDATE
	virtual void Validate( CValidator &validator, const char *pchName );
#endif // DBGFLAG_VALIDATE

protected:
	virtual bool OnSetup( IExternalTestUtils * pETestUtils ) = 0;
	virtual void OnTeardown( IExternalTestUtils * pETestUtils) = 0;
	virtual bool BUsesAppId() const { return true; }
	AppId_t GetAppId() const { return m_unAppId; }

private:
	uint m_unSetupCount;
	AppId_t m_unAppId;
	CUtlString m_sName;
};


//-----------------------------------------------------------------------------
// Purpose: A suite fixture for tests that have no special setup/teardown to do
//-----------------------------------------------------------------------------
class CTestSuiteFixtureNoOp : public CTestSuiteFixture
{
protected:
	virtual bool OnSetup( IExternalTestUtils * pETestUtils ) { return true; }
	virtual void OnTeardown( IExternalTestUtils * pETestUtils ) { }
	virtual bool BUsesAppId() const { return false; }
};


//-----------------------------------------------------------------------------
// Purpose: Tracks information about all the registered tests in this DLL
//-----------------------------------------------------------------------------
class CTestDirectory
{
public:
	CTestDirectory();
	~CTestDirectory();

	static CTestDirectory & GetInstance();

	void RegisterTest( CTestFactory *pFactory );
	void RegisterSuite( const char *pchSuiteName, CTestSuiteFixture *pFixture );

	uint32 GetTestCount() const { return m_vecTests.Count(); }
	CTestFactory *GetTest( uint32 unTest ) const { return m_vecTests[unTest]; }

	CTestSuiteFixture *GetSuiteFixture( const char *pchSuiteName );
#ifdef DBGFLAG_VALIDATE
	void Validate( CValidator &validator, const char *pchName );
#endif // DBGFLAG_VALIDATE
private:
	CUtlVector< CTestFactory * > m_vecTests;
	CUtlDict< CTestSuiteFixture * > m_dictSuites;
};


//-----------------------------------------------------------------------------
// Purpose: handles registering a test with the test directory 
//-----------------------------------------------------------------------------
template< typename T >
class CTestRegistration
{
public:
	CTestRegistration()
	{
		CTestDirectory::GetInstance().RegisterTest( new CTestFactoryBase< T >() );
	}
};


//-----------------------------------------------------------------------------
// Purpose: handles registering a suite fixture with the test directory 
//-----------------------------------------------------------------------------
template< typename T >
class CSuiteRegistration
{
public:
	CSuiteRegistration( const char *pchSuiteName, T & suiteFixture )
	{
		suiteFixture.SetName( pchSuiteName );
		CTestDirectory::GetInstance().RegisterSuite( pchSuiteName, &suiteFixture );
	}
};


//-----------------------------------------------------------------------------
// Purpose: Registers a simple test with no fixture
//-----------------------------------------------------------------------------
#define ETEST( suiteName, testName, testFlags ) \
class CTestClass##_##suiteName##_##testName \
{ \
public: \
	CTestClass##_##suiteName##_##testName( IExternalTestUtils * pETestUtils ) : m_pETestUtils( pETestUtils ) {} \
	virtual void RunTest(); \
	static const char *GetShortName() { return #testName ; } \
	static const char *GetFullName() { return #suiteName "." #testName ; } \
	static const char *GetSuite() { return #suiteName; } \
	static uint32 GetFlags() { return testFlags; } \
	virtual IExternalTestUtils & TestUtils() { return *m_pETestUtils; } \
private: \
	IExternalTestUtils * m_pETestUtils; \
};\
	CTestRegistration< CTestClass##_##suiteName##_##testName > CTestClass##_##suiteName##_##testName; \
	void CTestClass##_##suiteName##_##testName::RunTest()


//-----------------------------------------------------------------------------
// Purpose: Registers a test with a fixture
//-----------------------------------------------------------------------------
#define ETEST_FIXTURE( suiteName, testName, testFlags, fixtureClass ) \
class CTestClass##_##suiteName##_##testName : public fixtureClass \
{ \
public: \
	CTestClass##_##suiteName##_##testName( IExternalTestUtils * pETestUtils ) : m_pETestUtils( pETestUtils ) {} \
	virtual void RunTest(); \
	static const char *GetShortName() { return #testName ; } \
	static const char *GetFullName() { return #suiteName "." #testName ; } \
	static const char *GetSuite() { return #suiteName; } \
	static uint32 GetFlags() { return testFlags; } \
	virtual IExternalTestUtils & TestUtils() { return *m_pETestUtils; } \
private: \
	IExternalTestUtils * m_pETestUtils; \
};\
	CTestRegistration< CTestClass##_##suiteName##_##testName > CTestClass##_##suiteName##_##testName; \
	void CTestClass##_##suiteName##_##testName::RunTest()


//-----------------------------------------------------------------------------
// Purpose: Registers a suite fixture
//-----------------------------------------------------------------------------
#define ESUITE_FIXTURE( suiteName, fixtureClass ) \
	fixtureClass g_SuiteFixture_##suiteName; \
	CSuiteRegistration< fixtureClass > g_SuiteRegistration_##suiteName( #suiteName, g_SuiteFixture_##suiteName );


//-----------------------------------------------------------------------------
// some macros to make writing tests easier
//-----------------------------------------------------------------------------
#define CHECK( x ) Assert( TestUtils().BCheck( 0 != (x) ) )
#define IFCHECK( x ) if ( !TestUtils().BCheck( 0 != (x) ) ) { AssertMsg( false, #x ); } else 
#define RETURNIFNOT( x ) if ( !TestUtils().BCheck( 0 != (x) ) ) { AssertMsg( false, #x ); return ; }

#endif // EXTERNALTESTSUITE_H
