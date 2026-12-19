#pragma once

// Keep GameController.framework and Objective-C types out of the Source headers.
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
void ReadOSXGamepad( void *pad, OSXGamepadState &state );
