#pragma once

#include <cmath>
#include "controllerglyphs_osx.h"
#include "gamepad_osx.h"

namespace OSXGamepadHelpers
{
	inline float ClampDeadzone( float deadzone )
	{
		if ( deadzone < 0.0f ) return 0.0f;
		if ( deadzone > 0.99f ) return 0.99f;
		return deadzone;
	}

	// Rescale an axis smoothly from [deadzone, 1] to [0, 1] to avoid a jump past the deadzone.
	inline float NormalizeAxisCross( float value, float deadzone )
	{
		deadzone = ClampDeadzone( deadzone );
		float mag = std::fabs( value );
		if ( mag <= deadzone )
			return 0.0f;
		float scaled = ( mag - deadzone ) / ( 1.0f - deadzone );
		if ( scaled > 1.0f )
			scaled = 1.0f;
		return value < 0.0f ? -scaled : scaled;
	}

	// Match XInput's JOYSTICK_DEADZONE_CROSS / JOYSTICK_DEADZONE_SQUARE behavior.
	inline void NormalizeStick( float rawX, float rawY, float deadzone, int mode, float &outX, float &outY )
	{
		deadzone = ClampDeadzone( deadzone );
		if ( mode == JOYSTICK_DEADZONE_SQUARE )
		{
			if ( std::fabs( rawX ) <= deadzone && std::fabs( rawY ) <= deadzone )
			{
				outX = 0.0f;
				outY = 0.0f;
			}
			else
			{
				outX = rawX;
				outY = rawY;
			}
			return;
		}

		outX = NormalizeAxisCross( rawX, deadzone );
		outY = NormalizeAxisCross( rawY, deadzone );
	}

	// Match XINPUT_GAMEPAD_TRIGGER_THRESHOLD (30 / 255).
	inline float NormalizeTrigger( float value )
	{
		const float kTriggerThreshold = 30.0f / 255.0f;
		if ( value <= kTriggerThreshold )
			return 0.0f;
		float scaled = ( value - kTriggerThreshold ) / ( 1.0f - kTriggerThreshold );
		return scaled > 1.0f ? 1.0f : scaled;
	}

	// Match XInput's axial D-pad lock unless diagonal POV is explicitly enabled.
	inline unsigned int FilterDpadMask( unsigned int rawMask, bool diagonalEnabled, unsigned int &dpadLock )
	{
		rawMask &= 0xFu;
		if ( diagonalEnabled )
		{
			dpadLock = 0;
			return rawMask;
		}
		if ( rawMask == 0 )
		{
			dpadLock = 0;
			return 0;
		}
		if ( ( rawMask & ( rawMask - 1u ) ) == 0 )
		{
			dpadLock = rawMask;
			return rawMask;
		}
		if ( dpadLock & rawMask )
			return dpadLock;

		unsigned int chosen = rawMask & ( 0u - rawMask );
		dpadLock = chosen;
		return chosen;
	}

	// Compute which native macOS slots are duplicated by active Steam Input SIAPI controllers.
	// PlayStation Steam Input pads match native PlayStation pads first so a mixed
	// Steam-Input DualSense + native Xbox setup keeps the Xbox pad active.
	inline void ComputeSuppressedNativeSlots(
		const bool *nativeActive, const bool *nativePlayStation, int nativeCapacity,
		const bool *steamSIAPIActive, const int *steamInputTypes, int steamCount,
		bool *outSuppressed )
	{
		for ( int i = 0; i < nativeCapacity; ++i )
			outSuppressed[i] = false;

		int steamPS = 0;
		int steamOther = 0;
		for ( int i = 0; i < steamCount; ++i )
		{
			if ( !steamSIAPIActive[i] )
				continue;
			if ( !COSXControllerGlyphs::MayDuplicateNativeGamepad( steamInputTypes[i] ) )
				continue;
			if ( COSXControllerGlyphs::IsPlayStationType( steamInputTypes[i] ) )
				++steamPS;
			else
				++steamOther;
		}

		for ( int i = 0; i < nativeCapacity && steamPS > 0; ++i )
		{
			if ( nativeActive[i] && nativePlayStation[i] )
			{
				outSuppressed[i] = true;
				--steamPS;
			}
		}

		for ( int i = 0; i < nativeCapacity && steamOther > 0; ++i )
		{
			if ( nativeActive[i] && !nativePlayStation[i] && !outSuppressed[i] )
			{
				outSuppressed[i] = true;
				--steamOther;
			}
		}

		for ( int i = 0; i < nativeCapacity && steamOther > 0; ++i )
		{
			if ( nativeActive[i] && !outSuppressed[i] )
			{
				outSuppressed[i] = true;
				--steamOther;
			}
		}
	}

	inline bool HasGamepadActivity( const OSXGamepadState &pad, float deadzone )
	{
		for ( int i = 0; i < 10; ++i )
		{
			if ( pad.buttons[i] )
				return true;
		}
		for ( int i = 0; i < 4; ++i )
		{
			if ( pad.dpad[i] )
				return true;
		}
		const float kTriggerThreshold = 30.0f / 255.0f;
		if ( pad.leftTrigger > kTriggerThreshold || pad.rightTrigger > kTriggerThreshold )
			return true;

		deadzone = ClampDeadzone( deadzone );
		return std::fabs( pad.leftX ) > deadzone || std::fabs( pad.leftY ) > deadzone ||
			std::fabs( pad.rightX ) > deadzone || std::fabs( pad.rightY ) > deadzone;
	}

	// Match PS3 single-player handoff (CELL_PAD_ACTIVE_CONTROL_TIME = 0.2s):
	// any connected gamepad can take over slot 0 once the current owner is idle
	// for 0.2s or disconnects, while keeping two controllers from fighting.
	inline int SelectActiveSingleSlot(
		int currentSlot, double &lastInputTime, double now,
		const bool *validSlots, const bool *activeInput, int capacity )
	{
		const double kActiveControlTime = 0.2;
		const bool currentValid = currentSlot >= 0 && currentSlot < capacity && validSlots[currentSlot];

		if ( currentValid )
		{
			if ( activeInput[currentSlot] )
			{
				lastInputTime = now;
				return currentSlot;
			}
			if ( now - lastInputTime >= kActiveControlTime )
			{
				for ( int i = 0; i < capacity; ++i )
				{
					if ( i != currentSlot && validSlots[i] && activeInput[i] )
					{
						lastInputTime = now;
						return i;
					}
				}
			}
			return currentSlot;
		}

		for ( int i = 0; i < capacity; ++i )
		{
			if ( validSlots[i] && activeInput[i] )
			{
				lastInputTime = now;
				return i;
			}
		}
		for ( int i = 0; i < capacity; ++i )
		{
			if ( validSlots[i] )
				return i;
		}
		return -1;
	}
}
