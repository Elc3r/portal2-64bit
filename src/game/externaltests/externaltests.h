//====== Copyright ©, Valve Corporation, All rights reserved. =======
//
// Purpose: 
//
//=============================================================================

#ifndef EXTERNALTESTS_H
#define EXTERNALTESTS_H
#ifdef _WIN32
#pragma once
#endif

#include "iexternaltest.h"

class CExternalTests : public IExternalTest
#ifdef DBGFLAG_VALIDATE
	, public IExternalTestValidation
#endif // DBGFLAG_VALIDATE
{
public:
	CExternalTests( );
	virtual ~CExternalTests();

	// implementation of IExternalTest
	virtual uint32 GetTestCount();
	virtual const char *GetTestName( uint32 unTest );
	virtual const char *GetTestShortName( uint32 unTest );
	virtual const char *GetTestSuite( uint32 unTest );
	virtual uint32 GetTestFlags( uint32 unTest );
	virtual void BRunTests( uint32 *punTests, uint32 unTestCount, IExternalTestUtils * pETestMgr );

#ifdef DBGFLAG_VALIDATE
	virtual void Validate( CValidator &validator, const char *pchName );
#endif // DBGFLAG_VALIDATE

};


#endif // EXTERNALTESTS_H
