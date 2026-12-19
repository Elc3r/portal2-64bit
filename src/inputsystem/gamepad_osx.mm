#import <GameController/GameController.h>
#include <atomic>
#include "gamepad_osx.h"

namespace
{
	std::atomic<bool> changed{false};
	id connected, disconnected;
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
