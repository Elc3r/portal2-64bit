#include "cbase.h"
#include "c_asw_sentry_base.h"
#include <vgui/ISurface.h>
#include <vgui_controls/Panel.h>
#include "vguimatsurface/imatsystemsurface.h"
#include "asw_util_shared.h"
#include "asw_hud_3dmarinenames.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

IMPLEMENT_CLIENTCLASS_DT(C_ASW_Sentry_Base, DT_ASW_Sentry_Base, CASW_Sentry_Base)
	RecvPropBool(RECVINFO(m_bAssembled)),
	RecvPropBool(RECVINFO(m_bIsInUse)),
	RecvPropFloat(RECVINFO(m_fAssembleProgress)),	
	RecvPropInt(RECVINFO(m_iAmmo)),	
	RecvPropInt(RECVINFO(m_iMaxAmmo)),	
	RecvPropBool(RECVINFO(m_bSkillMarineHelping)),
	RecvPropInt			( RECVINFO( m_iHealth) ),
	RecvPropInt			( RECVINFO( m_iMaxHealth ) ),
END_RECV_TABLE()

BEGIN_PREDICTION_DATA( C_ASW_Sentry_Base )

END_PREDICTION_DATA()

bool C_ASW_Sentry_Base::s_bLoadedAssemblingIcons = false;
int  C_ASW_Sentry_Base::s_nAssemblingIconTextureID = -1;

vgui::HFont C_ASW_Sentry_Base::s_hAmmoFont = vgui::INVALID_FONT;

extern ConVar asw_sentry_gun_autobuild;

// for mousing over door health
CUtlVector<C_ASW_Sentry_Base*>	g_SentryGuns;

C_ASW_Sentry_Base::C_ASW_Sentry_Base()
{
	m_bAssembled = false;
	m_bIsInUse = false;
	m_fAssembleProgress = 0;
	m_bSkillMarineHelping = false;
	m_iLastHealth = 0;
	m_hLowHeathEffect = NULL;
	g_SentryGuns.AddToTail( this );
}


C_ASW_Sentry_Base::~C_ASW_Sentry_Base()
{
	if ( m_hLowHeathEffect )
	{
		ParticleProp()->StopEmissionAndDestroyImmediately( m_hLowHeathEffect );
		m_hLowHeathEffect = NULL;
	}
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

void C_ASW_Sentry_Base::PostDataUpdate( DataUpdateType_t updateType )
{	
	BaseClass::PostDataUpdate(updateType);
	// If this entity was new, then latch in various values no matter what.
	if ( updateType == DATA_UPDATE_CREATED )
	{
		// We want to think every frame.
		SetNextClientThink( CLIENT_THINK_ALWAYS );
	}
}

void C_ASW_Sentry_Base::ClientThink()
{
	BaseClass::ClientThink();

	UpdateDamageEffects();
}

void C_ASW_Sentry_Base::UpdateDamageEffects( void )
{
	bool bHealthChanged = false;

	if ( m_iLastHealth != GetHealth() )
	{
		bHealthChanged = true;
	}

	if ( bHealthChanged )
	{
		float flLastHealthFrac = float(m_iLastHealth) / float(GetMaxHealth());
		if ( flLastHealthFrac >= 0.3 && GetHealthFraction() < 0.3 )
		{
			if ( m_hLowHeathEffect )
				ParticleProp()->StopEmissionAndDestroyImmediately( m_hLowHeathEffect );

			m_hLowHeathEffect = ParticleProp()->Create( "criticalHealth", PATTACH_ABSORIGIN_FOLLOW, -1, Vector( 0, 0, 50 ) );
		}
		else if ( flLastHealthFrac >= 0.6 && GetHealthFraction() < 0.6 )
		{
			if ( m_hLowHeathEffect )
				ParticleProp()->StopEmissionAndDestroyImmediately( m_hLowHeathEffect );

			m_hLowHeathEffect = ParticleProp()->Create( "lowHealth", PATTACH_ABSORIGIN_FOLLOW, -1, Vector( 0, 0, 50 ) );
		}

		m_iLastHealth = GetHealth();
	}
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
	if ( asw_sentry_gun_autobuild.GetBool() )
		return false;

	return (pUser && pUser->GetAbsOrigin().DistTo(GetAbsOrigin()) < ASW_MARINE_USE_RADIUS);	// near enough?
}

bool C_ASW_Sentry_Base::GetUseAction(ASWUseAction &action, C_ASW_Marine *pUser)
{
	if (IsAssembled())
	{
		action.iUseIconTexture = GetSentryIconTextureID();
		TryLocalize( "#asw_turn_sentry", action.wszText, sizeof( action.wszText ) );
		action.UseTarget = this;
		action.fProgress = -1;
	}
	else
	{
		action.iUseIconTexture = GetSentryIconTextureID();
		TryLocalize( "#asw_assemble_sentry", action.wszText, sizeof( action.wszText ) );
		action.UseTarget = this;
		action.fProgress = GetAssembleProgress();
	}
	action.UseIconRed = 255;
	action.UseIconGreen = 255;
	action.UseIconBlue = 255;
	action.bShowUseKey = true;
	action.iInventorySlot = -1;
	return true;
}

void C_ASW_Sentry_Base::CustomPaint(int ix, int iy, int alpha)
{
	if (s_hAmmoFont == vgui::INVALID_FONT)
	{
		vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
		vgui::IScheme *pScheme = vgui::scheme()->GetIScheme(scheme);
		if (pScheme)
		{
			s_hAmmoFont = vgui::scheme()->GetIScheme(scheme)->GetFont("Default");
			//s_hAmmoFont = pScheme->GetFont("Sansman8", true);
		}
	}

	if (s_hAmmoFont == vgui::INVALID_FONT || alpha <= 0)
		return;

	int r, g, b;
	r = g = b = 255;
	if (GetAmmo() < 50)	// make ammo counter red if we're low
		g = b = 0;

	//float fScale = ScreenHeight() / 768.0f;

	// int ft = vgui::surface()->GetFontTall(s_hAmmoFont);

	// inset the ammo counter
	//ix += fScale * 3.25f;
	//iy += fScale * 3.25f;

	ix -= YRES( 6 );
	iy -= YRES( 6 );

	char cbuffer[64];
	//char cbuffer2[64];
	Q_snprintf(cbuffer, sizeof(cbuffer), "Ammo: %d", GetAmmo());
	//Q_snprintf(cbuffer2, sizeof(cbuffer2), "%d", GetAmmo());
	// drop shadow
	g_pMatSystemSurface->DrawColoredText(s_hAmmoFont, ix+1, iy+1, 0, 0, 
		0, alpha, cbuffer);
	//g_pMatSystemSurface->DrawColoredText(s_hAmmoFont, ix+1, iy+1+ft, 0, 0, 
	//	0, alpha, cbuffer2);
	// actual text
	g_pMatSystemSurface->DrawColoredText(s_hAmmoFont, ix, iy, r, g, 
		b, alpha, cbuffer);
	//g_pMatSystemSurface->DrawColoredText(s_hAmmoFont, ix, iy+ft, r, g, 
	//	b, alpha, cbuffer2);	
}

// IHealthTracked
void C_ASW_Sentry_Base::PaintHealthBar( CASWHud3DMarineNames *pSurface )
{
	float flFraction = ( GetAssembleProgress() >= 1.0f ? GetAmmoFraction() : GetAssembleProgress() );
	pSurface->PaintGenericBar( GetRenderOrigin() - Vector( 0,10,0 ), flFraction );
}
