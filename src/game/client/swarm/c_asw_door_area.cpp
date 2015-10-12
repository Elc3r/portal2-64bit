#include "cbase.h"
#include "c_asw_door.h"
#include "c_asw_door_area.h"
#include "c_asw_marine.h"
#include <vgui/ISurface.h>
#include <vgui_controls/Panel.h>
#include "asw_weapon_welder_shared.h"
#include "asw_util_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT( C_ASW_Door_Area, DT_ASW_Door_Area, CASW_Door_Area )

END_RECV_TABLE()

C_ASW_Door_Area::C_ASW_Door_Area()
{
}

C_ASW_Door* C_ASW_Door_Area::GetASWDoor()
{
	return dynamic_cast<C_ASW_Door*>(GetUseTargetHandle().Get());
}

bool C_ASW_Door_Area::GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser)
{
	C_ASW_Door* pDoor = GetASWDoor();
	if ( !pDoor || !pUser )
		return false;	
	
	// if door is sealed
		// add sealed icon with bar showing seal percent
	if ( pDoor->GetHealth() > 0 )
	{
		if ( pDoor->GetSealAmount() > 0 )
		{
			if (pDoor->GetSealAmount() >= 1.0f)
				action.iUseIconTexture = pDoor->GetFullySealedIconTextureID();
			else
				action.iUseIconTexture = pDoor->GetSealedIconTextureID();
			TryLocalize( pDoor->GetSealedIconText(), action.wszText, sizeof( action.wszText ) );
			action.UseTarget = this;
			action.fProgress = pDoor->GetSealAmount();
			action.UseIconRed = 255;
			action.UseIconGreen = 255;
			action.UseIconBlue = 255;
			action.bShowUseKey = false;
			action.iInventorySlot = -1;
			return true;
		}
		else if ( pUser->GetActiveWeapon() )
		{
			C_ASW_Weapon_Welder *pWelder = dynamic_cast<C_ASW_Weapon_Welder*>( pUser->GetActiveWeapon() );
			if ( pWelder )
			{
				if (pDoor->GetSealAmount() >= 1.0f)
					action.iUseIconTexture = pDoor->GetFullySealedIconTextureID();
				else
					action.iUseIconTexture = pDoor->GetSealedIconTextureID();
				TryLocalize( pDoor->GetUnsealedIconText(), action.wszText, sizeof( action.wszText ) );
				action.UseTarget = this;
				action.fProgress = pDoor->GetSealAmount();
				action.UseIconRed = 255;
				action.UseIconGreen = 255;
				action.UseIconBlue = 255;
				action.bShowUseKey = false;
				action.iInventorySlot = -1;
				return true;
			}
		}
	}
	return false;
}