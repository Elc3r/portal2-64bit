#include "cbase.h"
#include "asw_vgui_stylin_cam.h"
#include "vgui/ISurface.h"
#include "vgui_controls/TextImage.h"
#include "vgui_controls/ImagePanel.h"
#include <vgui/IInput.h>
#include "c_asw_marine.h"
#include "c_asw_marine_resource.h"
#include "asw_marine_profile.h"
#include "c_asw_player.h"
#include "asw_weapon_medical_satchel_shared.h"
#include "asw_vgui_computer_camera.h"
#include "asw_equipment_list.h"
#include "asw_weapon_parse.h"
#include "c_asw_game_resource.h"
#include <vgui_controls/AnimationController.h>
#include "idebugoverlaypanel.h"
#include "engine/IVDebugOverlay.h"
#include "iasw_client_vehicle.h"
#include "iclientmode.h"
#include "asw_gamerules.h"
#include "iinput.h"
#include "hud.h"
#include "c_asw_point_camera.h"
#include "asw_util_shared.h"
#include "game_timescale_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar asw_stim_cam_time("asw_stim_cam_time", "0.6", FCVAR_CHEAT, "When time scale drops below this value, the stim cam will show");
extern ConVar asw_spinning_stim_cam;

CASW_VGUI_Stylin_Cam* s_pStylinCamera = NULL;

DECLARE_HUDELEMENT( CASW_VGUI_Stylin_Cam );

CASW_VGUI_Stylin_Cam::CASW_VGUI_Stylin_Cam( const char *pElementName ) 
:	CASW_HudElement( pElementName ), BaseClass( NULL, "ASWHudStylinCam" )
{	
	vgui::Panel *pParent = GetClientMode()->GetViewport();
	SetParent( pParent );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/SwarmSchemeNew.res", "SwarmSchemeNew");
	SetScheme(scheme);
	
	m_pCameraImage = new vgui::ImagePanel(this, "StylinCameraImage");
	m_bFadingOut = false;
	m_bFadingIn = false;
}

CASW_VGUI_Stylin_Cam::~CASW_VGUI_Stylin_Cam()
{
	if (s_pStylinCamera == this)
		s_pStylinCamera = NULL;
}

// camera view takes up our full space
void CASW_VGUI_Stylin_Cam::PerformLayout()
{
	int x = ScreenWidth() * 0.01f;
	int y = ScreenHeight() * 0.40f;
	int w = GetIdealWidth();
	int h = w;

	SetBounds( x, y, w, h );
	if ( !ASWGameRules() || ASWGameRules()->GetStimEndTime() < gpGlobals->curtime )
	{
		m_pCameraImage->SetBounds( 0, 0, 0, 0 );
	}
	else
	{
		m_pCameraImage->SetBounds( 0, 0, w, h );
	}
	m_pCameraImage->SetShouldScaleImage( true );
}

void CASW_VGUI_Stylin_Cam::ApplySchemeSettings(vgui::IScheme *pScheme)
{
	BaseClass::ApplySchemeSettings(pScheme);

	SetPaintBackgroundType(0);
	SetPaintBackgroundEnabled(false);
	SetBgColor( Color(0,0,0,0) );
	SetAlpha(255);
	SetMouseInputEnabled(false);

	m_pCameraImage->SetAlpha(0);
	m_pCameraImage->SetImage("swarm/Computer/ComputerCamera");
	//m_pCameraImage->SetImage("swarm/Computer/SynTekLogo2");
	m_pCameraImage->SetShouldScaleImage(true);
	// fade the camera image in
	//if (!m_bFadingOut)
		//vgui::GetAnimationController()->RunAnimationCommand(m_pCameraImage, "Alpha", 255, 0, 0.3f, vgui::AnimationController::INTERPOLATOR_LINEAR);
}

void CASW_VGUI_Stylin_Cam::OnThink()
{
	C_ASW_Player *pLocal = C_ASW_Player::GetLocalASWPlayer();
	bool bHasMarine = pLocal && pLocal->GetMarine();
	// should fade the camera view in and out depending on if we're in slomo or not
	if (m_bFadingOut)
	{
		if (m_pCameraImage->GetAlpha() <= 0)
		{
			m_bFadingOut = false;
			m_bFadingIn= false;
		}
	}
	else if (m_bFadingIn)
	{
		if (m_pCameraImage->GetAlpha() >= 255)
		{
			m_bFadingIn = false;
			m_bFadingOut = false;
		}
	}
	else
	{
		if (ASWGameRules())
		{
			bool bShowCam = ASWGameRules()->ShouldForceStylinCam() || GameTimescale()->GetCurrentTimescale() <= asw_stim_cam_time.GetFloat() && ASWGameRules()->GetStimEndTime() >= gpGlobals->curtime && bHasMarine;
			if (bShowCam)
			{
				// check if there's a mapper designed camera turned on
				C_PointCamera *pCameraEnt = GetPointCameraList();
				bool bMapperCam = false;
				for ( int cameraNum = 0; pCameraEnt != NULL; pCameraEnt = pCameraEnt->m_pNext )
				{
					if ( pCameraEnt != pLocal->GetStimCam() && pCameraEnt->IsActive() && !pCameraEnt->IsDormant()
							&& !(ASW_IsSecurityCam(pCameraEnt) && asw_stim_cam_time.GetFloat()!=2.0f))
					{							
						bMapperCam = true;
						break;
					}
					++cameraNum;
				}
				if (!bMapperCam && !asw_spinning_stim_cam.GetBool())	// don't show the cam if the mapper hasn't set a specific view, unless the convar is set
					bShowCam = false;
			}
			if (!bShowCam)
			{
				m_bFadingOut = true;
				m_bFadingIn = false;
				vgui::GetAnimationController()->RunAnimationCommand(m_pCameraImage, "Alpha", 0, 0, 1.0f, vgui::AnimationController::INTERPOLATOR_LINEAR);
				vgui::GetAnimationController()->RunAnimationCommand(m_pCameraImage, "wide", 0, 0, 0.5f, vgui::AnimationController::INTERPOLATOR_LINEAR);
				vgui::GetAnimationController()->RunAnimationCommand(m_pCameraImage, "tall", 0, 0, 0.5f, vgui::AnimationController::INTERPOLATOR_LINEAR);
			}
			else
			{
				m_bFadingIn = true;
				m_bFadingOut = false;
				vgui::GetAnimationController()->RunAnimationCommand(m_pCameraImage, "Alpha", 255, 0, 0.5f, vgui::AnimationController::INTERPOLATOR_LINEAR);
				vgui::GetAnimationController()->RunAnimationCommand(m_pCameraImage, "wide", GetIdealWidth(), 0, 0.5f, vgui::AnimationController::INTERPOLATOR_LINEAR);
				vgui::GetAnimationController()->RunAnimationCommand(m_pCameraImage, "tall", GetIdealWidth(), 0, 0.5f, vgui::AnimationController::INTERPOLATOR_LINEAR);
			}
		}
	}
}

int CASW_VGUI_Stylin_Cam::GetIdealWidth()
{
	return ScreenHeight() * 0.23f;
}