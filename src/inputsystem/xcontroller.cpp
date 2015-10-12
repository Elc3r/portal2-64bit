//===== Copyright © 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: Xbox controller implementation for inputsystem.dll
//
//===========================================================================//

#include "inputsystem.h"

#ifdef _PS3
#include <sysutil/sysutil_common.h>
#include <sysutil/sysutil_sysparam.h>
#endif

#include "vstdlib/IKeyValuesSystem.h"
#include "inputsystem/inputenums.h"

// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"


ConVar joy_remap_player_for_controller1( "joy_remap_player_for_controller1", "0", FCVAR_ARCHIVE, "Force controller 1 to control a different player. 0 = default, 1-4 = player number", true, 0, true, 4 );
ConVar joy_remap_player_for_controller2( "joy_remap_player_for_controller2", "0", FCVAR_ARCHIVE, "Force controller 2 to control a different player. 0 = default, 1-4 = player number", true, 0, true, 4 );
ConVar joy_remap_player_for_controller3( "joy_remap_player_for_controller3", "0", FCVAR_ARCHIVE, "Force controller 3 to control a different player. 0 = default, 1-4 = player number", true, 0, true, 4 );
ConVar joy_remap_player_for_controller4( "joy_remap_player_for_controller4", "0", FCVAR_ARCHIVE, "Force controller 4 to control a different player. 0 = default, 1-4 = player number", true, 0, true, 4 );


//-----------------------------------------------------------------------------
// Xbox helpers
//-----------------------------------------------------------------------------
#ifdef PLATFORM_PS3
#define XBX_MAX_MOTOR_SPEED			255
#define GetTickCount Plat_MSTime
ConVar ps3_joy_ss( "ps3_joy_ss", "0", FCVAR_DEVELOPMENTONLY, "" );
#else
#define XBX_MAX_MOTOR_SPEED			65535
#endif

#define XBX_MAX_BUTTONSAMPLE		32768
#define XBX_MAX_ANALOGSAMPLE		255
#define XBX_MAX_STICKSAMPLE_LEFT	32768
#define XBX_MAX_STICKSAMPLE_RIGHT	32767
#define XBX_MAX_STICKSAMPLE_DOWN	32768
#define XBX_MAX_STICKSAMPLE_UP		32767

#define XBX_STICK_SCALE_LEFT(x) 	( ( float )XBX_MAX_STICKSAMPLE_LEFT/( float )( XBX_MAX_STICKSAMPLE_LEFT-(x) ) )
#define XBX_STICK_SCALE_RIGHT(x) 	( ( float )XBX_MAX_STICKSAMPLE_RIGHT/( float )( XBX_MAX_STICKSAMPLE_RIGHT-(x) ) )
#define XBX_STICK_SCALE_DOWN(x) 	( ( float )XBX_MAX_STICKSAMPLE_DOWN/( float )( XBX_MAX_STICKSAMPLE_DOWN-(x) ) )
#define XBX_STICK_SCALE_UP(x)	 	( ( float )XBX_MAX_STICKSAMPLE_UP/( float )( XBX_MAX_STICKSAMPLE_UP-(x) ) )

#define XBX_STICK_SMALL_THRESHOLD	((int)( 0.20f * XBX_MAX_STICKSAMPLE_LEFT ))

// Threshold for counting analog movement as a button press
#define JOYSTICK_ANALOG_BUTTON_THRESHOLD	XBX_MAX_STICKSAMPLE_LEFT * 0.4f

// Xbox key translation
typedef struct
{
	int	xinput;
	int	xkey;
} xInputToXKey_t;

xInputToXKey_t g_digitalXKeyTable[] = 
{
	{XINPUT_GAMEPAD_DPAD_UP,		XK_BUTTON_UP}, 
	{XINPUT_GAMEPAD_DPAD_DOWN,		XK_BUTTON_DOWN}, 
	{XINPUT_GAMEPAD_DPAD_LEFT,		XK_BUTTON_LEFT}, 
	{XINPUT_GAMEPAD_DPAD_RIGHT,		XK_BUTTON_RIGHT}, 
	{XINPUT_GAMEPAD_START,			XK_BUTTON_START}, 
	{XINPUT_GAMEPAD_BACK,			XK_BUTTON_BACK}, 
	{XINPUT_GAMEPAD_LEFT_THUMB,		XK_BUTTON_STICK1}, 
	{XINPUT_GAMEPAD_RIGHT_THUMB,	XK_BUTTON_STICK2}, 
	{XINPUT_GAMEPAD_LEFT_SHOULDER,	XK_BUTTON_LEFT_SHOULDER}, 
	{XINPUT_GAMEPAD_RIGHT_SHOULDER,	XK_BUTTON_RIGHT_SHOULDER}, 
	{XINPUT_GAMEPAD_A,				XK_BUTTON_A}, 
	{XINPUT_GAMEPAD_B,				XK_BUTTON_B}, 
	{XINPUT_GAMEPAD_X,				XK_BUTTON_X}, 
	{XINPUT_GAMEPAD_Y,				XK_BUTTON_Y}, 
};

#if !defined( _GAMECONSOLE )
	typedef DWORD (WINAPI *XInputGetState_t)
		(
		DWORD         dwUserIndex,  // [in] Index of the gamer associated with the device
		XINPUT_STATE* pState        // [out] Receives the current state
		);

	typedef DWORD (WINAPI *XInputSetState_t)
		(
		DWORD             dwUserIndex,  // [in] Index of the gamer associated with the device
		XINPUT_VIBRATION* pVibration    // [in, out] The vibration information to send to the controller
		);

	typedef DWORD (WINAPI *XInputGetCapabilities_t)
		(
		DWORD                dwUserIndex,   // [in] Index of the gamer associated with the device
		DWORD                dwFlags,       // [in] Input flags that identify the device type
		XINPUT_CAPABILITIES* pCapabilities  // [out] Receives the capabilities
		);

	XInputGetState_t PC_XInputGetState;
	XInputSetState_t PC_XInputSetState;
	XInputGetCapabilities_t PC_XInputGetCapabilities;

	#define XINPUTGETSTATE			PC_XInputGetState
	#define XINPUTSETSTATE			PC_XInputSetState
	#define XINPUTGETCAPABILITIES	PC_XInputGetCapabilities
#elif defined( PLATFORM_PS3 )
	#define XINPUTGETSTATE			PS3_XInputGetState
	#define XINPUTSETSTATE			PS3_XInputSetState
	#define XINPUTGETCAPABILITIES	PS3_XInputGetCapabilities
#else
	#define XINPUTGETSTATE			XInputGetState
	#define XINPUTSETSTATE			XInputSetState
	#define XINPUTGETCAPABILITIES	XInputGetCapabilities
#endif

#if defined( PLATFORM_PS3 )
static struct PS3_XInputInfo_t
{
	// Global information about all controllers connection and settings state
	CellPadInfo2 m_CellPadInfo2;
	float m_flLastConnectedTime[ MAX( XUSER_MAX_COUNT, CELL_PAD_MAX_PORT_NUM ) ];

	// Information about each controller button and stick data
	CellPadData m_CellPadData[ MAX( XUSER_MAX_COUNT, CELL_PAD_MAX_PORT_NUM ) ];

	// Packet number is incremented every time data is successfully obtained from each controller
	DWORD m_dwPacketNumber[ MAX( XUSER_MAX_COUNT, CELL_PAD_MAX_PORT_NUM ) ];
	DWORD m_dwPadPortSettingPressOn;
	
	// Global setting whether "ACCEPT" input is CIRCLE button - at the lowest level when
	// CIRCLE is pressed we return it as A button and when CROSS is pressed as B button
	bool m_bInputJapaneseSwapAB;

	// In single-controller mode where multiple controllers can control the game we need
	// to keep tracking of who is the "active" controller for vibration
	int m_iActiveSingleControllerIndex;
	float m_flLastActiveSingleControllerTime;
}
g_PS3_XInputInfo;
#define CELL_PAD_DEADZONE_PROPORTION 0.2
#define CELL_PAD_ACTIVE_CONTROL_TIME 0.2
void PS3_XInputActiveSingleControllerSet( int iActiveSingleControllerIndex )
{
	if ( iActiveSingleControllerIndex == g_PS3_XInputInfo.m_iActiveSingleControllerIndex )
	{
		g_PS3_XInputInfo.m_flLastActiveSingleControllerTime = Plat_FloatTime();
		return; // remember when was last time of activity on the original controller
	}

	// Request is coming in to activate a different controller
	if ( ( iActiveSingleControllerIndex > 0 ) &&
		( Plat_FloatTime() - g_PS3_XInputInfo.m_flLastActiveSingleControllerTime < CELL_PAD_ACTIVE_CONTROL_TIME ) )
	{
		return; // let the original controller remain in control
	}
	
	// Deactivate vibration on the previously active controller
	if ( g_PS3_XInputInfo.m_iActiveSingleControllerIndex > 0 )
	{
		CellPadActParam param;
		memset( &param, 0, sizeof( param ) );
		cellPadSetActDirect( g_PS3_XInputInfo.m_iActiveSingleControllerIndex - 1, &param );
	}

	g_PS3_XInputInfo.m_iActiveSingleControllerIndex = iActiveSingleControllerIndex;
}
void PS3_XInputPollEverything( BCellPadDataHook_t hookFunc, BCellPadNoDataHook_t hookNoDataFunc )
{
	memset( &g_PS3_XInputInfo.m_CellPadInfo2, 0, sizeof( g_PS3_XInputInfo.m_CellPadInfo2 ) );

	int res = cellPadGetInfo2( &g_PS3_XInputInfo.m_CellPadInfo2 );
	if ( res < CELL_OK )
	{
		if ( hookNoDataFunc )
			hookNoDataFunc();
		PS3_XInputActiveSingleControllerSet( 0 );
		return;
	}

	if ( g_PS3_XInputInfo.m_CellPadInfo2.system_info & CELL_PAD_INFO_INTERCEPTED )
	{
		// OS is intercepting all controller input
		if ( hookNoDataFunc )
			hookNoDataFunc();
		PS3_XInputActiveSingleControllerSet( 0 );
		return;
	}

	int iActiveControllerDetected = ( XBX_GetNumGameUsers() == 1 ) ? 0 : -1;
	float flCurrentTime = Plat_FloatTime();

	for ( int k = 0; k < ARRAYSIZE( g_PS3_XInputInfo.m_CellPadInfo2.port_status ); ++ k )
	{
		if ( g_PS3_XInputInfo.m_CellPadInfo2.port_status[k] & CELL_PAD_STATUS_CONNECTED )
		{
			if ( 0 == ( g_PS3_XInputInfo.m_dwPadPortSettingPressOn & ( 1 << k ) ) )
			{
				res = cellPadSetPortSetting( k, CELL_PAD_SETTING_PRESS_ON ); // Set pad to all-analog mode
				if ( res == CELL_PAD_OK )
				{
					g_PS3_XInputInfo.m_CellPadInfo2.port_setting[k] |= CELL_PAD_SETTING_PRESS_ON;
					g_PS3_XInputInfo.m_dwPadPortSettingPressOn |= ( 1 << k );
				}
			}
			
			CellPadData data;
			res = cellPadGetData( k, &data );
			if ( res < CELL_OK )
			{
				// Failed to obtain data - mark ctrlr as disconnected!
				g_PS3_XInputInfo.m_CellPadInfo2.port_status[k] &=~ CELL_PAD_STATUS_CONNECTED;
			}
			else if ( data.len > 0 )
			{
				// New data obtained!

				bool bDiscard = false;
				if ( hookFunc )
				{
					bDiscard = hookFunc( data );
				}

				if ( !bDiscard )
				{
					Q_memcpy( &g_PS3_XInputInfo.m_CellPadData[k], &data, sizeof( CellPadData ) );
					++ g_PS3_XInputInfo.m_dwPacketNumber[k];

					if ( ( g_PS3_XInputInfo.m_iActiveSingleControllerIndex - 1 == k ) ||
						!iActiveControllerDetected )
						iActiveControllerDetected = k + 1;
				}
			}
		}

		if ( ( g_PS3_XInputInfo.m_CellPadInfo2.port_status[k] & CELL_PAD_STATUS_CONNECTED ) != CELL_PAD_STATUS_CONNECTED )
		{
			// PS3 controllers can get disconnected for brief periods of time
			// when they transition between charging and wireless modes :(
			if ( flCurrentTime - g_PS3_XInputInfo.m_flLastConnectedTime[k] > CELL_PAD_ACTIVE_CONTROL_TIME )
			{
				// Controller is treated as disconnected, reset data state
				memset( &g_PS3_XInputInfo.m_CellPadData[k], 0, sizeof( CellPadData ) );
			}
			else
			{
				// Pretend like it's still connected, just no state changes
				g_PS3_XInputInfo.m_CellPadInfo2.port_status[k] |= CELL_PAD_STATUS_CONNECTED;
			}
		}
		else
		{
			// Remember when this controller was last connected
			g_PS3_XInputInfo.m_flLastConnectedTime[k] = flCurrentTime;
		}
	}

	if ( iActiveControllerDetected )
	{
		PS3_XInputActiveSingleControllerSet( iActiveControllerDetected );
	}
}

DWORD PS3_XInputGetState(
					 DWORD dwUserIndex,
					 PXINPUT_STATE pState
					 )
{
	if ( !( g_PS3_XInputInfo.m_CellPadInfo2.port_status[dwUserIndex] & CELL_PAD_STATUS_CONNECTED ) )
		return ERROR_DEVICE_NOT_CONNECTED;
	
	CellPadData const padData = g_PS3_XInputInfo.m_CellPadData[ dwUserIndex ];

	// Convert cellPad state to Valve (x360) gamepad state 

	memset(&pState->Gamepad.wButtons, 0, sizeof(pState->Gamepad.wButtons));

	// Analog-only cell pad buttons

	//	pState->Gamepad.sThumbLX = (short)( ( (unsigned int) ( ( ( short) padData.button[ CELL_PAD_BTN_OFFSET_ANALOG_LEFT_X ] ) << 8 ) - 1 ) - 0x7fff );
	//	pState->Gamepad.sThumbLY = (short)( ( (unsigned int) ( ( ( short) padData.button[ CELL_PAD_BTN_OFFSET_ANALOG_LEFT_Y ] ) << 8 ) - 1 ) - 0x7fff );
	//	pState->Gamepad.sThumbRX = (short)( ( (unsigned int) ( ( ( short) padData.button[ CELL_PAD_BTN_OFFSET_ANALOG_RIGHT_X ] ) << 8 ) - 1 ) - 0x7fff );
	//	pState->Gamepad.sThumbRY = (short)( ( (unsigned int) ( ( ( short) padData.button[ CELL_PAD_BTN_OFFSET_ANALOG_RIGHT_Y ] ) << 8 ) - 1 ) - 0x7fff );

	int lx,ly,rx,ry;

	lx = padData.button[CELL_PAD_BTN_OFFSET_ANALOG_LEFT_X] &0xff;
	ly = padData.button[CELL_PAD_BTN_OFFSET_ANALOG_LEFT_Y] &0xff;
	rx = padData.button[CELL_PAD_BTN_OFFSET_ANALOG_RIGHT_X] &0xff;
	ry = padData.button[CELL_PAD_BTN_OFFSET_ANALOG_RIGHT_Y] &0xff;

	lx = (lx * 65535) / 255;
	ly = (ly * 65535) / 255;
	rx = (rx * 65535) / 255;
	ry = (ry * 65535) / 255;

	lx -= 0x8000;
	ly = 0x7FFF - ly;
	rx -= 0x8000;
	ry = 0x7FFF - ry;

	pState->Gamepad.sThumbLX = (signed short)lx;
	pState->Gamepad.sThumbLY = (signed short)ly;
	pState->Gamepad.sThumbRX = (signed short)rx;
	pState->Gamepad.sThumbRY = (signed short)ry;


	// Digital-only cell pad buttons

	if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL1] & CELL_PAD_CTRL_START)
		pState->Gamepad.wButtons |= XINPUT_GAMEPAD_START;
	if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL1] & CELL_PAD_CTRL_SELECT)
		pState->Gamepad.wButtons |= XINPUT_GAMEPAD_BACK;
	if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL1] & CELL_PAD_CTRL_L3)
		pState->Gamepad.wButtons |= XINPUT_GAMEPAD_LEFT_THUMB;
	if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL1] & CELL_PAD_CTRL_R3)
		pState->Gamepad.wButtons |= XINPUT_GAMEPAD_RIGHT_THUMB;

	// Buttons which can be either analog or digital

	bool bAllAnalog = !!( g_PS3_XInputInfo.m_CellPadInfo2.port_setting[ dwUserIndex ] & CELL_PAD_SETTING_PRESS_ON );
	if (bAllAnalog)
	{
		if (padData.button[CELL_PAD_BTN_OFFSET_PRESS_LEFT] > CELL_PAD_DEADZONE_PROPORTION)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_DPAD_LEFT;
		if (padData.button[CELL_PAD_BTN_OFFSET_PRESS_UP] > CELL_PAD_DEADZONE_PROPORTION)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_DPAD_UP;
		if (padData.button[CELL_PAD_BTN_OFFSET_PRESS_DOWN] > CELL_PAD_DEADZONE_PROPORTION)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_DPAD_DOWN;
		if (padData.button[CELL_PAD_BTN_OFFSET_PRESS_RIGHT] > CELL_PAD_DEADZONE_PROPORTION)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_DPAD_RIGHT;


		if (padData.button[CELL_PAD_BTN_OFFSET_PRESS_CROSS] > CELL_PAD_DEADZONE_PROPORTION)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_A;
		if (padData.button[CELL_PAD_BTN_OFFSET_PRESS_CIRCLE] > CELL_PAD_DEADZONE_PROPORTION)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_B;
		if (padData.button[CELL_PAD_BTN_OFFSET_PRESS_TRIANGLE] > CELL_PAD_DEADZONE_PROPORTION)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_Y;
		if (padData.button[CELL_PAD_BTN_OFFSET_PRESS_SQUARE] > CELL_PAD_DEADZONE_PROPORTION)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_X;

		if (padData.button[CELL_PAD_BTN_OFFSET_PRESS_L1] > CELL_PAD_DEADZONE_PROPORTION)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_LEFT_SHOULDER;
		if (padData.button[CELL_PAD_BTN_OFFSET_PRESS_R1] > CELL_PAD_DEADZONE_PROPORTION)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_RIGHT_SHOULDER;


		pState->Gamepad.bLeftTrigger = padData.button[CELL_PAD_BTN_OFFSET_PRESS_L2];
		pState->Gamepad.bRightTrigger = padData.button[CELL_PAD_BTN_OFFSET_PRESS_R2];
	}

	else
	{
		if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL1] & CELL_PAD_CTRL_LEFT)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_DPAD_LEFT;
		if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL1] & CELL_PAD_CTRL_UP)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_DPAD_UP;
		if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL1] & CELL_PAD_CTRL_DOWN)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_DPAD_DOWN;
		if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL1] & CELL_PAD_CTRL_RIGHT)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_DPAD_RIGHT;


		if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL2] & CELL_PAD_CTRL_CROSS)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_A;
		if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL2] & CELL_PAD_CTRL_CIRCLE)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_B;
		if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL2] & CELL_PAD_CTRL_TRIANGLE)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_Y;
		if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL2] & CELL_PAD_CTRL_SQUARE)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_X;
		if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL2] & CELL_PAD_CTRL_L1)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_LEFT_SHOULDER;
		if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL2] & CELL_PAD_CTRL_R1)
			pState->Gamepad.wButtons |= XINPUT_GAMEPAD_RIGHT_SHOULDER;


		if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL2] & CELL_PAD_CTRL_L2)
			pState->Gamepad.bLeftTrigger = 0xFF;
		else
			pState->Gamepad.bLeftTrigger = 0x00;

		if (padData.button[CELL_PAD_BTN_OFFSET_DIGITAL2] & CELL_PAD_CTRL_R2)
			pState->Gamepad.bRightTrigger = 0xFF;
		else
			pState->Gamepad.bRightTrigger = 0x00;
	}

	if ( g_PS3_XInputInfo.m_bInputJapaneseSwapAB )
	{
		pState->Gamepad.wButtons
			=
			( pState->Gamepad.wButtons & ~( XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B ) )
				|
			( ( pState->Gamepad.wButtons & XINPUT_GAMEPAD_A ) ? XINPUT_GAMEPAD_B : 0 )
				|
			( ( pState->Gamepad.wButtons & XINPUT_GAMEPAD_B ) ? XINPUT_GAMEPAD_A : 0 );
	}

	pState->dwPacketNumber = g_PS3_XInputInfo.m_dwPacketNumber[dwUserIndex];

	return ERROR_SUCCESS;
}

DWORD PS3_XInputSetState(
					 DWORD dwUserIndex,
					 PXINPUT_VIBRATION pVibration
					 )
{
	CellPadActParam param;
	memset( &param, 0, sizeof( param ) );
	
	if ( XBX_GetNumGameUsers() )
	{
		if ( g_PS3_XInputInfo.m_iActiveSingleControllerIndex > 0 )
			// single player vibration override
			dwUserIndex = g_PS3_XInputInfo.m_iActiveSingleControllerIndex - 1;
		param.motor[0] = !!pVibration->wLeftMotorSpeed;
		param.motor[1] = pVibration->wRightMotorSpeed;
	}
	
	cellPadSetActDirect( dwUserIndex, &param );
	return ERROR_SUCCESS;
}

DWORD PS3_XInputGetCapabilities( DWORD dwUserIndex, DWORD dwFlags, PXINPUT_CAPABILITIES pCapabilities )
{
	pCapabilities->Type = XINPUT_DEVTYPE_GAMEPAD;
	pCapabilities->SubType =  XINPUT_DEVSUBTYPE_GAMEPAD;
	pCapabilities->Flags = 0;

	return ( g_PS3_XInputInfo.m_CellPadInfo2.port_status[dwUserIndex] & CELL_PAD_STATUS_CONNECTED ) ? ERROR_SUCCESS : ERROR_DEVICE_NOT_CONNECTED;
}

void PS3_XInputShutdown()
{
	cellPadEnd();
}
#endif

//-----------------------------------------------------------------------------
//	Purpose: Initialize all Xbox controllers
//-----------------------------------------------------------------------------
void CInputSystem::InitializeXDevices( void )
{
	bool bInputSwapAB = false;
#ifdef PLATFORM_PS3
	cellPadInit( XUSER_MAX_COUNT );

	int bEnterAssignment = CELL_SYSUTIL_ENTER_BUTTON_ASSIGN_CROSS; // default to western standard assignment
	if ( CELL_OK == cellSysutilGetSystemParamInt( CELL_SYSUTIL_SYSTEMPARAM_ID_ENTER_BUTTON_ASSIGN, &bEnterAssignment ) &&
		bEnterAssignment == CELL_SYSUTIL_ENTER_BUTTON_ASSIGN_CIRCLE )
	{
		g_PS3_XInputInfo.m_bInputJapaneseSwapAB = true;
		bInputSwapAB = true;
	}
#endif
	KeyValuesSystem()->SetKeyValuesExpressionSymbol( "INPUTSWAPAB", bInputSwapAB );

	int					i;
	xdevice_t*			pXDevice;

	// assume no joystick
	m_nJoystickCount = 0; 

#if !defined( _GAMECONSOLE )
	if ( !PC_XInputGetState )
	{
		PC_XInputGetState = (XInputGetState_t)GetProcAddress( (HMODULE)m_pXInputDLL, "XInputGetState" );
		PC_XInputSetState = (XInputSetState_t)GetProcAddress( (HMODULE)m_pXInputDLL, "XInputSetState" );
		PC_XInputGetCapabilities = (XInputGetCapabilities_t)GetProcAddress( (HMODULE)m_pXInputDLL, "XInputGetCapabilities" );
	}
	if ( !PC_XInputGetState || !PC_XInputSetState || !PC_XInputGetCapabilities )
		return;
#endif

	// query gamepads
	pXDevice = m_XDevices;
	for ( i = 0; i < XUSER_MAX_COUNT; ++i, ++pXDevice )
	{
		if ( pXDevice->userId == INVALID_USER_ID )
			OpenXDevice( pXDevice, i );
		//Msg( "UserID %d: %s\n", i+1, pXDevice->userId != INVALID_USER_ID ? "GamePad" : "???" );
	} 
}

//-----------------------------------------------------------------------------
//	Purpose: Open an Xbox controller
//-----------------------------------------------------------------------------
void CInputSystem::OpenXDevice( xdevice_t* pXDevice, int userId )
{
	XINPUT_CAPABILITIES	capabilities;

	// Invalidate device properties
	pXDevice->userId = INVALID_USER_ID;
	pXDevice->active = false;

	DWORD result = XINPUTGETCAPABILITIES( userId, XINPUT_FLAG_GAMEPAD, &capabilities );
	if ( result == ERROR_SUCCESS )
	{
		bool bIsSupported = false;
		if ( IsGameConsole() )
		{
			// TCR says that we cannot restrict input based on subtype, so don't check it
			bIsSupported = ( capabilities.Type == XINPUT_DEVTYPE_GAMEPAD );
		}
		else
		{
			// Current version of XInput mistakenly returns 0 as the Type. Ignore it and ensure the subtype is a gamepad.
			bIsSupported = ( capabilities.SubType == XINPUT_DEVSUBTYPE_GAMEPAD );
		}
		if ( !bIsSupported )
		{
			// TBD: This may not be sufficient to not crash us later
			Assert( 0 && "Unsupported XDevice Type" );
			return;
		}

		// valid
		pXDevice->type		  = capabilities.Type;
		pXDevice->subtype	  = capabilities.SubType;
		pXDevice->flags		  = capabilities.Flags;
		pXDevice->userId      = userId;
		pXDevice->active	  = true;
		pXDevice->quitTimeout = 0;
		pXDevice->dpadLock    = 0;

		// left stick, default to narrow zone
		pXDevice->stickThreshold[STICK1_AXIS_X]  = XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
		pXDevice->stickScale[STICK1_AXIS_X]      = XBX_STICK_SCALE_LEFT( XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE );
		pXDevice->stickThreshold[STICK1_AXIS_Y]  = XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE;
		pXDevice->stickScale[STICK1_AXIS_Y]      = XBX_STICK_SCALE_DOWN( XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE );
		
		// right stick, default to narrow zone
		pXDevice->stickThreshold[STICK2_AXIS_X]  = XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE;
		pXDevice->stickScale[STICK2_AXIS_X]      = XBX_STICK_SCALE_LEFT( XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE );
		pXDevice->stickThreshold[STICK2_AXIS_Y]  = XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE;
		pXDevice->stickScale[STICK2_AXIS_Y]      = XBX_STICK_SCALE_DOWN( XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE );
		
		pXDevice->vibration.wLeftMotorSpeed = WORD( 0 );
		pXDevice->vibration.wRightMotorSpeed = WORD( 0 );
		pXDevice->pendingRumbleUpdate = false;

		m_Device[m_nJoystickCount++].m_nJoystickIndex = m_nJoystickCount;
		m_Device[m_nJoystickCount].active = true;
		m_Device[m_nJoystickCount].m_nHardwareIndex = userId;
		m_nControllerType[userId] = INPUT_TYPE_X360;
	}
}


//-----------------------------------------------------------------------------
//	Purpose: Close an Xbox controller
//-----------------------------------------------------------------------------
void CInputSystem::CloseXDevice( xdevice_t* pXDevice )
{
	pXDevice->userId = INVALID_USER_ID;
	pXDevice->active = false;
	--m_nJoystickCount;
}

//-----------------------------------------------------------------------------
//	Purpose: Sample the Xbox controllers.
//-----------------------------------------------------------------------------
void CInputSystem::PollXDevices( void )
{
#ifdef PLATFORM_PS3
	PS3_XInputPollEverything( m_pPS3CellPadDataHook, m_pPS3CellNoPadDataHook );	// update all the joysticks
#endif

	xdevice_t* pXDevice = m_XDevices;

	for ( int userId = 0; userId < XUSER_MAX_COUNT; ++userId, ++pXDevice )
	{
		DWORD result = XINPUTGETSTATE( userId, &pXDevice->states[pXDevice->newState] );
		switch ( result )
		{
		case ERROR_SUCCESS:
			if ( !pXDevice->active )
			{
				// just inserted
				OpenXDevice( pXDevice, userId );
				int openedPort = userId;
#ifdef _PS3
				if ( ( XBX_GetNumGameUsers() <= 1 ) && !ps3_joy_ss.GetBool() )
					openedPort = 0;
#endif
				PostEvent( IE_ControllerInserted, m_nLastSampleTick, openedPort );
			}

			// See if primary user has been set, and if so then block all other input
			// if ( pXDevice->userId == m_PrimaryUserId ||  m_PrimaryUserId == INVALID_USER_ID )
			{
				ReadXDevice( pXDevice );
				WriteToXDevice( pXDevice );
			}

			break;

		case ERROR_DEVICE_NOT_CONNECTED:
			if ( pXDevice->active )
			{
				// just removed
				int closedPort = pXDevice->userId;
				CloseXDevice( pXDevice );
				
#ifdef _X360
				if ( XBX_GetSlotByUserId( closedPort ) >= 0 )
#else
				if ( 1 )
#endif
				{
					// Controller unplugged - game needs to take action
					// Release buttons of the specific joystick that was unplugged
					ReleaseAllButtons( JOYSTICK_BUTTON_INTERNAL( closedPort, JOYSTICK_FIRST ), JOYSTICK_BUTTON_INTERNAL( closedPort + 1, JOYSTICK_FIRST ) - 1 );
					ZeroAnalogState( JOYSTICK_AXIS_INTERNAL( closedPort, JOYSTICK_FIRST_AXIS ), JOYSTICK_AXIS_INTERNAL( closedPort, JOYSTICK_FIRST_AXIS ) - 1 );
					memset( &m_appXKeys[closedPort][0], 0, XK_MAX_KEYS * sizeof(appKey_t) );

#ifdef _PS3
					if ( ( XBX_GetNumGameUsers() <= 1 ) && !ps3_joy_ss.GetBool() &&
						( closedPort + 1 == g_PS3_XInputInfo.m_iActiveSingleControllerIndex ) )
					{
						closedPort = 0;
						PostEvent( IE_ControllerUnplugged, m_nLastSampleTick, closedPort );
					}
#else
					PostEvent( IE_ControllerUnplugged, m_nLastSampleTick, closedPort );
#endif
				}
			}
			break;
		}
	}
}


#ifdef _PS3
static float g_ps3_flTimeStartButtonIdentificationMode = 0.0f;
void CInputSystem::SetPS3StartButtonIdentificationMode()
{
	g_ps3_flTimeStartButtonIdentificationMode = Plat_FloatTime();
}
#endif


//-----------------------------------------------------------------------------
//	Purpose: Post Xbox events, ignoring key repeats
//-----------------------------------------------------------------------------
void CInputSystem::PostXKeyEvent( int userId, xKey_t xKey, int nSample )
{
	AnalogCode_t	code	= ANALOG_CODE_LAST;
	float			value	= 0.f;

	// Map the physical controller slot to the split screen slot
#if defined( _GAMECONSOLE )
	int nMsgSlot = XBX_GetSlotByUserId( userId );
	#ifdef _PS3
	if ( ( XBX_GetNumGameUsers() <= 1 ) && !ps3_joy_ss.GetBool() )
	{
		// When we don't have splitscreen then any controller can
		// play and will be visible as controller #0
		nMsgSlot = 0;

		// In PS3 START button identification mode START key notification
		// is replaced with INACTIVE_START notification that can identify
		// controller that pressed the button
		if ( ( xKey == XK_BUTTON_START ) && ( ( Plat_FloatTime() - g_ps3_flTimeStartButtonIdentificationMode ) < 0.5f ) )
		{
			xKey = XK_BUTTON_INACTIVE_START;
			nMsgSlot = userId;
		}
	}
	#endif
	if ( nMsgSlot < 0 )
	{
		// special case, that if you press start on a controller we've marked inactive, switch it to an
		// XK_BUTTON_INACTIVE_START which you can handle joins from inactive controllers
		if ( xKey == XK_BUTTON_START )
		{
			xKey = XK_BUTTON_INACTIVE_START;
			nMsgSlot = userId;
		}
		else
		{
			return; // We are not listening to this controller (not signed in and assigned)
		}
	}
#else //defined( _GAMECONSOLE )
	int nMsgSlot = userId;
#endif //defined( _GAMECONSOLE )

	int nRemap = 0;

	switch ( userId )
	{
	case 0:
		nRemap = joy_remap_player_for_controller1.GetInt();
		break;
	case 1:
		nRemap = joy_remap_player_for_controller2.GetInt();
		break;
	case 3:
		nRemap = joy_remap_player_for_controller3.GetInt();
		break;
	case 4:
		nRemap = joy_remap_player_for_controller4.GetInt();
		break;
	}

	if ( nRemap != 0 )
	{
		nMsgSlot = nRemap - 1;
	}

	int nSampleThreshold = 0; 

	// Look for changes on the analog axes
	switch( xKey )
	{
	case XK_STICK1_LEFT:
	case XK_STICK1_RIGHT:
		{
			code = (AnalogCode_t)JOYSTICK_AXIS( nMsgSlot, JOY_AXIS_X );
			value = ( xKey == XK_STICK1_LEFT ) ? -nSample : nSample;
			nSampleThreshold = ( int )( JOYSTICK_ANALOG_BUTTON_THRESHOLD );
		}
		break;

	case XK_STICK1_UP:
	case XK_STICK1_DOWN:
		{
			code = (AnalogCode_t)JOYSTICK_AXIS( nMsgSlot, JOY_AXIS_Y );
			value = ( xKey == XK_STICK1_UP ) ? -nSample : nSample;
			nSampleThreshold = ( int )( JOYSTICK_ANALOG_BUTTON_THRESHOLD );
		}
		break;

	case XK_STICK2_LEFT:
	case XK_STICK2_RIGHT:
		{
			code = (AnalogCode_t)JOYSTICK_AXIS( nMsgSlot, JOY_AXIS_U );
			value = ( xKey == XK_STICK2_LEFT ) ? -nSample : nSample;
			nSampleThreshold = ( int )( JOYSTICK_ANALOG_BUTTON_THRESHOLD );
		}
		break;

	case XK_STICK2_UP:
	case XK_STICK2_DOWN:
		{
			code = (AnalogCode_t)JOYSTICK_AXIS( nMsgSlot, JOY_AXIS_R );
			value = ( xKey == XK_STICK2_UP ) ? -nSample : nSample;
			nSampleThreshold = ( int )( JOYSTICK_ANALOG_BUTTON_THRESHOLD );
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
	m_appXKeys[userId][xKey].sample = nSample;
	if ( nSample > nSampleThreshold )
	{
		m_appXKeys[userId][xKey].repeats++;
	}
	else
	{
		m_appXKeys[userId][xKey].repeats = 0;
		nSample = 0;
	}

	if ( m_appXKeys[userId][xKey].repeats > 1 )
	{
		// application cannot handle streaming keys
		// first keypress is the only edge trigger
		return;
	}

	// package the key
	ButtonCode_t buttonCode = XKeyToButtonCode( nMsgSlot, xKey );
	if ( nSample )
	{
		PostButtonPressedEvent( IE_ButtonPressed, m_nLastSampleTick, buttonCode, buttonCode );
	}
	else
	{
		PostButtonReleasedEvent( IE_ButtonReleased, m_nLastSampleTick, buttonCode, buttonCode );
	}
}


//-----------------------------------------------------------------------------
//	Purpose: Send force feedback to an Xbox controller
//-----------------------------------------------------------------------------
void CInputSystem::WriteToXDevice( xdevice_t* pXDevice )
{
	if ( pXDevice->pendingRumbleUpdate )
	{
		XINPUTSETSTATE( pXDevice->userId, &pXDevice->vibration );
		pXDevice->pendingRumbleUpdate = false;
	}
}

static int NormalizeStickValue_Cross( int nValue, int nThreshold, float flScale )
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

static void NormalizeStickValue_Square( int nX, int nY, int nThresholdX, int nThresholdY, int *pX, int *pY )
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

void CInputSystem::HandleXDeviceAxis( xdevice_t *pXDevice, int nAxisValue, xKey_t negativeKey, xKey_t positiveKey, int axisID )
{
	xKey_t key;

	// Queue stick axis push response
	if ( nAxisValue < 0 )
	{
		PostXKeyEvent( pXDevice->userId, negativeKey, -nAxisValue );
		key = negativeKey;
	}
	else if ( nAxisValue > 0 )
	{
		PostXKeyEvent( pXDevice->userId, positiveKey, nAxisValue );
		key = positiveKey;
	}
	else
	{
		key = XK_NULL;
	}

	if ( pXDevice->lastStickKeys[axisID] && pXDevice->lastStickKeys[axisID] != key )
	{
		// Queue stick axis release response
		PostXKeyEvent( pXDevice->userId, pXDevice->lastStickKeys[axisID], 0 );
	}
	pXDevice->lastStickKeys[axisID] = key;


}

//-----------------------------------------------------------------------------
//	Purpose: Queue input key events for a device
//-----------------------------------------------------------------------------
void CInputSystem::ReadXDevice( xdevice_t* pXDevice )
{
	XINPUT_STATE*	oldStatePtr;
	XINPUT_STATE*	newStatePtr;
	int				mask;
	int				buttons;
	int				sample;

	oldStatePtr = &pXDevice->states[pXDevice->newState ^ 1];
	newStatePtr = &pXDevice->states[pXDevice->newState];
	
	// forceful exit
	if ( newStatePtr->Gamepad.wButtons == ( XINPUT_GAMEPAD_START|XINPUT_GAMEPAD_BACK ) )
	{
		if ( !pXDevice->quitTimeout )
		{
			pXDevice->quitTimeout = GetTickCount();
		}
		else if ( GetTickCount() - pXDevice->quitTimeout > 2*1000 )
		{
			// mandatory 2sec hold
			pXDevice->quitTimeout = 0;
			ProcessEvent( WM_XREMOTECOMMAND, 0, (LPARAM)"quit_gameconsole" );
		}
	}
	else
	{
		// reset
		pXDevice->quitTimeout = 0;
	}

	// No changes if packet numbers match
	if ( oldStatePtr->dwPacketNumber == newStatePtr->dwPacketNumber )
		return;

	// digital events
	buttons = newStatePtr->Gamepad.wButtons ^ oldStatePtr->Gamepad.wButtons;
	if ( buttons )
	{
		// determine if dpad press is axial or diagonal combos
		bool bDpadIsAxial = IsPowerOfTwo( newStatePtr->Gamepad.wButtons & (XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT) );

		// determine digital difference - up or down?
		for ( int i = 0; i < sizeof( g_digitalXKeyTable )/sizeof( g_digitalXKeyTable[0] ); ++i )
		{
			mask = buttons & g_digitalXKeyTable[i].xinput;
			if ( !mask )
				continue;

			if ( mask & newStatePtr->Gamepad.wButtons )
			{
				// down event
				sample = XBX_MAX_BUTTONSAMPLE;
			}
			else
			{
				// up event
				sample = 0;
			}

			// due to rocker mechanics, allow only 1 of 4 behavior
			// the last down axial event trumps, preventing diagonals causing multiple events
			if ( mask & (XINPUT_GAMEPAD_DPAD_UP|XINPUT_GAMEPAD_DPAD_DOWN|XINPUT_GAMEPAD_DPAD_LEFT|XINPUT_GAMEPAD_DPAD_RIGHT) )
			{
				if ( !bDpadIsAxial )
				{
					// diagonal dpad event, discard any dpad event that isn't the lock
					if ( pXDevice->dpadLock && pXDevice->dpadLock != mask )
						continue;
				}
				else if ( sample )
				{
					// axial dpad down event, set the lock
					pXDevice->dpadLock = mask;
				}
			}

			PostXKeyEvent( pXDevice->userId, (xKey_t)g_digitalXKeyTable[i].xkey, sample );
		}
	}

	// analog events
	// queue left trigger axis analog response
	if ( newStatePtr->Gamepad.bLeftTrigger <= XINPUT_GAMEPAD_TRIGGER_THRESHOLD )
	{
		newStatePtr->Gamepad.bLeftTrigger = 0;	
	}
	sample = newStatePtr->Gamepad.bLeftTrigger;
	if ( sample != oldStatePtr->Gamepad.bLeftTrigger )
	{
		PostXKeyEvent( pXDevice->userId, XK_BUTTON_LTRIGGER, ( int )( sample * ( float )XBX_MAX_BUTTONSAMPLE/( float )XBX_MAX_ANALOGSAMPLE ) );
	}

	// queue right trigger axis analog response
	if ( newStatePtr->Gamepad.bRightTrigger <= XINPUT_GAMEPAD_TRIGGER_THRESHOLD )
	{
		newStatePtr->Gamepad.bRightTrigger = 0;	
	}
	sample = newStatePtr->Gamepad.bRightTrigger;
	if ( sample != oldStatePtr->Gamepad.bRightTrigger )
	{
		PostXKeyEvent( pXDevice->userId, XK_BUTTON_RTRIGGER, ( int )( sample * ( float )XBX_MAX_BUTTONSAMPLE/( float )XBX_MAX_ANALOGSAMPLE ) );
	}

	int nX1 = 0, nY1 = 0, nX2 = 0, nY2 = 0;

	extern ConVar joy_deadzone_mode;

	switch ( joy_deadzone_mode.GetInt() )
	{
	case JOYSTICK_DEADZONE_CROSS:
		nX1 = NormalizeStickValue_Cross( newStatePtr->Gamepad.sThumbLX, pXDevice->stickThreshold[STICK1_AXIS_X], pXDevice->stickScale[STICK1_AXIS_X] );
		nY1 = NormalizeStickValue_Cross( newStatePtr->Gamepad.sThumbLY, pXDevice->stickThreshold[STICK1_AXIS_Y], pXDevice->stickScale[STICK1_AXIS_Y] );
		nX2 = NormalizeStickValue_Cross( newStatePtr->Gamepad.sThumbRX, pXDevice->stickThreshold[STICK2_AXIS_X], pXDevice->stickScale[STICK2_AXIS_X] );
		nY2 = NormalizeStickValue_Cross( newStatePtr->Gamepad.sThumbRY, pXDevice->stickThreshold[STICK2_AXIS_Y], pXDevice->stickScale[STICK2_AXIS_Y] );
		break;
	case JOYSTICK_DEADZONE_SQUARE:
		NormalizeStickValue_Square( newStatePtr->Gamepad.sThumbLX, newStatePtr->Gamepad.sThumbLY, pXDevice->stickThreshold[STICK1_AXIS_X], pXDevice->stickThreshold[STICK1_AXIS_Y], &nX1, &nY1 );
		NormalizeStickValue_Square( newStatePtr->Gamepad.sThumbRX, newStatePtr->Gamepad.sThumbRY, pXDevice->stickThreshold[STICK2_AXIS_X], pXDevice->stickThreshold[STICK2_AXIS_Y], &nX2, &nY2 );
		break;
	default:
		UNREACHABLE();
	}

	HandleXDeviceAxis( pXDevice, nX1, XK_STICK1_LEFT, XK_STICK1_RIGHT, STICK1_AXIS_X );
	HandleXDeviceAxis( pXDevice, nY1, XK_STICK1_DOWN, XK_STICK1_UP, STICK1_AXIS_Y );
	HandleXDeviceAxis( pXDevice, nX2, XK_STICK2_LEFT, XK_STICK2_RIGHT, STICK2_AXIS_X );
	HandleXDeviceAxis( pXDevice, nY2, XK_STICK2_DOWN, XK_STICK2_UP, STICK2_AXIS_Y );

	// toggle the states
	pXDevice->newState ^= 1;
}

//-----------------------------------------------------------------------------
//	Purpose: Queues a left and right motor value for the Xbox controller
//-----------------------------------------------------------------------------
void CInputSystem::SetXDeviceRumble( float fLeftMotor, float fRightMotor, int userId )
{
	WORD wOldLeft, wOldRight;// Last values we sent
	WORD wNewLeft, wNewRight;// Values we're about to send.
	xdevice_t* pXDevice;

	if ( userId == INVALID_USER_ID )
		return;

	pXDevice = &m_XDevices[userId];

	// can only set rumble on active controllers
	if ( pXDevice->userId == INVALID_USER_ID )
		return;

	wNewLeft = ( WORD )( XBX_MAX_MOTOR_SPEED * fLeftMotor );
	wNewRight = ( WORD )( XBX_MAX_MOTOR_SPEED * fRightMotor );

	if ( wNewLeft > XBX_MAX_MOTOR_SPEED )
		wNewLeft = XBX_MAX_MOTOR_SPEED;

	if ( wNewRight > XBX_MAX_MOTOR_SPEED )
		wNewRight = XBX_MAX_MOTOR_SPEED;

	wOldLeft = pXDevice->vibration.wLeftMotorSpeed;
	wOldRight = pXDevice->vibration.wRightMotorSpeed;

	if ( wNewLeft != wOldLeft || wNewRight != wOldRight )
	{
		pXDevice->vibration.wLeftMotorSpeed = wNewLeft;
		pXDevice->vibration.wRightMotorSpeed = wNewRight;
		pXDevice->pendingRumbleUpdate = true;
	}
}
