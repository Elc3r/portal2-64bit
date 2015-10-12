//=========== Copyright Valve Corporation, All rights reserved. ===============//
//
// Purpose: 
//=============================================================================//



#include "tier0/platform.h"
#include "tier1/interface.h"
#include "tier1/utlflags.h"
#include "mathlib/mathlib.h"
#include "winlite.h"
#include "steam/steam_api.h"


//extern class CSteamAPIContext *steamapicontext;


/*
typedef enum
{
	SK_NULL,
	SK_BUTTON_A,
	SK_BUTTON_B,
	SK_BUTTON_X,
	SK_BUTTON_Y,
	SK_BUTTON_UP,
	SK_BUTTON_RIGHT,
	SK_BUTTON_DOWN,
	SK_BUTTON_LEFT,
	SK_BUTTON_LEFT_BUMPER,
	SK_BUTTON_RIGHT_BUMPER,
	SK_BUTTON_LEFT_TRIGGER,
	SK_BUTTON_RIGHT_TRIGGER,
	SK_BUTTON_LEFT_GRIP,
	SK_BUTTON_RIGHT_GRIP,
	SK_BUTTON_LPAD_TOUCH,
	SK_BUTTON_RPAD_TOUCH,
	SK_BUTTON_LPAD_CLICK,
	SK_BUTTON_RPAD_CLICK,
	SK_BUTTON_LPAD_UP,
	SK_BUTTON_LPAD_RIGHT,
	SK_BUTTON_LPAD_DOWN,
	SK_BUTTON_LPAD_LEFT,
	SK_BUTTON_RPAD_UP, 
	SK_BUTTON_RPAD_RIGHT, 
	SK_BUTTON_RPAD_DOWN, 
	SK_BUTTON_RPAD_LEFT, 
	SK_BUTTON_SELECT, 
	SK_BUTTON_START, 
	SK_BUTTON_STEAM, 
	SK_BUTTON_INACTIVE_START, 
	SK_MAX_KEYS,
} sKey_t;

enum ESteamPadAxis
{
	LEFTPAD_AXIS_X,
	LEFTPAD_AXIS_Y,
	RIGHTPAD_AXIS_X,
	RIGHTPAD_AXIS_Y,
	LEFT_TRIGGER_AXIS,
	RIGHT_TRIGGER_AXIS,
	GYRO_AXIS_PITCH,
	GYRO_AXIS_ROLL,
	GYRO_AXIS_YAW,
	MAX_STEAMPADAXIS
};


//
// Handles getting data from a connected steam controller
//
class CSteamGameController
{
public:
	CSteamGameController();
	~CSteamGameController();
	void RunFrame();
	void Shutdown();

	uint32 GetNumGamepadsConnected();

//	void SetSteamPadButtonsToTreatAsMouse( uint64 buttonMask ) { m_ulButtonsToTreatAsMouse = buttonMask; }

	// return true if the gamepad had input since you last asked
// 	bool BHadGamepadInput()
// 	{
// 		bool bInput = m_bHadGamepadInput;
// 		m_bHadGamepadInput = false;
// 		return bInput;
// 	}

// 	bool BWasSteamControllerUsedThisSession()
// 	{
// 		return m_bGamepadUsedThisSession;
// 	}

// 	bool BWasSteamControllerConnectedThisSession()
// 	{
// 		return m_bGamepadConnectedThisSession;
// 	}

// 	bool BIsFingerDownOnSteamControllerRightPad()
// 	{
// 		if(  m_iIndexForLastPress != -1 )
// 		{
// 			return m_Device[m_iIndexForLastPress].m_flRightFingerDownTime > 0.000001f;
// 		}
// 		return false;
// 	}

//	float GetLastUserIDAssignment() { return m_flLastUserIDAssignment; }

	void PulseHapticOnActiveController( ESteamControllerPad ePad, unsigned short durationMicroSec );

	bool InitializeSteamControllers( void );

	const char *PchGamePadName()
	{
		return "Steam Controller";
	}

#ifdef DBGFLAG_VALIDATE
	//void Validate( CValidator &validator, const tchar *pchName );
#endif
private:


	void ReadSteamController( int iIndex, SteamControllerState_t &state );
	void HandleDeviceAxis( int iIndex, int nAxisValue, sKey_t negativeKey, sKey_t positiveKey, ESteamPadAxis axisID );
	void PostKeyEvent( int iIndex, sKey_t sKey, int nSample );
	//bool PerformSteamControllerSwipeMove( Vector vecPadPosition, float flFingerDownTime );
	const int GetSteamPadDeadZone( ESteamPadAxis axis );

	struct appKey_t
	{
		appKey_t() { repeats = sample = 0; flLastInput = 0.0f; flFirstInput = 0.0f; }
		int repeats;
		int	sample;
		float flLastInput;
		float flFirstInput;
	};

	struct steampad_t
	{
		steampad_t() : m_vecRightDoubleTapStartPos( 0.0f, 0.0f ), m_vecLeftDoubleTapStartPos( 0.0f, 0.0f )
		{ 
			active = false; 
			memset( lastAnalogKeys, 0, sizeof( lastAnalogKeys ) );
			m_vecInitialLeftPos.x = 0;
			m_vecInitialLeftPos.y = 0;
			m_vecInitialRightPos.x = 0;
			m_vecInitialRightPos.y = 0;
			m_flLeftFingerDownTime = 0.0f;
			m_flRightFingerDownTime = 0.0f;
			m_flLeftFingerDoubleTapStart = 0.0f;
			m_flRightFingerDoubleTapStart = 0.0f;
			m_unLeftTapCount = 0;
			m_unRightTapCount = 0;

			m_iLastUpdatedRightPadPos = -1;
			for( int i=0; i<Q_ARRAYSIZE(m_vecRecentRightPadPos); ++i )
			{
				m_vecRecentRightPadPos[i].m_bIsValid = false;
				m_vecRecentRightPadPos[i].m_vec.x = 0.0f;
				m_vecRecentRightPadPos[i].m_vec.y = 0.0f;
			}

		}
		bool				active;
		
		float				m_flLeftFingerDownTime;
		float				m_flRightFingerDownTime;
		Vector2D			m_vecInitialLeftPos;
		Vector2D			m_vecInitialRightPos;

		float				m_flLeftFingerDoubleTapStart;
		float				m_flRightFingerDoubleTapStart;
		Vector2D			m_vecLeftDoubleTapStartPos;
		Vector2D			m_vecRightDoubleTapStartPos;
		uint32				m_unLeftTapCount;
		uint32				m_unRightTapCount;

		int					m_iLastUpdatedRightPadPos;

		struct LastPadPosData_t
		{
			bool m_bIsValid;
			Vector2D m_vec;
		};
		LastPadPosData_t			m_vecRecentRightPadPos[6];

		sKey_t				lastAnalogKeys[MAX_STEAMPADAXIS];
		appKey_t			m_appSKeys[ SK_MAX_KEYS ];
	};

	steampad_t m_Device[MAX_STEAM_CONTROLLERS];

	uint32 m_unNumConnected;


// 	Vector m_vSteamControllerLeftPadPos;
// 	Vector m_vSteamControllerLeftPadPosPrev;
// 	Vector m_vSteamControllerMomemtum;
// 	Vector m_vSteamControllerCurrentPos;
// 	float m_flSteamControllerPrevTime;
// 	float m_flSteamControllerLastBoundaryTime;

//	IUIInput *m_pInputParent;



//	bool m_bHadGamepadInput;
//	bool m_bGamepadConnectedThisSession; // true if we detected a gamepad at all during execution
//	bool m_bGamepadUsedThisSession; // true if a gamepad was used for input for any period during this execution

//	int m_iIndexForLastPress;
//	float m_flLastUserIDAssignment;

//	uint64 m_ulButtonsToTreatAsMouse;
};
*/