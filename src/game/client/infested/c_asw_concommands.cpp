#include "cbase.h"
#include "input.h"
#include "c_asw_player.h"
#include "c_asw_marine_resource.h"
#include "c_asw_game_resource.h"
#include "c_asw_marine.h"
#include "c_asw_weapon.h"
#include "c_asw_objective.h"
#include "asw_gamerules.h"
#include "asw_marine_profile.h"
#include "c_asw_generic_emitter.h"
#include "c_asw_generic_emitter_entity.h"
#include "clientmode_asw.h"
#include "asw_vgui_edit_emitter.h"
#include "engine/IEngineSound.h"
#include "c_asw_jeep_clientside.h"
#include "vgui\asw_hud_minimap.h"
#include "vgui\asw_hud_objective.h"
#include "asw_vgui_manipulator.h"
#include "c_asw_camera_volume.h"
#include "c_asw_mesh_emitter_entity.h"
#include "MedalCollectionPanel.h"
#include "PlayerListPanel.h"
#include "PlayerListContainer.h"
#include "steam/isteamclient.h"
#include "steam/steam_api.h"
#include "steam/ISteamUserItems.h"
#include "BriefingPropertySheet.h"
#include "MissionPanel.h"
#include "asw_persistent_marines.h"
#include "asw_marine_skills.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

bool g_asw_fixed_cam = false;
Vector g_asw_vec_fixed_cam(-276.03076, -530.74951, -196.65625);
QAngle g_asw_ang_fixed_cam(42.610226, 90.289375, 0);

extern ConVar cam_idealdist;
extern ConVar cam_idealpitch;
extern ConVar cam_idealyaw;
extern ConVar asw_persistent_marines;
extern ConVar asw_item_hotbar_hud;

extern vgui::DHANDLE<vgui::Frame> g_hBriefingFrame;

// displays the mission objectives in the game resource
void ListObjectives(void)
{
	C_ASW_Game_Resource *pGameResource = ASWGameResource();
	if ( !pGameResource )
		return;

	for (int i=0;i<12;i++)
	{
		if ( pGameResource->GetObjective(i) == NULL )
			Msg("Objective %d = empty\n", i);
	}
}

static ConCommand listobjectives("listobjectives", ListObjectives, "Shows names of objectives in the objectives array", FCVAR_CHEAT);

void asw_credits_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
	{
		pPlayer->LaunchCredits();
	}
}
static ConCommand asw_credits("asw_credits", asw_credits_f, "Test shows credits", FCVAR_CHEAT);


void asw_cain_mail_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
	{
		pPlayer->LaunchCainMail();
	}
}
static ConCommand asw_cain_mail("asw_cain_mail", asw_cain_mail_f, "Test shows cain mail", FCVAR_CHEAT);


void CC_ASWEditEmitterFrame(void)
{
	using namespace vgui;

	// find the asw player
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (!pPlayer)
		return;

	// fine the nearest emitter
	float distance = 0;
	float best_distance = 0;
	C_ASW_Emitter* pEmitter = NULL;
	C_ASW_Emitter* pTemp = NULL;

	unsigned int c = ClientEntityList().GetHighestEntityIndex();
	for ( unsigned int i = 0; i <= c; i++ )
	{
		C_BaseEntity *e = ClientEntityList().GetBaseEntity( i );
		if ( !e )
			continue;

		pTemp = dynamic_cast<C_ASW_Emitter*>(e);
		if (pTemp)
		{
			distance = pTemp->GetAbsOrigin().DistTo(pPlayer->GetAbsOrigin());
			if (best_distance == 0 || distance < best_distance)
			{
				best_distance = distance;
				pEmitter = pTemp;
			}
		}
	}

	if (pEmitter == NULL)
	{
		Msg("Couldn't find any asw_emitter to edit\n");
		return;
	}

	// create the basic frame which holds our briefing panels
	CASW_VGUI_Edit_Emitter* pEditEmitterFrame = new CASW_VGUI_Edit_Emitter( GetClientMode()->GetViewport(), "EditEmitterFrame" );
	//HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/SourceScheme.res", "SourceScheme");
	pEditEmitterFrame->SetScheme(scheme);	
	pEditEmitterFrame->Activate();// set visible, move to front, request focus	
	pEditEmitterFrame->SetEmitter((C_ASW_Emitter*) pEmitter);
	pEditEmitterFrame->InitFrom((C_ASW_Emitter*) pEmitter);
}

static ConCommand ASW_EditEmitterFrame("ASW_EditEmitterFrame", CC_ASWEditEmitterFrame, "The vgui panel used to edit emitters", FCVAR_CHEAT);


void ASW_MessageLog_f(void)
{
	// find the asw player
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
		pPlayer->ShowMessageLog();
}
static ConCommand ASW_MessageLog("ASW_MessageLog", ASW_MessageLog_f, "Shows a log of info messages you've read so far in this mission", 0);


void ASW_InvNext_f()
{
	//if ( asw_item_hotbar_hud.GetBool() )
	//	return;

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();

	if (pPlayer && pPlayer->GetMarine())
	{
		C_ASW_Marine *pMarine = pPlayer->GetMarine();
		if (pMarine->GetFlags() & FL_FROZEN)	// don't allow this if the marine is frozen
			return;

		C_BaseCombatWeapon *pCurrent = pMarine->GetActiveWeapon();		
		int c = GetInventoryEquipSlots();
		if (c <= 0)
			return;
		int current = -1;
		int target = 0;
		if (!pCurrent)
		{
			current = GetInventoryEquipSlots() + 1;
		}
		else
		{
			for (int i=0;i<c;i++)
			{
				C_BaseCombatWeapon *pWeapon = pMarine->GetWeapon(i);
				if (pWeapon == pCurrent)
				{
					current = i;
					break;
				}
			}
		}
		if ( current == -1 )
			return;
		// find the first weapon above ours
		target = current;
		if ( target == GetInventoryEquipSlots() + 1 )
			target = -1;
		C_ASW_Weapon *pNewWeapon = NULL;
		while (pNewWeapon == NULL)
		{			
			target++;
			if (target >= c)
			{
				if (!pCurrent)	// if we've gone all the way around and have no weapon, that means we're carrying no switchable weapons, so bail
					return;
				target = 0;
			}
			if (target == current)
				break;
			pNewWeapon = dynamic_cast<C_ASW_Weapon*>(pMarine->GetWeapon(target));
			if ( pNewWeapon && !pNewWeapon->ASWCanBeSelected() )
				pNewWeapon = NULL;
		}		
		//Msg("Client switching to weapon %d\n", target);
		if (target != current && pNewWeapon)
		{
			::input->MakeWeaponSelection( pNewWeapon );
		}
	}
}
ConCommand ASW_InvNext( "ASW_InvNext", ASW_InvNext_f, "Makes your marine select the next weapon", 0 );

void ASW_InvPrev_f()
{
	//if ( asw_item_hotbar_hud.GetBool() )
	//	return;

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();

	if (pPlayer && pPlayer->GetMarine())
	{
		C_ASW_Marine *pMarine = pPlayer->GetMarine();
		if (pMarine->GetFlags() & FL_FROZEN)	// don't allow this if the marine is frozen
			return;
		C_BaseCombatWeapon *pCurrent = pMarine->GetActiveWeapon();	
		int c = GetInventoryEquipSlots();
		if (c <= 0)
			return;
		int current = -1;
		int target = 0;
		if (!pCurrent)
		{
			current = GetInventoryEquipSlots() + 1;
		}
		else
		{
			for (int i=0;i<c;i++)
			{
				C_BaseCombatWeapon *pWeapon = pMarine->GetWeapon(i);
				if (pWeapon == pCurrent)
				{
					current = i;
					break;
				}
			}
		}
		if (current == -1)
			return;
		// find the first weapon above ours
		target = current;
		C_ASW_Weapon *pNewWeapon = NULL;
		while (pNewWeapon == NULL)
		{			
			target--;
			if (target < 0)
			{
				if (!pCurrent)	// if we've gone all the way around and have no weapon, that means we're carrying no switchable weapons, so bail
					return;
				target = c-1;
			}
			if (target == current)
				break;
			pNewWeapon = dynamic_cast<C_ASW_Weapon*>(pMarine->GetWeapon(target));
			if ( pNewWeapon && !pNewWeapon->ASWCanBeSelected() )
				pNewWeapon = NULL;
		}		
		//Msg("Client switching to weapon %d\n", target);
		if (target != current && pNewWeapon)
		{
			::input->MakeWeaponSelection( pNewWeapon );
		}
	}
}
ConCommand ASW_InvPrev( "ASW_InvPrev", ASW_InvPrev_f, "Makes your marine select the previous weapon", 0 );

void ASW_LastInv_f()
{
	// FIXME: This only works because we have 2 weapons...
	// If we give the player more than 2 we'll need some better logic here
	ASW_InvPrev_f();
}
ConCommand asw_lastinv( "asw_lastinv", ASW_LastInv_f, "Makes your marine swap to the last weapon used", 0 );


// Binds for activating primary/secondary/extra items

void ASW_ActivatePrimary_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();

	if (pPlayer && pPlayer->GetMarine())
	{
		pPlayer->ActivateInventoryItem( 0, true );
	}
}
void ASW_ActivateSecondary_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();

	if (pPlayer && pPlayer->GetMarine())
	{
		pPlayer->ActivateInventoryItem( 1, true );
	}
}
void ASW_ActivateExtra_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();

	if (pPlayer && pPlayer->GetMarine())
	{
		pPlayer->ActivateInventoryItem( 2, true );
	}
}
ConCommand ASW_ActivatePrimary( "ASW_ActivatePrimary", ASW_ActivatePrimary_f, "Activates the item in your primary inventory slot", 0 );
ConCommand ASW_ActivateSecondary( "ASW_ActivateSecondary", ASW_ActivateSecondary_f, "Activates the item in your secondary inventory slot", 0 );
ConCommand ASW_ActivateExtra( "ASW_ActivateExtra", ASW_ActivateExtra_f, "Activates the item in your extra inventory slot", 0 );

void ASW_SwitchToPrimary_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();

	if (pPlayer && pPlayer->GetMarine())
	{
		// testing activating items in slots by pressing key, without having people rebind keys - set back to false when test is over
		pPlayer->ActivateInventoryItem( 0, true );
	}
}
void ASW_SwitchToSecondary_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();

	if (pPlayer && pPlayer->GetMarine())
	{
		// testing activating items in slots by pressing key, without having people rebind keys - set back to false when test is over
		pPlayer->ActivateInventoryItem( 1, true );
	}
}
void ASW_SwitchToExtra_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();

	if (pPlayer && pPlayer->GetMarine())
	{
		// testing activating items in slots by pressing key, without having people rebind keys - set back to false when test is over
		pPlayer->ActivateInventoryItem( 2, true );
	}
}
void ASW_SwitchToSlot4_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();

	if (pPlayer && pPlayer->GetMarine())
	{
		// testing activating items in slots by pressing key, without having people rebind keys - set back to false when test is over
		pPlayer->ActivateInventoryItem( 3, true );
	}
}
void ASW_SwitchToSlot5_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();

	if (pPlayer && pPlayer->GetMarine() && GetInventoryEquipSlots() <= 5 )
	{
		// testing activating items in slots by pressing key, without having people rebind keys - set back to false when test is over
		pPlayer->ActivateInventoryItem( 4, true );
	}
}
ConCommand ASW_SwitchToPrimary( "ASW_SwitchToPrimary", ASW_SwitchToPrimary_f, "Switches to the item in your primary inventory slot", 0 );
ConCommand ASW_SwitchToSecondary( "ASW_SwitchToSecondary", ASW_SwitchToSecondary_f, "Switches to the item in your secondary inventory slot", 0 );
ConCommand ASW_SwitchToExtra( "ASW_SwitchToExtra", ASW_SwitchToExtra_f, "Switches to the item in your extra inventory slot", 0 );
ConCommand ASW_SwitchToSlot4( "ASW_SwitchToSlot4", ASW_SwitchToSlot4_f, "Switches to the fourth slot in your hotbar", 0 );
ConCommand ASW_SwitchToSlot5( "ASW_SwitchToSlot5", ASW_SwitchToSlot5_f, "Switches to the fourth slot in your hotbar", 0 );

void ASW_FixCamSet_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
	{
		g_asw_fixed_cam = true;
		g_asw_vec_fixed_cam = pPlayer->EyePosition();
		g_asw_ang_fixed_cam = pPlayer->EyeAngles();
		g_asw_ang_fixed_cam[ROLL] = 0;
	}
}
ConCommand ASW_FixCamSet( "ASW_FixCamSet", ASW_FixCamSet_f, "Locks the camera in this position", FCVAR_CHEAT );

void ASW_FixCam_f()
{	
	g_asw_fixed_cam = !g_asw_fixed_cam;
	if (g_asw_fixed_cam)
		Msg("Camera locked");
	else
		Msg("Camera unlocked");
}
ConCommand ASW_FixCam( "ASW_FixCam", ASW_FixCam_f, "Toggles camera lock", FCVAR_CHEAT );

C_ASW_PropJeep_Clientside* g_pJeep = NULL;
void asw_make_jeep_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
	{
		C_ASW_PropJeep_Clientside* pJeep = C_ASW_PropJeep_Clientside::CreateNew(false);
		pJeep->SetAbsOrigin(pPlayer->GetAbsOrigin());
		pJeep->Initialize();
		g_pJeep = pJeep;
		// need to set player?
	}
}
ConCommand asw_make_jeep( "asw_make_jeep", asw_make_jeep_f, "Creates a clientside jeep", FCVAR_CHEAT );


void asw_make_jeep_phys_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer && g_pJeep)
	{
		g_pJeep->InitPhysics();
	}
}
ConCommand asw_make_jeep_phys( "asw_make_jeep_phys", asw_make_jeep_phys_f, "Creates physics for test clientside jeep", FCVAR_CHEAT );

/*
void asw_snow_test_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer && pPlayer->GetMarine())
	{
		int i = atoi( args[1] );
		if (i == 0)
		{
			pPlayer->GetMarine()->m_hSnowEmitter->m_bLocalCoordSpace = false;
			pPlayer->GetMarine()->m_hSnowEmitter->m_bWrapParticlesToSpawnBounds = false;
		}
		else if (i == 1)
		{
			pPlayer->GetMarine()->m_hSnowEmitter->m_bLocalCoordSpace = true;
			pPlayer->GetMarine()->m_hSnowEmitter->m_bWrapParticlesToSpawnBounds = false;
		}
		else if (i == 2)
		{
			pPlayer->GetMarine()->m_hSnowEmitter->m_bLocalCoordSpace = true;
			pPlayer->GetMarine()->m_hSnowEmitter->m_bWrapParticlesToSpawnBounds = true;
		}
		else if (i == 3)
		{
			pPlayer->GetMarine()->m_hSnowEmitter->m_bLocalCoordSpace = false;
			pPlayer->GetMarine()->m_hSnowEmitter->m_bWrapParticlesToSpawnBounds = true;
		}
	}
}
ConCommand asw_snow_test( "asw_snow_test", asw_snow_test_f, "Changes snow emitter state", FCVAR_CHEAT );
*/




void asw_minimap_scale_f( const CCommand &args )
{
	CASWHudMinimap *pMiniMap = GET_HUDELEMENT( CASWHudObjective )->GetMinimap();
	if (!pMiniMap)
		return;

	if (args.ArgC() == 2)
	{		
		pMiniMap->m_fMapScale = atof( args[1] );
		Msg("Set minimap scale to %f\n", pMiniMap->m_fMapScale);
	}
}
ConCommand asw_minimap_scale( "asw_minimap_scale", asw_minimap_scale_f, "Overrides scale of the minimap", FCVAR_CHEAT );

void asw_entindex_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
	{
		Msg("Hidehud is %d\n", pPlayer->m_Local.m_iHideHUD);		
		Msg("Local player entity index is %d\n", pPlayer->entindex());
		if (pPlayer->GetMarine())
		{
			Msg("  and your current marine's entity index is %d\n", pPlayer->GetMarine()->entindex());
			if (pPlayer->GetMarine()->GetMarineResource())
			{
				Msg("    and your current marine's marine info's entity index is %d\n", pPlayer->GetMarine()->GetMarineResource()->entindex());
			}
			else
			{
				Msg("    and your current marine has no marine info\n");
			}
		}
		else
		{
			Msg("  and you have no current marine\n");
		}
	}
	else
	{
		Msg("No local player!\n");
	}
}
ConCommand asw_entindex( "asw_entindex", asw_entindex_f, "Returns the entity index of the player", FCVAR_CHEAT );

void asw_marine_client_anim_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
	{
		CASW_Marine *pMarine = pPlayer->GetMarine();
		if (pMarine)
		{
			Msg("Marine playing sequence %d (%s) A:%s\n", pMarine->GetSequence(),
				pMarine->GetSequenceName(pMarine->GetSequence()),
				pMarine->GetSequenceActivityName(pMarine->GetSequence()));
			int iLayers = pMarine->GetNumAnimOverlays();
			Msg("Layers: %d\n", iLayers);
			for (int i=0;i<iLayers;i++)
			{
				C_AnimationLayer* pLayer = pMarine->GetAnimOverlay(i);
				if (!pLayer)
				{
					Msg("Layer %d is null\n", i);
				}
				else
				{
					int iSeq = pLayer->GetSequence();
					Msg("Layer %d sequence %d (%s) A:%s W:%f C:%f\n", i, iSeq, pMarine->GetSequenceName(iSeq),
						pMarine->GetSequenceActivityName(iSeq), pLayer->GetWeight(), pLayer->GetCycle());
				}
			}
		}
		else
		{
			Msg("No Marine to list anims on\n");
		}
	}
	else
	{
		Msg("No local player!\n");
	}
}
ConCommand asw_marine_client_anim( "asw_marine_client_anim", asw_marine_client_anim_f, "Lists animation playing on the client's current marine", FCVAR_CHEAT );

/*
void asw_campaign_test_f()
{
	if (!ASWGameRules())
		return;

	C_ASW_Game_Resource* pGameResource = ASWGameRules()->ASWGameResource();
	if (!pGameResource)
		return;

	Msg("Making test campaign...\n");
	ASWGameRules()->m_pCampaignInfo = new CASW_Campaign_Info;
	if (ASWGameRules()->m_pCampaignInfo)
	{
		Msg("Loading jacob campaign into it\n");
		ASWGameRules()->m_pCampaignInfo->LoadCampaign("jacob");
		int num_missions = ASWGameRules()->m_pCampaignInfo->GetNumMissions();
		Msg("  Num Missions = %d\n", num_missions);
		for (int i=0;i<num_missions;i++)
		{
			Msg("Mission %d name is %s\n", i, ASWGameRules()->m_pCampaignInfo->GetMission(i)->m_MissionName);
		}
	}
}
ConCommand asw_campaign_test( "asw_campaign_test", asw_campaign_test_f, "Campaign code test function", FCVAR_CHEAT );

void asw_campaign_panel_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
		pPlayer->LaunchCampaignFrame();
}
ConCommand asw_campaign_panel( "asw_campaign_panel", asw_campaign_panel_f, "Campaign panel test function", FCVAR_CHEAT );
*/

void asw_edit_panel_f( const CCommand &args )
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (!pPlayer)
		return;
	if (!GetClientMode()->GetViewport())
	{
		Msg("No viewport!\n");
		return;
	}
	GetClientMode()->GetViewport();
	vgui::Panel *pPanel = GetClientMode()->GetViewport()->FindChildByName(args[1], true);
	if (pPanel)
	{
		vgui::Panel *pParent = GetClientModeASW()->m_hCampaignFrame.Get();
		if (!pParent)
			pParent = GetClientModeASW()->GetViewport();
		CASW_VGUI_Manipulator::EditPanel( pParent, pPanel );
	}
	else
	{
		CASW_VGUI_Manipulator::EditPanel(NULL, NULL);
		Msg("No panel found with that name in viewport! Clearing manipulator.\n");
	}
}
ConCommand asw_edit_panel( "asw_edit_panel", asw_edit_panel_f, "ASW Edit a VGUI panel by name", FCVAR_CHEAT );
void asw_marine_update_visibility_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer && pPlayer->GetMarine())
	{
		pPlayer->GetMarine()->UpdateVisibility();
	}
}
ConCommand asw_marine_update_visibility( "asw_marine_update_visibility", asw_marine_update_visibility_f, "Updates marine visibility", FCVAR_CHEAT );

void asw_camera_volume_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer && pPlayer->GetMarine())
	{
		Msg("Marine inside camera volume = %d\n", C_ASW_Camera_Volume::IsPointInCameraVolume(pPlayer->GetMarine()->GetAbsOrigin()));
	}
}
ConCommand asw_camera_volume( "asw_camera_volume", asw_camera_volume_f, "check if the marine is inside an asw_camera_control volume", FCVAR_CHEAT );

void asw_camera_report_defaults_f()
{
	QAngle default_ang(cam_idealpitch.GetFloat(),cam_idealyaw.GetFloat(),0);
	Vector default_dir;
	AngleVectors(default_ang, &default_dir);
	Msg("Default dir: %f, %f, %f\n", default_dir.x, default_dir.y, default_dir.z);
	default_dir *= -cam_idealdist.GetFloat();
	Msg("Default offset: %f, %f, %f\n", default_dir.x, default_dir.y, default_dir.z);
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
	{
		Msg("RTS cam is at: %f, %f, %f\n", VectorExpand( pPlayer->GetAbsOrigin() ) );
	}
}
ConCommand asw_camera_report_defaults( "asw_camera_report_defaults", asw_camera_report_defaults_f, "Report default vectors on the camera based on current settings", FCVAR_CHEAT );



void asw_mesh_emitter_test_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer && pPlayer->GetMarine())
	{
		C_ASW_Marine *pMarine = pPlayer->GetMarine();
		C_ASW_Mesh_Emitter *pEmitter = new C_ASW_Mesh_Emitter;
		if (pEmitter)
		{
			if (pEmitter->InitializeAsClientEntity( "models/swarm/DroneGibs/dronepart01.mdl", false ))
			{
				Vector vecForward;
				AngleVectors(pMarine->GetAbsAngles(), &vecForward);
				Vector vecEmitterPos = pMarine->GetAbsOrigin() + vecForward * 200.0f;
				Q_snprintf(pEmitter->m_szTemplateName, sizeof(pEmitter->m_szTemplateName), "dronegiblots");
				pEmitter->m_fScale = 1.0f;
				pEmitter->m_bEmit = true;
				pEmitter->SetAbsOrigin(vecEmitterPos);
				pEmitter->CreateEmitter(vec3_origin);
				pEmitter->SetAbsOrigin(vecEmitterPos);
				pEmitter->SetDieTime(gpGlobals->curtime + 15.0f);
			}
			else
			{
				pEmitter->Release();
			}
		}
	}
}
ConCommand asw_mesh_emitter_test( "asw_mesh_emitter_test", asw_mesh_emitter_test_f, "Test spawning a clientside mesh emitter", FCVAR_CHEAT );


void ShowPlayerList()
{
	using namespace vgui;

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (!pPlayer)
		return;

	if (engine->IsLevelMainMenuBackground())		// don't show player list on main menu
	{		
		return;
	}
	vgui::Panel *pContainer = GetClientMode()->GetViewport()->FindChildByName("g_PlayerListFrame", true);
	if (pContainer)	
	{
		pContainer->SetVisible(false);
		pContainer->MarkForDeletion();
		pContainer = NULL;
		return;
	}

	vgui::Frame* pFrame = NULL;

	if (g_hBriefingFrame.Get())
		pContainer = new PlayerListContainer( g_hBriefingFrame.Get(), "g_PlayerListFrame" );
	else
	{
		if (GetClientModeASW()->m_hCampaignFrame.Get())
		{
			pContainer = new PlayerListContainer( GetClientModeASW()->m_hCampaignFrame.Get(), "g_PlayerListFrame" );
		}
		else
		{
			if (GetClientModeASW()->m_hMissionCompleteFrame.Get())
			{
				pContainer = new PlayerListContainer( GetClientModeASW()->m_hMissionCompleteFrame.Get(), "g_PlayerListFrame" );
			}
			else
			{
				pFrame = new PlayerListContainerFrame( GetClientMode()->GetViewport(), "g_PlayerListFrame" );
				pContainer = pFrame;
			}
		}
	}
	HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	pContainer->SetScheme(scheme);		

	// the panel to show the info
	PlayerListPanel *playerlistpanel = new PlayerListPanel( pContainer, "PlayerListPanel" );
	playerlistpanel->SetVisible( true );	

	if (!pContainer)
	{
		Msg("Error: Player list pContainer frame was closed immediately on opening\n");
	}
	else
	{
		pContainer->RequestFocus();
		pContainer->SetVisible(true);
		pContainer->SetEnabled(true);
		pContainer->SetKeyBoardInputEnabled(false);
		pContainer->SetZPos(200);		
	}
}

static ConCommand playerlist("playerlist", ShowPlayerList, "Shows the player list and allows voting", 0);

ConVar asw_last_ingame_briefing_panel( "asw_last_ingame_briefing_panel", "0", FCVAR_NONE );

void ShowInGameBriefing()
{
	using namespace vgui;

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (!pPlayer || !pPlayer->GetMarine())
		return;

	if (engine->IsLevelMainMenuBackground())		// don't show player list on main menu
	{		
		return;
	}
	vgui::Panel *pContainer = GetClientMode()->GetViewport()->FindChildByName("InGameBriefingContainer", true);
	if (pContainer)	
	{
		pContainer->SetVisible(false);
		pContainer->MarkForDeletion();
		pContainer = NULL;
		return;
	}

	if (g_hBriefingFrame.Get() || GetClientModeASW()->m_hCampaignFrame.Get() || GetClientModeASW()->m_hMissionCompleteFrame.Get())
	{
		return;
	}

	vgui::Frame* pFrame = new InGameMissionPanelFrame( GetClientMode()->GetViewport(), "InGameBriefingContainer" );
	HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	pFrame->SetScheme(scheme);	

	// our tabbed sheet
	BriefingPropertySheet *pBriefingPropertySheet = new BriefingPropertySheet( pFrame, "BriefingSheet");
	pBriefingPropertySheet->SetPos(0,0);
	pBriefingPropertySheet->SetSize( pFrame->GetWide(), pFrame->GetTall() );
	pBriefingPropertySheet->SetVisible(true);

	// the panel to show the info
	MissionPanel *missionpanel = new MissionPanel( pBriefingPropertySheet, "MissionPanel" );
	missionpanel->SetVisible( true );	

	// TODO: Panel for showing marine attributes

	if (!pFrame)
	{
		Msg("Error: ingame briefing frame was closed immediately on opening\n");
	}
	else
	{
		pBriefingPropertySheet->SetTabWidth( ScreenWidth()/6.0f );
		pBriefingPropertySheet->AddPageCustomButton(missionpanel, "MISSION", scheme);
		pBriefingPropertySheet->m_bFinishedAddingPages = true;
		if ( asw_last_ingame_briefing_panel.GetInt() == 0 )
		{
			pBriefingPropertySheet->SetActivePage( missionpanel );
		}
		else
		{
			//pBriefingPropertySheet->SetActivePage( pRosterDetailsPanel );
		}

		pFrame->RequestFocus();
		pFrame->SetVisible(true);
		pFrame->SetEnabled(true);
		pFrame->SetKeyBoardInputEnabled(false);
		pFrame->SetZPos(200);		
		GetClientModeASW()->m_hInGameBriefingFrame = pFrame;
	}
}

static ConCommand ingamebriefing("ingamebriefing", ShowInGameBriefing, "Shows the mission briefing panel", 0);


void ShowMedalCollection()
{
	using namespace vgui;

	vgui::Panel *pMedalPanel = GetClientMode()->GetViewport()->FindChildByName("MedalCollectionPanel", true);
	if (pMedalPanel)	
	{
		pMedalPanel->SetVisible(false);
		pMedalPanel->MarkForDeletion();
		pMedalPanel = NULL;
		return;
	}

	vgui::Frame* pFrame = NULL;
	// create the basic frame which holds our briefing panels
	//Msg("Assigning player list frame\n");
	if (g_hBriefingFrame.Get())	// todo: handle if they bring it up during debrief or campaign map too
		pMedalPanel = new vgui::Panel( g_hBriefingFrame.Get(), "MedalCollectionPanel" );
	else
	{
		pFrame = new vgui::Frame( GetClientMode()->GetViewport(), "MedalCollectionPanel" );
		pMedalPanel = pFrame;
	}
	HScheme scheme = vgui::scheme()->LoadSchemeFromFile("resource/swarm/SwarmScheme.res", "SwarmScheme");
	pMedalPanel->SetScheme(scheme);
	pMedalPanel->SetBounds(0, 0, GetClientMode()->GetViewport()->GetWide(), GetClientMode()->GetViewport()->GetTall());
	//pMedalPanel->SetPos(GetClientMode()->GetViewport()->GetWide() * 0.15f, GetClientMode()->GetViewport()->GetTall() * 0.15f);
	//pMedalPanel->SetSize( GetClientMode()->GetViewport()->GetWide() * 0.7f, GetClientMode()->GetViewport()->GetTall() * 0.7f );

	if (pFrame)
	{		
		pFrame->SetMoveable(false);
		pFrame->SetSizeable(false);
		pFrame->SetMenuButtonVisible(false);
		pFrame->SetMaximizeButtonVisible(false);
		pFrame->SetMinimizeToSysTrayButtonVisible(false);
		pFrame->SetCloseButtonVisible(true);
		pFrame->SetTitleBarVisible(false);
	}
	pMedalPanel->SetPaintBackgroundEnabled(false);
	pMedalPanel->SetBgColor(Color(0,0,0, 192));

	// the panel to show the info
	MedalCollectionPanel *collection = new MedalCollectionPanel( pMedalPanel, "Collection" );
	collection->SetVisible( true );
	collection->SetBounds(0, 0, pMedalPanel->GetWide(),pMedalPanel->GetTall());

	if (!pMedalPanel)
	{
		Msg("Error: pMedalPanel frame was closed immediately on opening\n");
	}
	else
	{
		pMedalPanel->RequestFocus();
		pMedalPanel->SetVisible(true);
		pMedalPanel->SetEnabled(true);
		pMedalPanel->SetKeyBoardInputEnabled(false);
		pMedalPanel->SetZPos(200);		
	}
}

//static ConCommand asw_medals("asw_medals", ShowMedalCollection, "Shows the players medal collection", FCVAR_CHEAT);



void asw_list_sounds_f()
{
	Msg("listing all sounds\n");

	CUtlVector< SndInfo_t > sndlist;
	enginesound->GetActiveSounds(sndlist);
	for (int i=0;i<sndlist.Count();i++)
	{
		//SndInfo_t& sound = sndlist[i];
		//Msg("sound %d: %s\n", i, sound.m);
		Msg("sound %d\n", i);
	}
}
ConCommand asw_sounds("asw_sounds", asw_list_sounds_f, "lists sounds playing", 0);

void asw_test_music_f()
{
	Msg("listing all active sounds:\n");

	CUtlVector< SndInfo_t > sndlist;
	enginesound->GetActiveSounds(sndlist);
	for (int i=0;i<sndlist.Count();i++)
	{
		//SndInfo_t& sound = sndlist[i];
		//Msg("sound %d: %s\n", i, sound.m_pszName);
		Msg("sound %d\n", i);
	}
	if (GetClientModeASW())
	{
		Msg("Briefing music pointer is: %d\n", GetClientModeASW()->m_pBriefingMusic);
		if (GetClientModeASW()->m_pBriefingMusic)
		{
			Msg("asw_test_music_f calling StopBriefingMusic\n");
			GetClientModeASW()->StopBriefingMusic();
		}
	}
	else
	{
		Msg("No local player\n");
	}
}
ConCommand asw_test_music("asw_test_music", asw_test_music_f, "lists music pointer", 0);

void asw_debug_spectator_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer)
	{
		Msg("Clientside spectator flag is %d\n", GetClientModeASW() ? GetClientModeASW()->m_bSpectator : 0);
		engine->ClientCmd("asw_debug_spectator_server");
	}
}
ConCommand asw_debug_spectator( "asw_debug_spectator", asw_debug_spectator_f, "Prints info on spectator", FCVAR_CHEAT );

#if !defined(NO_STEAM)
void asw_client_item_list_f()
{
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if ( !pPlayer )
		return;

	if ( !SteamClient() )
		return;

	//if ( !steamapicontext->SteamUser() )
		//return;

	HSteamUser hSteamUser = SteamAPI_GetHSteamUser();
	HSteamPipe hSteamPipe = SteamAPI_GetHSteamPipe();

	ISteamUserItems *pSteamGameServerItems = (ISteamUserItems *) SteamClient()->GetISteamGenericInterface( hSteamUser, hSteamPipe, STEAMUSERITEMS_INTERFACE_VERSION );
	if ( !pSteamGameServerItems )
		return;

	//CSteamID steamID = steamapicontext->SteamUser()->GetSteamID();

	Msg( " Sending LoadItems request...\n" );
	pSteamGameServerItems->LoadItems(); 
}

ConCommand asw_item_list( "asw_client_item_list", asw_client_item_list_f, "Lists your persistent items (from the client dll)", 0);

//-----------------------------------------------------------------------------
// Purpose: Called when Steam tells us whether a player has an achievement
//-----------------------------------------------------------------------------
void C_ASW_Player::Steam_OnUserItemCount( UserItemCount_t *pResponse )
{
	VPROF("C_ASW_Player::Steam_OnUserItemCount");
	if ( !pResponse )
		return;

	Msg(" OnUserItemCount: count = %d result = %d\n", pResponse->m_unCount, pResponse->m_eResult );
}
#endif 

void cc_asw_marine_skills_refresh()
{
	MarineSkills()->LoadMarineSkills();
	engine->ClientCmd("asw_marine_skills_refresh_server");
}
ConCommand asw_marine_skills_refresh( "asw_marine_skills_refresh", cc_asw_marine_skills_refresh, "Reloads marine skill details", FCVAR_CHEAT );

void cc_asw_give_skill_points( const CCommand &args )
{
	if ( !ASWPersistentMarines() )
		return;

	if ( args.ArgC() < 2 )
	{
		Msg( "Usage: asw_give_skill_points <num skill points to give>\n");
		return;
	}

	CASW_Marine_Profile *pProfile = ASWPersistentMarines()->GetCurrentPersistentMarine();
	if ( !pProfile )
		return;

	ASWPersistentMarines()->AwardSkillPoints( pProfile->GetPersistentMarineID(), atoi( args[1] ) );

	// now give the marine a new weapon that matches his level
	engine->ClientCmd( VarArgs( "asw_give_new_starting_weapon %d", pProfile->GetLevel() ) );
}
ConCommand asw_give_skill_points( "asw_give_skill_points", cc_asw_give_skill_points, "Gives currently selected marine some skill points", FCVAR_CHEAT );

void asw_set_client_health_f( const CCommand &args )
{
	if ( args.ArgC() < 2 )
	{
		Msg( "Usage: asw_set_client_health <health>\n");		
		C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
		if (pPlayer && pPlayer->GetMarine())
		{
			C_ASW_Marine *pMarine = pPlayer->GetMarine();
			Msg( "Current marine's health: %d/%d\n", pMarine->GetHealth(), pMarine->GetMaxHealth() );
		}
		return;
	}

	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if (pPlayer && pPlayer->GetMarine())
	{
		C_ASW_Marine *pMarine = pPlayer->GetMarine();
		pMarine->SetHealth( atoi( args[1] ) );
	}
}
ConCommand asw_set_client_health( "asw_set_client_health", asw_set_client_health_f, "Sets marine health to specified number", FCVAR_CHEAT );