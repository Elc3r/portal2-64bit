//=========== Copyright Valve Corporation, All rights reserved. ===============//
//
// Purpose: Native Steam Controller Interface
//=============================================================================//
#include "inputsystem.h"
#include "key_translation.h"
#include "filesystem.h"
#include "steam/isteamcontroller.h"
#include "math.h"


#if !defined( NO_STEAM )
#include "steam/steam_api.h"
#endif //NO_STEAM

// memdbgon must be the last include file in a .cpp file!!!
#include <tier0/memdbgon.h>

#if !defined( NO_STEAM )
static CSteamAPIContext s_SteamAPIContext;	
CSteamAPIContext *steamapicontext = &s_SteamAPIContext;
#endif //NO_STEAM

#if defined( PLATFORM_OSX ) && defined( PLATFORM_64BITS )
// The bundled SteamController003 headers predate GetInputTypeForHandle.
// Use the matching flat API and accessor together when the runtime exports them.
extern "C" void *SteamAPI_SteamController_v008() __attribute__((weak_import));
extern "C" int SteamAPI_ISteamController_GetInputTypeForHandle( void *, ControllerHandle_t ) __attribute__((weak_import));

static int GetSteamInputType( ControllerHandle_t handle )
{
	if ( SteamAPI_SteamController_v008 && SteamAPI_ISteamController_GetInputTypeForHandle )
	{
		if ( void *api = SteamAPI_SteamController_v008() )
			return SteamAPI_ISteamController_GetInputTypeForHandle( api, handle );
	}
	return 0;
}

ControllerGlyphType_t CInputSystem::GetControllerGlyphTypeForSlot( int nSlot ) const
{
	if ( nSlot < 0 )
		nSlot = 0;
	return m_controllerGlyphs.ForSlot( nSlot, nSlot < m_nJoystickCount && m_pJoystickInfo[nSlot].m_bPlayStation );
}
#endif

ConVar sc_joystick_map( "sc_joystick_map", "1", FCVAR_ARCHIVE, "How to map the analog joystick deadzone and extents 0 = Scaled Cross, 1 = Concentric Mapping to Square." );

#define STEAMPAD_MAX_ANALOGSAMPLE_GYRO		32768
#define STEAMPAD_MAX_ANALOGSAMPLE_TRIGGER	32768
#define STEAMPAD_MAX_ANALOGSAMPLE_LEFT		32768
#define STEAMPAD_MAX_ANALOGSAMPLE_RIGHT		32767
#define STEAMPAD_MAX_ANALOGSAMPLE_DOWN		32768
#define STEAMPAD_MAX_ANALOGSAMPLE_UP		32767
#define STEAMPAD_MAX_ANALOGSAMPLE_MAX		32768
#define STEAMPAD_ANALOG_SCALE_LEFT(x) 		( ( float )STEAMPAD_MAX_ANALOGSAMPLE_LEFT/( float )( STEAMPAD_MAX_ANALOGSAMPLE_LEFT-(x) ) )
#define STEAMPAD_ANALOG_SCALE_RIGHT(x) 		( ( float )STEAMPAD_MAX_ANALOGSAMPLE_RIGHT/( float )( STEAMPAD_MAX_ANALOGSAMPLE_RIGHT-(x) ) )
#define STEAMPAD_ANALOG_SCALE_DOWN(x) 		( ( float )STEAMPAD_MAX_ANALOGSAMPLE_DOWN/( float )( STEAMPAD_MAX_ANALOGSAMPLE_DOWN-(x) ) )
#define STEAMPAD_ANALOG_SCALE_UP(x)	 		( ( float )STEAMPAD_MAX_ANALOGSAMPLE_UP/( float )( STEAMPAD_MAX_ANALOGSAMPLE_UP-(x) ) )


#define STEAMPAD_ANALOG_TRIGGER_THRESHOLD	( ( int )( STEAMPAD_MAX_ANALOGSAMPLE_TRIGGER * 0.5f ) )
#define STEAMPAD_ANALOG_PAD_THRESHOLD		( ( int )( STEAMPAD_MAX_ANALOGSAMPLE_MAX * 0.25f ) )
#define STEAMPAD_ANALOG_GYRO_THRESHOLD		( ( int ) ( STEAMPAD_MAX_ANALOGSAMPLE_GYRO * 0.3f ) )
#define STEAMPAD_DIGITAL_PAD_THRESHOLD		( ( int )( STEAMPAD_MAX_ANALOGSAMPLE_MAX * 0.52f ) )

#define STEAMPAD_AXIS_REPEAT_INTERVAL_START	0.6f
#define STEAMPAD_AXIS_REPEAT_INTERVAL_END	0.05f
#define STEAMPAD_AXIS_REPEAT_CURVE_TIME		1.75f

#define PAD_ANALOG_BUTTON_THRESHOLD			( ( int )( STEAMPAD_MAX_ANALOGSAMPLE_MAX * 0.285f ) )
#define PAD_ANALOG_BUTTON_THRESHOLD_STRONG	( ( int )( STEAMPAD_MAX_ANALOGSAMPLE_MAX * 0.68f ) )

#define SQRT2 1.414213562
#define M_PI_4	0.785398163397448309616

// key translation
typedef struct
{
	uint64			steampadinput;
	ButtonCode_t	steampadkey;
} steampadInputTosteampadKey_t;

static const int s_nSteamPadDeadZoneTable[] =
{
	STEAMPAD_ANALOG_PAD_THRESHOLD,		// LEFTPAD_AXIS_X
	STEAMPAD_ANALOG_PAD_THRESHOLD,		// LEFTPAD_AXIS_Y
	STEAMPAD_ANALOG_PAD_THRESHOLD,		// RIGHTPAD_AXIS_X
	STEAMPAD_ANALOG_PAD_THRESHOLD,		// RIGHTPAD_AXIS_Y
	STEAMPAD_ANALOG_TRIGGER_THRESHOLD,  //LEFT_TRIGGER_AXIS
	STEAMPAD_ANALOG_TRIGGER_THRESHOLD,  //RIGHT_TRIGGER_AXIS
	STEAMPAD_ANALOG_GYRO_THRESHOLD,		//GYRO_AXIS_PITCH
	STEAMPAD_ANALOG_GYRO_THRESHOLD,		//GYRO_AXIS_ROLL
	STEAMPAD_ANALOG_GYRO_THRESHOLD,		//GYRO_AXIS_YAW
};

static int NormalizePadValue_Cross( int nValue, int nThreshold, float flScale )
{
	if ( nValue >= -nThreshold )
	{
		if ( nValue <= nThreshold )
		{
			return 0;
		}
		else
		{
			return ( int )( ( nValue - nThreshold ) * flScale );
		}
	}
	else
	{
		return ( int )( ( nValue + nThreshold ) * flScale );
	}
}

static void NormalizePadValue_Square( int nX, int nY, int nThresholdX, int nThresholdY, int *pX, int *pY )
{
	if ( nX >= -nThresholdX && nX <= nThresholdX && nY >= -nThresholdY && nY <= nThresholdY )
	{
		*pX	= 0;
		*pY = 0;
	}
	else
	{
		*pX = nX;
		*pY = nY;
	}
}

static void NormalizePadValue_Circle( int nValueX, int nValueY, int nThreshold, int *pX, int *pY )
{
	Vector2D vPos = Vector2D( nValueX, nValueY );
	if ( vPos.Length() < (float) nThreshold )
	{
		pX = 0;
		pY = 0;
	}
	else
	{
		*pX = (int)( nValueX ); 
		*pY = (int)( nValueY ); 
	}
}

static void NormalizePadValue_ScaledCross( int nValueX, int nValueY, int nThreshold, int nMax, int *pX, int *pY )
{
	Vector2D vPos = Vector2D( nValueX, nValueY );

	float flCutoff = nThreshold * 0.8f;
	if ( fabs( vPos.x ) < nThreshold )
		vPos.x = Sign( vPos.x ) * RemapValClamped( fabs( vPos.x ), flCutoff, nThreshold, 0, nThreshold );
	if ( fabs( vPos.y ) < nThreshold )
		vPos.y = Sign( vPos.y ) * RemapValClamped( fabs( vPos.y ), flCutoff, nThreshold, 0, nThreshold );

	*pX = clamp( vPos.x, -nMax, nMax );
	*pY = clamp( vPos.y, -nMax, nMax );
}

//This remaps values in a circle to a square
static void NormalizePadValue_ConcentricMap( int nValueX, int nValueY, int nThreshold, int nMax, int *pX, int *pY )
{
	NormalizePadValue_ScaledCross( nValueX, nValueY, nThreshold, nMax, pX, pY );
	Vector2D vPos = Vector2D( *pX, *pY );
	float flR = vPos.Length();
	float flPhi = atan2( vPos.y, vPos.x );

	if ( flPhi < -M_PI_4 )
	{
		flPhi += 2.0f * M_PI_F;
	}

	//Quadrants
	if ( flPhi < M_PI_4 )
	{
		vPos.x = flR;
		vPos.y = flPhi * vPos.x / M_PI_4;
	}
	else if ( flPhi < 3.0f * M_PI_4 )
	{
		vPos.y = flR;
		vPos.x = -( flPhi - M_PI_F / 2.0f ) * vPos.y / M_PI_4;
	}
	else if ( flPhi < 5.0f * M_PI_4 )
	{
		vPos.x = -flR;
		vPos.y = ( flPhi - M_PI_F ) * vPos.x / M_PI_4;
	}
	else
	{
		vPos.y = -flR;
		vPos.x = -( flPhi - 3.0f * M_PI_F / 2.0f ) * vPos.y / M_PI_4;
	}

	*pX = clamp( vPos.x, -nMax, nMax );
	*pY = clamp( vPos.y, -nMax, nMax );
}



//-----------------------------------------------------------------------------
// Purpose: Counts the number of active gamepads connected
//-----------------------------------------------------------------------------
uint32 CInputSystem::GetNumSteamControllersConnected()
{
	return m_unNumConnected;
}

struct SDigitalMenuAction
{
	const char *strName;
	ButtonCode_t buttonCode;
	ControllerDigitalActionHandle_t handle;
	bool bState[STEAM_CONTROLLER_MAX_COUNT];
};

static SDigitalMenuAction g_DigitalMenuActions[] = {
	{ "menu_left", STEAMCONTROLLER_DPAD_LEFT, 0, false },
	{ "menu_right", STEAMCONTROLLER_DPAD_RIGHT, 0, false },
	{ "menu_up", STEAMCONTROLLER_DPAD_UP, 0, false },
	{ "menu_down", STEAMCONTROLLER_DPAD_DOWN, 0, false },
	{ "menu_cancel", STEAMCONTROLLER_B, 0, false },
	{ "menu_select", STEAMCONTROLLER_A, 0, false },
	{ "menu_x", STEAMCONTROLLER_X, 0, false },
	{ "menu_y", STEAMCONTROLLER_Y, 0, false },
	{ "pause_menu", STEAMCONTROLLER_START, 0, false },		// Command is actually in the FPS Controls game action set.
};

struct SAnalogAction
{
	const char *strName;
	JoystickAxis_t joystickAxisX, joystickAxisY;
	ControllerAnalogActionHandle_t handle;
};

static SAnalogAction g_AnalogActions[] = {
	{ "RadialMenuStick", JOY_AXIS_X, JOY_AXIS_R, 0 },
};

struct SGameActionSet
{
	const char *strName;
	GameActionSet_t eGameActionSet;
	ControllerActionSetHandle_t handle;
};
static SGameActionSet g_GameActionSets[] = {
	{ "MenuControls", GAME_ACTION_SET_MENUCONTROLS, 0 },
	{ "FPSControls", GAME_ACTION_SET_FPSCONTROLS, 0 },
	{ "PuzzleMaker", GAME_ACTION_SET_PUZZLEMAKER, 0 },
	{ "RadialMenu", GAME_ACTION_SET_RADIALMENU, 0 },
};

static void InitDigitalMenuActions()
{
	// Make sure we've got the appropriate connections to Steam
	if ( !steamapicontext || !steamapicontext->SteamController() )
	{
		return;
	}

	for ( int i = 0; i != ARRAYSIZE( g_DigitalMenuActions ); ++i )
	{
		g_DigitalMenuActions[i].handle = steamapicontext->SteamController()->GetDigitalActionHandle( g_DigitalMenuActions[i].strName );

		// Init the button state array 
		for( int j=0; j<STEAM_CONTROLLER_MAX_COUNT; j++ )
		{
			g_DigitalMenuActions[i].bState[j] = false;
		}
	}

	for ( int i = 0; i != ARRAYSIZE( g_AnalogActions ); ++i )
	{
		g_AnalogActions[i].handle = steamapicontext->SteamController()->GetDigitalActionHandle( g_AnalogActions[i].strName );
	}

	for ( int i = 0; i != ARRAYSIZE( g_GameActionSets ); ++i )
	{
		g_GameActionSets[i].handle = steamapicontext->SteamController()->GetActionSetHandle( g_GameActionSets[i].strName );
	}
}

ConVar sc_debug_sets( "sc_debug_sets", "0", FCVAR_ARCHIVE, "Debugging" );

void CInputSystem::PollSteamControllers( void )
{
	// Make sure we've got the appropriate connections to Steam
	if ( !steamapicontext || !steamapicontext->SteamController() )
	{
		return;
	}

	steamapicontext->SteamController()->RunFrame();

	uint64 nControllerHandles[STEAM_CONTROLLER_MAX_COUNT];
	m_unNumConnected = steamapicontext->SteamController()->GetConnectedControllers( nControllerHandles );
#if defined( PLATFORM_OSX ) && defined( PLATFORM_64BITS )
	m_controllerGlyphs.Update( nControllerHandles, m_unNumConnected, GetSteamInputType );
#endif

#ifdef DEBUG
	if ( m_unNumConnected && sc_debug_sets.GetBool() )
	{
		Msg( "CONTROLLER MENU DEBUG:  " );

		ControllerAnalogActionData_t moveData = steamapicontext->SteamController()->GetAnalogActionData( nControllerHandles[0], 1 );
		moveData.x /= float(65536*0.5);
		moveData.y /= float(65536*0.5);
		if ( moveData.bActive )
		{
			Msg( "	Movement (%d)		ACTIVE  xy: %.2f %.2f\n", 1, moveData.x, moveData.y );
		}
		else
		{
			Msg( "	Movement (%d)		INACTIVE\n", 1 );
		}

		SDigitalMenuAction& action = g_DigitalMenuActions[8];
		ControllerDigitalActionData_t datadbg = steamapicontext->SteamController()->GetDigitalActionData( nControllerHandles[0], action.handle );
		Msg( "	%s (%u)	", action.strName, action.handle );
		if ( datadbg.bActive )
		{
			Msg("  ACTIVE");
		}
		if ( datadbg.bState )
		{
			Msg("  ON");
		}

		datadbg = steamapicontext->SteamController()->GetDigitalActionData( nControllerHandles[0], 15 );
		if ( datadbg.bActive )
		{
			Msg("   (Jump is ACTIVE)\n");
		}
		else
		{
			Msg("   (Jump is INACTIVE)\n");
		}
		Msg( "i: %d   active: %d  state: %d\n", 15, datadbg.bActive, datadbg.bState );
	}
#endif

	if ( m_unNumConnected > 0 )
	{
		static bool g_bInitialized = false;
		if ( g_bInitialized == false )
		{
			InitDigitalMenuActions();
			g_pInputSystem->ActivateSteamControllerActionSetForSlot( STEAM_CONTROLLER_HANDLE_ALL_CONTROLLERS, GAME_ACTION_SET_MENUCONTROLS );
			g_bInitialized = true;
		}

		// For each digital action
		for ( int i = 0; i != ARRAYSIZE( g_DigitalMenuActions ); ++i )
		{
			SDigitalMenuAction& action = g_DigitalMenuActions[ i ];

			// and for each controller
			for ( uint64 j = 0; j < m_unNumConnected; ++j )
			{

				// Get the action's current state
				ControllerDigitalActionData_t data = steamapicontext->SteamController()->GetDigitalActionData( nControllerHandles[ j ], action.handle );

				// We only care if the action is active
				if( data.bActive )
				{
					// If the action's state has changed
					if ( data.bState != action.bState[j] )
					{
						action.bState[j] = data.bState;

						// Press the key for the correct controller
						ButtonCode_t buttonCode = ButtonCodeToJoystickButtonCode( action.buttonCode, j );

						if ( action.bState[j] )
						{
							PostButtonPressedEvent( IE_ButtonPressed, m_nLastSampleTick, buttonCode, buttonCode );
						}
						else
						{
							PostButtonReleasedEvent( IE_ButtonReleased, m_nLastSampleTick, buttonCode, buttonCode );
						}
					}
				}
			}
		}

		// for each analog action
		for ( int i = 0; i != ARRAYSIZE( g_AnalogActions ); ++i )
		{
			SAnalogAction& action = g_AnalogActions[ i ];

			// and for each controller
			for ( uint64 j = 0; j < m_unNumConnected; ++j )
			{
				ControllerAnalogActionData_t data = steamapicontext->SteamController()->GetAnalogActionData( nControllerHandles[ j ], action.handle );

				// set the correct m_pAnalogValue slot if it's active
				if( data.bActive )
				{
					m_pRadialMenuStickVal[j][0] = data.x;
					m_pRadialMenuStickVal[j][1] = data.y;
				}
				else
				{
					m_pRadialMenuStickVal[j][0] = 0.0f;
					m_pRadialMenuStickVal[j][1] = 0.0f;
				}
			}
		}
	}
}

bool CInputSystem::GetRadialMenuStickValues( int nSlot, float &fX, float &fY )
{
	fX = m_pRadialMenuStickVal[nSlot][0];
	fY = m_pRadialMenuStickVal[nSlot][1];

	return true;
}

bool CInputSystem::IsSteamControllerActive( void ) { 
	if ( steamapicontext && steamapicontext->SteamController() )
	{
		uint64 nControllerHandles[STEAM_CONTROLLER_MAX_COUNT]; 
		return steamapicontext->SteamController()->GetConnectedControllers( nControllerHandles ) > 0; 
	}

	return false;
}


bool CInputSystem::InitializeSteamControllers()
{
	m_flLastSteamControllerInput = -FLT_MAX;
	if ( !steamapicontext )
	{
		SteamAPI_InitSafe();
		s_SteamAPIContext.Init();
		steamapicontext = &s_SteamAPIContext;
		steamapicontext->Init();
		if ( steamapicontext && steamapicontext->SteamController() )
		{
			steamapicontext->SteamController()->Init();
		}
	}

	for( int i=0; i<STEAM_CONTROLLER_MAX_COUNT; i++ )
	{
		m_pRadialMenuStickVal[i][0] = 0.0f;
		m_pRadialMenuStickVal[i][1] = 0.0f;
	}
	
	// We have to account for other joysticks prior to adding steam controllers
	// So we get the baseline number here when first initializing
	m_nJoystickBaseline = m_nJoystickCount;
	if ( steamapicontext && steamapicontext->SteamController() )
	{
		uint64 nControllerHandles[STEAM_CONTROLLER_MAX_COUNT];
		m_unNumConnected = steamapicontext->SteamController()->GetConnectedControllers( nControllerHandles );
#if defined( PLATFORM_OSX ) && defined( PLATFORM_64BITS )
		m_controllerGlyphs.Update( nControllerHandles, m_unNumConnected, GetSteamInputType );
#endif
		if ( m_unNumConnected > 0 )
		{
			for ( uint32 i = 0; i < m_unNumConnected; i++ )
			{
				if ( m_Device[i].m_nJoystickIndex == INVALID_USER_ID )
				{
					int nJoystickIndex = i;
					m_Device[i].m_nJoystickIndex = nJoystickIndex;
					m_Device[i].m_nHardwareIndex = i;
				}
				m_nControllerType[m_Device[i].m_nJoystickIndex] = INPUT_TYPE_STEAMCONTROLLER;
			}
			steamapicontext->SteamController()->RunFrame();
			return true;
		}
	}

	return false;	
}

ControllerActionSetHandle_t CInputSystem::GetActionSetHandle( GameActionSet_t eActionSet )
{
	return g_GameActionSets[eActionSet].handle;
}

void CInputSystem::ActivateSteamControllerActionSetForSlot( uint64 nSlot, GameActionSet_t eActionSet )
{
	if ( steamapicontext && steamapicontext->SteamController() )
	{
		if ( nSlot == STEAM_CONTROLLER_HANDLE_ALL_CONTROLLERS )
		{
			steamapicontext->SteamController()->ActivateActionSet( STEAM_CONTROLLER_HANDLE_ALL_CONTROLLERS, g_GameActionSets[eActionSet].handle );
		}
		else
		{
			uint64 nControllerHandles[STEAM_CONTROLLER_MAX_COUNT];
			int unNumConnected = steamapicontext->SteamController()->GetConnectedControllers( nControllerHandles );

			if( nSlot < unNumConnected )
			{
				steamapicontext->SteamController()->ActivateActionSet( nControllerHandles[nSlot], g_GameActionSets[eActionSet].handle );
			}
		}
	}
}

const int CInputSystem::GetSteamPadDeadZone( ESteamPadAxis axis )
{
  int nDeadzone = s_nSteamPadDeadZoneTable[ axis ];

  // Do modifications if required here?

  return nDeadzone;
}

//-----------------------------------------------------------------------------
// Purpose: Processes data for controller
//-----------------------------------------------------------------------------
void CInputSystem::ReadSteamController( int iIndex )
{
}

//-----------------------------------------------------------------------------
//	Purpose: turn analog axis movement into keypresses
//-----------------------------------------------------------------------------
void CInputSystem::HandleSteamControllerAxis( int iIndex, int nAxisValue, sKey_t negativeKey, sKey_t positiveKey, ESteamPadAxis axisID )
{
	sKey_t key = SK_NULL;

	if ( abs(nAxisValue) != 0 )
	{
		if ( nAxisValue < 0 )
		{
			key = negativeKey;
			PostKeyEvent( iIndex, negativeKey, -nAxisValue );
		}
		else if ( nAxisValue > 0 )
		{
			key = positiveKey;
			PostKeyEvent( iIndex, positiveKey, nAxisValue );
		}
	}

	if ( m_Device[iIndex].lastAnalogKeys[axisID] != SK_NULL && m_Device[iIndex].lastAnalogKeys[axisID] != key )
	{
		// Queue stick axis release response
		PostKeyEvent( iIndex, m_Device[iIndex].lastAnalogKeys[axisID], 0 );
	}
	m_Device[iIndex].lastAnalogKeys[axisID] = key;
}



//-----------------------------------------------------------------------------
//	Purpose: Pulse haptic feedback
//-----------------------------------------------------------------------------
void CInputSystem::PulseHapticOnSteamController( uint32 nControllerIndex, ESteamControllerPad ePad, unsigned short durationMicroSec )
{
	if ( steamapicontext && steamapicontext->SteamController() )
	{
		steamapicontext->SteamController()->TriggerHapticPulse( nControllerIndex, ePad, durationMicroSec );
	}
}

//-----------------------------------------------------------------------------
//	Purpose: Returns the controller State for a particular joystick slot
//-----------------------------------------------------------------------------
bool CInputSystem::GetControllerStateForSlot( int nSlot )
{
	return false;
}

int CInputSystem::GetSteamControllerIndexForSlot( int nSlot )
{
	for ( int i = 0; i < Q_ARRAYSIZE( m_Device ); i++ )
	{
		if ( m_Device[i].active && (int)m_Device[i].m_nJoystickIndex == nSlot )
		{
			return m_Device[i].m_nHardwareIndex;
		}
	}
	return -1;
}

//-----------------------------------------------------------------------------
//	Purpose: Post events, ignoring key repeats
//-----------------------------------------------------------------------------
void CInputSystem::PostKeyEvent( int iIndex, sKey_t sKey, int nSample )
{
	// Rework of xbox code here :

	AnalogCode_t	code	= ANALOG_CODE_LAST;
	float			value	= 0.f;
	//int nMsgSlot = iIndex;
	int nMsgSlot = m_Device[iIndex].m_nJoystickIndex;
	int nSampleThreshold = 1; 

	// Look for changes on the analog axes
	switch( sKey )
	{
	case SK_BUTTON_LPAD_LEFT:
	case SK_BUTTON_LPAD_RIGHT:
		{
			code = (AnalogCode_t)JOYSTICK_AXIS( nMsgSlot, JOY_AXIS_X );
			value = ( sKey == SK_BUTTON_LPAD_LEFT ) ? -nSample : nSample;
			// Kind of a hack to horizontal values for menu selection items in Portal 2
			// The additional 5k helps accidental horizontals in menus.
			nSampleThreshold = ( int )( STEAMPAD_DIGITAL_PAD_THRESHOLD ) + 5000;  
		}
		break;

	case SK_BUTTON_LPAD_UP:
	case SK_BUTTON_LPAD_DOWN:
		{
			code = (AnalogCode_t)JOYSTICK_AXIS( nMsgSlot, JOY_AXIS_Y );
			value = ( sKey == SK_BUTTON_LPAD_UP ) ? -nSample : nSample;
			nSampleThreshold = ( int )( STEAMPAD_DIGITAL_PAD_THRESHOLD );
		}
		break;

	case SK_BUTTON_RPAD_LEFT:
	case SK_BUTTON_RPAD_RIGHT:
		{
			code = (AnalogCode_t)JOYSTICK_AXIS( nMsgSlot, JOY_AXIS_U );
			value = ( sKey == SK_BUTTON_RPAD_LEFT ) ? -nSample : nSample;
			// Kind of a hack to horizontal values for menu selection items in Portal 2
			// The additional 5k helps accidental horizontals in menus.
			nSampleThreshold = ( int )( STEAMPAD_DIGITAL_PAD_THRESHOLD ) + 5000;;
		}
		break;

	case SK_BUTTON_RPAD_UP:
	case SK_BUTTON_RPAD_DOWN:
		{
			code = (AnalogCode_t)JOYSTICK_AXIS( nMsgSlot, JOY_AXIS_R );
			value = ( sKey == SK_BUTTON_RPAD_UP ) ? -nSample : nSample;
			nSampleThreshold = ( int )( STEAMPAD_DIGITAL_PAD_THRESHOLD );
		}
		break;
	}

	// Store the analog event
	if ( ANALOG_CODE_LAST != code )
	{
		InputState_t &state = m_InputState[ m_bIsPolling ];
		state.m_pAnalogDelta[ code ] = ( int )( value - state.m_pAnalogValue[ code ] );
		state.m_pAnalogValue[ code ] = ( int )value;
		if ( state.m_pAnalogDelta[ code ] != 0 )
		{
			PostEvent( IE_AnalogValueChanged, m_nLastSampleTick, code, ( int )value, state.m_pAnalogDelta[ code ] );
		}
	}

	// store the key
	m_Device[iIndex].m_appSKeys[sKey].sample = nSample;
	if ( nSample > nSampleThreshold )
	{
		m_Device[iIndex].m_appSKeys[sKey].repeats++;
	}
	else
	{
		m_Device[iIndex].m_appSKeys[sKey].repeats = 0;
		nSample = 0;
	}

	if ( m_Device[iIndex].m_appSKeys[sKey].repeats > 1 )
	{
		// application cannot handle streaming keys
		// first keypress is the only edge trigger
		return;
	}

	// package the key
	ButtonCode_t buttonCode = SKeyToButtonCode( nMsgSlot, sKey );
	if ( nSample )
	{
		PostButtonPressedEvent( IE_ButtonPressed, m_nLastSampleTick, buttonCode, buttonCode );
	}
	else
	{
		PostButtonReleasedEvent( IE_ButtonReleased, m_nLastSampleTick, buttonCode, buttonCode );
	}
}
