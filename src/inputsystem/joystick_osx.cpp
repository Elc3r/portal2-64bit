//===== Copyright (c) 1996-2005, Valve Corporation, All rights reserved. ======//
//
// Purpose: OSX Joystick implementation for inputsystem.dll
//
//===========================================================================//

#include <mach/mach.h>
#include <mach/mach_error.h>

/* For force feedback testing. */
#include "inputsystem.h"
#if defined( PLATFORM_64BITS )
#include "gamepad_osx.h"
#endif
#include "tier1/convar.h"


// NOTE: This has to be the last file included!
#include "tier0/memdbgon.h"

ConVar joy_axisbutton_threshold( "joy_axisbutton_threshold", "0.3", FCVAR_ARCHIVE, "Analog axis range before a button press is registered." );
ConVar joy_axis_deadzone( "joy_axis_deadzone", "0.2", FCVAR_ARCHIVE, "Dead zone near the zero point to not report movement." );

// Drain each iterator to arm its next notification. Defer device changes to
// PollInputState so a run-loop callback cannot invalidate a joystick mid-poll.
static void HIDDevicesChanged( void *context, io_iterator_t iterator )
{
	while ( io_object_t device = IOIteratorNext( iterator ) )
	{
		IOObjectRelease( device );
		*static_cast<bool *>( context ) = true;
	}
}

void CInputSystem::InitializeJoysticks()
{
	if ( CommandLine()->FindParm( "-nojoy" ) )
		return;

	m_HIDPort = IONotificationPortCreate( kIOMasterPortDefault );
	if ( m_HIDPort &&
		IOServiceAddMatchingNotification( m_HIDPort, kIOFirstMatchNotification, IOServiceMatching( kIOHIDDeviceKey ),
			HIDDevicesChanged, &m_bHIDChanged, &m_HIDAdded ) == KERN_SUCCESS &&
		IOServiceAddMatchingNotification( m_HIDPort, kIOTerminatedNotification, IOServiceMatching( kIOHIDDeviceKey ),
			HIDDevicesChanged, &m_bHIDChanged, &m_HIDRemoved ) == KERN_SUCCESS )
	{
		HIDDevicesChanged( &m_bHIDChanged, m_HIDAdded );
		HIDDevicesChanged( &m_bHIDChanged, m_HIDRemoved );
		CFRunLoopAddSource( CFRunLoopGetMain(), IONotificationPortGetRunLoopSource( m_HIDPort ), kCFRunLoopCommonModes );
	}
	else
	{
		Warning( "HID notifications unavailable, using startup joystick list.\n" );
		ShutdownJoysticks();
	}
#if defined( PLATFORM_64BITS )
	StartOSXGamepads();
#endif
	RefreshJoysticks();
}

void CInputSystem::ShutdownJoysticks()
{
#if defined( PLATFORM_64BITS )
	StopOSXGamepads();
#endif
	if ( m_HIDAdded ) IOObjectRelease( m_HIDAdded );
	if ( m_HIDRemoved ) IOObjectRelease( m_HIDRemoved );
	if ( m_HIDPort ) IONotificationPortDestroy( m_HIDPort );
	m_HIDAdded = m_HIDRemoved = IO_OBJECT_NULL;
	m_HIDPort = nullptr;
	m_bHIDChanged = false;
	for ( int i = 0; i < m_nJoystickCount; ++i )
	{
		if ( m_nControllerType[i] == INPUT_TYPE_X360 )
			m_nControllerType[i] = INPUT_TYPE_GENERIC_JOYSTICK;
		EnableJoystickInput( i, false );
		HIDDisposeDevice( m_pJoystickInfo[i] );
	}
	m_nJoystickCount = 0;
	m_bXController = false;
}

static long HIDNumber( CFDictionaryRef properties, CFStringRef key )
{
	CFNumberRef value = (CFNumberRef)CFDictionaryGetValue( properties, key );
	long number = 0;
	if ( value && CFGetTypeID( value ) == CFNumberGetTypeID() )
		CFNumberGetValue( value, kCFNumberLongType, &number );
	return number;
}

static bool IsJoystickUsage( long page, long usage )
{
	return page == kHIDPage_GenericDesktop && ( usage == kHIDUsage_GD_Joystick ||
		usage == kHIDUsage_GD_GamePad || usage == kHIDUsage_GD_MultiAxisController );
}

static bool IsJoystick( CFDictionaryRef properties )
{
	// Opening an arbitrary HID interface can synchronously ask macOS for
	// input monitoring access. Identify game controllers before opening.
	long page = HIDNumber( properties, CFSTR(kIOHIDPrimaryUsagePageKey) );
	long usage = HIDNumber( properties, CFSTR(kIOHIDPrimaryUsageKey) );
	if ( !page || !usage )
	{
		CFArrayRef elements = (CFArrayRef)CFDictionaryGetValue( properties, CFSTR(kIOHIDElementKey) );
		if ( elements && CFGetTypeID( elements ) == CFArrayGetTypeID() )
		{
			for ( CFIndex i = 0; i < CFArrayGetCount( elements ); ++i )
			{
				CFDictionaryRef element = (CFDictionaryRef)CFArrayGetValueAtIndex( elements, i );
				if ( CFGetTypeID( element ) != CFDictionaryGetTypeID() ) continue;
				page = HIDNumber( element, CFSTR(kIOHIDElementUsagePageKey) );
				usage = HIDNumber( element, CFSTR(kIOHIDElementUsageKey) );
				if ( IsJoystickUsage( page, usage ) ) break;
			}
		}
	}
	return IsJoystickUsage( page, usage );
}

void CInputSystem::RefreshJoysticks()
{
	m_bHIDChanged = false;
	io_iterator_t devices = IO_OBJECT_NULL;
	if ( IOServiceGetMatchingServices( kIOMasterPortDefault, IOServiceMatching( kIOHIDDeviceKey ), &devices ) != KERN_SUCCESS )
		return;

	// Ignore unrelated HID changes without interrupting active controllers.
	io_service_t controllers[MAX_JOYSTICKS];
	CFMutableDictionaryRef properties[MAX_JOYSTICKS];
	void *pads[MAX_JOYSTICKS] = {};
	int padCount = 0;
#if defined( PLATFORM_64BITS )
	padCount = CopyOSXGamepads( pads, MAX_JOYSTICKS );
#endif
	int count = padCount;
	bool changed = false;
	for ( int i = 0; i < padCount; ++i )
		if ( i >= m_nJoystickCount || pads[i] != m_pJoystickInfo[i].m_Gamepad )
			changed = true;
	while ( count < MAX_JOYSTICKS )
	{
		io_service_t device = IOIteratorNext( devices );
		if ( !device ) break;
		CFMutableDictionaryRef props = nullptr;
		if ( IORegistryEntryCreateCFProperties( device, &props, kCFAllocatorDefault, 0 ) == KERN_SUCCESS &&
			props && IsJoystick( props ) &&
			// A macOS gamepad can also expose raw and synthetic HID interfaces.
			!( padCount && HIDNumber( props, CFSTR(kIOHIDPrimaryUsageKey) ) == kHIDUsage_GD_GamePad ) )
		{
			controllers[count] = device;
			properties[count] = props;
			if ( count >= m_nJoystickCount || m_pJoystickInfo[count].m_Gamepad || !IOObjectIsEqualTo( device, m_pJoystickInfo[count].m_HIDService ) )
				changed = true;
			++count;
		}
		else
		{
			if ( props ) CFRelease( props );
			IOObjectRelease( device );
		}
	}
	IOObjectRelease( devices );
	changed |= count != m_nJoystickCount;
	if ( !changed )
	{
		for ( int i = 0; i < padCount; ++i )
			CFRelease( pads[i] );
		for ( int i = padCount; i < count; ++i )
		{
			CFRelease( properties[i] );
			IOObjectRelease( controllers[i] );
		}
		return;
	}

	for ( int i = 0; i < m_nJoystickCount; ++i )
	{
		if ( m_nControllerType[i] == INPUT_TYPE_X360 )
			m_nControllerType[i] = INPUT_TYPE_GENERIC_JOYSTICK;
		EnableJoystickInput( i, false );
		HIDDisposeDevice( m_pJoystickInfo[i] );
		InputState_t &state = m_InputState[ m_bIsPolling ];
		for ( int j = 0; j < MAX_JOYSTICK_AXES; ++j )
		{
			AnalogCode_t code = JOYSTICK_AXIS( i, j );
			int oldValue = state.m_pAnalogValue[code];
			state.m_pAnalogValue[code] = 0;
			state.m_pAnalogDelta[code] = -oldValue;
			if ( oldValue ) PostEvent( IE_AnalogValueChanged, m_nLastSampleTick, code, 0, -oldValue );
		}
		for ( int j = 0; j < JOYSTICK_MAX_BUTTON_COUNT; ++j )
			JoystickButtonEvent( JOYSTICK_BUTTON( i, j ), 0 );
		for ( int j = 0; j < JOYSTICK_POV_BUTTON_COUNT; ++j )
			JoystickButtonEvent( JOYSTICK_POV_BUTTON( i, j ), 0 );
		for ( int j = 0; j < JOYSTICK_AXIS_BUTTON_COUNT; ++j )
			JoystickButtonEvent( JOYSTICK_AXIS_BUTTON( i, j ), 0 );
	}
	m_nJoystickCount = 0;
	m_bXController = padCount > 0;
	for ( int i = 0; i < padCount; ++i )
	{
		JoystickInfo_t &info = m_pJoystickInfo[i];
		info = JoystickInfo_t();
		info.m_Gamepad = pads[i];
#if defined( PLATFORM_64BITS )
		info.m_bPlayStation = IsPlayStationGamepad( pads[i] );
#endif
		info.m_nDeviceId = i;
		m_nControllerType[i] = INPUT_TYPE_X360;
		EnableJoystickInput( i, true );
		++m_nJoystickCount;
	}
	for ( int i = padCount; i < count; ++i )
	{
		io_service_t device = controllers[i];
		JoystickInfo_t &info = m_pJoystickInfo[m_nJoystickCount];
		info = JoystickInfo_t();
		info.m_pParent = this;
		info.m_nDeviceId = m_nJoystickCount;
		if ( HIDCreateOpenDeviceInterface( device, info ) )
		{
			info.m_HIDService = device;
			long vendor = HIDNumber( properties[i], CFSTR(kIOHIDVendorIDKey) );
			if ( vendor == 0x045e )
				m_bXController = true;
			// Raw HID retains its own button order and axis mapping.
			info.m_bPlayStation = vendor == 0x054c &&
				HIDNumber( properties[i], CFSTR(kIOHIDPrimaryUsageKey) ) == kHIDUsage_GD_GamePad;
			HIDGetCollectionElements( properties[i], info );
			HIDSortJoystickButtons( info );
			if ( FFIsForceFeedback( device ) == FF_OK )
				FFCreateDevice( device, &info.m_FFInterface );
			EnableJoystickInput( m_nJoystickCount, true );
			++m_nJoystickCount;
		}
		else
			IOObjectRelease( device );
		CFRelease( properties[i] );
	}
}

void HIDReportErrorNum(char *strError, long numError)
{
    DevMsg( 1, "%s", strError );
}

int ButtonSort(const void *a, const void *b)
{
	CInputSystem::OSXInputValue_t *left = (CInputSystem::OSXInputValue_t *)a;
	CInputSystem::OSXInputValue_t *right = (CInputSystem::OSXInputValue_t *)b;
	return left->m_Usage - right->m_Usage;
}


void CInputSystem::HIDSortJoystickButtons( JoystickInfo_t &info )
{
	qsort( info.m_Buttons, info.m_nButtonCount, sizeof(info.m_Buttons[0]), ButtonSort );
}


static void HIDRemovalCallback(void *target, IOReturn result, void *refcon, void *sender)
{
    CInputSystem::JoystickInfo_t *joy = (CInputSystem::JoystickInfo_t *) refcon;
    joy->m_bRemoved = true;
}



/* Create and open an interface to device, required prior to extracting values or building queues.
 * Note: appliction now owns the device and must close and release it prior to exiting
 */

bool CInputSystem::HIDCreateOpenDeviceInterface( io_object_t hidDevice, JoystickInfo_t &info )
{
    IOReturn result = kIOReturnSuccess;
    HRESULT plugInResult = S_OK;
    SInt32 score = 0;
    IOCFPlugInInterface **ppPlugInInterface = NULL;
    if ( NULL == info.m_Interface ) 
	{
        result = IOCreatePlugInInterfaceForService(hidDevice, kIOHIDDeviceUserClientTypeID, kIOCFPlugInInterfaceID, &ppPlugInInterface, &score);
        if (kIOReturnSuccess == result) 
		{
            plugInResult = (*ppPlugInInterface)->QueryInterface(ppPlugInInterface, CFUUIDGetUUIDBytes(kIOHIDDeviceInterfaceID),(void **)&(info.m_Interface) );
            if ( plugInResult != S_OK )
                HIDReportErrorNum("Couldn’t query HID class device interface from plugInInterface", plugInResult);
			
			(*ppPlugInInterface)->Release(ppPlugInInterface);
        } 
		else
            HIDReportErrorNum("Failed to create **plugInInterface via IOCreatePlugInInterfaceForService.", result);
    }
	
    if ( info.m_Interface != NULL ) 
	{
        result = (*info.m_Interface)->open( info.m_Interface, 0);
        if ( result != kIOReturnSuccess )
		{
            HIDReportErrorNum("Failed to open pDevice->interface via open.", result);
			(*info.m_Interface)->Release( info.m_Interface );
			info.m_Interface = nullptr;
		}
        else
		{
            (*info.m_Interface)->setRemovalCallback( info.m_Interface, HIDRemovalCallback, &info, this );
		}
    }
    return info.m_Interface != nullptr && result == kIOReturnSuccess;
}


void CInputSystem::HIDGetElementInfo( CFTypeRef refElement, OSXInputValue_t &input )
{
    long number;
    CFTypeRef refType;
	
    refType = CFDictionaryGetValue( (CFDictionaryRef)refElement, CFSTR(kIOHIDElementCookieKey) );
    if ( refType && CFNumberGetValue( (CFNumberRef)refType, kCFNumberLongType, &number ) )
        input.m_Cookie = (int) number;
	
    refType = CFDictionaryGetValue( (CFDictionaryRef)refElement, CFSTR(kIOHIDElementMinKey) );
    if ( refType && CFNumberGetValue( (CFNumberRef)refType, kCFNumberLongType, &number ) )
	{
	        input.m_MinVal = input.m_MinReport = number;
		input.m_MaxVal = input.m_MaxReport = input.m_MinVal;
	}
	
    refType = CFDictionaryGetValue( (CFDictionaryRef)refElement, CFSTR(kIOHIDElementMaxKey) );
    if ( refType && CFNumberGetValue( (CFNumberRef)refType, kCFNumberLongType, &number ) )
	{
	        input.m_MaxVal = input.m_MaxReport = number;
	}
	input.m_bSet = true;
	input.m_RefElement = refElement;

	refType = CFDictionaryGetValue( (CFDictionaryRef)refElement, CFSTR(kIOHIDElementUsageKey) );
    if ( refType && CFNumberGetValue( (CFNumberRef)refType, kCFNumberLongType, &number ) )
	{
		input.m_Usage = number;
	}	
}


void CInputSystem::HIDAddElement(CFTypeRef refElement, JoystickInfo_t &info )
{
    long elementType, usagePage, usage;
    CFTypeRef refElementType = CFDictionaryGetValue( (CFDictionaryRef)refElement, CFSTR(kIOHIDElementTypeKey) );
    CFTypeRef refUsagePage = CFDictionaryGetValue( (CFDictionaryRef)refElement, CFSTR(kIOHIDElementUsagePageKey) );
    CFTypeRef refUsage = CFDictionaryGetValue( (CFDictionaryRef)refElement, CFSTR(kIOHIDElementUsageKey) );
	
    if ( refElementType && CFNumberGetValue( (CFNumberRef)refElementType, kCFNumberLongType, &elementType) ) 
	{
        if ( (elementType == kIOHIDElementTypeInput_Misc) || (elementType == kIOHIDElementTypeInput_Button) || (elementType == kIOHIDElementTypeInput_Axis) )
		{
            if ( refUsagePage && CFNumberGetValue( (CFNumberRef)refUsagePage, kCFNumberLongType, &usagePage )
				&& refUsage && CFNumberGetValue( (CFNumberRef)refUsage, kCFNumberLongType, &usage ) ) 
			{
                switch (usagePage) 
				{    
					case kHIDPage_GenericDesktop:
                    {
                        switch ( usage )
						{
							case kHIDUsage_GD_X:
								HIDGetElementInfo( refElement, info.m_xaxis );
								info.m_nAxisFlags |= 0x3;
								break;
							case kHIDUsage_GD_Y:
								HIDGetElementInfo( refElement, info.m_yaxis );
								info.m_nAxisFlags |= 0x3;
								break;
							case kHIDUsage_GD_Z:
								HIDGetElementInfo( refElement, info.m_zaxis );
								info.m_nAxisFlags |= 0x4;
								break;
							case kHIDUsage_GD_Rx:
								HIDGetElementInfo( refElement, info.m_uaxis );
								info.m_nAxisFlags |= 0x8;
								break;
							case kHIDUsage_GD_Ry:
								HIDGetElementInfo( refElement, info.m_raxis );
								info.m_nAxisFlags |= 0x10;
								break;
							case kHIDUsage_GD_Rz:
								HIDGetElementInfo( refElement, info.m_vaxis );
								info.m_nAxisFlags |= 0x20;
								break;
							case kHIDUsage_GD_Slider:
							case kHIDUsage_GD_Dial:
							case kHIDUsage_GD_Wheel:
								// unused
								break;
							case kHIDUsage_GD_Hatswitch:
								HIDGetElementInfo( refElement, info.m_POV );
								info.m_bHasPOVControl = true;
								break;
							default:
								break;
                        }
                    }
					break;
						
					case kHIDPage_Button:
						if ( info.m_nButtonCount < MAX_JOYSTICK_BUTTONS )
						{
							HIDGetElementInfo( refElement, info.m_Buttons[ info.m_nButtonCount ] );
							info.m_nButtonCount++;
						}
						break;
					default:
						break;
                }
            }
        } 
		else if (kIOHIDElementTypeCollection == elementType)
		{
            HIDGetCollectionElements((CFMutableDictionaryRef) refElement, info );
		}
    }
	
}



static void HIDGetElementsCFArrayHandler( const void *value, void *parameter )
{
    if ( CFGetTypeID(value) == CFDictionaryGetTypeID() )
	{
		CInputSystem::JoystickInfo_t *info = (CInputSystem::JoystickInfo_t *)parameter;
		if ( info )
			info->m_pParent->HIDAddElement( (CFTypeRef)value, *info );
	}
}


void CInputSystem::HIDGetElements( CFTypeRef refElementCurrent, JoystickInfo_t &info )
{
    CFTypeID type = CFGetTypeID(refElementCurrent);
    if (type == CFArrayGetTypeID()) 
	{
        CFRange range = { 0, CFArrayGetCount((CFArrayRef)refElementCurrent) };
        CFArrayApplyFunction((CFArrayRef)refElementCurrent, range, HIDGetElementsCFArrayHandler, &info );
    }
}


void CInputSystem::HIDGetCollectionElements( CFMutableDictionaryRef deviceProperties, JoystickInfo_t &info )
{
    CFTypeRef refElementTop = CFDictionaryGetValue((CFDictionaryRef)deviceProperties, CFSTR(kIOHIDElementKey));
    if (refElementTop)
        HIDGetElements( refElementTop, info );
}




void CInputSystem::HIDDisposeDevice( JoystickInfo_t &info )
{
	if ( info.m_Gamepad )
	{
		CFRelease( info.m_Gamepad );
		info.m_Gamepad = nullptr;
		return;
	}
    kern_return_t result = KERN_SUCCESS;
	if ( info.m_FFInterface )
	{
		if ( m_bXController && info.m_bXBoxRumbleEnabled )
		{
			info.m_bXBoxRumbleEnabled = false;
			FFEFFESCAPE escape;
			char c;
			c=0x00;
			escape.dwSize=sizeof(escape);
			escape.dwCommand=0x00;
			escape.cbInBuffer=sizeof(c);
			escape.lpvInBuffer=&c;
			escape.cbOutBuffer=0;
			escape.lpvOutBuffer=NULL;
			FFDeviceEscape( info.m_FFInterface ,&escape );
		}
		FFReleaseDevice( info.m_FFInterface );
	}
	
	result = (*info.m_Interface)->close( info.m_Interface );
	if ( result == kIOReturnNotOpen ) 
	{
		// wasn't open, what?
	} 
	else if ( result != kIOReturnSuccess)
	{
		HIDReportErrorNum( "Failed to close IOHIDDeviceInterface.", result );
	}
	
	result = (*info.m_Interface)->Release( info.m_Interface );
	IOObjectRelease( info.m_HIDService );
	if ( kIOReturnSuccess != result )
	{
		HIDReportErrorNum( "Failed to release IOHIDDeviceInterface.", result );
	}
}



	
	
	

//-----------------------------------------------------------------------------
//	Process the event
//-----------------------------------------------------------------------------
void CInputSystem::JoystickButtonEvent( ButtonCode_t button, int sample )
{
	// package the key
	if ( sample )
	{
		PostButtonPressedEvent( IE_ButtonPressed, m_nLastSampleTick, button, button );
	}
	else
	{
		PostButtonReleasedEvent( IE_ButtonReleased, m_nLastSampleTick, button, button );
	}
}


//-----------------------------------------------------------------------------
// Update the joystick button state
//-----------------------------------------------------------------------------
void CInputSystem::UpdateJoystickButtonState( int nJoystick )
{
	JoystickInfo_t &info = m_pJoystickInfo[nJoystick];

	int nButtons = 0;
	for ( int i = 0; i < info.m_nButtonCount; i++ )
	{
		int value = HIDGetElementValue( info, info.m_Buttons[i] ) - info.m_Buttons[i].m_MinVal;
		int mask = info.m_nLastPolledButtons & ( 1 << i );
		if ( !mask && !value ) // not pressed last time or this
			continue;
		
		ButtonCode_t code = (ButtonCode_t)JOYSTICK_BUTTON( nJoystick, i );
		if ( m_bXController )
		{
			// translate the xcontroller xpad buttons into the POV button presses we expect
			if ( i == 11 )
				code = KEY_XBUTTON_UP;
			if ( i == 12 )
				code = KEY_XBUTTON_DOWN;
			if ( i == 13 )
				code = KEY_XBUTTON_LEFT;
			if ( i == 14 )
				code = KEY_XBUTTON_RIGHT;
		}
				
		if ( value )
		{
			// down event
			JoystickButtonEvent( code, MAX_BUTTONSAMPLE );
		}
		else
		{
			// up event
			JoystickButtonEvent( code, 0 );
		}
	
		info.m_nLastPolledButtons &= ~( 1 << i );
		if ( value )
			info.m_nLastPolledButtons |= ( 1 << i );
	}
	
	// Analog axis buttons
	for ( int j = 0 ; j < MAX_JOYSTICK_AXES; ++j )
	{
		if ( ( info.m_nAxisFlags & (1 << j) ) == 0 )
			continue;
		
		// Positive side of the axis
		int mask = ( 1 << (j << 1) );
		ButtonCode_t code = JOYSTICK_AXIS_BUTTON( nJoystick, (j << 1) );
		float value = GetAnalogValue( JOYSTICK_AXIS( nJoystick, j ) );
		float minValue = joy_axisbutton_threshold.GetFloat();
		switch (j)
		{
			default:
			case 0:
				minValue *= info.m_xaxis.m_MaxVal;
				break;
			case 1:
				minValue *= info.m_yaxis.m_MaxVal;
				break;
			case 2:
				minValue *= info.m_zaxis.m_MaxVal;
				break;
			case 3:
				minValue *= info.m_raxis.m_MaxVal;
				break;
			case 4:
				minValue *= info.m_uaxis.m_MaxVal;
				break;				
			case 5:
				minValue *= info.m_vaxis.m_MaxVal;
				break;				
		}
		if ( j == 5 )
			code = KEY_XBUTTON_RTRIGGER; // left and right triggers go 0 to 255 under osx, so drag R axis over to z negative
		
		if ( value > minValue && !(info.m_nLastPolledAxisButtons & mask) )
		{
			info.m_nLastPolledAxisButtons |= mask;
			JoystickButtonEvent( code, MAX_BUTTONSAMPLE );
		}
		if ( value <= minValue && (info.m_nLastPolledAxisButtons & mask) )
		{
			info.m_nLastPolledAxisButtons &= ~mask;
			JoystickButtonEvent( code, 0 );
		}
		
		// Negative side of the axis
		mask <<= 1;
		code = (ButtonCode_t)( code + 1 );
		if ( value < -minValue && !(info.m_nLastPolledAxisButtons & mask) )
		{
			info.m_nLastPolledAxisButtons |= mask;
			JoystickButtonEvent( code, MAX_BUTTONSAMPLE );
		}
		if ( value >= -minValue && (info.m_nLastPolledAxisButtons & mask) )
		{
			info.m_nLastPolledAxisButtons &= ~mask;
			JoystickButtonEvent( code, 0 );
		}
	}	
}


int	CInputSystem::HIDGetElementValue( JoystickInfo_t &info, OSXInputValue_t &value )
{
	IOReturn result = kIOReturnSuccess;
	IOHIDEventStruct hidEvent;
	hidEvent.value = 0;
	
	if ( info.m_Interface != NULL )
	{
		result = (*info.m_Interface)->getElementValue( info.m_Interface, static_cast<IOHIDElementCookie>(value.m_Cookie), &hidEvent);
		if (kIOReturnSuccess == result) 
		{
			if ( hidEvent.value < value.m_MinReport )
				value.m_MinReport = hidEvent.value;
			if ( hidEvent.value > value.m_MaxReport )
				value.m_MaxReport = hidEvent.value;
		}
	}

	return hidEvent.value;
}
	
	
int CInputSystem::HIDScaledCalibratedValue( JoystickInfo_t &info, OSXInputValue_t &value )
{
	float deviceScale = value.m_MaxVal - value.m_MinVal;
	float readScale = value.m_MaxReport - value.m_MinReport;
	int joyvalue = HIDGetElementValue( info, value );
	if (readScale == 0)
		return joyvalue;
	else
		return ( (joyvalue - value.m_MinReport) * deviceScale / readScale) + value.m_MinVal;
}
	

//-----------------------------------------------------------------------------
// Purpose: Get raw joystick sample along axis
//-----------------------------------------------------------------------------
unsigned int CInputSystem::AxisValue( JoystickAxis_t axis, JoystickInfo_t &info )
{
	switch (axis)
	{
	case JOY_AXIS_X:
		return (unsigned int)HIDScaledCalibratedValue( info, info.m_xaxis );
	case JOY_AXIS_Y:
		return (unsigned int)HIDScaledCalibratedValue( info, info.m_yaxis );
	case JOY_AXIS_Z:
		return (unsigned int)HIDScaledCalibratedValue( info, info.m_zaxis );
	case JOY_AXIS_R:
		return (unsigned int)HIDScaledCalibratedValue( info, info.m_raxis );
	case JOY_AXIS_U:
		return (unsigned int)HIDScaledCalibratedValue( info, info.m_uaxis );
	case JOY_AXIS_V:
		return (unsigned int)HIDScaledCalibratedValue( info, info.m_vaxis );
	}
	// FIX: need to do some kind of error
	return (unsigned int)HIDScaledCalibratedValue( info, info.m_xaxis );
}


//-----------------------------------------------------------------------------
// Update the joystick POV control
//-----------------------------------------------------------------------------
void CInputSystem::UpdateJoystickPOVControl( int nJoystick )
{
	JoystickInfo_t &info = m_pJoystickInfo[nJoystick];

	if ( !info.m_bHasPOVControl )
		return;

	// convert POV information into 4 bits of state information
	// this avoids any potential problems related to moving from one
	// direction to another without going through the center position
	unsigned int povstate = 0;
		
	int range = ( info.m_POV.m_MaxVal - info.m_POV.m_MinVal + 1 );
	int value = HIDGetElementValue( info, info.m_POV ) - info.m_POV.m_MinVal;
	if (range == 4)         /* 4 position hatswitch - scale up value */
		value *= 2;
	else if (range != 8)    /* Neither a 4 nor 8 positions - fall back to default position (centered) */
		value = -1;
	switch (value) 
	{
		case 0:
			povstate |= 0x01;
			break;
		case 1:
			povstate |= 0x01;
			if ( info.m_bDiagonalPOVControlEnabled )
				povstate |= 0x02;
			break;
		case 2:
			povstate |= 0x02;
			break;
		case 3:
			povstate |= 0x02;
			if ( info.m_bDiagonalPOVControlEnabled )
				povstate |= 0x04;
			break;
		case 4:
			povstate |= 0x04;
			break;
		case 5:
			povstate |= 0x04;
			if ( info.m_bDiagonalPOVControlEnabled )
				povstate |= 0x08;
			break;
		case 6:
			povstate |= 0x08;
			break;
		case 7:
			povstate |= 0x08;
			if ( info.m_bDiagonalPOVControlEnabled )
				povstate |= 0x01;
			break;
		default:
			povstate = 0;
			break;
	}

	// determine which bits have changed and key an auxillary event for each change
	unsigned int buttons = povstate ^ info.m_nLastPolledPOVState;
	if ( buttons )
	{
		for ( int i = 0; i < JOYSTICK_POV_BUTTON_COUNT; ++i )
		{
			unsigned int mask = buttons & ( 1 << i );
			if ( !mask )
				continue;

			ButtonCode_t code = (ButtonCode_t)JOYSTICK_POV_BUTTON( nJoystick, i );

			if ( mask & povstate )
			{
				// Keydown on POV buttons
				JoystickButtonEvent( code, MAX_BUTTONSAMPLE );
			}
			else
			{
				// KeyUp on POV buttons
				JoystickButtonEvent( code, 0 );
			}
		}

		// Latch old values
		info.m_nLastPolledPOVState = povstate;
	}
}


#if defined( PLATFORM_64BITS )
void CInputSystem::PollOSXGamepad( int slot )
{
	OSXGamepadState pad;
	ReadOSXGamepad( m_pJoystickInfo[slot].m_Gamepad, pad );
	InputState_t &state = m_InputState[m_bIsPolling];
	auto button = [&]( ButtonCode_t code, bool down )
	{
		if ( down != state.m_ButtonState.IsBitSet( code ) )
			JoystickButtonEvent( code, down ? MAX_BUTTONSAMPLE : 0 );
	};
	for ( int i = 0; i < ARRAYSIZE( pad.buttons ); ++i )
		button( JOYSTICK_BUTTON( slot, i ), pad.buttons[i] );
	for ( int i = 0; i < ARRAYSIZE( pad.dpad ); ++i )
		button( JOYSTICK_POV_BUTTON( slot, i ), pad.dpad[i] );

	// Portal uses U for horizontal look and R for vertical look. The digital
	// stick directions follow the XInput button order, independent of axes.
	const float axes[] = { pad.leftX, pad.leftY, pad.leftTrigger - pad.rightTrigger, pad.rightY, pad.rightX, 0 };
	for ( int i = 0; i < MAX_JOYSTICK_AXES; ++i )
	{
		AnalogCode_t code = JOYSTICK_AXIS( slot, i );
		int value = fabsf( axes[i] ) < joy_axis_deadzone.GetFloat() ? 0 : int( axes[i] * 32767 );
		int delta = value - state.m_pAnalogValue[code];
		state.m_pAnalogDelta[code] = delta;
		state.m_pAnalogValue[code] = value;
		if ( delta ) PostEvent( IE_AnalogValueChanged, m_nLastSampleTick, code, value, delta );
	}
	const float directions[] = { pad.leftX, -pad.leftX, pad.leftY, -pad.leftY,
		pad.leftTrigger, pad.rightTrigger, pad.rightX, -pad.rightX, pad.rightY, -pad.rightY };
	for ( int i = 0; i < ARRAYSIZE( directions ); ++i )
		button( JOYSTICK_AXIS_BUTTON( slot, i ), directions[i] > joy_axisbutton_threshold.GetFloat() );
}
#endif

//-----------------------------------------------------------------------------
// Purpose: Sample the joystick
//-----------------------------------------------------------------------------
void CInputSystem::PollJoystick( void )
{
	if ( !m_JoysticksEnabled.IsAnyFlagSet() )
		return;

	InputState_t &state = m_InputState[ m_bIsPolling ];
	for ( int i = 0; i < m_nJoystickCount; ++i )
	{
		if ( !m_JoysticksEnabled.IsFlagSet( 1 << i ) )
			continue;

		JoystickInfo_t &info = m_pJoystickInfo[i];
		if ( info.m_bRemoved ) 
			continue;

#if defined( PLATFORM_64BITS )
		if ( info.m_Gamepad )
		{
			PollOSXGamepad( i );
			continue;
		}
#endif
		// Poll joystick axes
		for ( int j = 0; j < MAX_JOYSTICK_AXES; ++j )
		{
			if ( ( info.m_nAxisFlags & ( 1 << j ) ) == 0 )
				continue;

			AnalogCode_t code = JOYSTICK_AXIS( i, j );
			int nValue = AxisValue( (JoystickAxis_t)j, info );
			float minValue = joy_axis_deadzone.GetFloat();
			switch (j)
			{
				default:
				case 0:
					minValue *= info.m_xaxis.m_MaxVal;
					break;
				case 1:
					minValue *= info.m_yaxis.m_MaxVal;
					break;
				case 2:
					minValue *= info.m_zaxis.m_MaxVal;
					break;
				case 3:
					minValue *= info.m_raxis.m_MaxVal;
					break;
				case 4:
					minValue *= info.m_uaxis.m_MaxVal;
					break;				
				case 5:
					minValue *= info.m_vaxis.m_MaxVal;
					break;				
			}
			
			if ( fabs(nValue) < minValue )
				nValue = 0;
			
			state.m_pAnalogDelta[ code ] = nValue - state.m_pAnalogValue[ code ];
			state.m_pAnalogValue[ code ] = nValue;
			
			if ( state.m_pAnalogDelta[ code ] != 0 )
			{
				//printf( "Joystick %i %d %d\n", code, state.m_pAnalogValue[ code ], state.m_pAnalogDelta[ code ] );
				PostEvent( IE_AnalogValueChanged, m_nLastSampleTick, code, state.m_pAnalogValue[ code ], state.m_pAnalogDelta[ code ] );
			}
		}

		UpdateJoystickButtonState( i );
		UpdateJoystickPOVControl( i );
	}
}


void CInputSystem::SetXDeviceRumble( float fLeftMotor, float fRightMotor, int userId )
{
	for ( int i = 0; i < m_nJoystickCount; ++i )
	{
		JoystickInfo_t &info = m_pJoystickInfo[i];
		if ( info.m_bRemoved || !info.m_FFInterface ) 
			continue;

		if ( m_bXController && !info.m_bXBoxRumbleEnabled )
		{
			info.m_bXBoxRumbleEnabled = true;
			FFEFFESCAPE escape;
			char c;
			c=0x01;
			escape.dwSize=sizeof(escape);
			escape.dwCommand=0x00;
			escape.cbInBuffer=sizeof(c);
			escape.lpvInBuffer=&c;
			escape.cbOutBuffer=0;
			escape.lpvOutBuffer=NULL;
			FFDeviceEscape( info.m_FFInterface ,&escape );
		}
		FFEFFESCAPE escape;
		char c[2];
			
		c[0]=(unsigned char) (fLeftMotor*255.0);
		c[1]=(unsigned char) (fRightMotor*255.0);
		escape.dwSize=sizeof(escape);
		escape.dwCommand=0x01;
		escape.cbInBuffer=sizeof(c);
		escape.lpvInBuffer=c;
		escape.cbOutBuffer=0;
		escape.lpvOutBuffer=NULL;
		FFDeviceEscape( info.m_FFInterface ,&escape );		
	}
}
