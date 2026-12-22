#import <CoreHaptics/CoreHaptics.h>
#import <GameController/GameController.h>
#import <IOKit/hid/IOHIDLib.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include "gamepad_osx.h"

namespace
{
	std::atomic<bool> changed{false};
	id connected, disconnected;

	struct HapticMotor
	{
		CHHapticEngine *engine = nil;
		id<CHHapticPatternPlayer> player = nil;
		std::shared_ptr<std::atomic<bool>> resetFlag = std::make_shared<std::atomic<bool>>( false );
		bool started = false;
		bool playing = false;
		float currentIntensity = 0.0f;

		void ReleasePlayer()
		{
			if ( player )
			{
				if ( playing )
					[player stopAtTime:CHHapticTimeImmediate error:nil];
#if !__has_feature(objc_arc)
				[player release];
#endif
				player = nil;
			}
			playing = false;
			currentIntensity = 0.0f;
		}

		void Stop()
		{
			if ( player && playing )
				[player stopAtTime:CHHapticTimeImmediate error:nil];
			playing = false;
			currentIntensity = 0.0f;
		}

		void Destroy()
		{
			ReleasePlayer();
			if ( engine )
			{
				engine.resetHandler = ^{};
				engine.stoppedHandler = ^(CHHapticEngineStoppedReason) {};
				[engine stopWithCompletionHandler:nil];
#if !__has_feature(objc_arc)
				[engine release];
#endif
				engine = nil;
			}
			started = false;
		}

		void Apply( GCDeviceHaptics *deviceHaptics, GCHapticsLocality locality, float sharpness, float intensity )
		{
			intensity = std::max( 0.0f, std::min( 1.0f, intensity ) );

			if ( resetFlag->exchange( false ) )
			{
				ReleasePlayer();
				started = false;
			}

			if ( intensity <= 0.0f )
			{
				Stop();
				return;
			}

			if ( playing && std::fabs( intensity - currentIntensity ) < 0.005f )
				return;

			if ( !engine )
			{
				engine = [deviceHaptics createEngineWithLocality:locality];
				if ( !engine )
					return;
#if !__has_feature(objc_arc)
				[engine retain];
#endif
				std::shared_ptr<std::atomic<bool>> flag = resetFlag;
				engine.resetHandler = ^{ flag->store( true ); };
				engine.stoppedHandler = ^(CHHapticEngineStoppedReason) { flag->store( true ); };
			}

			NSError *error = nil;
			if ( !started )
			{
				if ( ![engine startAndReturnError:&error] )
					return;
				started = true;
			}

			if ( !player )
			{
				CHHapticEventParameter *intensityParam =
					[[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticIntensity value:1.0f];
				CHHapticEventParameter *sharpnessParam =
					[[CHHapticEventParameter alloc] initWithParameterID:CHHapticEventParameterIDHapticSharpness value:sharpness];
				CHHapticEvent *event =
					[[CHHapticEvent alloc] initWithEventType:CHHapticEventTypeHapticContinuous
						parameters:@[intensityParam, sharpnessParam]
						relativeTime:0
						duration:GCHapticDurationInfinite];
				CHHapticPattern *pattern =
					[[CHHapticPattern alloc] initWithEvents:@[event] parameters:@[] error:&error];
				// Use standard CHHapticPatternPlayer; gamecontrollerd.haptics rejects
				// createAdvancedPlayerWithPattern: on macOS with NSCocoaErrorDomain 4097.
				id<CHHapticPatternPlayer> created =
					pattern ? [engine createPlayerWithPattern:pattern error:&error] : nil;
#if !__has_feature(objc_arc)
				if ( created ) [created retain];
				[pattern release];
				[event release];
				[sharpnessParam release];
				[intensityParam release];
#endif
				if ( !created )
					return;
				player = created;
			}

			if ( !playing )
			{
				if ( ![player startAtTime:CHHapticTimeImmediate error:&error] )
				{
					ReleasePlayer();
					started = false;
					return;
				}
				playing = true;
			}

			CHHapticDynamicParameter *dynamicIntensity =
				[[CHHapticDynamicParameter alloc] initWithParameterID:CHHapticDynamicParameterIDHapticIntensityControl
					value:intensity
					relativeTime:0];
			BOOL ok = [player sendParameters:@[dynamicIntensity] atTime:CHHapticTimeImmediate error:&error];
#if !__has_feature(objc_arc)
			[dynamicIntensity release];
#endif
			if ( ok )
				currentIntensity = intensity;
			else
			{
				ReleasePlayer();
				started = false;
			}
		}
	};

	struct OSXGamepadHaptics
	{
		bool dualMotor = false;
		HapticMotor left;
		HapticMotor right;
		HapticMotor fallback;

		void Stop()
		{
			left.Stop();
			right.Stop();
			fallback.Stop();
		}

		void Destroy()
		{
			left.Destroy();
			right.Destroy();
			fallback.Destroy();
		}
	};
}

void StartOSXGamepads()
{
	StopOSXGamepads();

	NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
	void (^notify)(NSNotification *) = ^(NSNotification *) { changed.store( true ); };
	connected = [center addObserverForName:GCControllerDidConnectNotification object:nil queue:nil usingBlock:notify];
	disconnected = [center addObserverForName:GCControllerDidDisconnectNotification object:nil queue:nil usingBlock:notify];
#if !__has_feature(objc_arc)
	[connected retain];
	[disconnected retain];
#endif
}

void StopOSXGamepads()
{
	NSNotificationCenter *center = NSNotificationCenter.defaultCenter;
	if ( connected ) [center removeObserver:connected];
	if ( disconnected ) [center removeObserver:disconnected];
#if !__has_feature(objc_arc)
	[connected release];
	[disconnected release];
#endif
	connected = disconnected = nil;
	changed.store( false );
}

bool OSXGamepadsChanged()
{
	return changed.exchange( false );
}

int CopyOSXGamepads( void **pads, int capacity )
{
	int count = 0;
	@autoreleasepool
	{
		for ( GCController *controller in GCController.controllers )
		{
			if ( count == capacity ) break;
			if ( controller.extendedGamepad )
				pads[count++] = (void *)CFRetain( (__bridge CFTypeRef)controller );
		}
	}
	return count;
}

bool IsPlayStationGamepad( void *pad )
{
	GCController *controller = (__bridge GCController *)pad;
	return [controller.extendedGamepad isKindOfClass:[GCDualSenseGamepad class]] ||
		[controller.extendedGamepad isKindOfClass:[GCDualShockGamepad class]];
}

bool IsOSXGamepadHIDService( unsigned int service, void *const *pads, int padCount )
{
	if ( !service )
		return false;

	@autoreleasepool
	{
		IOHIDDeviceRef hid = IOHIDDeviceCreate( kCFAllocatorDefault, static_cast<io_service_t>( service ) );
		if ( !hid )
			return false;

		bool supported = [GCController supportsHIDDevice:hid] != NO;
		if ( !supported )
		{
			// AppleSyntheticGameController creates virtual Xbox 360 HID devices
			// (e.g. "GamePad-1") with GCSyntheticDevice=1 and supportsHIDDevice:NO.
			CFTypeRef synthetic = IOHIDDeviceGetProperty( hid, CFSTR( "GCSyntheticDevice" ) );
			if ( synthetic && CFGetTypeID( synthetic ) == CFNumberGetTypeID() )
			{
				long value = 0;
				if ( CFNumberGetValue( (CFNumberRef)synthetic, kCFNumberLongType, &value ) && value != 0 )
					supported = true;
			}
			if ( !supported )
			{
				CFTypeRef virt = IOHIDDeviceGetProperty( hid, CFSTR( "HIDVirtualDevice" ) );
				if ( virt && CFGetTypeID( virt ) == CFNumberGetTypeID() )
				{
					long value = 0;
					if ( CFNumberGetValue( (CFNumberRef)virt, kCFNumberLongType, &value ) && value != 0 )
						supported = true;
				}
			}
		}
		if ( !supported && padCount > 0 )
		{
			// Synthetic HID interfaces published by GameController can share the
			// active controller's product name while reporting supportsHIDDevice:NO.
			CFTypeRef product = IOHIDDeviceGetProperty( hid, CFSTR( kIOHIDProductKey ) );
			if ( product && CFGetTypeID( product ) == CFStringGetTypeID() )
			{
				NSString *productName = (__bridge NSString *)product;
				for ( int i = 0; i < padCount; ++i )
				{
					GCController *controller = (__bridge GCController *)pads[i];
					if ( controller.vendorName && [controller.vendorName isEqualToString:productName] )
					{
						supported = true;
						break;
					}
				}
			}
		}
		CFRelease( hid );
		return supported;
	}
}

void ReadOSXGamepad( void *pad, OSXGamepadState &state )
{
	@autoreleasepool
	{
		GCExtendedGamepad *p = [(__bridge GCController *)pad extendedGamepad];
		state = {
			{ p.buttonA.pressed != NO, p.buttonB.pressed != NO, p.buttonX.pressed != NO, p.buttonY.pressed != NO,
			  p.leftShoulder.pressed != NO, p.rightShoulder.pressed != NO, p.buttonOptions.pressed != NO,
			  p.buttonMenu.pressed != NO, p.leftThumbstickButton.pressed != NO, p.rightThumbstickButton.pressed != NO },
			{ p.dpad.up.pressed != NO, p.dpad.right.pressed != NO, p.dpad.down.pressed != NO, p.dpad.left.pressed != NO },
			p.leftThumbstick.xAxis.value, -p.leftThumbstick.yAxis.value,
			p.rightThumbstick.xAxis.value, -p.rightThumbstick.yAxis.value,
			p.leftTrigger.value, p.rightTrigger.value
		};
	}
}

void SetOSXGamepadRumble( void *pad, void **hapticsSlot, float leftMotor, float rightMotor )
{
	if ( !pad || !hapticsSlot )
		return;

	leftMotor = std::max( 0.0f, std::min( 1.0f, leftMotor ) );
	rightMotor = std::max( 0.0f, std::min( 1.0f, rightMotor ) );

	OSXGamepadHaptics *state = static_cast<OSXGamepadHaptics *>( *hapticsSlot );
	if ( leftMotor <= 0.0f && rightMotor <= 0.0f )
	{
		if ( state )
			state->Stop();
		return;
	}

	@autoreleasepool
	{
		GCController *controller = (__bridge GCController *)pad;
		GCDeviceHaptics *deviceHaptics = controller.haptics;
		if ( !deviceHaptics )
			return;

		if ( !state )
		{
			state = new OSXGamepadHaptics();
			NSSet<GCHapticsLocality> *localities = deviceHaptics.supportedLocalities;
			state->dualMotor = [localities containsObject:GCHapticsLocalityLeftHandle] &&
				[localities containsObject:GCHapticsLocalityRightHandle];
			*hapticsSlot = state;
		}

		if ( state->dualMotor )
		{
			// Low-frequency heavy rumble on the left handle, high-frequency on the right.
			state->left.Apply( deviceHaptics, GCHapticsLocalityLeftHandle, 0.2f, leftMotor );
			state->right.Apply( deviceHaptics, GCHapticsLocalityRightHandle, 0.8f, rightMotor );
		}
		else
		{
			float combined = std::max( leftMotor, rightMotor );
			state->fallback.Apply( deviceHaptics, GCHapticsLocalityDefault, 0.4f, combined );
		}
	}
}

void StopOSXGamepadRumble( void *haptics )
{
	if ( !haptics )
		return;

	@autoreleasepool
	{
		static_cast<OSXGamepadHaptics *>( haptics )->Stop();
	}
}

void DestroyOSXGamepadHaptics( void **hapticsSlot )
{
	if ( !hapticsSlot || !*hapticsSlot )
		return;

	@autoreleasepool
	{
		OSXGamepadHaptics *state = static_cast<OSXGamepadHaptics *>( *hapticsSlot );
		state->Destroy();
		delete state;
		*hapticsSlot = nullptr;
	}
}
