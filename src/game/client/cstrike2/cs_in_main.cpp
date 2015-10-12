//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ============//
//
// Purpose: CS specific input handling
//
// $NoKeywords: $
//=============================================================================//
#include "cbase.h"
#include "kbutton.h"
#include "input.h"

//-----------------------------------------------------------------------------
// Purpose: CS Input interface
//-----------------------------------------------------------------------------
class CCSInput : public CInput
{
public:
};

static CCSInput g_Input;

// Expose this interface
IInput *input = ( IInput * )&g_Input;
