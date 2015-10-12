#include "cbase.h"
#include "c_asw_ammo_drop.h"
#include "asw_ammo_drop_shared.h"
#include "c_asw_weapon.h"
#include "c_asw_marine.h"
#include <vgui/ISurface.h>
#include <vgui_controls/Panel.h>
#include <vgui/ILocalize.h>
#include "vguimatsurface/imatsystemsurface.h"
#include "asw_util_shared.h"
#include "ammodef.h"
//#include "asw_weapon_ammo_bag_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Ammo_Drop, DT_ASW_Ammo_Drop, CASW_Ammo_Drop)
	RecvPropInt( RECVINFO( m_iAmmoUnitsRemaining ) ),
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Ammo_Drop )

END_PREDICTION_DATA()

bool C_ASW_Ammo_Drop::s_bLoadedUseActionIcons = false;
int  C_ASW_Ammo_Drop::s_nUseActionIconTextureID = -1;

CUtlVector<C_ASW_Ammo_Drop*>	g_AmmoDrops;

vgui::HFont C_ASW_Ammo_Drop::s_hAmmoFont = vgui::INVALID_FONT;

C_ASW_Ammo_Drop::C_ASW_Ammo_Drop()
{
	m_iAmmoUnitsRemaining = DEFAULT_AMMO_DROP_UNITS;

	g_AmmoDrops.AddToTail( this );
}


C_ASW_Ammo_Drop::~C_ASW_Ammo_Drop()
{
	g_AmmoDrops.FindAndRemove( this );
}

bool C_ASW_Ammo_Drop::ShouldDraw()
{
	return true;
}

int C_ASW_Ammo_Drop::DrawModel( int flags, const RenderableInstance_t &instance )
{
	int d = BaseClass::DrawModel(flags, instance);

	return d;
}

int C_ASW_Ammo_Drop::GetAmmoDropIconTextureID()
{
	if (!s_bLoadedUseActionIcons)
	{
		// load the portrait textures
		s_nUseActionIconTextureID = vgui::surface()->CreateNewTextureID();		
		vgui::surface()->DrawSetTextureFile( s_nUseActionIconTextureID, "vgui/swarm/UseIcons/UseIconTakeAmmoDrop", true, false);
		s_bLoadedUseActionIcons = true;
	}

	return s_nUseActionIconTextureID;
}

bool C_ASW_Ammo_Drop::IsUsable(C_BaseEntity *pUser)
{
	return (pUser && pUser->GetAbsOrigin().DistTo(GetAbsOrigin()) < ASW_MARINE_USE_RADIUS);	// near enough?
}

bool C_ASW_Ammo_Drop::GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser)
{
	action.iUseIconTexture = GetAmmoDropIconTextureID();
	action.UseTarget = this;

	if ( !AllowedToPickup( pUser ) )
	{
		if ( pUser->CanPickupPrimaryAmmo() )
		{
			TryLocalize( "#asw_not_enough_ammo_drop", action.wszText, sizeof( action.wszText ) );
		}
		else
		{
			TryLocalize( "#asw_full_ammo_drop", action.wszText, sizeof( action.wszText ) );
		}

		action.fProgress = -1;

		action.UseIconRed = 255;
		action.UseIconGreen = 0;
		action.UseIconBlue = 0;
		action.TextRed = 164;
		action.TextGreen = 164;
		action.TextBlue = 164;
		action.bTextGlow = false;
		action.bShowUseKey = false;
		action.iInventorySlot = -1;
	}
	else
	{
		TryLocalize( "#asw_use_ammo_drop", action.wszText, sizeof( action.wszText ) );

		action.fProgress = -1;

		action.UseIconRed = 255;
		action.UseIconGreen = 255;
		action.UseIconBlue = 255;
		action.bShowUseKey = true;
		action.iInventorySlot = -1;
	}

	return true;
}

void C_ASW_Ammo_Drop::CustomPaint(int ix, int iy, int alpha)
{
	if (s_hAmmoFont == vgui::INVALID_FONT)
	{
		vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/SwarmSchemeNew.res", "SwarmSchemeNew");
		vgui::IScheme *pScheme = vgui::scheme()->GetIScheme(scheme);
		if (pScheme)
			s_hAmmoFont = vgui::scheme()->GetIScheme(scheme)->GetFont("DefaultSmall");
	}

	if (s_hAmmoFont == vgui::INVALID_FONT || alpha <= 0)
		return;

	int r, g, b;
	r = g = b = 255;

	float fScale = ScreenHeight() / 768.0f;

	int ft = vgui::surface()->GetFontTall(s_hAmmoFont);

	// inset the ammo counter
	ix += fScale * 3.0f;
	iy += fScale * 3.0f;

	const wchar_t *pwchAmmoDropLabel = g_pVGuiLocalize->Find( "#asw_ammo_label" );

	char szAmmoPercent[ 64 ];
	V_snprintf( szAmmoPercent, sizeof( szAmmoPercent ), "%d", GetAmmoUnitsRemaining() );
	wchar_t wszAmmoPercent[ 64 ];
	g_pVGuiLocalize->ConvertANSIToUnicode( szAmmoPercent, wszAmmoPercent, sizeof( wszAmmoPercent ) );

	wchar_t wszBuff[ 64 ];
	g_pVGuiLocalize->ConstructString( wszBuff, sizeof( wszBuff ), g_pVGuiLocalize->Find( "#asw_ammo_percent_amount" ), 1, wszAmmoPercent );

	vgui::surface()->DrawSetTextFont( s_hAmmoFont );

	// drop shadow
	vgui::surface()->DrawSetTextColor( 0, 0, 0, alpha );
	vgui::surface()->DrawSetTextPos( ix+1, iy+1 );
	vgui::surface()->DrawPrintText( pwchAmmoDropLabel, V_wcslen( pwchAmmoDropLabel ) );

	vgui::surface()->DrawSetTextPos( ix+1, iy+1+ft );
	vgui::surface()->DrawPrintText( wszBuff, V_wcslen( wszBuff ) );

	// actual text
	vgui::surface()->DrawSetTextColor( r, g, b, alpha );
	vgui::surface()->DrawSetTextPos( ix, iy );
	vgui::surface()->DrawPrintText( pwchAmmoDropLabel, V_wcslen( pwchAmmoDropLabel ) );

	vgui::surface()->DrawSetTextPos( ix, iy+ft );
	vgui::surface()->DrawPrintText( wszBuff, V_wcslen( wszBuff ) );
}

int C_ASW_Ammo_Drop::GetAmmoUnitCost( int iAmmoType )
{
	return CASW_Ammo_Drop_Shared::GetAmmoUnitCost( iAmmoType );
}

int C_ASW_Ammo_Drop::GetAmmoUseUnits( C_ASW_Marine *pMarine )
{
	if ( pMarine )
	{
		C_ASW_Weapon *pWeapon = pMarine->GetActiveASWWeapon();

		if ( pWeapon && pWeapon->IsOffensiveWeapon() )
		{
			int iAmmoType = pWeapon->GetPrimaryAmmoType();
			int iGuns = pMarine->GetNumberOfWeaponsUsingAmmo( iAmmoType );
			int iMaxAmmoCount = GetAmmoDef()->MaxCarry( iAmmoType, pMarine ) * iGuns;
			int iBullets = pMarine->GetAmmoCount( iAmmoType );
			int iAmmoCost = GetAmmoUnitCost( iAmmoType );

			if ( ( iBullets < iMaxAmmoCount ) && ( m_iAmmoUnitsRemaining >= iAmmoCost ) )
			{
				return iAmmoCost;
			}
		}
	}

	return 0;
}

bool C_ASW_Ammo_Drop::AllowedToPickup( C_ASW_Marine *pMarine )
{
	// if the marine can't use it, the use portion is zero
	return ( GetAmmoUseUnits( pMarine ) > 0 );
}