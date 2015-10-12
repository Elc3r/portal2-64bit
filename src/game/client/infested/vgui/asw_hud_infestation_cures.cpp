#include "cbase.h"
#include "hud.h"
#include "hud_macros.h"
#include "iclientmode.h"
#include <KeyValues.h>
#include <vgui/ISurface.h>
#include <vgui/ISystem.h>
#include <vgui_controls/AnimationController.h>
#include <vgui/ILocalize.h>
#include <vgui/IVgui.h>
#include "asw_hudelement.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine_resource.h"
#include "c_asw_marine.h"
#include "hud_numericdisplay.h"
#include "hudelement.h"
#include <vgui_controls/Label.h>
#include <vgui_controls/ImagePanel.h>
#include <vgui_controls/EditablePanel.h>
#include "asw_hud_floating_number.h"
#include "engine/IEngineSound.h"
#include "c_asw_player.h"
#include "c_asw_marine.h"
#include "asw_persistent_marines.h"
#include "asw_input.h"

using namespace vgui;

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar asw_draw_hud;

#define ASW_MAX_CURES 5
#define ASW_CURES_SHOW_TIME 4.0f

class CASWHudInfestationCures : public CASW_HudElement, public vgui::EditablePanel
{
	DECLARE_CLASS_SIMPLE( CASWHudInfestationCures, vgui::EditablePanel );

public:
	CASWHudInfestationCures( const char *pElementName );
	virtual void Init( void );
	virtual void VidInit( void );
	virtual void Reset( void );
	virtual void OnTick();
	virtual bool ShouldDraw();
	virtual void ApplySchemeSettings(vgui::IScheme *pScheme);

	vgui::Label *m_pCuresLabel;
	vgui::ImagePanel *m_pCureImage[ ASW_MAX_CURES ];
	vgui::Panel *m_pBackground;
	int m_iCuresInProgress;
	float m_flLastShowTime;
	float m_flAlpha;
};	

DECLARE_HUDELEMENT( CASWHudInfestationCures );

static void MsgFunc_ShowIncapCures( bf_read &msg )
{
	CASWHudInfestationCures *pCures = GET_HUDELEMENT( CASWHudInfestationCures );
	if ( !pCures )
		return;

	pCures->m_flLastShowTime = gpGlobals->curtime;
}

CASWHudInfestationCures::CASWHudInfestationCures( const char *pElementName ) : 
	CASW_HudElement( pElementName ), vgui::EditablePanel(NULL, "ASWHudInfestationCures")
{
	SetParent( GetClientMode()->GetViewport() );
	SetHiddenBits( HIDEHUD_HEALTH | HIDEHUD_PLAYERDEAD );
	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	SetScheme(scheme);
	m_pCuresLabel = new vgui::Label(this, "CuresLabel", "");
	m_pBackground = new vgui::Panel( this, "Background" );
	for ( int i = 0; i < ASW_MAX_CURES; i++ )
	{
		m_pCureImage[ i ] = new vgui::ImagePanel( this, VarArgs( "CureImage%d", i ) );
	}

	vgui::ivgui()->AddTickSignal( GetVPanel(), 50 );
}

void CASWHudInfestationCures::Init()
{
	CASW_HudElement::Init();

	Reset();

	usermessages->HookMessage( "ShowIncapCures", MsgFunc_ShowIncapCures );
}

void CASWHudInfestationCures::Reset()
{
	m_iCuresInProgress = 0;
	m_flLastShowTime = 0;
	m_flAlpha = 0;
}

void CASWHudInfestationCures::VidInit()
{
	Reset();
}

void CASWHudInfestationCures::OnTick()
{
	C_ASW_Game_Resource *pGR = ASWGameResource();

	if ( !pGR )
		return;

	// get number of marines currently ressing someone
	int iMaxMarines = pGR->GetMaxMarineResources();
	m_iCuresInProgress = 0;
	for ( int i = 0; i < iMaxMarines; i++ )	// loop through marine entities
	{
		C_ASW_Marine_Resource *pMR = pGR->GetMarineResource( i );
		if ( !pMR )
			continue;

		C_ASW_Marine *pMarine = pMR->GetMarineEntity();
		if ( !pMarine )
			continue;

		// for each one using something, are they using an incapped marine?
		if ( pMarine->GetUsingEntity() )
		{
			C_ASW_Marine *pOtherMarine = dynamic_cast<C_ASW_Marine*>( pMarine->GetUsingEntity() );
			if ( pOtherMarine && pOtherMarine->IsIncap() )
			{
				m_iCuresInProgress++;
			}
		}
	}

	int iStashedCures = pGR->GetInfestationCuresLeft() - m_iCuresInProgress;

	// set colors of cure icons
	for ( int i = 0; i < ASW_MAX_CURES; i++ )
	{
		// invis for used up cures, solid for regular cures, flashing for cures currently being used up
		if ( i < iStashedCures )
		{
			m_pCureImage[ i ]->SetDrawColor( Color( 255, 255, 255, 255 ) );
			m_pCureImage[ i ]->SetVisible( true );
		}
		else if ( i < iStashedCures + m_iCuresInProgress )
		{
			float flFlash = 0.35f + 0.65f * sin( gpGlobals->curtime * 3.0f );
			m_pCureImage[ i ]->SetDrawColor( Color( 255, 255, 255, 255 * flFlash ) );
			m_pCureImage[ i ]->SetVisible( true );
		}
		else
		{
			m_pCureImage[ i ]->SetVisible( false );
		}
	}

	// fade out this panel when there's been no change for a while, or if shift isn't held down
	if ( m_iCuresInProgress > 0 )
	{
		m_flLastShowTime = gpGlobals->curtime;
	}
	float flDesiredAlpha = 0.0f;
	if ( gpGlobals->curtime < m_flLastShowTime + ASW_CURES_SHOW_TIME || ASWInput()->InventoryModeActive() )
	{
		flDesiredAlpha = 1.0f;
		SetVisible( true );
	}

	m_flAlpha = Approach( flDesiredAlpha, m_flAlpha, flDesiredAlpha > m_flAlpha ? 0.3f : 0.2f );
	SetAlpha( m_flAlpha * 255.0f );
	SetVisible( m_flAlpha > 0 );
}

void CASWHudInfestationCures::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings( pScheme );

	LoadControlSettings( "resource/UI/HudInfestationCures.res" );

	//m_fontLargeFloatingText = pScheme->GetFont( "DefaultExtraLarge" );
}

bool CASWHudInfestationCures::ShouldDraw()
{
	return CASW_HudElement::ShouldDraw();
}