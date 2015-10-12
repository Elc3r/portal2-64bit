#include "cbase.h"
#include "vgui/ISurface.h"
#include "vgui_controls/TextImage.h"
#include "vgui_controls/ImagePanel.h"
#include "vgui_controls/Button.h"
#include <vgui/IInput.h>
#include "c_asw_marine.h"
#include "c_asw_marine_resource.h"
#include "asw_marine_profile.h"
#include "c_asw_player.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "c_asw_game_resource.h"
#include <vgui_controls/AnimationController.h>
#include <vgui_controls/Label.h>
#include "idebugoverlaypanel.h"
#include "engine/IVDebugOverlay.h"
#include "iasw_client_vehicle.h"
#include "iclientmode.h"
#include "asw_gamerules.h"
#include "iinput.h"
#include "hud.h"
#include "asw_vgui_force_ready_timer.h"
#include "vgui_controls/AnimationController.h"
#include <vgui/IVGUI.h>


// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

CASW_VGUI_Force_Ready_Timer::CASW_VGUI_Force_Ready_Timer( vgui::Panel *pParent, const char *pElementName )
:	vgui::EditablePanel( pParent, pElementName )
{	
	SetProportional( true );

	m_pBackgroundPanel = new vgui::Panel( this, "ForceReadyTimerBackground" );

	m_pDetonationGlowLabel = new vgui::Label(this, "ForceReadyGlowLabel", "#asw_force_ready_timer");
	m_pDetonationLabel = new vgui::Label(this, "ForceReadyLabel", "#asw_force_ready_timer");

	m_pCountdownGlowLabel = new vgui::Label(this, "CountdownGlowLabel", "");
	m_pCountdownLabel = new vgui::Label(this, "CountdownLabel", "");

	m_pNotReadyButton = new vgui::Button( this, "NotReadyButton", "\"I'm not ready!\"", this, "NotReadyButton" );	// TODO: Localize

	vgui::ivgui()->AddTickSignal( GetVPanel() );

	m_iTimeLeft = 0;
}

void CASW_VGUI_Force_Ready_Timer::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	LoadControlSettings( "resource/UI/ForceReadyTimer.res" );
}

void CASW_VGUI_Force_Ready_Timer::OnTick()
{
	if ( !ASWGameRules() )
		return;

	float flForceReadyTime = ASWGameRules()->GetForceReadyTime();
	if ( flForceReadyTime <= 0 || flForceReadyTime < gpGlobals->curtime )
	{
		SetVisible( false );
	}
	else
	{
		SetVisible( true );

		int iTimeLeft = flForceReadyTime - gpGlobals->curtime;

		if (iTimeLeft != m_iTimeLeft)
		{
			m_iTimeLeft = iTimeLeft;
			if (iTimeLeft >= 0)
			{
				char buffer[8];
				Q_snprintf(buffer, sizeof(buffer), "%d", iTimeLeft);

				wchar_t wnumber[8];
				g_pVGuiLocalize->ConvertANSIToUnicode(buffer, wnumber, sizeof( wnumber ));

				m_pCountdownLabel->SetText(wnumber);
				m_pCountdownGlowLabel->SetText(wnumber);
			}
			else
			{
				m_pCountdownLabel->SetText("");
				m_pCountdownGlowLabel->SetText("");				
			}

			// check for playing speech
			if ( iTimeLeft <= 5 )
			{
				CLocalPlayerFilter filter;
				C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ForceReady.Beep" );
			}
		}
	}
}

void CASW_VGUI_Force_Ready_Timer::OnCommand( const char *command )
{
	if ( stricmp( command, "NotReadyButton" ) == 0 )
	{
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWInterface.Button3" );

		C_ASW_Player* player = C_ASW_Player::GetLocalASWPlayer();
		if ( player )
		{
			engine->ClientCmd( "cl_ready 0" );
		}
	}

	BaseClass::OnCommand(command);
}
