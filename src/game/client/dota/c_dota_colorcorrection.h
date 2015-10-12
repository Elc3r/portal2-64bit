//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: Color correction entity with simple radial falloff
//
// $NoKeywords: $
//===========================================================================//

#ifndef C_DOTACOLORCORRECTION_H
#define C_DOTACOLORCORRECTION_H
#ifdef _WIN32
#pragma once
#endif

#include "colorcorrectionmgr.h"

class C_DOTAColorCorrection : public C_ColorCorrection
{
public:
	DECLARE_CLASS( C_DOTAColorCorrection, C_ColorCorrection );

	DECLARE_CLIENTCLASS();

	C_DOTAColorCorrection();
	C_DOTAColorCorrection( const char * pszFilename );

};

#endif