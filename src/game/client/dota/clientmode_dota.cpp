//========= Copyright © 1996-2005, Valve Corporation, All rights reserved. ====
//
// Purpose: Draws the normal TF2 or HL2 HUD.
//
//=============================================================================
#include "cbase.h"
#include "clientmode_dota.h"
#include "vgui_int.h"
#include "hud.h"
#include <vgui/IInput.h>
#include <vgui/IPanel.h>
#include <vgui/ISurface.h>
#include <vgui_controls/AnimationController.h>
#include "iinput.h"
#include "ienginevgui.h"
#include "ivmodemanager.h"
#include "panelmetaclassmgr.h"
#include <vgui/IVGUI.h>
#include "c_dota_player.h"
#include "engine/IEngineSound.h"
#include "hud.h"
#include "usermessages.h"
#include "view_shared.h"
#include "dota_gamerules.h"
#include "debugoverlay_shared.h"
#include "view.h"
#include "networkstringtable_clientdll.h"
#include "glow_outline_effect.h"
#include "dota_in_main.h"
#include "dota_camera.h"
#include "dota_hud_generalinfo.h"
#include "GameUI/IGameUI.h"
#include "dota_main_profile.h"
#include "steam/steam_api.h"
#include "dota_particle_manager.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

ConVar default_fov( "default_fov", "90", FCVAR_CHEAT );

static CDllDemandLoader g_GameUI( "gameui" );

extern vgui::HCursor g_DOTACursor[DOTA_CURSOR_LAST];

extern CHud gHUD[ MAX_SPLITSCREEN_PLAYERS ];

void MsgFunc_AddUnitToSelection( bf_read &msg );
void MsgFunc_SharedCooldown( bf_read &msg );

void MsgFunc_UpdateHealth( bf_read &msg );

PRECACHE_REGISTER_BEGIN( GLOBAL, DOTAClientPrecache )
	PRECACHE( MATERIAL, "vgui/hud/fog_of_war_clear" )
	PRECACHE( MODEL, "models/props_foliage/draft_tree001.mdl" )
	PRECACHE( PARTICLE_SYSTEM, "clicked_basemove" )
	PRECACHE( PARTICLE_SYSTEM, "clicked_attackmove" )
	PRECACHE( PARTICLE_SYSTEM, "clicked_unit_select" )
	PRECACHE( PARTICLE_SYSTEM, "select_hero_active" )
	PRECACHE( PARTICLE_SYSTEM, "lasthit_coins" )
	PRECACHE( PARTICLE_SYSTEM, "lasthit_coins" )
	PRECACHE( PARTICLE_SYSTEM, "hero_underglow" )
	PRECACHE( PARTICLE_SYSTEM, "ping_world" )
	PRECACHE( GAMESOUND, "General.Buy" )
	PRECACHE( GAMESOUND, "General.Acknowledge" )
	PRECACHE( GAMESOUND, "General.SelectUnit" )
	PRECACHE( GAMESOUND, "General.SelectUI" )
	PRECACHE( GAMESOUND, "General.AbilityLearned" )
	PRECACHE( GAMESOUND, "General.Coins" )
	PRECACHE( GAMESOUND, "General.SelectAction" )
	PRECACHE( GAMESOUND, "General.Cancel" )
	PRECACHE( GAMESOUND, "General.GameStart" )
	PRECACHE( GAMESOUND, "HUD.DebuffAlert" )
PRECACHE_REGISTER_END()



void MsgFunc_SendAudio( bf_read &msg )
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	gHUD[ GET_ACTIVE_SPLITSCREEN_SLOT() ].MsgFunc_SendAudio( msg );
}

//-----------------------------------------------------------------------------
// Globals
//-----------------------------------------------------------------------------
vgui::HScheme g_hVGuiCombineScheme = 0;

static IClientMode *g_pClientMode[ MAX_SPLITSCREEN_PLAYERS ];
IClientMode *GetClientMode()
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	return g_pClientMode[ GET_ACTIVE_SPLITSCREEN_SLOT() ];
}

// --------------------------------------------------------------------------------- //
// CDOTAModeManager.
// --------------------------------------------------------------------------------- //

class CDOTAModeManager : public IVModeManager
{
public:
	virtual void	Init();
	virtual void	SwitchMode( bool commander, bool force ) {}
	virtual void	LevelInit( const char *newmap );
	virtual void	LevelShutdown( void );
	virtual void	ActivateMouse( bool isactive ) {}
};

static CDOTAModeManager g_ModeManager;
IVModeManager *modemanager = ( IVModeManager * )&g_ModeManager;

// --------------------------------------------------------------------------------- //
// CSDKModeManager implementation.
// --------------------------------------------------------------------------------- //

#define SCREEN_FILE		"scripts/vgui_screens.txt"

void CDOTAModeManager::Init()
{
	for( int i = 0; i < MAX_SPLITSCREEN_PLAYERS; ++i )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( i );
		g_pClientMode[ i ] = GetClientModeNormal();
	}
	PanelMetaClassMgr()->LoadMetaClassDefinitionFile( SCREEN_FILE );
}

void CDOTAModeManager::LevelInit( const char *newmap )
{
	for( int i = 0; i < MAX_SPLITSCREEN_PLAYERS; ++i )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( i );
		GetClientMode()->LevelInit( newmap );
	}
}

void CDOTAModeManager::LevelShutdown( void )
{
	for( int i = 0; i < MAX_SPLITSCREEN_PLAYERS; ++i )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( i );
		GetClientMode()->LevelShutdown();
	}
}



static ClientModeDOTANormal g_ClientModeNormal[ MAX_SPLITSCREEN_PLAYERS ];

// Instance the singleton and expose the interface to it.

static IClientMode *g_pClientModeNormal[ MAX_SPLITSCREEN_PLAYERS ];
IClientMode *GetClientModeNormal()
{
	ASSERT_LOCAL_PLAYER_RESOLVABLE();
	return &g_ClientModeNormal[ GET_ACTIVE_SPLITSCREEN_SLOT() ];
}

//-----------------------------------------------------------------------------
// Purpose: this is the viewport that contains all the hud elements
//-----------------------------------------------------------------------------
class CHudViewport : public CBaseViewport
{
private:
	DECLARE_CLASS_SIMPLE( CHudViewport, CBaseViewport );

	CHudViewport()
	{
	}

public:
	void OnMousePressed(MouseCode code);
 
	virtual void SetUpPopup( void )
	{
		MakePopup();

		SetMouseInputEnabled( false );
		SetKeyBoardInputEnabled( false );
	}

protected:
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme )
	{
		BaseClass::ApplySchemeSettings( pScheme );

		GetHud().InitColors( pScheme );

		SetPaintBackgroundEnabled( false );

		SetUpPopup();

		vgui::ivgui()->AddTickSignal( GetVPanel(), 100 );
	}

	virtual void CreateDefaultPanels( void ) { /* don't create any panels yet*/ };

	virtual void OnTick( void )
	{
		if ( IsLocalPlayerInNoClip() )
		{
			SetMouseInputEnabled( false );
		}
		else
		{
			SetMouseInputEnabled( true );
		}
	}
};

void CHudViewport::OnMousePressed(MouseCode code)
{
	
}

//--------------------------------------------------------------------------------------------------------
class FullscreenDOTAViewport : public CHudViewport
{
private:
	DECLARE_CLASS_SIMPLE( FullscreenDOTAViewport, CHudViewport );

private:
	virtual void InitViewportSingletons( void )
	{
		SetAsFullscreenViewportInterface();
	}

	virtual void SetUpPopup( void )
	{
	}

	virtual void ApplySchemeSettings( vgui::IScheme *pScheme )
	{
		BaseClass::ApplySchemeSettings( pScheme );

		SetMouseInputEnabled( false );
		SetKeyBoardInputEnabled( false );
	}
};

void MsgFunc_ProjectileCreation( bf_read &msg );
void MsgFunc_ProjectileDestroy( bf_read &msg );

vgui::DHANDLE<CDOTAProfilePanel> g_hMainMenuProfile;

class ClientModeDOTANormalFullscreen : public	ClientModeDOTANormal
{
	DECLARE_CLASS_SIMPLE( ClientModeDOTANormalFullscreen, ClientModeDOTANormal );
public:
	virtual void InitViewport()
	{
		// Skip over BaseClass!!!
		BaseClass::BaseClass::InitViewport();
		m_pViewport = new FullscreenDOTAViewport();
		m_pViewport->Start( gameuifuncs, gameeventmanager );

		//This is so dumb.
		//I hate my life
		usermessages->HookMessage( "SendAudio", MsgFunc_SendAudio );
		usermessages->HookMessage( "AddUnitToSelection", MsgFunc_AddUnitToSelection );
		usermessages->HookMessage( "SharedCooldown", MsgFunc_SharedCooldown );
		usermessages->HookMessage( "ProjectileCreation", MsgFunc_ProjectileCreation );		
		usermessages->HookMessage( "ProjectileDestroy", MsgFunc_ProjectileDestroy );
		usermessages->HookMessage( "CreateParticle", MsgFunc_ParticleManagerCreate );
		usermessages->HookMessage( "UpdateParticle", MsgFunc_ParticleManagerUpdate );
		usermessages->HookMessage( "UpdateParticleEnt", MsgFunc_ParticleManagerUpdateEnt );
		usermessages->HookMessage( "DestroyParticle", MsgFunc_ParticleManagerDestroy );
		usermessages->HookMessage( "ReleaseParticleIndex", MsgFunc_ParticleManagerReleaseParticleIndex );
		usermessages->HookMessage( "UpdateHealth", MsgFunc_UpdateHealth );
	}

	virtual void Init()
	{
		CDOTAProfilePanel *pPanel = new CDOTAProfilePanel();

		if ( pPanel )
		{
			pPanel->SetParent( enginevgui->GetPanel( PANEL_GAMEUIDLL ) );
			g_hMainMenuProfile = pPanel;
		}

		if ( steamapicontext->SteamUtils() ) 
		{
			steamapicontext->SteamUtils()->SetOverlayNotificationPosition( k_EPositionTopRight );
		}
	
		BaseClass::Init();
	}
};

//--------------------------------------------------------------------------------------------------------
static ClientModeDOTANormalFullscreen g_FullscreenClientMode;
IClientMode *GetFullscreenClientMode( void )
{
	return &g_FullscreenClientMode;
}

//-----------------------------------------------------------------------------
// ClientModeDOTANormal implementation
//-----------------------------------------------------------------------------
ClientModeDOTANormal::ClientModeDOTANormal()
{
}

void ClientModeDOTANormal::InitViewport()
{
	m_pViewport = new CHudViewport();
	m_pViewport->Start( gameuifuncs, gameeventmanager );
}

//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
ClientModeDOTANormal::~ClientModeDOTANormal()
{
}


//-----------------------------------------------------------------------------
// Purpose: 
//-----------------------------------------------------------------------------
void ClientModeDOTANormal::Init()
{
	BaseClass::Init();
	
	//IDLE
	g_DOTACursor[DOTA_CURSOR_IDLE] = surface()->CreateCursorFromFile( "resource/cursor/cursor_default.ani", "GAME" );
	g_DOTACursor[DOTA_CURSOR_IDLE_FRIENDLY] = surface()->CreateCursorFromFile( "resource/cursor/cursor_default_team.ani", "GAME" );
	g_DOTACursor[DOTA_CURSOR_IDLE_HOSTILE] = surface()->CreateCursorFromFile( "resource/cursor/cursor_default_enemy.ani", "GAME" );

	//ATTACK
	g_DOTACursor[DOTA_CURSOR_ACTION_ATTACK] = surface()->CreateCursorFromFile( "resource/cursor/cursor_attack_default.ani", "GAME" );
	g_DOTACursor[DOTA_CURSOR_ACTION_ATTACK_FRIENDLY] = surface()->CreateCursorFromFile( "resource/cursor/cursor_attack_team.ani", "GAME" );
	g_DOTACursor[DOTA_CURSOR_ACTION_ATTACK_HOSTILE] = surface()->CreateCursorFromFile( "resource/cursor/cursor_attack_enemy.ani", "GAME" );

	//CAST
	g_DOTACursor[DOTA_CURSOR_ACTION_CAST] = surface()->CreateCursorFromFile( "resource/cursor/cursor_spell_default.ani", "GAME" );
	g_DOTACursor[DOTA_CURSOR_ACTION_CAST_FRIENDLY] = surface()->CreateCursorFromFile( "resource/cursor/cursor_spell_team.ani", "GAME" );
	g_DOTACursor[DOTA_CURSOR_ACTION_CAST_HOSTILE] = surface()->CreateCursorFromFile( "resource/cursor/cursor_spell_enemy.ani", "GAME" );

	// Load up the combine control panel scheme
	g_hVGuiCombineScheme = vgui::scheme()->LoadSchemeFromFileEx( VGui_GetClientDLLRootPanel(), "resource/CombinePanelScheme.res", "CombineScheme" );
	if (!g_hVGuiCombineScheme)
	{
		Warning( "Couldn't load combine panel scheme!\n" );
	}

//	m_flCurrentCameraDist = dota_camera_distance.GetInt();
}

void ClientModeDOTANormal::DoPostScreenSpaceEffects( const CViewSetup *pSetup )
{
	g_GlowObjectManager.RenderGlowEffects( pSetup, GetSplitScreenPlayerSlot() );
}

bool ClientModeDOTANormal::ShouldDrawCrosshair( void )
{
	return false;
}

bool CheckClickBehavior( int down, ButtonCode_t keynum, const char *pszCurrentBinding );
bool SHOP_CheckShopEsc( ButtonCode_t keynum );

int ClientModeDOTANormal::HudElementKeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	if ( CheckClickBehavior( down, keynum, pszCurrentBinding ) )
	{
		return 0;
	}
	else if ( SHOP_CheckShopEsc( keynum ) ) 
	{
		return 0;
	}
	else if ( CheckGeneralInfoPanel( down, keynum ) )
	{
		return 0;
	}

	return 1;
}

//-----------------------------------------------------------------------------
// Purpose: The player has started to type a message
//-----------------------------------------------------------------------------
void ClientModeDOTANormal::StartMessageMode( int iMessageModeType )
{
	if ( vgui::input()->IsKeyDown( KEY_LSHIFT ) || vgui::input()->IsKeyDown( KEY_RSHIFT ) )
	{
		iMessageModeType = MM_SAY;
	}
	else
	{
		iMessageModeType = MM_SAY_TEAM;
	}

	BaseClass::StartMessageMode( iMessageModeType );
}



Vector MoveCameraViaMiddleMouse( void );

void ClientModeDOTANormal::OverrideView( CViewSetup *pSetup )
{
	pSetup->m_nMotionBlurMode = MOTION_BLUR_DISABLE;

	BaseClass::OverrideView( pSetup );

//	Msg( "%f - %f -%f -- %f %f %f\n", pSetup->origin.x,  pSetup->origin.y,  pSetup->origin.z, C_DOTAPlayer::GetLocalPlayer()->GetAbsOrigin().x, C_DOTAPlayer::GetLocalPlayer()->GetAbsOrigin().y, C_DOTAPlayer::GetLocalPlayer()->GetAbsOrigin().z );

	if ( C_DOTAPlayer::GetLocalPlayer() == NULL ) 
		return;

	if ( IsLocalPlayerInNoClip() == true )
		return;
	
	g_DOTACamera.PerformCameraMovement();

	Vector vMove = MoveCameraViaMiddleMouse();

	if ( vMove != vec3_origin )
	{
		pSetup->origin = vMove;
		g_DOTACamera.MoveCameraToPosition( vMove );
	}

	pSetup->origin = g_DOTACamera.AlignCameraToTerrain();

	g_DOTACamera.UpdateServer();
}

void ClientModeDOTANormal::Shutdown()
{
	if ( g_hMainMenuProfile.Get())
	{
		delete g_hMainMenuProfile.Get();
	}
}

void PlayUISound( const char *pSoundName )
{
	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, pSoundName );
}
