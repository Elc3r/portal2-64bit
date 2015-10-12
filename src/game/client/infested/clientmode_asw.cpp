#include "cbase.h"
#include "clientmode_asw.h"
#include "vgui_int.h"
#include "hud.h"
#include <vgui/IInput.h>
#include <vgui/IPanel.h>
#include <vgui/ISurface.h>
#include <vgui_controls/AnimationController.h>
#include "iinput.h"
#include "ienginevgui.h"
#include "hud_macros.h"
#include "view_shared.h"
// asw
#include "asw_input.h"
#include "c_asw_marine.h"
#include "c_asw_marine_resource.h"
#include "c_asw_game_resource.h"
#include "c_asw_player.h"
#include "asw_remote_turret_shared.h"
#include "asw_gamerules.h"
#include "asw_util_shared.h"
#include "FadeInPanel.h"
#include "ivieweffects.h"
#include "shake.h"
#include "asw_medal_store.h"
#include "TechMarineFailPanel.h"
#include "vgui\asw_vgui_info_message.h"
//#include "keydefs.h"
#include "soundenvelope.h"
#include "ivmodemanager.h"
#include "voice_status.h"
#include "PanelMetaClassMgr.h"
#include "asw_loading_panel.h"
#include "asw_medal_collection_frame.h"
#include "asw_logo_panel.h"
#include "c_user_message_register.h"
#include "inetchannelinfo.h"
#include "PersistentMenuPanel.h"
#include "missionchooser/iasw_mission_chooser_source.h"
#include "missionchooser/iasw_random_missions.h"
#include "engine/IVDebugOverlay.h"
#include "debugoverlay_shared.h"
#include "asw_persistent_marines.h"
#include "steam_connection_warning_panel.h"
//#include "asw_vgui_debug_panel.h"
#include "soundenvelope.h"
#include "glow_outline_effect.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

// asw
ConVar asw_reconnect_after_outro( "asw_reconnect_after_outro", "0", 0, "If set, client will reconnect to server after outro" );
ConVar asw_delete_random_maps_on_startup( "asw_delete_random_maps_on_startup", "1", 0, "Whether randomly generated maps should be removed on startup" );
ConVar asw_hear_from_marine( "asw_hear_from_marine", "0", FCVAR_NONE, "Audio hearing position is at current marine's ears" );
ConVar asw_hear_pos_debug("asw_hear_pos_debug", "0", FCVAR_NONE, "Shows audio hearing position" );
ConVar asw_hear_height("asw_hear_height", "0", FCVAR_NONE, "If set, hearing audio position is this many units above the marine.  If number is negative, then hear position is number of units below the camera." );
ConVar asw_hear_fixed("asw_hear_fixed", "0", FCVAR_NONE, "If set, hearing audio position is locked in place.  Use asw_set_hear_pos to set the fixed position to the current audio location." );
ConVar asw_marine_fear_cc( "asw_marine_fear_cc", "0", FCVAR_NONE, "Color correct as you get further from other marines" );
extern ConVar asw_client_build_maps;
extern bool g_asw_fixed_cam;
extern Vector g_asw_vec_fixed_cam;
extern QAngle g_asw_ang_fixed_cam;
extern ConVar asw_vehicle_cam_height;
extern ConVar asw_vehicle_cam_pitch;
extern ConVar asw_vehicle_cam_dist;

Vector g_asw_vec_fixed_hear_pos = vec3_origin;
Vector g_asw_vec_last_hear_pos = vec3_origin;

ConVar default_fov( "default_fov", "75", FCVAR_CHEAT );
ConVar fov_desired( "fov_desired", "75", FCVAR_ARCHIVE | FCVAR_USERINFO, "Sets the base field-of-view.", true, 1.0, true, 125.0 );

vgui::HScheme g_hVGuiCombineScheme = 0;

vgui::DHANDLE<CASW_Medal_Collection_Frame> g_hMedalFrame;
vgui::DHANDLE<CASW_Logo_Panel> g_hLogoPanel;
vgui::DHANDLE<PersistentMenuPanel> g_hPersistentMenuPanel;
vgui::DHANDLE<CSteam_Connection_Warning_Panel> g_hSteamConnectionPanelGameUI;
//vgui::DHANDLE<CASW_VGUI_Debug_Panel> g_hDebugPanel;

static IClientMode *g_pClientMode[ MAX_SPLITSCREEN_PLAYERS ];
IClientMode *GetClientMode()
{
	Assert( engine->IsLocalPlayerResolvable() );
	return g_pClientMode[ engine->GetActiveSplitScreenPlayerSlot() ];
}

#define SNATCHED_CC_LOOKUP_FILENAME "materials/correction/cc_snatched.raw"
#define SNATCHED_CC_FADE_SPEED 0.05f
#define FEAR_CC_LOOKUP_FILENAME "materials/correction/cc_fear.raw"


// Voice data
void VoxCallback( IConVar *var, const char *oldString, float oldFloat )
{
	if ( engine && engine->IsConnected() )
	{
		ConVarRef voice_vox( var->GetName() );
		if ( voice_vox.GetBool() /*&& voice_modenable.GetBool()*/ )
		{
			engine->ClientCmd( "voicerecord_toggle on\n" );
		}
		else
		{
			engine->ClientCmd( "voicerecord_toggle off\n" );
		}
	}
}
ConVar voice_vox( "voice_vox", "0", FCVAR_ARCHIVE, "Voice chat uses a vox-style always on", false, 0, true, 1, VoxCallback );

//--------------------------------------------------------------------------------------------------------
class CVoxManager : public CAutoGameSystem
{
public:
	CVoxManager() : CAutoGameSystem( "VoxManager" ) { }

	virtual void LevelInitPostEntity( void )
	{
		if ( voice_vox.GetBool() /*&& voice_modenable.GetBool()*/ )
		{
			engine->ClientCmd( "voicerecord_toggle on\n" );
		}
	}


	virtual void LevelShutdownPreEntity( void )
	{
		if ( voice_vox.GetBool() )
		{
			engine->ClientCmd( "voicerecord_toggle off\n" );
		}
	}
};


//--------------------------------------------------------------------------------------------------------
static CVoxManager s_VoxManager;


// --------------------------------------------------------------------------------- //
// CASWModeManager.
// --------------------------------------------------------------------------------- //

class CASWModeManager : public IVModeManager
{
public:
	virtual void	Init();
	virtual void	SwitchMode( bool commander, bool force ) {}
	virtual void	LevelInit( const char *newmap );
	virtual void	LevelShutdown( void );
	virtual void	ActivateMouse( bool isactive ) {}
};

static CASWModeManager g_ModeManager;
IVModeManager *modemanager = ( IVModeManager * )&g_ModeManager;


// --------------------------------------------------------------------------------- //
// CASWModeManager implementation.
// --------------------------------------------------------------------------------- //

#define SCREEN_FILE		"scripts/vgui_screens.txt"

void CASWModeManager::Init()
{
	// clear out old random maps
	if ( asw_delete_random_maps_on_startup.GetBool() )
	{
		IASW_Random_Missions *pRandomMissions = missionchooser ? missionchooser->RandomMissions() : NULL;
		if ( pRandomMissions )
		{
			char wild[MAX_PATH];
			FileFindHandle_t findHandle;

			// remove grid random maps
			Q_strncpy( wild, "maps/gridrandom*", sizeof( wild ) );				
			char const *findfn = g_pFullFileSystem->FindFirst( wild, &findHandle );
			while ( findfn )
			{
				char filename[MAX_PATH];
				Q_snprintf( filename, sizeof( filename ), "maps/%s", findfn );
				g_pFullFileSystem->RemoveFile( filename );

				findfn = g_pFullFileSystem->FindNext( findHandle );
			}
			g_pFullFileSystem->FindClose(findHandle);

			// remove campaign random maps
			Q_strncpy( wild, "maps/campaignrandom*", sizeof( wild ) );				
			findfn = g_pFullFileSystem->FindFirst( wild, &findHandle );
			while ( findfn )
			{
				char filename[MAX_PATH];
				Q_snprintf( filename, sizeof( filename ), "maps/%s", findfn );
				g_pFullFileSystem->RemoveFile( filename );

				findfn = g_pFullFileSystem->FindNext( findHandle );
			}
			g_pFullFileSystem->FindClose(findHandle);
		}
	}

	for( int i = 0; i < MAX_SPLITSCREEN_PLAYERS; ++i )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( i );
		g_pClientMode[ i ] = GetClientModeNormal();
	}

	PanelMetaClassMgr()->LoadMetaClassDefinitionFile( SCREEN_FILE );

	GetClientVoiceMgr()->SetHeadLabelOffset( 40 );
}

void CASWModeManager::LevelInit( const char *newmap )
{
	for( int i = 0; i < MAX_SPLITSCREEN_PLAYERS; ++i )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( i );
		GetClientMode()->LevelInit( newmap );
	}

	ConVarRef voice_steal( "voice_steal" );

	if ( voice_steal.IsValid() )
	{
		voice_steal.SetValue( 1 );
	}
}

void CASWModeManager::LevelShutdown( void )
{
	for( int i = 0; i < MAX_SPLITSCREEN_PLAYERS; ++i )
	{
		ACTIVE_SPLITSCREEN_PLAYER_GUARD( i );
		GetClientMode()->LevelShutdown();
	}
}

ClientModeASW g_ClientModeNormal[ MAX_SPLITSCREEN_PLAYERS ];

IClientMode *GetClientModeNormal()
{
	Assert( engine->IsLocalPlayerResolvable() );
	return &g_ClientModeNormal[ engine->GetActiveSplitScreenPlayerSlot() ];
}

ClientModeASW* GetClientModeASW()
{
	Assert( engine->IsLocalPlayerResolvable() );
	return &g_ClientModeNormal[ engine->GetActiveSplitScreenPlayerSlot() ];
}

// these vgui panels will be closed at various times (e.g. when the level ends/starts)
static char const *s_CloseWindowNames[]={
	"g_BriefingFrame",
	"m_MissionGridFrame",
	"g_PlayerListFrame",
	"m_CampaignFrame",
	"ComputerFrame",
	"ComputerContainer",
	"m_MissionCompleteFrame",
	"Credits",
	"CainMail",
	"TechFail",
	"QueenHealthPanel",
	"ForceReady",
	"ReviveDialog",
	"FullSquadDialog",
	"SkillToSpendDialog",
	"InfoMessageWindow",
	"SkipIntro",
	"InGameBriefingContainer",
	"CASW_Edit_Entities_Panel",
	"StoryScenePanel"
};

//-----------------------------------------------------------------------------
// Purpose: this is the viewport that contains all the hud elements
//-----------------------------------------------------------------------------
class CHudViewport : public CBaseViewport
{
private:
	DECLARE_CLASS_SIMPLE( CHudViewport, CBaseViewport );

protected:
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme )
	{
		BaseClass::ApplySchemeSettings( pScheme );

		GetHud().InitColors( pScheme );

		SetPaintBackgroundEnabled( false );
	}

	virtual void CreateDefaultPanels( void ) { /* don't create any panels yet*/ };
};
//--------------------------------------------------------------------------------------------------------

// See interface.h/.cpp for specifics:  basically this ensures that we actually Sys_UnloadModule the dll and that we don't call Sys_LoadModule 
//  over and over again.
static CDllDemandLoader g_GameUI( "gameui" );

class FullscreenASWViewport : public CHudViewport
{
private:
	DECLARE_CLASS_SIMPLE( FullscreenASWViewport, CHudViewport );

private:
	virtual void InitViewportSingletons( void )
	{
		SetAsFullscreenViewportInterface();
	}
};

class ClientModeASWFullscreen : public	ClientModeASW
{
	DECLARE_CLASS_SIMPLE( ClientModeASWFullscreen, ClientModeASW );
public:
	virtual void InitViewport()
	{
		// Skip over BaseClass!!!
		BaseClass::BaseClass::InitViewport();
		m_pViewport = new FullscreenASWViewport();
		m_pViewport->Start( gameuifuncs, gameeventmanager );
	}
	virtual void Init()
	{
		CreateInterfaceFn gameUIFactory = g_GameUI.GetFactory();
		if ( gameUIFactory )
		{
			IGameUI *pGameUI = (IGameUI *) gameUIFactory(GAMEUI_INTERFACE_VERSION, NULL );
			if ( NULL != pGameUI )
			{
				// insert stats summary panel as the loading background dialog
				CASW_Loading_Panel *pPanel = GASWLoadingPanel();
				pPanel->InvalidateLayout( false, true );
				pPanel->SetVisible( false );
				pPanel->MakePopup( false );
				pGameUI->SetLoadingBackgroundDialog( pPanel->GetVPanel() );

				// add ASI logo to main menu
				CASW_Logo_Panel *pLogo = new CASW_Logo_Panel( NULL, "ASILogo" );
				vgui::VPANEL GameUIRoot = enginevgui->GetPanel( PANEL_GAMEUIDLL );
				pLogo->SetParent( GameUIRoot );
				g_hLogoPanel = pLogo;

				// add persistent marine management panel
				PersistentMenuPanel *pPersistentMenu = new PersistentMenuPanel( NULL, "PersistentMenuPanel" );
				pPersistentMenu->SetParent( GameUIRoot );
				g_hPersistentMenuPanel = pPersistentMenu;

				// add steam status panel
				CSteam_Connection_Warning_Panel *pSteamConnectionPanel = new CSteam_Connection_Warning_Panel( NULL );
				pSteamConnectionPanel->SetParent( GameUIRoot );
				g_hSteamConnectionPanelGameUI = pSteamConnectionPanel;
			}		
		}

		// 
		//CASW_VGUI_Debug_Panel *pDebugPanel = new CASW_VGUI_Debug_Panel( GetViewport(), "ASW Debug Panel" );
		//g_hDebugPanel = pDebugPanel;

		// Skip over BaseClass!!!
		BaseClass::BaseClass::Init();

		// Load up the combine control panel scheme
		if ( !g_hVGuiCombineScheme )
		{
			g_hVGuiCombineScheme = vgui::scheme()->LoadSchemeFromFileEx( enginevgui->GetPanel( PANEL_CLIENTDLL ), "resource/CombinePanelScheme.res", "CombineScheme" );
			if (!g_hVGuiCombineScheme)
			{
				Warning( "Couldn't load combine panel scheme!\n" );
			}
		}
	}
	void Shutdown()
	{
		DestroyASWLoadingPanel();
		if (g_hLogoPanel.Get())
		{
			delete g_hLogoPanel.Get();
		}
	}
};

//--------------------------------------------------------------------------------------------------------
static ClientModeASWFullscreen g_FullscreenClientMode;
IClientMode *GetFullscreenClientMode( void )
{
	return &g_FullscreenClientMode;
}


// gives the current marine some 'poison blur' (causes motion blur over his screen for the duration, making it harder to see)
static void __MsgFunc_ASWBlur( bf_read &msg )
{
	float duration = msg.ReadShort() * 0.1f;
	
	C_ASW_Player *local = C_ASW_Player::GetLocalASWPlayer();
	if ( local )
	{
		C_ASW_Marine *marine = local->GetMarine();
		if (marine)
		{
			marine->SetPoisoned(duration);
		}
	}
}

// we get this message after watching the outro
static void __MsgFunc_ASWReconnectAfterOutro( bf_read &msg )
{	
	if (ASWGameRules() && ASWGameRules()->IsOutroMap())
	{
		// clear the reconnect flag
		ConVar *var = (ConVar *)cvar->FindVar( "asw_reconnect_after_outro" );
		Msg("Client checking for reconnect\n");
		if (var && var->GetInt() != 0)
		{
			var->SetValue(0);

			Msg("  sending asw_retry_saved_server cmd\n");
			// reconnect to the previous server
			engine->ClientCmd("asw_retry_saved_server");
		}
		else		// if we're not reconnecting to a server after watching the outro, go back to the main menu
		{
			if (gpGlobals->maxClients <= 1)
			{
				engine->ClientCmd("disconnect\nwait\nwait\nmap_background SwarmSelectionScreen");
			}
		}
	}
}

// we get this message when the players have lost their only tech marine and are unable to complete the mission
static void __MsgFunc_ASWTechFailure( bf_read &msg )
{
	TechMarineFailPanel::ShowTechFailPanel();
}

static void __MsgFunc_PurchaseResult( bf_read &msg )
{
	if ( !ASWPersistentMarines() )
		return;

	int iResult = msg.ReadShort();
	int iSpendAmount = msg.ReadShort();

	if ( iResult == 0 )
	{
		CLocalPlayerFilter filter;
		C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWComputer.AccessDenied" );
		return;
	}

	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, -1 /*SOUND_FROM_LOCAL_PLAYER*/, "ASWComputer.HackComplete" );

	ASWPersistentMarines()->SpendMoney( iSpendAmount );
}

ClientModeASW::ClientModeASW()
{
	m_bLaunchedBriefing = false;
	m_bLaunchedDebrief = false;
	m_bLaunchedCampaignMap = false;
	m_bLaunchedOutro = false;
	m_hLastInfoMessage = NULL;
	m_pBriefingMusic = NULL;
	m_bSpectator = false;
	m_fNextProgressUpdate = 0;
}

ClientModeASW::~ClientModeASW()
{
}

void ClientModeASW::Init()
{
	BaseClass::Init();

	gameeventmanager->AddListener( this, "asw_mission_restart", false );
	gameeventmanager->AddListener( this, "game_newmap", false );
	HOOK_MESSAGE( ASWBlur );
	HOOK_MESSAGE( ASWReconnectAfterOutro );
	HOOK_MESSAGE( ASWTechFailure );
	HOOK_MESSAGE( PurchaseResult );
}

void ClientModeASW::Shutdown()
{
	if (g_hMedalFrame.Get())
	{
		delete g_hMedalFrame.Get();
	}
	if (g_hPersistentMenuPanel.Get())
	{
		delete g_hPersistentMenuPanel.Get();
	}
	if ( g_hSteamConnectionPanelGameUI.Get() )
	{
		delete g_hSteamConnectionPanelGameUI.Get();
	}
}

void ClientModeASW::InitViewport()
{
	m_pViewport = new CHudViewport();
	m_pViewport->Start( gameuifuncs, gameeventmanager );
}

// asw - let us drive the fixed camera position around
static bool s_bFixedInputActive = false;
static int s_nOldCursor[2] = {0, 0};
void ASW_Handle_Fixed_Input( bool active )
{
	if ( s_bFixedInputActive ^ active )
	{
		if ( s_bFixedInputActive && !active )
		{
			// Restore mouse
			vgui::input()->SetCursorPos( s_nOldCursor[0], s_nOldCursor[1] );
		}
		else
		{
			// todO: set the initial fixed vectors here..
			vgui::input()->GetCursorPos( s_nOldCursor[0], s_nOldCursor[1] );
		}
	}

	if ( active )
	{
		float f = 0.0f;
		float s = 0.0f;
		float u = 0.0f;

		bool shiftdown = vgui::input()->IsKeyDown( KEY_LSHIFT ) || vgui::input()->IsKeyDown( KEY_RSHIFT );
		float movespeed = shiftdown ? 40.0f : 400.0f;

		if ( vgui::input()->IsKeyDown( KEY_W ) )
		{
			f = movespeed * gpGlobals->frametime;
		}
		if ( vgui::input()->IsKeyDown( KEY_S ) )
		{
			f = -movespeed * gpGlobals->frametime;
		}
		if ( vgui::input()->IsKeyDown( KEY_A ) )
		{
			s = -movespeed * gpGlobals->frametime;
		}
		if ( vgui::input()->IsKeyDown( KEY_D ) )
		{
			s = movespeed * gpGlobals->frametime;
		}
		if ( vgui::input()->IsKeyDown( KEY_X ) )
		{
			u = movespeed * gpGlobals->frametime;
		}
		if ( vgui::input()->IsKeyDown( KEY_Z ) )
		{
			u = -movespeed * gpGlobals->frametime;
		}

		int mx, my;
		int dx, dy;

		vgui::input()->GetCursorPos( mx, my );

		dx = mx - s_nOldCursor[0];
		dy = my - s_nOldCursor[1];

		vgui::input()->SetCursorPos( s_nOldCursor[0], s_nOldCursor[1] );

		// Convert to pitch/yaw

		float pitch = (float)dy * 0.22f;
		float yaw = -(float)dx * 0.22;

		// Apply mouse
		g_asw_ang_fixed_cam.x += pitch;

		g_asw_ang_fixed_cam.x = clamp( g_asw_ang_fixed_cam.x, -89.0f, 89.0f );

		g_asw_ang_fixed_cam.y += yaw;
		if ( g_asw_ang_fixed_cam.y > 180.0f )
		{
			g_asw_ang_fixed_cam.y -= 360.0f;
		}
		else if ( g_asw_ang_fixed_cam.y < -180.0f )
		{
			g_asw_ang_fixed_cam.y += 360.0f;
		}

		// Now apply forward, side, up

		Vector fwd, side, up;

		AngleVectors( g_asw_ang_fixed_cam, &fwd, &side, &up );

		g_asw_vec_fixed_cam += fwd * f;
		g_asw_vec_fixed_cam += side * s;
		g_asw_vec_fixed_cam += up * u;

		static Vector s_vecServerInformPos = Vector(0,0,0);
		if ((s_vecServerInformPos - g_asw_vec_fixed_cam).Length() > 100.0f)
		{
			s_vecServerInformPos = g_asw_vec_fixed_cam;
			char buffer[128];
			Q_snprintf(buffer, sizeof(buffer), "cl_freecam %d %d %d", (int) g_asw_vec_fixed_cam.x, (int) g_asw_vec_fixed_cam.y, (int) g_asw_vec_fixed_cam.z);
			engine->ClientCmd(buffer);
		}
	}

	s_bFixedInputActive = active;
}

void ClientModeASW::OverrideView( CViewSetup *pSetup )
{
	QAngle camAngles;

	// Let the player override the view.
	C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
	if(!pPlayer)
		return;

	if (g_asw_fixed_cam)
	{
		ASW_Handle_Fixed_Input( vgui::input()->IsKeyDown( KEY_LSHIFT ) && vgui::input()->IsMouseDown( MOUSE_LEFT ) );
		pSetup->origin = g_asw_vec_fixed_cam;
		pSetup->angles = g_asw_ang_fixed_cam;
		return;
	}	

	pPlayer->OverrideView( pSetup );

	if( ::input->CAM_IsThirdPerson() && ASWInput() )
	{
		int omx, omy;
		ASWInput()->ASW_GetCameraLocation(pPlayer, pSetup->origin, pSetup->angles, omx, omy, true);
#ifdef CLIENT_DLL
		GetViewEffects()->ApplyShake( pSetup->origin, pSetup->angles, 1.0 );
#endif
	}
	else if (::input->CAM_IsOrthographic())
	{
		pSetup->m_bOrtho = true;
		float w, h;
		::input->CAM_OrthographicSize( w, h );
		w *= 0.5f;
		h *= 0.5f;
		pSetup->m_OrthoLeft   = -w;
		pSetup->m_OrthoTop    = -h;
		pSetup->m_OrthoRight  = w;
		pSetup->m_OrthoBottom = h;
	}
	else	// asw: make sure we're not tilted
	{		
		pSetup->angles[ROLL] = 0;
	}
}

void ClientModeASW::LevelInit( const char *newmap )
{
	// Load color correction lookup for the death effect
	m_CCSnatchedHandle = g_pColorCorrectionMgr->AddColorCorrection( SNATCHED_CC_LOOKUP_FILENAME );
	if ( m_CCSnatchedHandle != INVALID_CLIENT_CCHANDLE )
	{
		g_pColorCorrectionMgr->SetColorCorrectionWeight( m_CCSnatchedHandle, 0.0f );
	}
	m_flSnatchedCCWeight = 0.0f;
	m_CCFearHandle = g_pColorCorrectionMgr->AddColorCorrection( FEAR_CC_LOOKUP_FILENAME );
	if ( m_CCFearHandle != INVALID_CLIENT_CCHANDLE )
	{
		g_pColorCorrectionMgr->SetColorCorrectionWeight( m_CCFearHandle, 0.0f );
	}
	m_flFearCCWeight = 0.0f;

	BaseClass::LevelInit(newmap);

	// asw make sure the camera is pointing right
	if (engine->IsLevelMainMenuBackground())
	{
		::input->CAM_ToFirstPerson();
	}
	else
	{
		::input->CAM_ToThirdPerson();
		// create a black panel to fade in
		FadeInPanel *pFadeIn = dynamic_cast<FadeInPanel*>(GetViewport()->FindChildByName("FadeIn", true));
		if (pFadeIn)
		{
			//Msg("Already have a fade in panel! (m_bSlowRemove=%d m_fIngameTime=%f cur=%f)\n", pFadeIn->m_bSlowRemove, pFadeIn->m_fIngameTime, gpGlobals->curtime);
			if (UTIL_ASW_MissionHasBriefing(newmap) || (!Q_stricmp(newmap, "tutorial")))
			{
				pFadeIn->m_fIngameTime = 0;
				pFadeIn->m_bSlowRemove = false;
				pFadeIn->SetAlpha(255);
				pFadeIn->MoveToFront();
				vgui::GetAnimationController()->RunAnimationCommand(pFadeIn, "alpha", 255, 0.0f, 0.1f, vgui::AnimationController::INTERPOLATOR_LINEAR);
			}
			else
			{
				pFadeIn->SetVisible(false);
				pFadeIn->MarkForDeletion();
			}
		}
		if (!pFadeIn && UTIL_ASW_MissionHasBriefing(newmap)) // don't create one of these if there's already one around, or in a map that doesn't have briefing
		{
			//Msg("%f: creating fadein panel\n", gpGlobals->curtime);
			new FadeInPanel(m_pViewport, "FadeIn");
		}
		else if (!pFadeIn && !Q_stricmp(newmap, "tutorial"))	// give the tutorial a nice fade in
		{
			//Msg("tutorial creating fadein panel\n");
			FadeInPanel *pTutorialFade = new FadeInPanel(m_pViewport, "FadeIn");
			if (pTutorialFade)
				pTutorialFade->AllowFastRemove();
		}
	}

	// asw: make sure no windows are left open from before
	ASW_CloseAllWindows();
	m_hMissionCompleteFrame = NULL;
	m_hCampaignFrame = NULL;
	m_hOutroFrame = NULL;
	m_hInGameBriefingFrame = NULL;
	m_bLaunchedBriefing = false;
	m_bLaunchedDebrief = false;
	m_bLaunchedCampaignMap = false;
	m_bLaunchedOutro = false;
	m_hLastInfoMessage = NULL;	

	// update keybinds shown on the HUD
	engine->ClientCmd("asw_update_binds");

	// clear any DSP effects
	CLocalPlayerFilter filter;
	enginesound->SetRoomType( filter, 0 );
	enginesound->SetPlayerDSP( filter, 0, true );
}

void ClientModeASW::LevelShutdown( void )
{
	g_pColorCorrectionMgr->RemoveColorCorrection( m_CCSnatchedHandle );	
	m_CCSnatchedHandle = INVALID_CLIENT_CCHANDLE;
	g_pColorCorrectionMgr->RemoveColorCorrection( m_CCFearHandle );	
	m_CCFearHandle = INVALID_CLIENT_CCHANDLE;	

	BaseClass::LevelShutdown();

	// asw:shutdown all vgui windows
	ASW_CloseAllWindows();
	m_hMissionCompleteFrame = NULL;
	m_hCampaignFrame = NULL;
	m_hOutroFrame = NULL;
	m_bLaunchedBriefing = false;
	m_bLaunchedDebrief = false;
	m_bLaunchedCampaignMap = false;
	m_bLaunchedOutro = false;
	m_hLastInfoMessage = NULL;
	m_hInGameBriefingFrame = NULL;
	// asw make sure the cam is in third person mode, so we don't load new maps with long laggy first person view
	::input->CAM_ToThirdPerson();

	m_fNextProgressUpdate = 0;
}

void ClientModeASW::DoPostScreenSpaceEffects( const CViewSetup *pSetup )
{
	g_GlowObjectManager.RenderGlowEffects( pSetup, GetSplitScreenPlayerSlot() );
}

void ClientModeASW::OnColorCorrectionWeightsReset( void )
{
	BaseClass::OnColorCorrectionWeightsReset();

	// if the player is snatched, fade in the death color correction
	if ( m_CCSnatchedHandle != INVALID_CLIENT_CCHANDLE )
	{		
		C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();
		bool bSnatched = ( pMarine && ( pMarine->m_bKnockedOut || pMarine->IsIncap() ) );

		if ( bSnatched )
		{
			if ( m_flSnatchedCCWeight < 1.0f )
			{
				m_flSnatchedCCWeight += SNATCHED_CC_FADE_SPEED;
				clamp( m_flSnatchedCCWeight, 0.0f, 1.0f );
			}
		}
		else 
		{
			if ( m_flSnatchedCCWeight > 0.0f )
			{
				m_flSnatchedCCWeight -= SNATCHED_CC_FADE_SPEED;
				clamp( m_flSnatchedCCWeight, 0.0f, 1.0f );
			}
		}

		g_pColorCorrectionMgr->SetColorCorrectionWeight( m_CCSnatchedHandle, m_flSnatchedCCWeight );
	}
	if ( m_CCFearHandle != INVALID_CLIENT_CCHANDLE && asw_marine_fear_cc.GetBool() )
	{		
		C_ASW_Marine *pMarine = C_ASW_Marine::GetLocalMarine();

		if ( pMarine )
		{
			float flFear = pMarine->GetFearCameraFraction();		
			m_flFearCCWeight = Approach( 1.0f - flFear, m_flFearCCWeight, SNATCHED_CC_FADE_SPEED );
		}

		g_pColorCorrectionMgr->SetColorCorrectionWeight( m_CCFearHandle, m_flFearCCWeight );
	}
}

void ClientModeASW::FireGameEvent( IGameEvent *event )
{
	const char *eventname = event->GetName();

	if ( Q_strcmp( "asw_mission_restart", eventname ) == 0 )
	{
		ASW_CloseAllWindows();
		C_ASW_Player* pPlayer = C_ASW_Player::GetLocalASWPlayer();
		if (pPlayer)
		{
			pPlayer->OnMissionRestart();
		}
	}
	else if ( Q_strcmp( "game_newmap", eventname ) == 0 )
	{
		engine->ClientCmd("exec newmapsettings\n");
		ApplyCameraTestSettings();
	}

	BaseClass::FireGameEvent(event);
}

void ClientModeASW::ApplyCameraTestSettings()
{
	if ( missionchooser && missionchooser->RandomMissions() )
	{
		IASW_Random_Missions *pRandomMissions = missionchooser->RandomMissions();
		KeyValues *pGenerationOptions = pRandomMissions->GetGenerationOptions();
		bool bTiltedView = pGenerationOptions && pGenerationOptions->GetBool( "TiltedView" );
		if ( bTiltedView )
		{
			engine->ClientCmd( "exec tiltedview.cfg\n" );
		}
		else
		{
			engine->ClientCmd( "exec tiltedview_undo.cfg\n" );
		}
	}
}


extern vgui::DHANDLE<vgui::Frame> g_hBriefingFrame;

// Close all ASW specific VGUI windows that the player might have open
void ClientModeASW::ASW_CloseAllWindows()
{
	ASW_CloseAllWindowsFrom(GetViewport());

	g_hBriefingFrame = NULL;

	// make sure we don't have a mission chooser up
	//Msg("clientmode asw closing vote windows with asw_vote_chooser cc\n");
	engine->ClientCmd("asw_vote_chooser -1");
}

// recursive search for matching window names
void ClientModeASW::ASW_CloseAllWindowsFrom(vgui::Panel* pPanel)
{
	if (!pPanel)
		return;

	int num_names = NELEMS(s_CloseWindowNames);

	for (int k=0;k<pPanel->GetChildCount();k++)
	{
		Panel *pChild = pPanel->GetChild(k);
		if (pChild)
		{
			ASW_CloseAllWindowsFrom(pChild);
		}
	}

	for (int i=0;i<num_names;i++)
	{
		if (!strcmp(pPanel->GetName(), s_CloseWindowNames[i]))
		{
			pPanel->SetVisible(false);
			pPanel->MarkForDeletion();
		}
	}
}


void ClientModeASW::StartBriefingMusic()
{
	CLocalPlayerFilter filter;
	
	if (!m_pBriefingMusic)		
	{
		m_pBriefingMusic = CSoundEnvelopeController::GetController().SoundCreate( filter, 0, "asw_song.briefing" );
	}

	if (m_pBriefingMusic)
	{
		CSoundEnvelopeController::GetController().Play( m_pBriefingMusic, 1.0, 100 );			
	}
}

void ClientModeASW::StopBriefingMusic(bool bInstantly)
{
	if (m_pBriefingMusic)
	{
		if (bInstantly)
		{
			CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
			controller.SoundDestroy( m_pBriefingMusic );
			m_pBriefingMusic = NULL;
		}
		else
		{
			CSoundEnvelopeController &controller = CSoundEnvelopeController::GetController();
			controller.SoundFadeOut( m_pBriefingMusic, 1.0, true );
			m_pBriefingMusic = NULL;
		}
	}
}

int	ClientModeASW::KeyInput( int down, ButtonCode_t keynum, const char *pszCurrentBinding )
{
	if ( engine->Con_IsVisible() )
		return 1;

	// annoyingly we can't intercept ESC here, it'll still bring up the gameui stuff
	//  but we'll use it for a couple of things anyway
	if (keynum == KEY_ESCAPE)
	{
		// ESC can be used up to close an info message
		if (CASW_VGUI_Info_Message::CloseInfoMessage())
			return 0;

		// or closing the F1 panel
		if (GetViewport())
		{
			vgui::Panel *pPanel = GetViewport()->FindChildByName("g_PlayerListFrame", true);
			if (pPanel)	
			{
				pPanel->SetVisible(false);
				pPanel->MarkForDeletion();
				return 0;
			}
		}
	}

	return BaseClass::KeyInput(down, keynum, pszCurrentBinding);
}

void asw_set_hear_pos_cc()
{
	g_asw_vec_fixed_hear_pos = g_asw_vec_last_hear_pos;
}
ConCommand asw_set_hear_pos( "asw_set_hear_pos", asw_set_hear_pos_cc, "Sets fixed audio position to the current position", FCVAR_CHEAT );

void ClientModeASW::OverrideAudioState( AudioState_t *pAudioState )
{
	// lower hearing origin since cam is so far from the action
	if (::input->CAM_IsThirdPerson())
	{
		// put audio position on our current marine if we have one selected
		C_ASW_Player *pPlayer = C_ASW_Player::GetLocalASWPlayer();
		CASW_Marine *pMarine = NULL;
		if ( pPlayer && ( asw_hear_from_marine.GetBool() || asw_hear_height.GetFloat() != 0 ) )
		{
			pMarine = pPlayer->GetSpectatingMarine();
			if ( !pMarine )
			{
				pMarine = pPlayer->GetMarine();
			}
		}
		
		if ( pMarine )
		{
			if ( asw_hear_height.GetFloat() > 0 )
			{
				Vector vecForward;
				AngleVectors( pAudioState->m_Angles, &vecForward );
				pAudioState->m_Origin = pMarine->EyePosition() - vecForward * asw_hear_height.GetFloat();
			}
			else if ( asw_hear_height.GetFloat() < 0 )
			{
				Vector vecForward;
				AngleVectors( pAudioState->m_Angles, &vecForward );
				pAudioState->m_Origin -= (vecForward * asw_hear_height.GetFloat() );
			}
		}
		else
		{
			Vector vecForward;
			AngleVectors( pAudioState->m_Angles, &vecForward );
			pAudioState->m_Origin += (vecForward * 412.0f * 0.7f);	// hardcoded 412 is bad
		}
	}

	g_asw_vec_last_hear_pos = pAudioState->m_Origin;
	if ( asw_hear_fixed.GetBool() )
	{
		pAudioState->m_Origin = g_asw_vec_fixed_hear_pos;
	}

	if ( asw_hear_pos_debug.GetBool() )
	{
		float flBaseSize = 10;
		float flHeight = 80;
		Vector vForward, vRight, vUp;
		AngleVectors( pAudioState->m_Angles, &vForward, &vRight, &vUp );
		debugoverlay->AddTriangleOverlay( pAudioState->m_Origin+vRight*flBaseSize/2, pAudioState->m_Origin-vRight*flBaseSize/2, pAudioState->m_Origin+vForward*flHeight, 255, 255, 0, 255, false, 0.1 );
		debugoverlay->AddTriangleOverlay( pAudioState->m_Origin+vForward*flHeight, pAudioState->m_Origin-vRight*flBaseSize/2, pAudioState->m_Origin+vRight*flBaseSize/2, 255, 255, 0, 255, false, 0.1 );
		NDebugOverlay::Box( pAudioState->m_Origin, -Vector( 3, 3, 3 ), Vector( 3, 3, 3 ), 255, 64, 0, 255, 0.1f );
	}
}

void ClientModeASW::Update( void )
{

}

// BroadcastPatchAudio() - same as BroadcastAudio(), but play using a static array of CSoundPatch so we can 
// fade, change pitch, etc
static const int MAX_BROADCAST_SOUND_PATCHES = 16;
static CSoundPatch *s_pBroadcastSoundPatches[ MAX_BROADCAST_SOUND_PATCHES ];

static int FindFreeSoundPatchIndex()
{
	for( int i = 0; i < MAX_BROADCAST_SOUND_PATCHES; i++ )
	{
		if ( s_pBroadcastSoundPatches[ i ] == NULL )
		{
			return i;
		}
		if ( !CSoundEnvelopeController::GetController().SoundIsStillPlaying( s_pBroadcastSoundPatches[ i ] ) )
		{
			CSoundEnvelopeController::GetController().SoundDestroy( s_pBroadcastSoundPatches[ i ] );
			s_pBroadcastSoundPatches[ i ] = NULL;
			return i;
		}
	}
	return -1;
}

static int FindSoundPatchIndex( const char *szSoundScriptName ) 
{
	for( int i = 0; i < MAX_BROADCAST_SOUND_PATCHES; i++ )
	{
		if ( s_pBroadcastSoundPatches[ i ] == NULL )
		{
			continue;
		}
		if ( !CSoundEnvelopeController::GetController().SoundIsStillPlaying( s_pBroadcastSoundPatches[ i ] ) )
		{
			CSoundEnvelopeController::GetController().SoundDestroy( s_pBroadcastSoundPatches[ i ] );
			s_pBroadcastSoundPatches[ i ] = NULL;
			continue;
		}

		if( !Q_stricmp( CSoundEnvelopeController::GetController().SoundGetScriptName( s_pBroadcastSoundPatches[ i ] ), szSoundScriptName ) )
		{
			return i;
		}
	}
	return -1;
}

void __MsgFunc_BroadcastPatchAudio( bf_read &msg )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( 0 );

	int nSoundPatchIndex = FindFreeSoundPatchIndex();

	char szString[2048];
	msg.ReadString( szString, sizeof(szString) );
	
	if ( nSoundPatchIndex < 0 )
	{
		Warning( "%s(): Out of broadcast sound patches (MAX_BROADCAST_SOUND_PATCHES = %d)\n", __FUNCTION__, MAX_BROADCAST_SOUND_PATCHES );
		return;
	}

	CLocalPlayerFilter filter;
	s_pBroadcastSoundPatches[ nSoundPatchIndex ] = CSoundEnvelopeController::GetController().SoundCreate( filter, SOUND_FROM_WORLD, szString );
	CSoundEnvelopeController::GetController().Play( s_pBroadcastSoundPatches[ nSoundPatchIndex ], 1.0, 100 );
}
USER_MESSAGE_REGISTER( BroadcastPatchAudio );

void __MsgFunc_BroadcastStopPatchAudio( bf_read &msg )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( 0 );

	char szString[2048];
	msg.ReadString( szString, sizeof(szString) );

	int nSoundPatchIndex = FindSoundPatchIndex( szString );

	if ( nSoundPatchIndex == -1 )
	{
		Warning( "%s(): Cannot find broadcast patch %s to stop\n", __FUNCTION__, szString );
		return;
	}

	float flFadeOutTime = msg.ReadFloat();

	if ( flFadeOutTime == 0.0 )
	{
		CSoundEnvelopeController::GetController().SoundDestroy( s_pBroadcastSoundPatches[ nSoundPatchIndex ] );
		s_pBroadcastSoundPatches[ nSoundPatchIndex ] = NULL;
	}
	else
	{
		CSoundEnvelopeController::GetController().SoundFadeOut( s_pBroadcastSoundPatches[ nSoundPatchIndex ], flFadeOutTime );
	}
}
USER_MESSAGE_REGISTER( BroadcastStopPatchAudio );

void __MsgFunc_BroadcastAudio( bf_read &msg )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( 0 );

	char szString[2048];
	msg.ReadString( szString, sizeof(szString) );

	CLocalPlayerFilter filter;
	C_BaseEntity::EmitSound( filter, SOUND_FROM_LOCAL_PLAYER, szString );
}
USER_MESSAGE_REGISTER( BroadcastAudio );

void __MsgFunc_BroadcastStopAudio( bf_read &msg )
{
	ACTIVE_SPLITSCREEN_PLAYER_GUARD( 0 );

	char szString[2048];
	msg.ReadString( szString, sizeof(szString) );

	C_BaseEntity::StopSound( SOUND_FROM_LOCAL_PLAYER, szString );
}
USER_MESSAGE_REGISTER( BroadcastStopAudio );


void Show_IAF_Database_f(const CCommand &args)
{
	if (g_hMedalFrame!=NULL)
	{
		CASW_Medal_Collection_Frame *pFrame = g_hMedalFrame;
		pFrame->SetVisible(false);
		pFrame->MarkForDeletion();
		g_hMedalFrame = NULL;
	}
	CASW_Medal_Collection_Frame *pFrame = new CASW_Medal_Collection_Frame( NULL, "MedalCollectionFrame" );
	vgui::VPANEL GameUIRoot = enginevgui->GetPanel( PANEL_GAMEUIDLL );
	pFrame->SetParent( GameUIRoot );

	vgui::HScheme scheme = vgui::scheme()->LoadSchemeFromFileEx(0, "resource/swarm/SwarmFrameScheme.res", "SwarmScheme");
	pFrame->SetScheme(scheme);

	pFrame->SetTitle(" ", true );

	int sw, sh;
	vgui::surface()->GetScreenSize( sw, sh );
	float fScale = sh / 768.0f;
	pFrame->SetPos(25*fScale,25*fScale);
	pFrame->SetSize(sw-50*fScale, sh-50*fScale);
	pFrame->SetTitleBarVisible(true);
	pFrame->SetMoveable(true);
	pFrame->SetSizeable(false);
	pFrame->SetMenuButtonVisible(false);
	pFrame->SetMaximizeButtonVisible(false);
	pFrame->SetMinimizeToSysTrayButtonVisible(false);
	pFrame->SetMinimizeButtonVisible(false);
	pFrame->SetCloseButtonVisible(false);	

	pFrame->RequestFocus();
	pFrame->SetVisible(true);
	pFrame->SetEnabled(true);

	g_hMedalFrame = pFrame;
}

static ConCommand asw_iaf_db("asw_iaf_db", Show_IAF_Database_f, "Shows IAF Database", FCVAR_NONE);
