#include "cbase.h"
#include "c_asw_sentry_base.h"
#include <vgui/ISurface.h>
#include <vgui/ILocalize.h>
#include <vgui_controls/Panel.h>
#include "asw_util_shared.h"
#include "c_asw_marine.h"
#include "c_asw_player.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Sentry_Base, DT_ASW_Sentry_Base, CASW_Sentry_Base)
	RecvPropBool(RECVINFO(m_bAssembled)),
	RecvPropBool(RECVINFO(m_bIsInUse)),
	RecvPropFloat(RECVINFO(m_fAssembleProgress)),	
	RecvPropInt(RECVINFO(m_iAmmo)),	
	RecvPropBool(RECVINFO(m_bSkillMarineHelping)),
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Sentry_Base )

END_PREDICTION_DATA()

bool C_ASW_Sentry_Base::s_bLoadedAssemblingIcons = false;
int  C_ASW_Sentry_Base::s_nAssemblingIconTextureID = -1;

CUtlVector<C_ASW_Sentry_Base*>	g_SentryGuns;

vgui::HFont C_ASW_Sentry_Base::s_hAmmoFont = vgui::INVALID_FONT;

C_ASW_Sentry_Base::C_ASW_Sentry_Base()
{
	m_bAssembled = false;
	m_bIsInUse = false;
	m_fAssembleProgress = 0;
	m_bSkillMarineHelping = false;
	g_SentryGuns.AddToTail( this );
}


C_ASW_Sentry_Base::~C_ASW_Sentry_Base()
{
	g_SentryGuns.FindAndRemove( this );
}

bool C_ASW_Sentry_Base::ShouldDraw()
{
	return true;
}

int C_ASW_Sentry_Base::DrawModel( int flags, const RenderableInstance_t &instance )
{
	int d = BaseClass::DrawModel(flags, instance);

	return d;
}

int C_ASW_Sentry_Base::GetSentryIconTextureID()
{
	if (!s_bLoadedAssemblingIcons)
	{
		// load the portrait textures
		s_nAssemblingIconTextureID = vgui::surface()->CreateNewTextureID();		
		vgui::surface()->DrawSetTextureFile( s_nAssemblingIconTextureID, "vgui/swarm/UseIcons/UseIconSentry", true, false);
		s_bLoadedAssemblingIcons = true;
	}

	return s_nAssemblingIconTextureID;
}

bool C_ASW_Sentry_Base::IsUsable(C_BaseEntity *pUser)
{
	return (pUser && pUser->GetAbsOrigin().DistTo(GetAbsOrigin()) < ASW_MARINE_USE_RADIUS);	// near enough?
}

bool C_ASW_Sentry_Base::GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser)
{
	if ( IsAssembled() )
	{
		C_ASW_Player *pPlayer = pUser->GetCommander();
		if ( pPlayer && pUser->IsInhabited() && pPlayer->m_flUseKeyDownTime != 0.0f && ( gpGlobals->curtime - pPlayer->m_flUseKeyDownTime ) > 0.2f )		// if player has started holding down the USE key
		{
			TryLocalize( "#asw_disassembling_sentry", action.wszText, sizeof( action.wszText ) );
			action.fProgress = ( ( gpGlobals->curtime - pPlayer->m_flUseKeyDownTime ) - 0.2f ) / ( ASW_USE_KEY_HOLD_TIME - 0.2f );
			action.fProgress = clamp<float>( action.fProgress, 0.0f, 1.0f );
			action.bShowHoldButtonUseKey = false;
			action.bShowUseKey = false;
			action.bNoFadeIfSameUseTarget = true;
		}
		else
		{
			TryLocalize( "#asw_turn_sentry", action.wszText, sizeof( action.wszText ) );
			action.fProgress = -1;
			TryLocalize( "#asw_disassemble_sentry", action.wszHoldButtonText, sizeof( action.wszHoldButtonText ) );
			action.bShowHoldButtonUseKey = true;
			action.bShowUseKey = true;
		}
		action.iUseIconTexture = GetSentryIconTextureID();		
		action.UseTarget = this;
	}
	else
	{
		if ( m_bIsInUse )
		{
			TryLocalize( "#asw_assembling_sentry", action.wszText, sizeof( action.wszText ) );
			action.bShowUseKey = false;
			action.bNoFadeIfSameUseTarget = true;
		}
		else
		{
			TryLocalize( "#asw_assemble_sentry", action.wszText, sizeof( action.wszText ) );
			action.bShowUseKey = true;
		}
		action.iUseIconTexture = GetSentryIconTextureID();		
		action.UseTarget = this;
		action.fProgress = GetAssembleProgress();
	}
	action.UseIconRed = 255;
	action.UseIconGreen = 255;
	action.UseIconBlue = 255;
	action.iInventorySlot = -1;
	return true;
}

void C_ASW_Sentry_Base::CustomPaint(int ix, int iy, int alpha)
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
	if (GetAmmo() < 50)	// make ammo counter red if we're low
		g = b = 0;

	float fScale = ScreenHeight() / 768.0f;

	int ft = vgui::surface()->GetFontTall(s_hAmmoFont);

	// inset the ammo counter
	ix += fScale * 3.0f;
	iy += fScale * 3.0f;

	const wchar_t *pwchAmmoDropLabel = g_pVGuiLocalize->Find( "#asw_ammo_label" );

	char szAmmoPercent[ 64 ];
	V_snprintf( szAmmoPercent, sizeof( szAmmoPercent ), "%d", GetAmmo() );
	wchar_t wszAmmoPercent[ 64 ];
	g_pVGuiLocalize->ConvertANSIToUnicode( szAmmoPercent, wszAmmoPercent, sizeof( wszAmmoPercent ) );

	vgui::surface()->DrawSetTextFont( s_hAmmoFont );

	// drop shadow
	vgui::surface()->DrawSetTextColor( 0, 0, 0, alpha );
	vgui::surface()->DrawSetTextPos( ix+1, iy+1 );
	vgui::surface()->DrawPrintText( pwchAmmoDropLabel, V_wcslen( pwchAmmoDropLabel ) );

	vgui::surface()->DrawSetTextPos( ix+1, iy+1+ft );
	vgui::surface()->DrawPrintText( wszAmmoPercent, V_wcslen( wszAmmoPercent ) );

	// actual text
	vgui::surface()->DrawSetTextColor( r, g, b, alpha );
	vgui::surface()->DrawSetTextPos( ix, iy );
	vgui::surface()->DrawPrintText( pwchAmmoDropLabel, V_wcslen( pwchAmmoDropLabel ) );

	vgui::surface()->DrawSetTextPos( ix, iy+ft );
	vgui::surface()->DrawPrintText( wszAmmoPercent, V_wcslen( wszAmmoPercent ) );
}