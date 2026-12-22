#pragma once

#include "inputsystem/iinputsystem.h"

// Steam Input can deliver different physical pads through the same action set.
// Cache the device type in the same slot order used by PollSteamControllers.
class COSXControllerGlyphs
{
public:
	// ESteamInputType values from Steamworks, absent in SteamController003.
	enum SteamInputType
	{
		Unknown = 0,
		SteamController = 1,
		Xbox360 = 2,
		XboxOne = 3,
		GenericGamepad = 4,
		PS4 = 5,
		AppleMFi = 6,
		SwitchJoyConPair = 8,
		SwitchJoyConSingle = 9,
		SwitchPro = 10,
		PS3 = 12,
		PS5 = 13,
		SteamDeck = 14
	};

	void Update( const ControllerHandle_t *handles, uint32 count, int (*getType)( ControllerHandle_t ) )
	{
		if ( count > STEAM_CONTROLLER_MAX_COUNT )
			count = STEAM_CONTROLLER_MAX_COUNT;

		for ( uint32 i = 0; i < count; ++i )
		{
			if ( i >= m_count || m_devices[i].handle != handles[i] )
				m_devices[i] = { handles[i], getType( handles[i] ) };
		}
		m_count = count;
	}

	ControllerHandle_t HandleForSlot( uint32 slot ) const
	{
		return slot < m_count ? m_devices[slot].handle : 0;
	}

	int TypeForSlot( uint32 slot ) const
	{
		return slot < m_count ? m_devices[slot].type : Unknown;
	}

	static bool IsPlayStationType( int type )
	{
		return type == PS3 || type == PS4 || type == PS5;
	}

	// Hardware Steam Controllers and Steam Decks are never exposed by GameController.framework.
	static bool MayDuplicateNativeGamepad( int type )
	{
		return type != SteamController && type != SteamDeck;
	}

	ControllerGlyphType_t ForSlot( uint32 slot, bool nativePlayStation ) const
	{
		if ( slot >= m_count )
			return nativePlayStation ? CONTROLLER_GLYPHS_PLAYSTATION : CONTROLLER_GLYPHS_XBOX;

		switch ( m_devices[slot].type )
		{
		case PS3:
		case PS4:
		case PS5:
			return CONTROLLER_GLYPHS_PLAYSTATION;
		case Xbox360:
		case XboxOne:
		case GenericGamepad:
		case AppleMFi:
		case SwitchJoyConPair:
		case SwitchJoyConSingle:
		case SwitchPro:
			return CONTROLLER_GLYPHS_XBOX;
		case Unknown:
			return nativePlayStation ? CONTROLLER_GLYPHS_PLAYSTATION : CONTROLLER_GLYPHS_STEAM;
		default:
			return CONTROLLER_GLYPHS_STEAM;
		}
	}

private:
	struct Device
	{
		ControllerHandle_t handle;
		int type;
	};
	Device m_devices[STEAM_CONTROLLER_MAX_COUNT];
	uint32 m_count = 0;
};
