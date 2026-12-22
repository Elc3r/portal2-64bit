#pragma once

// Keep GameController.framework, CoreHaptics and Objective-C types out of the Source headers.
struct OSXGamepadState
{
	bool buttons[10]; // A, B, X, Y, shoulders, back, start, thumbstick clicks
	bool dpad[4];     // up, right, down, left
	float leftX, leftY, rightX, rightY, leftTrigger, rightTrigger;
};

void StartOSXGamepads();
void StopOSXGamepads();
bool OSXGamepadsChanged();
int CopyOSXGamepads( void **pads, int capacity );
bool IsPlayStationGamepad( void *pad );
bool IsOSXGamepadHIDService( unsigned int service, void *const *pads, int padCount );
void ReadOSXGamepad( void *pad, OSXGamepadState &state );
void SetOSXGamepadRumble( void *pad, void **haptics, float leftMotor, float rightMotor );
void StopOSXGamepadRumble( void *haptics );
void DestroyOSXGamepadHaptics( void **haptics );
