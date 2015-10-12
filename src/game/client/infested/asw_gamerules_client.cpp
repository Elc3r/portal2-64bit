#include "cbase.h"
#include "asw_ammodef.h"

#include "igameevents.h"
#include "c_asw_marine.h"
#include "c_asw_pickup.h"
#include "c_asw_marine_resource.h"
#include "c_asw_flare_projectile.h"
#include "c_asw_weapon.h"
#include "c_asw_game_resource.h"
#include "c_asw_player.h"
#include "asw_shareddefs.h"
#include "c_asw_ammo.h"
#include "MissionGridPanel.h"
#include <vgui/ILocalize.h>
#define CAI_BaseNPC C_AI_BaseNPC
#define CASW_Flare_Projectile C_ASW_Flare_Projectile	

#include "asw_gamerules.h"
#include "asw_persistent_items.h"
#include "asw_equipment_list.h"
#include "asw_marine_profile.h"
#include "asw_weapon_parse.h"
#include "asw_weapon_ammo_bag_shared.h"
#include "takedamageinfo.h"
#include "missionchooser/iasw_mission_chooser.h"
#include "missionchooser/iasw_random_missions.h"
#include "asw_weapon_effectvolume_shared.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

extern ConVar old_radius_damage;

#define ASW_LAUNCHING_STEP 0.25f			// time between each stage of launching

extern ConVar locator_lerp_rest;
extern ConVar locator_start_at_crosshair;
extern ConVar locator_topdown_style;
extern ConVar locator_background_style;
extern ConVar locator_target_offset_x;
extern ConVar locator_target_offset_y;

// shared cvars:

extern ConVar asw_stim_time_scale;
extern ConVar asw_objective_update_time_scale;

extern ConVar asw_controls;
extern ConVar asw_allow_detach;

extern ConVar asw_stim_time_scale ;
extern ConVar asw_objective_update_time_scale ;
extern ConVar ammo_dummy ;

extern ConVar asw_persistent_marines ;
extern ConVar	sk_plr_dmg_ar2 ;
extern ConVar	sk_npc_dmg_ar2 ;
extern ConVar	sk_max_ar2 ;
// Rifle
extern ConVar	sk_plr_dmg_asw_r ;
extern ConVar	sk_npc_dmg_asw_r ;
extern ConVar	sk_max_asw_r ;
// Grenade Ammo
extern ConVar	sk_plr_dmg_asw_g ;
extern ConVar	sk_npc_dmg_asw_g ;
extern ConVar	sk_max_asw_g ;
// Autogun
extern ConVar	sk_plr_dmg_asw_ag ;
extern ConVar	sk_npc_dmg_asw_ag ;
extern ConVar	sk_max_asw_ag ;
// Shotgun
extern ConVar	sk_plr_dmg_asw_sg ;
extern ConVar	sk_npc_dmg_asw_sg ;
extern ConVar	sk_max_asw_sg ;
// Assault Shotgun
extern ConVar	sk_plr_dmg_asw_asg ;
extern ConVar	sk_npc_dmg_asw_asg ;
extern ConVar	sk_max_asw_asg ;
// Flamer
extern ConVar	sk_plr_dmg_asw_f ;
extern ConVar	sk_npc_dmg_asw_f ;
extern ConVar	sk_max_asw_f ;
// Pistol
extern ConVar	sk_plr_dmg_asw_p ;
extern ConVar	sk_npc_dmg_asw_p ;
extern ConVar	sk_max_asw_p ;
// Mining laser
extern ConVar	sk_plr_dmg_asw_ml ;
extern ConVar	sk_npc_dmg_asw_ml ;
extern ConVar	sk_max_asw_ml ;
// Chainsaw
extern ConVar	sk_plr_dmg_asw_cs ;
extern ConVar	sk_npc_dmg_asw_cs ;
extern ConVar	sk_max_asw_cs ;
// Rails
extern ConVar	sk_plr_dmg_asw_rg ;
extern ConVar	sk_npc_dmg_asw_rg ;
extern ConVar	sk_max_asw_rg ;
// Flares
extern ConVar	sk_plr_dmg_asw_flares ;
extern ConVar	sk_npc_dmg_asw_flares ;
extern ConVar	sk_max_asw_flares ;
// BuffGrenades
extern ConVar	sk_plr_dmg_asw_buffgren ;
extern ConVar	sk_npc_dmg_asw_buffgren ;
extern ConVar	sk_max_asw_buffgren ;
// Medkit
extern ConVar	sk_plr_dmg_asw_medkit ;
extern ConVar	sk_npc_dmg_asw_medkit ;
extern ConVar	sk_max_asw_medkit ;
// Med Satchel
extern ConVar	sk_plr_dmg_asw_medsat ;
extern ConVar	sk_npc_dmg_asw_medsat ;
extern ConVar	sk_max_asw_medsat ;
// Med Satchel self heal secondary fire
extern ConVar	sk_plr_dmg_asw_medself ;
extern ConVar	sk_npc_dmg_asw_medself ;
extern ConVar	sk_max_asw_medself ;
// Med Stim
extern ConVar	sk_plr_dmg_asw_stim ;
extern ConVar	sk_npc_dmg_asw_stim ;
extern ConVar	sk_max_asw_stim ;
// Welder
extern ConVar	sk_plr_dmg_asw_welder ;
extern ConVar	sk_npc_dmg_asw_welder ;
extern ConVar	sk_max_asw_welder ;
// Extinguisher
extern ConVar	sk_plr_dmg_asw_ext ;
extern ConVar	sk_npc_dmg_asw_ext ;
extern ConVar	sk_max_asw_ext ;
// Mines
extern ConVar	sk_plr_dmg_asw_mines ;
extern ConVar	sk_npc_dmg_asw_mines ;
extern ConVar	sk_max_asw_mines ;
// PDW
extern ConVar	sk_plr_dmg_asw_pdw ;
extern ConVar	sk_npc_dmg_asw_pdw ;
extern ConVar	sk_max_asw_pdw ;
// Hand Grenades
extern ConVar	sk_npc_dmg_asw_hg ;
extern ConVar	sk_max_asw_hg ;
// Spare Parts
extern ConVar	sk_plr_dmg_asw_spareparts ;
extern ConVar	sk_npc_dmg_asw_spareparts ;
extern ConVar	sk_max_asw_spareparts ;
// Quest Item
extern ConVar	sk_plr_dmg_asw_quest_item ;
extern ConVar	sk_npc_dmg_asw_quest_item ;
extern ConVar	sk_max_asw_quest_item ;
// Generic ammo for consumables (test)
extern ConVar	sk_plr_dmg_asw_gc ;
extern ConVar	sk_npc_dmg_asw_gc ;
extern ConVar	sk_max_asw_gc ;
// Generic bullet ammo for consumables (test)
extern ConVar	sk_plr_dmg_asw_gc_bul ;
extern ConVar	sk_npc_dmg_asw_gc_bul ;
extern ConVar	sk_max_asw_gc_bul ;

extern ConVar asw_flare_autoaim_radius ;
extern ConVar asw_vote_kick_fraction ;
extern ConVar asw_vote_leader_fraction ;
extern ConVar asw_vote_map_fraction ;
extern ConVar asw_marine_collision ;
extern ConVar asw_skill;
extern ConVar asw_money ;
extern ConVar asw_client_build_maps ;
extern ConVar asw_item_spawn_flip_debug ;
#ifdef VPROF_ENABLED
extern ConVar asw_vprof_suppress_briefings;
#endif



CAlienSwarm::CAlienSwarm()
{
	Msg("C_AlienSwarm created\n");

	if (ASWEquipmentList())
		ASWEquipmentList()->LoadTextures();

	engine->SetPitchScale(1.0f);

	locator_lerp_rest.SetValue( 0.0f );
	locator_start_at_crosshair.SetValue( 1 );
	locator_topdown_style.SetValue( 1 );
	locator_background_style.SetValue( 1 );
	locator_target_offset_x.SetValue( -75 );
	locator_target_offset_y.SetValue( -110 );
	m_nPriorGameState = GetGameState();

	m_nOldLocationID = -1;
}

CAlienSwarm::~CAlienSwarm()
{	
	Msg("C_AlienSwarm deleted\n");
}

bool CAlienSwarm::GetClassRestrictMessage( CScriptCreatedItem *pItem, wchar_t *unicodeOutput, int unicodeBufferSizeInBytes )
{
	if ( !ASWEquipmentList() || !pItem )
		return false;

	CASWScriptCreatedItem *pASWItem = static_cast<CASWScriptCreatedItem*>( pItem );

	int unicodeBufferSize = unicodeBufferSizeInBytes / sizeof(wchar_t);
	wchar_t *outputPos = unicodeOutput;

	const wchar_t *wszToken = g_pVGuiLocalize->FindSafe( "#asw_required_class" );
	swprintf_s( outputPos, unicodeBufferSize, L"%s ", wszToken );
	outputPos += wcslen( wszToken );

	bool bAtLeastOne = false;
	for ( int i = 0; i < NUM_MARINE_CLASSES; i++ )
	{
		if ( pASWItem->IsUsableByMarineClass( (ASW_Marine_Class) i ) )
		{
			switch( i )
			{
			case MARINE_CLASS_NCO:			wszToken = g_pVGuiLocalize->FindSafe( "#asw_short_officer" ); break;
			case MARINE_CLASS_SPECIAL_WEAPONS:			wszToken = g_pVGuiLocalize->FindSafe( "#asw_short_weaponspecialist" ); break;
			case MARINE_CLASS_MEDIC:			wszToken = g_pVGuiLocalize->FindSafe( "#asw_short_medic" ); break;
			case MARINE_CLASS_TECH:			wszToken = g_pVGuiLocalize->FindSafe( "#asw_short_tech" ); break;
			}
			swprintf_s( outputPos, unicodeBufferSize, L"%s ", wszToken );
			outputPos += wcslen( wszToken );
			bAtLeastOne = true;
		}
	}
	*outputPos = '\0';

	// TODO remove or set?
	//Q_snprintf( m_szEquipDenial, sizeof(m_szEquipDenial), "" );

	return bAtLeastOne;
}


// client side only
void CAlienSwarm::Update( float frametime )
{
	BaseClass::Update(frametime);

	if ( m_nPriorGameState != m_iGameState )
	{
		OnGameStateChanged( m_nPriorGameState, m_iGameState );
		m_nPriorGameState = m_iGameState;
	}

	if ( m_nOldLocationID != m_nLocationID && g_pMissionGridPanel )
	{
		g_pMissionGridPanel->SelectLocation( m_nLocationID );
		m_nOldLocationID = m_nLocationID;
	}
}
